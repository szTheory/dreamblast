---
phase: 22-holly-tracer
plan: "03"
subsystem: testing
tags: [holly, stop-rule, gate, provenance, rederivation]
requires:
  - phase: 22-holly-tracer
    provides: literal table (22-01) and schedule model (22-02)
provides:
  - gate and baseline blocks in tests/fixtures/sh4/holly_literals.json
  - group gate in holly_provenance with 9 counted planted controls and a recomputed verdict
  - three profile string digests pinned from the current source
  - recorded PASSED verdict on the owner's reading (community-grade shared lineage, no hardware measurement)
affects: [22-04, 22-05, 22-07, 22-10]
actuals:
  tokens: 20000
  tasks: 3
  commits: 5
plan_head_before: 2e31e743a5b09890b53661e1721ae20ebed1647e
plan_head_after: eadd0760c666bd9ea6e981b8671f1b4ec4817efd
key-files:
  created:
    - .planning/phases/22-holly-tracer/22-03-REDERIVATION.md
  modified:
    - tests/fixtures/sh4/holly_literals.json
    - tests/test_holly_metadata.py
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "The gate verdict, its reason and the owner checkpoint state are recomputed by the suite; typed values must equal the recomputation."
  - "A passing reference record is built inside the group and mutated by the controls, so each control is refused for its own reason."
  - "No table row was edited; the second-attempt locator for the latch row lives in the gate record, so the selection digest stays valid."
requirements-completed: [VER-03]
status: complete
---

# Phase 22 Plan 03: Stop rule gate Summary

The stop rule gate is recorded, machine-checked and PASSED on the owner's reading: bit 3 and bit 4 each rest on the KallistiOS header (re-read this phase) plus emulator keys, labelled community-grade shared lineage with no hardware measurement. Four sampled rows were re-derived by fresh-context reviewers and all match. Plan 22-04 may start.

## Verdict

**PASSED**, owner checkpoint **not-triggered**, recomputed by the gate group.

| Check | Result |
|---|---|
| Bit 3 and bit 4 keys | K re-read; C and N re-read; F, M, W, X ledger-only |
| Owner reading (K header plus at least one emulator) | met for both bits |
| In-slice conflicts | none; five conflict rows out of slice |
| Corpus admitted | none; four candidates listed with rights state |
| Re-derivation | independence fresh-context-subagent; 4 rows, all match |

Re-derived rows: addr-spg-status (0xA05F810C from base plus offset), accept-imask-unchanged (manual section 19.4.1), bit3-vblank-in (KallistiOS asic.h; begin is vblank-in by naming), and ist-latch-while-masked. The latch row mismatched on attempt 1 (sources limited to K and N, no explicit statement) and matched on attempt 2, a second fresh reviewer on the row's cited emulator keys M, F and X, approved by the owner. Both attempts are kept in 22-03-REDERIVATION.md and the row records attempts=2.

Honest limits: the bit mapping rests on naming and line values plus emulator statements; the latch behaviour is emulator behaviour inferred from code, not confirmed silicon; emulator keys remain ledger-only. This is the owner-ruled evidence level.

## Tasks

| Task | Commit | Result |
|---|---|---|
| 1. Gate, baseline, gate group | e380a64 | 9 planted-gate controls each refused for its own reason; ledger pinned (518 entries) |
| 2. Re-derivation | b71a540, e388db6, eadd076 | selection recorded; reviewer answers verbatim in the planning record; gate.rederivation written |
| 3. Owner checkpoint | eadd076 | verdict PASSED, checkpoint not-triggered; no decision requested |

Selection: table digest 3d2dd7a3..., 28 eligible rows, rows addr-spg-status, ist-latch-while-masked, accept-imask-unchanged and bit3-vblank-in.

Baseline digests (read at 2e31e74): scene d256fac3..., program 8924e39e..., diagnostic 99854e7a...

## Deviations from Plan

- The first run of this plan had no subagent facility and recorded STOPPED (commits 6b8378c); the orchestrator then ran the reviewers and the record was updated to PASSED.
- The verdict reason is also recomputed and compared (stricter than the plan).
- No table row was changed. The plan permitted a latch-row note edit; I put the second-attempt locator in the gate record instead, because editing a chosen row would change the table digest and the selection.
- `git diff --quiet` for src and include was checked against 088ab4f (identical to ff992ec for those paths).

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

- Gate, model and table groups pass; the gate group prints verdict PASSED; evidence contract and tier contract pass (portable=48, full=65).
- Commits e380a64, b71a540, 6b8378c, e388db6, eadd076 are ancestors of HEAD; no change under src or include.
