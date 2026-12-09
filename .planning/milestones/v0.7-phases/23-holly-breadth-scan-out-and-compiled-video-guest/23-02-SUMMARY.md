---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
plan: "02"
subsystem: verification
status: complete
tags: [holly, spg, clock-prologue, fb-r-ctrl, migration, scratch-core]
requires:
  - phase: 23-01
    provides: refusal table, asymmetry data, literal rows including fb-r-ctrl-bit23-clock
provides:
  - four-instruction clock prologue (suite_clock_prologue_words) and its two longs (suite_clock_literal_words), pinned
  - clocked loader (load_image_with, load_words_clocked, clocked load_prio_words) that keeps patch indices guest-relative
  - every SPG-starting guest stores FB_R_CTRL 0x00800005 before its SPG_LOAD store
  - 23-02-MIGRATION-RECORD.md with source commit, scratch patch text, its SHA-256 and three proof runs
affects: [23-03]
actuals:
  tokens: 14740
  tasks: 3
  commits: 3
plan_head_before: 686a9de5041b4f1ea66916882741f47a242171aa
plan_head_after: 2a512eff50ca1c0f74443df1cc62c3ab70f4dc5b
key-files:
  created:
    - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-02-MIGRATION-RECORD.md
  modified:
    - tests/test_holly_state.c
    - tests/fixtures/sh4/holly.json
    - tests/fixtures/sh4/holly_literals.json
    - tests/fixtures/sh4/holly_asymmetry.json
key-decisions:
  - "The prologue writes r0 (address) and r1 (value); every clocked guest writes both before reading them, checked per guest below."
  - "Patch tables keep guest-relative indices; the loader adds the 4 prologue words. Neg rows keep guest-relative store_index and the code adds the prologue."
  - "Retired counts inside #defines and row tables are literal new values tagged 'old value plus the 4-instruction clock prologue'; counts inside CHECK lines are written as the old literal plus SUITE_PROLOGUE_RETIRED, so the shift is visible and no value came from a Core run."
requirements-completed: []
metrics:
  duration: about 1 hour 30 minutes (start time not recorded; estimated)
  completed: 2026-12-05
---

# Phase 23 Plan 02: Clock prologue migration of the Holly suite Summary

Every guest that starts the SPG now sets FB_R_CTRL bit 23 first, the whole Holly suite (16 groups, 1,919 checks) is green on today's Core, and the same migrated suite is green on a scratch Core that refuses SPG_LOAD while bit 23 is clear, while the unmigrated suite at 367520f fails on that Core in its first group. No byte changed under src or include (empty `git diff 367520f -- src include`).

## Results

- Task 1 (63dd6c7): `suite_clock_prologue_words` (four hand-assembled halfwords: `0xD0FB` mov.l .+1008,r0; `0xD1FC` mov.l .+1010,r1; `0x2012` mov.l r1,@r0; `0x0009` nop) and `suite_clock_literal_words` (address 0xA05F8044, value 0x00800005 as four data halfwords), placed by the loader at words 0-3 and 504-507. Displacement arithmetic is in the array comment: word 0 at byte 0 reads byte 1008 (0 + 4 + 4 x 251), word 1 at byte 2 reads byte 1012 ((2 & ~3) + 4 + 4 x 252). The guest starts at word 4, a multiple of the 4-byte alignment the displacements use, so no guest instruction word and no displacement changed. Negatives group migrated (retired counts plus 4, PCs plus 8 bytes) and passed on the repository Core and on the scratch refusal Core (102 checks). The migration record started with the source commit, patch text and SHA-256.
- Task 2 (098dab4): the remaining guests migrated; the tracer (`suite_main_words`) and bits (`suite_bits_words`) guests changed one data halfword each (0x0000 to 0x0080 at the value-hi word); literal row `guest-fb-r-ctrl-store` is now `0x00800005` and cites `fb-r-ctrl-bit23-clock` in its note; a new `SUITE_FB_R_CTRL_CLOCK` constant ties the tracer, bits and prologue-literal arrays to that row (new `clock-bit` rows in groups tracer and bits). Digests changed only for `suite_main_words`, `suite_bits_words` and the two new arrays (added to holly.json in sorted position); holly_asymmetry.json gained two sentinel rows (`introduced_in: phase`, empty slots and values). The gate record is untouched because `guest-fb-r-ctrl-store` is a declared row outside the sampled re-derivation rows (`rows_sha256` still matches).
- Task 3 (2a512ef): three runs recorded in 23-02-MIGRATION-RECORD.md, and the scratch Core re-created from the recorded commit and patch (SHA-256 `6b239ac26188186e1e94080c7f9180ebf1d0d28bf2974a953c94e70682165a30` matched, src tree identical).

