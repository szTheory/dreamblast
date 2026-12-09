# Phase 7: Native Scene Host — Pattern Map

**Mapped:** 2026-11-10
**Files analyzed:** 9 inferred implementation/test seams
**Analogs found:** 8 / 9 (partial behavioral analogs for native-only seams)

The phase inputs lock behavior and boundaries, but do not name every implementation file. The paths below are planner-facing seam suggestions. Keep the optional host project under `tools/macos/`; do not add host languages or frameworks to the portable root project.

## File Classification

| New/Modified File or seam | Role | Data Flow | Closest Analog | Match Quality |
|---|---|---|---|---|
| `tools/macos/CMakeLists.txt` | config | build/transform | `tests/consumer/CMakeLists.txt` | partial: installed target use; no Objective-C or Apple frameworks |
| `tools/macos/HostCoordinator.m` | controller | event-driven, request-response | `tests/consumer/main.c`; `src/dreamblast.c` ownership contract | partial: machine lifetime/API calls only; no event loop |
| `tools/macos/SceneView.m` | component | transform | `tests/test_scene_framebuffer.c` | partial: guest pixel oracle only; no AppKit drawing |
| `tools/macos/AudioOutput.m` | service | streaming | `tests/test_interactive_devices.c` | partial: guest PCM contract only; no Audio Queue |
| `tools/macos/PCMQueue.c` (and header if split) | utility | streaming | none | no SPSC/concurrent ring exists |
| `tests/host-consumer/CMakeLists.txt` | config | build/transform | `tests/consumer/CMakeLists.txt` | role-match: installed target and path checks |
| `tests/host-consumer/host_selftest.m` | test | event-driven, request-response, streaming | `tests/consumer/main.c`; `tests/test_scene_framebuffer.c`; `tests/test_interactive_devices.c` | partial: public API semantics, not native OS seams |
| `tools/check_host.py` (or a thin `scripts/check-host.sh` wrapper) | utility/driver | batch, file I/O | `tools/check.py`; `tests/test_package.py`; `scripts/check.sh` | role-match: bounded staged evidence and isolated package journey |
| `tests/test_host_check.py` if driver logic is split for unit testing | test | batch | `tests/test_harness.py` | role-match: reject false-green process/evidence records |

## Pattern Assignments

### `tools/macos/CMakeLists.txt` and `tests/host-consumer/CMakeLists.txt` (config, build/transform)

**Analogs:** `tests/consumer/CMakeLists.txt` and root `CMakeLists.txt`.

The root remains a C-only portable project and exports only `Dreamblast::Core` (`CMakeLists.txt:1-2,35-39`):

```cmake
project(Dreamblast VERSION 0.0.1 LANGUAGES C)
add_library(dreamblast_core STATIC src/dreamblast.c)
set_target_properties(dreamblast_core PROPERTIES EXPORT_NAME Core)
add_library(Dreamblast::Core ALIAS dreamblast_core)
```

The existing consumer demonstrates the installed-package contract (`tests/consumer/CMakeLists.txt:3-16,28-39`):

```cmake
find_package(Dreamblast CONFIG REQUIRED)
if(NOT Dreamblast_BUILD_ID STREQUAL Dreamblast_EXPECTED_BUILD_ID)
  message(FATAL_ERROR "Dreamblast package identity mismatch")
endif()
...
get_target_property(_dependencies Dreamblast::Core INTERFACE_LINK_LIBRARIES)
if(_dependencies)
  message(FATAL_ERROR "Unexpected installed link dependencies")
endif()
add_executable(consumer main.c)
target_link_libraries(consumer PRIVATE Dreamblast::Core)
```

Keep the host as a separate optional CMake project, find the imported package, and link Apple frameworks privately to the host target. The copied host consumer should verify imported include/archive locations under its selected relocated prefix and that `Dreamblast::Core` has no host-framework link dependencies. Do not add Objective-C, AppKit, CoreGraphics, AudioToolbox, or host targets to root `CMakeLists.txt` or the portable 12-suite gate.

### `tools/macos/HostCoordinator.m` (controller, event-driven/request-response)

**Behavioral analog:** `tests/consumer/main.c:21-32,50-78`; **ownership/threading contract:** `include/dreamblast/dreamblast.h:97-105`; **implementation ownership analog:** `src/dreamblast.c:282-319`.

