/***************************************************************************//**
 * @file
 * @brief
 * @version 1.0.0
 *******************************************************************************
 * # License
 * <b>Copyright 2022 Silicon Laboratories Inc. www.silabs.com</b>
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
#ifndef SL_SYSTEM_CONFIG_H
#define SL_SYSTEM_CONFIG_H
#ifdef __cplusplus
extern "C" {
#endif
#include "../common/src/sl_transmitter_hw_config.h"

// Utility macros -------------------------------------------------------------
#ifndef CAT4
  #define _CAT4(a, b, c, d) a##b##c##d
  #define CAT4(a, b, c, d)  _CAT4(a, b, c, d)
#endif
#ifndef CAT3
  #define CAT3(a, b, c)  CAT4(a, b, c, )
#endif
#ifndef CAT2
  #define CAT2(a, b)  CAT3(a, b, )
#endif
#define SYS_CNF_PORT_PIN_GET_PORT(port_pin) HW_CNF_PORT_PIN_GET_PORT(port_pin)
#define SYS_CNF_PORT_PIN_GET_PIN(port_pin)  HW_CNF_PORT_PIN_GET_PIN(port_pin)

// Tests ---------------------------------------------------------------------
#if DEBUG
  #define SYS_CNF_TEST_EN_LED             1
  #define SYS_CNF_TEST_EN_KEYS            1
#endif

// DCDC configuration ---------------------------------------------------------
#define SYS_CNF_DCDC_BYPASS_ENABLE        HW_CNF_DCDC_BYPASS_ENABLE
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_REMOTE_V2) || HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_REMOTE_ADVANCED_V1)
  #define SYS_CNF_DCDC_CMP_THRESHOLD_MV   2000 /* Rechargeable cells */
#else
  #define SYS_CNF_DCDC_CMP_THRESHOLD_MV   2300 /* SDK default */
#endif

// NVM IDs -------------------------------------------------------------------
#define SYS_CNF_NVM_ID_OFFS_KEY_HANDLER   0
#define SYS_CNF_NVM_ID_OFFS_IMU_CAL       64 /* Reserved: IMU calibration data */

//IRQ priority ---------------------------------------------------------------
// Lowest priority is the highest number
#define SYS_CNF_IRQ_PRIO_LOWEST           ((1U << __NVIC_PRIO_BITS) - 1U)
// Neural network processing takes a long time 100-200 ms in the super loop
// thus the microphone samples needs to be saved in an interrupt context
// to avoid losing any sample.
#define SYS_CNF_IRQ_PRIO_AI_MIC_BUF_SAVE  (SYS_CNF_IRQ_PRIO_LOWEST)
// Microphone decimation runs in the dedicated SW2 software interrupt. Keep it below
// time-critical work, while servicing each microphone ping-pong half promptly.
#define SYS_CNF_IRQ_PRIO_MIC_DECIMATION   (SYS_CNF_IRQ_PRIO_AI_MIC_BUF_SAVE - 1U)
// If led effect is interrupt driven the effect player will get a very low priority.
#define SYS_CNF_IRQ_PRIO_LED_EFFECT       (SYS_CNF_IRQ_PRIO_AI_MIC_BUF_SAVE - 1)
// I2C async transfer can be used in certain cases, this is low prio
#define SYS_CNF_IRQ_PRIO_I2C_ASYNC        (SYS_CNF_IRQ_PRIO_LED_EFFECT - 1)

// Remote (main application) configuration -----------------------------------
#define SYS_CNF_REMOTE_VOICE_BUTTON_ID                      HW_CNF_REMOTE_VOICE_BUTTON_ID
#define SYS_CNF_REMOTE_PICK_UP_DETECTION_EN_IN_STBY         1
#define SYS_CNF_REMOTE_ACC_WAKE_BACKLIGHT_EN                1  /* 1: accelerometer wake-up event turns on the backlight, 0: only key presses do */

