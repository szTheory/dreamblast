---
phase: 16-first-outside-program
plan: "11"
subsystem: verification
tags: [public-sdk, installed-relocation, outside-program, transmit-capture, verification]
requires:
  - phase: 16-first-outside-program
    provides: program profile, captured greeting, pinned literals, and toolchain-qualified image
provides:
  - Dedicated installed and relocated SDK consumer for the outside program
  - Five named consumer refusals and an eight-line control ledger extension
  - Public program-profile description and Phase 16 closing measurements
affects: [phase-16-verification, PROG-01, PROG-02, PROG-03, PROG-04]
actuals:
  tokens: 12243
  tasks: 2
  commits: 2
plan_head_before: d60ccd968ddb6f62ef77bf7c35212beea6e515fd
plan_head_after: 788425c359b3e36275b6b685d8cd626820e1b252
tech-stack:
  added: []
  patterns:
    - Installed and relocated public SDK consumers receive runtime paths and literal-derived expectations as arguments
    - Required CTest output is pinned by exact lines and a chained SHA-256 ledger pin
key-files:
  created:
    - tests/consumer/outside.c
    - tests/test_outside_consumers.py
    - .planning/phases/16-first-outside-program/16-LINE-RECORD.md
  modified:
    - tests/consumer/CMakeLists.txt
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - tests/required-controls.json
    - tools/verification.py
    - README.md
    - docs/verification.md
key-decisions:
  - "Keep the new consumer in its own full-tier suite, separate from installed_consumer, and pass the image path and expected values at runtime."
  - "The public snapshot has no PR field; the consumer checks the literal PR through the final PC and DB_STOP_PROGRAM_RETURN result."
patterns-established:
  - "A relocated-package run hides the original install prefix while configuring, building and executing the consumer."
  - "Each control must fail with its own reason before the driver emits its pinned control line."
requirements-completed: [PROG-01, PROG-02, PROG-03, PROG-04]
coverage:
  - id: D1
    description: Installed and relocated SDK consumers receive the pinned greeting across split budgets, reset and interleaved instances.
    requirement: PROG-02
    verification:
      - kind: integration
        ref: "ctest --test-dir build-p16 -R '^(installed_consumer|outside_program_consumers)$' --output-on-failure"
        status: pass
      - kind: integration
        ref: "DREAMBLAST_BUILD_DIR=build-p16 sh scripts/check.sh"
        status: pass
    human_judgment: false
  - id: D2
    description: The program profile's declarations, accept table, rights basis, unsupported areas and consumer commands are documented.
    requirement: PROG-03
    verification:
      - kind: unit
        ref: "evidence_contract public text scan in the portable, Release and sanitizer checks"
        status: pass
    human_judgment: false
  - id: D3
    description: The outside image and consumer controls are required evidence, and downloaded or built outputs remain untracked.
    requirement: PROG-01
    verification:
      - kind: integration
        ref: "outside_program_admission and outside_program_consumers in the Release full check"
        status: pass
      - kind: other
        ref: "git ls-files -- build-outside-program build-vectors build-p16 build-p16-san build-p16-portable"
        status: pass
    human_judgment: false
  - id: D4
    description: The phase's register boundaries, old-profile refusals, judged instruction set and Core line limits are recorded.
    requirement: PROG-04
    verification:
      - kind: integration
        ref: "serial_capture, serial_mutation_lane and integer_vectors in the Release and sanitizer full checks"
        status: pass
      - kind: other
        ref: ".planning/phases/16-first-outside-program/16-LINE-RECORD.md"
        status: pass
    human_judgment: false
metrics:
  duration: 26min
  completed: 2026-12-03
  status: complete
---

# Phase 16 Plan 11: Installed and Relocated Consumer Summary

**Installed and relocated public-header consumers receive the pinned greeting across all split budgets, reset replay and interleaved instances, with the output contract and limits recorded.**

## Performance

- **Duration:** 26 minutes
- **Started:** 2026-12-03T17:16:11Z
- **Completed:** 2026-12-03T17:41:58Z
- **Tasks:** 2
- **Files modified:** 11

## Accomplishments

- Added a C17 consumer that uses only the public SDK, reads the image by runtime path and receives literal-derived expectations from the test driver.
- Added installed and relocated package journeys, all 327 budget splits, reset replay, two interleaved instances and five distinct named refusal controls.
- Registered the suite in the full tier, added eight exact control-ledger lines and pinned the 232-entry ledger.
- Documented the program profile, register accept set, project declarations, rights basis, limits, reproduction commands and stale native-host evidence.
- Recorded Core-line, vector, suite and control-ledger totals with roadmap criterion-to-suite mapping.

