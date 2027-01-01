cmake_minimum_required(VERSION 3.21)
project(WIEngine VERSION 0.1.0 DESCRIPTION "Warfare Incoporated Personal Definitive Remastered Edition" LANGUAGES CXX)

add_library(wi_core src/atlas.cpp src/fleet.cpp src/basin.cpp src/basin_route.cpp src/basin_save.cpp src/basin_map.cpp src/match.cpp src/commander.cpp)
target_include_directories(wi_core PUBLIC include)
target_compile_features(wi_core PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(wi_core PUBLIC /W4 /permissive- /utf-8)
else()
  target_compile_options(wi_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING)
  configure_file(maps/DeltaReach.map maps/DeltaReach.map COPYONLY)
  configure_file(maps/GlacierPass.map maps/GlacierPass.map COPYONLY)
  configure_file(maps/EmberBasin.map maps/EmberBasin.map COPYONLY)
  add_executable(wi_tests tests/basin_test.cpp)
  target_link_libraries(wi_tests PRIVATE wi_core)
  add_test(NAME sandbox COMMAND wi_tests)
  add_executable(wi_match_tests tests/match_test.cpp)
  target_link_libraries(wi_match_tests PRIVATE wi_core)
  add_test(NAME match COMMAND wi_match_tests)
  set_tests_properties(sandbox match PROPERTIES TIMEOUT 900)
endif()

option(WI_BUILD_CLIENT "Build the game window" OFF)
if(WI_BUILD_CLIENT)
  find_package(SDL3 3.4.22 EXACT CONFIG REQUIRED)
  add_executable(wi_front WIN32 src/client/front_main.cpp src/client/front.cpp src/client/front_draw.cpp
    src/client/lobby.cpp src/client/front_options.cpp src/client/front_audio.cpp src/client/sound_bank.cpp
    src/client/basin_input.cpp src/client/replay.cpp src/client/replay_file.cpp src/client/basin_draw.cpp src/client/basin_art.cpp src/client/hd_library.cpp
    src/client/terrain.cpp src/client/generator.cpp src/client/yard.cpp src/client/barracks.cpp src/client/daylight.cpp
    src/client/relight.cpp src/client/surface_light.cpp src/client/yard_sample.cpp)
  target_link_libraries(wi_front PRIVATE wi_core SDL3::SDL3)
  # Compile the pixel shader on the build host. No compiler or loose shader
  # files are needed in the portable game.
  if(WIN32)
    target_link_libraries(wi_front PRIVATE bcrypt cabinet)
    file(GLOB WI_KIT_BINS "C:/Program Files (x86)/Windows Kits/10/bin/*/x64")
    list(SORT WI_KIT_BINS COMPARE NATURAL ORDER DESCENDING)
    find_program(WI_DXC dxc HINTS ${WI_KIT_BINS} REQUIRED)
    set(WI_PIXEL "${CMAKE_CURRENT_BINARY_DIR}/wi_light_dxil.h")
    add_custom_command(OUTPUT "${WI_PIXEL}"
      COMMAND "${WI_DXC}" -T ps_6_0 -E main -O3 -Ges -WX -Fh "${WI_PIXEL}" -Vn wi_light_dxil
              "${CMAKE_CURRENT_SOURCE_DIR}/src/client/relight.hlsl"
      DEPENDS src/client/relight.hlsl VERBATIM)
    target_sources(wi_front PRIVATE "${WI_PIXEL}")
    target_include_directories(wi_front PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_definitions(wi_front PRIVATE WI_LIGHT_DXIL=1)
  endif()
  add_custom_command(TARGET wi_front POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/maps/DeltaReach.map"
      "$<TARGET_FILE_DIR:wi_front>/DeltaReach.map"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/maps/GlacierPass.map"
      "$<TARGET_FILE_DIR:wi_front>/GlacierPass.map"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/maps/EmberBasin.map"
      "$<TARGET_FILE_DIR:wi_front>/EmberBasin.map"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/maps/TwinFords.map"
      "$<TARGET_FILE_DIR:wi_front>/TwinFords.map" VERBATIM)
  # Private assets are optional on the build machine. Installed copies
  # always look beside the executable, even when launched from elsewhere.
  if(IS_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/assets")
    add_custom_command(TARGET wi_front POST_BUILD
      COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "-DDESTINATION=$<TARGET_FILE_DIR:wi_front>/assets" -P "${CMAKE_CURRENT_SOURCE_DIR}/tools/Stage-Assets.cmake"
      VERBATIM)
  endif()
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
    if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/assets/r1b/yard.r1a")
      add_test(NAME locked_yard_missing COMMAND wi_front --r1b-software)
      set_tests_properties(locked_yard_missing PROPERTIES WILL_FAIL TRUE TIMEOUT 30
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
    endif()
    set_tests_properties(window PROPERTIES TIMEOUT 300 ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
  endif()
endif()
