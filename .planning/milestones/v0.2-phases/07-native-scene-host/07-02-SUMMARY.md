---
phase: 07-native-scene-host
plan: 02
subsystem: package-and-native-host
tags: [C17, CMake, AppKit, AudioQueue, relocation, sanitizers]
requires:
  - phase: 07-native-scene-host/07-01
    provides: revision-5 AppKit scene host with guest input, production rendering, and queued audio
provides:
  - Independent installed and relocated revision-5 scene consumer with exact stale/foreign and wrong-oracle controls
  - Fresh bounded native evidence bound to source, package archive, guest, app bundle, PID, executable, and run ID
  - Local macOS app and opt-in package-check instructions with evidence limits
affects: [native-host, package-verification, portable-checks]
actuals:
  tokens: 35109
  tasks: 3
  commits: 1
tech-stack:
  added: []
  patterns: [LaunchServices startup handshake, exact artifact manifests, bounded subprocess collection, fail-closed sanitizer reuse]
key-files:
  created:
    - tests/host-consumer/CMakeLists.txt
    - tests/host-consumer/scene_contract.c
    - tests/test_host_check.py
    - .planning/phases/07-native-scene-host/07-EVIDENCE.md
  modified:
    - tools/check_host.py
    - tools/macos/SceneHost.m
    - tools/macos/host_selftest.m
    - README.md
    - docs/verification.md
key-decisions:
  - "Require real same-app key-window loss and recovery counts in the native report; production quiet-smoke focus availability remains separate."
  - "Reuse an instrumented Debug core only from exact current cache/artifact identities or a fresh matching canonical check report; otherwise refuse to reconfigure it."
requirements-completed: [PKG-02, HOST-01, HOST-02]
coverage:
  - id: D1
    description: Independent installed and relocated scene consumer with exact package/runtime identity and semantic negative controls
    requirement: PKG-02
    verification:
      - kind: integration
        ref: ".planning/phases/07-native-scene-host/07-EVIDENCE.md#final-release-package-run"
        status: pass
    human_judgment: false
  - id: D2
    description: Native host focus, responder, production view drawing, guest PCM callback, reset, and synchronous cleanup evidence
    requirement: HOST-01
    verification:
      - kind: e2e
        ref: ".planning/phases/07-native-scene-host/07-EVIDENCE.md#final-release-package-run"
        status: pass
    human_judgment: false
  - id: D3
    description: Bundled default and exact fixture override launches plus reproducible local developer instructions
    requirement: HOST-02
    verification:
      - kind: integration
        ref: ".planning/phases/07-native-scene-host/07-EVIDENCE.md#final-release-package-run"
        status: pass
    human_judgment: false
metrics:
  duration: not-recorded
  completed: 2026-11-10
  commits: 1
  plan_head_before: bcbdd0945cac2ca6105fa232308750850f3a096a
  plan_head_after: f34c66cf4ef026d69d591e126e4706178d83eb7e
  status: complete
---

# Phase 7 Plan 02: Relocated SDK host qualification Summary

**Independent relocated scene consumers, strict native evidence, and a bounded AppKit host journey with real focus transitions**

## Performance

- **Duration:** not separately tracked after the plan resumed
- **Completed:** 2026-11-10
- **Tasks:** 3
- **Files modified or created:** 10

## Accomplishments

- Added an independent installed-package C consumer for pinned neutral/pressed framebuffer output, silent and loop PCM, copied ownership, identity and reset.
- Extended the opt-in driver with relocated-only consumers, exact stale metadata and linkable foreign archive controls, wrong-pixel/PCM semantic controls, strict fresh reports and attributable process cleanup.
- Launched the native self-test with LaunchServices and an atomic pre-AppKit handshake. The final run observed a visible, active key window, two become-key notifications and one resign-key notification while exercising the ordinary responder, production AppKit view cache, real Audio Queue callback, both reset paths and synchronous disposal.
- Kept the raw/helper pixel oracles independent and fixed the real AppKit flipped-view CTM boundary; cached neutral and pressed images now put the guest tile at its intended top-origin location.
- Automated default-fixture production launch without a fixture override, exact fixture override, and invalid-fixture rejection.
- Passed the existing twelve-suite Release and Debug ASan/UBSan profiles, the focused ten-test driver suite, the final Release native package journey and one native journey against the existing instrumented Debug SDK.
- Documented app build/run steps, input map, host pacing and buffer limits, exact evidence boundaries, rights and retained reports.

