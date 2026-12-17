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

add_library(wi_navigation src/atlas.cpp src/fleet.cpp)
target_compile_features(wi_navigation PUBLIC cxx_std_20)
target_include_directories(wi_navigation PUBLIC include)

add_library(wi_economy src/depot.cpp src/depot_route.cpp src/yard.cpp src/yard_save.cpp)
target_link_libraries(wi_economy PUBLIC wi_navigation)
if(MSVC)
  target_compile_options(wi_economy PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(wi_economy PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(wi_session src/session.cpp src/squad.cpp src/navigation.cpp src/flow.cpp src/flow_octile.cpp src/flow_retarget.cpp src/flow_groups.cpp src/flow_bookings.cpp src/counterflow.cpp src/rally.cpp src/drive.cpp src/flow_pose.cpp src/traffic.cpp src/quicksave.cpp src/gait.cpp)
target_link_libraries(wi_session PUBLIC wi_core)

add_library(wi_landscape src/landscape.cpp src/terrain_dds.cpp src/terrain_art.cpp)
target_compile_features(wi_landscape PUBLIC cxx_std_20)
target_include_directories(wi_landscape PUBLIC include)
if(MSVC)
  target_compile_options(wi_landscape PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(wi_landscape PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(wi_copper src/copper.cpp src/copper_save.cpp)
target_link_libraries(wi_copper PUBLIC wi_navigation)
if(MSVC)
  target_compile_options(wi_copper PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(wi_copper PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(wi_mission src/watch_rules.cpp src/watch_director.cpp src/watch.cpp src/watch_save.cpp)
target_link_libraries(wi_mission PUBLIC wi_economy wi_session)
if(MSVC)
  target_compile_options(wi_mission PRIVATE /W4 /permissive- /utf-8)
else()
  target_compile_options(wi_mission PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(wi_t01 src/scenario.cpp)
target_link_libraries(wi_t01 PRIVATE wi_core)
configure_file(scenarios/T01.map T01.map COPYONLY)
configure_file(scenarios/P2.map P2.map COPYONLY)
configure_file(scenarios/UX01.map UX01.map COPYONLY)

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

  add_executable(wi_squad_tests tests/squad_test.cpp)
  target_link_libraries(wi_squad_tests PRIVATE wi_session)
  add_test(NAME squad COMMAND wi_squad_tests "${CMAKE_CURRENT_BINARY_DIR}/UX01.map")

  add_executable(wi_traffic_tests tests/traffic_test.cpp)
  target_link_libraries(wi_traffic_tests PRIVATE wi_session)
  add_test(NAME traffic COMMAND wi_traffic_tests
    "${CMAKE_CURRENT_BINARY_DIR}/UX01.map" "${CMAKE_CURRENT_BINARY_DIR}/T01.map")

  add_executable(wi_convoy_tests tests/convoy_test.cpp)
  target_link_libraries(wi_convoy_tests PRIVATE wi_session)
  add_test(NAME convoy COMMAND wi_convoy_tests "${CMAKE_CURRENT_BINARY_DIR}/UX01.map")

  add_executable(wi_dispatch_tests tests/dispatch_test.cpp)
  target_link_libraries(wi_dispatch_tests PRIVATE wi_session)
  add_test(NAME dispatch COMMAND wi_dispatch_tests "${CMAKE_CURRENT_BINARY_DIR}/UX01.map")

  add_executable(wi_independent_tests tests/independent_test.cpp)
  target_link_libraries(wi_independent_tests PRIVATE wi_session)
  add_test(NAME independent COMMAND wi_independent_tests "${CMAKE_CURRENT_BINARY_DIR}/UX01.map")

  add_executable(wi_quicksave_tests tests/quicksave_test.cpp)
  target_link_libraries(wi_quicksave_tests PRIVATE wi_session)
  add_test(NAME quicksave COMMAND wi_quicksave_tests "${CMAKE_CURRENT_BINARY_DIR}/UX01.map"
    "${CMAKE_CURRENT_BINARY_DIR}/T01.map")

  add_executable(wi_gait_tests tests/gait_test.cpp)
  target_link_libraries(wi_gait_tests PRIVATE wi_session)
  add_test(NAME gait COMMAND wi_gait_tests "${CMAKE_CURRENT_BINARY_DIR}/UX01.map")

  add_executable(wi_column_tests tests/column_test.cpp)
  target_link_libraries(wi_column_tests PRIVATE wi_session)
  add_test(NAME column COMMAND wi_column_tests "${CMAKE_CURRENT_BINARY_DIR}/UX01.map")

  add_executable(wi_flow_tests tests/flow_test.cpp)
  target_link_libraries(wi_flow_tests PRIVATE wi_session)
  add_test(NAME passage_500 COMMAND wi_flow_tests "${CMAKE_CURRENT_BINARY_DIR}/P2.map")
  add_executable(wi_retarget_tests tests/retarget_test.cpp)
  target_link_libraries(wi_retarget_tests PRIVATE wi_session)
  add_test(NAME passage_redirect COMMAND wi_retarget_tests "${CMAKE_CURRENT_BINARY_DIR}/P2.map")
  add_test(NAME passage_groups COMMAND wi_retarget_tests "${CMAKE_CURRENT_BINARY_DIR}/P2.map" --groups)
  add_test(NAME passage_repeat COMMAND wi_retarget_tests "${CMAKE_CURRENT_BINARY_DIR}/P2.map" --repeat)
  add_executable(wi_response_tests tests/response_test.cpp)
  target_link_libraries(wi_response_tests PRIVATE wi_session)
  add_test(NAME passage_response COMMAND wi_response_tests "${CMAKE_CURRENT_BINARY_DIR}/P2.map")
  set_tests_properties(passage_500 passage_redirect passage_groups passage_repeat passage_response PROPERTIES TIMEOUT 90)

  add_executable(wi_crossing_tests tests/counterflow_test.cpp)
  target_link_libraries(wi_crossing_tests PRIVATE wi_session)
  add_test(NAME crossing_500 COMMAND wi_crossing_tests "${CMAKE_CURRENT_BINARY_DIR}/P2.map")
  set_tests_properties(crossing_500 PROPERTIES TIMEOUT 120)
  add_executable(wi_rally_tests tests/rally_test.cpp)
  target_link_libraries(wi_rally_tests PRIVATE wi_session)
  add_test(NAME crossing_rally COMMAND wi_rally_tests "${CMAKE_CURRENT_BINARY_DIR}/P2.map")
  set_tests_properties(crossing_rally PROPERTIES TIMEOUT 45)

  add_executable(wi_fleet_tests tests/fleet_test.cpp)
  target_link_libraries(wi_fleet_tests PRIVATE wi_navigation)
  add_test(NAME atlas_traffic COMMAND wi_fleet_tests)
  set_tests_properties(atlas_traffic PROPERTIES TIMEOUT 120)

  add_executable(wi_terrain_tests tests/terrain_test.cpp)
  target_link_libraries(wi_terrain_tests PRIVATE wi_landscape)
  add_test(NAME t06_terrain COMMAND wi_terrain_tests)

  add_executable(wi_copper_tests tests/copper_test.cpp)
  target_link_libraries(wi_copper_tests PRIVATE wi_copper)
  add_test(NAME t06_match COMMAND wi_copper_tests)
  add_test(NAME t06_write COMMAND wi_copper_tests --write)
  add_test(NAME t06_continue COMMAND wi_copper_tests --read)
  set_tests_properties(t06_write PROPERTIES FIXTURES_SETUP ford)
  set_tests_properties(t06_continue PROPERTIES FIXTURES_REQUIRED ford)
  set_tests_properties(t06_match t06_write t06_continue PROPERTIES TIMEOUT 90)

  add_executable(wi_watch_tests tests/watch_test.cpp)
  target_link_libraries(wi_watch_tests PRIVATE wi_mission)
  add_test(NAME t05_watch COMMAND wi_watch_tests)
  add_test(NAME t05_save COMMAND wi_watch_tests --write)
  add_test(NAME t05_resume COMMAND wi_watch_tests --read)
  set_tests_properties(t05_save PROPERTIES FIXTURES_SETUP ridge)
  set_tests_properties(t05_resume PROPERTIES FIXTURES_REQUIRED ridge)
  set_tests_properties(t05_watch t05_save t05_resume PROPERTIES TIMEOUT 60)

  add_executable(wi_yard_tests tests/yard_test.cpp)
  target_link_libraries(wi_yard_tests PRIVATE wi_economy)
  add_test(NAME t04_yard COMMAND wi_yard_tests)
  set_tests_properties(t04_yard PROPERTIES TIMEOUT 60)

  add_executable(wi_depot_tests tests/depot_test.cpp)
  target_link_libraries(wi_depot_tests PRIVATE wi_economy)
  add_test(NAME t04_depot COMMAND wi_depot_tests)
  set_tests_properties(t04_depot PROPERTIES TIMEOUT 90)

  add_executable(wi_atlas_routes tests/atlas_routes.cpp)
  target_link_libraries(wi_atlas_routes PRIVATE wi_navigation)

  add_executable(wi_t03_tests tests/t03_acceptance.cpp)
  target_link_libraries(wi_t03_tests PRIVATE wi_session)
  add_test(NAME t03_acceptance COMMAND wi_t03_tests "${CMAKE_CURRENT_BINARY_DIR}/T01.map"
    "${CMAKE_CURRENT_BINARY_DIR}/UX01.map")
  set_tests_properties(t03_acceptance PROPERTIES TIMEOUT 60)

  add_executable(wi_drive_tests tests/drive_test.cpp)
  target_link_libraries(wi_drive_tests PRIVATE wi_session)
  add_test(NAME t03_drive COMMAND wi_drive_tests "${CMAKE_CURRENT_BINARY_DIR}/P2.map")
  set_tests_properties(t03_drive PROPERTIES TIMEOUT 30)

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

option(WI_BUILD_CLIENT "Build the optional native T01 client" OFF)
if(WI_BUILD_CLIENT)
  find_package(SDL3 3.4.22 EXACT CONFIG REQUIRED)
  add_executable(wi_front WIN32 src/client/front_main.cpp src/client/front.cpp src/client/front_draw.cpp
      src/client/front_options.cpp src/client/front_audio.cpp src/client/ground_view.cpp src/client/terrain_inspector.cpp
      src/client/watch_input.cpp src/client/watch_draw.cpp src/client/scout.cpp)
  target_include_directories(wi_front PRIVATE src/client)
  target_link_libraries(wi_front PRIVATE wi_copper wi_landscape wi_mission SDL3::SDL3)
  if(MSVC)
    target_compile_options(wi_front PRIVATE /W4 /permissive- /utf-8)
  endif()
  if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET wi_front POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>"
        "$<TARGET_FILE_DIR:wi_front>" VERBATIM)
  endif()
  if(BUILD_TESTING)
    target_sources(wi_front PRIVATE tests/front_smoke.cpp)
    target_compile_definitions(wi_front PRIVATE WI_FRONT_TEST)
    add_test(NAME front_window COMMAND wi_front --smoke)
    set_tests_properties(front_window PROPERTIES TIMEOUT 60 ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_AUDIO_DRIVER=dummy")
  endif()

  add_executable(wi_watch WIN32 src/client/watch_main.cpp src/client/watch_input.cpp src/client/watch_draw.cpp src/client/scout.cpp)
  target_include_directories(wi_watch PRIVATE src/client)
  target_link_libraries(wi_watch PRIVATE wi_mission SDL3::SDL3)
  if(MSVC)
    target_compile_options(wi_watch PRIVATE /W4 /permissive- /utf-8)
  endif()
  if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET wi_watch POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>"
        "$<TARGET_FILE_DIR:wi_watch>" VERBATIM)
  endif()
  if(BUILD_TESTING)
    target_sources(wi_watch PRIVATE tests/watch_smoke.cpp)
    target_compile_definitions(wi_watch PRIVATE WI_WITH_SMOKE)
    add_test(NAME watch_window COMMAND wi_watch --smoke)
    set_tests_properties(watch_window PROPERTIES TIMEOUT 45 ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  endif()

  add_executable(wi_depot WIN32 src/client/depot_main.cpp src/client/depot_draw.cpp src/client/yard_input.cpp)
  target_include_directories(wi_depot PRIVATE src/client)
  target_link_libraries(wi_depot PRIVATE wi_economy SDL3::SDL3)
  if(MSVC)
    target_compile_options(wi_depot PRIVATE /W4 /permissive- /utf-8)
  endif()
  if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET wi_depot POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>"
        "$<TARGET_FILE_DIR:wi_depot>" VERBATIM)
  endif()
  if(BUILD_TESTING)
    target_sources(wi_depot PRIVATE tests/depot_smoke.cpp)
    target_compile_definitions(wi_depot PRIVATE WI_WITH_SMOKE)
    add_test(NAME depot_window COMMAND wi_depot --smoke)
    set_tests_properties(depot_window PROPERTIES TIMEOUT 45 ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  endif()

  add_executable(wi_atlas WIN32 src/client/atlas_main.cpp)
  target_link_libraries(wi_atlas PRIVATE wi_navigation SDL3::SDL3)
  target_include_directories(wi_atlas PRIVATE src/client)
  if(MSVC)
    target_compile_options(wi_atlas PRIVATE /W4 /permissive- /utf-8)
  endif()
  add_custom_command(TARGET wi_atlas POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_SOURCE_DIR}/scenarios/atlas.map"
      "$<TARGET_FILE_DIR:wi_atlas>/atlas.map" VERBATIM)
  if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET wi_atlas POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>"
        "$<TARGET_FILE_DIR:wi_atlas>" VERBATIM)
  endif()
  if(BUILD_TESTING)
    target_sources(wi_atlas PRIVATE tests/atlas_load.cpp)
    target_compile_definitions(wi_atlas PRIVATE WI_WITH_SMOKE)
    add_test(NAME atlas_window COMMAND wi_atlas --smoke)
    set_tests_properties(atlas_window PROPERTIES TIMEOUT 60 ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  endif()
  add_executable(wi_client WIN32 src/client/interaction.cpp
    src/client/main.cpp src/client/scene.cpp src/client/art.cpp src/client/scout.cpp src/client/draw.cpp)
  target_include_directories(wi_client PRIVATE src/client)
  target_link_libraries(wi_client PRIVATE wi_session SDL3::SDL3)
  if(MSVC)
    target_compile_options(wi_client PRIVATE /W4 /permissive- /utf-8)
  endif()
  add_custom_command(TARGET wi_client POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/T01.map"
      "$<TARGET_FILE_DIR:wi_client>/T01.map"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/UX01.map"
      "$<TARGET_FILE_DIR:wi_client>/UX01.map" VERBATIM)
  if(WIN32 AND TARGET SDL3::SDL3-shared)
    add_custom_command(TARGET wi_client POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>"
        "$<TARGET_FILE_DIR:wi_client>" VERBATIM)
  endif()
  foreach(probe IN ITEMS p2 p3)
    add_executable(wi_${probe} WIN32 src/client/${probe}_main.cpp src/client/${probe}_draw.cpp
      src/client/art.cpp src/client/scout.cpp)
    target_include_directories(wi_${probe} PRIVATE src/client)
    target_link_libraries(wi_${probe} PRIVATE wi_session SDL3::SDL3)
    if(MSVC)
      target_compile_options(wi_${probe} PRIVATE /W4 /permissive- /utf-8)
    endif()
    add_custom_command(TARGET wi_${probe} POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_CURRENT_BINARY_DIR}/P2.map"
        "$<TARGET_FILE_DIR:wi_${probe}>/P2.map" VERBATIM)
    if(WIN32 AND TARGET SDL3::SDL3-shared)
      add_custom_command(TARGET wi_${probe} POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:SDL3::SDL3-shared>"
          "$<TARGET_FILE_DIR:wi_${probe}>" VERBATIM)
    endif()
  endforeach()
  if(BUILD_TESTING)
    target_sources(wi_p2 PRIVATE tests/p2_smoke.cpp)
    target_compile_definitions(wi_p2 PRIVATE WI_WITH_SMOKE)
    add_test(NAME passage_window COMMAND wi_p2 --smoke)
    set_tests_properties(passage_window PROPERTIES TIMEOUT 30 ENVIRONMENT "SDL_VIDEODRIVER=dummy")
    target_sources(wi_p3 PRIVATE tests/p3_smoke.cpp)
    target_compile_definitions(wi_p3 PRIVATE WI_WITH_SMOKE)
    add_test(NAME crossing_window COMMAND wi_p3 --smoke)
    set_tests_properties(crossing_window PROPERTIES TIMEOUT 45 ENVIRONMENT "SDL_VIDEODRIVER=dummy")
    target_sources(wi_client PRIVATE tests/client_smoke.cpp tests/squad_smoke.cpp tests/infantry_smoke.cpp tests/column_smoke.cpp)
    target_compile_definitions(wi_client PRIVATE WI_WITH_SMOKE)
    add_test(NAME canyon_window COMMAND wi_client --smoke)
    set_tests_properties(canyon_window PROPERTIES TIMEOUT 25 ENVIRONMENT "SDL_VIDEODRIVER=dummy")
  endif()
endif()