The consumer uses one explicit machine owner, checks each API result, and destroys both instances at the end. `db_create` transfers sole ownership and `db_destroy` releases it; the public API also requires callers to serialize calls per instance. Use these for machine ownership and bounded calls, but keep the coordinator, responder routing, and AppKit lifecycle as new host code. The audio callback must never call the machine.

```c
db_machine *a=NULL,*b=NULL;
CHECK(db_create(DB_PROFILE_ID,&a)==DB_OK && db_create(DB_PROFILE_ID,&b)==DB_OK);
...
db_destroy(a); db_destroy(b); db_destroy(NULL);
```

`tests/consumer/main.c:73-79` also gives the exact runtime identity gate and a nonzero failure exit:

```c
if(strcmp(db_build_identity(),EXPECTED_BUILD_ID)!=0) {
    fputs("Dreamblast runtime identity mismatch\n",stderr); return 73;
}
```

Serialize all `db_*` calls on the coordinator thread. Submit copied neutral/pressed input, run only the selected instruction/sample budgets, and clear held input on focus loss/reset/close. Event tests must enter through `NSApplication`'s ordinary event queue; no existing code models AppKit responder dispatch.

### `tools/macos/SceneView.m` (component, transform)

**Behavioral oracle:** `tests/test_scene_framebuffer.c:667-742` and pixel helper at `:72-93`.

The guest test checks output metadata and expected RGB565 bytes independently of any host renderer, including repeated-copy stability. Retain its literal guest-derived expectations as the oracle for the production `drawRect:` path, then test that same view drawing into a bounded bitmap. It is not an implementation analog for `CGImage`, point scaling, orientation, letterboxing, focus, or accessibility; those are new AppKit behavior.

```c
CHECK(check_descriptor(&snapshot1, UINT32_C(0x40000), CASE_SOURCE_REVISION1, CASE_PAGE1_WORK));
CHECK(check_pixels(frame1, UINT32_C(0x40000), UINT16_C(0x5678),
    CASE_SENTINEL1_ROW, CASE_SENTINEL1_COLUMN, UINT16_C(0xa55a), diagnostic, sizeof(diagnostic)));
...
CHECK(db_copy_framebuffer(machine, repeated_frame, sizeof(repeated_frame),
    &repeated_snapshot) == DB_OK && same_framebuffer_metadata(&repeated_snapshot, &snapshot1) &&
    memcmp(repeated_frame, frame1, DB_FRAME_BYTES) == 0);
```

The new view should own an immutable copied frame/provider; invalid or absent frames clear the old image. `drawRect:` must not run guest work or read mutable machine state.

### `tools/macos/AudioOutput.m` and `tools/macos/PCMQueue.c` (service/utility, streaming)

**Behavioral analog:** `tests/test_interactive_devices.c:811-817`; **no implementation analog** for a lock-free SPSC queue or Audio Queue callbacks.

Existing scene coverage proves PCM bytes, format/rate/channels, sample range, and non-mutation of guest execution state:

```c
CHECK(db_advance_audio(machine, 204U, audio, sizeof(audio), &audio_meta) == DB_OK &&
    audio_meta.format == DB_AUDIO_FORMAT_PCM16_LE && audio_meta.sample_rate == 44100U &&
    audio_meta.channels == 2U && audio_meta.frames == 204U && audio_meta.bytes == sizeof(audio) &&
    audio_meta.start_sample == 4U && audio_meta.end_sample == 208U &&
    check_semantic_audio(audio, 204U, 4U, expectations->sample_amplitude, second_audio_active));
```

Use this as the independent guest PCM producer expectation. The fixed-capacity ring, atomic ordering/lock-free requirement, Audio Queue allocation/enqueue/callback, underrun silence, overflow drops, callback counters, and stop/dispose synchronization are novel native seams; there is no project ring/audio callback code to copy. Keep production machine calls serialized on the coordinator. Keep callback storage alive through synchronous queue disposal before resetting indices or destroying host state. Callback consumption proves buffer reuse only, not audible playback.

### `tests/host-consumer/host_selftest.m` (test, event-driven/request-response/streaming)

**Analogs:** installed lifecycle in `tests/consumer/main.c:21-78`; scene behavior in `tests/test_interactive_devices.c:746-817`; frame oracle in `tests/test_scene_framebuffer.c:667-742`.

Start from the copied standalone consumer: compile-time API revision assertion, public `Dreamblast::Core` link, and runtime `db_build_identity()` comparison. Replace the diagnostic-only journey with the exact admitted scene guest and literal input/frame/PCM expectations. The native self-test must independently exercise responder delivery, the production draw method, actual system queue callbacks, reset, and close. Existing core tests are not evidence that those AppKit/Audio Queue seams work.

