---
phase: 17-integer-breadth
plan: "04"
subsystem: cpu
tags: [sh4, integer-breadth, vectors, budget]
requires:
  - phase: 17-03
    provides: B2 program-profile forms, pinned vectors and measured Core budget
provides:
  - Seventeen B3 arithmetic and logic forms in the program profile with direct behavior and older-profile refusal coverage
  - Offline vector results for the expanded B3 candidate set
  - A live-checked post-B3 Core budget and continuation verdict
affects: [17-05, 17-06, 17-07, 17-08, 17-09, 17-10, 17-11]
actuals:
  tokens: 13602
  tasks: 3
  implementation_commits: 2
plan_head_before: 65c9dd9
plan_head_after: 674d1a5
tech-stack:
  added: []
  patterns:
    - "SH-4 carry and borrow use widened unsigned intermediates; signed overflow is derived from bit patterns without signed overflow in C."
key-files:
  created:
    - .planning/phases/17-integer-breadth/17-ORACLES.md
  modified:
    - src/db_cpu.c
    - tests/serial_capture.c
    - tests/test_system_probe.c
    - tests/fixtures/sh4/vector_ledger.json
    - tests/required-controls.json
    - tests/test_vectors.py
    - tools/vectors.py
    - tools/verification.py
    - .planning/phases/17-integer-breadth/17-BUDGET.md
key-decisions:
  - "B3 manual expectations were committed before Core changes; all seventeen rows remain program-only."
  - "The five existing tested-unsupported routes remain unchanged after the measured B3 cost."
  - "The full raw tail remains one line over each gate; retain the five previously selected tested-unsupported routes and do not change any candidate route."
requirements-completed: [INT-01, INT-02, INT-03]
coverage:
  - id: B3-runtime
    description: "All seventeen forms execute against independent boundaries, preserve unrelated state, and refuse in diagnostic and scene profiles."
    requirement: INT-01
    verification:
      - kind: integration
        ref: "serial_capture breadth-b3 and decode-sets groups"
        status: pass
    human_judgment: false
  - id: B3-vectors
    description: "The expanded fetch-only corpus is judged with required fetches and ordered data accesses checked."
    requirement: INT-02
    verification:
      - kind: integration
        ref: "tools/vectors.py judge; tools/vectors.py breadth --breadth-stage B3"
        status: pass
    human_judgment: false
  - id: B3-release
    description: "The control ledger, B3 budget gate and full required Release evidence pass."
    requirement: INT-03
    verification:
      - kind: other
        ref: "DREAMBLAST_BUILD_DIR=build-p17-04-3-release sh scripts/check.sh"
        status: pass
    human_judgment: false
completed: 2026-12-03
status: complete
---

# Phase 17 Plan 04: Arithmetic and Logic

**B3 adds seventeen program-only arithmetic and logic forms, passes direct and vector checks, and keeps the post-stop Phase 17 projection inside both Core gates.**

## Results

- Authored and committed manual expectations for all seventeen forms in `17-ORACLES.md` before changing Core (`bf1915b`). The operation details are based on the [Renesas SH-4 Software Manual Rev. 6.00](https://www.renesas.com/en/document/mas/sh-4-software-manual?language=en), with sections and pages recorded next to each oracle.
- Added one program-only decode row for each form. Carry and borrow use widened unsigned arithmetic; signed overflow uses sign-bit formulas; logical immediates are zero-extended; unaffected T and SR storage is preserved.
- Direct `db_run` checks passed 36 authored B3 cases. Diagnostic and scene profiles refused an encoding of every new form without retiring an instruction or mutating machine state. The program, scene and diagnostic decode totals are 48,629, 30,018 and 14,865.
- All seventeen new vector files contain 500 admitted records and no exclusions. The offline judge passed 109 files with 40,409 admitted records, 14,091 counted exclusions, zero failures and no unjudged forms.
- The current Core is 2,048 lines, 278 above the frozen 1,770-line baseline, with 109 decode rows and 68 distinct dispatch handler cases. B3 added 103 net lines for 17 forms.

## Core budget and continuation gate

- Remaining B4–B5 work projects to 127 lines at the pinned B1 rate (113 lines / 17 forms), for a 2,175-line B1–B5 total or 2,225 with the 50-line Phase 18 reserve. Both remain below the 2,467 tripwire.
- Pricing the full B6–B9 tail at that rate gives 2,468 lines or 2,518 with reserve, one line above each gate. Keeping the five already-declared tested-unsupported routes yields 2,435 lines or 2,485 with reserve, 32 lines inside each gate. No route changed; `PREF` remains in scope.
- The live B3 budget command verified measured totals, the pinned density basis, frozen family counts and projection arithmetic. See `17-BUDGET.md` for the per-file record.

## Source identity

- Pre-B1 Core baseline: revision `08e79fde00714d0375be34a9cf9cd1c4d0721e79`; digest `f2f88e470dd7b7dc8a7dc253ec2c4c875150fad517986d1066d7578b13d7ce88`.
- B3 manual-oracle commit: `bf1915b` (`docs(17-04): prepare B3 evidence before Core`). B3 implementation and registration commit: `674d1a5` (`feat(17-04): implement B3 arithmetic and logic`).
- Current Core digest: `2f2205b2ae47e2896eaac6cae4612dd3a0ed4eb2cf18dc26a6286ecc28986a20` across 2,048 lines.
- Required Release build identity: `dreamblast-db57551d05eecfa5d652e59de711043b15e5ecacbd2f2950628cd0bab362dcc3`. Its control ledger has 277 entries and raw-byte SHA-256 `d6450d56248a615968ad6eae54b56be6b90cdfbd91bcf3fd586fc9e73b31bd32`.
- The vector corpus remains local to ignored build directories. No downloaded vectors, program source or binary were committed.

## Verification

- Focused portable `serial_capture`, `system_state_probe` and `vector_contract` CTest suites — passed.
- `python3 -I tools/vectors.py breadth --breadth-stage B3 --breadth-budget .planning/phases/17-integer-breadth/17-BUDGET.md --harness build-p17-04-3-release/db-vector-judge` — passed at 109 rows and 2,048 Core lines; the post-stop projection is 2,435 lines or 2,485 with reserve.
- `python3 -I tools/vectors.py judge --harness build-p17-04-3-release/db-vector-judge` — passed for 109 files, 40,409 admitted records and 14,091 excluded records.
- `DREAMBLAST_BUILD_DIR=build-p17-04-3-release sh scripts/check.sh` — passed all 50 required suites and fresh evidence validation in 39.97 seconds.
- The required-control ledger still expected the old `vector_contract` summary line (`38/38`) after the suite grew to `41/41`. The line and its digest pin were corrected, then the canonical Release check passed.
- `git diff --check` and the 277-entry control-ledger pin check — passed.

## Commit and stop condition

- The B3 Core rows, direct behavior/refusal suite, exhaustive decode inventory, vector enrollment, required-control pin and budget record were committed together as `674d1a5` after the required Release run passed.
- No blocking stop remains for Plan 17-05. The next planned work is B4 shifts and rotates; the post-stop projection preserves the Phase 18 reserve and remains inside both gates.

---
*Phase: 17-integer-breadth*
*Completed: 2026-12-03*
