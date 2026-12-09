---
phase: 22-holly-tracer
plan: "09"
subsystem: verification
tags: [holly, guest, controls, ledger, spg]
requires:
  - phase: 22-holly-tracer
    provides: Holly unit, literal table, schedule model, provenance groups, acceptance and schedule groups (22-01 to 22-08)
provides:
  - groups guest and controls in tests/test_holly_state.c
  - six named CONTROL lines and a final PASS line carrying the control count
  - control inventory in the Holly record, checked against the suite source
  - one appended ledger pin (535 entries)
affects: [22-10]
actuals:
  tokens: 80000
  tasks: 2
  commits: 2
plan_head_before: f121f8cdd5019a57c6d28cda7de8840b899df228
plan_head_after: 460e543df2167c806c74d0002fd1598542aa8244
key-files:
  modified:
    - tests/test_holly_state.c
    - tests/fixtures/sh4/holly.json
    - tests/test_holly_metadata.py
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "Controls run the same check functions as the groups with one altered expectation or input; reasons are stable and mostly value-free."
  - "The record holds control names and reason prefixes; the words group parses control_names and control_reasons from the suite source and requires equality."
status: complete
---

# Phase 22 Plan 09: Counting guest over twelve calls, controls and ledger Summary

The original counting guest now counts 0, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 4 over twelve calls of 1,000,000 retired, the masked twin counts 0 after every call, and six named controls each fail with their own reason line that is pinned in the ledger. No Core file and no header changed.

## Results

- group guest (176 checks): typed rows from the model events plus anchor 17 (1,652,462; 4,989,129; 8,325,795; 11,662,462). The typed counts are also cross-checked against the number of events due, handler length 14 included, at each call end. Every event's distance to a call boundary is stated in the group comment and asserted above 14; the smallest is 10,871. Also covered: INTEVT 0x320 after call 2, IMASK 5 gives one entry, the pre-LOAD STATUS reads are 0 and 0, STATUS advances 20 to 21 around the out event, and pair A shows the out bit (0x10) before both bits (0x18).
- group controls (140 checks), printed once each:
  - `CONTROL wrong-expected-count reason=mismatch:count-call-1 observed=0x00000000`
  - `CONTROL constant-status reason=constant-status first=0x00000000 second=0x00000000`
  - `CONTROL uncleared-source reason=excess-entries call=2`
  - `CONTROL wrong-level-code reason=mismatch:intevt observed=0x00000320`
  - `CONTROL swapped-pair-order reason=mismatch:first-bit observed=0x00000010`
  - `CONTROL imask-equal-entry reason=mismatch:entry-count-imask-6 observed=0x00000000`
- Final line: `PASS: holly_state ... boundaries controls=6`.
- Record: new array suite_const_words (14 words, digest pinned), `controls.state` inventory of six names with reason prefixes, planted control `planted-controls-inventory-short` (provenance controls in the words group 4 to 5). A removed or renamed control is refused.
- Ledger: seven holly_state lines plus the new provenance line; one LEDGER_PINS element appended (535 entries).
- Verification: Release unfiltered run passes (16 groups); provenance groups table, model, gate, suite, words pass; CTest subset holly, core_bound, evidence_contract, tier_contract passes (5/5). Core line total unchanged at 2,938 (limit 3,117); `git diff ff992ec -- include` is empty. Sanitizer run is left to the closing plan as directed.
- Mutation note: the +26 versus +25 ceiling change is not caught by this plan either, because every event sits at least 10,871 counts from a call boundary; it stays covered only by the exact event-count sweep in group bits.

## Deviations from Plan

**1. [Rule 3] tests/test_holly_metadata.py edited as its own work.** It is not in the plan's file list for task 1, but the record's new inventory cannot be checked without it; no check was weakened.

**2. Commit grouping.** Tasks 1 and 2 share the suite, the record and the words group, and the record cannot pass the provenance groups with only part of it. Code, record and metadata are one commit (32fbe8b); ledger and pin are the second (460e543).

**3. Guest variants by patched halfword.** The controls patch one halfword of the main array (SR low halfword) or the handler (the ISTNRM write becomes a nop) at load time; the guest arrays in the source are unchanged.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

- Files exist: tests/test_holly_state.c, tests/fixtures/sh4/holly.json, tests/test_holly_metadata.py, tests/required-controls.json, tools/verification.py.
- Commits 32fbe8b and 460e543 are ancestors of HEAD.
