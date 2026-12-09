---
phase: 22-holly-tracer
plan: "08"
subsystem: verification
tags: [holly, reenter, priority, schedule, status, split, spg]
requires:
  - phase: 22-holly-tracer
    provides: Holly unit, literal table, schedule model, provenance groups, acceptance groups (22-01 to 22-07)
provides:
  - groups reenter, priority, schedule, status and split in tests/test_holly_state.c
  - digests of five new guest word arrays in tests/fixtures/sh4/holly.json
affects: [22-09, 22-10]
actuals:
  tokens: 70000
  tasks: 3
  commits: 1
plan_head_before: 84d5ef7a7bb46313ba5d26faeea4dabd5dcb81a3
plan_head_after: e3c21df
key-files:
  modified:
    - tests/test_holly_state.c
    - tests/fixtures/sh4/holly.json
    - tests/test_holly_metadata.py
key-decisions:
  - "A logging handler (log pointer in mailbox word 0, INTEVT appended, source cleared by branching on INTEVT with tst and bf) serves the priority and schedule guests, so entries are observed as an ordered log."
  - "The schedule group uses interrupt entries for all sixteen events of both pairs (in at level 6, out at level 2); the entry count is the first count at or after due with no delay slot pending, and the 19-instruction handler flips that parity after every entry."
  - "STATUS groups use three consecutive reads behind a counted spin; the first read executes d = 2k + 2 counts after the anchor, so one guest with a patched count and a patched address covers the first line boundary, the frame wrap, the out event line and the out event latch."
  - "Line distances 239 and 499 are read by a polling guest through STATUS stored beside ISTNRM in each iteration."
status: complete
---

# Phase 22 Plan 08: Re-entry, priority, schedule, STATUS and split Summary

Five new groups in the Holly state suite show how an uncleared source re-enters, which request wins, that the vblank events land at the hand-derived counts for four frames of two line pairs, that STATUS agrees with the latch, and that splitting a run changes nothing. No Core file and no header changed.

## Results

- reenter (32 checks): with the handler's ISTNRM write replaced by a nop the first entry retires 14 instructions to 1,652,477 and every later entry retires 11, so the counter is 10 after 99 more counts and 101 after 1,100; the unmodified handler gives 1 at the same budget.
- priority (66 checks): IRL 6 then IRL 2 (0x320, 0x3A0); IRL 6 wins the tie with TMU0 at level 6 (0x320, 0x400); TMU0 at level 8 beats IRL 6 (0x400, 0x320). Nothing enters before the in event while BL is held, and nothing further enters before the next frame. The fixed TMU-before-SPG order at a shared boundary is stated in a comment as declared; its test belongs to the next phase.
- schedule (516 checks): eight events per pair over four frames (pair A and pair B). For each, the machine at the entry count minus one and at the entry count is outside the vector area with the log unchanged, one count later the first handler word has retired, and after 19 instructions the log holds the event code and the machine is back at the park bra. Entries that wait behind a pending delay slot are asserted. Three frames are exactly 10,010,000 retired, so no drift. A polling guest sees STATUS 21 for the out event and 260 (pair A) or 520 (pair B) for the in event, 239 and 499 lines apart, with the iteration before seeing the line before.
- status (71 checks): a read before the SPG_LOAD store is 0; reads at d 6,354, 6,355, 6,356 give 0, 0, 1; at d 3,336,666 and after give 524, 0, 0; at d 133,466 and 133,467 STATUS gives 20, 21 and ISTNRM gives 0, 0x10, so the line change and the latch fall on the same count. Bits 10 and up read 0.
- split (81 checks): the counting guest to 2,000,000 retired, split at 1,652,461, 1,652,462, 1,652,463, 1,652,464 and 1,652,477 (before, at, after, first handler word, after RTE with its slot), equals the unsplit run in retired, pc, registers, flags, 128 KiB RAM digest and counter. A failure names the first differing field.
- Builds: unfiltered Release run prints the PASS line; the whole suite is clean under address and undefined-behaviour sanitizers. Provenance (table, model, gate, suite, words) all pass. Core line total unchanged at 2,938 (limit 3,117); `git diff ff992ec -- include` is empty.
- Mutation evidence on a scratch copy (not committed): changing the Holly-versus-TMU tie from at-or-above to above fails priority at row irl6-wins-tie-with-tmu6; removing the ceiling term from the event time fails schedule (first entry check) and status (row latch-at-out). A change of the ceiling term by one unit that alters an event time by one count only for a few events is not caught by schedule alone, because entry counts are parity tolerant (half the events are sensitive in each direction); the exact event-count sweep of the first frame is in group bits.

## Deviations from Plan

**1. [Rule 3] tests/test_holly_metadata.py edited.** The plan lists only the suite and the record. Five new event constants (second-frame out, fourth-frame in for pair A, second to fourth-frame in for pair B) had to be added to the three-way event check so they are compared with the table rows and the model; no check was weakened.

**2. [Rule 3] Image buffer 544 to 560 words** for the 42-word logging handler (handler at word 512).

**3. Single commit.** The three tasks share the suite file and the record, and the record cannot pass its provenance groups with some arrays present and others not, so the work is one commit rather than three. Task 1 (reenter, priority), Task 2 (schedule, status) and Task 3 (split) are all in e3c21df.

**4. Priority guest does not poll TCR0.** The guest polls ISTNRM until 0x18; TCNT0 is 3 at /4 so the TMU0 underflow flag is set 64 retired after TSTR, long before the in event; the underflow is therefore not polled separately.

**5. Authoring slip fixed before the commit.** The first run of schedule failed because the second polling loop reads the out bit alone (0x10) before the in event, not zero; the expectation was corrected from the hand derivation (the Core was right).

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

- tests/test_holly_state.c, tests/fixtures/sh4/holly.json, tests/test_holly_metadata.py exist and commit e3c21df is an ancestor of HEAD.
- Groups reenter, priority, schedule, status, split pass; unfiltered and sanitizer runs pass; five provenance groups, core_bound pass; header diff empty.
