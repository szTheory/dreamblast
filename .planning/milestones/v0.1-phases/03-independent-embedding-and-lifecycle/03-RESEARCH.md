# Phase3 implementation evidence

2026-11-09. Existing core owns fixed RAM and copied load bytes but does not retain
an immutable reset image or expose reset/build identity. No runtime file/clock
operations exist. Existing sh scripts/check.sh is the proven check; reuse it.

## Current primary CMake documentation

[CMake importing/exporting guide](https://cmake.org/cmake/help/latest/guide/importing-exporting/index.html)
explains install(EXPORT), namespaced imported targets and relocatable install
interfaces. [CMakePackageConfigHelpers](https://cmake.org/cmake/help/latest/module/CMakePackageConfigHelpers.html)
recommends configure_package_config_file for relocatable configs and a package
version helper. Use only features available by the existing minimum3.26; do not
adopt newer optional helper arguments from the mutable latest-docs page. No
find_dependency is needed because the core has no external dependency.

## Recommendation and boundaries

Install static core, public header, export/config/version files into an isolated
prefix. Configure copied consumer with package registries disabled and explicit
prefix. Check imported header/archive locations are under that prefix. Hide the
original prefix before building relocated consumer; no relative/source fallback.

Retain an instance-owned reset image plus its accepted load/entry. Reinitialize
state/RAM without clearing saved content metadata; reset cannot allocate/fail after
preflight. Malformed loads and resets on unloaded/null instances preserve promises.

Hash actual header/core and compiler/target/effective flags/build configuration
into an opaque build identity in both library and config. Changes to source must
trigger CMake reconfiguration; use CMAKE_CONFIGURE_DEPENDS. The expected ID comes
from the selected build's generated metadata, not from whatever package is found.
A matching ID is not authentication, hardware qualification or stable ABI.

## Validation Architecture

New required installed_consumer CTest copies only consumer C/CMake files into
fresh temporary source/build dirs, installs SDK once, runs two-instance/reset/
refusal journey, relocates and hides original prefix, then repeats independently.
Configure must reject a stale expected identity with a named mismatch. A copied
archive whose embedded build ID is replaced with same-length test identity must
link but fail the native identity check with a specific exit/message. No arbitrary
build failure can satisfy that negative control. Bound child process timeouts.

No unresolved material prerequisite; native pointers/serialized access remain
caller obligations. No protected content, physical/paid test or publication.
