---
phase: 22-holly-tracer
verified: 2026-12-05T00:00:00Z
status: passed
score: 5/5 must-haves verified
behavior_unverified: 0
covered_files:
  - ".planning/phases/22-holly-tracer/22-01-PLAN.md"
  - ".planning/phases/22-holly-tracer/22-01-SUMMARY.md"
  - ".planning/phases/22-holly-tracer/22-02-PLAN.md"
  - ".planning/phases/22-holly-tracer/22-02-SUMMARY.md"
  - ".planning/phases/22-holly-tracer/22-03-PLAN.md"
  - ".planning/phases/22-holly-tracer/22-03-SUMMARY.md"
  - ".planning/phases/22-holly-tracer/22-04-PLAN.md"
  - ".planning/phases/22-holly-tracer/22-04-SUMMARY.md"
  - ".planning/phases/22-holly-tracer/22-05-PLAN.md"
  - ".planning/phases/22-holly-tracer/22-05-SUMMARY.md"
  - ".planning/phases/22-holly-tracer/22-06-PLAN.md"
  - ".planning/phases/22-holly-tracer/22-06-SUMMARY.md"
  - ".planning/phases/22-holly-tracer/22-07-PLAN.md"
  - ".planning/phases/22-holly-tracer/22-07-SUMMARY.md"
  - ".planning/phases/22-holly-tracer/22-08-PLAN.md"
  - ".planning/phases/22-holly-tracer/22-08-SUMMARY.md"
  - ".planning/phases/22-holly-tracer/22-09-PLAN.md"
  - ".planning/phases/22-holly-tracer/22-09-SUMMARY.md"
  - ".planning/phases/22-holly-tracer/22-10-PLAN.md"
  - ".planning/phases/22-holly-tracer/22-10-SUMMARY.md"
  - "docs/verification.md"
  - "src/db_cpu.c"
  - "src/dreamblast.c"
  - "tests/fixtures/sh4/holly_literals.json"
  - "tests/test_holly_metadata.py"
  - "tests/test_holly_model.py"
  - "tests/test_holly_state.c"
  - "tools/spg_model.py"
covered_digest: "v4:sha256:d5bac9b6e7038b3e0d3074e9fa4bce415f99badde333dda94f93773f272e3608"
human_verification:
  - test: "Review the WR-01 logic change in src/dreamblast.c (db_read_memory now refuses DB_MEMORY_HOLLY)"
    expected: "Host read of the Holly window returns DB_INVALID_ARGUMENT with the caller buffer unchanged"
    why_human: "The fixer flagged it as a logic change needing human review; it landed after the last full Release and sanitizer runs, and no dedicated test was added (the holly_state observer rows cover the refusal)."
---

# Phase 22: Holly Tracer Verification Report

**Phase Goal:** A guest in a new video profile programs the SPG, unmasks the vblank interrupt and counts frames in a handler (Holly state, declared progressive schedule and interrupt delivery end to end).
**Status:** human_needed (one flagged logic change; no gaps)

## Evidence kept distinct

- **Measured this run (background):** build-p22 rebuilt; `db-holly-state` exit 0, final line `PASS: holly_state ... controls=6`, `GROUP controls pass checks=140`. Python suites test_holly_model, test_holly_metadata, test_core_bound, test_evidence_contract all exit 0.
- **Recorded, not re-run:** Release full check 77 s and Debug sanitizer 136 s at plan 22-10 (before the two review fixes).
- **Source observation:** src/ has db_holly.c; `db_read_memory` line 381 refuses SYSTEM and HOLLY; Core is 2,938 lines (guard 3,117 phase stop, 3,500 milestone stop).
- **Owner decision:** bits 3 and 4 accepted on the owner's reading (KallistiOS header plus at least one emulator key). Gate verdict PASSED, owner checkpoint not-triggered (22-03-SUMMARY).
- **Unknowns / limits:** evidence is community-grade shared lineage with no hardware measurement; the latch-while-masked row is emulator behaviour inferred from code (its first re-derivation mismatched, the second matched, both kept in 22-03-REDERIVATION.md). Not upgraded here. Assembler crosscheck is deferred; TMU-before-SPG order is declared and untested.

## Observable Truths

