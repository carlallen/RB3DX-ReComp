# Writes rb3dx_manifest.toml, the file that codegen reads. Include before rexglue_project.
#
# RB3Enhanced is optional: its module is in the manifest only when game_files/RB3Enhanced.dll
# exists. CONFIGURE_DEPENDS repeats that check when a build starts. That is enough after the DLL is
# added. After it is removed, configure by hand first, because the build runs codegen with the old
# manifest before it configures.

file(GLOB _rb3e_dll CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/game_files/RB3Enhanced.dll")

set(_parts "${CMAKE_CURRENT_SOURCE_DIR}/config/manifest_game.toml")
if (_rb3e_dll)
  message(STATUS "RB3Enhanced: found, building with the mod")
  list(APPEND _parts "${CMAKE_CURRENT_SOURCE_DIR}/config/manifest_rb3e.toml")
else ()
  message(STATUS "RB3Enhanced: no game_files/RB3Enhanced.dll, building without the mod")
endif ()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${_parts})

set(_manifest "# Written by cmake/write-manifest.cmake from config/manifest_*.toml, do not edit.\n")
foreach (_part IN LISTS _parts)
  file(READ "${_part}" _text)
  string(APPEND _manifest "\n${_text}")
endforeach ()

set(_manifest_path "${CMAKE_CURRENT_SOURCE_DIR}/rb3dx_manifest.toml")
set(_old_manifest "")
if (EXISTS "${_manifest_path}")
  file(READ "${_manifest_path}" _old_manifest)
endif ()

if (NOT _manifest STREQUAL _old_manifest)
  file(WRITE "${_manifest_path}" "${_manifest}")
  # Without these lists the SDK treats the project as new: it runs codegen and configures again
  # before it compiles, so the mod's target appears or disappears within one build.
  file(REMOVE
       "${CMAKE_CURRENT_SOURCE_DIR}/generated/default/sources.cmake"
       "${CMAKE_CURRENT_SOURCE_DIR}/generated/default/dll_targets.cmake"
       "${CMAKE_CURRENT_SOURCE_DIR}/generated/default/codegen.build.stamp"
  )
  file(REMOVE_RECURSE "${CMAKE_CURRENT_SOURCE_DIR}/generated/rb3enhanced")
endif ()
