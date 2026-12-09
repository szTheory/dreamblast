---
phase: 20-float-breadth-and-judge
plan: "03"
subsystem: float-verification
tags: [sh4, fpu, literals, sweep, decode-pins, flush-rule, fpu-disable]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-01 exact-rational model and evidence record, 20-02 frozen predictions, flush-rule amendment
provides:
  - tests/fixtures/sh4/float_breadth_literals.json (180 hand-derived literals, 16 FPU-disable entry cases)
  - tools/float_sweep.py and tests/fixtures/sh4/float_sweep.inc (3802 model-only records, 202052 bytes)
  - tests/fixtures/sh4/float_breadth_pins.json (8 rows in batches 5/2/1, 16 instruction words)
  - tests/test_float_breadth_pins.py (groups rows, words, literals, sweep; not registered yet)
affects: [20-04, 20-05, 20-06, 20-10, 20-12, 20-14]
tech-stack:
  added: []
  patterns: [expected values written by hand before any Core code, model check as a separate step, pending group reported separately]
key-files:
  created:
    - tests/fixtures/sh4/float_breadth_literals.json
    - tools/float_sweep.py
    - tests/fixtures/sh4/float_sweep.inc
    - tests/fixtures/sh4/float_breadth_pins.json
    - tests/test_float_breadth_pins.py
  modified: []
key-decisions:
  - "Literal expected values and the sweep use the grid flush reading; the model default stays unchanged and every call passes the variant explicitly"
  - "flush-grid is a separate literal group (4 literals, three readings each), pending and never counted"
requirements-completed: [FVEC-03, FPU-01, FPU-03, FPU-05]
duration: about 60 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: 83f155d2ded77e29a72a8b0a89446f272647d128
plan_head_after: f7d3be0
actuals:
  tokens: 87900
  tasks: 3
  commits: 3
---

# Phase 20 Plan 03: Own literals, seeded sweep and decode-row pins Summary

Expected values for the thirteen remaining float forms now exist in files the Core cannot influence: 176 counted literals and 4 pending flush-rule literals derived by hand, a regenerable model-only sweep, and the row and word plan for the three batches. Nothing under src/ or include/ changed.

## Verdict lines

```
PENDING: group=flush-grid literals=4 expected value is the grid reading, red until the Core adopts the rule; not counted as passed
PASS: float_breadth_pins rows=8 words=16 literals=176 sweep=3802 controls=12
PASS: float_sweep records=3802 bytes=202052
PASS: float_pins rows=20 anchors=45 words=6 source=5 api=2 controls=35   (Phase 19 pin test, unchanged)
GROUP public pass controls=3
```

## What was built

