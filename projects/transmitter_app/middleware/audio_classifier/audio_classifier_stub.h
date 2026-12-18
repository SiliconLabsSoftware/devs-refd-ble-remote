/***************************************************************************//**
 * @file audio_classifier_stub.h
 * @brief Public API for the audio_classifier_stub module.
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
#ifndef AUDIO_CLASSIFIER_STUB_H
#define AUDIO_CLASSIFIER_STUB_H
#ifdef __cplusplus
extern "C" {
#endif

// Macros ----------------------------------------------------------------------
// Type definitions ------------------------------------------------------------
// Global variables ------------------------------------------------------------
// Function prototypes ---------------------------------------------------------
int audio_classifier_init(void)
{
  return 0;
}

const char *audio_classifier_get_category_label(int index)
{
  (void)index;
  return "";
}

void audio_classifier_reset(void)
{
}

void audio_classifier_feed(const int16_t *samples, size_t n_samples)
{
  (void)samples;
  (void)n_samples;
}

void audio_classifier_process(void)
{
}

void audio_classifier_set_detection_callback(audio_classifier_detection_callback_t callback)
{
  (void)callback;
}

void audio_classifier_deinit(void)
{
}

#ifdef __cplusplus
}
#endif
#endif /* AUDIO_CLASSIFIER_STUB_H */
