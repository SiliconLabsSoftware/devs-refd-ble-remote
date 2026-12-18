/***************************************************************************//**
 * @file
 * @brief
 * @version 1.0.0
 *******************************************************************************
 * # License
 * <b>Copyright 2022 Silicon Laboratories Inc. www.silabs.com</b>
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
#ifndef SL_TRANSMITTER_HW_CONFIG_H
#define SL_TRANSMITTER_HW_CONFIG_H
#ifdef __cplusplus
extern "C" {
#endif

// Utility macros -------------------------------------------------------------
// This macro is used to set/get a port and pin number into a single 16-bit value.
#define HW_CNF_PORT_PIN_SET(port, pin)        ((port << 8) | pin)
#define HW_CNF_PORT_PIN_GET_PORT(port_pin)    ((GPIO_Port_TypeDef)(port_pin >> 8))
#define HW_CNF_PORT_PIN_GET_PIN(port_pin)     ((uint8_t)(port_pin & 0xFF))

// Hardware revisions --------------------------------------------------------
#define HW_CNF_HW_VERSION_THUNDERBOARD        1
// SIMPLE family (existing cost-effective board), reserved range 1..99
#define HW_CNF_HW_VERSION_REMOTE_V1           2
#define HW_CNF_HW_VERSION_REMOTE_V2           3
#define HW_CNF_HW_FAMILY_SIMPLE_MIN           HW_CNF_HW_VERSION_REMOTE_V1
#define HW_CNF_HW_FAMILY_SIMPLE_MAX           HW_CNF_HW_VERSION_REMOTE_V2
// ADVANCED family (new MCU / new pinout), reserved range 100..199
#define HW_CNF_HW_VERSION_REMOTE_ADVANCED_V1  100
#define HW_CNF_HW_FAMILY_ADVANCED_MIN         HW_CNF_HW_VERSION_REMOTE_ADVANCED_V1
#define HW_CNF_HW_FAMILY_ADVANCED_MAX         HW_CNF_HW_VERSION_REMOTE_ADVANCED_V1
// Select default revision
#ifndef _HW_CNF_HW_VERSION
  #define _HW_CNF_HW_VERSION                   HW_CNF_HW_VERSION_REMOTE_ADVANCED_V1
#endif
//THIS MACRO MUST BE USED WITH THE ABOVE LIST!
//If this file is not included then the macro check will be always true regardless of the actual board type (0 == 0) (in the preprocessor phase).
//However if a macro like function is used then it will be a compilation time error.
#define HW_CNF_HW_VERSION_IS(board_hw_version)         ((_HW_CNF_HW_VERSION) == (board_hw_version))
#define HW_CNF_HW_VERSION_GREATER_EQ(board_hw_version) ((_HW_CNF_HW_VERSION) >= (board_hw_version))
#define HW_CNF_HW_VERSION_IN_RANGE(min, max)           ((_HW_CNF_HW_VERSION) >= (min) && (_HW_CNF_HW_VERSION) <= (max))
//
#define HW_CNF_HW_FAMILY_IS_SIMPLE()                   HW_CNF_HW_VERSION_IN_RANGE(HW_CNF_HW_FAMILY_SIMPLE_MIN, HW_CNF_HW_FAMILY_SIMPLE_MAX)
#define HW_CNF_HW_FAMILY_IS_ADVANCED()                 HW_CNF_HW_VERSION_IN_RANGE(HW_CNF_HW_FAMILY_ADVANCED_MIN, HW_CNF_HW_FAMILY_ADVANCED_MAX)

// Hardware revision verification ---------------------------------------------
#if _HW_CNF_HW_VERSION == 0
  #error "Invalid hardware version defined in the project configuration!"
#elif !HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_THUNDERBOARD) && !HW_CNF_HW_FAMILY_IS_SIMPLE() && !HW_CNF_HW_FAMILY_IS_ADVANCED()
  #error "Invalid hardware version: not in any defined HW family range"
#elif HW_CNF_HW_FAMILY_SIMPLE_MIN > HW_CNF_HW_FAMILY_SIMPLE_MAX
  #error "Invalid simple family range defined!"
#elif HW_CNF_HW_FAMILY_ADVANCED_MIN > HW_CNF_HW_FAMILY_ADVANCED_MAX
  #error "Invalid advanced family range defined!"
#elif HW_CNF_HW_FAMILY_SIMPLE_MAX >= HW_CNF_HW_FAMILY_ADVANCED_MIN
  #error "Invalid family ranges defined!"
#endif

// DCDC configuration ---------------------------------------------------------
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_REMOTE_V1)
  #define HW_CNF_DCDC_BYPASS_ENABLE               1
#else
  #define HW_CNF_DCDC_BYPASS_ENABLE               0
#endif

// Power control --------------------------------------------------------------
#if HW_CNF_HW_FAMILY_IS_SIMPLE() && HW_CNF_HW_VERSION_GREATER_EQ(HW_CNF_HW_VERSION_REMOTE_V2)
  #define HW_CNF_SS_PWR_CTRL_IO_PORT              SL_GPIO_PORT_C
  #define HW_CNF_SS_PWR_CTRL_IO_PIN               3
#elif HW_CNF_HW_FAMILY_IS_ADVANCED()
// IMU + I2C bus power.
  #define HW_CNF_SS_PWR_CTRL_IMU_I2C_PORT         SL_GPIO_PORT_C
  #define HW_CNF_SS_PWR_CTRL_IMU_I2C_PIN          6
// Microphone power.
  #define HW_CNF_SS_PWR_CTRL_MIC_PWR_PORT         SL_GPIO_PORT_C
  #define HW_CNF_SS_PWR_CTRL_MIC_PWR_PIN          8
// LEDs and Buzzer boost enable
  #define HW_CNF_SS_PWR_CTRL_BOOST_EN_PORT        SL_GPIO_PORT_A
  #define HW_CNF_SS_PWR_CTRL_BOOST_EN_PIN         9
#endif

// Battery measurement --------------------------------------------------------
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_REMOTE_V2)
  #define HW_CNF_BATTERY_MEAS_ADC_IN              iadcPosInputPortAPin8
  #define HW_CNF_BATTERY_MEAS_ADC_BUS_ALLOC()     (GPIO->ABUSALLOC |= GPIO_ABUSALLOC_AEVEN1_ADC0)
  #define HW_CNF_BATTERY_MEAS_CNV_MULT            (22 + 82)
  #define HW_CNF_BATTERY_MEAS_CNV_DIV             (22)
  #define HW_CNF_BATTERY_MEAS_CNV_DELAY_MS        25
#else
  #define HW_CNF_BATTERY_MEAS_ADC_IN              iadcPosInputAvdd
  #define HW_CNF_BATTERY_MEAS_ADC_BUS_ALLOC()
  #define HW_CNF_BATTERY_MEAS_CNV_MULT            (4)
  #define HW_CNF_BATTERY_MEAS_CNV_DIV             (1)
  #define HW_CNF_BATTERY_MEAS_CNV_DELAY_MS        0
#endif

// Key matrix driver ----------------------------------------------------------
#define HW_CNF_KEY_MATRIX_TIMER_TIME_OUT_CHANGE_SETTLE_US    100
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_THUNDERBOARD)
   #define _HW_CNF_KEY_MATRIX_ROWS_RAW_LIST \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 5),   \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_D, 2)
  #define _HW_CNF_KEY_MATRIX_COLS_RAW_LIST \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 7),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_D, 3)
#elif HW_CNF_HW_FAMILY_IS_SIMPLE()
  #define _HW_CNF_KEY_MATRIX_ROWS_RAW_LIST \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_C, 7),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_C, 5),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_C, 0),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_D, 2),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_B, 3),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_B, 1)
  #define _HW_CNF_KEY_MATRIX_COLS_RAW_LIST \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_B, 4),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_B, 2),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_B, 0),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 0),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 3),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 4),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 6),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 7)
#elif HW_CNF_HW_FAMILY_IS_ADVANCED()
  #define _HW_CNF_KEY_MATRIX_ROWS_RAW_LIST \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_C, 5),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_C, 0),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_D, 2),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_D, 5),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_B, 3),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_B, 1)
  #define _HW_CNF_KEY_MATRIX_COLS_RAW_LIST \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_B, 4),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_B, 2),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_B, 0),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 0),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 3),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 4),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 6),  \
  HW_CNF_PORT_PIN_SET(SL_GPIO_PORT_A, 7)
#endif
#define HW_CNF_KEY_MATRIX_ROWS { _HW_CNF_KEY_MATRIX_ROWS_RAW_LIST }
#define HW_CNF_KEY_MATRIX_COLS { _HW_CNF_KEY_MATRIX_COLS_RAW_LIST }

// Remote voice button --------------------------------------------------------
// !!! Application-side switch ID: 0-BASED index into the key matrix
//     (i.e. schematic_id - 1, so schematic SW04 -> ID 3, schematic SW29 -> ID 28). !!!
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_THUNDERBOARD)
  #define HW_CNF_REMOTE_VOICE_BUTTON_ID                   3
#else
  #define HW_CNF_REMOTE_VOICE_BUTTON_ID                   28
#endif

// Bootloader recovery key SW combination -------------------------------------
// !!! Bootloader-side switch IDs: 1-BASED, taken straight from the schematic
//     (e.g. schematic SW01 -> 1, SW48 -> 48). This is intentionally DIFFERENT
//     from HW_CNF_REMOTE_VOICE_BUTTON_ID above (which is 0-based). !!!
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_THUNDERBOARD)
  #define HW_CNF_BOOTLOADER_RECOVERY_KEY_SW_COMBINATION   { 1, 4 }
#else
  #define HW_CNF_BOOTLOADER_RECOVERY_KEY_SW_COMBINATION   { 28, 48 }
#endif

// Microphone driver ---------------------------------------------------------
#define HW_CNF_MIC_WAKE_SENSOR_T5848                  1
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_THUNDERBOARD)
  #define HW_CNF_MIC_IO_ENABLE_PORT                   SL_GPIO_PORT_A
  #define HW_CNF_MIC_IO_ENABLE_PIN                    0
  #define HW_CNF_MIC_IO_PDM_CLK_PORT                  SL_GPIO_PORT_C
  #define HW_CNF_MIC_IO_PDM_CLK_PIN                   6
  #define HW_CNF_MIC_IO_PDM_DATA_PORT                 SL_GPIO_PORT_C
  #define HW_CNF_MIC_IO_PDM_DATA_PIN                  7
#elif HW_CNF_HW_FAMILY_IS_SIMPLE()
  #define HW_CNF_MIC_IO_PDM_CLK_PORT                  SL_GPIO_PORT_C
  #define HW_CNF_MIC_IO_PDM_CLK_PIN                   6
  #define HW_CNF_MIC_IO_PDM_DATA_PORT                 SL_GPIO_PORT_C
  #define HW_CNF_MIC_IO_PDM_DATA_PIN                  4
#elif HW_CNF_HW_FAMILY_IS_ADVANCED()
  #define HW_CNF_MIC_WAKE_SENSOR                      HW_CNF_MIC_WAKE_SENSOR_T5848
  #define HW_CNF_MIC_IO_I2S_DATA_PORT                 SL_GPIO_PORT_C
  #define HW_CNF_MIC_IO_I2S_DATA_PIN                  2
  #define HW_CNF_MIC_IO_I2S_WS_PORT                   SL_GPIO_PORT_C
  #define HW_CNF_MIC_IO_I2S_WS_PIN                    3
  #define HW_CNF_MIC_IO_I2S_SCK_PORT                  SL_GPIO_PORT_C
  #define HW_CNF_MIC_IO_I2S_SCK_PIN                   4
  #define HW_CNF_MIC_IO_WAKE_PORT                     SL_GPIO_PORT_C
  #define HW_CNF_MIC_IO_WAKE_PIN                      7
  #define HW_CNF_MIC_IO_THSSEL_PORT                   SL_GPIO_PORT_C
  #define HW_CNF_MIC_IO_THSSEL_PIN                    9
#else
  #error "Unknown HW family - cannot select microphone pinout"
#endif

// Accelerometer types --------------------------------------------------------
#define HW_CNF_ACC_SENSOR_TYPE_ICM                    1
#define HW_CNF_ACC_SENSOR_TYPE_LIS2DE12               2
#define HW_CNF_ACC_SENSOR_TYPE_LIS2DW12               3
#define HW_CNF_ACC_SENSOR_TYPE_ADXL367                4
#define HW_CNF_ACC_SENSOR_TYPE_PASSIVE                5
// Accelerometer selection ----------------------------------------------------
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_THUNDERBOARD)
  #define HW_CNF_ACC_SENSOR_TYPE                      HW_CNF_ACC_SENSOR_TYPE_ICM
#elif HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_REMOTE_V1)
  #define HW_CNF_ACC_SENSOR_TYPE                      HW_CNF_ACC_SENSOR_TYPE_LIS2DW12
#elif HW_CNF_HW_FAMILY_IS_SIMPLE()
  #define HW_CNF_ACC_SENSOR_TYPE                      HW_CNF_ACC_SENSOR_TYPE_ADXL367
#elif HW_CNF_HW_FAMILY_IS_ADVANCED()
  #define HW_CNF_ACC_SENSOR_TYPE                      HW_CNF_ACC_SENSOR_TYPE_PASSIVE
#else
  #error "Unknown HW family - cannot select accelerometer sensor type"
#endif
// LIS2Dx12 specific configuration --------------------------------------------
#define HW_CNF_ACC_LIS2Dx12_I2C_SDA_PORT              SL_GPIO_PORT_C
#define HW_CNF_ACC_LIS2Dx12_I2C_SDA_PIN               1
#define HW_CNF_ACC_LIS2Dx12_I2C_SCL_PORT              SL_GPIO_PORT_C
#define HW_CNF_ACC_LIS2Dx12_I2C_SCL_PIN               2
#define HW_CNF_ACC_LIS2Dx12_INT_PORT                  SL_GPIO_PORT_A
#define HW_CNF_ACC_LIS2Dx12_INT_PIN                   5
// ADXL367 specific configuration ----------------------------------------------
#if HW_CNF_HW_FAMILY_IS_ADVANCED()
  #define HW_CNF_ACC_ADXL367_I2C_SDA_PORT             SL_GPIO_PORT_D
  #define HW_CNF_ACC_ADXL367_I2C_SDA_PIN              0
  #define HW_CNF_ACC_ADXL367_I2C_SCL_PORT             SL_GPIO_PORT_C
  #define HW_CNF_ACC_ADXL367_I2C_SCL_PIN              1
  #define HW_CNF_ACC_ADXL367_INT_PORT                 SL_GPIO_PORT_A
  #define HW_CNF_ACC_ADXL367_INT_PIN                  5
#else
  #define HW_CNF_ACC_ADXL367_I2C_SDA_PORT             HW_CNF_ACC_LIS2Dx12_I2C_SDA_PORT
  #define HW_CNF_ACC_ADXL367_I2C_SDA_PIN              HW_CNF_ACC_LIS2Dx12_I2C_SDA_PIN
  #define HW_CNF_ACC_ADXL367_I2C_SCL_PORT             HW_CNF_ACC_LIS2Dx12_I2C_SCL_PORT
  #define HW_CNF_ACC_ADXL367_I2C_SCL_PIN              HW_CNF_ACC_LIS2Dx12_I2C_SCL_PIN
  #define HW_CNF_ACC_ADXL367_INT_PORT                 HW_CNF_ACC_LIS2Dx12_INT_PORT
  #define HW_CNF_ACC_ADXL367_INT_PIN                  HW_CNF_ACC_LIS2Dx12_INT_PIN
#endif
// ICM-20648 specific configuration -------------------------------------------
#define HW_CNF_ACC_ICM_20648_SPI_MOSI_PORT            SL_GPIO_PORT_C
#define HW_CNF_ACC_ICM_20648_SPI_MOSI_PIN             0
#define HW_CNF_ACC_ICM_20648_SPI_MISO_PORT            SL_GPIO_PORT_C
#define HW_CNF_ACC_ICM_20648_SPI_MISO_PIN             1
#define HW_CNF_ACC_ICM_20648_SPI_CLK_PORT             SL_GPIO_PORT_C
#define HW_CNF_ACC_ICM_20648_SPI_CLK_PIN              2
#define HW_CNF_ACC_ICM_20648_SPI_CS_PORT              SL_GPIO_PORT_B
#define HW_CNF_ACC_ICM_20648_SPI_CS_PIN               2
#define HW_CNF_ACC_ICM_20648_INT_PORT                 SL_GPIO_PORT_B
#define HW_CNF_ACC_ICM_20648_INT_PIN                  3
#define HW_CNF_ACC_ICM_20648_ENABLE_PORT              SL_GPIO_PORT_B
#define HW_CNF_ACC_ICM_20648_ENABLE_PIN               4
// Passive tilt/vibration sensor specific configuration -----------------------
#define HW_CNF_ACC_PASSIVE_INT_PORT                   SL_GPIO_PORT_A
#define HW_CNF_ACC_PASSIVE_INT_PIN                    5
// EM4 wakeup pin for accelerometer interrupt ----------------------------------
#if !defined(HW_CNF_ACC_SENSOR_TYPE) /* Sensor disabled */
  #define _HW_CNF_ACC_SENSOR_DEEP_SLEEP_PINS_RAW_LIST
