---
phase: 20-float-breadth-and-judge
plan: "01"
subsystem: float-verification
tags: [sh4, fpu, binary32, exact-rational, evidence, manual]
requires:
  - phase: 19-float-state-and-tracer
    provides: exact-rational model (add, sub, mul), flush variants, GATE VERDICT PASSED
provides:
  - 20-EVIDENCE.md manual evidence record (forms, numerics, FD entry state, A5, route table, FLUSH-RULE, open items)
  - tools/float_model.py div, sqrt, fmac, fmac_double, from_int, ftrc, fneg, fabs, fcmp_eq, fcmp_gt, FLDI constants, third flush variant
  - tests/test_float_model.py 241 new hand-derived literals and 10 new named controls
affects: [20-02, 20-03, 20-05, 20-06]
tech-stack:
  added: []
  patterns: [expected values written before code with a recorded red run, sticky stand-in for an irrational square root]
key-files:
  created:
    - .planning/phases/20-float-breadth-and-judge/20-EVIDENCE.md
  modified:
    - tools/float_model.py
    - tests/test_float_model.py
key-decisions:
  - "FTRC of any NaN is H'80000000 and +INF and positive overflow are H'7FFFFFFF, from the manual table (supersedes the CONTEXT default)"
  - "FLUSH-RULE stays OPEN: the manual's worked FMUL example (underflow notice) matches neither implemented variant but matches a third, named grid"
  - "Division and square root have no flush edge (proved in the test comments); the edge literals live on multiply, fmac and the manual example"
requirements-completed: [FPU-01, FPU-03, FPU-05]
duration: 55 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: bbfde8822b8e2cfa5e8adb28626e172960d3b9c7
plan_head_after: cd1128118ef4b79f22f9880c0e2dcb3886008a8e
actuals:
  tokens: 16000
  tasks: 3
  commits: 3
---

# Phase 20 Plan 01: Evidence record and extended exact-rational model Summary

The manual evidence, an independent exact-rational model for the 13 remaining forms and 241 new hand-derived literals exist before any Core edit. src/ and include/ are untouched.

## Verdict lines

```
EVIDENCE STATUS: RECORDED
A5: CONFIRMED rows=8
FLUSH-RULE: OPEN
PASS: float_model literals=498 controls=14
```

## Accomplishments

- 20-EVIDENCE.md: 13 forms with patterns, operand roles and manual sections; FTRC, FDIV, FSQRT and FMAC special cases; the FD entry table for the plain and slot case with the F-prefix rule (H'FFFD excluded); A5 grep (8 rows); Core facts for the FD plan (TRAPA SPC is pc + 2 so FD differs; no TRAPA slot precedent because TRAPA is slot-illegal; profile fields `program` and `scene`; entry retires nothing and uses no budget; a second check site is needed for unrowed F-prefix words, gated to scene and program); route table; open items. The manual copy stayed in the session scratchpad.
- tools/float_model.py: the ten required functions plus FLDI0 and FLDI1; every rounding routine takes the flush variant; add, sub, mul and their signatures are unchanged. sqrt uses math.isqrt on a scaled integer (root of at least 26 bits) with a stand-in strictly inside (r, r+1). fmac makes one round_pack call; fmac_double is marked as the mutant oracle. No host float, struct or decimal.
- tests/test_float_model.py: literals went from 257 to 498 and controls from 4 to 14. New controls: ftrc_nan_default, fmac_two_roundings, sqrt_mode_swap, div_mode_swap, flush_variant_edge (two directions plus the own-variant pass), one_ulp for a division, a square root and a fmac, compare_order. The double-rounding literal separates fused H'28800000 from two roundings H'00000000; a second overflow literal (2 * max - max) separates them again.
- Every hand derivation agreed with the model and with the research values; no disagreement was found or edited away.

## Red run (literals before code)

With the literals in place and no model code, the model test file tests/test_float_model.py run with python3 and the isolated flag exited 1: `AttributeError: module 'float_model' has no attribute 'div'`. The model was written afterwards; the first full run passed.

## Suite results

| Check | Result | Time |
|---|---|---|
| the model test file tests/test_float_model.py run with python3 and the isolated flag | PASS literals=498 controls=14 | 0.03 s |
| `ctest --test-dir build -R '^(float_model\|float_pins\|vector_contract)'` (background) | 3 of 3 passed | 1.28 s total |
| `python3 -I tests/test_evidence_contract.py --group public` (background) | pass controls=3, exit 0 | about 1 s |
| `git diff --quiet HEAD -- src include` | clean | |
| manual copy or text file in the working tree | none | |

## Deviations from Plan

### Plan inconsistencies found and handled

**1. [Plan vs mathematics] No flush edge exists for division or square root**
- **Found during:** Task 3 literal derivation.
- **Issue:** the plan and its must-have ask for an edge literal for div, sqrt and fmac under both variants. For division the significand ratio of two normals just under 2^-126 is at most 1 - 1/(2^24 - 1), which is below 1 - 2^-24, under the lowest bound at which any variant rounds up to 2^-126, so no operand pair reaches the edge. For the square root the result is at least 2^-63.
- **Fix:** the test comments carry that proof; a near-edge division literal (H'00FFFFFE over H'3FFFFFFF) gives +0 in every variant and mode; the fmac edge exists and is reached two ways (addend, product); the multiply edge was already present. For sqrt the plan's own fallback applies.
- **Files:** tests/test_float_model.py. **Commit:** cd11281.

**2. [Rule 2 - missing evidence] Third flush variant added to the model**
- **Found during:** Task 1 (FLUSH-RULE re-read).
- **Issue:** the manual's underflow notice (section 6.7.1) gives FMUL H'00FFF000 * H'3F000800, nearest, DN=1, result H'00800000. The exact product is 2^-126 - 2^-150, a value that is exact at 24 bits and so flushes to +0 under both implemented variants. A rule that rounds on the denormal grid first and then flushes (named `grid`) gives H'00800000.
- **Fix:** `grid` was added to FLUSH_VARIANTS as an opt-in; the default stays `after`; literals pin all three variants on the manual example and on the fmac edge. FLUSH-RULE is recorded OPEN, not decided, because the evidence is one worked example inside an underflow-flag notice and a status change moves the Core default. **Decision needed from the owner or the next planner before Core batch B**: if the manual example is taken as authority, the Core and model default change from `after` to `grid` (one rounding-routine change), and the mul edge literal from Phase 19 (H'00800000 under `after`) would then need a second look (it also gives H'00800000 under `grid`, so it would not change).
- **Files:** tools/float_model.py, tests/test_float_model.py, 20-EVIDENCE.md. **Commits:** b9c705b, cd11281, 68fd2b7.

**3. [Order of commits] The test commit follows the model commit**
- Literals were written and run red first, as the project rule asks, but the red state was not committed; the model commit (green against the old test) precedes the test commit. The red run is recorded above.

## Auth gates

None.

## Known Stubs

None.

## Threat Flags

None. No new endpoint, file access or trust boundary; the manual text is not in the repository.

## Self-Check: PASSED

- 20-EVIDENCE.md, tools/float_model.py, tests/test_float_model.py exist.
- Commits 68fd2b7, b9c705b, cd11281 are ancestors of HEAD.
- Verdict lines present once each in 20-EVIDENCE.md and the suite line is printed by the test.
