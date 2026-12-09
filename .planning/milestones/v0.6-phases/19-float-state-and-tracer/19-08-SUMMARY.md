---
phase: 19-float-state-and-tracer
plan: "08"
subsystem: cpu-core-float-moves
tags: [fmov, frchg, fschg, register-pairs, xd-bank, atomic-pair-store, line-check]
requires: ["19-07"]
provides:
  - seven stage-moves rows (165 rows, 32084 scene words, 55450 program words, 14865 diagnostic words)
  - execute_fmov in the Core: every FMOV form with SZ clear and SZ set, XD forms, FRCHG and FSCHG
  - literals for every FMOV form, bank selection, pair order, alignment and atomicity in tests/test_fpu_state.c
  - model helpers for pair views, pair order, alignment and address arithmetic
  - LINE CHECK moves and REGRESSION CHECK moves records
affects: [19-09, 19-10, 19-12]
key-files:
  created: []
  modified:
    - src/db_cpu.c
    - src/db_internal.h
    - tools/float_model.py
    - tests/test_float_model.py
    - tests/test_fpu_state.c
    - tests/test_system_probe.c
    - tests/serial_capture.c
    - tests/test_scene_qualification.py
    - .planning/phases/19-float-state-and-tracer/19-LINE-RECORD.md
    - .planning/phases/19-float-state-and-tracer/19-REGRESSION.md
key-decisions:
  - "Pair accesses are two checked 4-byte words, even register at the lower address, aligned only at a multiple of 8; both words resolve before any read, write or commit"
  - "A pair store goes only to memory whose writes cannot refuse (RAM, the test bus, sound RAM, video memory with room for two revision steps); a store to a device window with a pair faults with nothing written, so a second-write refusal can never follow a landed first write"
  - "The same words F008 and F00A become pair moves with SZ set; the tracer's single-only arms were replaced by one execute_fmov"
  - "FRCHG and FSCHG xor one FPSCR bit with no validity check, as the policy invariants hold"
requirements-completed: []
duration: 55 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: 37c43cce964003040dd85732197c2838f5dddb69
plan_head_after: 372fa0c9423af90f476946e04da49d97dbacbb58
actuals:
  tokens: 9600
  tasks: 3
  commits: 3
---

# Phase 19 Plan 08: FMOV family, FRCHG and FSCHG Summary

Every FMOV form (register, load, post-increment load, store, pre-decrement store, both indexed forms) now works for single values and, with SZ set, for register pairs and the XD bank, with FRCHG and FSCHG toggling FPSCR bits 21 and 20 without moving data. Expected values were written first and failed first.

LINE CHECK moves: WITHIN total=2504 limit=2540

REGRESSION CHECK moves: PASSED

The moves are complete only when the next plan reports MOVES VERDICT: PASSED; this plan does not claim it. FPU-02 stays open until the transfers plan (this plan delivers its moves part), so no requirement is marked complete.

## Accomplishments

- Task 1 (literals first, commit 701a967): `tools/float_model.py` gained `dr_physical`, `xd_physical`, `pair_view`, `pair_addresses`, `pair_aligned`, `single_aligned`, `post_increment`, `pre_decrement`, `indexed_address` and `assemble`, checked by hand-derived literals in `tests/test_float_model.py` (257 literals, 4 controls) including the ten example words. `tests/test_fpu_state.c` gained eleven cases in both profiles: the word helper against the hand-derived words, register moves in both banks, FRCHG with no data movement, toggles leaving cause and flag bits alone, single memory forms in both banks, single faults, pair register moves (DR to DR, DR to XD, XD to DR, XD to XD in both banks), pair memory forms (DR and XD, plain, post-increment, pre-decrement, indexed, both banks), pair faults, FSCHG switching the same word from one register to two, and diagnostic refusal of all seven new words.
- Task 2 (Core, commit dba3388): seven rows, `fpr` (register behind a field, bank by FPSCR.FR and the odd-field XD rule), `pair_store_ok`, `execute_fmov`, and the FRCHG and FSCHG arms. `DB_FPSCR_SZ` added to the private header. Pins updated from the pinned stages: `TABLE_ROW_COUNT` 165, scene words 32084, program words 55450 in the decode-set group, and a new `float-moves` group (1282 words in program and scene, 0 in diagnostic).
- Task 3 (commit 372fa0c): measurement and sweep records.

