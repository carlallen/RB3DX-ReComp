# rb3dx - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(rb3dx LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.15.0 REQUIRED CONFIG)
endif ()

if (UNIX AND NOT APPLE)
  # Square roots become CPU instructions instead of calls to sqrtf, which glibc 2.43 gave a new
  # version. With the call, a build from a new distribution does not start on an older one.
  add_compile_options(-fno-math-errno)
endif ()

include(cmake/rb3enhanced.cmake)
include(cmake/write-manifest.cmake)
rexglue_project(rb3dx OUTPUT_DIR generated/default)

# The recompiled RB3Enhanced.dll, a target that codegen adds when the mod is in game_files/. These
# hooks connect it to the game.
if (TARGET rb3dx_RB3Enhanced)
  target_sources(rb3dx_RB3Enhanced PRIVATE rb3e_dll/rb3e_stubs.cpp)
endif ()

# Host sources. src/main.cpp stays on the executable.
set(RB3DX_HOST_SOURCES
    src/rb3dx_hooks.cpp
    src/rb3e.cpp
    src/dlc_folder.cpp
    src/profiles.cpp
    src/profile_menu.cpp
    src/xam_users.cpp
    src/controller_types.cpp
    src/controller_setup.cpp
    src/instrument_detect.cpp
    src/game_dialog.cpp
    src/xnet_random.cpp
    src/drop_out.cpp
    src/exit_button.cpp)
if (RB3E_DLL)
  list(APPEND RB3DX_HOST_SOURCES generated/rb3e/rb3e_sites.cpp)
else ()
  list(APPEND RB3DX_HOST_SOURCES src/rb3e_none.cpp)
endif ()

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(rb3dx_common OBJECT ${RB3DX_HOST_SOURCES})
rexglue_setup_host_library(rb3dx_common)
# For src/instrument_detect.cpp. It is the SDL3 that the SDK's input driver uses.
target_link_libraries(rb3dx_common PRIVATE SDL3::SDL3-shared)

if (WIN32)
  add_executable(rb3dx WIN32 src/main.cpp)
else ()
  add_executable(rb3dx src/main.cpp)
endif ()

rexglue_setup_target(rb3dx)
target_link_libraries(rb3dx PRIVATE rb3dx_common SDL3::SDL3-shared)

if (UNIX AND NOT APPLE)
  # The recompiled RB3Enhanced.dll finds this function by name. Export only this one: with
  # ENABLE_EXPORTS the game's functions would replace the DLL's functions of the same name.
  target_link_options(rb3dx PRIVATE -Wl,--export-dynamic-symbol=rb3e_FindOriginal)
endif ()
