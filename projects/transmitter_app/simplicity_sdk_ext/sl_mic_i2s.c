/***************************************************************************//**
 * @file
 * @brief I2S microphone driver
 *
 * Uses DMA 2.0: DMA Manager for channel allocation and completion callback,
 * sl_hal LDMA (low-level) for transfer configuration and start/stop.
 *******************************************************************************
 * # License
 * <b>Copyright 2020 Silicon Laboratories Inc. www.silabs.com</b>
 *******************************************************************************
 *
 * SPDX-License-Identifier: Zlib
 *
 * The licensor of this software is Silicon Laboratories Inc.
 *
 * This software is provided 'as-is', without any express or implied
 * warranty. In no event will the authors be held liable for any damages
 * arising from the use of this software.
 *
 * Permission is granted to anyone to use this software for any purpose,
 * including commercial applications, and to alter it and redistribute it
 * freely, subject to the following restrictions:
 *
 * 1. The origin of this software must not be misrepresented; you must not
 *    claim that you wrote the original software. If you use this software
 *    in a product, an acknowledgment in the product documentation would be
 *    appreciated but is not required.
 * 2. Altered source versions must be plainly marked as such, and must not be
 *    misrepresented as being the original software.
 * 3. This notice may not be removed or altered from any source distribution.
 *
 ******************************************************************************/
#if defined(__has_include) && __has_include("sl_hal_usart.h")
#include <stddef.h>
#include <math.h>
#include "sl_clock_manager.h"
#include "sl_device_clock.h"
#include "sl_dma_manager.h"
#include "sl_hal_usart.h"
#include "sl_hal_ldma.h"
#include "sl_gpio.h"
#include "sl_mic.h"
#include "sl_mic_i2s_config.h"

#if (defined(SL_CATALOG_POWER_MANAGER_PRESENT))
#include "sl_power_manager.h"
#endif

#if defined(__has_include) && __has_include("sl_bt_version.h")
#include "sl_bt_version.h"
#if (SL_BT_VERSION_MAJOR != 11) \
  || (SL_BT_VERSION_MINOR != 1)  \
  || (SL_BT_VERSION_PATCH != 0)
#warning "The Simplicity SDK is no longer the 2026.6.1 this override was branched from. Re-check whether the ping-pong sequence-number bug is fixed upstream; if so drop this override."
#endif
#else
#error "Verison number cannot be determined!"
#endif
/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */

/* Concatenate preprocessor tokens A, B and C. */
#define SL_CONCAT(A, B, C) A ## B ## C
/* Generate the cmu clock symbol based on instance. */
#define MIC_I2S_USART_CLOCK(N) SL_CONCAT(SL_BUS_CLOCK_USART, N, )
#define MIC_I2S_DMA_LEFT_SIGNAL(N)  SL_CONCAT(SL_HAL_LDMA_PERIPHERAL_SIGNAL_USART, N, _RXDATAV)
#define MIC_I2S_DMA_RIGHT_SIGNAL(N) SL_CONCAT(SL_HAL_LDMA_PERIPHERAL_SIGNAL_USART, N, _RXDATAVRIGHT)

static sl_mic_buffer_ready_callback_t buffer_ready_callback = NULL;
static int16_t      *sample_buffer;         /**< Buffer used to store the microphone samples               */
static int16_t      *streaming_buffer[2];   /**< Buffers used to perform ping-pong operation               */
static uint32_t      sample_count;          /**< The number of samples to collect                          */
static uint32_t      sample_index;
static volatile bool reading_samples_to_buffer; /**< Flag to show when the buffer is currently being filled with samples */
static volatile bool streaming_in_progress; /**< Flag to show if driver is running in streaming mode */
static bool          mic_running;
static bool          initialized;
static uint8_t       num_channels;
static int16_t       sample_left;              // discard buffer
static int16_t       sample_right;             // discard buffer

#define MIC_I2S_MAX_XFER  (SL_HAL_LDMA_DESCRIPTOR_MAX_XFER_SIZE)

static sl_dma_handle_t *dma_handle;
static uint8_t dma_channel_left;
static uint8_t dma_channel_right;
static volatile uint32_t dma_sequence_no;

