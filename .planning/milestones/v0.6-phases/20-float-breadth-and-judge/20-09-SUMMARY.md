---
phase: 20-float-breadth-and-judge
plan: "09"
subsystem: verification-mutation-lane
tags: [sh4, fpu, float-literals, mutation-lane, anchors, control-ledger]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-06 batch A Core, 20-08 closeout with BATCH B START allowed and REGRESSION CHECK a passed
provides:
  - tests/mutation_lane.py shared generic lane functions (the three older lane scripts untouched)
  - float_mutation_lane ctest (TIMEOUT 180) with twelve early named mutants, each killed by its own literals group alone
  - anchors group of float_breadth_pins (exact-once, outside-comment, SHA-256 per anchor, four controls)
  - 20 control ledger lines registered unconditionally with the pin appended (409 entries)
  - inventory 62 suites, 45 portable and 17 local-toolchain
affects: [20-10, 20-14, 20-15]
tech-stack:
  added: []
  patterns: [shared lane module loaded by path, scratch copy of the Core with exact-once edit, recorder of every subprocess command line for the isolation control]
key-files:
  created:
    - tests/mutation_lane.py
    - tests/test_float_mutation_lane.py
  modified:
    - tests/test_float_breadth_pins.py
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - docs/verification.md
    - tests/required-controls.json
    - tools/verification.py
    - .planning/phases/20-float-breadth-and-judge/20-REGRESSION.md
key-decisions:
  - "Generic lane functions live in one shared module instead of a fourth copy; the timer, paced and serial lane scripts are not retrofitted"
  - "A compile warning in a scratch copy is a lane error (asserted for baseline and every mutant)"
  - "The form-sets-flag mutant rewrites the FPSCR flag field to the single inexact flag, because the fpscr group runs with every flag bit already set"
requirements-completed: []
duration: about 45 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: 42ef281
plan_head_after: 56bcfa9
actuals:
  tokens: 40000
  tasks: 3
  commits: 3
---

# Phase 20 Plan 09: Early float mutation lane Summary

Twelve named float bugs are each killed by their own literals group alone, the anchors are pinned, the controls are non-vacuous, and the lane is part of the canonical check.

## Verdict lines

```
PASS: float_mutation_lane baseline=pass killed=12/12 self-controls=7/7
MUTANT rn-for-rz killed by group rounding
MUTANT dn-ignored killed by group denormal
MUTANT fd-ignored killed by group fd-exception
MUTANT host-nan-pattern killed by group nan
MUTANT fd-slot-expevt killed by group fd-exception
MUTANT float-rm-ignored killed by group rounding
MUTANT ftrc-denormal-unflushed killed by group denormal
MUTANT ftrc-nan-default killed by group nan
MUTANT ftrc-sat-off-by-one killed by group convert
MUTANT fcmp-gt-as-ge killed by group compare
MUTANT fneg-noop killed by group bits
MUTANT form-sets-flag killed by group fpscr
PASS: float_breadth_pins group=anchors anchors=12 controls=4
LANE CHECK early: PASSED
```

The seven self-controls are zero-matches, two-matches, unchanged-text, comment-only, one-ulp-literal, group-mismatch and isolation; the first failing line of every mutant is recorded in 20-REGRESSION.md. host-nan-pattern is killed by the first FADD NaN literal of the nan group.

## Task commits

1. a56bff6 lane machinery, shared module, registration, inventory 45 portable
2. f04f101 twelve mutants, anchors group, REGRESSION section
3. 56bcfa9 ledger lines, pin, lane check

## Results

- float_mutation_lane through ctest 1.94 s; timer 2.06 s, paced 2.16 s, serial 3.37 s (unchanged scripts, byte-identical).
- Targeted ctest of nine suites passed in 11.2 s; ledger comparison against the real lane output printed `[]`.
- `scripts/check.sh`: 62 of 62 passed, 49 s. `python3 -I tests/test_float_breadth_pins.py --group all --stage auto`: `PASS: float_breadth_pins rows=8 words=16 literals=176 sweep=3802 anchors=12 controls=16`. Public hygiene group passed. `git diff --quiet HEAD -- src include` held (no Core edit, no regression sweep needed).

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] FTRC denormal mutant survived at the planned anchor**
- **Found during:** Task 2
- **Issue:** the conversion helper never sees a denormal because the wrapper flushes the operand first, so an edit inside the helper is an equivalent mutant.
- **Fix:** anchor moved to the wrapper's flush expression (`fpu_trunc(flush_operand(...))`), replaced by an unflushed call that reads a denormal as nonzero.
- **Files modified:** tests/test_float_mutation_lane.py, tests/test_float_breadth_pins.py (digest)

**2. [Rule 1 - Bug] A pure flag-bit set is invisible to the fpscr group**
- **Found during:** Task 2
- **Issue:** the fpscr literals run with FPSCR H'0007F07D, where every flag bit is already set, so `fpscr |= flag` survived.
- **Fix:** the mutant rewrites the flag field to the single inexact flag (killed in group fpscr); a pure set is still caught by the other groups, which start from clear flags and compare the whole FPSCR. No literal was added. Worth knowing for plan 20-14: the fpscr group cannot detect a set by itself.

**3. [Rule 2 - Missing critical functionality] Warning-free compile enforced**
- The plan forbids a mutation that compiles with a warning; the shared judge and the baseline now assert an empty compiler stderr.

**4. [Rule 3 - Plan command] the `--group public` check**
- The plan's second Task 1 verify line runs `test_evidence_contract.py --group public` as a separate command; run as such. No other plan command disagreed with the repo.

## Known Stubs

None.

## Threat Flags

None. The lane compiles and runs only inside a temporary directory, with a 60 s child timeout and four workers.

## Self-Check: PASSED

Files present: tests/mutation_lane.py, tests/test_float_mutation_lane.py; commits a56bff6, f04f101, 56bcfa9 are ancestors of HEAD.
