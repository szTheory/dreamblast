---
phase: 05-guest-framebuffer-journey
plan: "01"
subsystem: emulation
tags: [C17, SH-4, PVR, RGB565, framebuffer, CTest, API-revision-4]

# Dependency graph
requires:
  - phase: 04-diagnostic-foundation
    provides: Experimental native C API, copied image ownership, bounded retired-instruction execution, and diagnostic regression suites
provides:
  - Separate direct-load scene profile with bounded main RAM, VRAM, image storage, and the selected PVR framebuffer registers
  - Original SH-4 guest execution through caller-owned RGB565 framebuffer snapshots
  - Revision-4 policy across the diagnostic runner, measurement validator, and installed diagnostic consumer
affects: [05-02, interactive-guest, verification, installed-consumer]

# Actuals, measured from the realized diff using chars/4 and the plan ledger
actuals:
  tokens: 21419
  tasks: 3
  commits: 4
commits: 4
plan_head_before: cf99aebb2063732ffb4820ae40b6f26a400eace2
plan_head_after: 4ac578ce5c463d9f346e3bdd627216ba6408d854

# Tech tracking
tech-stack:
  added: []
  patterns:
    - Scene-only large allocations with the diagnostic's existing inline storage retained
    - Guest writes to raw P2 VRAM and selected PVR registers, followed by bounded caller-owned snapshot copies
    - Explicit source-write revision and retired-work metadata without a display clock claim

key-files:
  created: [tests/test_scene_framebuffer.c]
  modified:
    - include/dreamblast/dreamblast.h
    - src/dreamblast.c
    - CMakeLists.txt
    - tools/verification.py
    - tools/measure.py
    - tests/test_harness.py
    - tests/consumer/main.c
    - tests/test_measure.py
    - tests/required-suites.json

key-decisions:
  - "Keep the 256-byte diagnostic profile and add a distinct 16 MiB RAM / 8 MiB raw VRAM scene profile with a 64 KiB image cap."
  - "Expose only the source-checked 320x240 RGB565 register tuple through a raw snapshot copy; snapshots report state and work, not VBlank or timed frames."
  - "Move local task commits from protected main to agent-framebuffer_execute to satisfy the executor's mandatory protected-branch guard; project branching configuration was not changed."

requirements-completed: [PROFILE-02, CPU-04, VIDEO-01, API-03]

# Coverage metadata
coverage:
  - id: D1
    description: "The separate scene profile has bounded RAM, VRAM, image storage, and documented initial CPU state while the original diagnostic remains valid."
    requirement: PROFILE-02
    verification:
      - kind: integration
        ref: "scene_framebuffer CTest: profile, load, map, reset, and diagnostic opcode controls"
        status: pass
    human_judgment: false
  - id: D2
    description: "The original guest executes PC-relative literal loads, DT, BF, and budget-split control flow through the public API."
    requirement: CPU-04
    verification:
      - kind: integration
        ref: "scene_framebuffer CTest: independent PC-literal, DT, BF, fault, and continuation cases"
        status: pass
    human_judgment: false
  - id: D3
    description: "Guest stores fill two VRAM pages; guest PVR writes select each page and independent full-frame RGB565 expectations detect a one-pixel guest mutation."
    requirement: VIDEO-01
    verification:
      - kind: e2e
        ref: "scene_framebuffer CTest and --wrong-expectation pixel-mismatch control"
        status: pass
    human_judgment: false
  - id: D4
    description: "Snapshots copy into bounded caller storage and preserve output and machine state on disabled, unsupported, range, pointer, and capacity refusals."
    requirement: API-03
    verification:
      - kind: integration
        ref: "scene_framebuffer CTest: descriptor, revision, retired-work, refusal, reset, and ownership checks"
        status: pass
    human_judgment: false

duration: 35min
completed: 2026-11-10
status: complete
---

# Phase 5 Plan 1: Guest Framebuffer Journey Summary

**A separate scene profile now runs an original two-page guest and returns bounded, independently checked RGB565 snapshots through API revision 4.**

## Performance

- **Duration:** 35 minutes (rounded)
- **Started:** 2026-11-10T04:32:50Z
- **Completed:** 2026-11-10T05:08:03Z
- **Tasks:** 3
- **Files modified:** 10

## Accomplishments

- Added a scene-only 16 MiB P1 RAM, 8 MiB raw P2 VRAM, and copied 64 KiB maximum image while retaining the diagnostic profile's 256-byte memory path.
- Added the sourced scene subset of `MOV.L @(disp,PC)`, `DT`, and non-delayed `BF`, inspectable T state, little-endian RAM/VRAM accesses, and four selected PVR registers.
- Added caller-owned 320x240 RGB565 snapshot copies with strict mode/range/capacity checks, source-write revision, retired-work metadata, and refusal postconditions.
- Added an original word-listed guest that fills and selects two different VRAM pages, writes two sentinels, repeats equal-value VRAM/PVR stores, and includes an unrelated RAM write to check revision accounting.
- Updated diagnostic report consumers to revision 4 and made the scene test a required suite in the canonical inventory.

## Execution Evidence

