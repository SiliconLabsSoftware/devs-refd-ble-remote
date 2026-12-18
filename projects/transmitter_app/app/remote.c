/***************************************************************************//**
 * @file remote.c
 * @brief
 * @version 1.0.0
 *******************************************************************************
 * # License
 * <b>Copyright 2025 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * The licensor of this software is Silicon Laboratories Inc. Your use of this
 * software is governed by the terms of Silicon Labs Master Software License
 * Agreement (MSLA) available at
 * www.silabs.com/about-us/legal/master-software-license-agreement. This
 * software is distributed to you in Source Code format and is governed by the
 * sections of the MSLA applicable to Source Code.
 *
 ******************************************************************************/
#define SL_LOG_MODULE_NAME "RemoteApp"
#include "remote.h"
#include "voice.h"
#include "sl_acc.h"
#include "sl_imu.h"
#include "sl_ble.h"
#include "sl_battery_meas.h"
#include "sl_drv_mic.h"
#include "sl_log.h"
#include "sl_pwr_ctrl.h"
#include "sl_buzzer.h"
#include "sl_sleep.h"
#include "sl_tick.h"
#include "led_activity.h"
#include "led_backlight.h"
#include "key_handler.h"
#include "../sl_system_config.h"

// Macros ----------------------------------------------------------------------
#define REMOTE_VOICE_AI_CAT_ON     0
#define REMOTE_VOICE_AI_CAT_OFF    1
#define REMOTE_ACC_CLEAR_INTERRUPT (!SYS_CNF_ACC_INT_AUTO_CLEAR_EN || SYS_CNF_ACC_INT_CLEAR_IS_MANDATORY)
#define REMOTE_IMU_SLEEPS_IN_EM4   HW_CNF_IMU_SLEEP_IN_EM4
#define REMOTE_IMU_DEFAULT_ON      SYS_CNF_IMU_INIT_AND_ENABLE_AT_BOOT
#define REMOTE_MIC_WAKE_USED       (SYS_CNF_VOICE_AI_CONTROL_ENABLE && SYS_CNF_VOICE_AI_INACTIVITY_TIMEOUT_MS)
#if defined(HW_CNF_IMU_SENSOR_TYPE) && defined(HW_CNF_ACC_SENSOR_TYPE) && (HW_CNF_ACC_SENSOR_TYPE != HW_CNF_ACC_SENSOR_TYPE_PASSIVE)
  #error "I2C driver and application does not yet support multiple I2C sensors!"
#endif
#if SYS_CNF_VOICE_AI_ON_BUZZER_CHIRP_COUNT > UINT8_MAX
  #error "AI buzzer chirp count must fit in uint8_t"
#endif

// Private type definitions ----------------------------------------------------
// Private function prototypes -------------------------------------------------
static void remote_cyclic(void);
static inline bool remote_acc_activity_check(void);
static inline void remote_mic_activity_handle(void);
static void remote_mic_on_voice_ai_detection(int category, uint8_t score, const char *label);

// Private variables -----------------------------------------------------------
static volatile bool remote_acc_activity;
static volatile bool remote_mic_activity;
static bool remote_mic_in_use;
static uint32_t remote_mic_last_ai_activity;
static key_handler_info_t remote_key_info;

// Function definitions --------------------------------------------------------
void sl_remote_app_init(bool cold_start)
{
  sl_pwr_ctrl_init();
  bool init_acc = (cold_start || !SYS_CNF_REMOTE_PICK_UP_DETECTION_EN_IN_STBY);

  sl_acc_init_io();
#if !REMOTE_IMU_SLEEPS_IN_EM4 || REMOTE_IMU_DEFAULT_ON
  sl_imu_init_io();
#endif
  sl_sleep_init(); //This will unlatch EM4 pins
  //----------------------------------------------------------------------------
  // GPIO pins are now active and can be used
  if (init_acc) {
    sl_acc_init_device();
  }
  if ((!REMOTE_IMU_SLEEPS_IN_EM4 && init_acc) // IMU-only boards keep the IMU alive through EM4
      || (REMOTE_IMU_SLEEPS_IN_EM4 && REMOTE_IMU_DEFAULT_ON)) {
    sl_imu_init_device();
  }
  sl_battery_meas_init();
  sl_led_activity_init();
  sl_led_backlight_init();
  sl_buzzer_init();
  key_handler_init();
  voice_init();
  voice_ai_set_detection_callback(remote_mic_on_voice_ai_detection);
#if SYS_CNF_VOICE_AI_CONTROL_ENABLE && !SYS_CNF_VOICE_AI_INACTIVITY_TIMEOUT_MS
  if (voice_ai_is_enabled()) {
    voice_ai_start();
  }
#endif
}

void sl_remote_app_cyclic(void)
{
  voice_cyclic();
  key_handler_cyclic();
  sl_battery_meas_cyclic();
  sl_led_activity_cyclic();
  sl_led_backlight_cyclic();
  sl_imu_process();
  remote_cyclic();
}

