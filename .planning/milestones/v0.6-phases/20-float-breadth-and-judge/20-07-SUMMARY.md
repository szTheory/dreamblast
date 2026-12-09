---
phase: 20-float-breadth-and-judge
plan: "07"
subsystem: vector-judge
tags: [sh4, fpu, float-lane, judge, ledger, batch-a, ftrc, controls]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-02 frozen breadth predictions and census, 20-06 batch A Core forms
provides:
  - Eleven-rule breadth float rule table in the C judge with opcode and recorded-vector predicates (nan-pattern, extended nan-operand-or-result, ftrc-disagree)
  - Staged breadth ledger (46 judged, 0 pending, 3 refused) rebuilt only from the frozen predictions
  - judged_without_records refusal and four contract controls (controls=27), two lane controls (controls=7/7)
  - Control ledger entries and pin (389 entries) updated; first full check after the edit recorded as passed
  - 20-LANE-RESULT.md with the batch A section and verdict
affects: [20-08, 20-11, 20-13]
tech-stack:
  added: []
  patterns: [ledger as a pure function of frozen predictions and the batches landed, synthetic contract with an explicit control-form tuple]
key-files:
  created:
    - .planning/phases/20-float-breadth-and-judge/20-LANE-RESULT.md
  modified:
    - tests/vector_judge.c
    - tools/vectors.py
    - tests/fixtures/sh4/vector_float_ledger.json
    - tests/test_float_vectors.py
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "The ledger core_commit field of a breadth ledger carries the breadth freeze commit of the predictions"
  - "judged_without_records applies to breadth files when the predictions carry a breadth key (an earlier FPSCR-load file legitimately admits nothing), and to every judged file in the synthetic contract"
  - "Refused breadth files carry a reason naming the batch that judges them"
requirements-completed: []
duration: about 45 min
completed: 2026-12-05
status: complete
commits: 4
plan_head_before: 760a7fa7af9d5125c7e6589c4819d8024bf7b169
plan_head_after: 7bd5fd6cc9ec5c2c8707c64ea1f11eb745577b64
actuals:
  tokens: 40000
  tasks: 3
  commits: 4
---

# Phase 20 Plan 07: Batch A judging Summary

The ten batch A float forms are now compared bit for bit with admitted vectors, and the float lane reads `PASS: float_vectors files=46 admitted=1752 excluded=21248 pending=0 refused=3 controls=7/7 rejected`, equal to the line frozen before any Core edit, with the six FTRC positive-overflow records excluded under ftrc-disagree by id.

## What was built

- **Harness** (`tests/vector_judge.c`): the float rule enum and names follow the frozen breadth order. `nan-pattern` fires for FDIV, FSQRT and FMAC records whose recorded destination is a NaN other than H'7FBFFFFF; `nan-operand-or-result` now also covers FDIV (n, m), FSQRT (n) and FMAC (FR0, m, n) sources and the recorded destination; `ftrc-disagree` fires for FTRC records with a +INF or at-least-2^31 positive source whose recorded FPUL is not H'7FFFFFFF. All predicates read the opcode and the recorded vector only. Two reject controls print `CONTROL ftrc_wrong_fpul rejected` and `CONTROL fcmp_gt_wrong_t rejected`, each checked for reason and field.
- **Ledger** (`tools/vectors.py`, `vector_float_ledger.json`): breadth forms are data by batch with one constant naming the landed batches (A). The ledger is built from the breadth key of the predictions; batch B and C files are refused with a reason naming their batch. A judged breadth file with no admitted record is refused (`judged_without_records`), and the ledger totals are checked against the breadth stage numbers. The committed ledger equals the rebuilt one byte for byte.
- **Controls**: `tests/test_float_vectors.py` passes the synthetic two-form control tuple explicitly and adds four controls (`controls=27`). `tests/required-controls.json` replaces the two PASS lines and adds six CONTROL lines; the pin in `tools/verification.py` holds 389 entries.

## Results

| Check | Result |
|---|---|
| Lane (`judge --lane float --closure`) | `PASS: float_vectors files=46 admitted=1752 excluded=21248 pending=0 refused=3 controls=7/7 rejected`, every per-file and per-rule count equal to the prediction |
| `tests/test_float_vectors.py` | `PASS: float_vector_contract controls=27` |
| Integer judge hash | equal to `build-vectors/integer-judge.sha256` |
| Targeted ledger comparison (junit of the two float suites) | empty error list |
| Evidence contract, public group, tier contract | pass |
| Full `scripts/check.sh` | 60/60 tests passed, 45.6 s of test time; recorded as `FULL CHECK a-lane: PASSED` |

Verdict line of the lane record: `BATCH A LANE VERDICT: PASSED`.

## Deviations from Plan

None - plan executed as written. Two in-plan clarifications:

1. **[Plan reading] `judged_without_records` scope.** The plan says "a judged breadth file"; an earlier file (the FPSCR load with refused values) admits zero records and is legitimately judged. The check therefore applies to breadth files when the predictions carry a breadth key. The synthetic contract has no breadth key, so it applies to every judged file there. The real-ledger control edits an FSTS entry.
2. **[Plan reading] The `breadth_file_moved` control** runs against the committed ledger, predictions and manifest (an FTRC file moved from judged to refused), because the synthetic corpus has no breadth file; it is rejected as `count_drift`.

No Core, `include/`, pin file, guest or toolchain edit. No prediction was changed and no count was derived from a run.

## Known Stubs

None.

## Threat Flags

None. The planned mitigations hold: ledger rebuilt only from frozen predictions and compared byte for byte (T-20-24), the six disagreement records stay listed by id and uncompared (T-20-25), a judged file with no admitted record is refused with a control (T-20-26), and the lane record holds counts, names and indices only (T-20-27).

## Notes for later plans

- The requirement checkboxes for FPU-01 and FVEC-02 were already marked complete in the requirements file before this plan; FDIV, FSQRT and FMAC are still undecoded and unjudged, so this plan did not mark anything and the owner of the remaining batches should confirm those marks stand.
- The rule table and controls are used unchanged by plans 20-11 and 20-13; the landed-batch constant moves from A to A and B, then A, B and C.

## Self-Check: PASSED

Commits 458858f, ecbb550, bdc96d6 and 7bd5fd6 exist; the lane record and this file exist.