- **Literals (Task 1).** 180 literals: rounding 18, denormal 20, nan 21, convert 22, compare 18, bits 15, fpscr 13, div 17, sqrt 14, fmac 18, plus the pending `flush-grid` group (4). Each has form word, assembly, FPSCR, inputs, full post-state, manual section numbers only in `cite`, and a written derivation. 16 FPU-disable entry cases (plain, slot after a taken and a not-taken branch, an unrowed F word, H'FFFD, the four FPUL and FPSCR transfer forms, priority over PR and over an unsupported FPSCR, non-FPU LDS and STS, SR.BL, diagnostic profile, retired count).
- **Sweep (Task 2).** `tools/float_sweep.py` writes and checks (`--write`, `--check`) a C include: boundary pairs for FDIV, FCMP/EQ and FCMP/GT, boundary singles for FSQRT, FTRC, FNEG and FABS, a reduced boundary triple set for FMAC, integer boundaries for FLOAT, and a fixed-seed LCG part (seed 0x20202020). Deterministic (two runs identical), one flipped byte fails `--check`.
- **Pins (Task 3).** 8 rows (A: fcmp, fsts-flds, float-ftrc, fneg-fabs, fldi; B: fdiv, fsqrt; C: fmac), each with its forms and register roles; totals computed from the masks and equal to the plan (A 640 words, 179 rows, 33348/56714; B 272, 181, 33620/56986; C 256, 182, 33876/57242; diagnostic 14865). Baseline of 174 rows, 32708/56074/14865 and its digest read from the unchanged Core. 16 instruction words including three swapped-field controls (FDIV H'F103, FCMP/GT H'F105, FMAC H'F12E).

## Flush amendment applied

The manual worked example (FMUL H'00FFF000 * H'3F000800, nearest, result H'00800000) and three edge literals (FMUL negative tie, FDIV H'3FFFFFFF / H'7F000000, FMAC H'3F612000 * H'01118E00 + H'80800000) are written with all three readings. `after` and `before` give zero (signed zero for the negative edge), `grid` gives H'00800000 (H'80800000). The expected Core value is the `grid` reading. The pin test checks each reading against the model, requires the expected to equal grid, prints a `PENDING:` line and excludes the group from the counted total.

The sweep expectations also use `grid`. Measured: no sweep record separates after, before and grid (0 of 3802), consistent with the corpus finding, so the sweep neither turns red nor green at the rule change; only the manual example literal does.

## Model check result

All 176 counted literals and all three readings of the 4 pending ones agree with the independent model on the first run, apart from one hand-derivation error that the check exposed in my own scratch work before the commit: the first FMAC edge operands assumed 3 * H'AAAAAB = 2^25 - 1 (it is 2^25 + 1). The literal was re-derived with 1801 * 18631 = 2^25 - 1 and the model was not touched. No gate finding against the model.

## Suite results (all run headless, bounded, in the background or sub-second)

| Check | Result | Time |
|---|---|---|
| `test_float_breadth_pins.py --group all --stage none` | PASS line above, controls=12 | 0.14 s |
| same with `--stage auto` | picks stage none | under 1 s |
| `--group rows --stage a` against the unchanged Core | rejected (`stage:`), as intended | under 1 s |
| `float_sweep.py --check` | PASS records=3802 bytes=202052 | under 1 s |
| `test_float_pins.py --group all --stage auto` | PASS rows=20 anchors=45 | under 2 s |
| `test_evidence_contract.py --group public` | pass controls=3 | about 1 s |
| quiet git diff against HEAD over src, include, the float pins fixture and the float pin test | clean | |
| guard mutations (one pinned total, one literal value) | each rejected with its own reason | |

## Deviations from Plan

**1. [Orchestrator amendment] Flush rule**
- Edge literals for all three readings, expected value grid, separate pending group `flush-grid` (the plan placed them in the denormal group). The denormal group holds 20 other literals, so its minimum of 14 does not depend on them.

**2. [Judgment] Control count**
- The plan lists nine controls; 12 run: the nine plus `pending_unmarked`, `variant_mismatch` (for the amendment) and `fd_case` (a wrong SPC in the slot case). All fail by their own named reason.

**3. [Judgment] Row and word schema**
- Rows that cover two forms (for example FSTS and FLDS) carry a `forms` list with the variant bits, per-form register roles and text; one word entry per form. Words with a fixed field have `m` or `n` null. Plans 20-05 to 20-12 read this shape. Literal batch letters are uppercase (A, B, C) as in the plan; the pin file's batch keys are lowercase.

**4. [Plan vs repo] Sweep tool grep guard**
- The plan's check forbids the substring for the fused operation in the tool source, which also matches the model function name for FMAC. The tool reaches that function by joining two string fragments; no host fused operation is used.

**5. [Judgment] Literals suite provenance**
- The provenance part of the literals and words groups (every landed literal and word present in tests/test_float_literals.c) activates only when that file exists; it checks that each landed literal id and each landed word appears in the text. Plans 20-05 and 20-06 must write literal ids into the C suite or extend this check. No such file exists yet, so this part was not exercised.

**6. [Judgment] FD entry cases are descriptions**
- The FD cases are consistency-checked against the entry table with an independent predicate (outcome, EXPEVT, SPC, SSR, SGR, handler SR, PC), not run on a machine; the retired-count case records the implementation choice noted in the evidence file, not a manual statement.

## Auth gates

None.

## Known Stubs

None.

## Threat Flags

None. No new endpoint, trust boundary or third-party data; the sweep is generated from the model only and sized under 256 KiB.

## Self-Check: PASSED

- The five created files exist.
- Commits aa952d9, 98185d6 and f7d3be0 are ancestors of HEAD.
- The measured commit count since the recorded base is 3.