// Key matrix driver ----------------------------------------------------------
#define SYS_CNF_KEY_MATRIX_CYCLE_TIME_MS                    50 /* Time between key matrix scans when a key is being pressed (otherwise will wait for GPIO IRQ)*/
#define SYS_CNF_KEY_MATRIX_USE_LETIMER                      1  /* If 0 sleeptimer will be used */
#define SYS_CNF_KEY_MATRIX_USE_INTERNAL_PULL_UP             1  /* If 0 external pull-up resistors are used */
#define SYS_CNF_KEY_MATRIX_ROWS                             HW_CNF_KEY_MATRIX_ROWS
#define SYS_CNF_KEY_MATRIX_COLS                             HW_CNF_KEY_MATRIX_COLS
#define SYS_CNF_KEY_MATRIX_TIMER_TIME_OUT_CHANGE_SETTLE_US  HW_CNF_KEY_MATRIX_TIMER_TIME_OUT_CHANGE_SETTLE_US
// Key handler  ---------------------------------------------------------------
#define SYS_CNF_KEY_HANDLER_BLE_SEND_BITFIELD               1
#define SYS_CNF_KEY_HANDLER_BLE_NOTIFICATION_PERIOD_MS      100
#define SYS_CNF_KEY_HANDLER_NON_VOLATILE_CONFIG_ENABLE      1
#define _SYS_CNF_KEY_HANDLER_DEF_KEY_BITFIELD_DONT_SEND     (1ULL << SYS_CNF_REMOTE_VOICE_BUTTON_ID)
#define SYS_CNF_KEY_HANDLER_DEF_ALLOWED_KEY_BITFIELD_BLE    (UINT64_MAX & ~_SYS_CNF_KEY_HANDLER_DEF_KEY_BITFIELD_DONT_SEND)
#define SYS_CNF_KEY_HANDLER_DEF_ALLOWED_KEY_BITFIELD_IR     (UINT64_MAX & ~_SYS_CNF_KEY_HANDLER_DEF_KEY_BITFIELD_DONT_SEND)
#define SYS_CNF_KEY_HANDLER_DEF_IR_REPEAT_LIMIT             UINT16_MAX
#define SYS_CNF_KEY_HANDLER_DEF_IR_ADDRESS                  0xA5
#define SYS_CNF_KEY_HANDLER_DEF_IR_KEY_TO_COMMAND_TABLE {           \
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,           \
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, \
    32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, \
    48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63  \
}

// BLE driver -----------------------------------------------------------------
#define SYS_CNF_BLE_MAX_PAYLOAD_SIZE      (249) /* SL_BGAPI_MAX_PAYLOAD_SIZE - 7 */
#define SYS_CNF_BLE_ADV_FAST_INTERVAL_MS  100
#define SYS_CNF_BLE_ADV_FAST_TIMEOUT_MS   30000
#define SYS_CNF_BLE_ADV_SLOW_INTERVAL_MS  1000
#if DEBUG
  #define SYS_CNF_BLE_ADV_SLOW_TIMEOUT_MS 0
  #define SYS_CNF_BLE_CONN_LATENCY        5
#else
  #define SYS_CNF_BLE_ADV_SLOW_TIMEOUT_MS 60000
  #define SYS_CNF_BLE_CONN_LATENCY        30