#elif HW_CNF_ACC_SENSOR_TYPE == HW_CNF_ACC_SENSOR_TYPE_ICM && !defined(HW_CNF_ACC_ICM_20648_ENABLE_PORT)
  #define _HW_CNF_ACC_SENSOR_DEEP_SLEEP_PINS_RAW_LIST \
  HW_CNF_PORT_PIN_SET(HW_CNF_ACC_ICM_20648_INT_PORT, HW_CNF_ACC_ICM_20648_INT_PIN)
#elif HW_CNF_ACC_SENSOR_TYPE == HW_CNF_ACC_SENSOR_TYPE_ICM && defined(HW_CNF_ACC_ICM_20648_ENABLE_PORT)
  #define _HW_CNF_ACC_SENSOR_DEEP_SLEEP_PINS_RAW_LIST                               \
  HW_CNF_PORT_PIN_SET(HW_CNF_ACC_ICM_20648_INT_PORT, HW_CNF_ACC_ICM_20648_INT_PIN), \
  HW_CNF_PORT_PIN_SET(HW_CNF_ACC_ICM_20648_ENABLE_PORT, HW_CNF_ACC_ICM_20648_ENABLE_PIN)
#elif HW_CNF_ACC_SENSOR_TYPE == HW_CNF_ACC_SENSOR_TYPE_LIS2DE12 \
  || HW_CNF_ACC_SENSOR_TYPE == HW_CNF_ACC_SENSOR_TYPE_LIS2DW12
  #define _HW_CNF_ACC_SENSOR_DEEP_SLEEP_PINS_RAW_LIST \
  HW_CNF_PORT_PIN_SET(HW_CNF_ACC_LIS2Dx12_INT_PORT, HW_CNF_ACC_LIS2Dx12_INT_PIN)
