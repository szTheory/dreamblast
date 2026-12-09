---
phase: 17-integer-breadth
plan: "05"
subsystem: cpu
tags: [sh4, integer-breadth, shifts, rotates, vectors, budget]
requires:
  - phase: 17-04
    provides: B3 program-profile forms, pinned vectors and measured Core budget
provides:
  - Twelve B4 shift and rotate forms in the program profile with direct behavior and older-profile refusal checks
  - Offline vector results for the expanded B4 candidate set
  - A measured post-B4 Core budget and continuation verdict
affects: [17-06, 17-07, 17-08, 17-09, 17-10, 17-11, 18]
actuals:
  tokens: 10268
  tasks: 3
  implementation_commits: 1
plan_head_before: 39ecaa0
plan_head_after: 28d0495
tech-stack:
  added: []
  patterns:
    - "Arithmetic right shift and dynamic shift-by-32 behavior use unsigned bit operations; Core never depends on implementation-defined signed right shift."
key-files:
  created: []
  modified:
    - .planning/phases/17-integer-breadth/17-ORACLES.md
    - .planning/phases/17-integer-breadth/17-BUDGET.md
    - src/db_cpu.c
    - tests/serial_capture.c
    - tests/test_system_probe.c
    - tests/fixtures/sh4/vector_ledger.json
    - tests/test_vectors.py
    - tests/required-controls.json
    - tools/vectors.py
    - tools/verification.py
key-decisions:
  - "The manual oracle for all twelve B4 forms was committed before the Core change; all twelve keep their frozen offline-vector route."
  - "For SHAD, follow §9.83's pseudocode and operation text for Rm despite the Rn label in Table 7.6; a negative count with low five bits zero shifts arithmetically by 32."
  - "Keep the five previously selected tested-unsupported routes. The raw B6–B9 estimate now fits the 2,467 tripwire by three lines and the 2,517 hard stop with the 50-line Phase 18 reserve."
requirements-completed: [INT-01, INT-02, INT-03]
coverage:
  - id: B4-runtime
    description: "All twelve forms execute in the program profile, preserve unrelated state and refuse in diagnostic and scene profiles."
    requirement: INT-01
    verification:
      - kind: integration
        ref: "serial_capture breadth-b4 and decode-sets groups"
        status: pass
    human_judgment: false
  - id: B4-vectors
    description: "The expanded offline corpus is judged with required fetches and ordered memory accesses checked."
    requirement: INT-02
    verification:
      - kind: integration
        ref: "tools/vectors.py judge; tools/vectors.py breadth --breadth-stage B4"
        status: pass
    human_judgment: false
  - id: B4-release
    description: "The updated controls and control-ledger pin pass the full Release evidence path and measured budget gate."
    requirement: INT-03
    verification:
      - kind: other
        ref: "DREAMBLAST_BUILD_DIR=build-p17-05-3-release sh scripts/check.sh"
        status: pass
    human_judgment: false
completed: 2026-12-03
status: complete
---

# Phase 17 Plan 05: Shifts and Rotates

**B4 adds twelve program-only shifts and rotates, passes direct and offline-vector checks, and keeps the Phase 18 reserve under the Core limit.**

## Results

- Committed the manual oracle and B4 input census in `39ecaa0` before changing Core. The twelve frozen forms are all vector-backed; each of their 500-record files admitted all records, with no exclusions. The SHAD oracle documents the manual's Table 7.6 label discrepancy and why §9.83's repeated Rm operation text controls.
- Added twelve disjoint program-only decoder rows and one semantic handler. SHAD and SHAR use defined unsigned operations for arithmetic right shifts, including SHAD's negative shift-by-32 case. Direct `db_run` checks passed 24 authored cases, all twelve old-profile refusals and the whole-machine preservation assertions.
- The offline judge passed 121 files with 46,409 admitted records, 14,091 counted exclusions, zero failures and no unjudged forms. The B4 stage reports 121 rows, 49,061 program-profile decodes, and a 2,124-line Core.
- The required-control ledger now has 284 entries and raw-byte SHA-256 `f7cec0cd5cba36213f0f6871f2d2f63e00c3cfa6838b26325a6d7313634df15a`.

