/***************************************************************************//**
 * @file
 * @brief Voice transmission header
 * @ingroup ble_remote_transmitter
 *******************************************************************************
 * # License
 * <b>Copyright 2020 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * SPDX-License-Identifier: Zlib
 *
 * The licensor of this software is Silicon Laboratories Inc.
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 *
 ******************************************************************************/
#ifndef VOICE_H
#define VOICE_H

#include <stdbool.h>
#include <stdint.h>

/***************************************************************************//**
 * @brief Supported voice transmission sample rates.
 ******************************************************************************/
typedef enum {
  sr_8k = 8,    ///< 8 kHz sample rate.
  sr_16k = 16,  ///< 16 kHz sample rate.
} sample_rate_t;

/***************************************************************************//**
 * @brief Initialize the voice module and microphone resources.
 *
 * @return 0 on success, negative errno on failure.
 ******************************************************************************/
int voice_init(void);

/***************************************************************************//**
 * @brief Deinitialize the voice module and release microphone resources.
 *
 * @return 0 on success.
 ******************************************************************************/
int voice_deinit(void);

/***************************************************************************//**
 * Voice cyclic main function.
 ******************************************************************************/
void voice_cyclic(void);

/***************************************************************************//**
 * @brief Start voice transmission from the microphone over BLE.
 *
 * @return 0 on success, negative errno on failure.
 ******************************************************************************/
int voice_stream_start(void);

/***************************************************************************//**
 * @brief Stop voice transmission and release the microphone.
 *
 * @return 0 on success, negative errno if streaming was not active.
 ******************************************************************************/
int voice_stream_stop(void);

/***************************************************************************//**
 * Check if local voice-control is compiled into the firmware.
 * @return true if local voice-control support is available, false otherwise.
 ******************************************************************************/
bool voice_ai_is_supported(void);

/***************************************************************************//**
 * Check if local voice-control is enabled at runtime.
 * @return true if local voice-control is enabled, false otherwise.
 ******************************************************************************/
bool voice_ai_is_enabled(void);

/***************************************************************************//**
 * Check whether local voice-control sampling is active.
 * @return true if local voice-control is running, false otherwise.
 ******************************************************************************/
bool voice_ai_is_running(void);

/***************************************************************************//**
 * Enable or disable local voice-control at runtime.
 *
 * @param[in] enable true to enable, false to disable.
 * @return 0 on success, negative errno on failure.
 ******************************************************************************/
int voice_ai_set_enabled(bool enable);

/***************************************************************************//**
 * Called when local voice-control detects a keyword.
 *
 * @param[in] category Category/class index.
 * @param[in] score    Confidence score.
 * @param[in] label    Category label string.
 ******************************************************************************/
typedef void (*voice_ai_detection_callback_t)(int category, uint8_t score, const char *label);

/***************************************************************************//**
 * Set the callback invoked when local voice-control detects a keyword.
 *
 * @param[in] callback User callback invoked on keyword detection.
 ******************************************************************************/
void voice_ai_set_detection_callback(voice_ai_detection_callback_t callback);

/***************************************************************************//**
 * @brief Start local voice-control listening.
 *
 * @return 0 on success, negative errno on failure.
 ******************************************************************************/
int voice_ai_start(void);

/***************************************************************************//**
 * @brief Stop local voice-control listening.
 *
 * @return 0 on success, negative errno on failure.
 ******************************************************************************/
int voice_ai_stop(void);

/***************************************************************************//**
 * Check if voice transmission is active.
 * @return true if voice transmission is active, false otherwise.
 ******************************************************************************/
bool voice_is_recording(void);

/***************************************************************************//**
 * Setter for configuration setting sample rate.
 *
 * @param[in] sample_rate Sample rate to be used, see \ref sample_rate_t.
 ******************************************************************************/
void voice_set_sample_rate(sample_rate_t sample_rate);

/***************************************************************************//**
 * Setter for configuration setting channels.
 *
 * @param[in] channels Number of audio channels to use.
 ******************************************************************************/
void voice_set_channels(uint8_t channels);

/***************************************************************************//**
 * Setter for configuration setting filter status.
 *
 * @param[in] status Enable (true) or disable (false) the biquad filter.
 ******************************************************************************/
void voice_set_filter_enable(bool status);

/***************************************************************************//**
 * Setter for configuration setting encoding status.
 *
 * @param[in] status Enable (true) or disable (false) the ADPCM encoder.
 ******************************************************************************/
void voice_set_encoding_enable(bool status);

/***************************************************************************//**
 * @brief Sets the usage status of the left microphone.
 * @param[in] status True to use the left microphone, false to use the right.
 ******************************************************************************/
void voice_set_mic_use_left(bool status);

/***************************************************************************//**
 * @brief Configures the microphone delay.
 * @param[in] delay Delay value written to the microphone configuration.
 ******************************************************************************/
void voice_set_mic_delay(uint8_t delay);

#endif // VOICE_H
