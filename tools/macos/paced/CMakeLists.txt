cmake_minimum_required(VERSION 3.26)
project(DreamblastPacedHost LANGUAGES C OBJC)

# Separately identified native lane for the timer-paced guest. The shared host source in the parent
# directory is compiled unchanged with its interactive-host descriptor set to the strictly admitted
# image; nothing here edits or replaces the other native lanes.
foreach(_required Dreamblast_EXPECTED_PREFIX Dreamblast_EXPECTED_BUILD_ID)
  if(NOT DEFINED ${_required} OR "${${_required}}" STREQUAL "")
    message(FATAL_ERROR "${_required} must be supplied explicitly")
  endif()
endforeach()
find_package(Dreamblast CONFIG REQUIRED)
if(NOT Dreamblast_BUILD_ID STREQUAL Dreamblast_EXPECTED_BUILD_ID)
  message(FATAL_ERROR "Dreamblast package identity mismatch")
endif()
file(REAL_PATH "${Dreamblast_EXPECTED_PREFIX}" _prefix)
get_target_property(_includes Dreamblast::Core INTERFACE_INCLUDE_DIRECTORIES)
get_target_property(_configs Dreamblast::Core IMPORTED_CONFIGURATIONS)
set(_paths ${_includes})
foreach(_cfg IN LISTS _configs)
  get_target_property(_archive Dreamblast::Core IMPORTED_LOCATION_${_cfg})
  list(APPEND _paths "${_archive}")
endforeach()
if(NOT _paths)
  message(FATAL_ERROR "Dreamblast imported package has no include/archive paths")
endif()
foreach(_path IN LISTS _paths)
  file(REAL_PATH "${_path}" _real)
  cmake_path(IS_PREFIX _prefix "${_real}" NORMALIZE _contained)
  if(NOT _contained OR NOT EXISTS "${_real}")
    message(FATAL_ERROR "Dreamblast source or foreign prefix fallback")
  endif()
endforeach()
get_target_property(_dependencies Dreamblast::Core INTERFACE_LINK_LIBRARIES)
if(_dependencies)
  message(FATAL_ERROR "Unexpected installed link dependencies")
endif()

# One descriptor: the admitted file, its exact even byte count and its lowercase SHA-256, all or nothing.
set(_paced_inputs
  Dreamblast_PACED_GUEST_FILE
  Dreamblast_PACED_GUEST_BYTES
  Dreamblast_PACED_GUEST_SHA256)
set(_paced_supplied 0)
foreach(_input IN LISTS _paced_inputs)
  if(DEFINED ${_input} AND NOT "${${_input}}" STREQUAL "")
    math(EXPR _paced_supplied "${_paced_supplied} + 1")
  endif()
endforeach()
if(NOT _paced_supplied EQUAL 3)
  message(FATAL_ERROR "The paced guest file, exact byte count and SHA-256 are one required descriptor")
endif()
if(NOT EXISTS "${Dreamblast_PACED_GUEST_FILE}" OR IS_SYMLINK "${Dreamblast_PACED_GUEST_FILE}")
  message(FATAL_ERROR "The admitted paced guest must be a regular non-symlink file")
endif()
if(NOT Dreamblast_PACED_GUEST_BYTES MATCHES "^[0-9]+$")
  message(FATAL_ERROR "Paced guest byte count must be an exact integer")
endif()
if(Dreamblast_PACED_GUEST_BYTES LESS 2 OR Dreamblast_PACED_GUEST_BYTES GREATER 65536)
  message(FATAL_ERROR "Paced guest byte count is outside the admitted image limit")
endif()
math(EXPR _paced_odd "${Dreamblast_PACED_GUEST_BYTES} % 2")
if(_paced_odd)
  message(FATAL_ERROR "Paced SH-4 guest byte count must be even")
endif()
string(LENGTH "${Dreamblast_PACED_GUEST_SHA256}" _paced_sha_length)
if(NOT _paced_sha_length EQUAL 64 OR NOT Dreamblast_PACED_GUEST_SHA256 MATCHES "^[0-9a-f]+$")
  message(FATAL_ERROR "Paced guest identity must be lowercase SHA-256")
