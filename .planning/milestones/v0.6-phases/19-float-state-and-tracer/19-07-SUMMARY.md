---
phase: 19-float-state-and-tracer
plan: "07"
subsystem: third-party-vector-lane
tags: [float-lane, vector-judge, tracer-verdict, fpscr, fadd, fmov]
requires: ["19-06"]
provides:
  - float lane (--lane float) in the vector harness and tool, default lane unchanged
  - tests/fixtures/sh4/vector_float_ledger.json (judged, pending, refused classes) written from the predictions
  - 19-TRACER-RESULT.md with TRACER VERDICT PASSED
affects: [19-08, 19-09, 19-11, 19-13]
key-files:
  created:
    - tests/fixtures/sh4/vector_float_ledger.json
    - .planning/phases/19-float-state-and-tracer/19-TRACER-RESULT.md
  modified:
    - tests/vector_judge.c
    - tools/vectors.py
key-decisions:
  - "The ledger names the pending stage (moves or transfers), not a plan identifier, so the public fixture carries no planning vocabulary; the result record maps stages to plans 19-09 and 19-11"
  - "Float coverage runs the benign state with DN set in every register and the initial FPSCR, so the FPSCR load decodes in the coverage pass; the default coverage state is untouched"
  - "A decoded float word outside the judged patterns is a stop (unjudged_mismatch), so a form that becomes decoded before its stage judges it fails the lane"
requirements-completed: [FVEC-01]
duration: 40 min
completed: 2026-12-05
status: complete
commits: 2
plan_head_before: 80fc03fc5e48c1923de11b88a007962378edef98
plan_head_after: 60a86dd09dceefb41ad8df3e85e8cebbe78f2722
actuals:
  tokens: 11800
  tasks: 2
  commits: 2
---

# Phase 19 Plan 07: Float lane and tracer verdict Summary

The vector harness now has a float lane that loads and compares the float register file, FPSCR and FPUL against third-party vectors, and the four tracer forms (LDS Rm,FPSCR, FMOV.S load, FMOV.S store, FADD) agree with the admitted records at exactly the predicted counts with no failure.

TRACER VERDICT: PASSED

## Accomplishments

- Harness (`tests/vector_judge.c`): `--lane float` selects a nine-rule ordered table (fd-set, reserved-rm, dn-clear, enable-bits, pr-set, sz-pr-set, fpscr-write-refused, nan-operand-or-result, unaligned-data), a state loader that maps the recorded fp1 to the front register view and fp0 to the back view (FPSCR.FR only names the physical bank), a comparison of all 32 float registers, FPSCR (masked to 22 bits) and FPUL, a NaN predicate written in C from the encoding, and the two FMOV.S access forms. Refused initial states are exclusions by named rule, never core_stop failures.
- Float reject controls: wrong_register (sum expected in the source field), wrong_fpscr, wrong_result (one ulp), missing_access, extra_access; each rejected for its own reason at its own field.
- Tool (`tools/vectors.py`): `FLOAT_FORMS`, `float-ledger` action that writes the ledger from the predictions only, `judge --lane float` that hash-checks all 49 judged files and the 6 refused pins, runs the judged files, compares counts and rule order with the ledger, checks float coverage and the controls, and prints the `float_vectors` PASS line. Pending and refused files are never counted as passed.
- Result: `PASS: float_vectors files=4 admitted=88 excluded=1912 pending=32 refused=13 controls=5/5 rejected`. Per file (admitted of 500): lds-fpscr 0, fmov-s-load 15, fmov-s-store 10, fadd 63; all equal the predictions. Pending 32 (23 moves, 9 transfers and arithmetic), refused by design 13.
- Default lane unchanged: integer judge output hash equals the baseline, `vector_contract` passes with 77/77 controls rejected, no src, include or integer pin changed.
- Core size: 2436 lines, WITHIN the tracer limit of 2470 (no Core change in this plan).

## Verification

- `python3 -I tools/vectors.py judge --lane float ...`: PASS line above (grep count 1).
- Integer judge output hash diff against `build-vectors/integer-judge.sha256`: identical.
- `python3 -I tests/test_vectors.py --harness build/db-vector-judge`: PASS controls=77/77.
- ctest fpu_state, timer/paced/serial mutation lanes, core_bound: 5 of 5 passed (background run).
- `python3 -I tests/test_evidence_contract.py --group public`: pass.
- Coverage limit: the FPSCR load admits 0 records, so that form has no admitted corpus evidence and rests on hand-derived literals.

## Deviations from Plan

**1. [Note - plan text] FADD SZ=1 file does not exist**
- **Found during:** Task 1
- **Issue:** The plan names a FADD `_sz1_pr0` file; the pinned corpus and the predictions have only the SZ=0 FADD file.
- **Fix:** Judged the one FADD file that exists; recorded in the result file. No count or rule changed.
- **Files modified:** none beyond the planned ones.

**2. [Decision] Pending class names a stage, not a plan id**
- **Found during:** Task 1
- **Issue:** The plan asks the ledger to name the plan that will judge each pending file; the ledger is a public fixture and public files must not carry planning vocabulary.
- **Fix:** Pending entries carry `stage` (`moves` or `transfers`); the plan mapping lives in 19-TRACER-RESULT.md.

**Total deviations:** 0 auto-fixed, 1 plan-text note, 1 decision. **Impact:** none on counts, verdict or scope.

## Known Stubs

None.

## Threat Flags

None. The lane reads recorded states only; failures print file, index, reason and field, never values.

## Self-Check: PASSED

- tests/vector_judge.c, tools/vectors.py, tests/fixtures/sh4/vector_float_ledger.json, 19-TRACER-RESULT.md: present.
- Commits f099f9c and 60a86dd are ancestors of HEAD.
