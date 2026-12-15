# Downloads the pinned ReXGlue SDK release into rexglue/<platform>.
#
# Usage, from the project root:
#   cmake -P cmake/fetch-rexglue-sdk.cmake
#
# Does nothing when the pinned archive is already unpacked. A folder that holds
# another version is renamed, never deleted.
#
# To move to another release, change the version and hashes below. GitHub lists
# the SHA-256 of each archive on the release page.

cmake_minimum_required(VERSION 3.25)

set(REXSDK_VERSION "0.15.0")
set(REXSDK_SHA256_win-amd64 "4e0677a3057a93f0f83dfd71ca0a084daa671329bef5b97e3e9d013215d277c0")
set(REXSDK_SHA256_linux-amd64 "d017bc343f212b590623a155c4aceec1e26a05d34e4f8667ae23f47c40425fc9")
set(REXSDK_SHA256_linux-arm64 "99b05d08fcfa12e46c749ac043b09699291c9bce18cd1d60a8c8a75a9c75f5ae")

# The platform of this computer. Override with -DREXSDK_PLATFORM=...
if(NOT DEFINED REXSDK_PLATFORM)
    if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
        execute_process(COMMAND uname -m OUTPUT_VARIABLE machine OUTPUT_STRIP_TRAILING_WHITESPACE)
        if(machine MATCHES "^(aarch64|arm64)$")
            set(REXSDK_PLATFORM "linux-arm64")
        else()
            set(REXSDK_PLATFORM "linux-amd64")
        endif()
    else()
        set(REXSDK_PLATFORM "win-amd64")
    endif()
endif()
# REXSDK_URL and REXSDK_SHA256 can be overridden with -D to use a local archive.
if(NOT DEFINED REXSDK_URL)
    set(REXSDK_URL "https://github.com/rexglue/rexglue-sdk/releases/download/v${REXSDK_VERSION}/rexglue-sdk-${REXSDK_VERSION}-${REXSDK_PLATFORM}.zip")
endif()
if(NOT DEFINED REXSDK_SHA256)
    if(NOT DEFINED REXSDK_SHA256_${REXSDK_PLATFORM})
        message(FATAL_ERROR "No SDK is pinned for the platform ${REXSDK_PLATFORM}")
    endif()
    set(REXSDK_SHA256 "${REXSDK_SHA256_${REXSDK_PLATFORM}}")
endif()
if(NOT DEFINED REXSDK_ROOT)
    set(REXSDK_ROOT "${CMAKE_CURRENT_LIST_DIR}/../rexglue")
endif()
get_filename_component(REXSDK_ROOT "${REXSDK_ROOT}" ABSOLUTE)

set(target "${REXSDK_ROOT}/${REXSDK_PLATFORM}")
set(stamp "${target}/.fetched-sha256")

if(EXISTS "${stamp}")
    file(READ "${stamp}" current)
    string(STRIP "${current}" current)
    if(current STREQUAL REXSDK_SHA256)
        message(STATUS "ReXGlue SDK ${REXSDK_VERSION} is already in ${target}")
        return()
    endif()
endif()

string(TIMESTAMP now "%Y%m%d-%H%M%S")
set(archive "${REXSDK_ROOT}/sdk-${now}.zip")
set(unpack "${REXSDK_ROOT}/unpack-${now}")
file(MAKE_DIRECTORY "${REXSDK_ROOT}")

message(STATUS "Downloading ${REXSDK_URL}")
file(DOWNLOAD "${REXSDK_URL}" "${archive}" STATUS status TLS_VERIFY ON)
list(GET status 0 code)
list(GET status 1 reason)
if(NOT code EQUAL 0)
    file(REMOVE "${archive}")
    message(FATAL_ERROR "The SDK download failed: ${reason}")
endif()

file(SHA256 "${archive}" actual)
if(NOT actual STREQUAL REXSDK_SHA256)
    file(REMOVE "${archive}")
    message(FATAL_ERROR "The SDK archive has the wrong SHA-256.\n  expected ${REXSDK_SHA256}\n  actual   ${actual}")
endif()

file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${unpack}")
file(REMOVE "${archive}")

# The package can sit at the top of the archive or inside one folder.
file(GLOB configs "${unpack}/lib/cmake/rexglue" "${unpack}/*/lib/cmake/rexglue")
list(LENGTH configs count)
if(NOT count EQUAL 1)
    message(FATAL_ERROR "No SDK package was found in ${unpack}")
endif()
get_filename_component(package "${configs}/../../.." ABSOLUTE)

if(EXISTS "${target}")
    file(RENAME "${target}" "${target}.old-${now}")
    message(STATUS "Moved the previous SDK to ${target}.old-${now}")
endif()
file(RENAME "${package}" "${target}")
file(REMOVE_RECURSE "${unpack}")
file(WRITE "${stamp}" "${REXSDK_SHA256}\n")
message(STATUS "ReXGlue SDK ${REXSDK_VERSION} is ready in ${target}")
