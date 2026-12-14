cmake_minimum_required(VERSION 3.21)
project(WIEngine VERSION 0.1.0 DESCRIPTION "Warfare Incoporated Personal Definitive Remastered Edition" LANGUAGES CXX)

add_library(wi_core src/world.cpp src/viewport.cpp)
target_include_directories(wi_core PUBLIC include)
target_compile_features(wi_core PUBLIC cxx_std_20)
set_target_properties(wi_core PROPERTIES CXX_EXTENSIONS OFF)
if(MSVC)
  target_compile_options(wi_core PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(wi_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(wi_session src/session.cpp)
target_link_libraries(wi_session PUBLIC wi_core)

add_executable(wi_t01 src/scenario.cpp)
target_link_libraries(wi_t01 PRIVATE wi_core)
configure_file(scenarios/T01.map T01.map COPYONLY)

include(CTest)
if(BUILD_TESTING)
  add_executable(wi_tests tests/world_test.cpp)
  target_link_libraries(wi_tests PRIVATE wi_core)
  add_test(NAME movement COMMAND wi_tests "${CMAKE_CURRENT_BINARY_DIR}/T01.map")

  add_executable(wi_viewport_tests tests/viewport_test.cpp)
  target_link_libraries(wi_viewport_tests PRIVATE wi_core)
  add_test(NAME viewport COMMAND wi_viewport_tests)

  add_executable(wi_session_tests tests/session_test.cpp)
  target_link_libraries(wi_session_tests PRIVATE wi_session)
  add_test(NAME session COMMAND wi_session_tests "${CMAKE_CURRENT_BINARY_DIR}/T01.map")

  # Independent reverse-distance oracle. Test the real command-line protocol.
  add_executable(wi_reference tests/reference.cpp)
  target_compile_features(wi_reference PRIVATE cxx_std_20)
  add_test(NAME reference COMMAND "${CMAKE_COMMAND}"
    "-DORACLE=$<TARGET_FILE:wi_reference>"
    "-DCLI=$<TARGET_FILE:wi_t01>"
    "-DMAP=${CMAKE_CURRENT_BINARY_DIR}/T01.map"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/replay.cmake")
  set_tests_properties(reference PROPERTIES TIMEOUT 30)
endif()
