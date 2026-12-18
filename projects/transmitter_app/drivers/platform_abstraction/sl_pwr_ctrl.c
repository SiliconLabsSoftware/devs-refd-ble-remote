/***************************************************************************//**
 * @file sl_pwr_ctrl.c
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
// Private type definitions ----------------------------------------------------
// Private function prototypes -------------------------------------------------
// Private variables -----------------------------------------------------------
// Function definitions --------------------------------------------------------
#include "assert.h"
#include "em_cmu.h"
#include "em_gpio.h"
#include "sl_atomic.h"
#include "sl_pwr_ctrl.h"
#include "../sl_system_config.h"

// Macros ----------------------------------------------------------------------
#if defined(HW_CNF_MIC_IO_ENABLE_PORT) && defined(HW_CNF_MIC_IO_ENABLE_PIN)
  #define PWR_CTRL_DEFINED_MIC_CTRL 1
#endif
#if defined(HW_CNF_SS_PWR_CTRL_IO_PORT) && defined(HW_CNF_SS_PWR_CTRL_IO_PIN)
  #define PWR_CTRL_DEFINED_MIC_BAT_CTRL 1
#endif
#if defined(HW_CNF_SS_PWR_CTRL_IMU_I2C_PORT) && defined(HW_CNF_SS_PWR_CTRL_IMU_I2C_PIN)  \
  && defined(HW_CNF_SS_PWR_CTRL_MIC_PWR_PORT) && defined(HW_CNF_SS_PWR_CTRL_MIC_PWR_PIN) \
  && defined(HW_CNF_SS_PWR_CTRL_BOOST_EN_PORT) && defined(HW_CNF_SS_PWR_CTRL_BOOST_EN_PIN)
  #define PWR_CTRL_DEFINED_MIC_BAT_LED_BUZZER_IMU_CTRL 1
#endif
#if (PWR_CTRL_DEFINED_MIC_CTRL + PWR_CTRL_DEFINED_MIC_BAT_CTRL + PWR_CTRL_DEFINED_MIC_BAT_LED_BUZZER_IMU_CTRL) > 1
  #error "Maximum 1 power control configuration is supported!"
#endif

// Private type definitions ----------------------------------------------------
typedef struct {
  int32_t enabled_count;
  const uint8_t port;
  const uint8_t pin;
} pwr_ctrl_context_t;

// Private function prototypes -------------------------------------------------
static inline void pwr_ctrl_apply_new_state(pwr_ctrl_context_t *const ctx, bool enable);

// Private variables -----------------------------------------------------------
#if PWR_CTRL_DEFINED_MIC_CTRL
static pwr_ctrl_context_t pwr_ctrl_ctx_mic = { .port = HW_CNF_MIC_IO_ENABLE_PORT, .pin = HW_CNF_MIC_IO_ENABLE_PIN };
static pwr_ctrl_context_t *const pwr_ctrl_domain_map[SL_PWR_CTRL_DOMAIN_MAX] = {
  [SL_PWR_CTRL_DOMAIN_MIC] = &pwr_ctrl_ctx_mic
};
#elif PWR_CTRL_DEFINED_MIC_BAT_CTRL
static pwr_ctrl_context_t pwr_ctrl_ctx_mic_bat = { .port = HW_CNF_SS_PWR_CTRL_IO_PORT, .pin = HW_CNF_SS_PWR_CTRL_IO_PIN };
static pwr_ctrl_context_t *const pwr_ctrl_domain_map[SL_PWR_CTRL_DOMAIN_MAX] = {
  [SL_PWR_CTRL_DOMAIN_BATTERY] = &pwr_ctrl_ctx_mic_bat,
  [SL_PWR_CTRL_DOMAIN_MIC] = &pwr_ctrl_ctx_mic_bat
};
#elif PWR_CTRL_DEFINED_MIC_BAT_LED_BUZZER_IMU_CTRL
static pwr_ctrl_context_t pwr_ctrl_ctx_mic = { .port = HW_CNF_SS_PWR_CTRL_MIC_PWR_PORT, .pin = HW_CNF_SS_PWR_CTRL_MIC_PWR_PIN };
static pwr_ctrl_context_t pwr_ctrl_ctx_boost = { .port = HW_CNF_SS_PWR_CTRL_BOOST_EN_PORT, .pin = HW_CNF_SS_PWR_CTRL_BOOST_EN_PIN };
static pwr_ctrl_context_t pwr_ctrl_ctx_imu = { .port = HW_CNF_SS_PWR_CTRL_IMU_I2C_PORT, .pin = HW_CNF_SS_PWR_CTRL_IMU_I2C_PIN };
static pwr_ctrl_context_t *const pwr_ctrl_domain_map[SL_PWR_CTRL_DOMAIN_MAX] = {
  [SL_PWR_CTRL_DOMAIN_MIC] = &pwr_ctrl_ctx_mic,
  [SL_PWR_CTRL_DOMAIN_ACTIVITY_LED] = &pwr_ctrl_ctx_boost,
  [SL_PWR_CTRL_DOMAIN_BACKLIGHT_LED] = &pwr_ctrl_ctx_boost,
  [SL_PWR_CTRL_DOMAIN_BUZZER] = &pwr_ctrl_ctx_boost,
  [SL_PWR_CTRL_DOMAIN_IMU] = &pwr_ctrl_ctx_imu,
};
#else
static pwr_ctrl_context_t *const pwr_ctrl_domain_map[SL_PWR_CTRL_DOMAIN_MAX];
#endif
SL_STATIC_ASSERT(SL_PWR_CTRL_DOMAIN_MAX == (sizeof(pwr_ctrl_domain_map) / sizeof(pwr_ctrl_domain_map[0])));

// Function definitions --------------------------------------------------------
void sl_pwr_ctrl_init(void)
{
  CMU_ClockEnable(cmuClock_GPIO, true);

  for (uint32_t i = 0; i < (sizeof(pwr_ctrl_domain_map) / sizeof(pwr_ctrl_domain_map[0])); i++) {
    if (pwr_ctrl_domain_map[i]) {
      GPIO_PinModeSet(pwr_ctrl_domain_map[i]->port, pwr_ctrl_domain_map[i]->pin, gpioModePushPull, 0);
    }
  }
}

void sl_pwr_ctrl_enable(bool enable, sl_pwr_ctrl_domain_t domain)
{
  if (domain < SL_PWR_CTRL_DOMAIN_MAX && pwr_ctrl_domain_map[domain]) {
    SL_ATOMIC_SECTION(pwr_ctrl_apply_new_state(pwr_ctrl_domain_map[domain], enable); );
  }
}

static inline void pwr_ctrl_apply_new_state(pwr_ctrl_context_t *const ctx, bool enable)
{
  ctx->enabled_count += (enable ? 1 : -1);

  if (enable && ctx->enabled_count == 1) {
    GPIO_PinOutSet(ctx->port, ctx->pin);
  } else if (!enable && ctx->enabled_count == 0) {
    GPIO_PinOutClear(ctx->port, ctx->pin);
  }
  SL_ASSERT(ctx->enabled_count >= 0, "Power control enable counter is negative!");
}
