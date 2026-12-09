---
phase: 19-float-state-and-tracer
plan: "11"
subsystem: vector-float-lane
tags: [vectors, float-lane, fpul, fpscr, fsub, fmul, judge]
requires: ["19-10"]
provides:
  - nine transfer, FSUB and FMUL files moved from pending to judged (36 judged, 0 pending, 13 refused)
  - Transfers section and TRANSFERS VERDICT in the lane result
affects: [19-12, 19-13]
key-files:
  created: []
  modified:
    - tests/vector_judge.c
    - tools/vectors.py
    - tests/fixtures/sh4/vector_float_ledger.json
    - .planning/phases/19-float-state-and-tracer/19-LANE-RESULT.md
key-decisions:
  - "LDS.L FPSCR refusal reads the recorded load value; the float coverage bus carries DN so the word counts as decoded"
  - "FLUSH-RULE stays OPEN"
requirements-completed: [FVEC-01]
duration: 25 min
completed: 2026-12-05
status: complete
commits: 2
plan_head_before: c894c7a
plan_head_after: 7e0313f
actuals:
  tokens: 9000
  tasks: 2
  commits: 2
---

# Phase 19 Plan 11: Transfers, FSUB and FMUL Judged Summary

The float lane now judges FPUL and FPSCR transfers, FSUB and FMUL: 1121 admitted records, 16879 excluded by rule, 0 failed, 0 pending, 5 of 5 reject controls rejected.

TRANSFERS VERDICT: PASSED

Result line: `PASS: float_vectors files=36 admitted=1121 excluded=16879 pending=0 refused=13 controls=5/5 rejected`. The nine new files (4500 records) admitted 406 and excluded 4094; every per-file count equals the prediction. Integer judge output hash equals the baseline. Core unchanged (2563 lines, within 2630).

## Deviations from Plan

**1. [Rule 3 - Blocking] Float coverage refused LDS.L FPSCR words.** The lane's coverage check stopped with `unjudged_mismatch` because the coverage bus read value lacked DN, so the Core's FPSCR screen refused the word. In the float lane the coverage read now carries DN; the coverage word set gained exactly the 16 LDS.L FPSCR words, the integer coverage is untouched. Commit 7b99836.

Otherwise none: plan executed as written. No Core change, so no new regression sweep.

## Notes

- LDS Rm,FPSCR and LDS.L FPSCR admit no record (every surviving record holds a refused value): no admitted evidence for accepted FPSCR loads.
- Agreement is with an emulator-generated subset, not hardware accuracy.
- FLUSH-RULE not decided here.
- Verification: scripts/check.sh 54 of 54, vector_contract 77/77, public evidence group passed.
- No stubs, no new threat surface.

## Self-Check: PASSED

Commits 7b99836 and 7e0313f exist; modified files present.
