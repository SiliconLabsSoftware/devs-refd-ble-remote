add_library(transmitter_driver_microphone_lib OBJECT
  sl_drv_mic.c
  t5848/sl_drv_mic_t5848_wake.c
)
target_include_directories(transmitter_driver_microphone_lib PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(transmitter_driver_microphone_lib PRIVATE
  transmitter_driver_platform_abstraction_lib
  slc
)
