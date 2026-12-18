/***************************************************************************//**
 * @file sl_acc_passive.c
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
#include <errno.h>
#include "assert.h"
#include "em_cmu.h"
#include "em_gpio.h"
#include "sl_gpio.h"
#include "sl_common.h"
#include "sl_system_config.h"

// Macros ----------------------------------------------------------------------
// Private type definitions ----------------------------------------------------
// Private function prototypes -------------------------------------------------
static void passive_on_gpioint(uint8_t interrupt_number, void *context);

// Private variables -----------------------------------------------------------
static int32_t passive_int_number = SL_GPIO_INTERRUPT_UNAVAILABLE;

// Function definitions --------------------------------------------------------
void sli_acc_init_io_passive(void)
{
  CMU_ClockEnable(cmuClock_GPIO, true);

  const sl_gpio_t gpio = {
    .port = SYS_CNF_ACC_PASSIVE_INT_PORT,
    .pin = SYS_CNF_ACC_PASSIVE_INT_PIN
  };
  sl_gpio_configure_wakeup_em4_interrupt(&gpio, &passive_int_number, false, passive_on_gpioint, NULL);
  GPIO_PinModeSet(SYS_CNF_ACC_PASSIVE_INT_PORT, SYS_CNF_ACC_PASSIVE_INT_PIN, gpioModeInput, 1); //The API above set pull-up/down but it is not needed
  SL_ASSERT(passive_int_number != SL_GPIO_INTERRUPT_UNAVAILABLE, "Failed to configure passive sensor interrupt pin!");
  passive_int_number += _GPIO_EM4WUEN_EM4WUEN_SHIFT;
}

void sli_acc_init_device_passive(void)
{
}

void sli_acc_deinit_passive(void)
{
}

int sli_acc_get_acceleration_passive(int32_t *x_ug, int32_t *y_ug, int32_t *z_ug)
{
  (void)x_ug;
  (void)y_ug;
  (void)z_ug;
  return -ENOTSUP;
}

int sli_acc_set_thresholds_passive(uint32_t x_ug, uint32_t y_ug, uint32_t z_ug)
{
  (void)x_ug;
  (void)y_ug;
  (void)z_ug;
  return -ENOTSUP;
}

void sli_acc_interrupt_enable_passive(void)
{
  GPIO_IntClear(1 << passive_int_number);
  GPIO_IntEnable(1 << passive_int_number);
}

void sli_acc_interrupt_disable_passive(void)
{
  GPIO_IntDisable(1 << passive_int_number);
}

void sli_acc_interrupt_clear_passive(void)
{
  // Re-arms the sensor: a passive tilt switch has no internal status to clear,
  // the IRQ line is auto-disabled in the handler so we re-enable it here.
  GPIO_IntClear(1 << passive_int_number);
  GPIO_IntEnable(1 << passive_int_number);
}

SL_WEAK void sli_acc_on_threshold_reached_event_passive(void)
{
}

static void passive_on_gpioint(uint8_t interrupt_number, void *context)
{
  (void)interrupt_number;
  (void)context;
  // Self-disable to avoid extensive IRQ servicing while the switch bounces.
  // Re-armed only via sli_acc_interrupt_clear_passive().
  GPIO_IntDisable(1 << passive_int_number);
  sli_acc_on_threshold_reached_event_passive();
}