endif()
file(SIZE "${Dreamblast_PACED_GUEST_FILE}" _paced_actual_size)
file(SHA256 "${Dreamblast_PACED_GUEST_FILE}" _paced_actual_sha)
if(NOT _paced_actual_size EQUAL Dreamblast_PACED_GUEST_BYTES OR
    NOT _paced_actual_sha STREQUAL Dreamblast_PACED_GUEST_SHA256)
  message(FATAL_ERROR "Paced guest bytes differ from the strictly admitted descriptor")
endif()

set_source_files_properties("${Dreamblast_PACED_GUEST_FILE}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
set_source_files_properties(../SceneHost.m paced_selftest.m PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
add_executable(dreamblast-paced-host MACOSX_BUNDLE ../SceneHost.m "${Dreamblast_PACED_GUEST_FILE}")
add_executable(dreamblast-paced-selftest MACOSX_BUNDLE ../SceneHost.m paced_selftest.m "${Dreamblast_PACED_GUEST_FILE}")
set_target_properties(dreamblast-paced-host PROPERTIES
  MACOSX_BUNDLE_GUI_IDENTIFIER "org.dreamblast.local.paced-host"
  MACOSX_BUNDLE_BUNDLE_NAME "Dreamblast Host"
  MACOSX_BUNDLE_BUNDLE_VERSION "1"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "0.0.1")
set_target_properties(dreamblast-paced-selftest PROPERTIES
  MACOSX_BUNDLE_GUI_IDENTIFIER "org.dreamblast.local.paced-selftest"
  MACOSX_BUNDLE_BUNDLE_NAME "Dreamblast Test"
  MACOSX_BUNDLE_BUNDLE_VERSION "1"
  MACOSX_BUNDLE_SHORT_VERSION_STRING "0.0.1")
foreach(_target dreamblast-paced-host dreamblast-paced-selftest)
  target_compile_definitions(${_target} PRIVATE
    EXPECTED_BUILD_ID="${Dreamblast_EXPECTED_BUILD_ID}"
    DB_INTERACTIVE_HOST=1
    DB_INTERACTIVE_GUEST_BYTES=${Dreamblast_PACED_GUEST_BYTES}
    DB_INTERACTIVE_GUEST_SHA256="${Dreamblast_PACED_GUEST_SHA256}")
  target_include_directories(${_target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
  target_link_libraries(${_target} PRIVATE Dreamblast::Core "-framework AppKit" "-framework CoreGraphics" "-framework AudioToolbox")
  set_target_properties(${_target} PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO OBJC_STANDARD 17 OBJC_STANDARD_REQUIRED YES OBJC_EXTENSIONS NO)
endforeach()
target_compile_definitions(dreamblast-paced-selftest PRIVATE DB_HOST_SELFTEST=1)

# Recheck the source descriptor and both bundled copies after every link so an image changed between
# configure and build cannot become the app payload.
set(_verify_script "${CMAKE_CURRENT_BINARY_DIR}/verify-paced-guest.cmake")
file(WRITE "${_verify_script}"
"file(SIZE \"${Dreamblast_PACED_GUEST_FILE}\" source_size)
file(SHA256 \"${Dreamblast_PACED_GUEST_FILE}\" source_sha)
if(NOT source_size EQUAL ${Dreamblast_PACED_GUEST_BYTES} OR NOT source_sha STREQUAL \"${Dreamblast_PACED_GUEST_SHA256}\")
  message(FATAL_ERROR \"Paced guest source changed after descriptor admission\")
endif()
file(SIZE \"\${BUNDLE}/Contents/Resources/guest.bin\" bundle_size)
file(SHA256 \"\${BUNDLE}/Contents/Resources/guest.bin\" bundle_sha)
if(NOT bundle_size EQUAL ${Dreamblast_PACED_GUEST_BYTES} OR NOT bundle_sha STREQUAL \"${Dreamblast_PACED_GUEST_SHA256}\")
  message(FATAL_ERROR \"Bundled paced guest differs from descriptor\")
endif()
")
foreach(_target dreamblast-paced-host dreamblast-paced-selftest)
  add_custom_command(TARGET ${_target} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -DBUNDLE=$<TARGET_BUNDLE_DIR:${_target}> -P "${_verify_script}"
    VERBATIM)
endforeach()
