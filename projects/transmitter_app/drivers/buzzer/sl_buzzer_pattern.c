/***************************************************************************//**
 * @file sl_buzzer_pattern.c
 * @brief Pre-defined buzzer patterns (LDMA descriptor chains + tone data).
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
#include <stdint.h>
#include "assert.h"
#include "em_ldma.h"
#include "sli_buzzer_internal.h"
#include "sl_buzzer_pattern.h"
#include "sl_system_config.h"

// Macros ----------------------------------------------------------------------
// Silence is timed off the slowest 16-bit-TOP PWM cycle.
#define BUZZER_SILENCE_HZ      (BUZZER_TIMER_FREQ_HZ / ((uint32_t)BUZZER_SILENCE_TOP + 1u))
#define BUZZER_TOP(f)          ((f) ? ((BUZZER_TIMER_FREQ_HZ / (f)) - 1u) : (uint32_t)BUZZER_SILENCE_TOP)
#define BUZZER_OC(f, d)        ((f) ? (((BUZZER_TIMER_FREQ_HZ / (f)) * (d)) / 100u) : 0u)
#define BUZZER_UFOF_HZ(f)      ((f) ? (uint32_t)(f) : BUZZER_SILENCE_HZ)
#define BUZZER_RAW_CNT(f, ms)  (((uint32_t)(ms) * BUZZER_UFOF_HZ(f)) / 1000u)
// Compile-time bounds check usable inside a constant initializer: evaluates to
// 0 when `cond` is false, and to a negative-width bitfield (build error) when
// true. Saturating xferCnt at runtime would silently distort pattern timing.
#define BUZZER_BUILD_ASSERT(cond) ((int)sizeof(struct { int : (-!!(cond)); }))
#define BUZZER_XFER_CNT(f, ms)                                        \
  (BUZZER_BUILD_ASSERT(BUZZER_RAW_CNT(f, ms) == 0u)                   \
   + BUZZER_BUILD_ASSERT(BUZZER_RAW_CNT(f, ms) > BUZZER_MAX_XFER_CNT) \
   + BUZZER_RAW_CNT(f, ms))

/// One tone entry in a buzzer data array.
#define BUZZER_TONE(freq_hz, duty_pct) \
  { BUZZER_TOP(freq_hz), BUZZER_OC(freq_hz, duty_pct) }

// Per-tone descriptor pair. Hand-rolled (rather than reusing
// LDMA_DESCRIPTOR_LINKREL_M2P_BYTE) because the chain's last descriptor needs
// link/linkAddr/doneIfs that are conditional on `is_last`.
#define BUZZER_TOPB_DESCR(data_arr, idx) {                 \
    .xfer = {                                              \
      .structType  = ldmaCtrlStructTypeXfer,               \
      .xferCnt     = 0,                                    \
      .blockSize   = ldmaCtrlBlockSizeUnit1,               \
      .reqMode     = ldmaCtrlReqModeBlock,                 \
      .srcInc      = ldmaCtrlSrcIncOne,                    \
      .dstInc      = ldmaCtrlDstIncNone,                   \
      .size        = ldmaCtrlSizeHalf,                     \
      .srcAddrMode = ldmaCtrlSrcAddrModeAbs,               \
      .dstAddrMode = ldmaCtrlDstAddrModeAbs,               \
      .srcAddr     = (uint32_t) &(data_arr)[idx].top,      \
      .dstAddr     = (uint32_t) &BUZZER_TIMER->TOPB,       \
      .linkMode    = ldmaLinkModeRel,                      \
      .link        = 1,                                    \
      .linkAddr    = LDMA_DESCRIPTOR_NON_EXTEND_SIZE_WORD, \
    }                                                      \
}

#define BUZZER_OCB_DESCR(data_arr, idx, freq_hz, dur_ms, is_last) {          \
    .xfer = {                                                                \
      .structType  = ldmaCtrlStructTypeXfer,                                 \
      .xferCnt     = BUZZER_XFER_CNT(freq_hz, dur_ms) - 1u,                  \
      .blockSize   = ldmaCtrlBlockSizeUnit1,                                 \
      .reqMode     = ldmaCtrlReqModeBlock,                                   \
      .srcInc      = ldmaCtrlSrcIncNone,                                     \
      .dstInc      = ldmaCtrlDstIncNone,                                     \
      .size        = ldmaCtrlSizeHalf,                                       \
      .srcAddrMode = ldmaCtrlSrcAddrModeAbs,                                 \
      .dstAddrMode = ldmaCtrlDstAddrModeAbs,                                 \
      .srcAddr     = (uint32_t) &(data_arr)[idx].oc,                         \
      .dstAddr     = (uint32_t) &BUZZER_TIMER->CC[BUZZER_OC_NBR].OCB,        \
      .linkMode    = ldmaLinkModeRel,                                        \
      .link        = (is_last) ? 0u : 1u,                                    \
      .linkAddr    = (is_last) ? 0 : (LDMA_DESCRIPTOR_NON_EXTEND_SIZE_WORD), \
    }                                                                        \
}

/// One tone in the descriptor chain. `is_last` is a compile-time constant
/// expression that flips the chain-terminator bits in the OCB descriptor.
#define BUZZER_DESCR_PAIR(data_arr, idx, freq_hz, dur_ms, is_last) \
  BUZZER_TOPB_DESCR(data_arr, idx),                                \
  BUZZER_OCB_DESCR(data_arr, idx, freq_hz, dur_ms, is_last)

// Per-row emitters consumed by SL_BUZZER_PATTERN_DEFINE.
// `arr` is the data array name (forwarded by SL_BUZZER_PATTERN_DEFINE so the
// tone-list rows don't need to repeat it); the tone emitter ignores it.
#define _BUZZER_TONE_EMIT(arr, idx, f, d, ms)  BUZZER_TONE(f, d),
#define _BUZZER_DESCR_EMIT(arr, idx, f, d, ms) \
  BUZZER_DESCR_PAIR(arr, idx, f, ms,           \
                    ((idx) == (sizeof(arr) / sizeof((arr)[0]) - 1u))),

/// Stamp out a pattern's tone-data array, descriptor chain, length check
/// and public handle from a single `<name>_TONES(X, A)` list macro.
#define SL_BUZZER_PATTERN_DEFINE(name, tone_name)                                   \
  static const sl_buzzer_tone_data_t name##_data[] = {                              \
    tone_name(_BUZZER_TONE_EMIT, name##_data)                                       \
  };                                                                                \
  static LDMA_Descriptor_t name##_descr[] = {                                       \
    tone_name(_BUZZER_DESCR_EMIT, name##_data)                                      \
  };                                                                                \
  const sl_buzzer_pattern_t sl_buzzer_pattern_##name = {                            \
    .head = name##_descr,                                                           \
    .tail = &name##_descr[(sizeof(name##_descr) / sizeof((name##_descr)[0])) - 1u], \
    .data = name##_data,                                                            \
  }

// Pattern definitions ---------------------------------------------------------
// How to add a new pattern:
//  1. Declare it in sl_buzzer_pattern.h:
//       extern const sl_buzzer_pattern_t sl_buzzer_pattern_<name>;
//  2. Below, define the tone list once and instantiate the pattern:
//       #define <name>_TONES(X, A)
//         X(A, 0, freq_hz, duty_pct, dur_ms)
//         X(A, 1, ...)
//         ...
//         X(A, N-1, ...)
//       SL_BUZZER_PATTERN_DEFINE(<name>);

#if HW_CNF_BUZZER_PRESENT
// 3 short chirps then a gap; ~1.2 s per repeat
#define FIND_MY_REMOTE_TONES(X, A)                \
  X(A, 0, HW_CNF_BUZZER_NOMINAL_FREQ_HZ, 50, 100) \
  X(A, 1, 0, 0, 100)                              \
  X(A, 2, HW_CNF_BUZZER_NOMINAL_FREQ_HZ, 50, 100) \
  X(A, 3, 0, 0, 100)                              \
  X(A, 4, HW_CNF_BUZZER_NOMINAL_FREQ_HZ, 50, 100) \
  X(A, 5, 0, 0, 700)
SL_BUZZER_PATTERN_DEFINE(find_my_remote, FIND_MY_REMOTE_TONES);
#else
const sl_buzzer_pattern_t sl_buzzer_pattern_find_my_remote;
#endif
// Function definitions --------------------------------------------------------
