cmake_minimum_required(VERSION 3.21)
project(WIEngine VERSION 0.1.0 DESCRIPTION "Warfare Incoporated Personal Definitive Remastered Edition" LANGUAGES CXX)

add_library(wi_core src/atlas.cpp src/fleet.cpp src/basin.cpp src/basin_route.cpp src/basin_save.cpp
  src/copper.cpp src/copper_save.cpp
  src/watch.cpp src/watch_rules.cpp src/watch_director.cpp src/watch_save.cpp
  src/yard.cpp src/yard_save.cpp src/depot.cpp src/depot_route.cpp src/gait.cpp)
target_include_directories(wi_core PUBLIC include)
target_compile_features(wi_core PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(wi_core PUBLIC /W4 /permissive- /utf-8)
else()
  target_compile_options(wi_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING)
  # Sandbox rules, skirmish, story missions, their economy, shared traffic.
  foreach(name IN ITEMS basin copper profiles watch yard depot fleet)
    add_executable(wi_${name}_test tests/${name}_test.cpp)
    target_link_libraries(wi_${name}_test PRIVATE wi_core)
    add_test(NAME ${name} COMMAND wi_${name}_test)
    set_tests_properties(${name} PROPERTIES TIMEOUT 600)
  endforeach()
  # A save written by one process must continue in another.
  foreach(name IN ITEMS copper watch)
    add_test(NAME ${name}_write COMMAND wi_${name}_test --write)
    add_test(NAME ${name}_read COMMAND wi_${name}_test --read)
    set_tests_properties(${name}_write PROPERTIES FIXTURES_SETUP ${name}_save)
    set_tests_properties(${name}_read PROPERTIES FIXTURES_REQUIRED ${name}_save)
  endforeach()
endif()

option(WI_BUILD_CLIENT "Build the game window" OFF)
if(WI_BUILD_CLIENT)
  find_package(SDL3 3.4.22 EXACT CONFIG REQUIRED)
  add_executable(wi_front WIN32 src/client/front_main.cpp src/client/front.cpp src/client/front_draw.cpp
    src/client/front_options.cpp src/client/front_audio.cpp src/client/sound_bank.cpp
    src/client/basin_input.cpp src/client/basin_draw.cpp src/client/basin_art.cpp src/client/hd_library.cpp
    src/client/classic_art.cpp src/client/watch_input.cpp src/client/watch_draw.cpp src/client/scout.cpp)
  target_link_libraries(wi_front PRIVATE wi_core SDL3::SDL3)
  if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET wi_front POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>"
        "$<TARGET_FILE_DIR:wi_front>" VERBATIM)
  endif()
  if(BUILD_TESTING)
    target_sources(wi_front PRIVATE tests/front_smoke.cpp)
    target_include_directories(wi_front PRIVATE src/client)
    target_compile_definitions(wi_front PRIVATE WI_FRONT_TEST)
    add_test(NAME window COMMAND wi_front --smoke)
    set_tests_properties(window PROPERTIES TIMEOUT 60 ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
  endif()
endif()
