/***************************************************************************//**
 * @file
 * @brief Audio classifier application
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
#include "sl_system_config.h"

#if !SYS_CNF_VOICE_AI_CONTROL_ENABLE
#include "audio_classifier.h"
#include "audio_classifier_stub.h"
#else
#include "sl_status.h"
#include "audio_classifier.h"
#include "recognize_commands.h"
#include "config/audio_classifier_config.h"
#include "sl_fe_audio.h"
#include "sl_fe_audio_instances.h"
#include "sl_ml_model_keyword_spotting_on_off_v2.h"
#include "sl_sleeptimer.h"
#include "tflite_micro_model.hpp"
#include "em_device.h"
#include <cmath>
#include <cinttypes>
#include <cerrno>
#include <cstdio>

#define SL_LOG_MODULE_NAME "AudioClassifier"
#include "sl_log.h"
#define printf sl_log_debug

/* Voice-owned mic integration (chunk size matches AIML frontend DMA size). */
#define AUDIO_CLASSIFIER_SAMPLE_RATE_HZ SYS_CNF_AUDIO_CLASSIFIER_SAMPLE_RATE_HZ
#define AUDIO_CLASSIFIER_CHANNELS       SYS_CNF_AUDIO_CLASSIFIER_CHANNELS
#define AUDIO_CLASSIFIER_CHUNK_SIZE     SYS_CNF_AUDIO_CLASSIFIER_CHUNK_SIZE

#define audio_classifier_start_timer(timeout_ms)    sl_sleeptimer_start_timer_ms(&inference_timer,         \
                                                                                 timeout_ms,               \
                                                                                 inference_timer_callback, \
                                                                                 nullptr,                  \
                                                                                 0,                        \
                                                                                 SL_SLEEPTIMER_NO_HIGH_PRECISION_HF_CLOCKS_REQUIRED_FLAG)

// Activity LED: require some confidence before class-change can extend activity,
// otherwise int8 argmax flicker toggles (previous_result != result) every frame.
static constexpr uint8_t kActivityLedClassChangeMinScore = 70;
static_assert(AUDIO_CLASSIFIER_CHUNK_SIZE == 512U, "AUDIO_CLASSIFIER_CHUNK_SIZE must match AIML frontend chunk size");

using namespace npu_toolkit;

// Pointer to RecognizeCommands object for handling recognitions.
static RecognizeCommands *command_recognizer = nullptr;
static RecognizeCommands command_recognizer_storage;
static audio_classifier_detection_callback_t detection_callback = nullptr;

// Variables for detection/activity
static int32_t detected_timeout = 0;
static int32_t activity_timestamp = 0;
static int32_t activity_toggle_timestamp = 0;
static uint8_t previous_score = 0;
static int32_t previous_score_timestamp = 0;
static int previous_result = 0;
static const int16_t * volatile pending_audio_chunk = nullptr;
static sl_sleeptimer_timer_handle_t inference_timer;
static volatile bool inference_pending;

int category_count = 0;

static void handle_result(int32_t current_time, int result, uint8_t score, bool is_new_command);
static void inference_timer_callback(sl_sleeptimer_timer_handle_t *handle, void *data);

/***************************************************************************//**
 * Run model inference
 *
 * Copies the currently available data from the feature_buffer into the input
 * tensor and runs inference, updating the global output tensor.
 *
 * @return
 *   SL_STATUS_OK on success, other value on failure.
 ******************************************************************************/
static sl_status_t run_inference()
{
  // Update model input tensor
  sl_status_t status =
    sl_ml_audio_feature_generation_fill_tensor(sl_ml_keyword_spotting_on_off_v2_model_handle.input_tensor(0));
  if (status != SL_STATUS_OK) {
    return SL_STATUS_FAIL;
  }
  // Run the model on the spectrogram input and make sure it succeeds.
  if (sl_ml_model_run(&sl_ml_keyword_spotting_on_off_v2_model_handle) != SL_STATUS_OK) {
    return SL_STATUS_FAIL;
  }

  (void)sl_ml_keyword_spotting_on_off_v2_model_handle.output_tensor(0);
  return SL_STATUS_OK;
}

/***************************************************************************//**
 * Processes the output from the output tensor
 *
 * @return
 *   SL_STATUS_OK on success, other value on failure.
 ******************************************************************************/
