---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
plan: "06"
subsystem: testing
tags: [holly, spg, status, mutation-lane, rounding, c, python]

requires:
  - phase: 23-holly-breadth-scan-out-and-compiled-video-guest
    provides: mutant table, asymmetry data, state probe and determinism group from plans 23-01 to 23-05
provides:
  - 859-column ISTNRM cases that kill the ceil-plus-25 rounding mutant
  - SPG_STATUS boundary sweep (18 rows, 858 and 859 columns) recomputed through the independent model
  - holly_mutation_lane, a portable serial suite killing 29 of 29 runnable mutants by pinned group and case
affects: [23-07, scan-out plans, phase verification]

actuals:
  tokens: 60000
  tasks: 3
  commits: 4
plan_head_before: 888126a5bb84ebdfa8a1555c9ac78e45895b97f4
plan_head_after: f041600178a72d8ebbdb87fa3f4faea5505e14ef

tech-stack:
  added: []
  patterns:
    - "Row-level patching of one guest array (pair and LOAD per row) instead of a second copy of the array"
    - "Diagnostics printed after the FAIL line (CHECK_NOTE) so a lane judges the failure line"

key-files:
  created: []
  modified:
    - tests/test_holly_state.c
    - tests/test_holly_metadata.py
    - tests/test_holly_mutation_lane.py
    - tests/fixtures/sh4/holly_asymmetry.json
    - tests/fixtures/sh4/holly_mutants.json
    - tests/fixtures/sh4/holly.json
    - tests/required-suites.json
    - tests/required-controls.json
    - tests/test_scene_qualification.py
    - tools/verification.py
    - CMakeLists.txt
    - docs/verification.md

key-decisions:
  - "The 859-column and sweep rows patch the existing stat guest per row (pair and LOAD words) rather than adding a second guest array, so no new word array, digest or crosscheck entry was needed"
  - "Lane prints per-mutant time on a separate MUTANT-TIME line so the MUTANT line is deterministic and can sit in the controls ledger"

patterns-established:
  - "A mutant row moves from pending-core to existing-code only through an appended repinned entry"
  - "Status sweep rows are recomputed from tools/spg_model.py in the metadata suite with planted refusals"

requirements-completed: []

duration: 90min
completed: 2026-12-05
status: complete
---

# Phase 23 Plan 06: Holly mutation lane and status boundary cases Summary

**The 859-column case kills the plus-25 rounding mutant, an 18-row STATUS sweep matches the independent model, and a registered portable lane kills 29 of 29 runnable mutants by pinned group and case with 8 of 8 self-controls.**

## Performance

- **Duration:** about 90 min
- **Completed:** 2026-12-05
- **Tasks:** 3 of 3
- **Files modified:** 12 (no file under src/ or include/)

## Accomplishments

- Cases `col859-out26-before` and `col859-out26-at` read ISTNRM with LOAD 0x020C035A and pair 0x001A0104. The read at anchor offset 165,437 is 0 and at 165,438 is 0x10. `ceil-plus-25` is killed by `col859-out26-before` through the lane runner. A scratch copy of the suite with every 859-column row removed lets the mutant survive, which shows the 858-column rows cannot see it.
- The status table has 18 guest read rows (858 and 859 columns): anchor, lines 0/1, 20/21, 25/26 (859 out event), 259/260 (in event), 260/261, 523/524, and the 524/0 wrap. Each is hand-derived in its comment and recomputed through `tools/spg_model.py` by the metadata suite (`--group sweep`, three planted refusals: off-by-one line, wrong column count, dropped boundary). Bits 31:10 read zero in every read; other flag bits are zero by declaration, not sourced.
- `holly_mutation_lane` runs all 29 existing-code mutants (27 were already killed at the start; `ceil-plus-25` joined and the bits-group diagnostic ordering was fixed), lists the 2 pending scan-out rows by id, and runs 8 self-controls (zero-match anchor, double-match anchor, unchanged edit, comment-only survivor, one-wrong-literal, group mismatch, case mismatch, isolation).
- Registered as a portable suite with RUN_SERIAL, TIMEOUT 60, counted in `holly.json` tiers, `required-suites.json` (69 suites, 51 portable, 18 local-toolchain), the controls ledger (597 entries, new pin), the metadata tier check and the docs inventory sentence plus a mutation-lane paragraph.

