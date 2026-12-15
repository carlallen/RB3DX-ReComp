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
rexglue_project(rb3dx OUTPUT_DIR generated/default)

# Host sources. src/main.cpp stays on the executable.
set(RB3DX_HOST_SOURCES
    src/rb3dx_hooks.cpp
    src/dlc_folder.cpp
    src/profiles.cpp
    src/xam_users.cpp
    src/controller_types.cpp
    src/xnet_random.cpp
    src/controller_setup.cpp
    src/launcher.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(rb3dx_common OBJECT ${RB3DX_HOST_SOURCES})
rexglue_setup_host_library(rb3dx_common)

if (WIN32)
  add_executable(rb3dx WIN32 src/main.cpp)
else ()
  add_executable(rb3dx src/main.cpp)
endif ()

rexglue_setup_target(rb3dx)
target_link_libraries(rb3dx PRIVATE rb3dx_common)

# A map of the executable, so the host addresses in a crash report can be traced to the recompiled
# guest functions (sub_8XXXXXXX).
if (WIN32)
  target_link_options(rb3dx PRIVATE "LINKER:/MAP:$<TARGET_FILE_DIR:rb3dx>/rb3dx.map")
endif ()
