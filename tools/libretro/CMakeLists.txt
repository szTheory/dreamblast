# Linux x86_64 libretro core module. It links the public Core sources and the
# three host disc-unit sources: no SDL2, no ELF loader and no CTest registration.
# The adapter is host-side code.
#
# The module compiles its own position-independent copy of the Core and disc
# sources into one private static library rather than linking the installed
# static archives. Those archives keep their existing non-PIC build for static
# consumers; the module needs -fPIC because a non-PIC archive can fail the
# shared-module link as soon as the Core gains a global table or an address
# constant.
add_library(dreamblast_libretro_core STATIC)
# DREAMBLAST_CORE_SOURCES holds repository-relative paths; resolve them against
# the project root because add_library here would otherwise look under
# tools/libretro/.
set(_dreamblast_libretro_core_sources "")
foreach(_source IN LISTS DREAMBLAST_CORE_SOURCES)
  list(APPEND _dreamblast_libretro_core_sources "${PROJECT_SOURCE_DIR}/${_source}")
endforeach()
# The disc unit is a private copy as well: the installed dreamblast_disc archive
# is non-PIC and must not be linked into a module.
foreach(_source disc/boot.c disc/gdi.c disc/iso9660.c)
  list(APPEND _dreamblast_libretro_core_sources "${PROJECT_SOURCE_DIR}/${_source}")
endforeach()
target_sources(dreamblast_libretro_core PRIVATE ${_dreamblast_libretro_core_sources})
set_target_properties(dreamblast_libretro_core PROPERTIES
  POSITION_INDEPENDENT_CODE ON)
target_include_directories(dreamblast_libretro_core PRIVATE
  "${PROJECT_SOURCE_DIR}/include"
  "${PROJECT_SOURCE_DIR}/disc"
  "${CMAKE_BINARY_DIR}/generated/$<CONFIG>")
db_strict(dreamblast_libretro_core)

add_library(dreamblast_libretro MODULE dreamblast_libretro.c)
set_target_properties(dreamblast_libretro PROPERTIES
  PREFIX ""
  SUFFIX ".so"
  LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/libretro")
target_include_directories(dreamblast_libretro PRIVATE
  "${CMAKE_CURRENT_SOURCE_DIR}"
  "${PROJECT_SOURCE_DIR}/include"
  "${PROJECT_SOURCE_DIR}/disc"
  "${CMAKE_BINARY_DIR}/generated/$<CONFIG>")
target_link_libraries(dreamblast_libretro PRIVATE dreamblast_libretro_core)
# Export only the RETRO_API entry points. --exclude-libs,ALL localizes every
# symbol the module takes from an archive, so the Core's db_* internals are not
# preemptible; --no-undefined turns a missing symbol into a link error instead
# of a dlopen failure. Sanitizer builds skip --no-undefined: clang on Linux does
# not link the sanitizer runtime into a shared object, so its __asan_ and __ubsan_
# references stay undefined until the host process provides them at load time.
target_link_options(dreamblast_libretro PRIVATE "LINKER:--exclude-libs,ALL")
if(NOT DREAMBLAST_SANITIZERS)
  target_link_options(dreamblast_libretro PRIVATE "LINKER:--no-undefined")
endif()
db_strict(dreamblast_libretro)

# The version the core reports and the .info next to it both come from the
# project version. The committed .info keeps a placeholder; use the filled copy.
target_compile_definitions(dreamblast_libretro PRIVATE
  DB_LIBRETRO_VERSION="${PROJECT_VERSION}-prerelease")
set(VERSION "${PROJECT_VERSION}")
configure_file(dreamblast_libretro.info
  "${CMAKE_BINARY_DIR}/libretro/dreamblast_libretro.info" @ONLY)
