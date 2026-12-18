/***************************************************************************//**
 * @file sl_tick.h
 * @brief Tick counter conversion API.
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
#ifndef SL_TICK_H
#define SL_TICK_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdint.h>

// Macros ----------------------------------------------------------------------
// Type definitions ------------------------------------------------------------
// Global variables ------------------------------------------------------------
// Function prototypes ---------------------------------------------------------

/***************************************************************************//**
 * @brief Return the current system tick count.
 *
 * @return Current tick count.
 ******************************************************************************/
uint32_t sl_tick_get(void);

/***************************************************************************//**
 * @brief Convert milliseconds to system ticks.
 *
 * @param[in] ms Duration in milliseconds.
 * @return Equivalent duration in system ticks.
 ******************************************************************************/
uint32_t sl_tick_from_ms_to_ticks(uint32_t ms);

/***************************************************************************//**
 * @brief Convert system ticks to milliseconds.
 *
 * @param[in] ticks Duration in system ticks.
 * @return Equivalent duration in milliseconds.
 ******************************************************************************/
uint32_t sl_tick_from_ticks_to_ms(uint32_t ticks);

#ifdef __cplusplus
}
#endif
#endif /* SL_TICK_H */