#endif
#define SYS_CNF_BLE_CONN_INTERVAL_MIN_MS  20
#define SYS_CNF_BLE_CONN_INTERVAL_MAX_MS  20
#define SYS_CNF_BLE_MAX_READ_SIZE         96
#define SYS_CNF_BLE_CHARACTERISTIC_MAP {                                               \
    [SL_BLE_CID_VOICE_AUDIO_DATA] = gattdb_voice_audio_data,                           \
    [SL_BLE_CID_VOICE_SAMPLE_RATE] = gattdb_voice_sample_rate,                         \
    [SL_BLE_CID_VOICE_FILTER_ENABLE] = gattdb_voice_filter_enable,                     \
    [SL_BLE_CID_VOICE_ENCODING_ENABLE] = gattdb_voice_encoding_enable,                 \
    [SL_BLE_CID_VOICE_TRANSFER_STATUS] = gattdb_voice_transfer_status,                 \
    [SL_BLE_CID_VOICE_AUDIO_CHANNELS] = gattdb_voice_audio_channels,                   \
    [SL_BLE_CID_KEY_STATUS] = gattdb_key_status,                                       \
    [SL_BLE_CID_KEY_CONFIG] = gattdb_key_config,                                       \
    [SL_BLE_CID_TEST_BATTERY] = gattdb_test_battery,                                   \
    [SL_BLE_CID_TEST_BATTERY_MEAS_TIME] = gattdb_test_battery_meas_time,               \
    [SL_BLE_CID_TEST_VOICE_RECORD] = gattdb_test_voice_record,                         \
    [SL_BLE_CID_TEST_MIC_USE_LEFT] = gattdb_test_mic_use_left,                         \
    [SL_BLE_CID_TEST_MIC_PDM_DELAY] = gattdb_test_mic_pdm_delay,                       \
    [SL_BLE_CID_TEST_LED_TX] = gattdb_test_led_tx,                                     \
    [SL_BLE_CID_TEST_LED_BACKLIGHT] = gattdb_test_led_backlight,                       \
    [SL_BLE_CID_TEST_KEY_FORCE] = gattdb_test_key_force,                               \
    [SL_BLE_CID_TEST_ACCELEROMETER] = gattdb_test_accelerometer,                       \
    [SL_BLE_CID_TEST_ACCELEROMETER_THRESHOLD] = gattdb_test_accelerometer_threshold,   \
    [SL_BLE_CID_TEST_IMU_SAMPLING_START] = gattdb_test_imu_sampling_start,             \
    [SL_BLE_CID_IMU_SENSOR_DATA] = gattdb_imu_sensor_data,                             \
    [SL_BLE_CID_IMU_SENSOR_CONFIG] = gattdb_imu_sensor_config,                         \
    [SL_BLE_CID_CONTROL_BUZZER] = gattdb_control_buzzer,                               \
    [SL_BLE_CID_CONTROL_IMU_SAMPLING_ENABLE] = gattdb_control_imu_sampling_enable,     \
    [SL_BLE_CID_CONTROL_AUDIO_WAKE_ENABLE] = gattdb_control_audio_wake_enable,         \
    [SL_BLE_CID_CONTROL_VOICE_AI_ENABLE] = gattdb_control_voice_ai_enable,             \
    [SL_BLE_CID_CONTROL_VOICE_AI_START_STOP] = gattdb_control_voice_ai_start_stop,     \
    [SL_BLE_CID_CONTROL_AUDIO_WAKE_START_STOP] = gattdb_control_audio_wake_start_stop, \
    [SL_BLE_CID_CONTROL_VOICE_AI_DETECTION] = gattdb_control_voice_ai_detection,       \
}
#define SYS_CNF_BLE_CHARACTERISTIC_MAP_INVERSE {                                       \
    [gattdb_voice_audio_data] = SL_BLE_CID_VOICE_AUDIO_DATA,                           \
    [gattdb_voice_sample_rate] = SL_BLE_CID_VOICE_SAMPLE_RATE,                         \
    [gattdb_voice_filter_enable] = SL_BLE_CID_VOICE_FILTER_ENABLE,                     \
    [gattdb_voice_encoding_enable] = SL_BLE_CID_VOICE_ENCODING_ENABLE,                 \
    [gattdb_voice_transfer_status] = SL_BLE_CID_VOICE_TRANSFER_STATUS,                 \
    [gattdb_voice_audio_channels] = SL_BLE_CID_VOICE_AUDIO_CHANNELS,                   \
    [gattdb_key_status] = SL_BLE_CID_KEY_STATUS,                                       \
    [gattdb_key_config] = SL_BLE_CID_KEY_CONFIG,                                       \
    [gattdb_test_battery] = SL_BLE_CID_TEST_BATTERY,                                   \
    [gattdb_test_battery_meas_time] = SL_BLE_CID_TEST_BATTERY_MEAS_TIME,               \
    [gattdb_test_voice_record] = SL_BLE_CID_TEST_VOICE_RECORD,                         \
    [gattdb_test_mic_use_left] = SL_BLE_CID_TEST_MIC_USE_LEFT,                         \
    [gattdb_test_mic_pdm_delay] = SL_BLE_CID_TEST_MIC_PDM_DELAY,                       \
    [gattdb_test_led_tx] = SL_BLE_CID_TEST_LED_TX,                                     \
    [gattdb_test_led_backlight] = SL_BLE_CID_TEST_LED_BACKLIGHT,                       \
    [gattdb_test_key_force] = SL_BLE_CID_TEST_KEY_FORCE,                               \
    [gattdb_test_accelerometer] = SL_BLE_CID_TEST_ACCELEROMETER,                       \
    [gattdb_test_accelerometer_threshold] = SL_BLE_CID_TEST_ACCELEROMETER_THRESHOLD,   \
    [gattdb_test_imu_sampling_start] = SL_BLE_CID_TEST_IMU_SAMPLING_START,             \
    [gattdb_imu_sensor_data] = SL_BLE_CID_IMU_SENSOR_DATA,                             \
    [gattdb_imu_sensor_config] = SL_BLE_CID_IMU_SENSOR_CONFIG,                         \
    [gattdb_control_buzzer] = SL_BLE_CID_CONTROL_BUZZER,                               \
    [gattdb_control_imu_sampling_enable] = SL_BLE_CID_CONTROL_IMU_SAMPLING_ENABLE,     \
    [gattdb_control_audio_wake_enable] = SL_BLE_CID_CONTROL_AUDIO_WAKE_ENABLE,         \
    [gattdb_control_voice_ai_enable] = SL_BLE_CID_CONTROL_VOICE_AI_ENABLE,             \
    [gattdb_control_voice_ai_start_stop] = SL_BLE_CID_CONTROL_VOICE_AI_START_STOP,     \
    [gattdb_control_audio_wake_start_stop] = SL_BLE_CID_CONTROL_AUDIO_WAKE_START_STOP, \
    [gattdb_control_voice_ai_detection] = SL_BLE_CID_CONTROL_VOICE_AI_DETECTION,       \
}

