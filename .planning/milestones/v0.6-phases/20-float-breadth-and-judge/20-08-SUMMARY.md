---
phase: 20-float-breadth-and-judge
plan: "08"
subsystem: verification-closeout
tags: [sh4, fpu, float-literals, line-budget, regression, batch-a]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-06 batch A Core and literals suite, 20-07 batch A lane verdict
provides:
  - float_literals registered as a required portable ctest suite (61 suites, 44 portable, 17 local-toolchain)
  - Measured LINE CHECK p20-a and PROJECTION p20-a, both WITHIN, with BATCH B START allowed
  - Batch A regression sweep recorded, REGRESSION CHECK a PASSED
affects: [20-09, 20-10, 20-11]
tech-stack:
  added: []
  patterns: [literals suite built like fpu_state against the Core with private headers]
key-files:
  created: []
  modified:
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - docs/verification.md
    - .planning/phases/20-float-breadth-and-judge/20-LINE-RECORD.md
    - .planning/phases/20-float-breadth-and-judge/20-REGRESSION.md
key-decisions:
  - "float_literals is not ledgered: its PASS line carries group and literal counts that change in later plans; control ledger and its pin untouched"
  - "Batch B and C estimates revised to about 93 and 86 lines from the measured 1.43x batch A growth; table limits left alone"
requirements-completed: []
duration: about 20 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: f734ace
plan_head_after: 8734575cc2a3038241f20e4f112d6836e4582d23
actuals:
  tokens: 12000
  tasks: 3
  commits: 3
---

# Phase 20 Plan 08: Batch A closeout Summary

The batch A literals are a retained portable suite, the Core line total is measured at 2673 and WITHIN, and the batch A regression sweep passed.

## Verdict lines

```
LINE CHECK p20-a: WITHIN total=2673 limit=2885
PROJECTION p20-a: WITHIN total=2838 limit=3050
BATCH B START: ALLOWED
REGRESSION CHECK a: PASSED
```

## Accomplishments

- Registered `float_literals` (executable `db-float-literals`, TIMEOUT 60, run with no arguments); it prints `PASS: float_literals groups=10 literals=3035` in 0.1 s. Required and portable arrays, the scene qualification sets (counts 44 and 17) and the inventory sentence (61 suites: 44 portable and 17 local-toolchain, equal to the computed registry) agree.
- Measured the live total (2673) and wrote the projection from it. The 2673 total ran 24 lines above the earlier 2649 expectation (batch A added 80 lines, not 56). Scaled by that 1.43x, batch B is about 93 and batch C about 86 lines, both more than 15 from the planned 65 and 60. Honest projection: end of B 2766 (limit 2950), end of C 2852 (limit 3010), 2892 with the 40-line contingency, under 3050 and under the 3150 stop with 258 lines of slack. It still fits, so no STOP, no trimming and no limit change.
- Sweep (background, headless, serial), all passing: mutation lanes 3 of 3 (8 s); integer judge hash equal (1 s); float lane `PASS: float_vectors files=46 admitted=1752 excluded=21248 pending=0 refused=3 controls=7/7 rejected`, equal to the stage A line (1 s); `scripts/check.sh` 61 of 61 suites (50 s); sanitizer build in a fresh scratch directory with float_literals, fpu_state, float_pins and float_breadth_pins passing, no report (5 s build, 3 s run); float lane control ledger comparison clean (1 s); public hygiene group passed.

## Task commits

1. Task 1, register float_literals: d4de2c8
2. Task 2, line check and projection: ab47052
3. Task 3, sweep record: 8734575

## Deviations from Plan

None in behavior. Note: the plan's `required-controls.json` and ledger pin were deliberately not touched (as the plan decides). No file under `src/` or `include/` changed; no pin needed repair.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

Commits d4de2c8, ab47052 and 8734575 exist; `git diff --quiet f734ace -- src include` holds; 20-LINE-RECORD.md and 20-REGRESSION.md each hold exactly one of their closing lines.
