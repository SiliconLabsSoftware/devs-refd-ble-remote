/***************************************************************************//**
 * @file sl_buzzer.h
 * @brief Optional PWM buzzer driver (TIMER + LDMA driven, non-blocking).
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
#ifndef SL_BUZZER_H
#define SL_BUZZER_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdbool.h>
#include <stdint.h>
#include "sl_buzzer_pattern.h"

// Macros ----------------------------------------------------------------------
#define SL_BUZZER_REPEAT_COUNT_INFINITE 0

// Type definitions ------------------------------------------------------------
// Function prototypes ---------------------------------------------------------

/***************************************************************************//**
 * @brief Initialize the buzzer driver.
 *
 * Configures the PWM timer, GPIO route, and allocates an LDMA channel. The
 * timer is left disabled until the first play. Safe to call multiple times.
 *
 * @return 0 on success, or a negative error code on failure.
 ******************************************************************************/
int sl_buzzer_init(void);

/***************************************************************************//**
 * @brief Play a pattern (non-blocking).
 *
 * Hands a pre-built pattern to the module and plays it non-blocking.
 * The pattern data must remain valid until playback ends.
 *
 * @param[in] pattern      Pattern to play.
 * @param[in] play_count   Number of times to play the pattern. 0 = infinite.
 *
 * @return 0 on success, or a negative error code on failure.
 ******************************************************************************/
int sl_buzzer_play(const sl_buzzer_pattern_t *pattern, uint8_t play_count);

/***************************************************************************//**
 * @brief Stop any ongoing playback and silence the output.
 *
 * Safe to call when no playback is active.
 *
 * @return 0 on success, or a negative error code on failure.
 ******************************************************************************/
int sl_buzzer_stop(void);

#ifdef __cplusplus
}
#endif
#endif /* SL_BUZZER_H */