static sl_status_t process_output()
{
  // Determine whether a command was recognized based on the output of inference
  uint8_t result = 0;
  uint8_t score = 0;
  bool is_new_command = false;
  uint32_t current_time_stamp;
  sl_status_t status = SL_STATUS_OK;

  // Get current time stamp needed by CommandRecognizer
  current_time_stamp = sl_sleeptimer_tick_to_ms(sl_sleeptimer_get_tick_count());

  // Process the latest result from the model output
  TfLiteStatus process_status = command_recognizer->ProcessLatestResults(
    sl_ml_keyword_spotting_on_off_v2_model_handle.output_tensor(0), current_time_stamp, &result, &score, &is_new_command);

  if (process_status == kTfLiteOk) {
    // Take an action based on the new result/score
    handle_result((int32_t)current_time_stamp, result, score, is_new_command);
  } else {
    status = SL_STATUS_FAIL;
  }

  return status;
}

/***************************************************************************//**
 * Initialize audio classifier application.
 *
 * Model/frontend setup from the original Micrium task body. Microphone
 * ownership stays with the voice component (frontend-only init).
 ******************************************************************************/
int audio_classifier_init(void)
{
  printf("Audio Classifier\r\n");

  printf("Loading model\n");
  if (sl_ml_model_init(&sl_ml_keyword_spotting_on_off_v2_model_handle) != SL_STATUS_OK) {
    printf("Failed to load model\n");
    return -EIO;
  }

  if (!audio_classifier_config_load_model_settings(sl_ml_keyword_spotting_on_off_v2_model_handle.flatbuffer)) {
    printf("Failed to load app parameters from .tflite model\n");
    return -EIO;
  }

  if (sl_ml_audio_feature_generation_frontend_init(&sl_fe_audio_keyword_spotting_on_off_v2_cfg) != SL_STATUS_OK) {
    printf("Failed to load audio frontend parameters from .tflite model\n");
    return -EIO;
  }

  command_recognizer_storage = RecognizeCommands(SMOOTHING_WINDOW_DURATION_MS,
                                                 DETECTION_THRESHOLD, SUPPRESSION_TIME_MS, MINIMUM_DETECTION_COUNT, IGNORE_UNDERSCORE_LABELS);
  command_recognizer = &command_recognizer_storage;

  const TfLiteTensor* input = sl_ml_keyword_spotting_on_off_v2_model_handle.input_tensor(0);
  const TfLiteTensor* output = sl_ml_keyword_spotting_on_off_v2_model_handle.output_tensor(0);

  // Validate model tensors
  if ((output->dims->size == 2) && (output->dims->data[0] == 1)) {
    category_count = output->dims->data[1];
  } else {
    printf("ERROR: Invalid output tensor shape\n"
           "expecting an output tensor of shape [1,x]\n"
           "where x is the number of classification results\n");
    return -EINVAL;
  }

  if (category_count != static_cast < int > (SL_TFLITE_MODEL_CLASSES.size())) {
    printf("WARNING: Number of categories(%d) is not equal to the number of labels(%ld).\n"
           "Make sure that CATEGORY_LABELS is configured correctly for the model in use.\n",
           category_count,
           (long)SL_TFLITE_MODEL_CLASSES.size());
  }

  if ((input->type != kTfLiteInt8) || (output->type != kTfLiteInt8)) {
    if ((input->type != kTfLiteInt8 && input->type != kTfLiteUInt16 && input->type != kTfLiteFloat32)
        || (output->type != kTfLiteInt8 && output->type != kTfLiteFloat32)) {
      printf("ERROR: Invalid input/output tensor type.\n");
      return -EINVAL;
    }
    printf("NOTE: Model uses non-int8 tensors; continuing.\n");
  }

  NVIC_ClearPendingIRQ(SW0_IRQn);
  NVIC_SetPriority(SW0_IRQn, SYS_CNF_IRQ_PRIO_AI_MIC_BUF_SAVE);
  NVIC_EnableIRQ(SW0_IRQn);
  SYSCFG->IF_CLR = SYSCFG_IF_SW0;
  SYSCFG->IEN_SET = SYSCFG_IEN_SW0;

  if (audio_classifier_start_timer(INFERENCE_INTERVAL_MS)) {
    printf("Failed to start inference timer\n");
    return -EIO;
  }
  return 0;
}

/***************************************************************************//**
 * Handle inference result
 *
 * This function is called whenever we have a successful inference result.
 *
 * @param current_time timestamp of the inference result.
 * @param result classification result, this is number >= 0.
 * @param score the score of the result. This is number represents the confidence
 *   of the result classification.
 * @param is_new_command true if the result is a new command, false otherwise.
 ******************************************************************************/
