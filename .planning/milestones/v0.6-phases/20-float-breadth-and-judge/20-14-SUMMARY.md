---
phase: 20-float-breadth-and-judge
plan: "14"
subsystem: verification-mutation-lane
tags: [sh4, fpu, float-literals, mutation-lane, anchors, control-ledger, flush-rule]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-13 batch C judging with REGRESSION CHECK c passed; 20-09 shared lane helper and early twelve mutants
provides:
  - float mutation lane with 20 named mutants, each killed first by its own literals group with no corpus run
  - thirteen clear-flag fpscr literals (FPSCR H'00040000) and two sqrt rounding separators
  - anchors group over all 20 anchors (anchors=20, four controls kept)
  - 28 control-ledger lines for the lane and the pin at 422 entries
affects: [20-15, 20-16]
tech-stack:
  added: []
  patterns: [plain or-assignment flag mutant made visible by clear-flag literals, two flush mutants sharing the round-and-pack tail]
key-files:
  created: []
  modified:
    - tests/test_float_mutation_lane.py
    - tests/test_float_breadth_pins.py
    - tests/test_float_literals.c
    - tests/fixtures/sh4/float_breadth_literals.json
    - tests/required-controls.json
    - tools/verification.py
    - .planning/phases/20-float-breadth-and-judge/20-REGRESSION.md
key-decisions:
  - "Both flush mutants are judged by group flush-grid, where the manual example and edge literals live, not group denormal"
  - "The lane holds 20 mutants: the plan's 19 plus the flush amendment's flush-after-rounding"
  - "The 20-09 form-sets-flag mutant is now a plain or-assignment; the field-rewrite workaround is gone"
requirements-completed: []
duration: about 40 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: 0f297ad00dd0a88694a2766a0c8a01d10263ae2e
plan_head_after: b11151187aebef9adcb4695b32c4c57e6291ab26
actuals:
  tokens: 30000
  tasks: 3
  commits: 3
---

# Phase 20 Plan 14: Full float mutation lane Summary

Twenty named float bugs, including multiply-add double rounding, both wrong flush orders, division and square-root rounding and sign rules, and a plain "form sets a flag bit", are each killed first by their own literals group alone.

## Verdict lines

```
PASS: float_mutation_lane baseline=pass killed=20/20 self-controls=7/7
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
MUTANT fmac-two-roundings killed by group fmac
MUTANT fmac-addend-dropped killed by group fmac
MUTANT fsqrt-rm-ignored killed by group sqrt
MUTANT fsqrt-negzero-as-positive killed by group sqrt
MUTANT fdiv-zero-divisor-sign killed by group div
MUTANT fdiv-rm-ignored killed by group div
MUTANT flush-before-rounding killed by group flush-grid
MUTANT flush-after-rounding killed by group flush-grid
PASS: float_breadth_pins group=anchors anchors=20 controls=4
LANE CHECK full: PASSED
```

## Task commits

1. 3bcf4df clear-flag fpscr literals and sqrt rounding separators (literals first)
2. 6933098 eight new mutants, form-sets-flag made a plain or-assignment, anchors pinned for all 20, fpscr group minimum 25
3. b111511 control ledger (28 lines), pin 414 to 422, regression record

## Results

- Lane: 2.76, 2.80, 2.78 s through ctest. The ctest TIMEOUT stays 180: twice the measured time rounds up to 60, which is below the current value, so CMakeLists.txt is unchanged.
- Nine-suite ctest (lane, literals, pins, three older lanes, tier, scene qualification, evidence): 9 of 9 in 12 s; ledger comparison against the real lane output printed `[]`.
- `scripts/check.sh`: 62 of 62 passed, 51 s. `PASS: float_breadth_pins rows=8 words=16 literals=195 sweep=3802 anchors=20 controls=17`. Public hygiene `GROUP public pass controls=3`. `git diff --quiet HEAD -- src include` held (no Core edit, no regression sweep beyond the above needed).
- Group coverage: fd-exception 2, rounding 2, denormal 2, nan 2, div 2, sqrt 2, fmac 2, flush-grid 2, convert 1, compare 1, bits 1, fpscr 1. The four single-killer groups follow the design table's one cheap mutant per group; reason recorded in 20-REGRESSION.md.

## Deviations from Plan

**1. [Instruction vs plan arithmetic] 20 mutants, not 19.** The plan's seven new mutants bring the lane to 19, and the flush amendment asks for `flush-after-rounding` in addition to `flush-before-rounding`, so the lane holds 20 mutants, 28 ledger entries and `killed=20/20`. The plan's strings (`killed=19/19`, 27 entries, `anchors=19`, pin plus 7) were adapted accordingly (pin plus 8, 414 to 422). Plan 20-15 asserts 19 or 20 mutants (27 or 28 entries) and then adds one determinism mutant: its checks, its REPLACE string and its expected counts must become 21, 29 and `killed=21/21`, or the determinism mutant must be dropped. The orchestrator should adjust that plan.

**2. [Rule 3 - plan text vs repo] Group of flush-before-rounding.** The plan names group denormal, but the flush edge literals are in group flush-grid, and denormal has no literal that separates the flush order. Both flush mutants are killed by flush-grid (manual example first); the ledger line reads `killed by group flush-grid`.

**3. [Rule 1 - Bug] fsqrt-rm-ignored survived.** No literal in group sqrt gave different results for the two rounding modes. Added `sqrt-five-rn` and `sqrt-five-rz` (manual-cited, model-checked) to the fixture and the C suite before the re-run.

**4. [Instruction] Clear-flag fpscr literals (20-09 review).** Thirteen literals run FPSCR H'00040000 (flags, cause and enable clear) for FCMP/EQ, FCMP/GT, FSTS, FLDS, FLOAT, FTRC, FNEG, FABS, FLDI0, FLDI1, FDIV, FSQRT and FMAC, with inexact operands where one exists, and require the register unchanged. Red run recorded: the plain `fpscr |= 4` mutant survived the previous suite and fails group fpscr afterwards (`fpscr-ftrc-clear-flags`). The 20-09 workaround (rewrite of the flag field) was replaced by the plain or-assignment (same anchor, same digest). Pin tuple kept consistent: fpscr group minimum 12 to 25, literals 180 to 195.

## Known Stubs

None.

## Threat Flags

None. The lane compiles and runs only inside a temporary directory, with a 60 s child timeout and four workers; the corpus and the vector judge are never named or run (isolation control passes).

## Self-Check: PASSED

Commits 3bcf4df, 6933098, b111511 are ancestors of HEAD; tests/test_float_mutation_lane.py, tests/required-controls.json and the regression section are present.
