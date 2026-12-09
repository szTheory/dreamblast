---
phase: 20-float-breadth-and-judge
plan: "16"
subsystem: documentation-closure
tags: [sh4, fpu, docs, closure, regression-sweep, line-check]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-15 determinism and source scan, DETERMINISM CHECK PASSED
provides:
  - public float documentation (README, verification guide, compiled guest guide) with counts copied from the lane record
  - LINE CHECK p20-final and REGRESSION CHECK final
  - 20-CLOSURE.md with one closure verdict
affects: []
tech-stack:
  added: []
  patterns: [numbers in public docs copied from the recorded lane output]
key-files:
  created:
    - .planning/phases/20-float-breadth-and-judge/20-CLOSURE.md
  modified:
    - README.md
    - docs/verification.md
    - docs/compiled-guest.md
    - .planning/phases/20-float-breadth-and-judge/20-LINE-RECORD.md
    - .planning/phases/20-float-breadth-and-judge/20-REGRESSION.md
key-decisions:
  - "Public docs state the flush rule (grid, from the manual's single worked example), cause/flag deviation, pair alignment, LDS FPSCR evidence, FTRC of NaN, pair-store refusal and the not-taken BT/S divergence as plain open items"
  - "No Core, header, recipe or fixture edit"
status: complete
commits: 3
plan_head_before: ac1a6f08a5e52d04209b1fd422b676569b0bfbbc
plan_head_after: 7f1f44b61c3c7378a25ccc48a19d0a41847407e5
actuals:
  tokens: 14000
  tasks: 3
  commits: 3
requirements-completed: [FVEC-05]
completed: 2026-12-05
---

# Phase 20 Plan 16: Documentation, final checks and closure Summary

The public documents now state the 16 executed single-precision forms, the arithmetic and FPU-disable rules, the 49-file lane figures (1,922 admitted, 22,578 excluded, none failing) as agreement with an emulator-generated subset, seven plainly stated open items and the unsupported list; the final line check and sweep pass and the phase closes on `PHASE 20 CLOSURE VERDICT: PASSED`.

## Verdict lines

```
LINE CHECK p20-final: WITHIN total=2767 limit=3050
REGRESSION CHECK final: PASSED
PHASE 20 CLOSURE VERDICT: PASSED
```

## Task commits

1. c99f86e docs: float scope, counts, open items and unqualified claims
2. 1315522 test: final line check and regression sweep
3. 7f1f44b docs: phase closure record

## Results (background, headless, serial)

- Serial Release, whole inventory: 62 of 62 in 50 s. `scripts/check.sh`: 62 of 62 in 52 s, fresh evidence validated.
- Sanitizer (address and undefined behavior): 5 of 5 float suites in 3.6 s, determinism group clean.
- Mutation lanes: 3 old lanes 3 of 3 (8 s); float lane `killed=21/21 self-controls=7/7` (3.4 s).
- Float lane `files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9`; integer judge hash equal.
- Core 2767 lines (limit 3050, stop 3150, warning 2835 not reached). No file under src/ or include/ changed; recipe-hashed files and headers identical to the Phase 19 state.
- Public hygiene, tier and scene contracts pass; stale refusal text count 0 (was 2).

## Deviations from Plan

None. (Inventory sentence unchanged at 62 suites: 45 portable, 17 local-toolchain.)

## Known Stubs

None.

## Threat Flags

None. Documentation and records only.

## Requirements

REQUIREMENTS.md already marked FPU-01, FPU-03, FPU-05, FPU-06, FVEC-02, FVEC-03 and FVEC-04 complete. FVEC-05 was Pending and is completed by this plan.

## Self-Check: PASSED

Commits c99f86e, 1315522 and 7f1f44b are ancestors of HEAD; 20-CLOSURE.md, 20-LINE-RECORD.md and 20-REGRESSION.md hold their single verdict lines.
