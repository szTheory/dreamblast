---
phase: 20-float-breadth-and-judge
plan: "12"
subsystem: float-core-batch-c
tags: [sh4, fpu, fmac, exact-adder, round-pack, literals, sweep-c]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-10 shared round-and-pack tail and grid flush rule, 20-11 batch B closeout (BATCH C START allowed)
provides:
  - fpu_fmac, an exact multiply-add rounded once through the shared round-and-pack tail
  - FMAC FR0,FRm,FRn in the scene and program profiles (one decode row), refused by the diagnostic profile
  - fmac and sweep-c literal groups plus the batch C cases of denormal, nan, fpscr and flush-grid
  - stage c decode pins (182 rows) in three decode tests
affects: [20-13, 20-14, 20-16]
tech-stack:
  added: []
  patterns: [two operands aligned at bit 60 of one 64-bit word with a sticky indicator beyond the window, differential run against the exact-rational model]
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
  - "FMAC needs no wider type than 64 bits: the 48-bit product and the 24-bit addend both sit with their top bit at bit 60, so every gap up to 13 places is exact and larger gaps leave a sticky indicator that cannot change a rounding decision made 37 places above it"
  - "NaN sources are screened in the wrapper (as for the other arithmetic forms), so fpu_fmac keeps the shared precondition of no NaN and no denormal operand"
  - "The zero sign follows the add rule (two negative zeros stay negative, every other zero, an exact cancellation included, is +0) in both rounding modes, as in the model"
requirements-completed: []
duration: about 60 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: 208adf3d2740fac070449240b36448b9960e79db
plan_head_after: db7114185f7a7ad04a2370c9d79d4640bc81655d
actuals:
  tokens: 40000
  tasks: 3
  commits: 3
---

# Phase 20 Plan 12: Batch C Core (FMAC) Summary

FMAC executes with one rounding: the product and the addend are combined exactly in a 64-bit window with a sticky tail and rounded once by the shared tail, so the double-rounding literal gives H'28800000 where two roundings give H'00000000, and the FMAC flush-grid edge is green.

## Verdict lines

```
RED RUN fmac: FAIL group=fmac case=fmac-double-rounding-rn profile=scene
RED RUN sweep-c: FAIL group=sweep-c case=sweep-c-record profile=scene
RED RUN flush-grid: FAIL group=flush-grid case=flush-grid-edge-fmac profile=scene
(also denormal, nan, fpscr: one FAIL line each, all recorded in 20-REGRESSION.md)
LINE CHECK p20-c-core: WITHIN total=2767 limit=3010
REGRESSION CHECK c-core: PASSED (all suites green except the designed float_vectors red)
PASS: float_mutation_lane baseline=pass killed=12/12 self-controls=7/7
PASS: float_breadth_pins rows=8 words=16 literals=180 sweep=3802 anchors=12 controls=17
```

flush-grid result: `flush-grid-edge-fmac` red on the unchanged Core (unsupported stop at the FMAC word), green at 2c2a565 (grid H'00800000; after and before readings H'00000000), pending marker removed, literals counted 179 to 180.

## Task commits

1. d94aece batch C literals (23 fixture cases plus 24 model boundary cases), fmac and sweep-c groups, recorded red runs (Core untouched)
2. 2c2a565 `fpu_fmac` and the FMAC row
3. db71141 stage c pins, flush-grid edge counted, lane group list, REGRESSION and LINE records

## Results

- Core lines 2714 to 2767 (+53: db_fpu.c +44, db_cpu.c +7, db_internal.h +2) against the revised estimate of about 60 (upper 86); limit 3010, WITHIN. Remaining projection with the 40 line contingency: 2807 against the 3050 final limit.
- Full ctest: 61 of 62 pass in 51.9 s. float_vectors is red by design (`unjudged_mismatch: 256 decoded word(s) have no judged form, first f00e f01e f02e`), judged in plan 20-13. Float lane FILE lines: files=48 admitted=1865 excluded=22135 failed=0, equal to the stage A and B counts. Integer judge hash equal.
- Timings: float_literals 0.17 s, float_mutation_lane 2.28 s, timer 2.25 s, paced 2.42 s, serial 3.66 s, float_breadth_pins 0.18 s, fpu_state 0.28 s. Sanitizer scratch build (address and undefined behavior): float_literals, fpu_state, float_pins, float_breadth_pins, system_state_probe, serial_capture, 6 of 6 passed, no report.
- 398,336 random cases (gaps to about 90 places on both sides, near-cancellation, both modes, zeros and infinities) agree with the exact-rational model with zero mismatches; sweep-c (1168 records per profile) and all 47 batch C literals pass in both profiles.
- Public hygiene group, `git diff --quiet HEAD -- include`, and the anchors group (12 of 12 exactly once) hold.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] literal table held at most two registers**
- **Found during:** Task 1
- **Issue:** the `literal` record of tests/test_float_literals.c had two-register input and output arrays; FMAC literals name FR0, FR1 and FR2.
- **Fix:** both arrays widened to three entries (older entries zero-fill the third).
- **Files modified:** tests/test_float_literals.c
- **Commit:** d94aece

**2. [Rule 3 - Blocking] lane group list and pin test message**
- **Found during:** Task 3
- **Issue:** the float mutation lane runs every group named in its list for its baseline, so the two new groups had to be named; the pin test printed its PENDING line even with nothing pending.
- **Fix:** `fmac` and `sweep-c` added to the lane list; the PENDING line is printed only when an entry is pending.
- **Files modified:** tests/test_float_mutation_lane.py, tests/test_float_breadth_pins.py
- **Commit:** db71141

**3. Plan wording: NaN classification.** The plan text places NaN classification inside `fpu_fmac`; it sits in the wrapper arm of src/db_cpu.c like every other arithmetic form (the shared precondition of the routines is no NaN and no denormal operand). Behavior is as planned: a NaN source gives H'7FBFFFFF.

**4. Extra literals.** The plan asks for exponent-gap, cancellation, carry and sticky literals beyond the fixture's 18 fmac cases; 24 `fmac-model-*` cases were added to the C suite with expected values from the exact-rational model (never from a Core run). The fixture file was not extended; its pending marker for the FMAC flush-grid edge was removed after the group passed, as the plan directs.

## Auth gates

None.

## Known Stubs

None.

## Threat Flags

None. T-20-41 is mitigated by guarded shifts (every shift count is below 64 by construction), unsigned arithmetic, gap boundary literals and the sweep, and a clean sanitizer run; T-20-42 by the double-rounding literal written before the code (the fmac-two-roundings mutant is plan 20-14); T-20-43 by taking every pin from float_breadth_pins.json.

## Self-Check: PASSED

- src/db_fpu.c, src/db_cpu.c, tests/test_float_literals.c: present.
- Commits d94aece, 2c2a565, db71141: present in the branch history.
