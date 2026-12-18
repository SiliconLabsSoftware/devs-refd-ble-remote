/***************************************************************************//**
 * @file sl_drv_mic_t5848_wake.c
 * @brief T5848 microphone audio-wake driver. Programs AAD Analog (unlock +
 *        LPF + threshold + enable) over the THSEL one-wire serial protocol
 *        using a synchronous (E)USART as a 100 kHz bit-blaster and LDMA,
 *        then arms the AUDIO_WAKE GPIO IRQ.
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
#define SL_LOG_MODULE_NAME "MicWake"
#include <errno.h>
#include "sl_drv_mic_wake.h"
#include "sl_system_config.h"

#if SYS_CNF_MIC_WAKE_ENABLE && defined(HW_CNF_MIC_WAKE_SENSOR) && HW_CNF_MIC_WAKE_SENSOR == HW_CNF_MIC_WAKE_SENSOR_T5848
#include <string.h>
#include "em_cmu.h"
#include "em_gpio.h"
#include "em_ldma.h"
#include "em_usart.h"
#include "em_eusart.h"
#include "sl_dma_manager.h"
#include "sl_common.h"
#include "sl_gpio.h"
#include "sl_hal_gpio.h"
#include "assert.h"
#include "sl_log.h"
#include "sl_sleep.h"
#include "sl_pwr_ctrl.h"
#include "sl_atomic.h"
#include "sl_mic_i2s_config.h"
#include "sl_drv_mic.h"

// Macros ----------------------------------------------------------------------
#if !defined(HW_CNF_MIC_IO_THSSEL_PORT) \
  || !defined(HW_CNF_MIC_IO_WAKE_PORT)  \
  || !defined(HW_CNF_MIC_IO_I2S_SCK_PORT)
  #error "Mic-wake pins are not defined for the selected hardware family."
#endif
SL_STATIC_ASSERT((SYS_CNF_MIC_WAKE_AAD_A_LPF >= 1) && (SYS_CNF_MIC_WAKE_AAD_A_LPF <= 7), "Invalid LPF configuration value!");
SL_STATIC_ASSERT((SYS_CNF_MIC_WAKE_AAD_A_TH >= 0) && (SYS_CNF_MIC_WAKE_AAD_A_TH <= 15), "Invalid threshold configuration value!");

// One-wire serial protocol bit-slot widths (1 slot = 1 T_CLK = 10 us).
#define MIC_WAKE_TCLK_HZ        100000
#define MIC_WAKE_BITS_PILOT     10   // 1 x T_P HIGH (start)
#define MIC_WAKE_BITS_SPACE     10   // 1 x T_P LOW between symbols
#define MIC_WAKE_BITS_ZERO      10   // 1 x T_P HIGH
#define MIC_WAKE_BITS_ONE       30   // 3 x T_P HIGH
#define MIC_WAKE_BITS_STOP      128  // 128 x T_CLK HIGH
#define MIC_WAKE_PAYLOAD_BITS   24
// write before stopping the clock (datasheet DS-000479 section 5.5.4 step 5).
#define MIC_WAKE_BITS_ACT_HOLD  240
// Settling time after VDD on before the first OWSP write (datasheet "Wake-Up Time" up to 6 ms).
#define MIC_WAKE_BITS_RESET_DELAY 610
#define MIC_WAKE_REENTER_BITS    ((MIC_WAKE_TCLK_HZ / 1000) * 3)
#define MIC_WAKE_REENTER_BYTES   ((MIC_WAKE_REENTER_BITS + 7) / 8)

// T5848 OWSP frame layout: {dev_addr|RW=0, reg_addr, data}.
#define T5848_DEV_ADDR_W        0xA6
#define T5848_FRAME(reg, data) \
  (((uint32_t)T5848_DEV_ADDR_W << 16) | ((uint32_t)(reg) << 8) | (uint32_t)(data))

// AAD register map (only what is needed for AAD Analog).
#define T5848_REG_AAD_EN        0x29
#define T5848_REG_AAD_A_LPF     0x35
#define T5848_REG_AAD_A_TH      0x36
#define T5848_AAD_A_EN_BIT      0x08  // reg 0x29 bit 3

// Length of mic_wake_aad_frames
#define MIC_WAKE_AAD_FRAME_COUNT (sizeof(mic_wake_aad_frames) / sizeof(mic_wake_aad_frames[0]))

// Worst-case bit count of one frame (all-ones payload) plus an inter-frame SPACE.
#define MIC_WAKE_FRAME_BITS_MAX                                        \
  (MIC_WAKE_BITS_PILOT + MIC_WAKE_BITS_SPACE                           \
   + MIC_WAKE_PAYLOAD_BITS * (MIC_WAKE_BITS_ONE + MIC_WAKE_BITS_SPACE) \
   + MIC_WAKE_BITS_STOP + MIC_WAKE_BITS_SPACE)
#define MIC_WAKE_BIT_BUF_SIZE                          \
  ((MIC_WAKE_FRAME_BITS_MAX * MIC_WAKE_AAD_FRAME_COUNT \
    + MIC_WAKE_BITS_ACT_HOLD + MIC_WAKE_BITS_RESET_DELAY + 7) / 8)

// Right now only USART support but can be extended later if needed
#define MIC_WAKE_PERIPH_NAME    USART
#define MIC_WAKE_PERIPH_NUMBER  0
#define MIC_WAKE_CLK_FIELD      CLKROUTE
#define MIC_WAKE_CLK_PEN        CLKPEN
#define MIC_WAKE_PERIPH_INIT()                             \
  do {                                                     \
    USART_InitSync_TypeDef init_ = USART_INITSYNC_DEFAULT; \
    init_.master   = true;                                 \
    init_.msbf     = false;                                \
    init_.baudrate = MIC_WAKE_TCLK_HZ;                     \
    USART_InitSync(MIC_WAKE_PERIPH, &init_);               \
  } while (0)
#define MIC_WAKE_PERIPH_DEINIT()                 \
  do {                                           \
    USART_Enable(MIC_WAKE_PERIPH, usartDisable); \
    USART_Reset(MIC_WAKE_PERIPH);                \
  } while (0)

// Derived once for both kinds via token-paste.
#define MIC_WAKE_PERIPH           CAT2(MIC_WAKE_PERIPH_NAME, MIC_WAKE_PERIPH_NUMBER)
#define MIC_WAKE_CMU_CLOCK        CAT3(cmuClock_, MIC_WAKE_PERIPH_NAME, MIC_WAKE_PERIPH_NUMBER)
#define MIC_WAKE_DMA_SIGNAL       CAT4(ldmaPeripheralSignal_, MIC_WAKE_PERIPH_NAME, MIC_WAKE_PERIPH_NUMBER, _TXBL)
#define MIC_WAKE_GPIO_ROUTE       GPIO->CAT2(MIC_WAKE_PERIPH_NAME, ROUTE)[MIC_WAKE_PERIPH_NUMBER]
#define MIC_WAKE_GPIO_TXROUTE     MIC_WAKE_GPIO_ROUTE.TXROUTE
#define MIC_WAKE_GPIO_CLKROUTE    MIC_WAKE_GPIO_ROUTE.MIC_WAKE_CLK_FIELD
#define MIC_WAKE_GPIO_ROUTEEN     MIC_WAKE_GPIO_ROUTE.ROUTEEN
#define MIC_WAKE_TX_PORT_SHIFT    CAT3(_GPIO_, MIC_WAKE_PERIPH_NAME, _TXROUTE_PORT_SHIFT)
#define MIC_WAKE_TX_PIN_SHIFT     CAT3(_GPIO_, MIC_WAKE_PERIPH_NAME, _TXROUTE_PIN_SHIFT)
#define MIC_WAKE_CLK_PORT_SHIFT   CAT4(_GPIO_, MIC_WAKE_PERIPH_NAME, _, CAT2(MIC_WAKE_CLK_FIELD, _PORT_SHIFT))
#define MIC_WAKE_CLK_PIN_SHIFT    CAT4(_GPIO_, MIC_WAKE_PERIPH_NAME, _, CAT2(MIC_WAKE_CLK_FIELD, _PIN_SHIFT))
#define MIC_WAKE_ROUTEEN_BITS     (CAT3(GPIO_, MIC_WAKE_PERIPH_NAME, _ROUTEEN_TXPEN) \
                                   | CAT4(GPIO_, MIC_WAKE_PERIPH_NAME, _ROUTEEN_, MIC_WAKE_CLK_PEN))
// Currently the component have to use the USART which the I2S uses
SL_STATIC_ASSERT(((uint32_t)MIC_WAKE_PERIPH) == ((uint32_t)SL_MIC_I2S_PERIPHERAL), "Microphone USART peripheral mismatch!");

#define mic_wake_owsp_encode_append_high(buf, idx, count) do { \
    for (size_t _i = 0; _i < (count); _i++, (idx)++) {         \
      (buf)[(idx) >> 3] |= (uint8_t)(1 << ((idx) & 7));        \
    }                                                          \
} while (0)
#define mic_wake_owsp_encode_skip_low(idx, count) ((idx) += (count))

// Private function prototypes -------------------------------------------------
static int  mic_wake_kick_owsp_xfer(const uint8_t *buf, uint16_t size);
static void mic_wake_owsp_encode_all(void);
static void mic_wake_periph_up(void);
static void mic_wake_periph_down(void);
static void mic_wake_dma_irq_callback(void);
static void mic_wake_on_audio_wake_irq(uint8_t int_no, void *context);

// Private variables -----------------------------------------------------------
// Full AAD-A activation sequence: 5x unlock + LPF + TH + enable. Values come
// from sysconfig so the bitstream is fully known and only encoded once at init.
static const uint32_t mic_wake_aad_frames[] = {
  T5848_FRAME(0x5C, 0x00),
  T5848_FRAME(0x3E, 0x00),
  T5848_FRAME(0x6F, 0x00),
  T5848_FRAME(0x3B, 0x00),
  T5848_FRAME(0x4C, 0x00),
  T5848_FRAME(T5848_REG_AAD_A_LPF, SYS_CNF_MIC_WAKE_AAD_A_LPF),
  T5848_FRAME(T5848_REG_AAD_A_TH, SYS_CNF_MIC_WAKE_AAD_A_TH),
  T5848_FRAME(T5848_REG_AAD_EN, T5848_AAD_A_EN_BIT),
};
SL_STATIC_ASSERT(SYS_CNF_MIC_WAKE_AAD_A_LPF <= 7, "AAD A LPF VALUES must be 0-7!");
SL_STATIC_ASSERT(SYS_CNF_MIC_WAKE_AAD_A_TH <= 15, "AAD A LPF VALUES must be 0-15!");

static const uint8_t mic_wake_reenter_buf[MIC_WAKE_REENTER_BYTES];
static uint8_t       mic_wake_bit_buf[MIC_WAKE_BIT_BUF_SIZE];
static uint16_t      mic_wake_bit_buf_used;
static uint8_t       mic_wake_dma_channel;
static int32_t       mic_wake_int_no = SL_GPIO_INTERRUPT_UNAVAILABLE;
static volatile bool mic_wake_xfer_busy;
static bool          mic_wake_initialized;
static bool          mic_wake_enabled = true;
static LDMA_Descriptor_t  mic_wake_dma_desc;
static const LDMA_TransferCfg_t mic_wake_dma_xfer = LDMA_TRANSFER_CFG_PERIPHERAL(MIC_WAKE_DMA_SIGNAL);

// Function definitions --------------------------------------------------------
int sl_drv_mic_wake_init(void)
{
  int ret = 0;
  const sl_gpio_t wake_gpio = {
    .port = HW_CNF_MIC_IO_WAKE_PORT,
    .pin  = HW_CNF_MIC_IO_WAKE_PIN
  };

  // Bitstream is constant for the lifetime of the program, build it once.
  mic_wake_owsp_encode_all();

  // Configure GPIO
  if (SL_GPIO_INTERRUPT_UNAVAILABLE != sl_hal_gpio_get_em4_interrupt_number(&wake_gpio)) { //EM4 capable pin
    ret = sl_gpio_configure_wakeup_em4_interrupt(&wake_gpio, &mic_wake_int_no, true, mic_wake_on_audio_wake_irq, NULL);
    mic_wake_int_no += _GPIO_EM4WUEN_EM4WUEN_SHIFT;
  } else {
    ret = sl_gpio_configure_external_interrupt(&wake_gpio, &mic_wake_int_no, SL_GPIO_INTERRUPT_RISING_EDGE, mic_wake_on_audio_wake_irq, NULL);
  }
  GPIO_PinModeSet(HW_CNF_MIC_IO_WAKE_PORT, HW_CNF_MIC_IO_WAKE_PIN, gpioModeInput, 1); //The API above set pull-up but it is not needed
  SL_ASSERT(0 == ret, "GPIO interrupt config failed!");
  sl_drv_mic_wake_interrupt_enable(false); // armed only after AAD-A programming completes

  //Configure DMA
  ret |= sl_dma_manager_allocate_channel(NULL, &mic_wake_dma_channel);
  SL_ASSERT(SL_STATUS_OK == ret, "LDMA channel allocation failed!");
  ret |= sl_dma_manager_register_channel_irq_callback(NULL, mic_wake_dma_channel, mic_wake_dma_irq_callback);
  SL_ASSERT(SL_STATUS_OK == ret, "LDMA IRQ callback registration failed!");
  return ret;
}

int sl_drv_mic_wake_start(void)
{
  int ret = 0;

  if (!mic_wake_enabled) {
    ret = -ENODEV;
  } else if (mic_wake_xfer_busy || sl_drv_mic_is_running()) { // The USART is shared with the I2S capture
    ret = -EBUSY;
  } else if (!mic_wake_initialized) { // mic config needed
    sl_pwr_ctrl_enable(true, SL_PWR_CTRL_DOMAIN_MIC);
    mic_wake_periph_up();
    ret = mic_wake_kick_owsp_xfer(mic_wake_bit_buf, mic_wake_bit_buf_used);
    SL_ASSERT(0 == ret, "AAD-A enable fail!");
    if (ret) {
      sl_pwr_ctrl_enable(false, SL_PWR_CTRL_DOMAIN_MIC);
    } else {
      mic_wake_initialized = true;
    }
  } else {
    // proper state handling, re-enters to sleep mode with AAD
    mic_wake_periph_up();
    ret = mic_wake_kick_owsp_xfer(mic_wake_reenter_buf, sizeof(mic_wake_reenter_buf));
    SL_ASSERT(0 == ret, "AAD-A enable fail!");
  }
  return ret;
}

int sl_drv_mic_wake_stop(void)
{
  if (mic_wake_initialized) {
    bool owns_teardown = false;
    SL_ATOMIC_SECTION({
      owns_teardown = mic_wake_xfer_busy;
      mic_wake_xfer_busy = false;
    });
    if (owns_teardown) {
      LDMA_StopTransfer(mic_wake_dma_channel);
      mic_wake_periph_down();
    }
    sl_drv_mic_wake_interrupt_enable(false);
    sl_pwr_ctrl_enable(false, SL_PWR_CTRL_DOMAIN_MIC);
    mic_wake_initialized = false;
  }
  return 0;
}

int sl_drv_mic_wake_enable(bool enable)
{
  int ret = enable ? 0 : sl_drv_mic_wake_stop();
  mic_wake_enabled = enable;
  return ret;
}

bool sl_drv_mic_wake_is_enabled(void)
{
  return mic_wake_enabled;
}

bool sl_drv_mic_wake_is_started(void)
{
  return mic_wake_initialized;
}

void sl_drv_mic_wake_interrupt_enable(bool enable)
{
  if (enable) {
    GPIO_IntClear(1 << mic_wake_int_no);
    GPIO_IntEnable(1 << mic_wake_int_no);
  } else {
    GPIO_IntDisable(1 << mic_wake_int_no);
  }
}

bool sl_drv_mic_wake_is_configuration_ongoing(void)
{
  return mic_wake_xfer_busy;
}

static int mic_wake_kick_owsp_xfer(const uint8_t *buf, uint16_t size)
{
  mic_wake_dma_desc = (LDMA_Descriptor_t)LDMA_DESCRIPTOR_SINGLE_M2P_BYTE(buf, &MIC_WAKE_PERIPH->TXDATA, size);
  mic_wake_xfer_busy = true;
  LDMA_StartTransfer(mic_wake_dma_channel, &mic_wake_dma_xfer, &mic_wake_dma_desc);
  return 0;
}

static void mic_wake_owsp_encode_all(void)
{
  size_t idx = 0;

  mic_wake_owsp_encode_skip_low(idx, MIC_WAKE_BITS_RESET_DELAY);
  for (size_t f = 0; f < MIC_WAKE_AAD_FRAME_COUNT; f++) {
    const uint32_t frame = mic_wake_aad_frames[f];

    mic_wake_owsp_encode_append_high(mic_wake_bit_buf, idx, MIC_WAKE_BITS_PILOT);
    mic_wake_owsp_encode_skip_low(idx, MIC_WAKE_BITS_SPACE);
    for (int i = MIC_WAKE_PAYLOAD_BITS - 1; i >= 0; i--) {
      mic_wake_owsp_encode_append_high(mic_wake_bit_buf, idx,
                                       ((frame >> i) & 1) ? MIC_WAKE_BITS_ONE : MIC_WAKE_BITS_ZERO);
      mic_wake_owsp_encode_skip_low(idx, MIC_WAKE_BITS_SPACE);
    }
    mic_wake_owsp_encode_append_high(mic_wake_bit_buf, idx, MIC_WAKE_BITS_STOP);
    // Drop the line LOW between frames so the next PILOT has a clean rising edge.
    if (f + 1 < MIC_WAKE_AAD_FRAME_COUNT) {
      mic_wake_owsp_encode_skip_low(idx, MIC_WAKE_BITS_SPACE);
    }
  }
  // Datasheet section 5.5.4 step 5: keep SCK running with THSEL idle (LOW) for >=2 ms
  mic_wake_owsp_encode_skip_low(idx, MIC_WAKE_BITS_ACT_HOLD);

  mic_wake_bit_buf_used = (uint16_t)((idx + 7) / 8);
  SL_ASSERT(mic_wake_bit_buf_used <= MIC_WAKE_BIT_BUF_SIZE, "Mic-wake bit buffer overflow");
}

static void mic_wake_periph_up(void)
{
  sl_sleep_deep_enable(false);
  CMU_ClockEnable(MIC_WAKE_CMU_CLOCK, true);
  GPIO_PinModeSet(HW_CNF_MIC_IO_THSSEL_PORT, HW_CNF_MIC_IO_THSSEL_PIN, gpioModePushPull, 0);
  GPIO_PinModeSet(HW_CNF_MIC_IO_I2S_SCK_PORT, HW_CNF_MIC_IO_I2S_SCK_PIN, gpioModePushPull, 0);

  MIC_WAKE_PERIPH_INIT();
  MIC_WAKE_GPIO_TXROUTE  = (HW_CNF_MIC_IO_THSSEL_PORT  << MIC_WAKE_TX_PORT_SHIFT)
                           | (HW_CNF_MIC_IO_THSSEL_PIN   << MIC_WAKE_TX_PIN_SHIFT);
  MIC_WAKE_GPIO_CLKROUTE = (HW_CNF_MIC_IO_I2S_SCK_PORT << MIC_WAKE_CLK_PORT_SHIFT)
                           | (HW_CNF_MIC_IO_I2S_SCK_PIN  << MIC_WAKE_CLK_PIN_SHIFT);
  MIC_WAKE_GPIO_ROUTEEN  = MIC_WAKE_ROUTEEN_BITS;
}

static void mic_wake_periph_down(void)
{
  MIC_WAKE_GPIO_ROUTEEN  = 0;
  MIC_WAKE_GPIO_TXROUTE  = 0;
  MIC_WAKE_GPIO_CLKROUTE = 0;
  MIC_WAKE_PERIPH_DEINIT();

  GPIO_PinModeSet(HW_CNF_MIC_IO_THSSEL_PORT, HW_CNF_MIC_IO_THSSEL_PIN, gpioModeDisabled, 0);
  GPIO_PinModeSet(HW_CNF_MIC_IO_I2S_SCK_PORT, HW_CNF_MIC_IO_I2S_SCK_PIN, gpioModeDisabled, 0);
  sl_sleep_deep_enable(true);
}

static void mic_wake_dma_irq_callback(void)
{
  // Race sl_drv_mic_wake_stop() for teardown ownership
  // Do NOTHING if already cleared (stop API won't be called from IRQ -> atomic is not needed)
  if (mic_wake_xfer_busy) {
    mic_wake_xfer_busy = false;
    mic_wake_periph_down();
    sl_drv_mic_wake_interrupt_enable(true);
  }
}

static void mic_wake_on_audio_wake_irq(uint8_t int_no, void *context)
{
  (void)int_no;
  (void)context;
  sl_drv_mic_on_wake_event();
}

SL_WEAK void sl_drv_mic_on_wake_event(void)
{
}

#else // SYS_CNF_MIC_WAKE_ENABLE
int sl_drv_mic_wake_init(void)
{
  return -ENOSYS;
}
int sl_drv_mic_wake_start(void)
{
  return -ENOSYS;
}
int sl_drv_mic_wake_reenter(void)
{
  return -ENOSYS;
}
int sl_drv_mic_wake_stop(void)
{
  return -ENOSYS;
}
int sl_drv_mic_wake_enable(bool enable)
{
  (void)enable;
  return -ENOSYS;
}
bool sl_drv_mic_wake_is_enabled(void)
{
  return false;
}
bool sl_drv_mic_wake_is_started(void)
{
  return false;
}
void sl_drv_mic_wake_interrupt_enable(bool enable)
{
  (void)enable;
}
bool sl_drv_mic_wake_is_configuration_ongoing(void)
{
  return false;
}

#endif // SYS_CNF_MIC_WAKE_ENABLE
