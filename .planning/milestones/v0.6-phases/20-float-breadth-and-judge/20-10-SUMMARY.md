---
phase: 20-float-breadth-and-judge
plan: "10"
subsystem: float-core-batch-b
tags: [sh4, fpu, fdiv, fsqrt, round-and-pack, flush-grid, literals, sweep-b]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-06 batch A Core, 20-08 closeout (BATCH B START allowed), 20-09 early lane (LANE CHECK early passed), flush amendment
provides:
  - one shared round-and-pack tail for add, multiply, FLOAT, divide and square root
  - the grid flush rule in that tail (round on the denormal grid, then flush a still-denormal result)
  - FDIV and FSQRT in the scene and program profiles (two decode rows, refused by the diagnostic profile)
  - div, sqrt, sweep-b and flush-grid literal groups plus the batch B cases of rounding, denormal, nan and fpscr
  - stage b decode pins (181 rows) in three decode tests
affects: [20-11, 20-12, 20-14, 20-16]
tech-stack:
  added: []
  patterns: [integer long division and bitwise integer root with exact sticky remainder, packed-addition carry in the shared tail, differential hash of the old and new tails]
key-files:
  created: []
  modified:
    - src/db_fpu.c
    - src/db_cpu.c
    - src/db_internal.h
    - tests/test_float_literals.c
    - tests/test_fpu_state.c
    - tests/test_system_probe.c
    - tests/serial_capture.c
    - tests/test_float_mutation_lane.py
    - tests/test_float_breadth_pins.py
    - tests/fixtures/sh4/float_breadth_literals.json
    - .planning/phases/20-float-breadth-and-judge/20-REGRESSION.md
    - .planning/phases/20-float-breadth-and-judge/20-LINE-RECORD.md
key-decisions:
  - "FDIV rides the existing arithmetic branch (kind 3) and FSQRT gets its own branch; both re-check the supported FPSCR and the PR guard, canonical NaN for NaN operands"
  - "The shared helper packs by adding the rounded significand to the exponent field, so a rounding carry (including 2^-126 reached from the grid) needs no special case"
  - "flush-grid entries of batches A and B are counted; the batch C entry (FMAC) keeps its pending marker, and the pin test refuses a marker on a landed batch"
requirements-completed: []
duration: about 75 min
completed: 2026-12-05
status: complete
commits: 5
plan_head_before: ed2829b4247a7d1893381a00e2823ce3ef50cce6
plan_head_after: 2d61391a09e1628e35e2260af3828928a46a8d8b
actuals:
  tokens: 60000
  tasks: 3
  commits: 5
---

# Phase 20 Plan 10: Batch B Core (FDIV, FSQRT, shared tail, grid flush) Summary

FDIV and FSQRT execute exactly (integer quotient and root with an exact sticky remainder, one rounding), the add, multiply, FLOAT, divide and square-root results share one round-and-pack tail, and that tail implements the grid flush rule, so the manual's worked example is green.

## Verdict lines

```
RED RUN div: FAIL group=div case=div-six-over-two profile=scene
RED RUN sqrt: FAIL group=sqrt case=sqrt-four-rn profile=scene
RED RUN sweep-b: FAIL group=sweep-b case=sweep-b-record profile=scene
RED RUN flush-grid: FAIL group=flush-grid case=flush-grid-manual-example-fmul profile=scene
(also rounding, denormal, nan, fpscr: one FAIL line each, all recorded in 20-REGRESSION.md)
LINE CHECK p20-b-core: WITHIN total=2714 limit=2950
REGRESSION CHECK b-core: PASSED (all suites green except the designed float_vectors red)
PASS: float_mutation_lane baseline=pass killed=12/12 self-controls=7/7
PASS: float_breadth_pins rows=8 words=16 literals=179 sweep=3802 anchors=12 controls=17
```

flush-grid result: manual example and negative edge red on the open-default Core, green at 8ae1e33 (grid rule); the FDIV edge green at 7d50884; the FMAC edge stays pending (batch C), outside the count.

## Task commits

1. 25bf103 batch B literals, flush-grid group, sweep-b, eight recorded red runs (Core untouched)
2. f2503d7 extraction of round_pack (no behavior change: 35,220,960 outputs hash identically)
3. 8ae1e33 grid flush rule in the shared tail (+ two fpu_state edge cases)
4. 7d50884 FDIV and FSQRT, two rows
5. 2d61391 stage b pins, flush-grid counted, lane control re-anchored, regression and line records

## Results

- Core lines 2673 to 2714 (extraction -22, grid +2, FDIV and FSQRT +61); batch B growth 41 against the revised estimate of about 93; limit 2950.
- Full ctest: 61 of 62 pass. float_vectors is red by design (`unjudged_mismatch: 272 decoded word(s) have no judged form, first f003 f013 f023`); the float lane FILE lines still sum to files=46 admitted=1752 excluded=21248 failed=0, equal to the stage A prediction. Integer judge hash equal. `scripts/check.sh` 51.7 s (one designed failure).
- Timings: float_literals 0.13 s, float_mutation_lane 2.07 s, timer 2.09 s, paced 2.25 s, serial 3.51 s, float_breadth_pins 0.17 s. Sanitizer scratch build: 6 of 6 passed.
- 200,000 random FDIV and FSQRT cases and 300,000 add and multiply cases agree with the exact-rational model under the grid reading.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Stranded anchor] two-matches self-control anchor**
- **Found during:** Task 3
- **Issue:** the lane's two-matches control used `if (exponent < 1) return sign`, a line of the extracted multiply tail.
- **Fix:** re-anchored on the shared helper's overflow return (occurs exactly twice). None of the twelve mutant anchors sat in the tails, so no mutant anchor or digest changed.
- **Files modified:** tests/test_float_mutation_lane.py

**2. [Rule 2 - Missing control] pending marker on a landed batch**
- **Issue:** moving flush-grid to counted needed the pin test to refuse a stale marker.
- **Fix:** `pending_landed` check and control (controls 16 to 17); the unmark control now removes the readings of a flush-grid entry. The fixture lost the pending marker on the three batch A and B entries (readings kept).
- **Files modified:** tests/test_float_breadth_pins.py, tests/fixtures/sh4/float_breadth_literals.json

**3. [Plan note] the committed Task 1 state leaves float_literals and the lane baseline red until the Core commits of the same plan, by design (recorded red runs).**

**4. [Plan note] no Phase 19 expected value encoded the open default (the edge was deliberately absent), so the repin is the two grid cases and the comments in tests/test_fpu_state.c.**

## Known Stubs

None.

## Threat Flags

None. No new endpoint, file access or schema; the divide and root are loop-bounded integer code (the root loop is 32 steps, special operands classified first).

## Self-Check: PASSED

Commits 25bf103, f2503d7, 8ae1e33, 7d50884, 2d61391 are ancestors of HEAD; `git diff --quiet HEAD -- include` holds; requirement completion is not claimed (FPU-01, FPU-03 and FPU-05 need batch C and the judge).