static void handle_result(int32_t current_time, int result, uint8_t score, bool is_new_command)
{
  const char *label = audio_classifier_get_category_label(result);

  if (is_new_command) {
    printf("Detected class=%d label=%s score=%" PRIu8 " @%" PRId32 "ms\n", result, label, score, current_time);
    detected_timeout = current_time + SUPPRESSION_TIME_MS;
    if (detection_callback != nullptr) {
      detection_callback(result, score, label);
    }
  } else if (detected_timeout != 0 && current_time >= detected_timeout) {
    detected_timeout = 0;
    previous_score = score;
    previous_result = result;
    previous_score_timestamp = current_time;
  }

  // When detection timeout has passed we start to check for activity, which is
  // signaled by a change in the score value.
  if (detected_timeout == 0) {
    if (previous_score == 0) {
      previous_result = result;
      previous_score = score;
      previous_score_timestamp = current_time;
      return;
    }

    // Calculate the rate of difference in score between the two last results
    const int32_t time_delta = current_time - previous_score_timestamp;
    const int8_t score_delta = (int8_t)(score - previous_score);
    const float diff =
      (time_delta > 0) ? std::fabs(static_cast < float > (score_delta)) / time_delta : 0.0f;

    previous_score = score;
    previous_score_timestamp = current_time;

    const bool meaningful_class_change =
      (previous_result != result) && (score >= kActivityLedClassChangeMinScore);
    if (diff >= SENSITIVITY || meaningful_class_change) {
      activity_timestamp = current_time + 500;
    } else if (current_time >= activity_timestamp) {
      activity_timestamp = 0;
    }

    previous_result = result;

    if (activity_timestamp != 0) {
      if (current_time - activity_toggle_timestamp >= 100) {
        activity_toggle_timestamp = current_time;
        // LED activity indicator removed (no sample LEDs on this board).
      }
    }
  }
}

/***************************************************************************//**
 * Get the label for a certain category/class
 *
 * @param index
 *   index of the category/class
 *
 * @return
 *   pointer to the label string. The label is "?" if no corresponding label
 *   was found.
 ******************************************************************************/
const char * audio_classifier_get_category_label(int index)
{
  if ((index >= 0) && (index < category_count)) {
    return CATEGORY_LABELS[index];
  } else {
    return "?";
  }
}

/***************************************************************************//**
 * Reset audio frontend and command history before a new listening session.
 ******************************************************************************/
void audio_classifier_reset(void)
{
  if (command_recognizer != nullptr) {
    detected_timeout = 0;
    activity_timestamp = 0;
    activity_toggle_timestamp = 0;
    previous_score = 0;
    previous_score_timestamp = 0;
    previous_result = 0;
    inference_pending = false;
    command_recognizer->Reset();
    sl_ml_audio_feature_generation_reset();
  }
}

/***************************************************************************//**
 * Feed one microphone chunk into the audio frontend (voice owns the mic).
 ******************************************************************************/
void audio_classifier_feed(const int16_t *samples, size_t n_samples)
{
  if (command_recognizer == nullptr || samples == nullptr || n_samples != AUDIO_CLASSIFIER_CHUNK_SIZE) {
    return;
  }
  //Trigger a low prio interrupt to not delay any high prio interrupt with the slow copy and scale.
  pending_audio_chunk = samples;
  SYSCFG->IF_SET = SYSCFG_IF_SW0;
}

extern "C" void SW0_IRQHandler(void)
{
  SYSCFG->IF_CLR = SYSCFG_IF_SW0;
  sli_ml_audio_feature_generation_audio_buffer_write_chunk(pending_audio_chunk, AUDIO_CLASSIFIER_CHUNK_SIZE);
}

/***************************************************************************//**
 * Run pending feature updates and inference (body of the original task loop).
 ******************************************************************************/
void audio_classifier_process(void)
{
  if (inference_pending) {
    inference_pending = false;

    // Perform a word detection
    sl_ml_audio_feature_generation_update_features();
    run_inference();
    process_output();
    audio_classifier_start_timer(INFERENCE_INTERVAL_MS);
  }
}

/***************************************************************************//**
 * Deinitialize the classifier model.
 ******************************************************************************/
void audio_classifier_set_detection_callback(audio_classifier_detection_callback_t callback)
{
  detection_callback = callback;
}

void audio_classifier_deinit(void)
{
  sl_sleeptimer_stop_timer(&inference_timer);
  inference_pending = false;
  NVIC_DisableIRQ(SW0_IRQn);
  SYSCFG->IEN_CLR = SYSCFG_IEN_SW0;
  command_recognizer = nullptr;
  detection_callback = nullptr;
  sl_ml_model_deinit(&sl_ml_keyword_spotting_on_off_v2_model_handle);
}

static void inference_timer_callback(sl_sleeptimer_timer_handle_t *handle, void *data)
{
  (void)handle;
  (void)data;
  inference_pending = true;
}

#endif