## Red run (Task 1)

Before the Core edit: `db-fpu-state` stopped at `tests/test_fpu_state.c:478: mv_ok(machine, 1U)`, the first move case, because the first moves-stage word (FMOV FR3,FR5, H'F35C) was an unsupported word. The word-helper case before it passed. `ctest -R fpu_state` reported Failed. After the Core change the whole suite passed on its first run.

## LINE verdict (verbatim)

```
LINE CHECK moves: WITHIN total=2504 limit=2540
PASS: core_bound record stage=moves total=2504 limit=2540 verdict=WITHIN
```

Core grew by 68 lines (2436 to 2504): db_cpu.c +67, db_internal.h +1. The projected remainder after this plan was 110 lines for the stage; 36 lines of headroom remain under the moves limit.

## Verification

- `ctest -R 'fpu_state|system_state_probe|serial_capture|float_pins|float_model|vector_contract|core_bound'`: 7 of 7 passed.
- `python3 -I tests/test_float_pins.py --group all --stage moves`: PASS rows=20 anchors=45 words=6 controls=6.
- Mutation lanes (timer, paced, serial): 3 of 3 passed, every anchor exactly once.
- `scripts/check.sh` full tier in the background: second run 54 of 54 passed, 47 s, evidence outcome passed.
- Integer judge output hash equals the baseline; `include/` and `tools/sh4-toolchain.json` unchanged; public evidence scan passed.

## Alignment and the manual

The manual's text on 8-byte pair alignment was not re-read in this plan: no copy was available offline and no document fetch was authorised. The pair rule (aligned only at a multiple of 8, single only at a multiple of 4) therefore rests on the exclusion rule recorded with the census (the corpus performs unaligned accesses and cannot decide the rule), not on a verified manual quotation. The literals say so in their comments. The pair word order (even register at the lower address) is taken from the census record, 6000 of 6000 pair-move records.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] scene_qualification_contract inventory pin**
- **Found during:** Task 3 sweep (first full check run)
- **Issue:** the required-suite inventory test did not list the core_bound suite added to the required list in plan 19-06, so it failed (not a Core effect).
- **Fix:** added core_bound to the full and portable expected sets and the portable count 39 to 40; second full run green.
- **Files modified:** tests/test_scene_qualification.py
- **Commit:** 372fa0c

**2. [Rule 2 - Missing critical behaviour] Pair store guard**
- **Issue:** the plan asks for both addresses to be resolved before the first write, but a device write can still refuse on value or state after the first word has landed. A guard on resolution alone would not give the "nothing written" postcondition.
- **Fix:** `pair_store_ok` limits pair stores to memory whose writes cannot refuse; a pair store to a device window faults with nothing written. Singles are unchanged (one write, atomic by construction). This is a declared simplification; a pair store to PVR or AICA registers is refused until a later slice models it.
- **Files modified:** src/db_cpu.c
- **Commit:** dba3388

**3. [Scope note] db_internal.h** gained one line (`DB_FPSCR_SZ`); the plan's file list did not name it. It is a private header, counted in the line check.

## Known Stubs

None.

## Threat Flags

None. Mitigations T-19-20 through T-19-22 and T-19-47 are in place (resolve-before-write with a memcmp fault test, commit-after-success for increment and decrement, banks stored once with the view derived, one assembling helper checked against hand-derived words).

## Self-Check: PASSED

- src/db_cpu.c, tests/test_fpu_state.c, tools/float_model.py found.
- Commits 701a967, dba3388, 372fa0c found in history.
