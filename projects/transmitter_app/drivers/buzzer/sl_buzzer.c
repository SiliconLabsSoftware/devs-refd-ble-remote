/***************************************************************************//**
 * @file sl_buzzer.c
 * @brief Optional PWM buzzer driver (TIMER + LDMA driven, non-blocking).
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
#include "sl_buzzer.h"
#include "sl_system_config.h"

#if HW_CNF_BUZZER_PRESENT
#include "assert.h"
#include "em_ldma.h"
#include "sl_dma_manager.h"
#include "em_cmu.h"
#include "em_gpio.h"
#include "em_timer.h"
#include "sl_pwr_ctrl.h"
#include "sl_sleep.h"
#include "sl_atomic.h"
#include "sli_buzzer_internal.h"

// Macros ----------------------------------------------------------------------
#define BUZZER_LDMA_PERIPH_SIG   BUZZER_CAT3(ldmaPeripheralSignal_TIMER, HW_CNF_BUZZER_TIMER_NUM, _UFOF)
#define BUZZER_CMU_CLOCK         BUZZER_CAT3(cmuClock_TIMER, HW_CNF_BUZZER_TIMER_NUM, )

// Private function prototypes -------------------------------------------------
static int  buzzer_init_timer(void);
static int  buzzer_init_dma(void);
static void buzzer_start_hw(const sl_buzzer_pattern_t *pattern);
static void buzzer_stop_hw(bool force_stop, bool stop_dma);
static void buzzer_dma_irq_callback(void);

// Private variables -----------------------------------------------------------
static bool buzzer_initialized;
static volatile bool buzzer_running;
static uint8_t buzzer_dma_channel;

// Function definitions --------------------------------------------------------
int sl_buzzer_init(void)
{
  int sc = 0;

  if (!buzzer_initialized) {
    sc = buzzer_init_dma();
    if (!sc) {
      sc = buzzer_init_timer();
    }
    buzzer_initialized = !sc;
  }
  return sc;
}

static int buzzer_init_timer(void)
{
  CMU_ClockEnable(cmuClock_GPIO, true);
  CMU_ClockEnable(BUZZER_CMU_CLOCK, true);
  uint32_t timer_freq = CMU_ClockFreqGet(BUZZER_CMU_CLOCK);
  SL_ASSERT(0 == (timer_freq % BUZZER_TIMER_FREQ_HZ), "Unexpected timer freq!");

  TIMER_Init_TypeDef timer_init = TIMER_INIT_DEFAULT;
  timer_init.enable = false; // started on demand from sl_buzzer_play()
  timer_init.dmaClrAct = true;
  timer_init.prescale = (timer_freq / BUZZER_TIMER_FREQ_HZ) - 1;
  TIMER_Init(BUZZER_TIMER, &timer_init);
  TIMER_TopSet(BUZZER_TIMER, BUZZER_SILENCE_TOP);

  TIMER_InitCC_TypeDef cc_init = TIMER_INITCC_DEFAULT;
  cc_init.mode = timerCCModePWM;
  TIMER_InitCC(BUZZER_TIMER, BUZZER_OC_NBR, &cc_init);
  TIMER_CompareSet(BUZZER_TIMER, BUZZER_OC_NBR, 0);

  GPIO_PinModeSet(HW_CNF_BUZZER_IO_PORT, HW_CNF_BUZZER_IO_PIN, gpioModePushPull, 0);
  volatile uint32_t *cc_route = (&GPIO->TIMERROUTE[HW_CNF_BUZZER_TIMER_NUM].CC0ROUTE) + BUZZER_OC_NBR;
  *cc_route = ((HW_CNF_BUZZER_IO_PORT << _GPIO_TIMER_CC0ROUTE_PORT_SHIFT)
               | (HW_CNF_BUZZER_IO_PIN << _GPIO_TIMER_CC0ROUTE_PIN_SHIFT));
  GPIO->TIMERROUTE[HW_CNF_BUZZER_TIMER_NUM].ROUTEEN |= (1UL << BUZZER_OC_NBR);
  return 0;
}

static int buzzer_init_dma(void)
{
  sl_status_t sc = sl_dma_manager_allocate_channel(NULL, &buzzer_dma_channel);
  if (!sc) {
    sc = sl_dma_manager_register_channel_irq_callback(NULL, buzzer_dma_channel, buzzer_dma_irq_callback);
  }
  return sc;
}

int sl_buzzer_play(const sl_buzzer_pattern_t *pattern, uint8_t play_count)
{
  int sc = 0;
  bool is_running = false;
  SL_ATOMIC_SECTION({
    is_running = buzzer_running;
  });

  if (!buzzer_initialized) {
    sc = -EPERM;
  } else if (!pattern || !pattern->head || !pattern->data || !pattern->tail) {
    sc = -EINVAL;
  } else if (is_running) {
    sc = -EBUSY;
  } else {
    buzzer_start_hw(pattern);

    const bool infinite = (SL_BUZZER_REPEAT_COUNT_INFINITE == play_count);
    const bool loop     = (play_count != 1);
    const int32_t link_jmp = ((int32_t)((intptr_t)pattern->head - (intptr_t)pattern->tail)) / (int32_t)sizeof(uint32_t);

    LDMA_Descriptor_t *tail = pattern->tail;
    tail->xfer.doneIfs    = !infinite;
    tail->xfer.decLoopCnt = loop && !infinite;
    tail->xfer.link       = infinite; // If set to 1 during looping then will jump to the next descr when loop ends
    tail->xfer.linkAddr   = loop ? link_jmp : 0;
    LDMA_TransferCfg_t cfg = LDMA_TRANSFER_CFG_PERIPHERAL(BUZZER_LDMA_PERIPH_SIG);
    cfg.ldmaLoopCnt = infinite ? 0 : (uint8_t)(play_count - 1);
    // Publish ownership before arming DMA so an immediate completion IRQ
    // cannot observe the transfer as idle and leave the flag stuck on.
    buzzer_running = true;
    LDMA_StartTransfer(buzzer_dma_channel, &cfg, (void *)pattern->head);
  }
  return sc;
}

int sl_buzzer_stop(void)
{
  buzzer_stop_hw(false, true);
  return 0;
}

static void buzzer_start_hw(const sl_buzzer_pattern_t *pattern)
{
  // Prime TIMER with the first tone so the first PWM cycle is correct;
  // LDMA only writes on subsequent UFOFs.
  sl_pwr_ctrl_enable(true, SL_PWR_CTRL_DOMAIN_BUZZER);
  TIMER_CounterSet(BUZZER_TIMER, 0);
  TIMER_TopSet(BUZZER_TIMER, pattern->data[0].top);
  TIMER_CompareSet(BUZZER_TIMER, BUZZER_OC_NBR, pattern->data[0].oc);
  TIMER_Enable(BUZZER_TIMER, true);
  sl_sleep_deep_enable(false);
}

static void buzzer_stop_hw(bool force_stop, bool stop_dma)
{
  bool is_running = false;
  SL_ATOMIC_SECTION({
    is_running = buzzer_running;
    buzzer_running = false;
  });

  if (is_running || force_stop) {
    if (stop_dma) {
      LDMA_StopTransfer(buzzer_dma_channel);
    }
    TIMER_Enable(BUZZER_TIMER, false);
    GPIO_PinOutClear(HW_CNF_BUZZER_IO_PORT, HW_CNF_BUZZER_IO_PIN); // park OC low (no DC bias)
    sl_pwr_ctrl_enable(false, SL_PWR_CTRL_DOMAIN_BUZZER);
    sl_sleep_deep_enable(true);
  }
}

static void buzzer_dma_irq_callback(void)
{
  uint8_t channel_nbr;
  void *user_data;

  (void)user_data;
  if (sl_dma_manager_retrieve_current_channel_user_data(&channel_nbr, &user_data) != SL_STATUS_OK) {
    return;
  }

  if (LDMA_TransferDone(channel_nbr)) {
    buzzer_stop_hw(false, false);
  }
}

#else // HW_CNF_BUZZER_PRESENT
int sl_buzzer_init(void)
{
  return 0;
}

int sl_buzzer_play(const sl_buzzer_pattern_t *pattern, uint8_t play_count)
{
  (void)pattern;
  (void)play_count;
  return -ENOTSUP;
}

int sl_buzzer_stop(void)
{
  return 0;
}
#endif // HW_CNF_BUZZER_PRESENT
