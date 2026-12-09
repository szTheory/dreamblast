---
phase: 17-integer-breadth
plan: "09"
subsystem: cpu
tags: [sh4, integer-breadth, control-registers, tas, vectors]
requires:
  - phase: 17-08
    provides: B7 integer forms, offline-vector judging, and measured Core budget gate
provides:
  - Program-only CLRS, SETS, and TAS.B support
  - Direct profile/refusal controls and B8 input/result evidence
  - Updated Phase 17 budget and B9 proceed projection
affects: [17-10, 17-11, 18]
actuals:
  tokens: 17795
  tasks: 3
  commits: 2
plan_head_before: 0313d5d
plan_head_after: 1d66f86
tech-stack:
  added: []
  patterns:
    - "Keep input-only classification separate from Core result judgment."
    - "Commit manual expectations before implementing their decoder rows."
key-files:
  created:
    - .planning/phases/17-integer-breadth/17-09-SUMMARY.md
    - tests/fixtures/sh4/vector_breadth.json
  modified:
    - .planning/phases/17-integer-breadth/17-BUDGET.md
    - .planning/phases/17-integer-breadth/17-ORACLES.md
    - src/db_cpu.c
    - tests/fixtures/sh4/vector_ledger.json
    - tests/required-controls.json
    - tests/serial_capture.c
    - tests/test_system_probe.c
    - tests/test_vectors.py
    - tests/vector_judge.c
    - tools/vectors.py
    - tools/verification.py
key-decisions:
  - "Correct the frozen LDC bank-transfer names against the SH-4 manual before Core changes."
  - "Classify LDC.L's source register from bits 11–8 and keep the B8 input census independent of Core results."
  - "Keep DBR, Rn_BANK, and SGR transfer forms explicitly unsupported in the program profile."
requirements-completed: [INT-01, INT-02, INT-03]
coverage:
  - id: B8-runtime
    description: "CLRS, SETS, and TAS.B produce the authored state and memory behavior only in the program profile; unsupported B8 forms refuse without mutation."
    requirement: INT-01
    verification:
      - kind: integration
        ref: "serial_capture breadth-b8 and exhaustive decode-set probe"
        status: pass
    human_judgment: false
  - id: B8-vectors
    description: "Every B8 input record is admitted or excluded by the frozen rules, and every judged vector form matches the recorded result and ordered access expectations."
    requirement: INT-02
    verification:
      - kind: integration
        ref: "tools/vectors.py breadth --breadth-stage B8 and tools/vectors.py judge"
        status: pass
    human_judgment: false
  - id: B8-release
    description: "The canonical Release and Clang sanitizer checks pass with required controls and the B9 projection remains inside the Core limits."
    requirement: INT-03
    verification:
      - kind: other
        ref: "scripts/check.sh Release and Clang sanitizer runs; B8 breadth budget stage"
        status: pass
    human_judgment: false
completed: 2026-12-04
status: complete
---

# Phase 17 Plan 09: B8 Transfers and Register-Class Refusals

**CLRS, SETS, and TAS.B execute in the program profile, with unsupported register classes accounted for by direct controls and pinned input evidence.**

## Accomplishments

- Authored the B8 operation expectations and frozen candidate inventory before changing Core. Corrected the swapped LDC bank-transfer names from the Renesas SH-4 manual and corrected the LDC.L source-register classifier to use bits 11–8.
- Added three disjoint program-only decoder rows for CLRS, SETS, and TAS.B. Direct `db_run` checks cover the S-bit mask, TAS.B byte read/T update/write ordering, fault refusal, unchanged state, and diagnostic/scene profile refusals. The ten DBR, Rn_BANK, and SGR transfer forms remain explicitly unsupported.
- Classified all 5,500 records across the eleven pinned B8 vector files: 2,753 admitted and 2,747 excluded (2,008 privileged-in-user and 739 unaligned). The eight vector-backed unsupported forms were input-censused without judging Core results; the two SGR stop forms have no pinned input file. The three admitted forms remain offline-result-judged.
- The full offline judge passed 151 forms with 57,897 admitted records, 17,603 counted exclusions, and no unjudged forms. Release and Clang sanitizer checks each passed all 50 tests; fresh evidence and required-control checks passed.
- The Core is 2,287 lines across the four tracked files, with 153 decoder rows and 73 dispatch cases. B8 added 19 net Core lines and left the public API unchanged. The nine-form B9 raw projection is 2,347 lines (2,397 with reserve); after the frozen tested-unsupported stops it is 2,327 lines (2,377 with reserve), below the 2,467 tripwire and 2,517 hard stop.

## Evidence identity and source

- Candidate inventory SHA-256: `14a9bea3b342b81f94fa876d252206f0ec9d2d2e3d949191660bf3223179d18a`.
- Vector manifest SHA-256: `011a6fda1733827456598bc0b70bdebe4e656dc5abc9eb659bb3cd3bd0871adc`.
- Required-controls ledger: 317 entries, pinned raw-byte SHA-256 `ef961320ae31cc7314c3a05612ef8095fc4768a6d2f031b330971512e5d6e854`.
- The manual-derived operation expectations cite the Renesas [SH-4 Software Manual](https://www.renesas.com/en/document/mas/sh-4-software-manual): CLRS §9.14 pp. 231–232, SETS §9.81 pp. 369–370, LDC §9.50 pp. 312–315, STC §9.92 pp. 384–387, TAS §9.99 pp. 400–402, and system-control privilege table 7.8 p. 156. The alignment exclusion cites §2.5 p. 17 and §5.6.2(6) p. 104.

## Issues resolved

- The first input-shape check exposed the LDC.L source-register bit-field error. The classifier and frozen counts were corrected before using the B8 Core result, then the census and prepared gate were rerun.
- The first Release pass exposed a stale exhaustive row-count expectation; a later pass exposed stale required-control output lines. Both were updated, then the complete Release and sanitizer checks passed.

## Next plan readiness

Plan 17-09 is complete. The measured budget permits Plan 17-10 (B9); its pre-Core evidence gate remains required. No owner decision or new authority is needed to continue within Phase 17.

---
*Phase: 17-integer-breadth*
*Completed: 2026-12-04*
