# The legacy .rc owns RT_MANIFEST 1. Apply this only to the game target,
# after its add_subdirectory() has run. Leave SDL and inicrunch untouched.
if(MSVC AND CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    cmake_language(DEFER CALL target_link_options HostileTakeover PRIVATE /MANIFEST:NO)
endif()