// Voice ----------------------------------------------------------------------
#ifndef SYS_CNF_VOICE_AI_CONTROL_ENABLE
  #define SYS_CNF_VOICE_AI_CONTROL_ENABLE        1 /* 0: disabled, 1: local AI available */
#endif
#ifndef SYS_CNF_VOICE_AI_ENABLE_AT_BOOT
  #define SYS_CNF_VOICE_AI_ENABLE_AT_BOOT        0 /* 0: start disabled, 1: enabled at boot on supported hardware */
#endif
#ifndef SYS_CNF_VOICE_AI_INACTIVITY_TIMEOUT_MS
  #define SYS_CNF_VOICE_AI_INACTIVITY_TIMEOUT_MS 10000 /* 0: AI mic alaways runs, any number stops the sampling after timeout and starts with microphone wake interrupt */
#endif
#define SYS_CNF_VOICE_AI_ON_BUZZER_CHIRP_COUNT   1
#define SYS_CNF_VOICE_ENCODE_SEND_STATE          1 /* Send encoding state to the host, so even after a lost package the decoding is possible (payload is increased with a few bytes) */
#define SYS_CNF_VOICE_DEF_SAMPLE_RATE            sr_16k
#define SYS_CNF_VOICE_DEF_CHANNELS               1
#define SYS_CNF_VOICE_DEF_FILTER                 true
#define SYS_CNF_VOICE_DEF_ENCODE                 true
#define SYS_CNF_VOICE_DEF_DELAY                  0
#define SYS_CNF_VOICE_DEF_USE_LEFT_MIC           false
#define SYS_CNF_AUDIO_CLASSIFIER_SAMPLE_RATE_HZ  16000U
#define SYS_CNF_AUDIO_CLASSIFIER_CHANNELS        1U
#define SYS_CNF_AUDIO_CLASSIFIER_CHUNK_SIZE      512U
#if defined(HW_CNF_MIC_IO_ENABLE_PORT) && defined(HW_CNF_MIC_IO_ENABLE_PIN)
  #define SYS_CNF_VOICE_MIC_ENABLE_PORT   HW_CNF_MIC_IO_ENABLE_PORT
  #define SYS_CNF_VOICE_MIC_ENABLE_PIN    HW_CNF_MIC_IO_ENABLE_PIN
