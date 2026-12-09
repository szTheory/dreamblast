---
phase: 19-float-state-and-tracer
plan: "09"
subsystem: vector-judge-float-lane
tags: [float-lane, fmov, frchg, fschg, register-pairs, xd-bank, vector-judge]
requires: ["19-08"]
provides:
  - 23 moves files judged in the float lane (FMOV family, FRCHG, FSCHG, 16 pair files)
  - harness handling of post-increment, pre-decrement, indexed and pair access forms
  - 19-LANE-RESULT.md with the Moves section and MOVES VERDICT
affects: [19-10, 19-11]
key-files:
  created:
    - .planning/phases/19-float-state-and-tracer/19-LANE-RESULT.md
  modified:
    - tests/vector_judge.c
    - tools/vectors.py
    - tests/fixtures/sh4/vector_float_ledger.json
key-decisions:
  - "The harness reads each recorded 8-byte pair cycle as two 4-byte accesses (low word at the recorded address); the Core was not changed to match the corpus"
  - "Alignment: single accesses at a multiple of 4, pair accesses at a multiple of 8, the rest excluded by unaligned-data (census decision, unchanged)"
requirements-completed: []
duration: 12 min
completed: 2026-12-05
status: complete
commits: 2
plan_head_before: e77e9109fbc686f9309d428395530040b7e4cf1c
plan_head_after: 4c20d82
actuals:
  tokens: 5500
  tasks: 2
  commits: 2
---

# Phase 19 Plan 09: Moves in the float lane Summary

The FMOV family, FRCHG and FSCHG (23 files, 11500 records) are compared bit for bit with the admitted vectors: 627 admitted, 10873 excluded by rule, 0 failed, counts equal to the pre-written predictions, 5 of 5 controls rejected.

MOVES VERDICT: PASSED

Final lane line: `PASS: float_vectors files=27 admitted=715 excluded=12785 pending=9 refused=13 controls=5/5 rejected`

FVEC-01 stays open until plan 19-13; this plan adds the moves forms to the lane and marks no requirement complete.

## Accomplishments

- Task 1 (commit 04c2073): `tests/vector_judge.c` gained float access shapes for plain, post-increment, pre-decrement and R0-indexed FMOV forms (4 bytes single, 8 bytes pair, aligned at 4 and 8) and reads a recorded 8-byte cycle as two 4-byte accesses, so the Core's two bus accesses match the corpus's one cycle without any Core change. `tools/vectors.py` FLOAT_FORMS gained the 23 moves forms; the ledger was regenerated from the predictions by the ledger script (23 files from pending to judged, 9 pending left, all transfers stage).
- Task 2 (commit 4c20d82): `19-LANE-RESULT.md` created with the Moves section (per-file counts, rules fired, pending list, agreement-not-accuracy statement, MOVES VERDICT).

## Verification

- Float lane: counts equal predictions for every file, failed=0, controls=5/5.
- Integer lane: output hash equals `build-vectors/integer-judge.sha256`; `tests/test_vectors.py` PASS controls=77/77.
- `tests/test_evidence_contract.py --group public` passed; `ctest -R 'fpu_state|core_bound'` 2 of 2 passed.
- `src/`, `include/` and `tools/sh4-toolchain.json` unchanged; no Core fix was needed, so no new regression sweep (19-REGRESSION.md unchanged). Core remains 2504 lines against 2540.

## Deviations from Plan

None - plan executed exactly as written. No disagreement between the Core and the corpus appeared; the one known difference (pair accesses as two 4-byte words versus one 8-byte cycle) was reconciled in the harness as the plan directs.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

Commits 04c2073 and 4c20d82 exist; 19-LANE-RESULT.md exists with exactly one MOVES VERDICT line.
