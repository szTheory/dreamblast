---
phase: 17-integer-breadth
plan: "08"
subsystem: cpu
tags: [sh4, integer-breadth, gbr, vectors, budget]
requires:
  - phase: 17-07
    provides: B6 integer forms, pinned vectors and a measured budget gate
provides:
  - Fourteen B7 GBR forms with program-only decode and private reset state
  - Direct execution, memory-fault and older-profile refusal evidence
  - B7 input census, full vector judgment and measured B8-B9 budget projection
affects: [17-09, 17-10, 17-11, 18]
actuals:
  tokens: 17400
  tasks: 3
  commits: 2
plan_head_before: b45c4a7
plan_head_after: 39d1545
tech-stack:
  added: []
  patterns:
    - "B7 GBR transfers and memory forms share one program-only dispatch case and checked access helpers."
    - "A prepared family table and input census remain separate from execution judgment."
key-files:
  created:
    - .planning/phases/17-integer-breadth/17-08-SUMMARY.md
  modified:
    - .planning/phases/17-integer-breadth/17-ORACLES.md
    - .planning/phases/17-integer-breadth/17-BUDGET.md
    - tests/fixtures/sh4/vector_breadth.json
    - tests/fixtures/sh4/vector_ledger.json
    - src/db_cpu.c
    - src/db_internal.h
    - src/dreamblast.c
    - tests/vector_judge.c
    - tests/serial_capture.c
    - tests/test_system_probe.c
    - tests/test_vectors.py
    - tests/required-controls.json
    - tools/vectors.py
    - tools/verification.py
key-decisions:
  - "Correct the four immediate GBR logical names against Renesas Table 7.5 before Core changes; retain the frozen patterns and routes."
  - "Model GBR as per-machine private state and compare it as a modeled register in the vector judge."
  - "Keep all fourteen B7 forms on the offline-vector route; count only unaligned data accesses as input exclusions."
requirements-completed: [INT-01, INT-02, INT-03]
coverage:
  - id: B7-runtime
    description: "All fourteen B7 forms execute with the authored result, PC, memory and flag behavior, while diagnostic and scene profiles refuse them unchanged."
    requirement: INT-01
    verification:
      - kind: integration
        ref: "serial_capture breadth-b7 and exhaustive decode-set probe"
        status: pass
    human_judgment: false
  - id: B7-vectors
    description: "The input census and offline judge account for every B7 record and ordered memory access."
    requirement: INT-02
    verification:
      - kind: integration
        ref: "tools/vectors.py census, judge and breadth --breadth-stage B7"
        status: pass
    human_judgment: false
  - id: B7-release
    description: "Release and Clang sanitizer evidence pass within the Core budget and keep the Phase 18 reserve."
    requirement: INT-03
    verification:
      - kind: other
        ref: "Plan 17-08 full Release and sanitizer runs"
        status: pass
    human_judgment: false
completed: 2026-12-03
status: complete
---

# Phase 17 Plan 08: GBR Integer Forms

## Accomplishments

- Committed authored B7 operation expectations before changing Core. An official-manual check found that the frozen labels for the four `110011xx` immediate forms were rotated. Corrected them from Table 7.5: `TST.B` (`11001100`), `AND.B` (`11001101`), `XOR.B` (`11001110`) and `OR.B` (`11001111`). The patterns, routes and candidate count did not change. The pre-Core checkpoint is `d32dab9`.
- Added private GBR state with create, load and reset initialization. Added 14 program-only decode rows and one dispatch case for `LDC`/`STC`, their longword forms, six GBR displacement `MOV`s and four indexed byte logical forms. The public API is unchanged.
- Direct checks cover the 14 manual expectations, PC and retirement, unrelated registers and SR, sign extension, width-scaled addresses, ordered byte read-modify-write, TST read-only behavior, memory neighbors, transfer fault atomicity, reset and per-instance isolation. Diagnostic and scene profiles refuse all fourteen encodings without retirement or state change.
- The 14 input files contain 7,000 records: 4,965 admitted and 2,035 excluded, all by the existing `unaligned-data` rule. Full offline judgment passed 148 files with 56,397 admitted records, 17,603 counted exclusions, zero failures and no unjudged forms. The two declared manual-route files remain omitted from result judgment.
- Core size is 2,268 lines with 150 decoder rows and 72 dispatch cases. B7 added 61 net Core lines. The public API line count did not change.

## Budget and verification

- The current 22-form B8-B9 tail projects to 147 lines at the conservative B1 rate: 2,415 Core lines, or 2,465 with the 50-line reserve. The five selected unsupported routes remain frozen. After those stops the projection is 17 forms / 113 lines: 2,381 Core lines or 2,431 with reserve. `PREF` remains in scope. The B7 budget stage passes the 2,467 tripwire and 2,517 hard stop.
- The required-control ledger has 310 entries and raw-byte SHA-256 `3662839e1017adf88dd2645ab5fe14663d48b07d23a73a674efea2f9861bb59d`. Candidate inventory identity is `bb230d071c37dddca6fc3f8009f834145c2c9c48e4824ea3524d5e6279a230b5`; the pinned vector manifest SHA-256 remains `011a6fda1733827456598bc0b70bdebe4e656dc5abc9eb659bb3cd3bd0871adc`.
- Focused `serial_capture` and `vector_contract` CTest suites passed. The full Release run passed all 50 suites in 44.24 seconds; build identity is `dreamblast-0acf3b97a50b21f6d0a81fcd44ea99247721fc6d5501fe1f053342483a5a9656`.
- The full Clang sanitizer run passed all 50 suites in 75.34 seconds with no sanitizer diagnostics; build identity is `dreamblast-852e63b0735376621da5ac4653eeec43b3893bf9d93db956c696037037edcd9f`.
- The final source/evidence review found no significant implementation or evidence gaps. Renesas' [SH-4 Software Manual](https://www.renesas.com/en/document/mas/sh-4-software-manual) is cited with the exact B7 operation sections in `17-ORACLES.md`. The STC GBR pseudocode/table inconsistency is recorded there; the stated expectation follows its operation table and description, corroborated by the pinned corpus but not claimed as hardware truth.

## Issues resolved

- The first Release run caught the exhaustive decoder probe's stale row-count expectation (136). It was updated to 150, then Release and sanitizer were rerun successfully.
- The pre-implementation review corrected the four immediate GBR opcode labels before any B7 Core change. No vector route or admitted record changed.

## Next plan readiness

Plan 17-08 is complete. The measured B8-B9 projection retains the Phase 18 reserve and is within the Core hard stop. Continue with Plan 17-09 (B8) under the same line gate and preserved five-route stop policy; no user action is needed.

---
*Phase: 17-integer-breadth*
*Completed: 2026-12-03*
