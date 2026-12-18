/***************************************************************************//**
 * @file sl_ble_ids.h
 * @brief BLE characteristic identifiers shared by the remote and receiver.
 * @ingroup ble_remote_common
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
#ifndef SL_BLE_IDS_H
#define SL_BLE_IDS_H
#ifdef __cplusplus
extern "C" {
#endif

// Includes --------------------------------------------------------------------
// Macros ----------------------------------------------------------------------
// Type definitions ------------------------------------------------------------
/***************************************************************************//**
 * @defgroup ble_remote_common Common APIs
 * @brief Shared interfaces used by the remote, receiver, and host tools.
 *****************************************************************************/
/***************************************************************************//**
 * @brief Identifiers for the GATT characteristics used by the remote protocol.
 ******************************************************************************/
typedef enum {
  SL_BLE_CID_INVALID,                         ///< Invalid characteristic ID.
  //
  SL_BLE_CID_VOICE_AUDIO_DATA,                ///< Voice audio data.
  SL_BLE_CID_VOICE_SAMPLE_RATE,               ///< Voice sample rate.
  SL_BLE_CID_VOICE_FILTER_ENABLE,             ///< Voice filter enable state.
  SL_BLE_CID_VOICE_ENCODING_ENABLE,           ///< Voice encoding enable state.
  SL_BLE_CID_VOICE_TRANSFER_STATUS,           ///< Voice transfer status.
  SL_BLE_CID_VOICE_AUDIO_CHANNELS,            ///< Number of voice channels.
  SL_BLE_CID_KEY_STATUS,                      ///< Key status notification.
  SL_BLE_CID_KEY_CONFIG,                      ///< Key configuration.
  SL_BLE_CID_TEST_BATTERY,                    ///< Battery voltage.
  SL_BLE_CID_TEST_BATTERY_MEAS_TIME,          ///< Battery measurement period.
  SL_BLE_CID_TEST_VOICE_RECORD,               ///< Voice recording control.
  SL_BLE_CID_TEST_MIC_USE_LEFT,               ///< Microphone channel selection.
  SL_BLE_CID_TEST_MIC_PDM_DELAY,              ///< PDM microphone delay.
  SL_BLE_CID_TEST_LED_TX,                     ///< Transmitter LED control.
  SL_BLE_CID_TEST_LED_BACKLIGHT,              ///< Backlight LED control.
  SL_BLE_CID_TEST_KEY_FORCE,                  ///< Forced key event.
  SL_BLE_CID_TEST_ACCELEROMETER,              ///< Accelerometer data.
  SL_BLE_CID_TEST_ACCELEROMETER_THRESHOLD,    ///< Accelerometer threshold.
  SL_BLE_CID_TEST_IMU_SAMPLING_START,         ///< IMU sampling start control.
  SL_BLE_CID_IMU_SENSOR_DATA,                 ///< IMU sensor data.
  SL_BLE_CID_IMU_SENSOR_CONFIG,               ///< IMU sensor configuration.
  SL_BLE_CID_CONTROL_BUZZER,                  ///< Buzzer control.
  SL_BLE_CID_CONTROL_IMU_SAMPLING_ENABLE,     ///< IMU sampling enable state.
  SL_BLE_CID_CONTROL_AUDIO_WAKE_ENABLE,       ///< Audio wake enable state.
  SL_BLE_CID_CONTROL_VOICE_AI_ENABLE,         ///< Voice AI enable state.
  SL_BLE_CID_CONTROL_VOICE_AI_START_STOP,     ///< Voice AI start and stop.
  SL_BLE_CID_CONTROL_AUDIO_WAKE_START_STOP,   ///< Audio wake start and stop.
  SL_BLE_CID_CONTROL_VOICE_AI_DETECTION,      ///< Voice AI detection result.
  //
  SL_BLE_CID_MAX_COUNT,                       ///< Number of characteristic IDs.
} sl_ble_characteristic_id_t;

// Global variables ------------------------------------------------------------
// Function prototypes ---------------------------------------------------------

#ifdef __cplusplus
}
#endif
#endif /* SL_BLE_IDS_H */