| Run | Result |
|---|---|
| migrated suite, scratch refusal Core | exit 0, PASS, 1,919 checks |
| suite at 367520f, same scratch Core | exit 1, `FAIL group=tracer row=call ...:196: result.stop == DB_STOP_BUDGET && result.retired == SUITE_CALL_BUDGET` |
| migrated suite, repository Core, ASan+UBSan | exit 0, PASS, 1,919 checks |
| migrated suite, repository Core, Release (build-p23) | exit 0, PASS, 16 groups |

Provenance (`--group provenance`: `SUITE rows=138 linked=11 derived=127 pairs=9`, words arrays=18) and `tests/test_holly_model.py` pass.

## Guests migrated

Guests that stored SPG_LOAD without FB_R_CTRL and now load behind the prologue (ten): ack, neg, l1, l2, l3, bl, prio, sched, stat, lines (grep of `data:spg-load-address` finds exactly twelve arrays: these ten plus main and bits). Unchanged: `suite_const_words` (never starts the SPG), the handler arrays.

Per-guest check that r0 and r1 are written before they are read (the prologue leaves r0 = 0xA05F8044, r1 = 0x00800005): ack writes r0 by load before any read and r1 by `mov #0,r1`; neg uses neither; l1, l2, l3 write r0 by load first, l3 writes r1 by `mov #0,r1`; bl uses neither; prio writes r1 by `mov.l` at instruction 4 and r0 by load; sched writes r1 at instruction 4 and uses no r0; stat writes r0 and r1 by loads; lines writes r0 and r1 by loads. The prologue runs on the main bank (RB 0); the handler uses bank 1.

## Moved constants (all old value plus 4, PC plus 8 bytes)

Anchors: BL 11 to 15, PRIO 29 to 33, SCHED 20 to 24, STAT 13 to 17, LINES 11 to 15, a new ACK anchor 9 to 13 (previously inline). SUITE_BL_CLEAR_RETIRED 2,000,019 to 2,000,023. SUITE_LINES_OUT_LOAD 133,480 to 133,484, IN_LOAD_A 1,652,459 to 1,652,463, IN_LOAD_B 3,304,900 to 3,304,904 (re-derived from the loop of 7: 15 + 7 x 19,067, 133,491 + 7 x 216,996, 133,491 + 7 x 453,059). The 16 sched row values (due and entry) plus 4; every parity statement in the row tags still holds because 4 is even. Latch test counts and PCs, the BL PCs, the stat first-read count and PC, the sched park PC. Unchanged by design: tracer, entry-state, slot, reenter, split, levels, guest, controls and all of bits (they keep the Phase 22 counts), the model-offset constants, handler lengths, run targets that are margins only (1,000,000, 2,000,000, 9,000,000, the prio bounds 1,700,000 and 3,000,000, the l3 run to 1,652,600), and the 100-instruction margins in ack.

## Deviations from Plan

None in scope. Two build-order slips fixed in the same task: the new `clock-bit` check for the bits array first sat in group tracer above the array definition, and `SUITE_ANCHOR_ACK` was first defined after its first use; both were compile errors, moved to the group and to the anchor block respectively (no semantic change). The first Release build after the edit failed to compile and the stale binary then ran; the passing result above is from the rebuilt binary (`build exit 0` before the run).

Report on the plan's `[HEAD=...]` annotations: the three automated verifications annotated `HEAD=0` behaved as annotated (negatives, provenance and the fixed-base diff all returned 0 at the starting HEAD for their unchanged state); I did not observe a mismatch.

## Known Stubs

None.

## Threat Flags

None. The scratch Core and its patch live only in the session scratchpad; the repository records the patch text and digest.

## Blockers and next actor

None. Plan 23-03 reads the migration record: its Core diff for the SPG_LOAD refusal should equal the recorded patch (one line in `holly_write` before the existing refusal condition, `index == 7`, stopped, bit 23 clear). The suite prints `row=` and no `case=` (unchanged).

## Self-Check: PASSED

Created and modified files exist (migration record, SUMMARY, the four test files). Commits 63dd6c7, 098dab4 and 2a512ef are ancestors of HEAD; `git rev-list --count 686a9de..HEAD` measured 3 before this summary commit. `git diff --quiet 367520f -- src include` is empty.