#elif HW_CNF_ACC_SENSOR_TYPE == HW_CNF_ACC_SENSOR_TYPE_ADXL367
  #define _HW_CNF_ACC_SENSOR_DEEP_SLEEP_PINS_RAW_LIST \
  HW_CNF_PORT_PIN_SET(HW_CNF_ACC_ADXL367_INT_PORT, HW_CNF_ACC_ADXL367_INT_PIN)
#elif HW_CNF_ACC_SENSOR_TYPE == HW_CNF_ACC_SENSOR_TYPE_PASSIVE
  #define _HW_CNF_ACC_SENSOR_DEEP_SLEEP_PINS_RAW_LIST \
  HW_CNF_PORT_PIN_SET(HW_CNF_ACC_PASSIVE_INT_PORT, HW_CNF_ACC_PASSIVE_INT_PIN)
#else
  #error "Unknown accelerometer sensor type!"
#endif

// IMU types ------------------------------------------------------------------
#define HW_CNF_IMU_SENSOR_TYPE_LSM6DSM                1
// IMU selection --------------------------------------------------------------
#if HW_CNF_HW_FAMILY_IS_ADVANCED()
  #define HW_CNF_IMU_SENSOR_TYPE                      HW_CNF_IMU_SENSOR_TYPE_LSM6DSM
