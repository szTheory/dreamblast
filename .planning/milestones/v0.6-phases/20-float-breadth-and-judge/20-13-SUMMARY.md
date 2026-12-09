---
phase: 20-float-breadth-and-judge
plan: "13"
subsystem: float-vector-lane-batch-c
tags: [sh4, fpu, fmac, vectors, ledger, closure, line-check]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-12 FMAC Core (REGRESSION CHECK c-core PASSED), frozen predictions and final census line
provides:
  - float lane judged for all 49 single-precision files, refused list empty, lane equal to the frozen final prediction
  - FMAC one-ulp reject control and two synthetic contract controls (empty refused list, FMAC moved)
  - closure table, LINE CHECK p20-c and PROJECTION p20-c, batch C regression record
affects: [20-14, 20-16]
tech-stack:
  added: []
  patterns: [ledger rebuilt only from frozen predictions and compared byte for byte, explicit synthetic control tuple]
key-files:
  created: []
  modified:
    - tests/vector_judge.c
    - tools/vectors.py
    - tools/verification.py
    - tests/fixtures/sh4/vector_float_ledger.json
    - tests/test_float_vectors.py
    - tests/required-controls.json
    - .planning/phases/20-float-breadth-and-judge/20-LANE-RESULT.md
    - .planning/phases/20-float-breadth-and-judge/20-LINE-RECORD.md
    - .planning/phases/20-float-breadth-and-judge/20-REGRESSION.md
key-decisions:
  - "The empty-refused-list control empties the refused list of the synthetic ledger and must be rejected for count_drift (a refused-by-design file missing from the manifest accounting); the positive proof that an empty list is accepted is the real-manifest composition (49, 0, 6, 11)"
  - "The FMAC nan-pattern record (index 336) is ledgered under its rule, never rewritten"
requirements-completed: [FPU-01, FVEC-02, FVEC-03]
duration: about 35 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: 696117a1b89c4c83b06dd1560a14fddacfae43bd
plan_head_after: 52b7c07bec77e5686daefde3f0d21d61aba2c1a7
actuals:
  tokens: 14000
  tasks: 3
  commits: 3
---

# Phase 20 Plan 13: Batch C judging and closure Summary

All 49 in-scope single-precision files are judged with agreement equal to the pre-written final prediction on the first run: `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`.

## What was done

- Task 1 (f232a56): landed-batch constant A+B+C, ledger regenerated from the frozen predictions (`judged=49 pending=0 refused=0`, byte-identical rebuild), `fmac_wrong_fr` harness control, `empty_refused_list` and `fmac_moved` contract controls (`controls=30`). The harness rule table was not touched. `run_judge` keeps the explicit synthetic two-form control tuple.
- Task 2 (ca82f3f): lane run equals the final census line and every one of the 49 FILE lines equals its per-file prediction; control ledger entries replaced (two) and added (three) exactly as listed, pin 414 (411 + 3), targeted ledger comparison printed `[]`, evidence and tier contracts pass; closure table and `BATCH C LANE VERDICT: PASSED` in 20-LANE-RESULT.md.
- Task 3 (ca82f3f, 52b7c07): `LINE CHECK p20-c: WITHIN total=2767 limit=3010`, `PROJECTION p20-c: WITHIN total=2807 limit=3050`, both validated live; batch C sweep recorded, `REGRESSION CHECK c: PASSED`. Full `scripts/check.sh`: 62 of 62 suites passed in 49 s.

## Closure

49 judged in the lane + 6 refused-form pins + 11 excluded double-precision = 66; refused by design is now 0 (`CLOSURE composition judged=49 refused_by_design=0 lane_files=49 refused_form_pins=6 excluded_double_precision=11 total=66`). Per-rule totals: fd-set 12047, reserved-rm 6173, dn-clear 3099, fpscr-write-refused 125, unaligned-data 1105, ftrc-disagree 6, nan-pattern 23; declared absences enable-bits, pr-set, sz-pr-set, nan-operand-or-result. The claim is agreement with an emulator-generated subset, never hardware accuracy.

## Deviations from Plan

None - plan executed exactly as written. Two small notes:

- The plan names the 11 double-precision files "by name"; the repository stores only their count and name pattern (`_pr1.json.bin` with a 1111 word pattern), not the listing, so the record states the pattern and count.
- The FMAC nan-pattern record index (336) was found by a read-only scan of the corpus file (the only record with a recorded non-canonical NaN destination and FD clear); it agrees with the predicted count of 1.

## Requirements state

FPU-01, FPU-03, FPU-05, FVEC-02 and FVEC-03 were already marked complete in REQUIREMENTS.md since plan 20-03, before the Core executed FMAC or the lane judged them (premature at that time). With this plan FPU-01 (all forms executed) and FVEC-02 (all 49 files judged) are now truly satisfied; FVEC-03 and FPU-03/FPU-05 rest on the literals and Core of plans 20-03..20-12. No mark was changed here.

## Known Stubs

None.

## Threat Flags

None. No file under src/ or include/ changed.

## Self-Check: PASSED

Commits f232a56, ca82f3f and 52b7c07 exist; `git diff --quiet HEAD -- src include` holds.
