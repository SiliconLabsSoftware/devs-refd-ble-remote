/***************************************************************************//**
 * @file sl_buzzer_internal.h
 * @brief Internal definitions shared between sl_buzzer.c and sl_buzzer_pattern.c.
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
#ifndef SL_BUZZER_INTERNAL_H
#define SL_BUZZER_INTERNAL_H
#ifdef __cplusplus
extern "C" {
#endif
#include "sl_clock_manager_oscillator_config.h"

// Macros ----------------------------------------------------------------------
#define BUZZER_CAT3_(a, b, c)  a##b##c
#define BUZZER_CAT3(a, b, c)   BUZZER_CAT3_(a, b, c)

/// Preferred buzzer-timer clock frequency.
#define BUZZER_TIMER_FREQ_HZ  (SL_CLOCK_MANAGER_HFXO_FREQ / 2)

/// Resolved TIMER instance pointer (e.g. TIMER0) used by the buzzer driver.
#define BUZZER_TIMER           BUZZER_CAT3(TIMER, HW_CNF_BUZZER_TIMER_NUM, )
/// OC channel index used to drive the buzzer GPIO.
#define BUZZER_OC_NBR          0u
/// TOP value used for "silence" tones; gives the slowest UFOF tick that still
/// fits a 16-bit TOP, so silence durations measure off the slowest PWM cycle.
#define BUZZER_SILENCE_TOP     (UINT16_MAX)
/// Maximum xferCnt that fits in the 11-bit LDMA descriptor field.
#define BUZZER_MAX_XFER_CNT    2047u

// Type definitions ------------------------------------------------------------
// Global variables ------------------------------------------------------------
// Function prototypes ---------------------------------------------------------

#ifdef __cplusplus
}
#endif
#endif /* SL_BUZZER_INTERNAL_H */
