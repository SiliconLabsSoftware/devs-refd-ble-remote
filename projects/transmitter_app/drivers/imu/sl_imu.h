/***************************************************************************//**
 * @file sl_imu.h
 * @brief IMU sampling and motion detection API.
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
#ifndef SL_IMU_H
#define SL_IMU_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdbool.h>
#include "sl_imu_types.h"

// Macros ----------------------------------------------------------------------
// Type definitions ------------------------------------------------------------
// Global variables ------------------------------------------------------------
// Function prototypes ---------------------------------------------------------

/**
 * @brief Cyclic process function for the IMU driver.
 *
 * Drives state machines that would otherwise need blocking waits (e.g. reset
 * settle, FIFO drain, sampling start/stop) and dispatches asynchronous batch
 * delivery to the user callback. Must be called periodically from the main
 * loop.
 */
void sl_imu_process(void);

/**
 * @brief Initialize the IMU I/O resources (I2C bus, INT GPIO).
 *
 * Must be called before @ref sl_imu_init_device().
 */
void sl_imu_init_io(void);

/**
 * @brief Initialize the IMU device.
 *
 * Powers up the IMU rail, verifies the WHO_AM_I register and applies the
 * static configuration defined in @p sl_system_config.h.
 *
 * @note Call after @ref sl_imu_init_io().
 */
void sl_imu_init_device(void);

/**
 * @brief Power down and de-initialize the IMU device.
 *
 * @note After deinit, @ref sl_imu_init_device() must be called again before
 *       the IMU can be used.
 */
void sl_imu_deinit(void);

/**
 * @brief Get the current acceleration values from the IMU (blocking).
 *
 * @param x_ug Pointer to store X axis acceleration in micro-g (ug).
 * @param y_ug Pointer to store Y axis acceleration in micro-g (ug).
 * @param z_ug Pointer to store Z axis acceleration in micro-g (ug).
 * @return 0 on success, negative errno on failure.
 */
int sl_imu_get_acceleration(int32_t *x_ug, int32_t *y_ug, int32_t *z_ug);

/**
 * @brief Get the current angular rate values from the IMU gyroscope (blocking).
 *
 * @param x_udps Pointer to store X axis angular rate in micro degrees-per-second.
 * @param y_udps Pointer to store Y axis angular rate in micro degrees-per-second.
 * @param z_udps Pointer to store Z axis angular rate in micro degrees-per-second.
 * @return 0 on success, negative errno on failure.
 */
int sl_imu_get_angular_rate(int32_t *x_udps, int32_t *y_udps, int32_t *z_udps);

/**
 * @brief Get the active IMU sampling/scaling configuration.
 *
 * @param config Pointer to the destination config structure.
 * @return 0 on success, negative errno on failure.
 */
int sl_imu_get_config(sl_imu_config_t *config);

/**
 * @brief Configure IMU acceleration thresholds for motion/wake-up detection.
 *
 * When the acceleration on any axis exceeds the corresponding threshold an
 * interrupt is generated and @ref sl_imu_on_threshold_reached_event() is
 * invoked.
 *
 * @param x_ug Threshold for X axis in ug.
 * @param y_ug Threshold for Y axis in ug.
 * @param z_ug Threshold for Z axis in ug.
 * @return 0 on success, negative errno on failure.
 */
int sl_imu_set_thresholds(uint32_t x_ug, uint32_t y_ug, uint32_t z_ug);

/**
 * @brief Weakly defined user callback for IMU threshold events.
 *
 * Called when the configured acceleration threshold is exceeded on any axis.
 * The user may override this function to react to the event.
 */
void sl_imu_on_threshold_reached_event(void);

/**
 * @brief Start asynchronous IMU sample collection from the FIFO.
 *
 * Sampling begins immediately. Batches of samples are delivered through the
 * weak @p sl_imu_on_sample_batch_event(). Motion-triggered sampling obeys
 * @p SYS_CNF_IMU_INACTIVITY_TIMEOUT_MS and auto-stops after that many
 * milliseconds of idle (no above-threshold motion). An explicit caller-started
 * sampling session runs until @p sl_imu_sampling_stop() or
 * @p sl_imu_sampling_enable(false).
 *
 * @note Sampling must be enabled via @ref sl_imu_sampling_enable() first;
 *       this call returns -ENODEV when sampling is disabled or the IMU has
 *       been de-initialized.
 *
 * @return 0 on success, negative errno on failure.
 */
int sl_imu_sampling_start(void);

/**
 * @brief Stop asynchronous IMU sample collection.
 *
 * @return 0 on success, negative errno on failure.
 */
int sl_imu_sampling_stop(void);

/**
 * @brief Enable or disable IMU sampling availability.
 *
 * While disabled, @ref sl_imu_sampling_start() and @ref sl_imu_sampling_stop()
 * are inhibited and return an error. Depending on the platform, disabling may
 * additionally place the IMU into a low-power state.
 *
 * @param enable true to allow sampling, false to inhibit it.
 * @return 0 on success, negative errno on failure.
 */
int sl_imu_sampling_enable(bool enable);

/**
 * @brief Check whether IMU sample collection is currently active.
 *
 * @return true if sampling has been started and not yet stopped, false otherwise.
 */
bool sl_imu_sampling_is_active(void);

/**
 * @brief Check whether IMU sampling is currently enabled.
 *
 * @return true if sampling is enabled, false if it has been inhibited via
 *         @ref sl_imu_sampling_enable().
 */
bool sl_imu_sampling_is_enabled(void);

/**
 * @brief API for external accelerometer activity.
 *
 * Called when the external accelerometer reports activity.
 * Used to re-init the IMU after it has been disabled by the auto-disable feature.
 */
void sl_imu_on_external_accelerometer_activity(void);

/**
 * @brief Weakly defined batch callback for @ref sl_imu_sampling_start().
 *
 * Called by the IMU driver when a new batch of samples has been read
 * (typically out of the IMU FIFO). The user may override.
 *
 * @param samples Pointer to a contiguous array of samples. The buffer is owned
 *                by the driver and must not be retained past the callback.
 * @param count   Number of valid samples in @p samples.
 */
void sl_imu_on_sample_batch_event(const sl_imu_sample_t *samples, uint16_t count);

/**
 * @brief Notify the IMU driver that an asynchronous I2C transfer has completed.
 *
 * Must be called from the platform's `sl_i2c_transfer_complete` strong override
 * (typically in the application's callback module) so the IMU driver can finish
 * processing FIFO reads it issued through @ref sl_i2c_transfer_async.
 *
 * @param i2c_number Index of the I2C peripheral that completed.
 * @param result     Transfer result code (0 on success, negative on error).
 */
void sl_imu_on_i2c_transfer_complete(uint8_t i2c_number, int result);

#ifdef __cplusplus
}
#endif
#endif /* SL_IMU_H */
