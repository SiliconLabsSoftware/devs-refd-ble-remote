add_library(transmitter_driver_imu_lib OBJECT
  sl_imu.c
  lsm6dsm/sl_imu_lsm6dsm.c
)
target_include_directories(transmitter_driver_imu_lib PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}
)
target_include_directories(transmitter_driver_imu_lib PRIVATE
  ${CMAKE_CURRENT_SOURCE_DIR}/lsm6dsm
)
target_link_libraries(transmitter_driver_imu_lib PRIVATE
  transmitter_driver_platform_abstraction_lib
  slc
)
