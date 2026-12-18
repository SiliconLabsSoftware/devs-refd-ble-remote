/***************************************************************************//**
 * @file
 * @brief Voice transmission
 *******************************************************************************
 * # License
 * <b>Copyright 2024 Silicon Laboratories Inc. www.silabs.com</b>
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
#define SL_LOG_MODULE_NAME "Voice"
#include <string.h>
#include <errno.h>
#include "assert.h"
#include "sl_log.h"
#include "voice.h"
#include "filter.h"
#include "adpcm.h"
#include "sl_ble.h"
#include "sl_drv_mic.h"
#include "../sl_system_config.h"
#include "audio_classifier.h"

// -----------------------------------------------------------------------------
// Private macros
#define MIC_CHANNELS_MAX        2
#define MIC_SAMPLE_BUFFER_SIZE  112
#define MIC_SEND_BUFFER_SIZE    (MIC_SAMPLE_BUFFER_SIZE * MIC_CHANNELS_MAX)
#define ADPCM_COMPRESS_FACTOR   2 //2 * 16 bit -> 2 * 4 bit = 1 * 8 bit
#define VOICE_AI_SUPPORTED      (SYS_CNF_VOICE_AI_CONTROL_ENABLE && HW_CNF_HW_FAMILY_IS_ADVANCED())

#if VOICE_AI_SUPPORTED
#define VOICE_MIC_DECIMATION_FACTOR(sample_rate) (32000U / (sample_rate))
#define VOICE_MIC_BUFFER_SIZE (4 * SYS_CNF_AUDIO_CLASSIFIER_CHUNK_SIZE * SYS_CNF_AUDIO_CLASSIFIER_CHANNELS)
#else
#define VOICE_MIC_DECIMATION_FACTOR(sample_rate) 1U
#define VOICE_MIC_BUFFER_SIZE (2 * MIC_SAMPLE_BUFFER_SIZE)
#endif
SL_STATIC_ASSERT(VOICE_MIC_BUFFER_SIZE >= (2 * MIC_SAMPLE_BUFFER_SIZE), "VOICE_MIC_BUFFER_SIZE must be greater than or equal to 2 * MIC_SAMPLE_BUFFER_SIZE");

#define SR2FS(sr)               ((sr) * 1000)

// -----------------------------------------------------------------------------
// Private type definitions
typedef struct {
  sample_rate_t sampleRate;
  uint8_t channels;
  bool filter_enabled;
  bool encoding_enabled;
  bool use_left_mic;
  uint8_t delay;
} voice_config_t;

// -----------------------------------------------------------------------------
// Private variables
static volatile bool event_process;
static bool voice_running;
static volatile bool voice_ai_running;
static bool voice_ai_resume_pending;
static bool voice_ai_enabled = VOICE_AI_SUPPORTED && SYS_CNF_VOICE_AI_ENABLE_AT_BOOT;

static biquad_t biquads[MIC_CHANNELS_MAX];
static filter_context_t filter = { 0, biquads };

static adpcm_t adpcms[MIC_CHANNELS_MAX];
static adpcm_context_t adpcm = { 0, adpcms };

static struct {
  int16_t *buf;
  uint32_t frames;
} mic_out;

static int16_t voice_mic_buffer[VOICE_MIC_BUFFER_SIZE];
static const sl_drv_mic_config_t voice_ai_mic_config = {
  .sample_rate = SYS_CNF_AUDIO_CLASSIFIER_SAMPLE_RATE_HZ,
  .frames = SYS_CNF_AUDIO_CLASSIFIER_CHUNK_SIZE / SYS_CNF_AUDIO_CLASSIFIER_CHANNELS,
  .buffer = voice_mic_buffer,
  .buffer_size = sizeof(voice_mic_buffer),
  .channels = SYS_CNF_AUDIO_CLASSIFIER_CHANNELS,
  .decimation_factor = VOICE_MIC_DECIMATION_FACTOR(SYS_CNF_AUDIO_CLASSIFIER_SAMPLE_RATE_HZ),
  .use_left_mic = SYS_CNF_VOICE_DEF_USE_LEFT_MIC,
  .delay = SYS_CNF_VOICE_DEF_DELAY,
};

static struct {
  uint8_t buf[MIC_SEND_BUFFER_SIZE + ADPCM_HEADER_SIZE];
  uint32_t idx;
} ble_out;
SL_STATIC_ASSERT(SYS_CNF_BLE_MAX_PAYLOAD_SIZE >= sizeof(ble_out.buf), "Send buffer exceeds max. MTU!");
SL_STATIC_ASSERT(SYS_CNF_AUDIO_CLASSIFIER_CHANNELS == 1U, "SYS_CNF_AUDIO_CLASSIFIER_CHANNELS must be 1");
SL_STATIC_ASSERT(SYS_CNF_AUDIO_CLASSIFIER_SAMPLE_RATE_HZ == 16000U, "SYS_CNF_AUDIO_CLASSIFIER_SAMPLE_RATE_HZ must be 16000");
SL_STATIC_ASSERT(SYS_CNF_AUDIO_CLASSIFIER_CHUNK_SIZE == 512U, "SYS_CNF_AUDIO_CLASSIFIER_CHUNK_SIZE must be 512");

static voice_config_t voice_config = {
  .sampleRate = SYS_CNF_VOICE_DEF_SAMPLE_RATE,
  .channels = SYS_CNF_VOICE_DEF_CHANNELS,
  .filter_enabled = SYS_CNF_VOICE_DEF_FILTER,
  .encoding_enabled = SYS_CNF_VOICE_DEF_ENCODE,
  .use_left_mic = SYS_CNF_VOICE_DEF_USE_LEFT_MIC,
  .delay = SYS_CNF_VOICE_DEF_DELAY,
};
SL_STATIC_ASSERT(SYS_CNF_VOICE_DEF_CHANNELS >= 1 && SYS_CNF_VOICE_DEF_CHANNELS <= 2, "SYS_CNF_VOICE_DEF_CHANNELS must be 1 or 2");
SL_STATIC_ASSERT(SYS_CNF_VOICE_DEF_SAMPLE_RATE == 8 || SYS_CNF_VOICE_DEF_SAMPLE_RATE == 16, "SYS_CNF_VOICE_DEF_SAMPLE_RATE must be 8 or 16 kHz");
SL_STATIC_ASSERT(SYS_CNF_VOICE_DEF_DELAY < 4, "SYS_CNF_VOICE_DEF_DELAY must be less than 4");

// -----------------------------------------------------------------------------
// Private function declarations
static void voice_process_data(void);
static void voice_send_status(void);
static void voice_send_data(void);
static void voice_mic_buffer_ready(const void *buffer, uint32_t n_frames);

// -----------------------------------------------------------------------------
// Public function definitions

int voice_init(void)
{
  int sc = sl_drv_mic_init();
  SL_ASSERT(0 == sc, "Microphone init failure %d", sc);

  if (voice_ai_is_supported()) {
    sc |= sl_drv_mic_wake_init();
    SL_ASSERT(0 == sc, "Mic wake feature init failure %d", sc);
    sc |= audio_classifier_init();
    SL_ASSERT(0 == sc, "Audio classifier init failure %d", sc);
#if SYS_CNF_VOICE_AI_INACTIVITY_TIMEOUT_MS
    if (voice_ai_is_enabled()) {
      sc |= sl_drv_mic_wake_start();
      SL_ASSERT(0 == sc, "Mic wake feature start failure %d", sc);
    }
#endif
  }
  sl_log_info("Voice init: local_voice_control_supported=%u default_enabled=%u" SL_LOG_EOL,
              voice_ai_is_supported(), voice_ai_is_enabled());
  return sc;
}

int voice_deinit(void)
{
  voice_ai_resume_pending = false;
  if (voice_running) {
    voice_stream_stop();
  }
  if (voice_ai_running) {
    voice_ai_stop();
  }
  if (voice_ai_is_supported()) {
    audio_classifier_deinit();
  }
  sl_drv_mic_wake_stop();
  return 0;
}

void voice_cyclic(void)
{
  if (voice_ai_running) {
    audio_classifier_process();
  } else if (event_process) {
    event_process = false;
    if (voice_running && sl_ble_is_connected()) {
      voice_process_data();
      voice_send_data();
    }
  }
}

int voice_stream_start(void)
{
  int sc = (voice_running || sl_drv_mic_wake_is_configuration_ongoing()) ? -EBUSY : 0;
  // Streaming outranks AI listening, but only a servable request may take the mic
  bool preempts_ai = !sc && voice_ai_running;
  if (preempts_ai) {
    voice_ai_stop();
  }

  // ADPCM encoder initialization
  if (!sc && voice_config.encoding_enabled) {
    adpcm.ch_count = voice_config.channels;
    ADPCM_init(&adpcm);
  }

  // Filter initialization
  if (!sc && voice_config.filter_enabled) {
    filter_parameters_t fp = DEFAULT_FILTER;
    fp.srate = SR2FS(voice_config.sampleRate);
    filter.ch_count = voice_config.channels;
    fil_init(&filter, &fp);
  }

  // Microphone initialization
  if (!sc) {
    const sl_drv_mic_config_t mic_config = {
      .sample_rate = SR2FS(voice_config.sampleRate),
      .frames = MIC_SAMPLE_BUFFER_SIZE / voice_config.channels,
      .buffer = voice_mic_buffer,
      .buffer_size = sizeof(voice_mic_buffer),
      .channels = voice_config.channels,
      .decimation_factor = 1,
      .use_left_mic = voice_config.use_left_mic,
      .delay = voice_config.delay,
    };

    ble_out.idx = 0;
    event_process = false; // Any pending buffer was captured for the previous mode
    sc = sl_drv_mic_start(&mic_config, voice_mic_buffer_ready);
  }

  // Audio transfer started
  if (!sc) {
    voice_running = true;
    voice_ai_resume_pending = preempts_ai;
    voice_send_status();
  } else if (preempts_ai) {
    voice_ai_start();
  }
  sl_log_info("Recording started, sc: %d, encoding: %u, filter: %u, ch: %u, SR: %u" SL_LOG_EOL,
              sc, voice_config.encoding_enabled, voice_config.filter_enabled, voice_config.channels, voice_config.sampleRate);
  return sc;
}

int voice_stream_stop(void)
{
  int sc = voice_running ? 0 : -ESRCH;

  if (!sc) {
    voice_running = false;
    sc = sl_drv_mic_stop();
    voice_send_status();
    // Hand the microphone back to the AI session this stream interrupted
    if (voice_ai_resume_pending) {
      voice_ai_resume_pending = false;
      voice_ai_start();
    }
  }
  sl_log_info("Recording stopped, sc: %d" SL_LOG_EOL, sc);
  return sc;
}

bool voice_ai_is_supported(void)
{
  return SYS_CNF_VOICE_AI_CONTROL_ENABLE && HW_CNF_HW_FAMILY_IS_ADVANCED();
}

bool voice_ai_is_enabled(void)
{
  return voice_ai_enabled;
}

bool voice_ai_is_running(void)
{
  return voice_ai_running;
}

int voice_ai_set_enabled(bool enable)
{
  int ret = 0;

  if (!voice_ai_is_supported()) {
    ret = -ENOTSUP;
  } else if (enable != voice_ai_enabled) {
    voice_ai_enabled = enable;
    if (!enable) {
      ret = voice_ai_stop();
    }
  }
  sl_log_debug("Local voice-control set enabled=%u ret=%d" SL_LOG_EOL, voice_ai_enabled, ret);
  return ret;
}

void voice_ai_set_detection_callback(voice_ai_detection_callback_t callback)
{
  audio_classifier_set_detection_callback(callback);
}

int voice_ai_start(void)
{
  int sc = 0; // already running

  if (!voice_ai_is_enabled()) {
    sc = -ENOTSUP;
  } else if (voice_running) {
    voice_ai_resume_pending = true; // Streaming outranks AI listening: it gets the mic when the stream stops
  } else if (sl_drv_mic_wake_is_configuration_ongoing()) {
    sc = -EBUSY;
  } else if (!voice_ai_running) {
    event_process = false; // Any pending buffer was captured for the previous mode
    sc = sl_drv_mic_start(&voice_ai_mic_config, voice_mic_buffer_ready);
    voice_ai_running = !sc;
  }

  sl_log_info("AI listening started, sc: %d" SL_LOG_EOL, sc);
  return sc;
}

int voice_ai_stop(void)
{
  int sc = 0;

  voice_ai_resume_pending = false; // An explicit stop withdraws a preempted session too
  if (voice_ai_running) {
    voice_ai_running = false;
    sc = sl_drv_mic_stop();
    audio_classifier_reset();
  }
  sl_log_info("AI listening stopped, sc: %d" SL_LOG_EOL, sc);
  return sc;
}

static void voice_send_status(void)
{
  int sc = sl_ble_characteristic_notify(SL_BLE_CID_VOICE_TRANSFER_STATUS, (void *)&voice_running, sizeof(voice_running));
  sl_log_status_error(sc, "BLE status notify error: %d" SL_LOG_EOL, sc);
}

bool voice_is_recording(void)
{
  return voice_running;
}

void voice_set_sample_rate(sample_rate_t sample_rate)
{
  if ((sample_rate == sr_16k) || (sample_rate == sr_8k)) {
    voice_config.sampleRate = sample_rate;
  }
}

void voice_set_channels(uint8_t channels)
{
  if ((channels > 0) && (channels <= MIC_CHANNELS_MAX)) {
    voice_config.channels = channels;
  }
}

void voice_set_filter_enable(bool status)
{
  voice_config.filter_enabled = status;
}

void voice_set_encoding_enable(bool status)
{
  voice_config.encoding_enabled = status;
}

void voice_set_mic_use_left(bool status)
{
  voice_config.use_left_mic = status;
}

void voice_set_mic_delay(uint8_t delay)
{
  if (delay < 4) {
    voice_config.delay = delay;
  }
}

static void voice_process_data(void)
{
  if (voice_config.filter_enabled) {
    fil_filter(&filter, mic_out.buf, mic_out.buf, mic_out.frames);
  }

  if (voice_config.encoding_enabled) {
#if SYS_CNF_VOICE_ENCODE_SEND_STATE
    if (0 == ble_out.idx) {
      ADPCM_save_state(&adpcm, ble_out.buf);
      ble_out.idx = ADPCM_HEADER_SIZE;
    }
#endif
    ADPCM_encode(&adpcm, mic_out.buf, &ble_out.buf[ble_out.idx], mic_out.frames);
    ble_out.idx += (mic_out.frames * voice_config.channels / ADPCM_COMPRESS_FACTOR);
  } else {
    const uint32_t sample_size = mic_out.frames * voice_config.channels * sizeof(int16_t);
    memcpy(&ble_out.buf[ble_out.idx], mic_out.buf, sample_size);
    ble_out.idx += sample_size;
  }
  SL_ASSERT(ble_out.idx <= sizeof(ble_out.buf), "Buffer overflow: %d", ble_out.idx);
}

static void voice_send_data(void)
{
  if (ble_out.idx >= MIC_SEND_BUFFER_SIZE) {
    int sc = sl_ble_characteristic_notify(SL_BLE_CID_VOICE_AUDIO_DATA, ble_out.buf, ble_out.idx);
    sl_log_status_error(sc, "BLE notify error: %d" SL_LOG_EOL, sc);
    ble_out.idx = 0;
  }
}

static void voice_mic_buffer_ready(const void *buffer, uint32_t n_frames)
{
  if (voice_ai_running) {
    audio_classifier_feed(buffer, n_frames);
  } else {
    mic_out.buf = (int16_t *)buffer;
    mic_out.frames = n_frames;
    event_process = true;
  }
}