static const sl_hal_ldma_transfer_init_t dma_transfer_left =
  SL_HAL_LDMA_TRANSFER_CFG_PERIPHERAL(MIC_I2S_DMA_LEFT_SIGNAL(SL_MIC_I2S_PERIPHERAL_NO));

static const sl_hal_ldma_transfer_init_t dma_transfer_right =
  SL_HAL_LDMA_TRANSFER_CFG_PERIPHERAL(MIC_I2S_DMA_RIGHT_SIGNAL(SL_MIC_I2S_PERIPHERAL_NO));

static sl_hal_ldma_descriptor_t dma_descriptor_left[2] = {
  SL_HAL_LDMA_DESCRIPTOR_LINKREL_P2M(SL_HAL_LDMA_CTRL_SIZE_HALF, &SL_MIC_I2S_PERIPHERAL->RXDOUBLE, &sample_left, MIC_I2S_MAX_XFER, 1),
  SL_HAL_LDMA_DESCRIPTOR_LINKREL_P2M(SL_HAL_LDMA_CTRL_SIZE_HALF, &SL_MIC_I2S_PERIPHERAL->RXDOUBLE, &sample_left, MIC_I2S_MAX_XFER, -1)
};

static sl_hal_ldma_descriptor_t dma_descriptor_right[2] = {
  SL_HAL_LDMA_DESCRIPTOR_LINKREL_P2M(SL_HAL_LDMA_CTRL_SIZE_HALF, &SL_MIC_I2S_PERIPHERAL->RXDOUBLE, &sample_right, MIC_I2S_MAX_XFER, 1),
  SL_HAL_LDMA_DESCRIPTOR_LINKREL_P2M(SL_HAL_LDMA_CTRL_SIZE_HALF, &SL_MIC_I2S_PERIPHERAL->RXDOUBLE, &sample_right, MIC_I2S_MAX_XFER, -1)
};

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */
static bool dma_complete(uint32_t channel, uint32_t sequenceNo, void *userParam);
/** @endcond */

static void i2s_dma_left_irq_cb(void)
{
  // MIC_I2S_OVERRIDE: pre-increment so the first completion reports sequence
  // number 1, matching DMADRV and keeping the ping-pong parity in dma_complete()
  // pointing at the descriptor that just finished rather than the running one.
  (void)dma_complete((uint32_t)dma_channel_left, ++dma_sequence_no, NULL);
}

static uint32_t mic_i2s_calculate_fractional_clock_div(uint32_t ref_freq, uint32_t bit_clock)
{
  // SCK = 128 * PCLK / (256 + CLKDIV). CLKDIV has five fractional bits,
  // represented by register bits [7:3]. Round to the nearest supported value.
  uint64_t divider = ((128ULL * ref_freq) + (bit_clock / 2ULL)) / bit_clock;
  if (divider <= 256U) {
    return 0U;
  }
  divider -= 256U;
  divider = (divider + 4U) & ~7ULL;
  return (uint32_t)(divider >> _USART_CLKDIV_DIV_SHIFT);
}

/***************************************************************************//**
 *    Initializes the microphone
 ******************************************************************************/