#endif
#define SYS_CNF_MIC_IO_PDM_CLK_PORT       HW_CNF_MIC_IO_PDM_CLK_PORT
#define SYS_CNF_MIC_IO_PDM_CLK_PIN        HW_CNF_MIC_IO_PDM_CLK_PIN
#define SYS_CNF_MIC_IO_PDM_DATA_PORT      HW_CNF_MIC_IO_PDM_DATA_PORT
#define SYS_CNF_MIC_IO_PDM_DATA_PIN       HW_CNF_MIC_IO_PDM_DATA_PIN

// Microphone audio-wake path (T5848 AAD Analog) ------------------------------
#define SYS_CNF_MIC_WAKE_ENABLE                 1
#define SYS_CNF_MIC_WAKE_AAD_A_LPF              0x7  // 1.1 kHz LPF (voice band)
#define SYS_CNF_MIC_WAKE_AAD_A_TH               0x4  // 70 dB SPL trigger

// IR LED ---------------------------------------------------------------------
#define SYS_CNF_IR_TIMER_CASCADED_MODE    1 /*The demodulated signal has more stable period times if the timebases are in sync*/
#define SYS_CNF_IR_TIMER_MODULATOR_NUM    HW_CNF_IR_TIMER_MODULATOR_NUM
#define SYS_CNF_IR_TIMER_CARRIER_NUM      HW_CNF_IR_TIMER_CARRIER_NUM
#define SYS_CNF_IR_LED_IO_PORT            HW_CNF_IR_LED_IO_PORT
#define SYS_CNF_IR_LED_IO_PIN             HW_CNF_IR_LED_IO_PIN

// Battery measurement --------------------------------------------------------
#define SYS_CNF_BATTERY_MEAS_DEF_PERIOD_MS    (600 * 1000)

// Accelerometer --------------------------------------------------------------
#define SYS_CNF_ACC_WAKEUP_THRESHOLD_UG       (100 * 1000)
#define SYS_CNF_ACC_INT_AUTO_CLEAR_EN         1
#define SYS_CNF_ACC_INT_CLEAR_IS_MANDATORY    (HW_CNF_ACC_SENSOR_TYPE == HW_CNF_ACC_SENSOR_TYPE_ADXL367 \
                                               || HW_CNF_ACC_SENSOR_TYPE == HW_CNF_ACC_SENSOR_TYPE_PASSIVE)