static void remote_cyclic(void)
{
  bool voice_was_pressed = (SYS_CNF_REMOTE_VOICE_BUTTON_ID == remote_key_info.key_id);
  key_handler_get_info(&remote_key_info);
  if (!voice_was_pressed && (SYS_CNF_REMOTE_VOICE_BUTTON_ID == remote_key_info.key_id)) {
    voice_stream_start();
  } else if (voice_was_pressed && (SYS_CNF_REMOTE_VOICE_BUTTON_ID != remote_key_info.key_id)) {
    voice_stream_stop();
  }

  bool key_pressed = (KEY_HANDLER_STATUS_NO_KEY_PRESSED != remote_key_info.status);
  if (key_pressed) {
    sl_led_activity_start();
  }

  bool activity = remote_acc_activity_check();
  if (activity || key_pressed) {
    sl_sleep_reset_standby_timer();
    sl_ble_advertising_start();
  }
  if (key_pressed || (SYS_CNF_REMOTE_ACC_WAKE_BACKLIGHT_EN && activity)) {
    sl_led_backlight_on();
  }
  if (SYS_CNF_IMU_AUTO_DEINIT_TIMEOUT_MS && activity) {
    //IMU can be turned off automatically IF configured in this case IMU needs wake-ip
    sl_imu_on_external_accelerometer_activity();
  }

  // Handle microphone related voice detection
  remote_mic_activity_handle();
}

void sl_acc_on_threshold_reached_event(void)
{
  remote_acc_activity = true;
}

#if !REMOTE_IMU_SLEEPS_IN_EM4
void sl_imu_on_threshold_reached_event(void)
{
  remote_acc_activity = true;
}
#endif

void sl_imu_on_sample_batch_event(const sl_imu_sample_t *samples, uint16_t count)
{
#if SYS_CNF_IMU_DEBUG_LOG_ENABLE
  sl_log_info("IMU batch n=%u raw a[%d,%d,%d] g[%d,%d,%d]" SL_LOG_EOL,
              count,
              samples[0].ax, samples[0].ay, samples[0].az,
              samples[0].gx, samples[0].gy, samples[0].gz);
#endif
  //Audio has BLE bandwidth priority
  if (sl_ble_is_connected() && !voice_is_recording()) {
    sl_ble_characteristic_notify(SL_BLE_CID_IMU_SENSOR_DATA, samples, count * sizeof(*samples));
  }
}

static inline bool remote_acc_activity_check(void)
{
  bool activity = remote_acc_activity;
  remote_acc_activity = false;

  if (!SYS_CNF_ACC_INT_CLEAR_DELAY_MS && REMOTE_ACC_CLEAR_INTERRUPT && activity) {
    sl_acc_interrupt_clear();
  }

#if SYS_CNF_ACC_INT_CLEAR_DELAY_MS && REMOTE_ACC_CLEAR_INTERRUPT
  static bool needs_irq_clear;
  needs_irq_clear |= activity;
  if (needs_irq_clear) {
    needs_irq_clear = !sl_acc_interrupt_clear_lazy(SYS_CNF_ACC_INT_CLEAR_DELAY_MS);
  }
#endif
  return activity;
}

void sl_sleep_standby_hook(void)
{
  sl_buzzer_stop();
  voice_deinit();
#if !SYS_CNF_REMOTE_PICK_UP_DETECTION_EN_IN_STBY
  sl_acc_deinit();
#endif
}

static inline void remote_mic_activity_handle(void)
{
  // Other sub-systems (BLE, CLI, voice key) may start/stop the AI or the stream at any time,
  // so only the actual voice state is trusted, never a locally cached copy of it
  if (remote_mic_activity) {
    sl_drv_mic_wake_interrupt_enable(false);
    remote_mic_activity = false;
    remote_mic_last_ai_activity = sl_tick_get();
    if (!voice_ai_is_running() && !voice_is_recording() && voice_ai_start()) {
      sl_drv_mic_wake_interrupt_enable(true);
    }
  } else if (!voice_ai_is_running()) {
    remote_mic_last_ai_activity = sl_tick_get(); // Inactivity is measured from the AI start, whoever started it
  } else if (SYS_CNF_VOICE_AI_INACTIVITY_TIMEOUT_MS && sl_drv_mic_wake_is_started()) {
    // Only a started wake path can resume a timed-out AI, so without it (always-on mode) the AI keeps listening
    const uint32_t elapsed_ticks = (sl_tick_get() - remote_mic_last_ai_activity);
    const uint32_t timeout_ticks = sl_tick_from_ms_to_ticks(SYS_CNF_VOICE_AI_INACTIVITY_TIMEOUT_MS);
    if (elapsed_ticks >= timeout_ticks) {
      voice_ai_stop();
    }
  }

  // Any mic usage leaves the AAD mode: re-arm the wake path once the mic is released, whoever released it,
  // unless the wake path itself has been stopped meanwhile
  bool mic_was_in_use = remote_mic_in_use;
  remote_mic_in_use = voice_ai_is_running() || voice_is_recording();
  if (REMOTE_MIC_WAKE_USED && mic_was_in_use && !remote_mic_in_use && sl_drv_mic_wake_is_started()) {
    sl_drv_mic_wake_start();
  }
}

static void remote_mic_on_voice_ai_detection(int category, uint8_t score, const char *label)
{
  (void)label;
  (void)score;
  remote_mic_last_ai_activity = sl_tick_get();

  //label should be either "on" or "off"
  if (REMOTE_VOICE_AI_CAT_ON == category) {
    sl_buzzer_play(&sl_buzzer_pattern_find_my_remote, SYS_CNF_VOICE_AI_ON_BUZZER_CHIRP_COUNT);
  }

  //Update BLE
  if (((REMOTE_VOICE_AI_CAT_ON == category) || (REMOTE_VOICE_AI_CAT_OFF == category)) && sl_ble_is_connected()) {
    const uint8_t payload[] = { (uint8_t)category, score };
    sl_ble_characteristic_notify(SL_BLE_CID_CONTROL_VOICE_AI_DETECTION, payload, sizeof(payload));
  }
}

void sl_drv_mic_on_wake_event(void)
{
  remote_mic_activity = true;
}
