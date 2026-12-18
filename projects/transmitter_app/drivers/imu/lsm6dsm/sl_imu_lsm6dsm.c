/***************************************************************************//**
 * @file sl_imu_lsm6dsm.c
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
#include <stddef.h>
#include <stdlib.h>
#include "assert.h"
#include "em_cmu.h"
#include "em_i2c.h"
#include "em_gpio.h"
#include "sl_gpio.h"
#include "sl_i2c_drv.h"
#include "sl_imu_types.h"
#include "sl_system_config.h"
#include "sl_sleeptimer.h"
#include "lsm6dsm_reg.h"

// Macros ----------------------------------------------------------------------
#define LSM6DSM_I2C_ADDR              LSM6DSM_I2C_ADD_L

#define _LSM6DSM_ODR_SFX_12           12Hz5
#define _LSM6DSM_ODR_SFX_26           26Hz
#define _LSM6DSM_ODR_SFX_52           52Hz
#define _LSM6DSM_ODR_SFX_104          104Hz
#define _LSM6DSM_ODR_SFX_208          208Hz
#define _LSM6DSM_ODR_SFX_416          416Hz
#define _LSM6DSM_ODR_SFX_833          833Hz
#define _LSM6DSM_ODR_SFX_1660         1k66Hz
#define _LSM6DSM_ODR_SFX_3330         3k33Hz
#define _LSM6DSM_ODR_SFX_6660         6k66Hz
#define _LSM6DSM_ODR_SFX(hz)          CAT2(_LSM6DSM_ODR_SFX_, hz)
#define LSM6DSM_ACC_FS_CFG            CAT3(LSM6DSM_, SYS_CNF_IMU_LSM6DSM_ACC_FS_G, g)
#define LSM6DSM_GYRO_FS_CFG           CAT3(LSM6DSM_, SYS_CNF_IMU_LSM6DSM_GYRO_FS_DPS, dps)
#define LSM6DSM_ACC_ODR_CFG           CAT2(LSM6DSM_XL_ODR_, _LSM6DSM_ODR_SFX(SYS_CNF_IMU_LSM6DSM_ACC_ODR_HZ))
#define LSM6DSM_GYRO_ODR_CFG          CAT2(LSM6DSM_GY_ODR_, _LSM6DSM_ODR_SFX(SYS_CNF_IMU_LSM6DSM_GYRO_ODR_HZ))
#define LSM6DSM_FIFO_ODR_CFG          CAT2(LSM6DSM_FIFO_, _LSM6DSM_ODR_SFX(SYS_CNF_IMU_LSM6DSM_ACC_ODR_HZ))
SL_STATIC_ASSERT(SYS_CNF_IMU_LSM6DSM_ACC_ODR_HZ == SYS_CNF_IMU_LSM6DSM_GYRO_ODR_HZ,
                 "LSM6DSM FIFO has a single ODR: accelerometer and gyro ODR must match");

// CTRL3_C bit positions (full register values, no R-M-W).
#define LSM6DSM_CTRL3_C_SW_RESET      0x01U
#define LSM6DSM_CTRL3_C_IF_INC        0x04U
#define LSM6DSM_CTRL3_C_BDU           0x40U
#define LSM6DSM_CTRL3_C_DEFAULT       (LSM6DSM_CTRL3_C_BDU | LSM6DSM_CTRL3_C_IF_INC)

// Composite values for full-register writes (ST enum values are pre-shifted
// for each field's bit position within the register).
#define LSM6DSM_CTRL1_XL_RUN          ((uint8_t)((LSM6DSM_ACC_ODR_CFG  << 4) | (LSM6DSM_ACC_FS_CFG  << 2)))
#define LSM6DSM_CTRL2_G_RUN           ((uint8_t)((LSM6DSM_GYRO_ODR_CFG << 4) | (LSM6DSM_GYRO_FS_CFG << 1)))
#define LSM6DSM_CTRL2_G_OFF           0x00U

#define LSM6DSM_TAP_CFG_WAKEUP        0x80U // interrupts_enable=1, LIR=0 (pulse mode)
#define LSM6DSM_WAKE_UP_DUR_NONE      0x00U
#define LSM6DSM_MD1_CFG_WU            0x20U // int1_wu
#define LSM6DSM_MD1_CFG_OFF           0x00U
#define LSM6DSM_INT1_CTRL_FTH         0x08U // int1_fth (FIFO watermark)

// WAKE_UP_THS resolution: 1 LSB = FS_XL / 64.
#define LSM6DSM_WAKE_UP_THS_LSB_UG    ((SYS_CNF_IMU_LSM6DSM_ACC_FS_G * 1000000U) / 64U)
#define LSM6DSM_WAKE_UP_THS_MAX_RAW   0x3FU

// FIFO configuration.
#ifndef LSM6DSM_FIFO_BUFFER_COUNT
#define LSM6DSM_FIFO_BUFFER_COUNT     8U
#endif
#define LSM6DSM_FIFO_SAMPLE_WORDS     6U // GX,GY,GZ,AX,AY,AZ per sample
#define LSM6DSM_FIFO_SAMPLE_BYTES     (LSM6DSM_FIFO_SAMPLE_WORDS * 2U)
#define LSM6DSM_FIFO_WATERMARK_WORDS  ((SYS_CNF_IMU_LSM6DSM_FIFO_WATERMARK_SAMPLES) *LSM6DSM_FIFO_SAMPLE_WORDS)
#define LSM6DSM_FIFO_BATCH_BYTES      ((SYS_CNF_IMU_LSM6DSM_FIFO_WATERMARK_SAMPLES) *LSM6DSM_FIFO_SAMPLE_BYTES)
SL_STATIC_ASSERT(LSM6DSM_FIFO_BATCH_BYTES <= SYS_CNF_IMU_MAX_SENSOR_DATA_SIZE, "Payload size too big!");

#define LSM6DSM_FIFO_CTRL3_NO_DEC     0x09U // dec_xl=001, dec_gyro=001 (no decimation)
#define LSM6DSM_FIFO_CTRL5_BYPASS     0x00U
#define LSM6DSM_FIFO_CTRL5_RUN        ((uint8_t)((LSM6DSM_FIFO_ODR_CFG << 3) | LSM6DSM_STREAM_MODE))

// Inactivity detection: per-axis raw sample-delta equivalent of the wake-up
// threshold used elsewhere in micro-g.
#define LSM6DSM_INACTIVITY_THS_RAW    ((SYS_CNF_IMU_WAKEUP_THRESHOLD_UG * 32768U) / (SYS_CNF_IMU_LSM6DSM_ACC_FS_G * 1000000U))
#define LSM6DSM_GYRO_INACTIVITY_THS_RAW ((SYS_CNF_IMU_GYRO_ACTIVITY_THRESHOLD_MDPS * 32768U) / (SYS_CNF_IMU_LSM6DSM_GYRO_FS_DPS * 1000U))

#define LSM6DSM_AXIS_ACTIVE(value, previous, threshold) \
  (((uint32_t)abs((value) - (previous))) >= (threshold))

// Function-like register accessors. The compound literal in reg_w() lets the
// macro accept an rvalue while still passing a pointer to the I2C driver.
#define reg_w(reg, val)               sl_i2c_write_register(SYS_CNF_IMU_LSM6DSM_I2C_NUM, LSM6DSM_I2C_ADDR, (reg), &(uint8_t){ (val) }, 1)
#define reg_r(reg, val_ptr)           sl_i2c_read_register(SYS_CNF_IMU_LSM6DSM_I2C_NUM, LSM6DSM_I2C_ADDR, (reg), (val_ptr), 1)
#define reg_rn(reg, buf, len)         sl_i2c_read_register(SYS_CNF_IMU_LSM6DSM_I2C_NUM, LSM6DSM_I2C_ADDR, (reg), (buf), (len))

// Private type definitions ----------------------------------------------------
// Transient runtime state: zero-initialized at every (re)start of sampling and
// at deinit so future fields are picked up by a single aggregate reset.
typedef struct {
  volatile bool xfer_in_progress;
  volatile bool motion_pending;
  volatile uint8_t fifo_write_idx;
  volatile uint8_t fifo_read_idx;
  bool stop_requested;
  bool prev_valid;
  uint32_t active_run;
} lsm6dsm_runtime_t;

// Private function prototypes -------------------------------------------------
static void lsm6dsm_on_gpioint(uint8_t interrupt_number, void *context);
static int lsm6dsm_read_xyz(uint8_t reg, int32_t *x, int32_t *y, int32_t *z, int32_t factor);
static void lsm6dsm_finalize_init(void);
static void lsm6dsm_check_whoami(void);
static void lsm6dsm_apply_static_config(void);
static void lsm6dsm_apply_wakeup_config(void);
static void lsm6dsm_deliver_batch(const sl_imu_sample_t *samples);
static bool lsm6dsm_track_activity(const sl_imu_sample_t *samples);
static void lsm6dsm_sampling_stop(void);
static inline bool lsm6dsm_sample_active(const sl_imu_sample_t *sample, const sl_imu_sample_t *previous);
int sli_imu_sampling_stop_lsm6dsm(void);
int sli_imu_get_config_lsm6dsm(sl_imu_config_t *config);
void sli_imu_on_threshold_reached_event_lsm6dsm(void);
void sli_imu_on_sample_batch_event_lsm6dsm(const sl_imu_sample_t *samples, uint16_t count);

// Private variables -----------------------------------------------------------
static int32_t lsm6dsm_int_number = SL_GPIO_INTERRUPT_UNAVAILABLE;
static bool lsm6dsm_reset_pending;
static uint32_t lsm6dsm_init_started_tick;
static bool lsm6dsm_sampling_active;
static lsm6dsm_runtime_t lsm6dsm_rt;
static const uint8_t lsm6dsm_fifo_read_addr = LSM6DSM_FIFO_DATA_OUT_L;
static sl_imu_sample_t lsm6dsm_fifo_buf[LSM6DSM_FIFO_BUFFER_COUNT][SYS_CNF_IMU_LSM6DSM_FIFO_WATERMARK_SAMPLES];

// Function definitions --------------------------------------------------------
void sli_imu_init_io_lsm6dsm(void)
{
  int sc = sl_i2c_init(SYS_CNF_IMU_LSM6DSM_I2C_NUM,
                       SYS_CNF_IMU_LSM6DSM_I2C_FREQ,
                       HW_CNF_PORT_PIN_SET(HW_CNF_IMU_LSM6DSM_I2C_SCL_PORT, HW_CNF_IMU_LSM6DSM_I2C_SCL_PIN),
                       HW_CNF_PORT_PIN_SET(HW_CNF_IMU_LSM6DSM_I2C_SDA_PORT, HW_CNF_IMU_LSM6DSM_I2C_SDA_PIN));
  SL_ASSERT(sc == 0, "IMU I2C init failure %d!", sc);

  CMU_ClockEnable(cmuClock_GPIO, true);
  const sl_gpio_t gpio = { .port = HW_CNF_IMU_LSM6DSM_INT_PORT, .pin = HW_CNF_IMU_LSM6DSM_INT_PIN };
#if !HW_CNF_IMU_SLEEP_IN_EM4
  sl_gpio_configure_wakeup_em4_interrupt(&gpio, &lsm6dsm_int_number, true, lsm6dsm_on_gpioint, NULL);
#else
  sl_gpio_configure_external_interrupt(&gpio, &lsm6dsm_int_number, SL_GPIO_INTERRUPT_RISING_EDGE, lsm6dsm_on_gpioint, NULL);
#endif
  GPIO_PinModeSet(HW_CNF_IMU_LSM6DSM_INT_PORT, HW_CNF_IMU_LSM6DSM_INT_PIN, gpioModeInput, 0);
  SL_ASSERT(lsm6dsm_int_number != SL_GPIO_INTERRUPT_UNAVAILABLE, "Failed to configure LSM6DSM interrupt pin!");
#if !HW_CNF_IMU_SLEEP_IN_EM4
  lsm6dsm_int_number += _GPIO_EM4WUEN_EM4WUEN_SHIFT;
#endif
  NVIC_ClearPendingIRQ(SW1_IRQn);
  NVIC_SetPriority(SW1_IRQn, SYS_CNF_IRQ_PRIO_I2C_ASYNC);
  NVIC_EnableIRQ(SW1_IRQn);
  SYSCFG->IF_CLR = SYSCFG_IF_SW1;
  SYSCFG->IEN_SET = SYSCFG_IEN_SW1;
}

void sli_imu_init_device_lsm6dsm(void)
{
  GPIO_IntDisable(1 << lsm6dsm_int_number);
  lsm6dsm_rt = (lsm6dsm_runtime_t){ 0 };
#if SYS_CNF_IMU_POWER_ENABLE_PRESENT
  sl_i2c_recover(SYS_CNF_IMU_LSM6DSM_I2C_NUM);
#endif
  reg_w(LSM6DSM_CTRL3_C, LSM6DSM_CTRL3_C_SW_RESET);
  lsm6dsm_init_started_tick = sl_sleeptimer_get_tick_count();
  lsm6dsm_reset_pending = true;
}

void sli_imu_deinit_lsm6dsm(void)
{
  GPIO_IntDisable(1 << lsm6dsm_int_number);
  lsm6dsm_sampling_active = false;
#if SYS_CNF_IMU_POWER_ENABLE_PRESENT
  //disable pull-ups to avoid back-powering the IMU
  GPIO->I2CROUTE[SYS_CNF_IMU_LSM6DSM_I2C_NUM].ROUTEEN = 0; //I2C recover will reset this
  GPIO_PinModeSet(HW_CNF_IMU_LSM6DSM_I2C_SCL_PORT, HW_CNF_IMU_LSM6DSM_I2C_SCL_PIN, gpioModeDisabled, 0);
  GPIO_PinModeSet(HW_CNF_IMU_LSM6DSM_I2C_SDA_PORT, HW_CNF_IMU_LSM6DSM_I2C_SDA_PIN, gpioModeDisabled, 0);
#else
  reg_w(LSM6DSM_CTRL3_C, LSM6DSM_CTRL3_C_SW_RESET);
#endif
}

void sli_imu_process_lsm6dsm(void)
{
  if (lsm6dsm_reset_pending) {
    uint32_t elapsed = sl_sleeptimer_get_tick_count() - lsm6dsm_init_started_tick;
    if (elapsed >= sl_sleeptimer_ms_to_tick(SYS_CNF_IMU_LSM6DSM_STARTUP_DELAY_MS)) {
      lsm6dsm_finalize_init();
    }
  } else if (lsm6dsm_rt.stop_requested) {
    if (!lsm6dsm_rt.xfer_in_progress) {
      lsm6dsm_rt.stop_requested = false;
      lsm6dsm_sampling_stop();
    }
  } else {
    if (lsm6dsm_rt.fifo_read_idx != lsm6dsm_rt.fifo_write_idx) {
      lsm6dsm_deliver_batch(lsm6dsm_fifo_buf[lsm6dsm_rt.fifo_read_idx]);
      lsm6dsm_rt.fifo_read_idx = (lsm6dsm_rt.fifo_read_idx + 1) % LSM6DSM_FIFO_BUFFER_COUNT;
    }
    if (lsm6dsm_rt.motion_pending) {
      lsm6dsm_rt.motion_pending = false;
      sli_imu_on_threshold_reached_event_lsm6dsm();
    }
  }
}

int sli_imu_get_acceleration_lsm6dsm(int32_t *x_ug, int32_t *y_ug, int32_t *z_ug)
{
  return lsm6dsm_read_xyz(LSM6DSM_OUTX_L_XL, x_ug, y_ug, z_ug, SYS_CNF_IMU_LSM6DSM_ACC_FS_G);
}

int sli_imu_get_angular_rate_lsm6dsm(int32_t *x_udps, int32_t *y_udps, int32_t *z_udps)
{
  return lsm6dsm_read_xyz(LSM6DSM_OUTX_L_G, x_udps, y_udps, z_udps, SYS_CNF_IMU_LSM6DSM_GYRO_FS_DPS);
}

int sli_imu_get_config_lsm6dsm(sl_imu_config_t *config)
{
  SL_ASSERT(config != NULL, "Invalid config pointer");

  *config = (sl_imu_config_t) {
    .sample_rate_hz = SYS_CNF_IMU_LSM6DSM_ACC_ODR_HZ,
    .accel_scale_g = SYS_CNF_IMU_LSM6DSM_ACC_FS_G,
    .gyro_scale_dps = SYS_CNF_IMU_LSM6DSM_GYRO_FS_DPS,
  };
  return 0;
}

static int lsm6dsm_read_xyz(uint8_t reg, int32_t *x, int32_t *y, int32_t *z, int32_t factor)
{
  int16_t raw[3];
  int sc = reg_rn(reg, raw, sizeof(raw));
  *x = (int32_t)((raw[0] * factor * 1000000LL) / 32768);
  *y = (int32_t)((raw[1] * factor * 1000000LL) / 32768);
  *z = (int32_t)((raw[2] * factor * 1000000LL) / 32768);
  return sc;
}

int sli_imu_set_thresholds_lsm6dsm(uint32_t x_ug, uint32_t y_ug, uint32_t z_ug)
{
  uint32_t thd_avg = (x_ug + y_ug + z_ug) / 3;
  uint8_t raw = SL_MIN(thd_avg / LSM6DSM_WAKE_UP_THS_LSB_UG, LSM6DSM_WAKE_UP_THS_MAX_RAW);
  return reg_w(LSM6DSM_WAKE_UP_THS, raw);
}

int sli_imu_sampling_start_lsm6dsm(void)
{
  int ret = 0;

  if (lsm6dsm_reset_pending) {
    ret = -EBUSY;
  } else if (!lsm6dsm_sampling_active) {
    lsm6dsm_rt = (lsm6dsm_runtime_t){ 0 };
    reg_w(LSM6DSM_MD1_CFG, LSM6DSM_MD1_CFG_OFF);
    reg_w(LSM6DSM_CTRL2_G, LSM6DSM_CTRL2_G_RUN);
    reg_w(LSM6DSM_FIFO_CTRL5, LSM6DSM_FIFO_CTRL5_RUN);
    lsm6dsm_sampling_active = true;
  }
  return ret;
}

int sli_imu_sampling_stop_lsm6dsm(void)
{
  if (lsm6dsm_sampling_active) {
    lsm6dsm_rt.stop_requested = true;
  }
  return 0;
}

static void lsm6dsm_sampling_stop(void)
{
  if (lsm6dsm_sampling_active) {
    lsm6dsm_sampling_active = false;
    reg_w(LSM6DSM_FIFO_CTRL5, LSM6DSM_FIFO_CTRL5_BYPASS);
    reg_w(LSM6DSM_CTRL2_G, LSM6DSM_CTRL2_G_OFF);
    reg_w(LSM6DSM_MD1_CFG, LSM6DSM_MD1_CFG_WU);
  }
}

void sli_imu_on_i2c_transfer_complete_lsm6dsm(uint8_t i2c_number, int result)
{
  if (i2c_number == SYS_CNF_IMU_LSM6DSM_I2C_NUM && lsm6dsm_rt.xfer_in_progress) {
    lsm6dsm_rt.xfer_in_progress = false;
    if (result == 0) {
      uint8_t new_wr_idx = (lsm6dsm_rt.fifo_write_idx + 1) % LSM6DSM_FIFO_BUFFER_COUNT;
      lsm6dsm_rt.fifo_write_idx = new_wr_idx;
      SL_ASSERT(lsm6dsm_rt.fifo_read_idx != new_wr_idx, "IMU FIFO overflow");
    }
  }
}

static void lsm6dsm_finalize_init(void)
{
  lsm6dsm_check_whoami();
  lsm6dsm_apply_static_config();
  lsm6dsm_apply_wakeup_config();
  lsm6dsm_reset_pending = false;
  GPIO_IntClear(1 << lsm6dsm_int_number);
  GPIO_IntEnable(1 << lsm6dsm_int_number);
}

static void lsm6dsm_check_whoami(void)
{
#if DEBUG
  uint8_t whoami = 0;
  reg_r(LSM6DSM_WHO_AM_I, &whoami);
  SL_ASSERT(whoami == LSM6DSM_ID, "Invalid IMU device ID 0x%02X, expected 0x%02X", whoami, LSM6DSM_ID);
#endif
}

static void lsm6dsm_apply_static_config(void)
{
  reg_w(LSM6DSM_CTRL3_C, LSM6DSM_CTRL3_C_DEFAULT);
  reg_w(LSM6DSM_CTRL1_XL, LSM6DSM_CTRL1_XL_RUN);
  reg_w(LSM6DSM_CTRL2_G, LSM6DSM_CTRL2_G_OFF);
  //FIFO Configuration
  reg_w(LSM6DSM_FIFO_CTRL1, (uint8_t)(LSM6DSM_FIFO_WATERMARK_WORDS & 0xFFU));
  reg_w(LSM6DSM_FIFO_CTRL2, (uint8_t)((LSM6DSM_FIFO_WATERMARK_WORDS >> 8) & 0x07U));
  reg_w(LSM6DSM_FIFO_CTRL3, LSM6DSM_FIFO_CTRL3_NO_DEC);
  reg_w(LSM6DSM_INT1_CTRL, LSM6DSM_INT1_CTRL_FTH);
}

static void lsm6dsm_apply_wakeup_config(void)
{
  // Wake-up routed to INT1 in pulse mode (LIR=0); the MCU GPIO IF latches the edge.
  reg_w(LSM6DSM_TAP_CFG, LSM6DSM_TAP_CFG_WAKEUP);
  reg_w(LSM6DSM_WAKE_UP_DUR, LSM6DSM_WAKE_UP_DUR_NONE);
  sli_imu_set_thresholds_lsm6dsm(SYS_CNF_IMU_WAKEUP_THRESHOLD_UG,
                                 SYS_CNF_IMU_WAKEUP_THRESHOLD_UG,
                                 SYS_CNF_IMU_WAKEUP_THRESHOLD_UG);
  reg_w(LSM6DSM_MD1_CFG, LSM6DSM_MD1_CFG_WU);
}

static void lsm6dsm_on_gpioint(uint8_t interrupt_number, void *context)
{
  (void)interrupt_number;
  (void)context;

  if (lsm6dsm_sampling_active) {
    SYSCFG->IF_SET = SYSCFG_IF_SW1; // Trigger async I2C FIFO read on a low prio IRQ
  } else {
    lsm6dsm_rt.motion_pending = true;
  }
}

void SW1_IRQHandler(void)
{
  SYSCFG->IF_CLR = SYSCFG_IF_SW1;
  if (!lsm6dsm_rt.xfer_in_progress) {
    int sc = sl_i2c_transfer_async(SYS_CNF_IMU_LSM6DSM_I2C_NUM,
                                   LSM6DSM_I2C_ADDR,
                                   SL_I2C_OPERATION_WRITE_READ,
                                   (void *)&lsm6dsm_fifo_read_addr, sizeof(lsm6dsm_fifo_read_addr),
                                   lsm6dsm_fifo_buf[lsm6dsm_rt.fifo_write_idx], LSM6DSM_FIFO_BATCH_BYTES);
    lsm6dsm_rt.xfer_in_progress = (0 == sc);
  }
}

static void lsm6dsm_deliver_batch(const sl_imu_sample_t *samples)
{
  lsm6dsm_rt.motion_pending = lsm6dsm_track_activity(samples);
  sli_imu_on_sample_batch_event_lsm6dsm(samples, SYS_CNF_IMU_LSM6DSM_FIFO_WATERMARK_SAMPLES);

  SL_STATIC_ASSERT(sizeof(sl_imu_sample_t) == LSM6DSM_FIFO_SAMPLE_BYTES, "IMU sample type must match one raw FIFO sample");
  SL_STATIC_ASSERT(offsetof(sl_imu_sample_t, gx) == (0U * sizeof(int16_t)), "IMU sample gx must match raw FIFO layout");
  SL_STATIC_ASSERT(offsetof(sl_imu_sample_t, gy) == (1U * sizeof(int16_t)), "IMU sample gy must match raw FIFO layout");
  SL_STATIC_ASSERT(offsetof(sl_imu_sample_t, gz) == (2U * sizeof(int16_t)), "IMU sample gz must match raw FIFO layout");
  SL_STATIC_ASSERT(offsetof(sl_imu_sample_t, ax) == (3U * sizeof(int16_t)), "IMU sample ax must match raw FIFO layout");
  SL_STATIC_ASSERT(offsetof(sl_imu_sample_t, ay) == (4U * sizeof(int16_t)), "IMU sample ay must match raw FIFO layout");
  SL_STATIC_ASSERT(offsetof(sl_imu_sample_t, az) == (5U * sizeof(int16_t)), "IMU sample az must match raw FIFO layout");
}

static bool lsm6dsm_track_activity(const sl_imu_sample_t *samples)
{
  static sl_imu_sample_t lsm6dsm_previous_sample;
  const sl_imu_sample_t *prev_sample = &lsm6dsm_previous_sample;
  uint16_t i = 0;

  if (!lsm6dsm_rt.prev_valid) {
    lsm6dsm_rt.active_run = 0;
    prev_sample = &samples[i++];
  }

  for (; i < SYS_CNF_IMU_LSM6DSM_FIFO_WATERMARK_SAMPLES; i++) {
    if (!lsm6dsm_sample_active(&samples[i], prev_sample)) {
      lsm6dsm_rt.active_run = 0;
    } else if (++lsm6dsm_rt.active_run >= SYS_CNF_IMU_LSM6DSM_ACTIVITY_TIME) {
      lsm6dsm_rt.prev_valid = false;
      return true;
    }
    prev_sample = &samples[i];
  }

  lsm6dsm_previous_sample = *prev_sample;
  lsm6dsm_rt.prev_valid = true;
  return false;
}

static inline bool lsm6dsm_sample_active(const sl_imu_sample_t *sample, const sl_imu_sample_t *previous)
{
  return LSM6DSM_AXIS_ACTIVE(sample->gx, previous->gx, LSM6DSM_GYRO_INACTIVITY_THS_RAW)
         || LSM6DSM_AXIS_ACTIVE(sample->gy, previous->gy, LSM6DSM_GYRO_INACTIVITY_THS_RAW)
         || LSM6DSM_AXIS_ACTIVE(sample->gz, previous->gz, LSM6DSM_GYRO_INACTIVITY_THS_RAW)
         || LSM6DSM_AXIS_ACTIVE(sample->ax, previous->ax, LSM6DSM_INACTIVITY_THS_RAW)
         || LSM6DSM_AXIS_ACTIVE(sample->ay, previous->ay, LSM6DSM_INACTIVITY_THS_RAW)
         || LSM6DSM_AXIS_ACTIVE(sample->az, previous->az, LSM6DSM_INACTIVITY_THS_RAW);
}

SL_WEAK void sli_imu_on_threshold_reached_event_lsm6dsm(void)
{
}

SL_WEAK void sli_imu_on_sample_batch_event_lsm6dsm(const sl_imu_sample_t *samples, uint16_t count)
{
  (void)samples;
  (void)count;
}