#define SYS_CNF_ACC_INT_CLEAR_DELAY_MS        (SYS_CNF_LED_BACKLIGHT_TIMEOUT_MS / 2) /* Delay before clearing interrupt (to avoid frequent irq handling)*/
// ADXL367 specific configuration ------------------------------------------
#define SYS_CNF_ACC_ADXL367_RESOLUTION_G      2
#define SYS_CNF_ACC_ADXL367_SAMPLE_RATE_HZ    12
#define SYS_CNF_ACC_ADXL367_WAKE_UP_RATE_MS   640 /* Wake-up sample rate in milliseconds, valid values: 80, 160, 320, 640 */
#define SYS_CNF_ACC_ADXL367_ACTIVITY_TIME     2 /* Number of samples needs to be larger than threshold to report activity */
#define SYS_CNF_ACC_ADXL367_I2C_NUM           0
#define SYS_CNF_ACC_ADXL367_I2C_FREQ          I2C_FREQ_FAST_MAX
// LIS2Dx12 common configuration ----------------------------------------------
#define SYS_CNF_ACC_LIS2Dx12_RESOLUTION_G     2
#define SYS_CNF_ACC_LIS2Dx12_I2C_NUM          0
#define SYS_CNF_ACC_LIS2Dx12_I2C_FREQ         I2C_FREQ_STANDARD_MAX
#define SYS_CNF_ACC_LIS2Dx12_I2C_SDA_PORT     HW_CNF_ACC_LIS2Dx12_I2C_SDA_PORT
#define SYS_CNF_ACC_LIS2Dx12_I2C_SDA_PIN      HW_CNF_ACC_LIS2Dx12_I2C_SDA_PIN
#define SYS_CNF_ACC_LIS2Dx12_I2C_SCL_PORT     HW_CNF_ACC_LIS2Dx12_I2C_SCL_PORT
#define SYS_CNF_ACC_LIS2Dx12_I2C_SCL_PIN      HW_CNF_ACC_LIS2Dx12_I2C_SCL_PIN
#define SYS_CNF_ACC_LIS2Dx12_INT_PORT         HW_CNF_ACC_LIS2Dx12_INT_PORT
#define SYS_CNF_ACC_LIS2Dx12_INT_PIN          HW_CNF_ACC_LIS2Dx12_INT_PIN
// LIS2DW12 specific configuration --------------------------------------------
// Sample rate here is fixed for minimum power consumption (1.6 Hz)
#define SYS_CNF_ACC_LIS2DW12_BDW_ODR_DIV      2
#define SYS_CNF_ACC_LIS2DW12_FILTER_PATH_HIGH 1
#define SYS_CNF_ACC_LIS2DW12_LOW_NOISE_EN     1 /* +0.02 uA if enabled*/
#define SYS_CNF_ACC_LIS2DW12_EVT_DURATION_ODR 1
// LIS2DE12 specific configuration --------------------------------------------
#define SYS_CNF_ACC_LIS2DE12_SAMPLE_RATE_HZ   10
#define SYS_CNF_ACC_LIS2DE12_EVT_DURATION_ODR 10
#define SYS_CNF_ACC_LIS2DE12_HP_FILTER_MODE   LIS2DE12_AGGRESSIVE
// ICM-20648 specific configuration -------------------------------------------
#define SYS_CNF_ACC_ICM_20648_USART_NUM       0
#define SYS_CNF_ACC_ICM_20648_SPI_BAUDRATE    3300000
#define SYS_CNF_ACC_ICM_20648_RESOLUTION_G    2
#define SYS_CNF_ACC_ICM_20648_SAMPLE_RATE_HZ  10
#define SYS_CNF_ACC_ICM_20648_BANDWIDTH_HZ    111
#define SYS_CNF_ACC_ICM_20648_SPI_MOSI_PORT   HW_CNF_ACC_ICM_20648_SPI_MOSI_PORT
#define SYS_CNF_ACC_ICM_20648_SPI_MOSI_PIN    HW_CNF_ACC_ICM_20648_SPI_MOSI_PIN
#define SYS_CNF_ACC_ICM_20648_SPI_MISO_PORT   HW_CNF_ACC_ICM_20648_SPI_MISO_PORT
#define SYS_CNF_ACC_ICM_20648_SPI_MISO_PIN    HW_CNF_ACC_ICM_20648_SPI_MISO_PIN
#define SYS_CNF_ACC_ICM_20648_SPI_CLK_PORT    HW_CNF_ACC_ICM_20648_SPI_CLK_PORT
#define SYS_CNF_ACC_ICM_20648_SPI_CLK_PIN     HW_CNF_ACC_ICM_20648_SPI_CLK_PIN
#define SYS_CNF_ACC_ICM_20648_SPI_CS_PORT     HW_CNF_ACC_ICM_20648_SPI_CS_PORT
#define SYS_CNF_ACC_ICM_20648_SPI_CS_PIN      HW_CNF_ACC_ICM_20648_SPI_CS_PIN
#define SYS_CNF_ACC_ICM_20648_INT_PORT        HW_CNF_ACC_ICM_20648_INT_PORT
#define SYS_CNF_ACC_ICM_20648_INT_PIN         HW_CNF_ACC_ICM_20648_INT_PIN
#define SYS_CNF_ACC_ICM_20648_ENABLE_PORT     HW_CNF_ACC_ICM_20648_ENABLE_PORT
#define SYS_CNF_ACC_ICM_20648_ENABLE_PIN      HW_CNF_ACC_ICM_20648_ENABLE_PIN
// Passive tilt/vibration sensor specific configuration -----------------------
#define SYS_CNF_ACC_PASSIVE_INT_PORT          HW_CNF_ACC_PASSIVE_INT_PORT
#define SYS_CNF_ACC_PASSIVE_INT_PIN           HW_CNF_ACC_PASSIVE_INT_PIN

