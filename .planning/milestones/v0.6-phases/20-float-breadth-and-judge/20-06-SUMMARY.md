---
phase: 20-float-breadth-and-judge
plan: "06"
subsystem: core-fpu
tags: [sh4, fpu, batch-a, fcmp, float, ftrc, fabs, fneg, fldi, flds, fsts, pins]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-05 FD exception and regression record, 20-03 literals and pins, 20-AMENDMENT-FLUSH
provides:
  - Five decode rows and ten forms (FCMP/EQ, FCMP/GT, FLOAT, FTRC, FABS, FNEG, FLDI0, FLDI1, FLDS, FSTS) in the scene and program profiles
  - fpu_from_int and fpu_trunc pure binary32 routines
  - Literal groups rounding, denormal, nan, convert, compare, bits, fpscr, refusals and sweep-a in tests/test_float_literals.c
  - Decode and word pins repaired to 179 rows (33348 scene, 56714 program, 14865 diagnostic words)
affects: [20-07, 20-08, 20-09, 20-10, 20-14]
tech-stack:
  added: []
  patterns: [literals transcribed from the fixture and a recorded red run before the Core edit, pins repaired from the pin file and never from a Core read-back]
key-files:
  created: []
  modified:
    - src/db_cpu.c
    - src/db_fpu.c
    - src/db_internal.h
    - tests/test_float_literals.c
    - tests/test_float_pins.py
    - tests/test_fpu_state.c
    - tests/test_system_probe.c
    - tests/serial_capture.c
    - .planning/phases/20-float-breadth-and-judge/20-REGRESSION.md
    - .planning/phases/20-float-breadth-and-judge/20-LINE-RECORD.md
key-decisions:
  - "The bit-edit forms (FSTS, FLDS, FNEG, FABS, FLDI0, FLDI1) need only the PR guard; FCMP, FLOAT and FTRC also re-check the supported FPSCR; no arm touches a cause or flag bit"
  - "The pending flush-grid group is not in the suite and not counted; FLOAT rounding uses its own carry-aware tail, not the multiply tail"
requirements-completed: []
duration: about 50 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: fd9f6846a3e3fbb7d29b3c30d1194b5b7b301cfd
plan_head_after: 1ee4a6502e7f73b56aea1d7596f613c821acaf2c
actuals:
  tokens: 40000
  tasks: 3
  commits: 3
---

# Phase 20 Plan 06: Batch A float forms Summary

Ten single-precision forms (compare, convert, copy, negate, absolute value and constant loads) now execute from five decode rows in the scene and program profiles, checked against manual-cited literals written before the code, with every decode and word pin repaired from the pin file.

## Verdict lines

```
RED RUN rounding: FAIL group=rounding case=rounding-float-7fffffff-rn profile=scene
RED RUN denormal: FAIL group=denormal case=denormal-fcmp-eq-denormal-equals-zero profile=scene
RED RUN nan: FAIL group=nan case=nan-ftrc-canonical-nan profile=scene
RED RUN convert: FAIL group=convert case=convert-ftrc-largest-in-range profile=scene
RED RUN compare: FAIL group=compare case=compare-eq-equal profile=scene
RED RUN bits: FAIL group=bits case=bits-fsts-copies-nan-pattern profile=scene
RED RUN fpscr: FAIL group=fpscr case=fpscr-fcmp-eq-stale-bits profile=scene
RED RUN refusals: FAIL group=refusals case=refusals-fsts-executes profile=scene
RED RUN sweep-a: FAIL group=sweep-a case=sweep-record profile=scene
REGRESSION CHECK a: PASSED (all suites green except the designed float_vectors red)
PASS: float_literals groups=10 literals=3035
PASS: float_breadth_pins rows=8 words=16 literals=176 sweep=3802 controls=12
PASS: float_pins rows=20 anchors=45 words=6 source=5 api=2 controls=36
PASS: core_bound lines=2673 stop=3150 warn=2835
FAIL: unjudged_mismatch: 640 decoded word(s) have no judged form, first f004 f005 f00d   (float vector lane, red by design; plan 20-07 judges them)
```

