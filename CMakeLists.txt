cmake_minimum_required(VERSION 3.16)
project(dashcam C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

add_executable(dashcam
  src/main.c
  src/app/dashcam_sm.c
  src/services/dashcam_services.c
  src/platform/dashcam_freertos_port.c
  src/third_party/stateMachine.c
)

target_include_directories(dashcam PRIVATE include)

add_executable(test_state_machine
  tests/test_state_machine.c
  src/app/dashcam_sm.c
  src/services/dashcam_services.c
  src/third_party/stateMachine.c
)

target_include_directories(test_state_machine PRIVATE include)