| # | Truth (ROADMAP SC) | Status | Evidence |
|---|---|---|---|
| 1 | ISTNRM read, write-1-clear bits 3/4, IML2/4/6 masks, latch while masked, ISTEXT/ISTERR ignore writes, literals first | VERIFIED | holly_state groups bits 12, ack 145, latch 121, negatives 102, levels 45 pass; literal table committed before Core change per plan order |
| 2 | INTEVT 0x320/0x360/0x3A0 at VBR+0x600 only when level > IMASK and BL=0; IMASK unchanged; priority; IRL beats TMU0 on tie; uncleared source re-enters | VERIFIED | groups accept-matrix 201, entry-state 72, slot 32, reenter 32, priority 66 pass |
| 3 | One vblank-in/out per frame on declared 27 MHz vs 200 MHz, no drift, 21-to-520 pinned, wrap and period labelled declared | VERIFIED | groups schedule 516, status 71, split 81 pass; model diff passes; declared labels in docs section |
| 4 | Frame-counting guest counts across several 1 M-instruction run calls and not when masked | VERIFIED | group guest 176 (twelve-call guest) and controls 140 with 6 controls pass |
| 5 | One literal table with source key, grade, derived tag read by C suite and Python model; planted wrong value fails each; two lineages for bits 3/4; stop rule | VERIFIED | test_holly_model and test_holly_metadata pass (provenance, gate with 9 planted controls); gate PASSED on owner reading |

Score: 5/5. Behavior-dependent truths 2 and 4 have passing behavioral tests (state transitions exercised), not presence only.

## Requirements Coverage

| ID | Plans | Status |
|---|---|---|
| HOLLY-01 | 22-05, 22-06, 22-08, 22-09, 22-10 | SATISFIED |
| HOLLY-02 | 22-05, 22-06, 22-07, 22-08, 22-09, 22-10 | SATISFIED |
| SPG-01 | 22-02, 22-05, 22-08, 22-09, 22-10 | SATISFIED |
| VER-01 | 22-02, 22-04, 22-06, 22-07, 22-09, 22-10 | SATISFIED |
| VER-03 | 22-01, 22-03, 22-09, 22-10 | SATISFIED |

All five IDs are marked Complete in REQUIREMENTS.md. No orphans: HOLLY-03 is mapped to Phase 23 (Pending), correctly out of scope.

## Hard-gate and bound checks

Literal table, Python model, stop rule and real `video.s` write log (22-04) precede the Core change (plan order 01-04 before 05). API revision stays 6 (include diff empty, record in 22-10-API-REVISION.md). Core 2,938 lines, within bounds. No third-party corpus admitted.

## Anti-patterns

No unreferenced debt markers surfaced by the suites; review findings WR-02 and IN-01 were declined with reasons recorded (pinned by tests / owner-chosen bound). WR-01 and IN-02 fixed.

## Human Verification Required

1. **WR-01 logic change** — confirm `db_read_memory` refusing DB_MEMORY_HOLLY is the intended public-API behaviour. Automated holly_state passes after it; it is flagged only because it changed after the last full-check runs.

## Gaps Summary

None. The phase goal is achieved on community-grade evidence with no hardware measurement.

_Verifier: Claude (gsd-verifier)_

## Fingerprint refresh note (2026-12-05)

This report was written before Phase 23 and Phase 24 plans changed files it covers. The `covered_digest` was refreshed on 2026-12-05 against the retained final evidence of Phase 24 (FINAL REF 13f2315). No fresh verifier run took place, no test, lane or build was re-run for this note, and the verdict and score are unchanged.

**Covered files that changed after this report** (as listed by `verification.status`):
- `docs/verification.md`, `tests/fixtures/sh4/holly_literals.json`, `tests/test_holly_metadata.py`, `tests/test_holly_model.py`, `tests/test_holly_state.c`: Phase 23 plans and the Phase 24 outside gate and review fixes.
- `src/db_cpu.c`, `src/dreamblast.c`: Phase 23 (Holly breadth, scan-out, compiled video guest) and the single Phase 24 Core commit 618f5d4 (+47 lines, video profile only).

**Figures quoted in this report that are now historical, not regressions:**
- The Core size and line figures quoted in this report are now historical; the current Core is 3,003 lines (stop 3,500, warning 3,150, freeze commit 618f5d4).
- The Phase 22 refusal rows quoted here were extended by Phase 23 and by the Phase 24 outside gate (the ordered register sequence keeps the three Phase 23 refusal rows).

The final evidence is `24-VERIFICATION.md` and `24-CLOSURE.md` in the Phase 24 directory.
