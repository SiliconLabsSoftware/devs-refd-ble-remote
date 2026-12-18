add_library(transmitter_driver_buzzer_lib OBJECT
  sl_buzzer.c
  sl_buzzer_pattern.c
)
target_include_directories(transmitter_driver_buzzer_lib PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
)
target_link_libraries(transmitter_driver_buzzer_lib PRIVATE
  transmitter_driver_platform_abstraction_lib
  slc
)