sl_status_t sl_mic_init(uint32_t sample_rate, uint8_t n_channels)
{
  // Only one channel is supported
  if (n_channels < 1 || n_channels > 2) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  uint32_t ref_freq;
  uint32_t status;
  sl_hal_usart_i2s_config_t usartInit = SL_HAL_USART_INIT_I2S_DEFAULT;
  sl_gpio_t mic_i2s_rx_gpio = {
    .port = SL_MIC_I2S_RX_PORT,
    .pin = SL_MIC_I2S_RX_PIN,
  };
  sl_gpio_t mic_i2s_clk_gpio = {
    .port = SL_MIC_I2S_CLK_PORT,
    .pin = SL_MIC_I2S_CLK_PIN,
  };
  sl_gpio_t mic_i2s_cs_gpio = {
    .port = SL_MIC_I2S_CS_PORT,
    .pin = SL_MIC_I2S_CS_PIN,
  };

  /* Enable clocks */
  sl_clock_manager_enable_bus_clock(SL_BUS_CLOCK_GPIO);
  sl_clock_manager_enable_bus_clock(MIC_I2S_USART_CLOCK(SL_MIC_I2S_PERIPHERAL_NO));

  sl_clock_manager_get_clock_branch_frequency(SL_CLOCK_BRANCH_PCLK, &ref_freq);
  /* Setup GPIO pins */
  sl_gpio_set_pin_mode(&mic_i2s_rx_gpio, SL_GPIO_MODE_INPUT, 0);
  sl_gpio_set_pin_mode(&mic_i2s_clk_gpio, SL_GPIO_MODE_PUSH_PULL, 0);
  sl_gpio_set_pin_mode(&mic_i2s_cs_gpio, SL_GPIO_MODE_PUSH_PULL, 0);

  /* Setup USART in I2S mode to get data from microphone */
  usartInit.sync.data_bits = SL_HAL_USART_DATA_BITS_16;
  usartInit.sync.msb_first = true;
  usartInit.sync.clock_div = mic_i2s_calculate_fractional_clock_div(ref_freq, sample_rate * 64);
  usartInit.sync.auto_tx   = true;
  usartInit.format         = SL_HAL_USART_I2S_FORMAT_W32D16;

  if (n_channels == 1) {
    // Split DMA requests to discard right-channel data
    usartInit.dma_split      = true;
  }

  sl_hal_usart_enable(SL_MIC_I2S_PERIPHERAL);
  sl_hal_usart_init_i2s(SL_MIC_I2S_PERIPHERAL, &usartInit);
  sl_hal_usart_enable_rx(SL_MIC_I2S_PERIPHERAL);
  sl_hal_usart_enable_tx(SL_MIC_I2S_PERIPHERAL);

#if defined(_SILICON_LABS_32B_SERIES_2)
  GPIO->USARTROUTE[SL_MIC_I2S_PERIPHERAL_NO].ROUTEEN = GPIO_USART_ROUTEEN_RXPEN | GPIO_USART_ROUTEEN_CLKPEN | GPIO_USART_ROUTEEN_CSPEN;
  GPIO->USARTROUTE[SL_MIC_I2S_PERIPHERAL_NO].RXROUTE = (SL_MIC_I2S_RX_PORT << _GPIO_USART_RXROUTE_PORT_SHIFT) | (SL_MIC_I2S_RX_PIN << _GPIO_USART_RXROUTE_PIN_SHIFT);
  GPIO->USARTROUTE[SL_MIC_I2S_PERIPHERAL_NO].CLKROUTE = (SL_MIC_I2S_CLK_PORT << _GPIO_USART_CLKROUTE_PORT_SHIFT) | (SL_MIC_I2S_CLK_PIN << _GPIO_USART_CLKROUTE_PIN_SHIFT);
  GPIO->USARTROUTE[SL_MIC_I2S_PERIPHERAL_NO].CSROUTE = (SL_MIC_I2S_CS_PORT << _GPIO_USART_CSROUTE_PORT_SHIFT) | (SL_MIC_I2S_CS_PIN << _GPIO_USART_CSROUTE_PIN_SHIFT);
#else
  SL_MIC_I2S_PERIPHERAL->ROUTELOC0 = (SL_MIC_I2S_RX_LOC << _USART_ROUTELOC0_RXLOC_SHIFT | SL_MIC_I2S_CLK_LOC << _USART_ROUTELOC0_CLKLOC_SHIFT | SL_MIC_I2S_CS_LOC << _USART_ROUTELOC0_CSLOC_SHIFT);
  SL_MIC_I2S_PERIPHERAL->ROUTEPEN  = (USART_ROUTEPEN_RXPEN | USART_ROUTEPEN_CLKPEN | USART_ROUTEPEN_CSPEN);
#endif

  status = sl_dma_manager_get_default_handle(&dma_handle);
  if (status != SL_STATUS_OK) {
    return SL_STATUS_FAIL;
  }

  sl_clock_manager_enable_bus_clock(SL_BUS_CLOCK_LDMAXBAR0);
  status = sl_dma_manager_allocate_channel(dma_handle, &dma_channel_left);
  if (status != SL_STATUS_OK) {
    return SL_STATUS_FAIL;
  }

  dma_sequence_no = 0;
  (void)sl_dma_manager_register_channel_irq_callback(dma_handle, dma_channel_left, i2s_dma_left_irq_cb);

  dma_descriptor_left[0].xfer.size    = SL_HAL_LDMA_CTRL_SIZE_HALF;
  dma_descriptor_left[0].xfer.dst_inc = SL_HAL_LDMA_CTRL_DST_INC_NONE;
  dma_descriptor_left[0].xfer.done_ifs = 1;
  dma_descriptor_left[1].xfer.size    = SL_HAL_LDMA_CTRL_SIZE_HALF;
  dma_descriptor_left[1].xfer.dst_inc = SL_HAL_LDMA_CTRL_DST_INC_NONE;
  dma_descriptor_left[1].xfer.done_ifs = 1;

  if (n_channels == 1 ) {
    status = sl_dma_manager_allocate_channel(dma_handle, &dma_channel_right);
    if (status != SL_STATUS_OK) {
      sl_dma_manager_free_channel(dma_handle, dma_channel_left);
      return SL_STATUS_FAIL;
    }

    dma_descriptor_right[0].xfer.size    = SL_HAL_LDMA_CTRL_SIZE_HALF;
    dma_descriptor_right[0].xfer.dst_inc = SL_HAL_LDMA_CTRL_DST_INC_NONE;
    dma_descriptor_right[0].xfer.done_ifs = 1;
    dma_descriptor_right[1].xfer.size    = SL_HAL_LDMA_CTRL_SIZE_HALF;
    dma_descriptor_right[1].xfer.dst_inc = SL_HAL_LDMA_CTRL_DST_INC_NONE;
    dma_descriptor_right[1].xfer.done_ifs = 1;
  }

  /* Driver parameters */
  num_channels = n_channels;
  reading_samples_to_buffer = false;
  streaming_in_progress = false;
  mic_running = false;
  initialized = true;

  return SL_STATUS_OK;
}

