cmake_minimum_required(VERSION 3.16)
project(vehicle_telemetry_replay LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT MSVC)
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

add_library(telemetry_core
  src/can_frame.cpp
  src/fault_monitor.cpp
  src/message_source.cpp
  src/parser.cpp
  src/reading.cpp
  src/replay.cpp
  src/speed_history.cpp)
target_include_directories(telemetry_core PUBLIC src)

add_executable(telemetry src/main.cpp)
target_link_libraries(telemetry PRIVATE telemetry_core)

include(CTest)
if(BUILD_TESTING)
  add_executable(unit_tests tests/unit_tests.cpp)
  target_link_libraries(unit_tests PRIVATE telemetry_core)
  add_test(NAME unit COMMAND unit_tests)

  find_package(Python3 COMPONENTS Interpreter)
  if(Python3_FOUND)
    add_test(NAME cli COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tests/test_cli.py)
    set_tests_properties(cli PROPERTIES ENVIRONMENT "TELEMETRY=$<TARGET_FILE:telemetry>")
  endif()
endif()
