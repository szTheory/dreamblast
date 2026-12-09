---
phase: 17-integer-breadth
plan: "02"
subsystem: cpu
tags: [sh4, integer-breadth, vectors, budget]
requires:
  - phase: 17-01
    provides: Frozen integer inventory, pinned baseline and ordered vector comparator
provides:
  - Seventeen B1 integer forms in the program profile with direct behavior and refusal coverage
  - Offline vector results for the expanded B1 candidate set
  - A live-checked post-B1 Core budget and continuation verdict
affects: [17-03, 17-04, 17-05, 17-06, 17-07, 17-08, 17-09, 17-10, 17-11]
actuals:
  tasks: 3
  implementation_commits: 1
plan_head_before: 38d8b062bf8b0872c43eb885cdf99b30d73a3fa0
plan_head_after: a36a03d92655a557f5a1c1fda30b8ff09cef58cf
tech-stack:
  added: []
  patterns:
    - "New B1 instructions use the existing checked memory, branch, stop and retirement paths; only direct program-profile RAM aliases are normalized."
key-files:
  created:
    - .planning/phases/17-integer-breadth/17-BUDGET.md
  modified:
    - src/db_cpu.c
    - tests/serial_capture.c
    - tests/fixtures/sh4/vector_ledger.json
    - tests/vector_judge.c
    - tests/required-controls.json
    - tools/vectors.py
    - tools/verification.py
requirements-completed: [INT-01, INT-02, INT-03]
coverage:
  - id: B1
    description: "All 17 forms have direct program-profile behavior or an explicit unsupported disposition, and prior profiles refuse the new program-only forms without mutation."
    requirement: INT-01
    verification:
      - kind: integration
        ref: "serial_capture breadth-b1 group"
        status: pass
      - kind: unit
        ref: "focused serial_capture and vector_contract"
        status: pass
    human_judgment: false
  - id: B2
    description: "The frozen vector set is judged offline with pinned admitted and excluded counts and no disagreements."
    requirement: INT-02
    verification:
      - kind: integration
        ref: "tools/vectors.py judge"
        status: pass
      - kind: integration
        ref: "tools/vectors.py breadth --breadth-stage B1 --breadth-budget"
        status: pass
    human_judgment: false
  - id: B3
    description: "The complete required Release and Clang sanitizer evidence passes with the current output ledger."
    requirement: INT-03
    verification:
      - kind: full-check
        ref: "scripts/check.sh (Release)"
        status: pass
      - kind: full-check
        ref: "scripts/check.sh (Clang sanitizers)"
        status: pass
    human_judgment: false
completed: 2026-12-03
status: complete
---

# Phase 17 Plan 02: B1 calls and memory

**B1 adds 17 program-only SH-4 integer forms, passes the full offline vector and required evidence checks, and leaves the conservative Phase 17 projection within both Core gates after the already-authorized unsupported stops.**

## Results

- Added 17 decoder rows and handlers in one green implementation commit. No public API or header changed; the Core grew by 113 net lines, from 1,770 to 1,883.
- Direct guest checks cover calls and returns, delayed conditional control flow, indexed and displacement memory, predecrement/postincrement timing, width/sign behavior, aliases, faults and unchanged state on refusal. Existing diagnostic and scene profiles continue to refuse the new program-only forms before mutation.
- Offline judgment passed 80 files: 25,909 records admitted, 14,091 excluded, zero failures and no unjudged records.
- Added `BT/S` to the existing taken self-branch exclusion rule alongside `BF/S`. The pinned BT/S file contains one taken self-branch and 499 admitted records. Classification uses the initial T bit, opcode and PC; the corpus window cannot expose the complete loop. The rule is supported by the cited Renesas SH-4 manual semantics and the frozen Phase 15 research note.
- Release and Clang sanitizer checks each passed all 50 required suites. Their fresh output evidence agrees on the 263-entry control ledger digest `461d534e767be843de262fcb0e705b4aea444be7351027a706137fcec2a2601c`. Measured full-check durations were 41.36 s and 68.76 s respectively.

## Core budget and continuation gate

- B1 density is 113 net Core lines / 17 forms = 6.65 lines per form. All growth is in `src/db_cpu.c`; the public header and other Core files retain their baseline sizes.
- Pricing every remaining form at this density puts B1–B5 at 2,203 lines, or 2,253 with the 50-line reserve. This passes the 2,467 Phase 17 tripwire and 2,517 hard stop.
- The raw B6–B9 tail projects to 2,496 lines, or 2,546 with reserve, so it exceeds both gates. Retaining the five existing tested-unsupported routes `MAC.L`, `MAC.W`, `SLEEP`, `LDC SGR` and `LDC.L SGR` reduces the projection to 2,463 lines, or 2,513 with reserve. That passes each gate by four lines. `PREF` remains in scope; no vector-backed family was converted into a stop.
- The live `--breadth-budget` command verifies source totals, row and handler counts, authorized stop routes, arithmetic and both continuation gates against the frozen baseline. B2 is permitted by this measured projection; subsequent plans must remeasure as specified.

## Source identity

- Pre-B1 Core baseline revision: `08e79fde00714d0375be34a9cf9cd1c4d0721e79`; baseline Core digest `f2f88e470dd7b7dc8a7dc253ec2c4c875150fad517986d1066d7578b13d7ce88`.
- Tested B1 implementation commit: `a36a03d` (`feat(17-02): implement B1 integer breadth`). The current 1,883-line Core digest is `cc40ee7d74b095788fe2318641f86074e78ef378acd6f6185a4a41ce9fe18eab`.
- The pinned vector manifest remains 233 files with aggregate digest `9f498d4f5dad693281c4b380c8ad8b23c4ccf87222f18e25488f9cda8c7fb253`.
- Required-control ledger: 263 entries, SHA-256 `461d534e767be843de262fcb0e705b4aea444be7351027a706137fcec2a2601c`.

## Verification

- Focused portable `serial_capture` and `vector_contract` checks — passed.
- `python3 -I tools/vectors.py judge --harness build-p17-02-2/db-vector-judge` — passed for all 80 files, with the counts above.
- `DREAMBLAST_BUILD_DIR=build-p17-02-3-release sh scripts/check.sh` — passed all 50 suites and fresh evidence validation.
- `DREAMBLAST_BUILD_DIR=build-p17-02-3-san sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON` — passed all 50 suites and fresh evidence validation.
- `python3 -I tools/vectors.py breadth --breadth-stage B1 --harness build-p17-02-3-release/db-vector-judge --breadth-budget .planning/phases/17-integer-breadth/17-BUDGET.md` — passed live source, census and projection gates.
- `git diff --check` — passed before the implementation commit.

## Commit and stop condition

- B1 code, registrations, vector evidence, required controls and measured budget were committed together as `a36a03d92655a557f5a1c1fda30b8ff09cef58cf`.
- No blocking stop remains for B2 under the recorded budget. The next planned work is Phase 17 Plan 03; this summary closes Plan 02 only.
