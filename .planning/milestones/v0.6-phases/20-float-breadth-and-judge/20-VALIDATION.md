---
phase: "20"
slug: "float-breadth-and-judge"
status: verified
nyquist_compliant: true
wave_0_complete: true
created: "2026-12-05"
method: manual
---

# Phase 20 — Validation Strategy

Written by plan 21-01 as a retroactive audit. Method: manual. No suite was re-run for this record; every observed result below is copied from the Phase 20 closure record (20-CLOSURE.md), the hard-gate record (20-GATE.md) or the phase verification report (20-VERIFICATION.md), each of which ends in a passed verdict. The agreement is with an emulator-generated vector subset, never hardware accuracy.

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest over C probes and `python3 -I` tests; no third-party framework |
| **Config file** | CMakeLists.txt; tests/required-suites.json |
| **Quick run command** | `ctest --test-dir build -R 'fpu_state|float_literals|float_vectors|float_model|float_pins|float_breadth_pins'` |
| **Full suite command** | `scripts/check.sh` (Release), then the sanitizer build serially |
| **Recorded runtime** | 62 of 62 passed in 50 s and 52 s (closure record) |

## Sampling Rate

- **After every task commit:** cheap model, pin and hash checks, then the quick set
- **After every plan wave:** portable tier, the three mutation lanes, the float vector judge
- **Before verify-work:** full suite green, Core line count against the stop (2,767 of a 3,050 phase limit and the 3,150 default stop)
- **Native checks:** background only

## Per-Task Verification Map

| Requirement | Test Type | Automated Command | Observed result | File Exists | Status |
|-------------|-----------|-------------------|-----------------|-------------|--------|
| FPU-01 | private C unit, literals, corpus lane | `ctest --test-dir build -j1` (fpu_state, float_literals, float_vectors) | 62 of 62 passed; float lane judges all 49 files | yes | green |
| FPU-03 | model self-test and literal groups | `python3 -I tests/test_float_model.py`; `db-float-literals --group rounding` / `denormal` / `nan` / `convert` / `fmac` / `flush-grid` | `PASS: float_model literals=498 controls=14`; groups pass with literals 36, 40, 42, 44, 84, 8 | yes | green |
| FPU-05 | literal group and gate record | `db-float-literals --group fd-exception`; 20-GATE.md rows 6 and 7 | `PASS: float_literals groups=1 literals=32`; gate record written before any Core edit | yes | green |
| FPU-06 | determinism and source groups | `db-float-literals --group determinism` (Release and sanitizer); `python3 -I tests/test_float_breadth_pins.py --group all --stage auto` | `PASS: float_literals groups=1 literals=92` in both; `PASS: float_breadth_pins rows=8 words=16 literals=195 sweep=3802 anchors=21 source=5 controls=28` | yes | green |
| FVEC-02 | corpus lane judge with ledger | `python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build/db-vector-judge` | `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected` | yes | green |
| FVEC-03 | own literals and sweep | `build/db-float-literals`; `python3 -I tests/test_float_pins.py --group all --stage auto` | `PASS: float_literals groups=17 literals=8306`; `PASS: float_pins rows=20 anchors=45 words=6 source=5 api=2 controls=36` | yes | green |
| FVEC-04 | named mutants | `ctest --test-dir build -R '^float_mutation_lane$' -V` | `PASS: float_mutation_lane baseline=pass killed=21/21 self-controls=7/7` | yes | green |
| FVEC-05 | public documentation and open items | `python3 -I tests/test_evidence_contract.py --group public` and the whole contract | `GROUP public pass controls=3`; whole contract exit 0; stale text count 0 | yes | green |

## Wave 0 Requirements

No separate wave-zero list was recorded for this phase; the closure record shows the equivalent items in place: the expected-value literals were written before any Core edit (20-GATE.md, commit-order check), the model and the census were committed before the Core rows, and the pin, mutation and public-hygiene suites exist and pass.

## Manual-Only Verifications

None. Native lanes run in the background only.

## Known gaps carried to the next phase

The Linux portable run did not exist for this phase's final source when this phase closed. The first Linux run of the next phase (21-01) executed all 45 portable suites at a later reference and found one failing suite, a GCC-only warning in the text of three mutant replacements in the float mutation lane table (a test defect, fixed in that plan); the Core was not at fault. The final-reference Linux run is still to come.

## Validation Sign-Off

- [x] Every requirement row cites a command and an observed result
- [x] Negative controls fail by named reason (mutation lane 21 of 21 killed, 7 of 7 self-controls; ledger and pin controls)
- [x] `nyquist_compliant: true` set after the closure record's passed verdict
