# Real classifier needs AIML/TFLite generated for MVP devices (e.g. MG24).
# Older parts (e.g. BG22 / REMOTE_V1) omit those components - link empty stubs.
set(_aiml_model_hdr
  "${CMAKE_CURRENT_SOURCE_DIR}/../../config/sl_ml_audio_feature_generation_config.h")

if(EXISTS "${_aiml_model_hdr}")
  add_library(transmitter_middleware_audio_classifier_lib OBJECT
    audio_classifier.cc
    recognize_commands.cc
    config/audio_classifier_config.cc
  )

  target_compile_definitions(slc PUBLIC
    FLATBUFFERS_ASSERT_INCLUDE="sl_assert.h"
    FLATBUFFERS_ASSERT=EFM_ASSERT
  )

  target_compile_options(transmitter_middleware_audio_classifier_lib PRIVATE
    -Wno-format-nonliteral
  )

  target_link_libraries(transmitter_middleware_audio_classifier_lib PRIVATE
    transmitter_drivers_lib
  )
else()
  message(STATUS "AIML model not present; building audio_classifier stubs")
  add_library(transmitter_middleware_audio_classifier_lib OBJECT
    audio_classifier_stub.c
  )
endif()

target_include_directories(transmitter_middleware_audio_classifier_lib PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
)

# slc propagates the ARM/CPU compile flags to this OBJECT library.
target_link_libraries(transmitter_middleware_audio_classifier_lib PRIVATE
  slc
)
