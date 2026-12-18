/***************************************************************************//**
 * @file
 * @brief Top level application functions
 * @ingroup ble_remote_transmitter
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
#ifndef AUDIO_CLASSIFIER_H
#define AUDIO_CLASSIFIER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

extern int category_count;

/***************************************************************************//**
 * Called when a new keyword is detected.
 *
 * @param[in] category Category/class index.
 * @param[in] score    Confidence score.
 * @param[in] label    Category label string.
 ******************************************************************************/
typedef void (*audio_classifier_detection_callback_t)(int category, uint8_t score, const char *label);

/***************************************************************************//**
 * Initialize application.
 *
 * @return 0 on success, negative errno on failure.
 ******************************************************************************/
int audio_classifier_init(void);
const char *audio_classifier_get_category_label(int index);
void audio_classifier_reset(void);
void audio_classifier_feed(const int16_t *samples, size_t n_samples);
void audio_classifier_process(void);
void audio_classifier_set_detection_callback(audio_classifier_detection_callback_t callback);
void audio_classifier_deinit(void);

#ifdef __cplusplus
}
#endif

#endif // AUDIO_CLASSIFIER_H
