---
phase: 08-scene-qualification-and-closeout
plan: "01"
subsystem: testing
tags: [AppKit, AudioQueue, CTest, scene-qualification, artifact-evidence]
requires:
  - phase: 07-native-scene-host
    provides: Installed scene consumer and the real AppKit/Audio Queue host seam.
provides:
  - Exact-artifact fixed replay and native scene qualification record.
  - Native work, PCM, snapshot, callback, timing and peak-RSS observations with stated lifetimes.
  - Three real child controls that reach the pressed guest oracle and fail for named semantic reasons.
  - Recurring GUI-free host-driver and scene-record suites in the canonical required inventory.
affects: [08-02, verification, CI]
actuals:
  tokens: 25016.75
  tasks: 3
  commits: 6
plan_head_before: bcd95a0a911d8aec39ea29557db2c4b879e73af0
plan_head_after: 774a5754120ec1b6d420371b31b8d1fd34328808
tech-stack:
  added: []
  patterns:
    - Atomic scene records bind the exact passing canonical check, raw outputs, native report and application bundle.
    - Native callback counters are read from their process-lifetime atomics and reported separately from producer and zero-fill totals.
key-files:
  created:
    - .planning/phases/08-scene-qualification-and-closeout/08-EVIDENCE.md
    - .planning/phases/08-scene-qualification-and-closeout/08-01-T2-RED.json
    - .planning/phases/08-scene-qualification-and-closeout/08-01-T3-RED.json
    - tests/test_scene_qualification.py
  modified:
    - tools/check_host.py
    - tools/check.py
    - tools/measure.py
    - tools/verification.py
    - tests/host-consumer/scene_contract.c
    - tools/macos/SceneHost.h
    - tools/macos/SceneHost.m
    - tools/macos/host_selftest.m
    - tests/test_host_check.py
    - CMakeLists.txt
    - tests/required-suites.json
key-decisions:
  - "Keep scene evidence inside the existing host-check run directory and reuse the canonical check and package journey."
  - "Use CLOCK_MONOTONIC only within the native process; use wall-clock boundaries when ordering separate processes."
  - "Keep native counter lifetimes explicit and reject callback-copied frames that exceed producer output."
patterns-established:
  - "One recursive verification-source manifest is shared by canonical, measurement and qualification evidence."
  - "GUI-free parser and host-driver guards run as required CTest suites with bounded timeouts."
requirements-completed: [VERIFY-03, CI-02, MEASURE-02]
coverage:
  - id: D1
    description: "An artifact-bound public-API replay and real native host run record guest output, AppKit/audio observations and three independent semantic negatives."
    requirement: VERIFY-03
    verification:
      - kind: e2e
        ref: "08-EVIDENCE.md: native scene qualification"
        status: pass
      - kind: unit
        ref: "tests/test_scene_qualification.py"
        status: pass
    human_judgment: false
  - id: D2
    description: "The canonical gate preserves twelve existing suites and requires both GUI-free evidence guard suites."
    requirement: CI-02
    verification:
      - kind: integration
        ref: "sh scripts/check.sh"
        status: pass
      - kind: unit
        ref: "tests/test_host_check.py"
        status: pass
    human_judgment: false
  - id: D3
    description: "The native record reports requested/completed work, produced PCM, copied callback frames, snapshots, native timing and peak RSS independently."
    requirement: MEASURE-02
    verification:
      - kind: e2e
        ref: "08-EVIDENCE.md: native scene qualification"
        status: pass
    human_judgment: false
duration: 51min
completed: 2026-11-10
status: complete
---

# Phase 8 Plan 01: Scene Qualification Record Summary

**The native qualification record binds a fixed guest replay to real AppKit/audio execution, measures process-lifetime host activity, and proves three distinct scene regressions through the guest oracle.**

## Performance

- **Duration:** 51 minutes
- **Started:** 2026-11-10T18:42:54Z
- **Completed:** 2026-11-10
- **Tasks:** 3
- **Files modified:** 15

## Accomplishments

- The existing check and package driver now writes a strict scene record with exact raw RGB565/PCM artifacts, canonical check/JUnit identities, source manifests and native app identity.
- The real native app reports work, PCM production, successful snapshots, actual callback ring copies, zero-fill, reset count, monotonic duration and `getrusage` peak RSS. Input suppression, blank pixels and missing frames each reach the unchanged pressed-pixel oracle and report their own expected reason.
- The canonical inventory preserves its original twelve suites and runs host-driver and scene-record guards as isolated Python tests. The final canonical check discovered and passed all fourteen suites.

