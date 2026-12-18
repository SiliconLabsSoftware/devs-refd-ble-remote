/***************************************************************************//**
 * @file sl_imu.c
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
#define SL_LOG_MODULE_NAME "IMU"
#include <errno.h>
#include "sl_imu.h"
#include "sl_log.h"
#include "sl_common.h"
#include "sl_pwr_ctrl.h"
#include "sl_sleeptimer.h"
#include "sl_system_config.h"
#if defined(HW_CNF_IMU_SENSOR_TYPE)

// Macros ----------------------------------------------------------------------
#if HW_CNF_IMU_SENSOR_TYPE == HW_CNF_IMU_SENSOR_TYPE_LSM6DSM
  #define IMU_SENSOR_TYPE lsm6dsm
#else
  #error "Unsupported IMU sensor type defined in sl_system_config.h"
#endif
#define sli_imu_process_impl                    CAT2(sli_imu_process_, IMU_SENSOR_TYPE)
#define sli_imu_init_io_impl                    CAT2(sli_imu_init_io_, IMU_SENSOR_TYPE)
#define sli_imu_init_device_impl                CAT2(sli_imu_init_device_, IMU_SENSOR_TYPE)
#define sli_imu_deinit_impl                     CAT2(sli_imu_deinit_, IMU_SENSOR_TYPE)
#define sli_imu_get_acceleration_impl           CAT2(sli_imu_get_acceleration_, IMU_SENSOR_TYPE)
#define sli_imu_get_angular_rate_impl           CAT2(sli_imu_get_angular_rate_, IMU_SENSOR_TYPE)
#define sli_imu_get_config_impl                 CAT2(sli_imu_get_config_, IMU_SENSOR_TYPE)
#define sli_imu_set_thresholds_impl             CAT2(sli_imu_set_thresholds_, IMU_SENSOR_TYPE)
#define sli_imu_on_threshold_reached_event_impl CAT2(sli_imu_on_threshold_reached_event_, IMU_SENSOR_TYPE)
#define sli_imu_sampling_start_impl             CAT2(sli_imu_sampling_start_, IMU_SENSOR_TYPE)
#define sli_imu_sampling_stop_impl              CAT2(sli_imu_sampling_stop_, IMU_SENSOR_TYPE)
#define sli_imu_on_sample_batch_event_impl      CAT2(sli_imu_on_sample_batch_event_, IMU_SENSOR_TYPE)
#define sli_imu_on_i2c_transfer_complete_impl   CAT2(sli_imu_on_i2c_transfer_complete_, IMU_SENSOR_TYPE)

#if SYS_CNF_IMU_AUTO_DEINIT_TIMEOUT_MS /* IF feature is enabled*/
SL_STATIC_ASSERT(SYS_CNF_IMU_AUTO_DEINIT_TIMEOUT_MS >= SYS_CNF_IMU_INACTIVITY_TIMEOUT_MS,
                 "SYS_CNF_IMU_AUTO_DEINIT_TIMEOUT_MS must be greater or equal than SYS_CNF_IMU_INACTIVITY_TIMEOUT_MS");
  #if !HW_CNF_IMU_SLEEP_IN_EM4
    #pragma message("IMU auto de-init cannot be enabled because IMU must be on even in EM4!")
  #endif
#endif

#if SYS_CNF_IMU_AUTO_DEINIT_TIMEOUT_MS && HW_CNF_IMU_SLEEP_IN_EM4
  #define IMU_AUTO_DEINIT_ENABLED        1
#else
  #define IMU_AUTO_DEINIT_ENABLED        0
#endif

// Private type definitions ----------------------------------------------------
// Private function prototypes -------------------------------------------------
void sli_imu_process_impl(void);
void sli_imu_init_io_impl(void);
void sli_imu_init_device_impl(void);
void sli_imu_deinit_impl(void);
int sli_imu_get_acceleration_impl(int32_t *x_ug, int32_t *y_ug, int32_t *z_ug);
int sli_imu_get_angular_rate_impl(int32_t *x_udps, int32_t *y_udps, int32_t *z_udps);
int sli_imu_get_config_impl(sl_imu_config_t *config);
int sli_imu_set_thresholds_impl(uint32_t x_ug, uint32_t y_ug, uint32_t z_ug);
int sli_imu_sampling_start_impl(void);
int sli_imu_sampling_stop_impl(void);
void sli_imu_on_i2c_transfer_complete_impl(uint8_t i2c_number, int result);

