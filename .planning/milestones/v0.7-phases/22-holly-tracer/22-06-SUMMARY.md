---
phase: 22-holly-tracer
plan: "06"
subsystem: verification
tags: [holly, spg, vblank, ist, iml, suite-registration, guests]
requires:
  - phase: 22-holly-tracer
    provides: Holly unit, tracer group, literal table and schedule model (22-01 to 22-05)
provides:
  - holly_state registered as a portable suite (66 suites, 49 portable, 17 local-toolchain)
  - groups bits, ack, negatives, latch and levels in tests/test_holly_state.c
affects: [22-07, 22-08, 22-09, 22-10]
actuals:
  tokens: 14000
  tasks: 3
  commits: 2
plan_head_before: f52ab46530a761ac9830adf3687b5ce6a8be7898
plan_head_after: b6165d003d9bd286887d26946e981841731f09b4
key-files:
  created: []
  modified:
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/required-controls.json
    - tools/verification.py
    - docs/verification.md
    - tests/test_scene_qualification.py
    - tests/test_holly_state.c
key-decisions:
  - "Guests are short hand-assembled word arrays with a tagged literal pool; cases differ only by patched pool data halfwords."
  - "The bits group sweeps every retired count at the loop length (one at a time near an event) against a hand-derived formula instead of a few points."
status: complete
---

# Phase 22 Plan 06: Holly state registration and the HOLLY-01 groups Summary

The Holly suite is a registered portable test and now proves read, write-1-clear, masking, latching, absorption and the three level mappings with asymmetric line pairs and hand-derived retired counts. No Core file changed.

## Results

- Groups: tracer 103, bits 12, ack 145, negatives 102, latch 121, levels 45 checks. All pass; the unfiltered run prints the PASS line; the whole suite is clean under address and undefined-behaviour sanitizers (4.4 s).
- Registration: ctest `holly_state` and executable `db-holly-state` in the portable block. Inventory 66 suites: 49 portable and 17 local-toolchain in the JSON, the docs sentence and the scene qualification test. Tier contract line now `portable=49 local_toolchain=17 ... configure=portable:49 full:66`. One LEDGER_PINS element appended (518 entries). The 23-entry regression subset (timer, system, paced, serial, float, evidence, tier, api, dormant, fpu, core_bound, holly) passes in about 23 s with the new unit linked.
- Core line total unchanged at 2,938 (limit 3,117); no src edit, `git diff ff992ec -- include` empty.

## What each group proves

- bits: polling guest, loop of four retired instructions, anchor 12. For pair A (in 260, out 21) and pair B (in 520, out 21) every sample of mailbox word 0 equals the formula over the derived event times (out 133,479; in A 1,652,457; in B 3,304,901), stepping one instruction at a time within 8 of an event. Bit 4 appears first, 0x18 only after, never a bit outside 3 and 4. Distances 1,518,978 (239 lines) and 3,171,422 (499 lines) are asserted from typed constants.
- ack: straight-line guest with sentinel words; write 8 leaves 0x10, write 0 keeps 0x10, write 0x10 gives 0, all ones with both latched gives 0, 0x18 with only bit 4 latched gives 0, all ones to ISTEXT and ISTERR leave ISTNRM 0x18 and read back 0, masks read back 8, 0x10 and 0x18. Progress is checked at windows after each event.
- negatives: IML6 0x20, IML2 0x01, IML4 bit 31, in line 600 above vcount 524 (refused at the SPG_LOAD store), a different SPG_LOAD while running, and an SPG_STATUS write. Each stops with DB_STOP_UNSUPPORTED_OPCODE at the store, with retired 0, snapshot and RAM unchanged, and refuses again on a second run.
- latch: with every mask zero the guest polls to 0x18, stores 8 to IML6; the store retires at 1,652,464, the first handler word at 1,652,465 (pc vector plus 2), counter 1 at 1,652,469 and counter 0 at 1,652,468. The absorption guest spins to a counted unmask store at retired 6,000,016: counter 0, then 0 at 6,000,021 and 1 at 6,000,022, 1 through 8,325,793, 2 at 8,325,794 (third event 8,325,789). The BL guest reads 0x18 after the unmask and after the mask returns to zero with BL cleared, counter 0.
- levels: the tracer guest with only the mask address halfword patched stores INTEVT 0x3A0, 0x360 and 0x320 for IML2, IML4 and IML6 at the first entry.

Which check kills which defect (each defect was applied to a scratch copy of the Core and the suite run, not committed): swapped bits (bit 3 for the out event) fails the bits sweep at n=133,483 (reads 0x08, expects 0x10) and ack and latch; swapped line fields fails bits at the same point; write-0-clears instead of write-1-clears fails ack and latch; a mask accepting bit 5 fails negatives (iml6-bit5).

## Deviations from Plan

**1. Tasks 2 and 3 share one commit.** Both tasks edit only tests/test_holly_state.c and the five groups were written and first run together; commit b6165d0 holds both. Task 1 is commit 0bd8564. No other deviation, no Core change, no raised limit.

**2. [Rule 3] Build header include for the direct compile.** The plan's cc command needs `-Ibuild-p22/generated/Release` (same as 22-05); the committed CMake target builds without it.

## Known Stubs

None.

## Decisions for later plans

- Plan 22-07 parses these arrays: each word carries a `core:` or system tag (`core:dt` and `core:mov-imm` are new) and each pool halfword a `data:` tag; the expected-row tables use `derived:` comments with the arithmetic or a table row name. Six guest arrays are new (bits 36 words, ack 108, neg 24, l1 42, l2 44, l3 56) and need digests in the record.
- Pair B is only used by the bits group; the pair B 499-line distance is asserted from typed constants.

## Threat Flags

None.

## Self-Check: PASSED

- tests/test_holly_state.c, this SUMMARY exist; commits 0bd8564 and b6165d0 are ancestors of HEAD.
- Tier contract, ledger group, scene qualification, provenance (table, model, gate) and core_bound pass; header diff empty.
