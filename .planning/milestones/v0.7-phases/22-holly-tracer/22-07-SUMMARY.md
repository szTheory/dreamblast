---
phase: 22-holly-tracer
plan: "07"
subsystem: verification
tags: [holly, provenance, accept-matrix, entry-state, delay-slot, ledger]
requires:
  - phase: 22-holly-tracer
    provides: Holly unit, literal table, schedule model, state suite groups (22-01 to 22-06)
provides:
  - provenance groups suite and words in tests/test_holly_metadata.py (five groups under holly_provenance)
  - tests/fixtures/sh4/holly.json provenance record with digests for ten guest arrays
  - groups accept-matrix, entry-state and slot in tests/test_holly_state.c
affects: [22-08, 22-09, 22-10]
actuals:
  tokens: 60000
  tasks: 2
  commits: 2
plan_head_before: d5b3b1a839979bac2cf58affa39d7718c5503776
plan_head_after: e53f603df620b919c90632c88f86ad02577eda88
key-files:
  created:
    - tests/fixtures/sh4/holly.json
  modified:
    - tests/test_holly_metadata.py
    - tests/test_holly_state.c
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "Every SUITE_ constant with a sized literal and every *_rows table row carries a table row name whose hex value matches, or a derived tag with at least 12 characters of arithmetic; names in either part must exist in the table."
  - "Event offsets are checked three ways: the C constant, a value recomputed in the checker from the table rows only, and the independent model."
  - "The guest decode rows come from the timer record and the system table by name; two Holly spellings (core:tst-reg, core:rte) are recorded as aliases of core:tst and rte."
  - "Entry-state uses pair C (in 261, out 21) so the due instant is an odd retired count and lands after a delay slot; slot uses pair A where it lands on the bra."
status: complete
---

# Phase 22 Plan 07: Provenance of suite and words, and the acceptance groups Summary

The suite constants, the table, the model and the guest words are now tied together by two new provenance groups, and the vblank acceptance boundary, the entry state and the delay-slot rule are shown by three new C groups. No Core file and no header changed.

## Results

- Provenance: `--group provenance` runs table, model, gate, suite and words, all pass. Suite group: 70 constants and rows checked (10 linked to a table row by name and value, 60 with a derived tag), 9 guest pairs all with in different from out, 8 event constants agree three ways. Words group: 10 guest arrays pinned by SHA-256 in the record, every instruction word matches a decode row, no halfword typed from a header, the 36 tokens of the video profile string include all eight declared tokens and exclude `Holly-INTC` and `VBlank`. Nine planted controls are each refused with their own reason and are in the ledger.
- Ledger: nine control lines added to tests/required-controls.json (527 entries) and one LEDGER_PINS element appended ("added the Holly suite and words provenance controls"). The ledger, public and scene qualification groups pass.
- accept-matrix (201 checks): level 6 enters at IMASK 5 and 0, never at 6 or 7; level 4 enters at 3 and 0, never at 4; level 2 enters at 1 and 0, never at 2; held requests stay undelivered through the second in event at 4,989,129. A BL guest holds the request from 1,652,456 until the SR store that clears BL (the 2,000,019th instruction); nothing enters before it, the first handler word retires on the next instruction.
- entry-state (72 checks), for levels 6, 4 and 2 at IMASK 5, 3 and 1: INTEVT 0x320, 0x360, 0x3A0; SPC is the park-loop bra at 0x8C010026; SSR is the loaded SR (0x40000050, 0x40000030, 0x40000010); SGR is 0x8CFFFFFC; the handler SR is the loaded SR with RB and BL set (0x70000050, 0x70000030, 0x70000010).
- slot (32 checks): pair A puts the due count at 1,652,462, where the bra retires; the entry is not taken with the slot pending (pending branch set, target 0x8C010026), not taken after the slot until the next instruction, and SPC is the branch target, never the slot address. No padding was needed: the due count is even and the loop's bra is an even-numbered instruction.
- Builds: unfiltered Release run prints the PASS line; the whole suite is clean under address and undefined-behaviour sanitizers. Core line total unchanged at 2,938 (limit 3,117); `git diff ff992ec -- include` is empty.

Which check kills which defect (applied to a scratch copy of the Core, not committed): strict comparison relaxed to at-or-above fails accept-matrix at row l6-imask6; BL ignored makes the BL guest enter in a loop and the run is stopped by the harness, failing accept-matrix, entry-state and slot; the pending-branch condition dropped fails slot (and accept-matrix) and leaves entry-state passing, as that guest lands on a non-slot boundary.

## Deviations from Plan

**1. [Rule 3] tests/test_holly_state.c edited in Task 1.** The plan lists no C file for Task 1, but the suite group needs each constant to carry a row name that matches its value or a derived tag. Comments were retagged (the vector entry, the three mask-address rows, the INTEVT column, the entry and mailbox defines, the bit-outside-mask rows) and two constants for pair C were added. No value changed.

**2. [Rule 3] Decode aliases.** The Holly arrays spell two decode rows differently from the timer record (`core:tst-reg`, `core:rte`). The record carries an alias map to `core:tst` and the system row `rte` rather than adding rows.

**3. Pair C and image size.** Entry-state needed a due instant that is not on a delay-slot boundary; pair C (261, 21) gives an exactly divisible event at 1,658,800, recorded as a derived constant and checked three ways. The image buffer grew from 536 to 544 words for the 28-word entry handler.

**4. Docs sentence deferred.** The plan says the docs section must also state that the local-tier assembler crosscheck is deferred; docs/verification.md has no Holly section yet, so the statement lives only in the record and its check. It belongs in the documentation plan of this phase.

Direct compile of the suite still needs `-Ibuild-p22/generated/Release` (as in 22-05 and 22-06).

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

- tests/fixtures/sh4/holly.json, tests/test_holly_metadata.py, tests/test_holly_state.c exist; commits b0eafb8 and e53f603 are ancestors of HEAD.
- Provenance (five groups), ledger, public, scene qualification, core_bound and the unfiltered and sanitizer suite runs pass; header diff empty.