Measured line check (informal; the formal `LINE CHECK p20-a` record is plan 20-08's): total 2673, limit 2885, WITHIN.

## What was built

- **Task 1 (7c40272).** Batch A literals: the 98 counted batch A cases of the literals fixture are transcribed into a C table (id first, so the pin test's provenance check finds each one) and run on a fresh machine in the scene and program profiles. Every case checks all 32 FR physical registers, FPUL, T, the whole FPSCR, the general registers and the other scalar registers. Groups `refusals` (diagnostic profile, PR=1, unreachable FPSCR states for the four arithmetic forms, executing bit-edit forms under those states, FIPR/FTRV/FSCA/FSRRA/FCNVSD/FCNVDS words) and `sweep-a` (1350 generated records of FCMP/EQ, FCMP/GT, FTRC, FNEG, FABS and FLOAT in both profiles, 0.1 s for the whole suite). Nine groups failed on the unchanged Core at the first batch A word with an unsupported stop; recorded in 20-REGRESSION.md before any Core edit.
- **Task 2 (3a248a8).** Five rows in the pinned order; `fpu_from_int` (unsigned negate, 24-bit rounding RN or RZ with carry into the exponent) and `fpu_trunc` (NaN to H'80000000, below one to 0, 2^31 and above and both infinities saturate by sign, in-range shift); the arms in `execute_fpu`. The FD exception of plan 20-05 precedes every arm and covers the new rows without change. Core +81 lines (+39 db_cpu.c, +39 db_fpu.c, +4 db_internal.h); `include/` untouched.
- **Task 3 (1ee4a65).** Pins from the pin file: 179 rows, 33348 scene, 56714 program, 14865 diagnostic words; a `float-breadth-a` group in the serial capture suite (640 words); a `breadth_rows` array in the row sweeps of tests/test_fpu_state.c with the non-row F word count derived (4096 - 2562 - 640 = 894); tests/test_float_pins.py reads the breadth pins (breadth rows are pinned in `split_core`, the cumulative counts 179, 181 and 182 resolve to transfers plus the landed batch, one new control fails when a breadth row is missing). float_pins.json is unchanged.

## Suite results (background, headless, bounded)

| Check | Result | Time |
|---|---|---|
| float_literals, whole suite (direct compile with the lane flags) | PASS groups=10 literals=3035 | 0.1 s |
| ctest fpu_state, system_state_probe, system_state, serial_capture, float_pins, float_breadth_pins, 3 mutation lanes, vector_contract, core_bound | 11 of 11 passed | 11.2 s (lanes 2.25, 2.43, 3.84 s) |
| integer judge hash vs build-vectors/integer-judge.sha256 | equal (diff empty) | about 1 s |
| float lane | 36 files, admitted total 1121, failed 0 each (equal to prediction); lane red only by the 640 unjudged words | about 1 s |
| `scripts/check.sh` full tier | 59 of 60 passed, only float_vectors failed (designed) | 49.2 s |
| evidence_contract `--group public` | passed | under 1 s |

## Deviations from Plan

**1. [Plan vs repo] The flush-edge multiply literal.** The plan text asks for the flush-edge multiply literal with the default flush-after-rounding result. After 20-AMENDMENT-FLUSH the manual-example and edge literals are the pending `flush-grid` group (not counted); the suite does not exercise them, per the dispatch note. The counted multiply flush literals (`denormal-fmul-underflow-to-zero-all-rules`, `denormal-fmul-exact-minimum-normal`, `denormal-fmul-negative-denormal-times-two`) are in the denormal group and pass on the existing multiply tail. Plan 20-10 owns the grid change.
- Commit: 7c40272.

**2. [Plan vs repo] Sweep reaches six of the ten forms.** The generated sweep holds FCMP/EQ, FCMP/GT, FTRC, FNEG, FABS and FLOAT for batch A (FLDS, FSTS, FLDI0 and FLDI1 have no sweep records); the other four are covered by the literal groups and the fpscr group.

**3. [Plan vs repo] Line total above the stage expectation.** 2673 against the gate's about-2649 for this stage; still well inside 2885 (WITHIN, 212 lines of headroom). Plan 20-08 records the formal verdict.

**4. [Plan addition] Group `float-breadth-a` in the serial capture suite** names the five new rows (640 words, none in diagnostic); the plan only required the counts and the mask list to be extended.

No other stale decode pin was found beyond those named in the plan.

## Not done by design

- No requirement was marked complete: FPU-01, FPU-03 and FVEC-03 need FDIV, FSQRT and FMAC and the judged vector lane, which later plans deliver.
- This Core models a not-taken BT/S as an ordinary instruction (integer contract, noted in 20-05); no batch A literal depends on it, so no divergence was added.

## Auth gates

None.

## Known Stubs

None.

## Threat Flags

None. T-20-20 is mitigated by unsigned arithmetic, guarded shifts, the most-negative input literal and the sweep over integer and exponent boundaries; T-20-21 by exact-mask rows plus the refusal literals and the pin test's disjointness proof; T-20-22 by the manual-table FTRC literals written before the code; T-20-23 by pins taken from the pin file.

## Self-Check: PASSED

- src/db_cpu.c, src/db_fpu.c, src/db_internal.h, tests/test_float_literals.c, tests/test_float_pins.py, 20-REGRESSION.md and 20-LINE-RECORD.md exist; commits 7c40272, 3a248a8 and 1ee4a65 are ancestors of HEAD; measured commit count 3.
