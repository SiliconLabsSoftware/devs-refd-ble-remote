/***************************************************************************//**
 * @file sl_drv_mic.h
 * @brief Microphone capture driver API.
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
#ifndef SL_DRV_MIC_H
#define SL_DRV_MIC_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>
#include <stdbool.h>
#include "sl_drv_mic_wake.h"

// Macros ----------------------------------------------------------------------
// Type definitions ------------------------------------------------------------
typedef struct {
  uint32_t sample_rate;  ///< Sample rate delivered to the callback, in Hz
  uint32_t frames;       ///< Number of audio frames to receive before the callback is called
  void *buffer;          ///< Pointer to the sample buffer. 16-bit channel data is stored consecutively, starting with ch0. The buffer must hold two frame blocks for the configured channels and decimation factor.
  uint32_t buffer_size;  ///< Size of the sample buffer in bytes
  uint8_t channels;      ///< Number of audio channels (1 or 2)
  uint8_t decimation_factor; ///< Capture-rate multiplier; 1 disables decimation
  bool use_left_mic;     ///< Use left microphone (only relevant for mono mode)
  uint8_t delay;         ///< Delay on microphone (corresponds to DLYMUXSEL in PDM CFG1 register)
} sl_drv_mic_config_t;

/***************************************************************************//**
 * @brief Callback function indicating that the sample buffer is ready.
 *
 * @param[in] buffer Pointer to the sample buffer.
 * @param[in] frames Number of audio frames in the sample buffer.
 ******************************************************************************/
typedef void (*sl_drv_mic_buffer_ready_callback_t)(const void *buffer, uint32_t frames);

// Global variables ------------------------------------------------------------
// Function prototypes ---------------------------------------------------------

/***************************************************************************//**
 * @brief Initialize the microphone driver.
 *
 * @return 0 on success, negative errno on failure.
 ******************************************************************************/
int sl_drv_mic_init(void);

/***************************************************************************//**
 * @brief Read samples from the microphone into a buffer continuously.
 * @details
 *    This function starts microphone sampling and uses the buffer in a
 *    ping-pong manner. One half of the buffer is sampled while the other half
 *    is available to the application callback.
 *
 * @warning Shall be used only when wake configuration is finished
 *          (@ref sl_drv_mic_wake_is_configuration_ongoing).
 *
 * @param[in] config
 *    Microphone configuration. The buffer must be large enough for two
 *    callback-sized blocks, including channels and decimation.
 * @param[in] callback
 *    Callback invoked when @p frames audio frames are ready.
 *
 * @return 0 on success, negative errno on failure.
 ******************************************************************************/
int sl_drv_mic_start(const sl_drv_mic_config_t *const config,
                     sl_drv_mic_buffer_ready_callback_t callback);

/***************************************************************************//**
 * @brief Stop the microphone sampling.
 *
 * @return 0 on success, negative errno if sampling was not running.
 ******************************************************************************/
int sl_drv_mic_stop(void);

/***************************************************************************//**
 * @brief Returns whether the microphone sampling is running.
 * @return true after a successful @ref sl_drv_mic_start until
 *         @ref sl_drv_mic_stop is called, false otherwise.
 ******************************************************************************/
bool sl_drv_mic_is_running(void);

#ifdef __cplusplus
}
#endif
#endif /* SL_DRV_MIC_H */