#endif
// IMU general configuration --------------------------------------------------
#ifdef HW_CNF_ACC_SENSOR_TYPE /* If there is an accelerometer sensor, use the EM2 interrupt pin --> IMU sleeps in EM4 */
  #define HW_CNF_IMU_SLEEP_IN_EM4                     1
#else
  #define HW_CNF_IMU_SLEEP_IN_EM4                     0
#endif
// LSM6DSM specific configuration ---------------------------------------------
#define HW_CNF_IMU_LSM6DSM_I2C_SDA_PORT               SL_GPIO_PORT_D
#define HW_CNF_IMU_LSM6DSM_I2C_SDA_PIN                0
#define HW_CNF_IMU_LSM6DSM_I2C_SCL_PORT               SL_GPIO_PORT_C
#define HW_CNF_IMU_LSM6DSM_I2C_SCL_PIN                1
#if HW_CNF_IMU_SLEEP_IN_EM4
  #define HW_CNF_IMU_LSM6DSM_INT_PORT                 SL_GPIO_PORT_B
  #define HW_CNF_IMU_LSM6DSM_INT_PIN                  5
#else
  #define HW_CNF_IMU_LSM6DSM_INT_PORT                 SL_GPIO_PORT_A
  #define HW_CNF_IMU_LSM6DSM_INT_PIN                  5
