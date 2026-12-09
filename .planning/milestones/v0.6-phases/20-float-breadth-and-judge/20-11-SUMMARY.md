---
phase: 20-float-breadth-and-judge
plan: "11"
subsystem: float-vector-judge-batch-b
tags: [sh4, fpu, fdiv, fsqrt, vectors, ledger, line-check]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-10 batch B Core (FDIV, FSQRT), frozen stage A+B predictions in the breadth census
provides:
  - FDIV and FSQRT judged against the third-party vectors (lane files=48, refused=1)
  - ledger rebuilt from the frozen predictions only (48 judged, 0 pending, 1 refused)
  - fdiv_wrong_fr lane reject control and fdiv_moved contract control
  - LINE CHECK p20-b and PROJECTION p20-b, BATCH C START allowed
  - batch B sweep record
affects: [20-12, 20-13, 20-14, 20-16]
tech-stack:
  added: []
  patterns: [ledger as a pure function of frozen predictions and landed batches]
key-files:
  created: []
  modified:
    - tests/vector_judge.c
    - tools/vectors.py
    - tests/fixtures/sh4/vector_float_ledger.json
    - tests/test_float_vectors.py
    - tests/required-controls.json
    - tools/verification.py
    - .planning/phases/20-float-breadth-and-judge/20-LANE-RESULT.md
    - .planning/phases/20-float-breadth-and-judge/20-LINE-RECORD.md
    - .planning/phases/20-float-breadth-and-judge/20-REGRESSION.md
key-decisions:
  - "Landed batches are A and B; FMAC is the only refused form and stays undecoded until batch C"
  - "The 22 FSQRT nan-pattern records are ledgered under the pre-written rule, not rewritten"
requirements-completed: []
duration: about 40 min
completed: 2026-12-05
status: complete
commits: 4
plan_head_before: 1278b1e37a20721ac203cef753c9852c40830211
plan_head_after: d222e83377758fc64f4efb3f232fc45243b51cfa
actuals:
  tokens: 30000
  tasks: 3
  commits: 4
---

# Phase 20 Plan 11: Batch B judging, line check and regression Summary

FDIV and FSQRT are now judged bit for bit against admitted vectors, and the lane output equals the frozen stage A+B prediction on the first run.

## Results

- Lane: `PASS: float_vectors files=48 admitted=1865 excluded=22135 pending=0 refused=1 controls=8/8 rejected` (FDIV admitted 80, FSQRT admitted 33 with 22 nan-pattern exclusions). Contract: `PASS: float_vector_contract controls=28`.
- `BATCH B LANE VERDICT: PASSED`.
- `LINE CHECK p20-b: WITHIN total=2714 limit=2950`; `PROJECTION p20-b: WITHIN total=2814 limit=3050`; `BATCH C START: ALLOWED`.
- `REGRESSION CHECK b: PASSED`: scripts/check.sh 62 of 62 suites in 49 s, mutation lanes 3 of 3 (8 s), float mutation lane 12/12, integer judge hash equal, sanitizer run 4 of 4, public hygiene passed.
- No file under src/ or include/ changed.

## Task commits

1. 7102985 feat: landed batches A and B, FDIV reject control in the harness, fdiv_moved contract control, ledger rebuilt from predictions.
2. e57ea69 test: control ledger entries (two replaced, two added) and the pin (411 entries).
3. 7fb5891 docs: batch B lane section of the lane record.
4. d222e83 docs: line, projection and sweep records.

## Deviations from Plan

None - plan executed exactly as written. The harness rule table needed no change. The harness control-selection code gained an FDIV branch (the plan's "first admitted record, one ulp" for FDIV); `run_judge` keeps the explicit synthetic two-form tuple.

## Decisions Made

- Landed batches A and B; FMAC refused with a reason naming batch C.
- NaN-pattern records stay ledgered, listed by index in the lane record.

## Known Stubs

None.

## Threat Flags

None.

## Notes

Requirements FVEC-02, FPU-01 and FPU-03 are not marked complete: FMAC (batch C) is still refused and undecoded.

## Self-Check: PASSED
