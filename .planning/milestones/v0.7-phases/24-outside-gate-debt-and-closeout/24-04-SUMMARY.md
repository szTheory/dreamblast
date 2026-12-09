---
phase: 24-outside-gate-debt-and-closeout
plan: "04"
subsystem: tests
tags: [outside-gate, mutation-lane, holly-metadata]
requires:
  - phase: 24-outside-gate-debt-and-closeout
    provides: plan 24-03 Core commit 618f5d4
provides:
  - 13 retained outside-gate mutants (group outside), one anchored in the internal header alias rule
  - one mutant round, 13/13 killed, and the verdict OUTSIDE GATE PASSED
affects: [24-05, 24-08]
status: complete
requirements-completed: [OUT-01, QUAL-17]
actuals:
  tokens: 14000
  tasks: 2
  commits: 2
plan_head_before: b0d629897e9a48f901544ad94a58599868b8597c
plan_head_after: d54ae41946890a680bbb7243a3c997b54b95c89d
key-files:
  modified:
    - tests/fixtures/sh4/holly_mutants.json
    - tests/test_holly_metadata.py
    - tests/test_holly_mutation_lane.py
    - .planning/phases/24-outside-gate-debt-and-closeout/24-OUTSIDE-GATE.md
key-decisions:
  - "No fix round was needed; no Core, model or expectation edit"
completed: 2026-12-05
---

# Phase 24 Plan 04: Outside gate mutant round Summary

One mutant round on the gate code killed all 13 new mutants by group outside and the named case; the verdict is `OUTSIDE GATE: PASSED (core delta +47 lines, total 3003, mutants 13/13 killed)`.

## Tasks and commits

| Task | Result | Commit |
|---|---|---|
| 1 Retain mutants, run the round | 13 rows added; `src/db_internal.h` added to the Holly Core file list and `outside` to the mutant groups; counts 32 to 45 | db1a41c |
| 1 Record the round | MUTANT ROUND: 13/13 killed; LANE SECONDS line | d54ae41 |
| 2 Verdict | PASSED line; p24-gate validated live; no revert needed | d54ae41 |

## Results

- Measured: `ctest -R '^(holly_provenance|holly_mutation_lane)$'` passed, run alone on a quiet host. Lane 19.64 s native (bound 60). `LANE SECONDS: native=19.64 bound=60 mutants=45`.
- Measured: the lane result line `PASS: holly_mutation_lane baseline=pass killed=45/45 self-controls=8/8` (verbatim line captured from a second run of the same lane on the unchanged tree, 18.68 s; the first run used `--output-on-failure` and printed nothing on pass).
- Measured: `LINE CHECK`: `PASS: core_bound record stage=p24-gate total=3003 limit=3060 verdict=WITHIN`; judged run `PASS: outside_video_run exit=fetch-fault pc=0 vram=27c12cd447c7 reset=equal controls=2/2 rejected`; `git diff --quiet 618f5d4 -- src include` exits 0 (no Core edit in this plan).
- Mutants chosen from the plan's list: rows-in-scene-profile, all-program-rows, alias program-only (header), CCR any value, cable word non-zero, cable long not stored, SOF2 tuple condition dropped, size-word condition dropped, cursor ignored, value check dropped, cursor not reset; plus two extras (cable long not reset, cable and sequence resolved in the scene profile). The cable word is covered by one row; a separate non-VGA-code row was not added.

## Deviations from Plan

**1. [Observation]** The per-mutant kill lines for the SOF2 mutant were not in the filtered second-run excerpt (the filter pattern skipped ids with a digit); the lane asserts every mutant is killed by its named case, and the lane passed with 45/45, so it was killed by sequence-sof2-before-control. Otherwise none: no survivor, no fix round, no drop trigger.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

- Commits db1a41c and d54ae41 are ancestors of HEAD; `git diff --quiet 618f5d4 -- src include` exits 0.