### `tools/check_host.py` (or `scripts/check-host.sh`) and host-check tests (driver, batch/file I/O)

**Analogs:** `tools/check.py:25-38,43-68,73-80`; `tests/test_package.py:13-20,31-63,65-85`; `scripts/check.sh:1-4`.

The portable checker records named stages, applies wall timeouts, fails on command errors, validates the required inventory and fresh JUnit, and compares source/artifact hashes before and after execution. The shell entrypoint is only a strict, isolated Python handoff:

```sh
set -eu
root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
exec python3 -I "$root/tools/check.py" "$@"
```

`tests/test_package.py` clears Dreamblast/CMake prefix environment fallbacks, copies the consumer out of tree, disables package/root registries, explicitly selects `Dreamblast_DIR` and the expected prefix/build ID, relocates the install, hides the original, and retains exact stale-metadata and foreign-archive controls. Reuse that journey for a separate copied host consumer; require the foreign archive to link before checking the exact runtime identity error.

Give host stages distinct configure/build/runtime/identity/fixture/timeout/harness outcomes with bounded waits and fresh evidence. Keep this opt-in driver outside root `ctest`/`scripts/check.sh`; the standard portable check remains the existing twelve suites. If a shell alias is useful, make it a wrapper around one Python implementation, like `scripts/check.sh`.

`tools/measure.py:65-74` recursively hashes files in `tools/` and `tests/`, so new host sources and host tests enter verification-source fingerprints automatically. Root `CMakeLists.txt:82-89` separately binds the Core build ID to its explicit core source/configuration input list; preserve this distinction and record the host source/build/executable and fixture identities separately from the core ID.

If Python driver decisions need isolated regression tests, `tests/test_harness.py:31-43,59-85,87-100` is the test pattern: controlled child processes plus false-green inventory/JUnit/check-stage samples. Keep such tests about driver classification and evidence integrity; the actual macOS self-test must supply native seam evidence.

## Shared Patterns

### Installed package isolation and identity

**Sources:** `tests/test_package.py:13-16,31-40,53-85`; `tests/consumer/CMakeLists.txt:6-30`; `tests/consumer/main.c:73-79`.

Copy consumers to a fresh temporary source tree; point CMake directly to the relocated `Dreamblast_DIR`; disable CMake package/system registries and package-root fallback; confirm imported paths are contained under the expected prefix; compare package and runtime build IDs. Keep stale metadata and foreign archive checks exact and ensure the latter links before the runtime refusal.

### Bounded, fresh evidence

**Sources:** `tools/check.py:25-38,55-68`; `tools/verification.py:154-202`.

Use stage-specific timeouts and failure labels. Delete old JUnit before invoking CTest, then require all expected cases to be present, unique, executed, and passing. For host-only evidence use its own report and run identity; don't let missing, skipped, stale, or unavailable host evidence appear as a pass.

### Copied guest outputs and single-owner machine calls

**Sources:** `src/dreamblast.c:282-319,395-429`; `tests/test_scene_framebuffer.c:667-742`; `tests/test_interactive_devices.c:746-817`.

`db_copy_framebuffer` and `db_advance_audio` copy into caller storage. Preserve those copies before passing to asynchronous presentation. The public machine is one serialized owner; host callbacks consume only preproduced ring samples and immutable frame storage.

## No Analog Found

| File/seam | Reason |
|---|---|
| `tools/macos/HostCoordinator.m` AppKit route | No `NSApplication`, `NSWindow`, or `NSView` responder/event code exists in tracked source. |
| `tools/macos/SceneView.m` CoreGraphics renderer | Existing tests supply raw framebuffer bytes and independent expectations but no production UI drawing path. |
| `tools/macos/AudioOutput.m` and `PCMQueue.c` | No Audio Queue callback, dispatch callback queue, C11 atomic ring, or audio lifetime coordination exists. |

Use existing tests as semantic oracles and ownership examples; treat the native seams as new code governed by `07-CONTEXT.md` and `07-UI-SPEC.md`.

## Metadata

**Analog search scope:** tracked root CMake, `cmake/`, `src/`, `include/`, `tests/`, `tools/`, and `scripts/`; no AppKit/Audio Queue/atomic ring match found.
**Pattern extraction date:** 2026-11-10
