/***************************************************************************//**
 * @file sl_buzzer_pattern.h
 * @brief Public buzzer pattern types and pre-defined pattern declarations.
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
#ifndef SL_BUZZER_PATTERN_H
#define SL_BUZZER_PATTERN_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>

// Macros ----------------------------------------------------------------------
// Type definitions ------------------------------------------------------------
/// One tone; LDMA descriptors point at `top` and `oc`.
typedef struct {
  uint16_t top;  ///< TIMER TOP (PWM frequency).
  uint16_t oc;   ///< OC compare (duty cycle).
} sl_buzzer_tone_data_t;

/// Pattern handle.
typedef struct {
  const void *head; ///< LDMA chain of TOPB/OCB tone pairs that halts at the last OCB.
  void *tail; //< Points at the last OCB so `sl_buzzer_play()` can alter it.
  const sl_buzzer_tone_data_t *data;  ///< First tone, used to prime the timer.
} sl_buzzer_pattern_t;

// Global variables ------------------------------------------------------------
/// Buzzer pattern for finding the remote.
extern const sl_buzzer_pattern_t sl_buzzer_pattern_find_my_remote;

// Function prototypes ---------------------------------------------------------

#ifdef __cplusplus
}
#endif
#endif /* SL_BUZZER_PATTERN_H */