/***************************************************************************//**
 *    De-initializes the microphone
 ******************************************************************************/
sl_status_t sl_mic_deinit(void)
{
  sl_gpio_t mic_i2s_clk_gpio = {
    .port = SL_MIC_I2S_CLK_PORT,
    .pin = SL_MIC_I2S_CLK_PIN,
  };
  sl_gpio_t mic_i2s_rx_gpio = {
    .port = SL_MIC_I2S_RX_PORT,
    .pin = SL_MIC_I2S_RX_PIN,
  };
  sl_gpio_t mic_i2s_cs_gpio = {
    .port = SL_MIC_I2S_CS_PORT,
    .pin = SL_MIC_I2S_CS_PIN,
  };
  sl_status_t status_left = SL_STATUS_OK;
  sl_status_t status_right = SL_STATUS_OK;

  /* Stop sampling */
  sl_mic_stop();

  /* Reset USART peripheral and disable IO pins */
  sl_hal_usart_reset(SL_MIC_I2S_PERIPHERAL);
  SL_MIC_I2S_PERIPHERAL->I2SCTRL = 0;

  sl_gpio_set_pin_mode(&mic_i2s_clk_gpio, SL_GPIO_MODE_DISABLED, 0);
  sl_gpio_set_pin_mode(&mic_i2s_rx_gpio, SL_GPIO_MODE_DISABLED, 0);
  sl_gpio_set_pin_mode(&mic_i2s_cs_gpio, SL_GPIO_MODE_DISABLED, 0);

  /* Free resources (mono uses two channels; always attempt right free even if left fails) */
  status_left = sl_dma_manager_free_channel(dma_handle, dma_channel_left);
  if (num_channels == 1) {
    status_right = sl_dma_manager_free_channel(dma_handle, dma_channel_right);
  }
  if (status_left != SL_STATUS_OK || status_right != SL_STATUS_OK) {
    return SL_STATUS_FAIL;
  }

  initialized = false;
  return SL_STATUS_OK;
}

/***************************************************************************//**
 *    Read samples from the microphone sample buffer
 ******************************************************************************/
