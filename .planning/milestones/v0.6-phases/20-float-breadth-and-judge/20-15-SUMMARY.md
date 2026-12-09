---
phase: 20-float-breadth-and-judge
plan: "15"
subsystem: verification-determinism
tags: [sh4, fpu, determinism, split-budgets, reset, interleaved-instances, source-scan, mutable-state, mutation-lane]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-14 full mutation lane (20 mutants, 28 ledger lines, pin 422) and LANE CHECK full PASSED
provides:
  - group determinism in the literals suite: split budgets, steps, FD edges, reset, two interleaved instances, one-bit comparison controls
  - group source in the breadth pins: host-float token scan (4 injection controls) and mutable-state scan check_state (3 must-fail, 4 must-pass, baseline clean)
  - lane mutant fd-entry-consumes-budget (21 mutants, anchors=21, 29 ledger lines, pin 423)
affects: [20-16]
tech-stack:
  added: []
  patterns: [whole-state named-field comparison returning the first differing field, host events as retired-count boundaries shared by every schedule, comment and literal stripping brace-context scanner for const-qualified objects]
key-files:
  created: []
  modified:
    - tests/test_float_literals.c
    - tests/test_float_breadth_pins.py
    - tests/test_float_mutation_lane.py
    - tests/required-controls.json
    - tools/verification.py
    - .planning/phases/20-float-breadth-and-judge/20-REGRESSION.md
key-decisions:
  - "The determinism mutant is expressible: `++result.retired;` after the FPU-disable entry line; the lane holds 21 mutants (plan said 20 including it, 20-14 already holds 20)"
  - "The program profile has no LDC or RTE, so the host sets SR.FD at a fixed retired count that every schedule includes as a boundary; the handler there is a loop"
  - "The Core refuses an FPSCR without DN, so the program changes the rounding mode only; the denormal-flush change of the plan is not expressible"
requirements-completed: [FPU-06]
duration: about 55 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: 7293d034c500df76cf4a6b309b726282df8114b0
plan_head_after: 6e11eb0e6fe6c58f24bdf6285be508b5a3499f7b
actuals:
  tokens: 36000
  tasks: 3
  commits: 3
---

# Phase 20 Plan 15: Determinism and source scan Summary

The float core gives the same machine state however the host slices, resets or interleaves it (split budgets 1, 3, 7, N-1, steps, both FD edges, reset, two instances on different work), and a scan proves the Core text holds no host float token and no mutable file-scope or static object.

## Verdict lines

```
PASS: float_literals groups=1 literals=92                      (--group determinism, Release flags and sanitizer build)
source baseline clean
PASS: float_breadth_pins group=source source=5 constants=4 controls=11
PASS: float_breadth_pins group=anchors anchors=21 controls=4
PASS: float_breadth_pins rows=8 words=16 literals=195 sweep=3802 anchors=21 source=5 controls=28
MUTANT fd-entry-consumes-budget killed by group determinism
PASS: float_mutation_lane baseline=pass killed=21/21 self-controls=7/7
DETERMINISM CHECK: PASSED
```

## Task commits

1. ec5c6bb determinism group
2. 3961ec9 source group, check_state, lane mutant, ledger and pin
3. 6e11eb0 regression record

## Results

- Determinism: both profiles, both programs (the second starts toward zero with its operand table permuted). 10 split schedules each equal to the single run; 3 reset variants (after a full run, after half a run, reset plus reload); 3 interleavings with slices (5,11), (11,5), (1,7) with a mid-point compare against each instance's own run; a control that the two references differ; one-bit controls for fr[3], FPSCR, retired, SPC, a general register, a bank register, FPUL and a RAM bit, each reported with the exact field name; a schedule one instruction short reported different. A presence control proves every one of the 13 breadth forms and the earlier forms are emitted before the fault.
- A first run that passes was expected. Red demonstration on a scratch copy of the Core with a `static` counter in `fpu_add`: `FAIL group=determinism case=determinism-reset-and-reload profile=program line=1384: the states differ in fr[0]`. The lane mutant first fails with `FAIL group=determinism case=determinism-program profile=scene line=1128: result.cumulative_retired == (uint64_t)r->done + chunk`.
- Tests, all background: five-suite ctest 5 of 5 in 4.2 s (lane 3.40 s, literals 0.20 s); sanitizer build 4 of 4 and the determinism group clean (3 s build, 4 s run); ledger comparison against the real lane output `[]` with 29 entries; `GROUP public pass controls=3`; `scripts/check.sh` 62 of 62 passed in 51 s.
- No file under src/ or include/ changed; Core line count unchanged (limit 3050 not approached); no regression sweep needed.

## Deviations from Plan

**1. [Instruction vs plan arithmetic] Mutant totals 21, not 20.** Plan 20-14 left the lane at 20 mutants (28 ledger lines, pin 422); adding the determinism mutant gives `killed=21/21`, `anchors=21`, 29 ledger entries and pin 423, adapted in the lane table, the ANCHOR_DIGESTS pin, the two ledger edits and LEDGER_PINS together and proved by the ledger-versus-real-output comparison.

**2. [Rule 1 - plan assumption] No denormal-flush change.** The Core refuses an FPSCR without DN (`fpscr_supported`), so a program cannot change the flush mode. The program changes the rounding mode twice (nearest, toward zero, nearest) with DN set; denormal operands are in the table.

**3. [Rule 3 - profile limit] Program profile has no LDC, STC, LDC SSR or RTE.** There the host sets SR.FD with a private write at a fixed retired count (a host input shared by every schedule as a run boundary) and the handler is a loop, so the return from the handler is only exercised in the scene profile. Documented in the group's comment.

**4. [Plan wording] Source scan failure format.** The failure text is `FAIL group=source file=... token=...` and `FAIL group=source state file=... line=... declaration=...`, carried in the assertion message like the other pin groups; the group raises, it does not print a separate line.

## Known Stubs

None.

## Threat Flags

None. No network, no new endpoints, no file writes outside the scratch area; the red demonstration copy of the Core lived in the scratch area only.

## Requirements

FPU-06 (identical results and state across split budgets, reset and two interleaved instances; no global state or host floating-point mode) is completed by this plan: determinism group plus the source group. FVEC-04 was already marked complete by earlier plans; nothing further for it here beyond the added mutant.

## Self-Check: PASSED

Commits ec5c6bb, 3961ec9, 6e11eb0 are ancestors of HEAD; tests/test_float_literals.c, tests/test_float_breadth_pins.py, tests/test_float_mutation_lane.py, tests/required-controls.json, tools/verification.py and the regression section are present.