#endif

// IR LED ---------------------------------------------------------------------
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_THUNDERBOARD)
  #define HW_CNF_IR_TIMER_MODULATOR_NUM               3
  #define HW_CNF_IR_TIMER_CARRIER_NUM                 2
  #define HW_CNF_IR_LED_IO_PORT                       SL_GPIO_PORT_A
  #define HW_CNF_IR_LED_IO_PIN                        6
#elif HW_CNF_HW_FAMILY_IS_SIMPLE()
  #define HW_CNF_IR_TIMER_MODULATOR_NUM               4
  #define HW_CNF_IR_TIMER_CARRIER_NUM                 3
  #define HW_CNF_IR_LED_IO_PORT                       SL_GPIO_PORT_D
  #define HW_CNF_IR_LED_IO_PIN                        3
#elif HW_CNF_HW_FAMILY_IS_ADVANCED()
  #define HW_CNF_IR_TIMER_MODULATOR_NUM               4
  #define HW_CNF_IR_TIMER_CARRIER_NUM                 3
  #define HW_CNF_IR_LED_IO_PORT                       SL_GPIO_PORT_D
  #define HW_CNF_IR_LED_IO_PIN                        4
#else
  #error "Unknown HW family - cannot select IR LED pinout"
#endif

// LED timers -----------------------------------------------------------------
#define HW_CNF_LED_PWM_TIMER_NUM                      1
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_THUNDERBOARD)
  #define HW_CNF_LED_EFFECT_TIMER_NUM                 4
