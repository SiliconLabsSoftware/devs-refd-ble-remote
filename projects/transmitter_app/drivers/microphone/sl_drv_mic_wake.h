/***************************************************************************//**
 * @file sl_drv_mic_wake.h
 * @brief Microphone audio-wake driver API.
 * @ingroup ble_remote_transmitter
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
#ifndef SL_DRV_MIC_WAKE_H
#define SL_DRV_MIC_WAKE_H
#ifdef __cplusplus
extern "C" {
#endif
#include <stdbool.h>

// Function prototypes ---------------------------------------------------------

/***************************************************************************//**
 * @brief Initialize the microphone audio-wake path.
 *
 * Only initializes the MCU peripherals and other SW resources, mic is powered
 * down.
 *
 * @return 0 on success, negative errno on failure.
 ******************************************************************************/
int sl_drv_mic_wake_init(void);

/***************************************************************************//**
 * @brief Start the microphone audio-wake path.
 *
 * Enables the AUDIO_WAKE interrupt. If the wake path has not been initialized
 * yet (or was stopped and the microphone was powered down), the AAD
 * configuration defined in sysconfig is programmed first.
 *
 * This function shall be called also when microphone was used and the mic
 * needs to enter again into a sleep mode with wake enabled.
 *
 * @return 0 on success, -ENODEV if disabled by @ref sl_drv_mic_wake_enable,
 *         -EBUSY while the configuration is ongoing or the microphone is
 *         sampling, other negative errno on failure.
 ******************************************************************************/
int sl_drv_mic_wake_start(void);

/***************************************************************************//**
 * @brief Stop the microphone audio-wake path.
 *
 * Disables the AUDIO_WAKE interrupt. If the microphone is no longer used
 * elsewhere, it is also powered down.
 *
 * @return 0 on success, negative errno on failure.
 ******************************************************************************/
int sl_drv_mic_wake_stop(void);

/***************************************************************************//**
 * @brief Allow or inhibit the microphone audio-wake path.
 *
 * Disabling stops the wake path and makes @ref sl_drv_mic_wake_start fail
 * until it is enabled again. Enabling does not start the wake path.
 *
 * @param[in] enable true to allow, false to inhibit the wake path.
 *
 * @return 0 on success, negative errno on failure.
 ******************************************************************************/
int sl_drv_mic_wake_enable(bool enable);

/***************************************************************************//**
 * @brief Returns whether the microphone audio-wake path is allowed.
 *
 * @return true if allowed, false if inhibited via @ref sl_drv_mic_wake_enable.
 ******************************************************************************/
bool sl_drv_mic_wake_is_enabled(void);

/***************************************************************************//**
 * @brief Returns whether the microphone audio-wake path is started.
 *
 * @return true after a successful @ref sl_drv_mic_wake_start until
 *         @ref sl_drv_mic_wake_stop is called, false otherwise.
 ******************************************************************************/
bool sl_drv_mic_wake_is_started(void);

/***************************************************************************//**
 * @brief Returns whether the async configuration is still in progress or not.
 *
 * @warning MUST be called before using the microphone!
 *          Microphone cannot be used (@ref sl_drv_mic_start cannot be called)
 *          until configuration has finished.
 * @return true while configuration is ongoing, false otherwise.
 ******************************************************************************/
bool sl_drv_mic_wake_is_configuration_ongoing(void);

/***************************************************************************//**
 * @brief Enable or disable the AUDIO_WAKE interrupt without changing power state.
 *
 * Useful e.g. to suppress wake events while the microphone is actively
 * recording for voice control.
 *
 * @param[in] enable true to enable the interrupt, false to disable.
 ******************************************************************************/
void sl_drv_mic_wake_interrupt_enable(bool enable);

/***************************************************************************//**
 * @brief Weakly defined callback invoked when the audio-wake threshold is crossed.
 *
 * Called from interrupt context. The default implementation does nothing; the
 * application can override it to react to the event.
 ******************************************************************************/
void sl_drv_mic_on_wake_event(void);

#ifdef __cplusplus
}
#endif
#endif /* SL_DRV_MIC_WAKE_H */
