/***************************************************************************//**
 * @file sl_led_effect.c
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
#include <stddef.h>
#include <string.h>
#include <errno.h>
#include "assert.h"
#include "em_cmu.h"
#include "em_ldma.h"
#include "em_timer.h"
#include "sl_atomic.h"
#include "sl_dma_manager.h"
#include "sl_led_effect.h"
#include "sl_system_config.h"
#include "sl_sleeptimer.h"

// Macros ----------------------------------------------------------------------
#ifndef CAT3
  #define _CAT3(a, b, c) a##b##c
  #define CAT3(a, b, c) _CAT3(a, b, c)
#endif
#ifndef CAT2
  #define CAT2(a, b) CAT3(a, b, )
#endif
#define LED_EFFECT_TIMER_INST CAT2(TIMER, SYS_CNF_LED_EFFECT_TIMER_NUM)
#define LED_EFFECT_PWM_TIMER_CC_NUM CAT3(TIMER, SYS_CNF_LED_PWM_TIMER_NUM, _CC_NUM)

// Private type definitions ----------------------------------------------------
typedef struct {
#if SYS_CNF_LED_EFFECT_USE_DMA
  LDMA_Descriptor_t dma_descr;
  uint8_t dma_channel;
#else
  const sl_led_effect_pattern_t *pattern;
  uint16_t index;
  uint8_t repeat_count;
  volatile bool running;
#endif
  const sl_led_t *led;
  sl_led_effect_callback_t cbk_effect_done;
  sl_led_effect_callback_t cbk_timeout;
  sl_sleeptimer_timer_handle_t tout_timer_handle;
} led_effect_t;

#define LED_EFFECT_ASSERT(effect)                                                \
  do {                                                                           \
    SL_ASSERT(effect);                                                           \
    const led_effect_t *_l_eff = (const led_effect_t *)(effect)->context_buffer; \
    SL_ASSERT(_l_eff != NULL);                                                   \
    SL_ASSERT(_l_eff->led != NULL);                                              \
    SL_ASSERT(_l_eff->led->tim_oc_nbr < LED_EFFECT_PWM_TIMER_CC_NUM);            \
  } while (0)

// Private function prototypes -------------------------------------------------
static void led_effect_init_shared_hw(void);
static int  led_effect_init_backend(led_effect_t *eff);
static void led_effect_timeout_timer_callback(sl_sleeptimer_timer_handle_t *handle, void *data);
#if !SYS_CNF_LED_EFFECT_USE_DMA
static inline void led_effect_set_running(led_effect_t *effect, bool running);
static inline void led_effect_step_from_irq(led_effect_t *effect);
#endif

// Private variables -----------------------------------------------------------
static bool led_effect_shared_hw_ready;
#if !SYS_CNF_LED_EFFECT_USE_DMA
static led_effect_t *led_effect_by_cc[LED_EFFECT_PWM_TIMER_CC_NUM];
static volatile uint8_t led_effect_run_count;
#endif

// Function definitions --------------------------------------------------------
int sl_led_effect_init(sl_led_effect_t *effect, const sl_led_t *led)
{
  SL_STATIC_ASSERT(sizeof(effect->context_buffer) >= sizeof(led_effect_t), "Provided context buffer is too small!");
  // The callbacks hand the context back to the user as the handle it lives in.
  SL_STATIC_ASSERT(offsetof(sl_led_effect_t, context_buffer) == 0, "Context buffer must start the handle!");
  int sc = 0;

  if (!effect || !led || led->type != SL_LED_TYPE_PWM || led->tim_oc_nbr >= LED_EFFECT_PWM_TIMER_CC_NUM) {
    sc = -EINVAL; // Invalid parameters
  } else {
    led_effect_t *l_eff = (led_effect_t *)effect->context_buffer;
    memset(l_eff, 0, sizeof(*l_eff));
    l_eff->led = led;
    if (!led_effect_shared_hw_ready) {
      led_effect_init_shared_hw();
      led_effect_shared_hw_ready = true;
    }
    sc = sl_led_init(l_eff->led);
    if (!sc) {
      sc = led_effect_init_backend(l_eff);
    }
  }
  return sc;
}

static void led_effect_init_shared_hw(void)
{
  CMU_ClockEnable(CAT2(cmuClock_TIMER, SYS_CNF_LED_EFFECT_TIMER_NUM), true);

  // Find the divider for the 16 bit timer which allows the configured period.
  uint32_t scaled_freq = 0;
  uint32_t timer_freq = CMU_ClockFreqGet(CAT2(cmuClock_TIMER, SYS_CNF_LED_EFFECT_TIMER_NUM));
  for (uint32_t i = 1; i <= 1024 && !scaled_freq; i *= 2) {
    if (((timer_freq / i) * SL_LED_PATTERN_MIN_TIME_MS / 1000) < UINT16_MAX) {
      scaled_freq = (timer_freq / i);
    }
  }
  SL_ASSERT(scaled_freq, "Timer frequency not set!");

  TIMER_Init_TypeDef timer_init = TIMER_INIT_DEFAULT;
  timer_init.dmaClrAct = true;
  timer_init.prescale = (timer_freq / scaled_freq) - 1;
  TIMER_Init(LED_EFFECT_TIMER_INST, &timer_init);
  TIMER_TopSet(LED_EFFECT_TIMER_INST, (SL_LED_PATTERN_MIN_TIME_MS * scaled_freq / 1000));

#if !SYS_CNF_LED_EFFECT_USE_DMA
  // Lowest IRQ priority for LED pattern updates.
  NVIC_SetPriority(CAT3(TIMER, SYS_CNF_LED_EFFECT_TIMER_NUM, _IRQn), SYS_CNF_IRQ_PRIO_LED_EFFECT);
  NVIC_ClearPendingIRQ(CAT3(TIMER, SYS_CNF_LED_EFFECT_TIMER_NUM, _IRQn));
  NVIC_EnableIRQ(CAT3(TIMER, SYS_CNF_LED_EFFECT_TIMER_NUM, _IRQn));
#endif
}

int sl_led_effect_timer_start(sl_led_effect_t *effect, uint32_t time_ms, sl_led_effect_callback_t timeout_callback)
{
  LED_EFFECT_ASSERT(effect);
  led_effect_t *l_eff = (led_effect_t *)effect->context_buffer;

  int sc = -EINVAL;
  if (timeout_callback && time_ms) {
    l_eff->cbk_timeout = timeout_callback;
    sc = sl_sleeptimer_restart_timer_ms(&l_eff->tout_timer_handle,
                                        time_ms,
                                        led_effect_timeout_timer_callback,
                                        effect,
                                        0xFE,
                                        SL_SLEEPTIMER_NO_HIGH_PRECISION_HF_CLOCKS_REQUIRED_FLAG);
  }
  return sc;
}

static void led_effect_timeout_timer_callback(sl_sleeptimer_timer_handle_t *handle, void *data)
{
  (void)handle;
  sl_led_effect_t *effect = (sl_led_effect_t *)data;
  const led_effect_t *l_eff = (const led_effect_t *)effect->context_buffer;

  if (l_eff->cbk_timeout) {
    l_eff->cbk_timeout(effect);
  }
}

#if SYS_CNF_LED_EFFECT_USE_DMA
static void led_effect_dma_irq_callback(void)
{
  void *user_data;
  uint8_t channel_nbr;

  if (!sl_dma_manager_retrieve_current_channel_user_data(&channel_nbr, &user_data)) {
    led_effect_t *l_eff = user_data;
    if (l_eff && l_eff->cbk_effect_done) {
      l_eff->cbk_effect_done((sl_led_effect_t *)l_eff);
    }
  }
}

static int led_effect_init_backend(led_effect_t *eff)
{
  sl_status_t sc = sl_dma_manager_allocate_channel(NULL, &eff->dma_channel);
  if (!sc) {
    sc = sl_dma_manager_register_channel_user_data(NULL, eff->dma_channel, eff);
  }
  if (!sc) {
    sc = sl_dma_manager_register_channel_irq_callback(NULL, eff->dma_channel, led_effect_dma_irq_callback);
  }
  if (!sc) {
    eff->dma_descr = (LDMA_Descriptor_t)LDMA_DESCRIPTOR_SINGLE_M2P_BYTE(NULL, &CAT2(TIMER, SYS_CNF_LED_PWM_TIMER_NUM)->CC[eff->led->tim_oc_nbr].OC, 1);
    eff->dma_descr.xfer.size = ldmaCtrlSizeHalf; // Set transfer size to half-word
    eff->dma_descr.xfer.ignoreSrec = false;
  }
  return sc;
}

int sl_led_effect_start(sl_led_effect_t *effect, const sl_led_effect_pattern_t *pattern, uint8_t repeat_count, sl_led_effect_callback_t effect_done_callback)
{
  LED_EFFECT_ASSERT(effect);
  SL_ASSERT(pattern != NULL);
  SL_ASSERT(pattern->pwm_values != NULL);
  SL_ASSERT(pattern->length > 0);

  led_effect_t *l_eff = (led_effect_t *)effect->context_buffer;
  if (LDMA_ChannelEnabled(l_eff->dma_channel)) {
    return -EBUSY;
  }

  l_eff->dma_descr.xfer.srcAddr = (uint32_t)(pattern->pwm_values);
  l_eff->dma_descr.xfer.xferCnt = pattern->length - 1;
  l_eff->dma_descr.xfer.link = (repeat_count != 1) ? 1 : 0;
  l_eff->dma_descr.xfer.linkMode = ldmaLinkModeRel;
  l_eff->dma_descr.xfer.linkAddr = 0;
  l_eff->dma_descr.xfer.decLoopCnt = (repeat_count > 1);
  l_eff->dma_descr.xfer.doneIfs = effect_done_callback ? true : false;
  l_eff->cbk_effect_done = effect_done_callback;

  LDMA_TransferCfg_t transf_cfg = LDMA_TRANSFER_CFG_PERIPHERAL(CAT3(ldmaPeripheralSignal_TIMER, SYS_CNF_LED_EFFECT_TIMER_NUM, _UFOF));
  transf_cfg.ldmaLoopCnt = repeat_count;
  LDMA_StartTransfer(l_eff->dma_channel, &transf_cfg, &l_eff->dma_descr);
  return 0;
}

int sl_led_effect_stop(sl_led_effect_t *effect)
{
  LED_EFFECT_ASSERT(effect);
  led_effect_t *l_eff = (led_effect_t *)effect->context_buffer;
  LDMA_StopTransfer(l_eff->dma_channel);
  return 0;
}

bool sl_led_effect_is_running(const sl_led_effect_t *effect)
{
  LED_EFFECT_ASSERT(effect);
  led_effect_t *l_eff = (led_effect_t *)effect->context_buffer;
  return LDMA_ChannelEnabled(l_eff->dma_channel);
}

#else //SYS_CNF_LED_EFFECT_USE_DMA
static int led_effect_init_backend(led_effect_t *eff)
{
  led_effect_by_cc[eff->led->tim_oc_nbr] = eff;
  return 0;
}

int sl_led_effect_start(sl_led_effect_t *effect, const sl_led_effect_pattern_t *pattern, uint8_t repeat_count, sl_led_effect_callback_t effect_done_callback)
{
  LED_EFFECT_ASSERT(effect);
  SL_ASSERT(pattern != NULL);
  SL_ASSERT(pattern->pwm_values != NULL);
  SL_ASSERT(pattern->length > 0);

  led_effect_t *l_eff = (led_effect_t *)effect->context_buffer;
  if (led_effect_by_cc[l_eff->led->tim_oc_nbr] != l_eff) {
    return -EINVAL;
  } else if (l_eff->running) {
    return -EBUSY;
  }
  // A stopped effect is skipped by the IRQ, so these need no protection.
  l_eff->cbk_effect_done = effect_done_callback;
  l_eff->pattern = pattern;
  l_eff->index = 0;
  l_eff->repeat_count = repeat_count;
  SL_ATOMIC_SECTION({
    led_effect_set_running(l_eff, true);
  });
  return 0;
}

int sl_led_effect_stop(sl_led_effect_t *effect)
{
  LED_EFFECT_ASSERT(effect);
  led_effect_t *l_eff = (led_effect_t *)effect->context_buffer;
  if (led_effect_by_cc[l_eff->led->tim_oc_nbr] != l_eff) {
    return -EINVAL;
  }

  SL_ATOMIC_SECTION({
    led_effect_set_running(l_eff, false);
  });
  return 0;
}

bool sl_led_effect_is_running(const sl_led_effect_t *effect)
{
  LED_EFFECT_ASSERT(effect);
  const led_effect_t *l_eff = (const led_effect_t *)effect->context_buffer;
  return l_eff->running;
}

void CAT3(TIMER, SYS_CNF_LED_EFFECT_TIMER_NUM, _IRQHandler)(void)
{
  TIMER_IntClear(LED_EFFECT_TIMER_INST, _TIMER_IF_MASK);

  for (uint32_t i = 0; i < LED_EFFECT_PWM_TIMER_CC_NUM; i++) {
    led_effect_t *effect = led_effect_by_cc[i];
    if (effect && effect->running) {
      led_effect_step_from_irq(effect);
    }
  }
}

static inline void led_effect_step_from_irq(led_effect_t *effect)
{
  sl_led_set_level(effect->led, effect->pattern->pwm_values[effect->index++]);
  if (effect->index == effect->pattern->length) {
    effect->index = 0;
    if (1 == effect->repeat_count) {
      led_effect_set_running(effect, false);
    } else if (1 < effect->repeat_count) {
      effect->repeat_count--;
    }
    // DMA reports every completed repetition; keep both backends consistent.
    if (effect->cbk_effect_done) {
      effect->cbk_effect_done((sl_led_effect_t *)effect);
    }
  }
}

// The run counter is a read-modify-write shared with the IRQ handler, so call
// this from the handler itself or with the handler blocked.
static inline void led_effect_set_running(led_effect_t *effect, bool running)
{
  if (running && !effect->running) {
    effect->running = true;
    if (0 == led_effect_run_count++) {
      TIMER_IntClear(LED_EFFECT_TIMER_INST, TIMER_IF_OF);
      TIMER_IntEnable(LED_EFFECT_TIMER_INST, TIMER_IEN_OF);
    }
  } else if (!running && effect->running) {
    SL_ASSERT(led_effect_run_count > 0);
    effect->running = false;
    if (0 == --led_effect_run_count) {
      TIMER_IntDisable(LED_EFFECT_TIMER_INST, TIMER_IEN_OF);
    }
  }
}

#endif //SYS_CNF_LED_EFFECT_USE_DMA
