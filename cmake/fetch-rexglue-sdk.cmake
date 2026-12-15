# Downloads the pinned ReXGlue SDK release into rexglue/<platform>.
#
# Usage, from the project root:
#   cmake -P cmake/fetch-rexglue-sdk.cmake
#
# Does nothing when the pinned archive is already unpacked. A folder that holds
# another version is renamed, never deleted.
#
# To move to another release, change the version and hash below. GitHub lists
# the SHA-256 of each archive on the release page.

cmake_minimum_required(VERSION 3.25)

set(REXSDK_PLATFORM "win-amd64")
set(REXSDK_VERSION "0.15.0")
# REXSDK_URL and REXSDK_SHA256 can be overridden with -D to use a local archive.
if(NOT DEFINED REXSDK_URL)
    set(REXSDK_URL "https://github.com/rexglue/rexglue-sdk/releases/download/v${REXSDK_VERSION}/rexglue-sdk-${REXSDK_VERSION}-${REXSDK_PLATFORM}.zip")
endif()
if(NOT DEFINED REXSDK_SHA256)
    set(REXSDK_SHA256 "4e0677a3057a93f0f83dfd71ca0a084daa671329bef5b97e3e9d013215d277c0")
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