#else
  #define HW_CNF_LED_EFFECT_TIMER_NUM                 2
#endif

// Buzzer ----------------------------------------------------------------------
#if HW_CNF_HW_FAMILY_IS_ADVANCED()
// The buzzer rail is gated by BOOST_EN
  #define HW_CNF_BUZZER_PRESENT                       1
  #define HW_CNF_BUZZER_IO_PORT                       SL_GPIO_PORT_A
  #define HW_CNF_BUZZER_IO_PIN                        8
  #define HW_CNF_BUZZER_TIMER_NUM                     0
  #define HW_CNF_BUZZER_NOMINAL_FREQ_HZ               4000
#endif

// TIMER configuration check ---------------------------------------------------
#if HW_CNF_LED_PWM_TIMER_NUM == HW_CNF_IR_TIMER_MODULATOR_NUM     \
  || HW_CNF_LED_PWM_TIMER_NUM == HW_CNF_IR_TIMER_CARRIER_NUM      \
  || HW_CNF_LED_PWM_TIMER_NUM == HW_CNF_LED_EFFECT_TIMER_NUM      \
  || HW_CNF_IR_TIMER_MODULATOR_NUM == HW_CNF_IR_TIMER_CARRIER_NUM \
  || HW_CNF_IR_TIMER_MODULATOR_NUM == HW_CNF_LED_EFFECT_TIMER_NUM \
  || HW_CNF_IR_TIMER_CARRIER_NUM == HW_CNF_LED_EFFECT_TIMER_NUM
  #error "Same timer was assigned to 1 or multiple components!"
