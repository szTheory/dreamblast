---
phase: 19-float-state-and-tracer
plan: "01"
subsystem: float-verification
tags: [sh4, fpu, binary32, exact-rational, pins]
requires: []
provides:
  - tools/float_model.py exact-rational binary32 add/sub/mul reference with FPSCR and bank helpers
  - tests/fixtures/sh4/float_pins.json decode-row, word and mutation-anchor pins
affects: [19-02, 19-03, 19-04, 19-08, 19-10, 19-12]
tech-stack:
  added: []
  patterns: [expected values written before code, hand-derived literals, pins compared against the parsed Core]
key-files:
  created:
    - tools/float_model.py
    - tests/test_float_model.py
    - tests/fixtures/sh4/float_pins.json
    - tests/test_float_pins.py
  modified:
    - CMakeLists.txt
    - tests/required-suites.json
    - docs/verification.md
    - tests/test_scene_qualification.py
key-decisions:
  - "Flush-after-rounding is the model default; flush-before is kept as a variant argument and differs only on one edge literal"
  - "Fixed-field rows pin the register field at bits 11..8 as n and bits 7..4 as m regardless of the manual's letter for it"
requirements-completed: [FPU-02, FPU-04, GUEST-01]
duration: 40 min
completed: 2026-12-05
status: complete
commits: 2
plan_head_before: 09e65bc9c05134383e0a4cc017a43a8a2ced56ab
plan_head_after: 165616d19e4bd984d8d24b546a208e354a92df93
actuals:
  tokens: 30000
  tasks: 2
  commits: 2
---

# Phase 19 Plan 01: Exact-rational float model and decode pins Summary

An independent Fraction-and-integer binary32 reference (FADD, FSUB, FMUL under round to nearest even and round toward zero, DN=1 flush, SH-4 NaN encoding) with a hand-derived self-test, plus pinned decode rows, instruction words and mutation anchors that later Core plans must match.

## Accomplishments

- tools/float_model.py: add, sub, mul, round_pack with an explicit flush variant (after, before), classify with the SH-4 signalling-NaN rule, FPSCR write mask and refusal predicate, FR/XF bank view. Imports no math, struct or decimal module and calls no host float.
- tests/test_float_model.py: `PASS: float_model literals=211 controls=4`. Every table literal carries a hand derivation. The four controls (one_ulp, rounding_mode, divergence under swapped modes, denormal under no input flush) are each rejected for their own reason. The first run agreed with all hand-derived literals.
- tests/fixtures/sh4/float_pins.json: 20 rows (tracer 4, moves 7, transfers 9) with n and m roles and assembly templates, stage and cumulative totals (158/165/174 rows; scene words 30802/32084/32708; program words 54168/55450/56074; diagnostic stays 14865), six instruction words, 45 mutation anchors (timer 10, paced 25, serial 10).
- tests/test_float_pins.py: `PASS: float_pins rows=20 anchors=45 words=6 controls=6`. `--stage none` and `--stage auto` pass now; `--stage tracer` fails by design until the Core rows exist.
- Registered float_model and float_pins as portable suites; inventory is 52 suites: 38 portable and 14 local-toolchain.

## Measured baseline

Existing row table: 154 rows; scene 30018, diagnostic 14865, program 53384 decoded words, measured with tools/vectors.py decode_rows and row_profile_coverage over src/db_cpu.c (the same three counts the system probe and serial capture suites assert).

## Verdicts

No gate verdict is produced by this plan. Core untouched: `git diff --quiet HEAD -- src include` holds.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Hard-coded inventory in tests/test_scene_qualification.py**
- **Found during:** Task 2 (registering the two suites)
- **Issue:** test_required_gui_free_suites_are_registered_once_with_timeouts holds its own copy of the required, portable lists and the portable count 36, so it failed after the registration.
- **Fix:** added float_model and float_pins to the expected required and portable sets and changed the portable count to 38.
- **Files modified:** tests/test_scene_qualification.py
- **Commit:** 165616d

**2. [Plan wording] Denormal literal strengthened**
- The plan's example `H'00400000 + H'3F800000 = H'3F800000` cannot distinguish a model with no input flush (1 plus 2^-127 rounds to 1.0 anyway). It is kept, and denormal plus denormal and denormal times 2.0 literals were added so the no_flush control fails by its own reason.

**3. [Plan wording] Stage totals include baseline digest**
- float_pins.json also pins an order-independent digest of the 154 existing rows so the stage check can prove "existing rows plus pinned rows and nothing else".

**Total deviations:** 1 auto-fixed (Rule 3), 2 clarifications. **Impact:** none on scope; src and include unchanged.

## Notes for later plans

- tests/test_float_pins.py requires tests/test_fpu_state.c to contain all six pinned words as hexadecimal literals once the stage is tracer or later (the swapped control H'F100 included).
- `--stage auto` follows the Core row count, so the registered ctest needs no CMake edit per plan.
- The `float_pins` anchor check reads src/db_fpu.c if it exists; a new Core file other than that name must be added to CORE_FILES.
- tests/test_harness.py was not run directly (it needs ctest-supplied arguments); the other inventory-reading Python suites run: tier_contract, evidence_contract, scene_qualification, host_check, linux_portable, compiled_qualification.

## Self-Check: PASSED

Files exist; commits ec30e4e and 165616d are ancestors of HEAD; float_model, float_pins (stage none and auto), tier_contract, evidence_contract public group all pass.
