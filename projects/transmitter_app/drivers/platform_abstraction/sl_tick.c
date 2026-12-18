/***************************************************************************//**
 * @file sl_tick.c
 * @brief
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
#include "sl_tick.h"
#include "sl_sleeptimer.h"

// Macros ----------------------------------------------------------------------
// Private type definitions ----------------------------------------------------
// Private function prototypes -------------------------------------------------
// Private variables -----------------------------------------------------------
// Function definitions --------------------------------------------------------
uint32_t sl_tick_get(void)
{
  return sl_sleeptimer_get_tick_count();
}

uint32_t sl_tick_from_ms_to_ticks(uint32_t ms)
{
  uint32_t ticks = ms;
  sl_sleeptimer_ms32_to_tick(ms, &ticks);
  return ticks;
}

uint32_t sl_tick_from_ticks_to_ms(uint32_t ticks)
{
  return sl_sleeptimer_tick_to_ms(ticks);
}
