/***************************************************************************//**
 * @file sl_drv_mic.c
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
#include "em_device.h"
#include "em_gpio.h"
#include "sl_gpio.h" //only to verify the pin configuration
#include "sl_system_config.h"
#include "sl_drv_mic.h"
#include "sl_mic.h"
#include "sl_pwr_ctrl.h"

// Macros ----------------------------------------------------------------------
#ifdef PDM_PRESENT
  #include "sl_mic_pdm_config.h"
//This driver is just a wrapper for the sl_mic driver. Thus we need to ensure that the pin configuration is OK.
  #if SL_MIC_PDM_DAT0_PORT != SYS_CNF_MIC_IO_PDM_DATA_PORT || SL_MIC_PDM_DAT0_PIN != SYS_CNF_MIC_IO_PDM_DATA_PIN
    #error "PDM DAT0 port and pin mismatch. Please check the configuration."
  #endif
  #if SL_MIC_PDM_CLK_PORT != SYS_CNF_MIC_IO_PDM_CLK_PORT || SL_MIC_PDM_CLK_PIN != SYS_CNF_MIC_IO_PDM_CLK_PIN
    #error "PDM CLK port and pin mismatch. Please check the configuration."
  #endif
  #if SL_MIC_PDM_DSR < 64
    #error "PDM down sampling rate is too low and with that 8 kHz sampling is not supported. Please check the configuration."
  #endif
#else
  #include "sl_mic_i2s_config.h"
  #if SL_MIC_I2S_RX_PORT != HW_CNF_MIC_IO_I2S_DATA_PORT || SL_MIC_I2S_RX_PIN != HW_CNF_MIC_IO_I2S_DATA_PIN
    #error "I2S DATA port and pin mismatch. Please check the configuration."
  #endif
  #if SL_MIC_I2S_CS_PORT != HW_CNF_MIC_IO_I2S_WS_PORT || SL_MIC_I2S_CS_PIN != HW_CNF_MIC_IO_I2S_WS_PIN
    #error "I2S WS port and pin mismatch. Please check the configuration."
  #endif
  #if SL_MIC_I2S_CLK_PORT != HW_CNF_MIC_IO_I2S_SCK_PORT || SL_MIC_I2S_CLK_PIN != HW_CNF_MIC_IO_I2S_SCK_PIN
    #error "I2S CLK port and pin mismatch. Please check the configuration."
  #endif
#endif

// Private type definitions ----------------------------------------------------
// Private function prototypes -------------------------------------------------
static void sl_drv_mic_perform_additional_config(const sl_drv_mic_config_t *const config);
static void sl_drv_mic_buffer_ready(const void *buffer, uint32_t n_frames);
static void sl_drv_mic_decimate(const void *buffer, uint32_t n_frames);

// Private variables -----------------------------------------------------------
static bool mic_is_powered;
static sl_drv_mic_config_t mic_config;
static sl_drv_mic_buffer_ready_callback_t mic_ready_callback;
static const void * volatile mic_ready_buffer;
static volatile uint32_t mic_ready_frames;

// Function definitions --------------------------------------------------------
int sl_drv_mic_init(void)
{
  return 0;
}

int sl_drv_mic_start(const sl_drv_mic_config_t *const config,
                     sl_drv_mic_buffer_ready_callback_t callback)
{
  // Reject double-start
  if (mic_is_powered) {
    return -EBUSY;
  }
  // Validate BEFORE taking any resource so a bad config doesn't leak the
  // mic power-control refcount.
  if (   config == NULL || callback == NULL || config->buffer == NULL
         || config->frames == 0 || config->buffer_size == 0
         || config->sample_rate == 0 || config->channels == 0
         || config->channels > 2 || config->decimation_factor == 0
         || config->delay > 3
         || config->sample_rate > (UINT32_MAX / config->decimation_factor)
         || config->frames > (UINT32_MAX / config->decimation_factor)
         || config->buffer_size < (4ULL * config->frames * config->channels * config->decimation_factor)) {
    return -EINVAL;
  }
  int sc = sl_mic_init(config->sample_rate * config->decimation_factor, config->channels);
  sl_drv_mic_perform_additional_config(config);

  if (!sc) {
    sl_pwr_ctrl_enable(true, SL_PWR_CTRL_DOMAIN_MIC);
    if (config->decimation_factor > 1U) {
      mic_ready_callback = callback;
      callback = sl_drv_mic_buffer_ready;
    }
    sc = sl_mic_start_streaming(config->buffer, config->frames * config->decimation_factor, callback);

    if (sc) { //turn off in case of error
      sl_mic_deinit();
      sl_pwr_ctrl_enable(false, SL_PWR_CTRL_DOMAIN_MIC);
      mic_ready_callback = NULL;
    } else {
      mic_is_powered = true;
      mic_config = *config;
    }
  }
  return sc;
}

int sl_drv_mic_stop(void)
{
  int ret = -ESRCH;

  if (mic_is_powered) {
    mic_is_powered = false;
    mic_ready_callback = NULL;
    ret = sl_mic_deinit();
    sl_pwr_ctrl_enable(false, SL_PWR_CTRL_DOMAIN_MIC);
  }
  return ret;
}

bool sl_drv_mic_is_running(void)
{
  return mic_is_powered;
}

static void sl_drv_mic_perform_additional_config(const sl_drv_mic_config_t *const config)
{
#ifdef PDM_PRESENT
  if (config->use_left_mic || config->delay) {
    while (PDM->SYNCBUSY & PDM_SYNCBUSY_SYNCBUSY) ;
    PDM->EN &= ~PDM_EN_EN;
    if (config->channels == 1 && config->use_left_mic) {
      PDM->CFG0 |= (PDM_CFG0_CH0CLKPOL_INVERT | PDM_CFG0_CH1CLKPOL_INVERT);
    }
    if (config->delay > 0) {
      PDM->CFG1 = ((PDM->CFG1 & ~_PDM_CFG1_DLYMUXSEL_MASK) | (config->delay << _PDM_CFG1_DLYMUXSEL_SHIFT));
    }
    PDM->EN |= PDM_EN_EN;
  }
#endif
  if (config->decimation_factor > 1U) {
    NVIC_DisableIRQ(SW2_IRQn);
    NVIC_ClearPendingIRQ(SW2_IRQn);
    NVIC_SetPriority(SW2_IRQn, SYS_CNF_IRQ_PRIO_MIC_DECIMATION);
    SYSCFG->IF_CLR = SYSCFG_IF_SW2;
    SYSCFG->IEN_SET = SYSCFG_IEN_SW2;
    NVIC_EnableIRQ(SW2_IRQn);
  }
}

static void sl_drv_mic_buffer_ready(const void *buffer, uint32_t n_frames)
{
  mic_ready_buffer = buffer;
  mic_ready_frames = n_frames;
  SYSCFG->IF_SET = SYSCFG_IF_SW2;
}

void SW2_IRQHandler(void)
{
  SYSCFG->IF_CLR = SYSCFG_IF_SW2;
  sl_drv_mic_decimate(mic_ready_buffer, mic_ready_frames);
}

static void sl_drv_mic_decimate(const void *buffer, uint32_t n_frames)
{
  int16_t *samples = (int16_t *)buffer;
  const uint32_t factor = mic_config.decimation_factor;
  const uint32_t channels = mic_config.channels;
  const uint32_t output_frames = n_frames / factor;

  for (uint32_t frame = 0; frame < output_frames; frame++) {
    for (uint32_t channel = 0; channel < channels; channel++) {
      int32_t sum = 0;
      const uint32_t source = frame * factor * channels + channel;
      for (uint32_t i = 0; i < factor; i++) {
        sum += samples[source + (i * channels)];
      }
      samples[(frame * channels) + channel] = (int16_t)(sum / (int32_t)factor);
    }
  }

  if (mic_ready_callback != NULL) {
    mic_ready_callback(samples, output_frames);
  }
}
