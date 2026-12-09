---
phase: 17-integer-breadth
plan: "03"
subsystem: cpu
tags: [sh4, integer-breadth, vectors, budget]
requires:
  - phase: 17-02
    provides: B1 program-profile forms, pinned vectors and measured Core budget
provides:
  - Twelve B2 compare and T forms in the program profile with direct behavior and older-profile refusal coverage
  - Offline vector results for the expanded B2 candidate set
  - A live-checked post-B2 Core budget and continuation verdict
affects: [17-04, 17-05, 17-06, 17-07, 17-08, 17-09, 17-10, 17-11]
actuals:
  tasks: 3
  implementation_commits: 1
plan_head_before: 37cffbd
plan_head_after: 7878cc8
tech-stack:
  added: []
  patterns:
    - "Signed SH-4 comparisons use sign-bit-biased unsigned comparisons, keeping the C implementation defined across targets."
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
  - "B2 manual expectations were committed before Core changes; all twelve rows remain program-only."
  - "The five existing tested-unsupported routes remain unchanged after the measured B2 cost."
requirements-completed: [INT-01, INT-02, INT-03]
coverage:
  - id: B2-runtime
    description: "All twelve forms execute against independent boundaries, preserve unrelated state, and refuse in diagnostic and scene profiles."
    requirement: INT-01
    verification:
      - kind: integration
        ref: "serial_capture breadth-b2 and decode-sets groups"
        status: pass
    human_judgment: false
  - id: B2-vectors
    description: "The expanded fetch-only corpus is judged with all required fetches and ordered data accesses checked."
    requirement: INT-02
    verification:
      - kind: integration
        ref: "tools/vectors.py judge; tools/vectors.py breadth --breadth-stage B2"
        status: pass
    human_judgment: false
  - id: B2-release
    description: "The control ledger, B2 budget gate and full required Release evidence pass."
    requirement: INT-03
    verification:
      - kind: full-check
        ref: "DREAMBLAST_BUILD_DIR=build-p17-03-3-release sh scripts/check.sh"
        status: pass
    human_judgment: false
completed: 2026-12-03
status: complete
---

# Phase 17 Plan 03: Compare and T

**B2 adds twelve program-only compare and T forms, passes direct and vector checks, and leaves the conservative Phase 17 projection below both Core gates.**

## Results

- Authored manual boundary cases for all twelve forms in `17-ORACLES.md` and committed them before editing Core (`37cffbd`). Cases cover signed and unsigned extrema, sign-extended immediate `0x80`, both entering T states, all four CMP/STR byte lanes, zero boundaries and unchanged SR Q/M bits.
- Added one program-only decoder row per form. Signed comparisons use a sign-bit transform before unsigned ordering; SR remains unchanged except for the separate T state where specified. The public API did not change.
- Direct `db_run` checks passed 33 program-profile cases. Diagnostic and scene profiles refused a canonical encoding for every B2 form with zero retirement and byte-for-byte unchanged machine and owned memory. The exhaustive decoder inventory now counts 92 rows, while the scene and diagnostic decode totals remain 30,018 and 14,865.
- All twelve B2 vector files contain 500 admitted records and no exclusions. The offline judge passed 92 files with 31,909 admitted records, 14,091 existing counted exclusions, zero failures and no unjudged forms.
- The post-B2 Core is 1,945 lines (175 net lines over the 1,770-line baseline), with 92 decode rows and 67 handler cases. B2 added 62 lines for 12 forms. The required-control ledger has 270 entries and is pinned to `e913db8e303fd1714c4cb6fb68d5236134e9080f0f1efd379a5301808ab59423`.

## Core budget and continuation gate

- Remaining B3–B5 work projects to 240 lines at the pinned B1 rate (113 lines / 17 forms), for a 2,185-line B1–B5 total or 2,235 with the 50-line Phase 18 reserve.
- Pricing the full B6–B9 tail at that rate gives 2,478 lines or 2,528 with reserve, which exceeds both gates by 11 lines. Keeping the five already-declared tested-unsupported routes yields a 2,445-line total or 2,495 with reserve. Both are 22 lines inside their gates. No candidate route changed; `PREF` remains in scope.
- The live B2 budget command verified the measured totals, pinned B1 density basis, frozen family counts and projection arithmetic. See `17-BUDGET.md` for the detailed per-file record.

## Source identity

- Pre-B1 Core baseline: revision `08e79fde00714d0375be34a9cf9cd1c4d0721e79`; digest `f2f88e470dd7b7dc8a7dc253ec2c4c875150fad517986d1066d7578b13d7ce88`.
- B2 implementation commit: `7878cc8` (`feat(17-03): implement B2 comparisons and T`). Current Core digest: `67aa6c890696efd6c084a2671abd7ec1d9f5735092584a6256b2ad8651ab7a42`.
- Required Release build identity: `dreamblast-b76a76566701efd4fa299974a92adc24d09cd7fdcd6d175930be6c2d91f2c686`.
- The vector corpus remains local to ignored build directories. No downloaded vectors, program source or binary were committed.

## Verification

- Focused portable `serial_capture` and `vector_contract` CTest suites — passed.
- `python3 -I tools/vectors.py breadth --breadth-stage B2 --harness build-p17-03-3-release/db-vector-judge --breadth-budget .planning/phases/17-integer-breadth/17-BUDGET.md` — passed.
- `python3 -I tools/vectors.py judge --harness build-p17-03-2/db-vector-judge` — passed for 92 files, 31,909 admitted and 14,091 excluded records, with zero failures.
- `DREAMBLAST_BUILD_DIR=build-p17-03-3-release sh scripts/check.sh` — passed all 50 required suites and fresh evidence validation in 39.36 seconds (38.16 seconds in tests).
- `git diff --check` and the 270-entry control-ledger pin check — passed.

## Commit and stop condition

- The B2 Core rows, direct behavior/refusal suite, exhaustive decode inventory, vector enrollment, required-control pin, budget record and live budget validation were committed together as `7878cc8` after the required Release run passed.
- No blocking stop remains for Plan 17-04. The next planned work is B3; the measured B2 budget keeps the Phase 17 reserve and hard stop in force.

---
*Phase: 17-integer-breadth*
*Completed: 2026-12-03*
