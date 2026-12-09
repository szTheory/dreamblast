---
phase: 17-integer-breadth
plan: "06"
subsystem: cpu
tags: [sh4, integer-breadth, multiply, mac-registers, vectors, budget]
requires:
  - phase: 17-05
    provides: B4 program-profile forms, pinned vectors and measured Core budget
provides:
  - Seven B5 program-only multiply and MAC-read forms with private MACH/MACL state
  - Direct behavior and old-profile refusal evidence for all seven forms
  - Five result-judged B5 multiply files and two manual-routed STS files
  - Updated decoder/control pins and a measured B5 Core budget
affects: [17-07, 17-08, 17-09, 17-10, 17-11, 18]
actuals:
  tokens: 9484
  tasks: 3
  implementation_commits: 1
plan_head_before: 6b33d33
plan_head_after: b86e3ff
tech-stack:
  added: []
  patterns:
    - "Signed multiply operands are extended with explicit unsigned-bit tests, keeping C17 multiplication defined."
    - "Manual-route vector files retain input census and decode coverage while staying out of the result ledger."
key-files:
  created: []
  modified:
    - .planning/phases/17-integer-breadth/17-ORACLES.md
    - .planning/phases/17-integer-breadth/17-BUDGET.md
    - src/db_cpu.c
    - src/db_internal.h
    - src/dreamblast.c
    - tests/serial_capture.c
    - tests/vector_judge.c
    - tests/test_system_probe.c
    - tests/test_vectors.py
    - tests/fixtures/sh4/vector_breadth.json
    - tests/fixtures/sh4/vector_ledger.json
    - tests/required-controls.json
    - tools/vectors.py
    - tools/verification.py
key-decisions:
  - "Keep all seven B5 forms in the program profile. Route STS MACH and STS MACL through their manual oracle because every pinned result record selects the opposite MAC half after accounting for the following ADD R1,R1."
  - "Keep the two STS files' 500-record input census, but exclude their result values from the judged ledger; do not add exclusion rules."
  - "Keep the existing five tested-unsupported routes. The raw remaining tail and the tail after those routes both retain the Phase 18 reserve."
requirements-completed: [INT-01, INT-02, INT-03]
coverage:
  - id: B5-runtime
    description: "All seven B5 forms execute in the program profile, and the diagnostic and scene profiles refuse them without retirement or state change."
    requirement: INT-01
    verification:
      - kind: integration
        ref: "serial_capture breadth-b5 and decode-sets groups"
        status: pass
    human_judgment: false
  - id: B5-vectors
    description: "Five multiply files pass result judgment; two unreliable STS files retain input census and are checked against the cited manual oracle."
    requirement: INT-02
    verification:
      - kind: integration
        ref: "tools/vectors.py judge; B5 prepared-record and input-census validation"
        status: pass
    human_judgment: false
  - id: B5-release
    description: "Required controls, fresh Release evidence and the Phase 17 line budget pass with the reserve intact."
    requirement: INT-03
    verification:
      - kind: other
        ref: "DREAMBLAST_BUILD_DIR=build-p17-06-3-release sh scripts/check.sh"
        status: pass
      - kind: other
        ref: "tools/vectors.py breadth --breadth-stage B5 --breadth-budget .planning/phases/17-integer-breadth/17-BUDGET.md"
        status: pass
    human_judgment: false
completed: 2026-12-03
status: complete
---

# Phase 17 Plan 06: Multiply and MAC Reads

**B5 adds five multiply operations and two MAC-register reads with manual oracles for two result files whose expected values reverse MACH and MACL.**

## Results

- Committed the manual expectations and input-only census before changing Core (`4f9c1de`, `6b33d33`). Added seven disjoint program-only rows, private 32-bit MACH/MACL state, explicit initialization/reset behavior, vector-state comparison and direct guest checks. The B5 group passes eight authored cases and 302 checks; older diagnostic and scene profiles refuse all seven forms.
- The five multiply vector files pass all 500 records each. Both `STS` files contain 500 admitted inputs, but after accounting for the recorded `ADD R1,R1` when STS targets R1, 0/500 results per file match the manual-selected MAC half and 500/500 match the opposite half. The Renesas manual identifies the correct source register. Both files remain in the input census and outside the result-judged ledger; no exclusion rule was added.
- The full offline judge passes 126 files with 48,909 admitted records, 14,091 counted exclusions, zero failures and no unjudged forms. The explicit manual-route output accounts for the two STS files.
- The Core is 2,168 lines with 128 decoder rows and 70 distinct dispatch handler cases. The current Core digest is `1d1628ce73d8c964d8f4258a9335cc5e5331a77b61d48594bc651defeb9782`.

## Budget and verification

- B5 added 44 lines over seven forms. The raw remaining B6–B9 estimate is 2,461 lines or 2,511 with the Phase 18 reserve, six lines inside both the 2,467 tripwire and 2,517 hard stop. Retaining the five existing unsupported routes gives 2,428 lines or 2,478 with reserve, 39 lines inside each limit. `PREF` remains in scope.
- `DREAMBLAST_BUILD_DIR=build-p17-06-3-release sh scripts/check.sh` passed all 50 suites and fresh evidence validation in 38.89 seconds. Release build identity: `dreamblast-4af3ea01c5eaa39d47c20162e0637cd18678ee7f62aac8fe28d6fe5603e20d84`.
- Focused portable `serial_capture` and `vector_contract` passed. The B5 breadth and budget check passed at 2,168 lines. The required-control ledger has 295 entries and raw-byte SHA-256 `6848fb554a9eb7246a7387339bbe3ec09b6ce98001eb507354d424bacb9ac5a8`.
- The prepared-record validator and input classifier were rerun after implementation across all seven files (3,500 records). The `B5-prepared` breadth stage itself is a no-Core gate and is not applicable once B5 rows are enabled.

## Issues resolved

- The first post-Core prepared-stage invocation correctly refused the already-enabled `mul-l` row. Revalidated the prepared JSON/table directly, reclassified all 3,500 records, and ran the B5 implementation stage instead.
- The first Release run found a stale Phase 14 expectation of 121 decoder rows. Updated it to 128; the final Release run passed all 50 suites.

## Source identity and next plan

- B5 implementation and registration commit: `b86e3ff` (`feat(17-06): implement B5 multiply and MAC reads`).
- Official source: Renesas *SH-4 Software Manual*, REJ09B0318-0600 Rev. 6.00, Tables 7.4, 7.7 and the system-register table; §§9.20–9.21, 9.63–9.65 and 9.93. The exact manual pages are recorded in `17-ORACLES.md`.
- Plan 17-06 is complete. Plan 17-07 may proceed under the measured B5 budget; all five existing tested-unsupported routes remain frozen.

---
*Phase: 17-integer-breadth*
*Completed: 2026-12-03*