- **RED:** The first runnable public-profile tracer compiled and failed because scene creation returned `DB_UNSUPPORTED`. After expanding the guest, the tracer executed both 614433 and 614436 retired-work boundaries, confirmed guest-written VRAM bytes, and failed both snapshot assertions while the copy API was still unsupported. Both fresh CTest JUnit reports passed `gsd_run check tdd-red-evidence` with `RED_EVIDENCE_OK`.
- **GREEN:** `scene_framebuffer` passed after snapshot implementation. It checked every pixel in both 153,600-byte snapshots against independent literal backgrounds/sentinels, page offsets, valid descriptor fields, source revisions 153608/153609, and retired work. A patched sentinel changed only its expected pixel. The `--wrong-expectation` control exited 1 with `pixel-mismatch offset=0x00000000 row=12 column=37 expected=0x7777 actual=0xbeef`.
- **Generated-binary path:** A 172-byte binary generated from the checked-in word table passed the optional `--fixture PATH` path and the same full-frame oracle.
- **Canonical check:** sh scripts/check.sh passed all 8 required suites, including scene, original diagnostic semantics, installed consumer, harness, and measurement. Fresh executed evidence was validated against the exact local artifacts.
- **Focused compatibility check:** `scene_framebuffer`, `api_contract`, `cpu_diagnostics`, and `cpu_provenance` passed together after a caught delayed-branch sign-extension regression was corrected.

## Task Commits

1. **Task 1 RED:** `dbff201` — `test(05-01): add scene framebuffer profile tracer`
2. **Task 1 GREEN:** `ba72389` — `feat(05-01): implement scene framebuffer guest path`
3. **Task 2:** `d7cea95` — `fix(05-01): align diagnostic consumers with API revision 4`
4. **Task 3:** `4ac578c` — `test(05-01): cover scene faults and reset boundaries`

The measured plan commit count is 4, from `cf99aebb2063732ffb4820ae40b6f26a400eace2` through `4ac578ce5c463d9f346e3bdd627216ba6408d854`. The later metadata commit is not included in that plan-task count.

## Files Created/Modified

- `include/dreamblast/dreamblast.h` — scene profile constants, profile map fields, T state, revision 4, and snapshot contract.
- `src/dreamblast.c` — scene allocation/lifecycle, RAM/VRAM/PVR bus, selected CPU operations, and bounded snapshot implementation.
- `CMakeLists.txt` — strict C17 scene test target and 20-second CTest timeout.
- `tests/test_scene_framebuffer.c` — original guest, independent pixel oracle, mutation and wrong-expectation controls, bounds, refusal, fault, reset, and isolation checks.
- `tools/verification.py`, `tools/measure.py`, `tests/test_harness.py`, `tests/test_measure.py`, and `tests/consumer/main.c` — consistent revision-4 policy and stale/boolean/foreign controls.
- `tests/required-suites.json` — scene framebuffer suite is required by future canonical checks.

## Decisions Made

- The scene profile remains separate from the diagnostic profile, with no aliases, firmware, full PVR timing, 3D, audio, input, or host presentation.
- The snapshot is an observation of guest VRAM selected by the supported register tuple. It does not represent VBlank, a hardware frame clock, or synchronized A/V.
- The selected register values are grounded in the checked KallistiOS driver source. They are implementation evidence, not manufacturer PVR documentation or hardware qualification.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] Corrected negative delayed-branch sign extension**
- **Found during:** Task 1 focused regression check
- **Issue:** The core rewrite sign-extended a negative 12-bit BRA displacement incorrectly, breaking an existing diagnostic CPU test.
- **Fix:** Sign-extend from the 12-bit displacement before applying the two-byte branch scale.
- **Files modified:** `src/dreamblast.c`
- **Verification:** `cpu_diagnostics` and the other focused suites passed; the canonical suite passed.
- **Committed in:** `ba72389`

**2. [Rule 2 - Missing critical verification] Required the new scene CTest in canonical inventory**
- **Found during:** Task 3
- **Issue:** CTest executed `scene_framebuffer`, but `tests/required-suites.json` did not require its continued presence in future canonical runs.
- **Fix:** Added `scene_framebuffer` to the required suite list.
- **Files modified:** `tests/required-suites.json`
- **Verification:** Canonical inventory listed and executed all 8 required suites.
- **Committed in:** `4ac578c`

**Total deviations:** 2 automatic fixes. Both close correctness or recurring verification gaps within the selected plan.

## Source Limitations and Next Plan

The scene profile and instruction subset are bounded diagnostic machinery. PVR mode behavior comes from guest software observations; no Dreamcast hardware run, manufacturer register specification, timing, VBlank, or full 3D behavior is claimed. Plan 05-02 still needs to admit the original fixture recipe, digests, independent provenance, and rights status. This plan does not complete Phase 5.

## User Setup Required

None.

## Next Phase Readiness

Plan 05-02 can consume the checked-in word list, public snapshot API, and required scene CTest. The phase remains open until that fixture/admission plan is complete.

## Self-Check: PASSED

`05-01-SUMMARY.md` exists. All four measured task commits are ancestors of the current plan branch, and the persisted ledger reports four plan commits.