#endif
#if HW_CNF_BUZZER_PRESENT
  #if HW_CNF_BUZZER_TIMER_NUM == HW_CNF_LED_PWM_TIMER_NUM     \
  || HW_CNF_BUZZER_TIMER_NUM == HW_CNF_LED_EFFECT_TIMER_NUM   \
  || HW_CNF_BUZZER_TIMER_NUM == HW_CNF_IR_TIMER_MODULATOR_NUM \
  || HW_CNF_BUZZER_TIMER_NUM == HW_CNF_IR_TIMER_CARRIER_NUM
    #error "Buzzer timer collides with another component!"
  #endif
#endif

// LED activity ----------------------------------------------------------------
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_THUNDERBOARD)
  #define HW_CNF_LED_ACTIVITY_IO_PORT                 1
  #define HW_CNF_LED_ACTIVITY_IO_PIN                  0
#elif HW_CNF_HW_FAMILY_IS_SIMPLE()
  #define HW_CNF_LED_ACTIVITY_IO_PORT                 3
  #define HW_CNF_LED_ACTIVITY_IO_PIN                  0
#elif HW_CNF_HW_FAMILY_IS_ADVANCED()
  #define HW_CNF_LED_ACTIVITY_IO_PORT                 3
  #define HW_CNF_LED_ACTIVITY_IO_PIN                  1
#else
  #error "Unknown HW family - cannot select LED activity pinout"
#endif

// LED backlight ----------------------------------------------------------------
#if HW_CNF_HW_VERSION_IS(HW_CNF_HW_VERSION_THUNDERBOARD)
  #define HW_CNF_LED_BACKLIGHT_IO_PORT                0
  #define HW_CNF_LED_BACKLIGHT_IO_PIN                 3
#elif HW_CNF_HW_FAMILY_IS_SIMPLE()
  #define HW_CNF_LED_BACKLIGHT_IO_PORT                3
  #define HW_CNF_LED_BACKLIGHT_IO_PIN                 1
#elif HW_CNF_HW_FAMILY_IS_ADVANCED()
  #define HW_CNF_LED_BACKLIGHT_IO_PORT                3
  #define HW_CNF_LED_BACKLIGHT_IO_PIN                 3
#else
  #error "Unknown HW family - cannot select LED backlight pinout"
#endif

#ifdef __cplusplus
}
#endif
  #endif // SL_TRANSMITTER_HW_CONFIG_H