## Measured results

- Lane, 4 workers, whole suite wall time 10.5 s (`time -p`): mutant phase 5.1 s wall, mean 0.7 s per mutant when four run together (0.4 to 0.6 s alone), baseline build and 8 self-controls the rest.
- Full portable ctest on the Release build: 51 of 51 passed in 75.9 s, including `timer_mutation_lane` (deferred item 1, fixed by the orchestrator in 888126a) and `holly_mutation_lane`.
- Sanitizer (Debug, ASan and UBSan) build of `db-holly-state`: all groups pass. The lane and the full portable ctest were run on the Release build only; the sanitizer build was not run through ctest.
- Core size unchanged (`git diff --quiet BASE p23-06 -- src include` exits 0).

## Task Commits

1. Record BASE p23-06 - `a4147ed`
2. Task 1: 859-column case end to end - `b810625`
3. Task 2: STATUS sweep against the independent model - `2826c27`
4. Task 3: full lane, self-controls, registration - `f041600`

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Plan counts were stale**
- **Found during:** Task 3
- **Issue:** The plan says 23 existing-code rows and 2 pending; the table has 28 existing-code rows before this plan, 29 after `ceil-plus-25` lands, and 2 pending (`format-flip`, `scene-accepts-vga`).
- **Fix:** The lane asserts 29, 2 and 0 (existing, pending, dropped); retained total stays 31.

**2. [Rule 1 - Bug] Bits group diagnostic judged as the failure (deferred item 2)**
- **Found during:** Task 3
- **Fix:** New `CHECK_NOTE` macro prints the `bits sweep:` diagnostic after the FAIL line; `tests/mutation_lane.py` is untouched, so the float and timer lanes were not affected (timer lane re-run in the full ctest).
- **Commit:** `2826c27`

**3. [Rule 3 - Blocking] Existing checks tied to the old state**
- `tests/test_holly_metadata.py`: the planted rounding-858 control used a case that is no longer allowed to be absent from the suite; it now uses the quoted `first-line` case plus a matching `patched` LOAD row. A `patched` asymmetry state was added for rows that patch a pinned guest array, with a check that the word is a suite LOAD define.
- `tests/test_scene_qualification.py` (not in the plan's file list) hard-codes the inventory (51 portable) and was updated.

**4. [Plan wording] No new guest array**
- The plan describes a guest storing the pair, setting IML6 bit 4 under IMASK 15 and storing LOAD. The existing stat guest already latches ISTNRM bit 4 independently of the mask (the `latch-at-out` row), so rows patch its pair and LOAD words instead. The assembler crosscheck group was still run (`PASS: holly_encoding_crosscheck guests=27 words=1088`) and is unchanged because no array was added.
- Task 1's C commit also carries the sweep rows of Task 2 (one file, committed once); the model recomputation and its controls are in the Task 2 commit.

**Total deviations:** 4, none touching src/ or include/.

## Plan verify annotations

- Task 1 verify 2 annotated `[HEAD=error:1]` for the lane with `--only ceil-plus-25`: observed HEAD before the work was an error (the mutant row was pending-core and not selectable), matching the annotation. After the work it exits 0.
- The crosscheck verify annotated `[HEAD=error:2]` was not checked at HEAD; it passes now.

## Known Stubs

None.

## Threat Flags

None. The lane builds mutated copies only inside a private temporary directory (T-23-13) and the case-matching judge plus the group and case mismatch self-controls cover T-23-14.

## Next Phase Readiness

- Remaining pending rows `format-flip` and `scene-accepts-vga` land with the scan-out plan; they will need `status: existing-code` through an appended `repinned` entry and `EXPECTED_MUTANTS` / `EXPECTED_PENDING` in the lane moved by that plan.
- Deferred items 1 and 2 in `deferred-items.md` are resolved.

## Self-Check: PASSED

Commits `a4147ed`, `b810625`, `2826c27`, `f041600` are ancestors of HEAD; `tests/test_holly_mutation_lane.py` and the edited fixtures exist.
