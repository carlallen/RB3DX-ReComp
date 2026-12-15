# Writes the hook tables for the RB3Enhanced.dll in game_files/ to generated/rb3e/. Include before
# cmake/write-manifest.cmake. Sets RB3E_DLL, empty when the mod is not there.
#
# The tables need the source of the mod, at the commit that the DLL was built from. The DLL names
# its commit, and the source is downloaded from https://github.com/RBEnhanced/RB3Enhanced to match.
# GitHub serves the commits of public forks there too.
#
# To use a folder with the source instead, such as for a commit that was never pushed, configure
# with -DRB3E_SOURCE_DIR=<folder>.

set(RB3E_SOURCE_DIR "" CACHE PATH "RB3Enhanced source to use instead of a download")

file(GLOB RB3E_DLL CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/game_files/RB3Enhanced.dll")
set(_rb3e_out "${CMAKE_CURRENT_SOURCE_DIR}/generated/rb3e")

if (NOT RB3E_DLL)
  # Codegen looks for hooks in this folder, so it has to exist.
  file(REMOVE_RECURSE "${_rb3e_out}")
  file(MAKE_DIRECTORY "${_rb3e_out}")
  message(STATUS "RB3Enhanced: no game_files/RB3Enhanced.dll, building without the mod")
  return()
endif ()

file(MAKE_DIRECTORY "${_rb3e_out}")
set(_rb3e_tool "${CMAKE_CURRENT_SOURCE_DIR}/tools/rb3e_gen.pl")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${RB3E_DLL}" "${_rb3e_tool}")

# An unpacked DLL can have a time in the future, from another time zone. Ninja would then find every
# file made from it out of date, and configure again without end.
file(TIMESTAMP "${RB3E_DLL}" _dll_time "%s" UTC)
string(TIMESTAMP _now "%s" UTC)
if (_dll_time GREATER _now)
  message(STATUS "RB3Enhanced: the DLL has a time in the future, setting it to now")
  file(TOUCH_NOCREATE "${RB3E_DLL}")
endif ()

# On Windows, Perl comes with Git.
find_package(Git QUIET)
set(_rb3e_perl_hints "")
if (GIT_EXECUTABLE)
  get_filename_component(_git_dir "${GIT_EXECUTABLE}" DIRECTORY)
  set(_rb3e_perl_hints "${_git_dir}/../usr/bin" "${_git_dir}/../../usr/bin")
endif ()
find_program(RB3E_PERL perl HINTS ${_rb3e_perl_hints})
if (NOT RB3E_PERL)
  message(FATAL_ERROR "RB3Enhanced needs Perl to build, which comes with Git for Windows. "
                      "Install it, or move RB3Enhanced.dll out of game_files/.")
endif ()

execute_process(
  COMMAND "${RB3E_PERL}" "${_rb3e_tool}" version "${RB3E_DLL}"
  RESULT_VARIABLE _result OUTPUT_VARIABLE _output ERROR_VARIABLE _error
  OUTPUT_STRIP_TRAILING_WHITESPACE)
if (NOT _result EQUAL 0 OR NOT _output MATCHES "^([^ ]+) ([0-9a-f]+)$")
  message(FATAL_ERROR "The version of game_files/RB3Enhanced.dll could not be read: ${_error}")
endif ()
set(_rb3e_version "${CMAKE_MATCH_1}")
set(_rb3e_commit "${CMAKE_MATCH_2}")

if (RB3E_SOURCE_DIR)
  set(_rb3e_source "${RB3E_SOURCE_DIR}")
  message(STATUS "RB3Enhanced: version ${_rb3e_version}, source from ${_rb3e_source}")
else ()
  set(_rb3e_url "https://github.com/RBEnhanced/RB3Enhanced/archive/${_rb3e_commit}.tar.gz")
  message(STATUS "RB3Enhanced: version ${_rb3e_version}, source from commit ${_rb3e_commit}")
  if (_rb3e_version MATCHES "dirty")
    message(WARNING "This RB3Enhanced.dll was built with changes that are not in commit "
                    "${_rb3e_commit}. If the build fails, set RB3E_SOURCE_DIR to its source.")
  endif ()

  set(_rb3e_source "${CMAKE_CURRENT_SOURCE_DIR}/generated/rb3e_source/${_rb3e_commit}")
  if (NOT EXISTS "${_rb3e_source}")
    set(_archive "${_rb3e_source}.tar.gz")
    set(_unpack "${_rb3e_source}.unpack")
    message(STATUS "Downloading ${_rb3e_url}")
    file(DOWNLOAD "${_rb3e_url}" "${_archive}" STATUS _status TLS_VERIFY ON)
    list(GET _status 0 _code)
    if (NOT _code EQUAL 0)
      list(GET _status 1 _reason)
      file(REMOVE "${_archive}")
      message(FATAL_ERROR "The RB3Enhanced source was not downloaded from ${_rb3e_url}: ${_reason}\n"
                          "Set RB3E_SOURCE_DIR to a folder with the source, or move "
                          "RB3Enhanced.dll out of game_files/.")
    endif ()
    file(REMOVE_RECURSE "${_unpack}")
    file(ARCHIVE_EXTRACT INPUT "${_archive}" DESTINATION "${_unpack}")
    file(REMOVE "${_archive}")
    # The archive has one folder at the top.
    file(GLOB _top "${_unpack}/*")
    file(RENAME "${_top}" "${_rb3e_source}")
    file(REMOVE_RECURSE "${_unpack}")
  endif ()
endif ()

execute_process(
  COMMAND "${RB3E_PERL}" "${_rb3e_tool}" tables "${RB3E_DLL}"
          "${CMAKE_CURRENT_SOURCE_DIR}/game_files/default.xex" "${_rb3e_source}" "${_rb3e_out}"
  RESULT_VARIABLE _result OUTPUT_VARIABLE _output ERROR_VARIABLE _error
  OUTPUT_STRIP_TRAILING_WHITESPACE)
if (NOT _result EQUAL 0)
  message(FATAL_ERROR "The hook tables for RB3Enhanced could not be written: ${_error}")
endif ()
message(STATUS "RB3Enhanced: ${_output}")