sl_status_t sl_mic_get_n_samples(void *buffer, uint32_t n_frames)
{
  if (!initialized) {
    return SL_STATUS_NOT_INITIALIZED;
  }

  if (n_frames == 0) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  if (reading_samples_to_buffer || streaming_in_progress || mic_running) {
    return SL_STATUS_INVALID_STATE;
  }

  sample_buffer = (int16_t *)buffer;
  sample_count = num_channels * n_frames;
  sample_index = 0;
  reading_samples_to_buffer = true;

  for (uint32_t i = 0; i < 2; i++) {
    uint32_t remaining = sample_count - sample_index;
    uint32_t transfer_count = remaining > MIC_I2S_MAX_XFER
                              ? MIC_I2S_MAX_XFER : remaining;

    if (transfer_count > 0) {
      dma_descriptor_left[i].xfer.dst_inc = SL_HAL_LDMA_CTRL_DST_INC_ONE;
      dma_descriptor_left[i].xfer.xfer_count = transfer_count - 1;
      dma_descriptor_left[i].xfer.dst_addr = (uint32_t)&sample_buffer[sample_index];
      sample_index += transfer_count;
    } else {
      dma_descriptor_left[i].xfer.dst_inc = SL_HAL_LDMA_CTRL_DST_INC_NONE;
      dma_descriptor_left[i].xfer.xfer_count = MIC_I2S_MAX_XFER - 1;
      dma_descriptor_left[i].xfer.dst_addr = (uint32_t)&sample_left;
    }
  }

  return sl_mic_start();
}

/***************************************************************************//**
 *    Start streaming
 ******************************************************************************/
sl_status_t sl_mic_start_streaming(void *buffer, uint32_t n_frames, sl_mic_buffer_ready_callback_t callback)
{
  if (!initialized) {
    return SL_STATUS_NOT_INITIALIZED;
  }

  if (reading_samples_to_buffer || streaming_in_progress || mic_running) {
    return SL_STATUS_INVALID_STATE;
  }

  if (n_frames == 0 || (num_channels * n_frames) > MIC_I2S_MAX_XFER) {
    return SL_STATUS_INVALID_PARAMETER;
  }

  sample_count = num_channels * n_frames;
  streaming_buffer[0] = (int16_t *)buffer;
  streaming_buffer[1] = &(((int16_t *)buffer)[sample_count]);
  buffer_ready_callback = callback;
  streaming_in_progress = true;

  for (uint32_t i = 0; i < 2; i++) {
    dma_descriptor_left[i].xfer.dst_inc = SL_HAL_LDMA_CTRL_DST_INC_ONE;
    dma_descriptor_left[i].xfer.xfer_count = sample_count - 1;
    dma_descriptor_left[i].xfer.dst_addr = (uint32_t)streaming_buffer[i];
  }

  return sl_mic_start();
}

/***************************************************************************//**
 *    Starts the microphone
 ******************************************************************************/
sl_status_t sl_mic_start(void)
{
  if (!initialized) {
    return SL_STATUS_NOT_INITIALIZED;
  }

  if (mic_running) {
    return SL_STATUS_INVALID_STATE;
  }

  dma_sequence_no = 0;
  mic_running = true;
  sl_hal_ldma_init_transfer(LDMA0, dma_channel_left, &dma_transfer_left, &dma_descriptor_left[0]);
  sl_hal_ldma_enable_interrupts(LDMA0, 1UL << dma_channel_left);
  sl_hal_ldma_start_transfer(LDMA0, dma_channel_left);

  if (num_channels == 1) {
    sl_hal_ldma_init_transfer(LDMA0, dma_channel_right, &dma_transfer_right, &dma_descriptor_right[0]);
    sl_hal_ldma_enable_interrupts(LDMA0, 1UL << dma_channel_right);
    sl_hal_ldma_start_transfer(LDMA0, dma_channel_right);
  }

#if defined(SL_CATALOG_POWER_MANAGER_PRESENT)
  //Add EM1 request to use LDMA
  sl_power_manager_add_em_requirement(SL_POWER_MANAGER_EM1);
#endif
  return SL_STATUS_OK;
}

/***************************************************************************//**
 *    Stops the microphone
 ******************************************************************************/
sl_status_t sl_mic_stop(void)
{
  if (!mic_running) {
    return SL_STATUS_INVALID_STATE;
  }

  /* Stop sampling */
  sl_hal_ldma_stop_transfer(LDMA0, dma_channel_left);
  if (num_channels == 1) {
    sl_hal_ldma_stop_transfer(LDMA0, dma_channel_right);
  }

  mic_running = false;
  reading_samples_to_buffer = false;
  streaming_in_progress = false;

#if defined(SL_CATALOG_POWER_MANAGER_PRESENT)
  //Remove EM1 request
  sl_power_manager_remove_em_requirement(SL_POWER_MANAGER_EM1);
#endif
  return SL_STATUS_OK;
}

