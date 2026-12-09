---
phase: 20-float-breadth-and-judge
plan: "04"
subsystem: float-verification
tags: [sh4, fpu, hard-gate, core-bound, suite-registration, flush-rule]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-01 evidence and model, 20-02 frozen predictions, 20-03 literals, sweep and pins, flush amendment
provides:
  - float_breadth_pins registered in the portable tier (60 suites, 43 portable, 17 local-toolchain)
  - Phase 20 stage table and projection validator in tests/test_core_bound.py
  - 20-GATE.md with GATE VERDICT PASSED
affects: [20-05, 20-08, 20-09, 20-10, 20-11, 20-13, 20-14, 20-16]
tech-stack:
  added: []
  patterns: [one integer rule for every line verdict, pending group printed on its own line ahead of the PASS line]
key-files:
  created:
    - .planning/phases/20-float-breadth-and-judge/20-GATE.md
  modified:
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - docs/verification.md
    - tests/test_core_bound.py
key-decisions:
  - "Gate records the flush rule as DECIDED-BY-MANUAL-EXAMPLE (grid), Core change in 20-10, flush-grid pending until then, Phase 19 after default superseded"
  - "Mutant design adds flush-after-rounding, killed by the manual-example literal; early set (fd-ignored, fd-slot-expevt) in 20-09, the rest in 20-14"
requirements-completed: [FPU-01, FPU-03, FPU-05, FVEC-02, FVEC-03, FVEC-04]
duration: about 25 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: 625736815f440c2a3a2cd0938e809e4ea76f901b
plan_head_after: bce4b2ce8998fd8a39b32a3ce2b45808b287b483
actuals:
  tokens: 21000
  tasks: 3
  commits: 3
---

# Phase 20 Plan 04: Hard gate, registration and line rule Summary

The breadth pin suite is a retained portable check, the Phase 20 line bound is a validated integer rule, and the gate record says PASSED. Nothing under src/ or include/ changed.

## Verdict lines

```
GATE VERDICT: PASSED
FLUSH-RULE: DECIDED-BY-MANUAL-EXAMPLE
PENDING: group=flush-grid literals=4 expected value is the grid reading, red until the Core adopts the rule; not counted as passed
PASS: float_breadth_pins rows=8 words=16 literals=176 sweep=3802 controls=12
PASS: core_bound lines=2569 stop=3150 warn=2835
PASS: tier_contract portable=43 local_toolchain=17 controls=12/12 rejected configure=portable:43 full:60
```

## What was built

- **Registration (Task 1).** ctest `float_breadth_pins` (timeout 60, `--group all --stage auto`), the required and portable arrays, the two hard-coded sets and the portable count (42 to 43) in the scene qualification test, and the inventory sentence (60 suites: 43 portable and 17 local-toolchain, equal to the registry). The `flush-grid` pending line prints as `PENDING:` before the suite's PASS line, so the PASS contract is unchanged.
- **Line rule (Task 2).** Phase 20 table `limit = 3150 - 100 - remaining` giving 2820, 2885, 2950, 3010, 3050, asserted; `--projection` for p20-a, p20-b and p20-c validates one `PROJECTION` line (total = stage total plus 165, 100 or 40; limit 3050). Seven new named controls (six planned plus a wrong-stage refusal). Phase 19 table, assertion and default-mode line unchanged.
- **Gate record (Task 3).** `20-GATE.md`: 13 checklist rows with command and observed result, flush-rule decision, mutant and anchor design (18 mutants with group, killer literals and landing plan, plus the lane controls), line projection (2569 + 230 + 100 = 2899 against 3150), four open items, one verdict.

## Suite results (all headless, bounded, run in the background or sub-second)

| Check | Result | Time |
|---|---|---|
| `scripts/check.sh` (full canonical check) | all 60 ctest suites passed, fresh evidence validated | about 50 s wall (ctest 47.8 s) |
| float_breadth_pins in ctest | Passed | 0.17 s |
| float_pins, core_bound, tier_contract, scene_qualification_contract, evidence_contract | Passed | 0.18 s, 0.05 s, 1.29 s, 0.06 s, 0.16 s |
| integer_vectors, float_vectors | Passed | 1.00 s, 0.31 s |
| integer judge hash diff against the stored baseline | exit 0 | a few seconds |
| model self-test, cross-check, predictions check | PASS (498 literals, 830 compared, files=13 admitted=801) | seconds |

## Deviations from Plan

**1. [Plan vs repo] FLUSH-RULE line shape**
- The plan's verify greps `^FLUSH-RULE: (OPEN|DECIDED-AFTER|DECIDED-BEFORE)$`. The binding amendment names the status `DECIDED-BY-MANUAL-EXAMPLE`, so the gate holds exactly one `FLUSH-RULE: DECIDED-BY-MANUAL-EXAMPLE` line and the plan's grep returns 0. Plans that grep that status need the same widening; no later plan does.

**2. [Judgment] Recipe-file untouched check base**
- `tools/float_guest.py` differs from the Phase 19 closing commit cc1191e by one Phase 19 review fix (4ab7877). The gate compares against 4ab7877 and records that no Phase 20 commit touched the recipe files.

**3. [Judgment] Eleven excluded files**
- The 11 double-precision files are counted by name pattern in the manifest and are not on disk; the gate describes them by pattern and count.

## Auth gates

None.

## Known Stubs

None. The `flush-grid` group is a declared pending group, not a stub.

## Threat Flags

None.

## Self-Check: PASSED

- 20-GATE.md exists; commits c80e12a, 5aabf48 and bce4b2c are ancestors of HEAD; measured commit count 3.
