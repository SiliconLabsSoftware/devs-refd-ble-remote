/***************************************************************************//**
 * @file
 * @brief ADPCM encoder
 * @ingroup ble_remote_common
 *******************************************************************************
 * # License
 * <b>Copyright 2018 Silicon Laboratories Inc. www.silabs.com</b>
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
#ifndef ADPCM_H_
#define ADPCM_H_
#include <stdint.h>

/*******************************************************************************
 * Macros
 ******************************************************************************/
 #define ADPCM_HEADER_SIZE               8

/*******************************************************************************
 * Type Definitions
 ******************************************************************************/
typedef struct {
  uint8_t seq_counter;                  /**< Sequence counter for the ADPCM stream */
  int8_t step;                         /**< Index into adpcmStepTable */
  int16_t predictedSample;             /**< Last predicted sample */
} adpcm_state_t;

typedef struct {
  adpcm_state_t comprStateCurrent;     /**< Compression current state */
} adpcm_t;

typedef struct {
  uint8_t ch_count;
  adpcm_t *adpcm_list;
} adpcm_context_t;

/**
 * @brief Initialize ADPCM state.
 *
 * @param[in] ctx Pointer to the ADPCM context.
 */
void ADPCM_init(adpcm_context_t *ctx);

/**
 * @brief Encode buffer.
 *
 * @param[in] ctx Pointer to the ADPCM context.
 * @param[in] in Audio samples to be encoded.
 * @param[in] out Encoded audio samples.
 * @param[in] n_frames Number of samples to process per channel.
 */
void ADPCM_encode(adpcm_context_t *ctx, int16_t *in, uint8_t* out, uint32_t n_frames);

/**
 * @brief Decode ADPCM-encoded audio buffer to PCM samples.
 *
 * This function decodes an input buffer of ADPCM-encoded audio data into
 * 16-bit PCM samples for the specified number of frames and channels.
 * The ADPCM context maintains the state for each channel.
 *
 * @param[in,out] ctx      Pointer to the ADPCM context (holds state for each channel).
 * @param[in]     in       Pointer to input buffer containing ADPCM-encoded data.
 * @param[out]    out      Pointer to output buffer for decoded 16-bit PCM samples.
 * @param[in]     n_frames Number of PCM samples to decode per channel.
 */
void ADPCM_decode(adpcm_context_t *ctx, uint8_t *in, int16_t *out, uint32_t n_frames);

/**
 * @brief Save the current ADPCM state to a buffer.
 *
 * This function stores the current ADPCM step and predicted sample for each channel
 * into the provided output buffer. This is useful for resuming decoding later.
 *
 * @param[in]  ctx Pointer to the ADPCM context.
 * @param[out] out Pointer to the buffer where the state will be saved.
 */
void ADPCM_save_state(adpcm_context_t *ctx, uint8_t *out);

/**
 * @brief Load the ADPCM state from a buffer.
 *
 * This function restores the ADPCM step and predicted sample for each channel
 * from the provided input buffer. This is useful for resuming decoding from a saved state.
 *
 * @param[in,out] ctx Pointer to the ADPCM context.
 * @param[in]     in  Pointer to the buffer containing the saved state.
 */
void ADPCM_load_state(adpcm_context_t *ctx, const uint8_t *in);

#endif /* ADPCM_H_ */
