---
phase: 19-float-state-and-tracer
plan: "05"
subsystem: sh4-fpu-regression
tags: [sh4, fpu, pins, regression, integer-lane]
requires: ["19-03"]
provides:
  - row, word and include pins restored from float_pins.json predictions
  - float-tracer serial capture group
  - integer vector judge coverage that excludes float words, output hash unchanged
  - 19-REGRESSION.md with the dated tracer section
affects: [19-06, 19-07]
key-files:
  modified:
    - tests/test_system_probe.c
    - tests/serial_capture.c
    - tests/test_throughput.py
    - tests/test_scene_qualification.py
    - tools/vectors.py
    - tests/test_vectors.py
  created:
    - .planning/phases/19-float-state-and-tracer/19-REGRESSION.md
key-decisions:
  - "Float words are excluded in the integer judge by one helper (top nibble F plus the eight transfer words); FORMS and the integer manifest and ledger are untouched"
requirements-completed: [FPU-04]
duration: 40 min
completed: 2026-12-05
status: complete
commits: 4
plan_head_before: 878b4d26aa7400cdb3d2bc9320770d63a7e829f5
plan_head_after: 4ca7a50fc3b1b39d4f6561b0520dc7665040f928
actuals:
  tokens: 8000
  tasks: 3
  commits: 4
---

# Phase 19 Plan 05: Tracer pin repair and regression sweep Summary

Pins moved by the four tracer rows were restored from the pre-written predictions (158 rows, 30802 scene, 54168 program, 14865 diagnostic words), float words were kept out of the integer judge's coverage with its output hash unchanged, and the full 53-suite check is green with a dated record.

## Tasks

| Task | Commit | What |
|---|---|---|
| 1 | 2bbb822 | pins in test_system_probe.c and serial_capture.c, new float-tracer group (784 words in scene and program, none in diagnostic), throughput source list now three sources |
| 2 | d8c9b26 | integer_coverage in tools/vectors.py used by the integer judge; the coverage equality in test_vectors.py uses non-FPU rows |
| 3a | a7edd58 | scene_qualification inventory pin lists fpu_state (portable 39) |
| 3b | 4ca7a50 | 19-REGRESSION.md |

The three direct-include tests already carried the db_fpu.c include from plan 19-03 and link. The throughput suite is one of the two Phase 21 debt suites; only the literal source list changed (sorted order is required by the validator, and the baseline-change test also drops the db_fpu.c compile row).

## Verification (real runs)

- tracer-related ctest set (system_state_probe, timer_state_probe, audio_counter_boundary, serial_capture, fpu_state, float_pins): 6 of 6 passed.
- Mutation lanes: 3 of 3 passed.
- Integer judge: `PASS: integer_vectors files=151 admitted=57897 excluded=17603 unjudged=1 controls=3/3 rejected`; output SHA-256 equals build-vectors/integer-judge.sha256.
- `tests/test_vectors.py`: `PASS: vector_contract controls=77/77 rejected`.
- `scripts/check.sh`: 53 of 53 passed, 47 s, fresh evidence validated. No retained record was stale and none was refreshed.
- `test_evidence_contract.py --group public`: passed. `git status --porcelain -- src include`: empty. Manifest and ledger: byte-identical.

## Verdict

REGRESSION CHECK tracer: PASSED

## Deviations from Plan

**1. [Rule 3 - Blocking] scene_qualification_contract inventory pin**
- **Found during:** Task 3 first full check (one red suite)
- **Issue:** tests/test_scene_qualification.py pinned the required-suite sets without fpu_state (added in plan 19-03).
- **Fix:** added fpu_state to the expected and portable sets, portable count 38 to 39.
- **Files modified:** tests/test_scene_qualification.py (not in the plan's file list)
- **Commit:** a7edd58

The other 19-03 red suites (harness_contract, measurement_contract, serial_mutation_lane, vector_contract, integer_vectors) were green once the plan's repairs and a rebuild were in place; no further edits were needed.

## Known Stubs

None.

## Self-Check: PASSED

Commits 2bbb822, d8c9b26, a7edd58, 4ca7a50 exist; 19-REGRESSION.md exists.