## Task Commits

1. **Task 1: Exact artifact scene qualification record** — `8bd6714` (RED), `89480d6` (implementation)
2. **Task 2: Native telemetry and semantic negative children** — `64961b3` (RED), `4c89eb6` (implementation)
3. **Task 3: Required portable refusal guards** — `328a63d` (RED), `774a575` (implementation)

The final plan metadata commit is recorded in the executor completion output.

## Files Created/Modified

- `tools/check_host.py` — exact scene record, canonical artifact binding, bounded child execution and strict validation.
- `tools/check.py`, `tools/measure.py`, `tools/verification.py` — shared check boundaries and recursive source inventory.
- `tests/host-consumer/scene_contract.c` — writes the actual fixed replay metadata and caller-owned raw outputs.
- `tools/macos/SceneHost.h`, `tools/macos/SceneHost.m`, `tools/macos/host_selftest.m` — native telemetry and failing-only semantic controls.
- `tests/test_scene_qualification.py`, `tests/test_host_check.py` — GUI-free artifact refusal, inventory and owned-child cleanup guards.
- `CMakeLists.txt`, `tests/required-suites.json` — both portable contracts are required in canonical checks with 45-second timeouts.
- `08-EVIDENCE.md` — detailed run IDs, artifact digests, measurements and suite results.

## Decisions Made

- The qualification record remains in the existing `host-check/runs` output and is emitted only after the real positive and negative native children pass their independent checks.
- Native monotonic values are compared only within the app process; wall-clock timestamps order the separate canonical-check and native processes.
- Audio callback ring copies, zero-fill and producer output remain separate counters with explicit reset lifetime.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] Avoided comparing monotonic origins across processes**
- **Found during:** Task 1
- **Issue:** The canonical checker and native app use separate monotonic clock origins, so their values cannot establish cross-process ordering.
- **Fix:** Retained monotonic start/end for the native interval and used wall-clock boundaries to order the separate processes.
- **Files modified:** `tools/check_host.py`, `tools/check.py`, `tools/macos/host_selftest.m`
- **Verification:** Fresh full native aggregate passed.
- **Committed in:** `89480d6`

**2. [Rule 1 - Bug] Stopped double-counting cumulative Audio Queue atomics**
- **Found during:** Task 2
- **Issue:** Adding callback counters at every queue disposal counted the same process-lifetime atomics repeatedly.
- **Fix:** Read the cumulative audio-state counters directly and require ring-copied frames not to exceed producer output.
- **Files modified:** `tools/macos/SceneHost.m`, `tools/check_host.py`, `tests/test_scene_qualification.py`
- **Verification:** Focused guards passed and the real native aggregate recorded 14,872 copied frames against 23,791 produced frames.
- **Committed in:** `4c89eb6`

**3. [Rule 3 - Blocking issue] Updated host-driver tests to current evidence validation**
- **Found during:** Task 3
- **Issue:** The previously unregistered suite referenced a removed Debug reuse helper and asserted an obsolete diagnostic; the new descendant cleanup test also relied on a process listing command denied in this environment.
- **Fix:** Test the current canonical check validator and owned child process image directly.
- **Files modified:** `tests/test_host_check.py`
- **Verification:** Host-driver suite passed 13/13; canonical suite passed 14/14.
- **Committed in:** `328a63d`

**Total deviations:** 3 auto-fixed. All were needed to make the planned evidence accurate and the required portable suites executable.

## Issues Encountered

- The first telemetry pass exposed duplicated callback totals; correcting the lifetime accounting restored the invariant between produced PCM and ring-copied frames.
- Task 3 surfaced outdated assertions in the host-driver suite. The test suite now exercises the current check/JUnit evidence path.

## User Setup Required

None.

## Next Phase Readiness

Plan 01 is complete. Plan 02 remains unstarted and owns the separate window-capture, native-CI and final closeout evidence. No user action is needed for this plan.

---
*Phase: 08-scene-qualification-and-closeout*
*Completed: 2026-11-10*

## Self-Check: PASSED