## Task Commits

1. **Task 1: Installed and relocated consumers and suite registration** — `f9bb5da` (`feat`)
2. **Task 2: Public text, closing record and closing checks** — `788425c` (`docs`)

The GSD metadata commit records this summary and the final closeout state.

## Files Created/Modified

- `tests/consumer/outside.c` — Runtime-path public-header consumer with strict bounded image reads, literal-driven register/output checks and replay scenarios.
- `tests/test_outside_consumers.py` — Installed/relocated package driver and five named controls.
- `tests/consumer/CMakeLists.txt`, `CMakeLists.txt` — Strict C17 build target and full-tier test registration.
- `tests/required-suites.json`, `tests/test_scene_qualification.py` — 50-suite inventory with 36 portable and 14 local-toolchain suites.
- `tests/required-controls.json`, `tools/verification.py` — Eight consumer journey/control lines and the ninth Phase 16 pin.
- `README.md`, `docs/verification.md` — Program-profile contract and evidence limits.
- `.planning/phases/16-first-outside-program/16-LINE-RECORD.md` — Closing Core, vector, suite and ledger measurements.

## Decisions Made

- The consumer takes the fetched image path and all tested expectations at runtime; it contains no greeting bytes or retired-count expectation.
- PR is not directly exposed by the public snapshot, so the consumer checks the literal PR against the final PC and return-stop result.
- The author’s public-domain statement is recorded as the rights basis; the documentation leaves its legal effect unknown and commits no fetched or assembled image.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] Reset the consumer before the split-sweep baseline.**
- **Found during:** Task 1 (installed and relocated consumer)
- **Issue:** The first targeted run found that the split sweep attempted a second full-budget run after the baseline machine had already stopped at the program-return sentinel.
- **Fix:** Reset the machine before establishing the sweep baseline; each split also starts from reset state.
- **Files modified:** `tests/consumer/outside.c`
- **Verification:** Targeted installed/relocated suites and both full checks passed.
- **Committed in:** `f9bb5da`

### Verification Adjustment

The plan's literal clean-worktree predicate could not pass because the shared
checkout had the user's `.planning/config.json` edit and the resume workflow's
`.planning/STATE.md` continuity edit before execution. Both were preserved.
After removing the temporary commit ledger, the only remaining worktree changes
are those two files; no plan-owned implementation or build output remains
uncommitted. The config change was not staged, committed or reverted.

The required admission suite reports `rebuilt=1`: it assembles into a temporary
directory and compares the output with the retained image. That temporary
output is removed by the suite; the retained guest artifact was not replaced.
No toolchain bootstrap or native-host lane ran.

**Total deviations:** 1 auto-fixed bug and 1 closeout verification adjustment.
**Impact on plan:** Consumer behavior and required checks passed. The clean-tree
predicate was adjusted to preserve the two known shared-checkout edits.

## Verification

- Targeted: `installed_consumer` and `outside_program_consumers` passed; all eight required lines appeared exactly once.
- Missing-image control: the program directory was temporarily hidden; the suite failed with `missing-image`, then the directory was restored.
- Portable: 36 suites passed with fresh executed evidence.
- Release full: 50 suites passed with fresh executed evidence.
- Sanitizer full: 50 suites passed with no sanitizer report and fresh executed evidence.
- Vector lane: 63 files; 21,041 admitted, 10,459 excluded, zero unjudged; 3/3 controls rejected. Existing corpus was kept (`fetched=0`).
- Tracked build scan: no files under `build-outside-program`, `build-vectors`, `build-p16`, `build-p16-san` or `build-p16-portable` are tracked.

## Issues Encountered

The sandbox initially refused Git index writes because `.git` is read-only in
the workspace permission profile. A sanctioned escalation was approved for
the two scoped task commits; only declared plan files were staged.

## User Setup Required

None.

## Next Phase Readiness

Phase 16 Plan 11 is complete and ready for the orchestrator's phase verification.
No user action is needed for this plan closeout.

---
*Phase: 16-first-outside-program*
*Completed: 2026-12-03*

## Self-Check: PASSED

The consumer, driver, line record and summary exist. Task commits `f9bb5da` and
`788425c` are ancestors of the current plan branch.
