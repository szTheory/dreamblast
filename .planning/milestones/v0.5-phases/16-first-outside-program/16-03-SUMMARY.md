---
phase: 16-first-outside-program
plan: "03"
subsystem: testing
tags: [sh4, dreamcast, scif, independent-reader, gate]
requires:
  - phase: 16-first-outside-program
    provides: 16-02 first reader, gate survey and accept table
provides:
  - Independent second-reader derivation of 25 values (Part A, committed before any first-reader file was opened)
  - Row comparison: 24 agreed, 1 disagreed (a-scbrr2), gate STOPPED then re-checked
  - Third-reader re-derivation of a-scbrr2 under the restated rule (exactly 26), committed before other records were opened
  - Re-check verdict PASSED appended to 16-GATE.md
  - tests/fixtures/sh4/outside_program_literals.json (6 M and 4 S entries)
affects: [later Core plans of phase 16]
actuals:
  tokens: 14000
  tasks: 3
  commits: 7
plan_head_before: 8fb37e332c8df652a93e00bfb8175cbe23f09ccd
plan_head_after: 74fd54e
key-files:
  created:
    - .planning/phases/16-first-outside-program/16-SECOND-READER.md
    - .planning/phases/16-first-outside-program/16-THIRD-READER.md
    - tests/fixtures/sh4/outside_program_literals.json
  modified:
    - .planning/phases/16-first-outside-program/16-GATE.md
key-decisions:
  - "SCBRR2 accepted set is exactly the value the program writes (26, 0x1A), per the owner's restatement; the manual's 0 to 255 range is not a widening source."
status: complete
---

# Phase 16 Plan 03: Independent readers Summary

**An independent second reader agreed with the first reader on 24 of 25 rows; the a-scbrr2 accepted-set row disagreed and the gate STOPPED. After the owner restated the rule (exactly 26), a fresh third reader re-derived that row and agreed, the re-check verdict was appended, and the literals file was committed.**

## What happened

- Second-reader pass (commits 793e730, 9faebaa, 0b90810, bdb43b9): Part A of 25 values derived from the disassembly and manual before any first-reader file was opened; Part B compared them. 24 agreed. Row a-scbrr2 disagreed (first reader: any byte; second reader: only 26) and `GATE VERDICT: STOPPED` was written. Task 3 did not run then.
- Re-check (this pass): the owner restated the rule (accepted set is exactly the value written). A third reader derived SCBRR2 from the assembled image and the manual (hash eaca2e6b...95bc, equal to the pin) and committed 16-THIRD-READER.md (e77c29e) before opening any other record. Result: one byte store at 0xFFE80004 (instruction at image offset 0x10e), called once with 57600; value 26 (0x1A); manual p.745 formula for n = 0 gives 26.13 so N = 26; accept set exactly {0x1A}. Compared afterwards (e89f1fd): equals the restated rule and the second reader's Part A row; agreed.
- Task 3 (74fd54e): outside_program_literals.json written (M: greeting bytes, length 15, bit rate 26, and the record-derived source size, text size and text hash, labelled as copied from the admission record; S: retired 326, store indices, visible formula, final registers). `outside_program.py literals` prints `PASS: outside_program_literals m=6 s=4`. Public text carries no planning wording. The STOPPED line and its reason remain unedited in 16-GATE.md; below them a "Re-check (A-12)" section adds `RE-CHECK (A-12): GATE VERDICT: PASSED` with its basis.
- Portable check (DREAMBLAST_BUILD_DIR=build-p16-portable): 34 of 34 tests passed, `PASS: fresh executed evidence validated; tier portable`.

## Deviations from Plan

**1. [Process] Verdict counting command adapted.** The plan's command expects 25 `agreed` rows in 16-SECOND-READER.md, zero `disagreed` rows and no STOPPED line in 16-GATE.md. The recorded disagreement and STOPPED line were deliberately kept, so that command cannot pass as written. The adapted derivation used instead: 24 `agreed` rows in 16-SECOND-READER.md plus 1 `agreed` re-check row for a-scbrr2 in 16-THIRD-READER.md equals 25 (measured: 25), the single `disagreed` row is the superseded one, and the re-check marker line `RE-CHECK (A-12): GATE VERDICT: PASSED` exists once. No recorded row was edited. The literals validator was unchanged.

**2. [Process] The portable check ran in the foreground** by mistake (about 50 s) instead of the background the project prefers. It completed cleanly and took no extra focus beyond that run.

## Known Stubs

None.

## Handoff

Gate record carries STOPPED then re-check PASSED. Later Core plans of phase 16 may proceed. No file under src/ or include/ changed. Requirements were not marked complete, as instructed.

## Self-Check: PASSED

- 16-THIRD-READER.md, outside_program_literals.json and the SUMMARY exist; commits e77c29e, e89f1fd and 74fd54e exist.
- `git diff HEAD -- src include` is empty.
