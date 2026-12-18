/***************************************************************************//**
 * @file sl_imu_types.h
 * @brief Public IMU sample and configuration types.
 * @ingroup ble_remote_transmitter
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
#ifndef SL_IMU_TYPES_H
#define SL_IMU_TYPES_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>

// Macros ----------------------------------------------------------------------
// Type definitions ------------------------------------------------------------

/**
 * @brief A single time-aligned gyroscope + accelerometer sample.
 */
typedef struct {
  int16_t gx; /**< @brief Raw X-axis angular-rate sample. */
  int16_t gy; /**< @brief Raw Y-axis angular-rate sample. */
  int16_t gz; /**< @brief Raw Z-axis angular-rate sample. */
  int16_t ax; /**< @brief Raw X-axis acceleration sample. */
  int16_t ay; /**< @brief Raw Y-axis acceleration sample. */
  int16_t az; /**< @brief Raw Z-axis acceleration sample. */
} sl_imu_sample_t;

/**
 * @brief Immutable BLE-exposed IMU configuration.
 */
typedef struct {
  uint16_t sample_rate_hz; /**< @brief Shared accelerometer/gyro output data rate. */
  uint16_t accel_scale_g;  /**< @brief Accelerometer full-scale setting in g. */
  uint16_t gyro_scale_dps; /**< @brief Gyroscope full-scale setting in dps. */
} sl_imu_config_t;

// Global variables ------------------------------------------------------------
// Function prototypes ---------------------------------------------------------

#ifdef __cplusplus
}
#endif
#endif /* SL_IMU_TYPES_H */