/***************************************************************************//**
 *    Calculates the dBSPL value for a channel from a sample buffer
 ******************************************************************************/
sl_status_t sl_mic_calculate_sound_level(float *sound_level, const int16_t *buffer, uint32_t n_frames, uint8_t channel)
{
  float sample;
  float power;
  float mean;
  uint32_t i;

  if (channel >= num_channels) {
    return SL_STATUS_INVALID_PARAMETER;
  }
  // Calculate mean
  mean = 0.0f;
  for ( i = channel; i < (n_frames * num_channels); i += num_channels) {
    mean += (float) buffer[i];
  }
  mean = mean / (float) n_frames;

  /* Estimate variance */
  power = 0;
  for ( i = channel; i < (n_frames * num_channels); i += num_channels) {
    sample = ( (float) buffer[i] - mean) / 32767.5f;
    power += sample * sample;
  }
  power = power / (float)n_frames;

  // Convert to dBSPL
  *sound_level = 10.0f * log10f(power) + 120;

  return SL_STATUS_OK;
}

/***************************************************************************//**
 *    Checks if the sample buffer is ready
 ******************************************************************************/
bool sl_mic_sample_buffer_ready(void)
{
  return (!reading_samples_to_buffer);
}

/** @cond DO_NOT_INCLUDE_WITH_DOXYGEN */

/***************************************************************************//**
 * @brief
 *    Called when the DMA complete interrupt fired.
 *
 * @param[in] channel
 *    DMA channel number
 *
 * @param[in] sequenceNo
 *    Sequence number
 *
 * @param[in] userParam
 *    User parameters (unused)
 *
 * @return
 *    Returns true to continue (ping-pong); stop via sl_mic_stop() / LDMA_StopTransfer.
 ******************************************************************************/
static bool dma_complete(uint32_t channel, uint32_t sequenceNo, void *userParam)
{
  (void)channel;
  (void)userParam;
  sl_hal_ldma_descriptor_t *nextDesc;

  if ( reading_samples_to_buffer ) {
    /* Setup next descriptor */
    if ( sequenceNo & 0x01 ) {
      nextDesc = &dma_descriptor_left[0];
    } else {
      nextDesc = &dma_descriptor_left[1];
    }

    if ( sample_index < sample_count ) {
      nextDesc->xfer.dst_inc   = SL_HAL_LDMA_CTRL_DST_INC_ONE;
      nextDesc->xfer.dst_addr  = (uint32_t)&sample_buffer[sample_index];

      if ((sample_count - sample_index) > MIC_I2S_MAX_XFER) {
        nextDesc->xfer.xfer_count = MIC_I2S_MAX_XFER - 1;
        sample_index += MIC_I2S_MAX_XFER;
      } else {
        nextDesc->xfer.xfer_count = (sample_count - sample_index) - 1;
        sample_index += (sample_count - sample_index);
      }
    } else {
      nextDesc->xfer.dst_inc   = SL_HAL_LDMA_CTRL_DST_INC_NONE;
      nextDesc->xfer.xfer_count = MIC_I2S_MAX_XFER - 1;
      nextDesc->xfer.dst_addr  = (uint32_t)&sample_left;
    }
    /* Sample buffer is complete if both descriptors have returned back to default */
    if ( (dma_descriptor_left[0].xfer.dst_inc == SL_HAL_LDMA_CTRL_DST_INC_NONE)
         && (dma_descriptor_left[1].xfer.dst_inc == SL_HAL_LDMA_CTRL_DST_INC_NONE) ) {
      reading_samples_to_buffer = false;
      sl_mic_stop();
    }
  } else if (streaming_in_progress) {
    uint32_t idx_next = 1 - (sequenceNo % 2);

    if (buffer_ready_callback) {
      buffer_ready_callback(streaming_buffer[idx_next], sample_count / num_channels);
    }
  }

  return true;
}
#endif //__has_include("sl_mic_i2s_config.h")

/** @endcond */

/** @} {end addtogroup Mic_i2s} */
