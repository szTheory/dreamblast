---
phase: 17-integer-breadth
plan: "01"
subsystem: testing
tags: [sh4, vector-judge, ordered-access, instruction-census]
requires:
  - phase: 16-first-outside-program
    provides: Program-profile machine, private test bus and portable check
provides:
  - Frozen 109-form integer candidate inventory and pre-B1 line-budget gate
  - Ordered offline vector access comparator with fetch and malformed-trace controls
affects: [17-02, 17-03, 17-04, 17-05, 17-06, 17-07, 17-08, 17-09, 17-10, 17-11]
actuals:
  tokens: 28204
  tasks: 2
  commits: 2
plan_head_before: 08e79fde00714d0375be34a9cf9cd1c4d0721e79
plan_head_after: 1014c69e23c83756b71994d387b3142b7b33ea47
tech-stack:
  added: []
  patterns:
    - "Build expected memory classification from opcode fields and the record's initial registers; consume chronological oracle accesses through the same ordered comparison path used by vector judgment."
key-files:
  created:
    - tests/fixtures/sh4/vector_breadth.json
  modified:
    - tools/vectors.py
    - tests/test_vectors.py
    - tests/vector_judge.c
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "Freeze the live decode census and candidate identity before any Phase 17 Core edit; later decoder output cannot redefine the candidate set."
  - "Order data events by the corpus cycle records, which are one cycle after their instruction fetch; fetch values come from the opcode table, not the unreliable recorded fetch-value field."
  - "The current private bus returns uint32_t, so this integer judge accepts byte, word and long access sizes and rejects malformed sizes."
  - "Branch fetch classification follows only the taken conditional path and computes direct, indirect, return and exception targets from initial state."
requirements-completed: [INT-01, INT-02, INT-03]
coverage:
  - id: D1
    description: "The frozen census identifies all 109 forms and passes the pre-B1 line budget with the 50-line Phase 18 reserve."
    requirement: INT-01
    verification:
      - kind: integration
        ref: "tools/vectors.py breadth --breadth-stage pre-b1"
        status: pass
    human_judgment: false
  - id: D2
    description: "The offline judge checks ordered accesses and fetch addresses and rejects independent access, value, sequence, fetch and trace defects."
    requirement: INT-02
    verification:
      - kind: unit
        ref: "ctest vector_contract"
        status: pass
      - kind: integration
        ref: "tools/vectors.py judge"
        status: pass
    human_judgment: false
duration: not measured across resumed sessions
completed: 2026-12-03
status: complete
---

# Phase 17 Plan 01: Frozen integer inventory and ordered vector comparison

**The Phase 17 candidate set is frozen at 109 forms, its pre-B1 projection fits the 50-line reserve, and the offline judge now compares ordered memory events and exact fetch addresses before Core changes begin.**

## Performance

- **Duration:** Not measured across the resumed sessions.
- **Completed:** 2026-12-03.
- **Tasks:** 2.
- **Files modified:** 6 unique source/evidence files, plus this summary and project state.
- **Measured checks:** `vector_contract` completed in 0.64 s; the full portable check passed 36 suites in 36.95 s. The offline judge and frozen census checks each completed in under one second.
- **Core size:** 1,770 tracked lines across `src/` and `include/`; no Core source or header changed.

## Accomplishments

- Compared the live `db_rows` expansion against the judge's 35,988 decoded-word coverage. The census identifies 63 existing forms, 104 manifest-backed candidate forms, and five no-file forms, for 109 total. Batch counts are B1–B9 = 17, 12, 17, 12, 7, 8, 14, 13, 9.
- Froze candidate identity `f7f3c91508a21ffbf613e70e77a95f31313dcb3944f1eaf4ca384eb198f3cb69` and recorded the initial B1–B5 upper projection of 420 net lines. With 50 lines reserved, projected total is 2,240, below the 2,467 Phase 17 tripwire and 2,517 hard stop.
- Replaced the single-address classifier result with an ordered effective-access list. Added B1 displacement, indexed, predecrement, postincrement and PR longword shapes; added two-access MAC/TAS shapes; and expanded taken-path branch target classification.
- Added an authored four-instruction load-to-store probe plus two-read ordering coverage. Independent controls reject wrong address, width, read value propagation, write value, direction, reversed order, fetch address, invalid size and access-list overflow. Existing wrong-register, missing-access and extra-access controls remain.
- Kept the pinned baseline behavior: offline judgment passed 63 files with 21,041 admitted records, 10,459 excluded records and zero disagreements. The required control ledger is pinned at 252 entries.

## Source Identity

- Core baseline revision: `08e79fde00714d0375be34a9cf9cd1c4d0721e79`.
- Core file-set SHA-256: `f2f88e470dd7b7dc8a7dc253ec2c4c875150fad517986d1066d7578b13d7ce88`.
- Pinned vector manifest: 233 files, aggregate SHA-256 `9f498d4f5dad693281c4b380c8ad8b23c4ccf87222f18e25488f9cda8c7fb253`.
- Required-control ledger: 252 entries, SHA-256 `119842256553b47b5f8df1263fb55e99e104a2f47551c5253079857ff1ad8661`.

## Task Commits

1. **Task 17-01-1 — Freeze the live inventory and pre-B1 projection:** `07805b2`.
2. **Task 17-01-2 — Prove the ordered access judge:** `1014c69`.

## Verification

- `python3 -I tools/vectors.py verify` — passed for all 167 pinned local files, offline.
- `python3 -I tools/vectors.py breadth --breadth-stage pre-b1 --harness build-p17-01-2/db-vector-judge` — passed: 109 candidates, 63 existing forms, 104 candidate files, 35,988 decoded words and 1,770 Core lines; projected total with reserve 2,240.
- `ctest --test-dir build-p17-01-2 --output-on-failure --no-tests=error -R '^vector_contract$'` — passed.
- `python3 -I tools/vectors.py judge --harness build-p17-01-2/db-vector-judge` — passed: 63 files, 21,041 admitted, 10,459 excluded, zero failed, three existing negative controls rejected.
- `DREAMBLAST_BUILD_DIR=build-p17-01-2-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` — passed all 36 suites and fresh-evidence validation.
- `git diff -- src include` — empty; Phase 17 Core remains unchanged.

## Decisions and Deviations

- The data comparator treats cycle records as chronological observations rather than pairing cycle index with instruction index. Read events precede writes when both are represented in one cycle, matching read-modify-write order.
- The indirect branch and conditional branch checks use actual target semantics. BSR/BSRF/JSR update PR and branch; they do not write to the stack.
- No plan deviation or scope change. The existing 63-file exclusion totals remained stable.

## Stop Condition

None. The pre-B1 census, budget and ordered-comparator gates passed. Plan 17-02 may begin its B1 tracer and Core work.