// Private variables -----------------------------------------------------------
static bool imu_io_initialized;
static bool imu_power_enabled;
static bool imu_deinitialized = true;
static bool imu_sampling_active;
static bool imu_sampling_enabled = SYS_CNF_IMU_INIT_AND_ENABLE_AT_BOOT; // start/stop safeguard
#if SYS_CNF_IMU_INACTIVITY_TIMEOUT_MS || IMU_AUTO_DEINIT_ENABLED
static uint32_t imu_last_activity_tick;
  #define imu_save_activity_timestamp()  imu_last_activity_tick = sl_sleeptimer_get_tick_count()
#else
  #define imu_save_activity_timestamp()
#endif

// Function definitions --------------------------------------------------------

void sl_imu_process(void)
{
  sli_imu_process_impl();
#if SYS_CNF_IMU_INACTIVITY_TIMEOUT_MS || IMU_AUTO_DEINIT_ENABLED
  uint32_t idle = sl_sleeptimer_get_tick_count() - imu_last_activity_tick;
  if (SYS_CNF_IMU_INACTIVITY_TIMEOUT_MS
      && imu_sampling_active
      && idle >= sl_sleeptimer_ms_to_tick(SYS_CNF_IMU_INACTIVITY_TIMEOUT_MS)) {
    sl_imu_sampling_stop();
  }
  if (IMU_AUTO_DEINIT_ENABLED
      && !imu_deinitialized
      && idle >= sl_sleeptimer_ms_to_tick(SYS_CNF_IMU_AUTO_DEINIT_TIMEOUT_MS)) {
    sl_imu_deinit();
  }
#endif
}

void sl_imu_init_io(void)
{
  if (!imu_power_enabled) {
    sl_pwr_ctrl_enable(true, SL_PWR_CTRL_DOMAIN_IMU);
    imu_power_enabled = true;
  }
  sli_imu_init_io_impl();
  imu_io_initialized = true;
}

void sl_imu_init_device(void)
{
  if (!imu_io_initialized) {
    sl_imu_init_io();
  } else if (!imu_power_enabled) {
    sl_pwr_ctrl_enable(true, SL_PWR_CTRL_DOMAIN_IMU);
    imu_power_enabled = true;
  }
  sli_imu_init_device_impl();
  imu_save_activity_timestamp();
  imu_deinitialized = false;
  sl_log_debug("Initialized!" SL_LOG_EOL);
}

void sl_imu_deinit(void)
{
  if (imu_io_initialized) {
    imu_io_initialized = false;
    sli_imu_deinit_impl();
  }
  if (imu_power_enabled) {
    sl_pwr_ctrl_enable(false, SL_PWR_CTRL_DOMAIN_IMU);
    imu_power_enabled = false;
  }
  imu_deinitialized = true;
  imu_sampling_active = false;
  sl_log_debug("De-Initialized!" SL_LOG_EOL);
}

int sl_imu_get_acceleration(int32_t *x_ug, int32_t *y_ug, int32_t *z_ug)
{
  int sc = -ENODEV;
  if (!imu_deinitialized) {
    sc = sli_imu_get_acceleration_impl(x_ug, y_ug, z_ug);
  }
  return sc;
}

int sl_imu_get_angular_rate(int32_t *x_udps, int32_t *y_udps, int32_t *z_udps)
{
  int sc = -ENODEV;
  if (!imu_deinitialized) {
    sc = sli_imu_get_angular_rate_impl(x_udps, y_udps, z_udps);
  }
  return sc;
}

int sl_imu_get_config(sl_imu_config_t *config)
{
  int sc = -ENODEV;

  if (config == NULL) {
    sc = -EINVAL;
  } else {
    sc = sli_imu_get_config_impl(config);
  }
  return sc;
}

int sl_imu_set_thresholds(uint32_t x_ug, uint32_t y_ug, uint32_t z_ug)
{
  int sc = -ENODEV;
  if (!imu_deinitialized) {
    sc = sli_imu_set_thresholds_impl(x_ug, y_ug, z_ug);
  }
  return sc;
}

int sl_imu_sampling_start(void)
{
  int sc = -ENODEV;

  if (!imu_deinitialized && imu_sampling_enabled) {
    if (!imu_sampling_active) {
      sc = sli_imu_sampling_start_impl();
      imu_sampling_active = (0 == sc);
      sl_log_debug("Sampling START (%d)!" SL_LOG_EOL, sc);
    } else {
      sc = 0;
    }
  }
  return sc;
}