## Task Commits

- **Tasks 1–2: Installed/relocated consumer and strict native evidence** — `f34c66c` (`feat`); these tasks share the package driver and native report boundary.
- **Task 3: Developer docs and retained evidence** — included in the plan artifact commit after this summary was written.

## Files Created/Modified

- `tests/host-consumer/CMakeLists.txt` and `scene_contract.c` — standalone public API consumer and independent scene expectations.
- `tools/check_host.py` — bounded package journey, identities, exact controls, process cleanup and strict report validation.
- `tests/test_host_check.py` — report anti-false-green, process-bound and safe Debug reuse checks.
- `tools/macos/SceneHost.m` and `host_selftest.m` — bounded production launch options, early handshake and native host evidence.
- `README.md` and `docs/verification.md` — local build, launch, verification and limitation guidance.
- `07-EVIDENCE.md` — exact Release/Debug identities, timing and retained observation results.

## Decisions Made

- The complete host self-test runs as a fresh LaunchServices app instance so key-window transitions are real and attributable. Production quiet-smoke active/key availability is reported separately.
- Debug sanitizer core reuse requires matching current source, cache, target, archive and canonical suite evidence. An unproved cache is never reconfigured by the native driver.
- AppKit bitmap-cache evidence and callback buffer consumption remain distinct from actual-window capture and audible device output.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] Resolve a bare cached compiler through `PATH`**
- **Found during:** Task 2 (native Debug check)
- **Issue:** The cached name `clang` was resolved relative to the repository, so the host driver tried to execute a nonexistent project-local path before launching the native app.
- **Fix:** Resolve relative compiler names with `shutil.which`; add a regression test for the lookup.
- **Files modified:** `tools/check_host.py`, `tests/test_host_check.py`
- **Verification:** Focused driver suite and current Debug native package run passed.
- **Committed in:** `f34c66c`

**2. [Rule 1 - Bug] Bind Reset and focus checks to actual native report fields**
- **Found during:** Task 2 (strict report validation)
- **Issue:** The report validator expected a `reset_button` diagnostic the self-test did not emit, and it did not require the actual key-window loss/recovery counters.
- **Fix:** Require two reported reset transactions and real resign/become-key counts; exercise missing counters in focused tests.
- **Files modified:** `tools/check_host.py`, `tests/test_host_check.py`
- **Verification:** Focused driver suite and final LaunchServices package reports passed.
- **Committed in:** `f34c66c`

**3. [Rule 3 - Blocking issue] Refuse unproved Debug cache reconfiguration**
- **Found during:** Task 2 (instrumented native lane)
- **Issue:** A missing reuse fingerprint could trigger a CMake configure command that supplied `Debug` but omitted the existing sanitizer option.
- **Fix:** Import reuse state only when a fresh passing canonical Debug report exactly matches the current source manifest, archive, build ID, required suite inventory, compiler and sanitizer setting. Otherwise stop before reconfiguration.
- **Files modified:** `tools/check_host.py`, `tests/test_host_check.py`
- **Verification:** Tests cover matching evidence import, stale source refusal and unchanged cache refusal; the Debug native journey passed with the existing instrumentation.
- **Committed in:** `f34c66c`

**Total deviations:** 3 auto-fixed issues. No dependency or broad framework was added.

## Issues Encountered

The first Debug native attempt stopped before launching a child because of the compiler-path bug above. After the fix and fresh canonical profiles, the native Debug run completed with AddressSanitizer and UndefinedBehaviorSanitizer compile and link flags in both copied host builds.

## User Setup Required

None.

## Next Phase Readiness

The package, app and host evidence is ready for the parent-owned independent review, UI/security audit and verifier fingerprint refresh. The production quiet-smoke windows were visible and invoked real callbacks, but their final active/key values were zero; the native self-test independently proved actual focus loss and recovery. The AppKit cache is not a window screenshot, callback consumption is not audibility, and fixture redistribution rights remain unresolved.

## Execution evidence

See [07-EVIDENCE.md](07-EVIDENCE.md) for the exact reports, artifact hashes, sanitizer flags, commands, stage durations and observation limits.

## Self-Check: PASSED

- `07-02-SUMMARY.md` and `07-EVIDENCE.md` exist in the phase directory.
- Implementation commit `f34c66c` exists on the current agent branch.
- Final Release and instrumented Debug reports each contain all eighteen executed observations (including the later FIFO control) and pass strict validation.