// IMU ------------------------------------------------------------------------
#define SYS_CNF_IMU_INIT_AND_ENABLE_AT_BOOT         0 /* 1 keeps the IMU initialized and sampling-enabled from boot, 0 preserves the current lazy-off behavior */
#define SYS_CNF_IMU_WAKEUP_THRESHOLD_UG             SYS_CNF_ACC_WAKEUP_THRESHOLD_UG
#define SYS_CNF_IMU_GYRO_ACTIVITY_THRESHOLD_MDPS    2000 /* Per-axis gyro sample delta required to report activity. */
#define SYS_CNF_IMU_MAX_SENSOR_DATA_SIZE            SYS_CNF_BLE_MAX_PAYLOAD_SIZE
#define SYS_CNF_IMU_START_SAMPLING_ON_MOTION        1
#define SYS_CNF_IMU_INACTIVITY_TIMEOUT_MS           10000 /* Stop sampling after this much idle time. 0 disables the feature. */
#define SYS_CNF_IMU_AUTO_DEINIT_TIMEOUT_MS          (2 * SYS_CNF_IMU_INACTIVITY_TIMEOUT_MS) /* Deinits IMU after this much idle time; must be > SYS_CNF_IMU_INACTIVITY_TIMEOUT_MS. 0 disable the feature */
#define SYS_CNF_IMU_DEBUG_LOG_ENABLE                0 /* Emit a per-batch diagnostic log line from sl_imu_on_sample_batch_event */
#if defined(HW_CNF_SS_PWR_CTRL_IMU_I2C_PORT) && defined(HW_CNF_SS_PWR_CTRL_IMU_I2C_PIN)
  #define SYS_CNF_IMU_POWER_ENABLE_PRESENT          1
#endif
// LSM6DSM specific configuration ---------------------------------------------
#define SYS_CNF_IMU_LSM6DSM_I2C_NUM                 0
#define SYS_CNF_IMU_LSM6DSM_I2C_FREQ                I2C_FREQ_FAST_MAX
#define SYS_CNF_IMU_LSM6DSM_STARTUP_DELAY_MS        50
#define SYS_CNF_IMU_LSM6DSM_ACC_ODR_HZ              208  /* Allowed: 12, 26, 52, 104, 208, 416, 833, 1660, 3330, 6660. */
#define SYS_CNF_IMU_LSM6DSM_ACC_FS_G                2    /* Allowed: 2, 4, 8, 16 */
#define SYS_CNF_IMU_LSM6DSM_GYRO_ODR_HZ             208  /* Allowed: 12, 26, 52, 104, 208, 416, 833, 1660, 3330, 6660. */
#define SYS_CNF_IMU_LSM6DSM_GYRO_FS_DPS             500  /* Allowed: 125, 250, 500, 1000, 2000 */
#define SYS_CNF_IMU_LSM6DSM_FIFO_WATERMARK_SAMPLES  8    /* Number of (acc+gyro) sample pairs per batch */
#define SYS_CNF_IMU_LSM6DSM_ACTIVITY_TIME           2    /* Number of consecutive above-threshold sample deltas required to report activity */

// Deep sleep ------------------------------------------------------------------
#if DEBUG
  #define SYS_CNF_DEEP_SLEEP_TIMEOUT_MS               0 // Disable deep sleep in debug mode
#else
  #define SYS_CNF_DEEP_SLEEP_TIMEOUT_MS               (5 * 60 * 1000)
#endif
#define SYS_CNF_DEEP_SLEEP_IGNORE_PERIOD_PERCENT      10 // Percentage of the timeout period during which the deep sleep timer is not reset (to avoid frequent resets when remote is active)
#define SYS_CNF_DEEP_SLEEP_PIN_LATCHING_EN            1  // Enable pin latching in EM4 mode
#define SYS_CNF_DEEP_SLEEP_SELECTIVE_PIN_LATCHING_EN  1  // Disables not needed GPIOs in EM4 mode
#if !HW_CNF_IMU_SLEEP_IN_EM4
  #define _SYS_CNF_IMU_DEEP_SLEEP_PIN \
  HW_CNF_PORT_PIN_SET(HW_CNF_IMU_LSM6DSM_INT_PORT, HW_CNF_IMU_LSM6DSM_INT_PIN),
#else
  #define _SYS_CNF_IMU_DEEP_SLEEP_PIN
#endif
#define SYS_CNF_DEEP_SLEEP_GPIO_LATCHED_PINS {  \
    _HW_CNF_KEY_MATRIX_ROWS_RAW_LIST,           \
    _HW_CNF_KEY_MATRIX_COLS_RAW_LIST,           \
    _HW_CNF_ACC_SENSOR_DEEP_SLEEP_PINS_RAW_LIST \
    _SYS_CNF_IMU_DEEP_SLEEP_PIN                 \
}