## Core budget and continuation gate

- Current Core is 2,124 lines, 354 above the frozen 1,770-line baseline, with 121 decoder rows and 69 dispatch labels. B4 added 76 net lines for twelve forms.
- B5's seven forms project to 47 lines at the pinned B1 rate, giving a B1–B5 total of 2,171 lines or 2,221 with the Phase 18 reserve.
- The raw B6–B9 tail projection is 2,464 lines or 2,514 with reserve, three lines under both gates. Keeping the five already selected tested-unsupported routes gives 2,431 lines or 2,481 with reserve, 36 lines inside each gate. No route changed; `PREF` remains in scope.
- The measured B4 budget action validated these totals and the frozen projection basis. See `17-BUDGET.md` for per-file counts.

## Source identity

- Pre-B1 Core baseline: revision `08e79fde00714d0375be34a9cf9cd1c4d0721e79`; digest `f2f88e470dd7b7dc8a7dc253ec2c4c875150fad517986d1066d7578b13d7ce88`.
- B4 manual-oracle commit: `39ecaa0` (`docs(17-05): prepare B4 evidence before Core`). Implementation and registration commit: `28d0495` (`feat(17-05): implement B4 shifts and rotates`).
- Current Core digest: `f3c167b741a66cc2d4589005fd172419bd4bb6e4185cf4d520d7fc7fdcdc4eec` across 2,124 lines.
- Required Release build identity: `dreamblast-2433e40395b54bbe631d59e54861a53e22df37bafdd2a999dae2e8d283210e02`. The final check completed in 39.49 seconds and validated fresh evidence.
- The vector corpus remains local to ignored build directories. No downloaded vectors or guest binaries were committed.

## Verification

- Portable `serial_capture`, `system_state_probe` and `vector_contract` CTest suites — passed 3/3. The first vector-contract attempt used a `db-vector-judge` binary built before the final SHAR handler edit; rebuilding that target and rerunning passed.
- Direct `breadth-b4` group — passed 24 cases and 434 checks; diagnostic and scene profiles refused all twelve forms without retirement or state changes.
- `python3 -I tools/vectors.py judge --harness build-p17-05-2/db-vector-judge` — passed 121 files, 46,409 admitted records and 14,091 exclusions.
- `python3 -I tools/vectors.py breadth --breadth-stage B4 --breadth-budget .planning/phases/17-integer-breadth/17-BUDGET.md --harness build-p17-05-3-release/db-vector-judge` — passed at 121 rows and 2,124 Core lines; the raw and post-stop projections remain inside their gates.
- `DREAMBLAST_BUILD_DIR=build-p17-05-3-release sh scripts/check.sh` — final run passed all 50 suites and fresh evidence validation in 39.49 seconds.
- `git diff --cached --check` and the final 284-entry control-ledger pin — passed.

## Issues resolved

- SHLL8 initially collided with SHLL2 because a one-register semantic switch dropped the low opcode byte. The one-register forms now use their full fixed low byte, while SHAD retains its two-register mask; all direct cases and exhaustive decode coverage pass.
- SHAD initially repeated two exact source fragments used as unique anchors by the earlier SHLD mutation lane. Distinct SHAD local names preserve that lane's target; the focused lane and Release suite pass.
- The first complete Release attempt exposed two B3-era required-output strings after the vector and decode totals grew. Updated those strings and the ledger pin; the final Release path passes.

## Next plan

Plan 17-05 is complete with no blocking stop. Continue with Plan 17-06, B5 multiply and MAC reads.

---
*Phase: 17-integer-breadth*
*Completed: 2026-12-03*