int sl_imu_sampling_stop(void)
{
  int sc = -ENODEV;
  if (!imu_deinitialized) {
    sc = sli_imu_sampling_stop_impl();
    imu_sampling_active = false;
    sl_log_debug("Sampling STOP (%d)!" SL_LOG_EOL, sc);
  }
  return sc;
}

int sl_imu_sampling_enable(bool enable)
{
  if ((enable != imu_sampling_enabled) || (enable && imu_deinitialized)) {
    imu_sampling_enabled = enable;
    if (!enable) {
      sl_imu_sampling_stop();
    }
#if HW_CNF_IMU_SLEEP_IN_EM4
    if (enable && imu_deinitialized) {
      sl_imu_init_device();
    } else if (!enable && !imu_deinitialized) {
      sl_imu_deinit();
    }
#endif
    sl_log_debug("Sampling %s!" SL_LOG_EOL, enable ? "ENABLED" : "DISABLED");
  }
  return 0;
}

bool sl_imu_sampling_is_active(void)
{
  return imu_sampling_active;
}

bool sl_imu_sampling_is_enabled(void)
{
  return imu_sampling_enabled;
}

void sl_imu_on_external_accelerometer_activity(void)
{
  //Re-init when IMU is OFF and sampling is enabled
  if (IMU_AUTO_DEINIT_ENABLED && imu_sampling_enabled && imu_deinitialized) {
    sl_imu_init_device();
  }
}

void sl_imu_on_i2c_transfer_complete(uint8_t i2c_number, int result)
{
  sli_imu_on_i2c_transfer_complete_impl(i2c_number, result);
}

void sli_imu_on_threshold_reached_event_impl(void)
{
  imu_save_activity_timestamp();
#if SYS_CNF_IMU_START_SAMPLING_ON_MOTION
  sl_imu_sampling_start();
#endif
  sl_imu_on_threshold_reached_event();
}

void sli_imu_on_sample_batch_event_impl(const sl_imu_sample_t *samples, uint16_t count)
{
  sl_imu_on_sample_batch_event(samples, count);
}

SL_WEAK void sl_imu_on_threshold_reached_event(void)
{
  // User overridable callback for threshold event
}

SL_WEAK void sl_imu_on_sample_batch_event(const sl_imu_sample_t *samples, uint16_t count)
{
  (void)samples;
  (void)count;
  // User overridable callback for IMU sample batch event
}
#else //defined(HW_CNF_IMU_SENSOR_TYPE)
#pragma message("IMU sensor is not enabled. Please define HW_CNF_IMU_SENSOR_TYPE.")

void sl_imu_process(void)
{
}
void sl_imu_init_io(void)
{
}
void sl_imu_init_device(void)
{
}
void sl_imu_deinit(void)
{
}
int sl_imu_get_acceleration(int32_t *x_ug, int32_t *y_ug, int32_t *z_ug)
{
  (void)x_ug;
  (void)y_ug;
  (void)z_ug;
  return -ENODEV;
}
int sl_imu_get_angular_rate(int32_t *x_udps, int32_t *y_udps, int32_t *z_udps)
{
  (void)x_udps;
  (void)y_udps;
  (void)z_udps;
  return -ENODEV;
}
int sl_imu_set_thresholds(uint32_t x_ug, uint32_t y_ug, uint32_t z_ug)
{
  (void)x_ug;
  (void)y_ug;
  (void)z_ug;
  return -ENODEV;
}
int sl_imu_get_config(sl_imu_config_t *config)
{
  (void)config;
  return -ENODEV;
}
int sl_imu_sampling_start(void)
{
  return -ENODEV;
}
int sl_imu_sampling_stop(void)
{
  return -ENODEV;
}
int sl_imu_sampling_enable(bool enable)
{
  (void)enable;
  return -ENODEV;
}
bool sl_imu_sampling_is_active(void)
{
  return false;
}
bool sl_imu_sampling_is_enabled(void)
{
  return false;
}
void sl_imu_on_external_accelerometer_activity(void)
{
}
void sl_imu_on_i2c_transfer_complete(uint8_t i2c_number, int result)
{
  (void)i2c_number;
  (void)result;
}

#endif //defined(HW_CNF_IMU_SENSOR_TYPE)