// LED driver ------------------------------------------------------------------
#define SYS_CNF_LED_PWM_TIMER_NUM         HW_CNF_LED_PWM_TIMER_NUM
// LED effect configuration ---------------------------------------------------
#define SYS_CNF_LED_EFFECT_TIMER_NUM      HW_CNF_LED_EFFECT_TIMER_NUM
#define SYS_CNF_LED_EFFECT_USE_DMA        !(HW_CNF_HW_FAMILY_IS_ADVANCED() && SYS_CNF_VOICE_AI_CONTROL_ENABLE)
// LED activity ----------------------------------------------------------------
#define SYS_CNF_LED_ACTIVITY_ENABLE       1
#define SYS_CNF_LED_ACTIVITY_MAX_LEVEL    ((20 * UINT16_MAX) / 100)
#define SYS_CNF_LED_ACTIVITY_CONFIG {            \
    .port = HW_CNF_LED_ACTIVITY_IO_PORT,         \
    .pin = HW_CNF_LED_ACTIVITY_IO_PIN,           \
    .tim_oc_nbr = 0,                             \
    .max_level = SYS_CNF_LED_ACTIVITY_MAX_LEVEL, \
    .polarity = SL_LED_POLARITY_ACTIVE_HIGH,     \
    .type = SL_LED_TYPE_PWM                      \
}
#define SYS_CNF_LED_ACTIVITY_PATTERN {                                           \
    SL_LED_PATTERN_SAME_VALUE_FOR_20_MS(SYS_CNF_LED_ACTIVITY_MAX_LEVEL / 3),     \
    SL_LED_PATTERN_SAME_VALUE_FOR_20_MS(2 * SYS_CNF_LED_ACTIVITY_MAX_LEVEL / 3), \
    SL_LED_PATTERN_SAME_VALUE_FOR_20_MS(SYS_CNF_LED_ACTIVITY_MAX_LEVEL),         \
    SL_LED_PATTERN_SAME_VALUE_FOR_20_MS(SYS_CNF_LED_ACTIVITY_MAX_LEVEL),         \
    SL_LED_PATTERN_SAME_VALUE_FOR_20_MS(SYS_CNF_LED_ACTIVITY_MAX_LEVEL / 2),     \
    SL_LED_PATTERN_SAME_VALUE_FOR_100_MS(0),                                     \
}
// LED backlight ----------------------------------------------------------------
#define SYS_CNF_LED_BACKLIGHT_ENABLE      1
#define SYS_CNF_LED_BACKLIGHT_MAX_LEVEL   ((20 * UINT16_MAX) / 100)
#define SYS_CNF_LED_BACKLIGHT_CONFIG {            \
    .port = HW_CNF_LED_BACKLIGHT_IO_PORT,         \
    .pin = HW_CNF_LED_BACKLIGHT_IO_PIN,           \
    .tim_oc_nbr = 1,                              \
    .max_level = SYS_CNF_LED_BACKLIGHT_MAX_LEVEL, \
    .polarity = SL_LED_POLARITY_ACTIVE_HIGH,      \
    .type = SL_LED_TYPE_PWM                       \
}
#define SYS_CNF_LED_BACKLIGHT_FADE_IN_PATTERN {                        \
    SL_LED_PATTERN_FADE_500_MS(0, SYS_CNF_LED_BACKLIGHT_MAX_LEVEL, 0), \
}
#define SYS_CNF_LED_BACKLIGHT_FADE_OUT_PATTERN {                                                      \
    SL_LED_PATTERN_FADE_100_MS(SYS_CNF_LED_BACKLIGHT_MAX_LEVEL, -SYS_CNF_LED_BACKLIGHT_MAX_LEVEL, 0), \
}
#define SYS_CNF_LED_BACKLIGHT_TIMEOUT_MS 5000

// Buzzer ----------------------------------------------------------------------
// Buzzer patterns are defined in sl_buzer_pattern.c/h

#ifdef __cplusplus
}
#endif
#endif // SL_SYSTEM_CONFIG_H
