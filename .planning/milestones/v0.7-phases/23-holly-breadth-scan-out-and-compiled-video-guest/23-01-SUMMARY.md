---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
plan: "01"
subsystem: verification
status: complete
tags: [holly, spg, stops, mutants, asymmetry, line-check, provenance]
requires:
  - phase: 22-holly-tracer
    provides: Holly unit, literal table, schedule model, provenance groups, line stages (22-01 to 22-10)
provides:
  - Phase line stages p23-gate 2938, p23-stops 3010, p23-scanout 3150, p23-final 3150 with counted controls
  - p23-gate record validated live at 2,938 and the fixed phase base 367520f
  - holly_stops.json, a 38-row refusal table with the stop observed in source per row
  - holly_mutants.json, 25 retained mutants and 3 excluded equivalents
  - holly_asymmetry.json, committed asymmetry data cross-checked against the parsed C suite
  - four new literal rows (clock bit 23, progressive class 524, 859-column LOAD, pair d)
  - stops-table and mutants-table provenance groups (13 planted controls, 14 ledger lines)
  - 859-column model literal 165,438 with a refused plus-25 control
affects: [23-02, 23-03, 23-04, 23-05, 23-06, 23-09, 23-10]
actuals:
  tokens: 24500
  tasks: 3
  commits: 3
plan_head_before: 84ed580b8da2ac08d58d217228bb775c8e1003a9
plan_head_after: 2d645cd75265c169f370b22384ae4b9c50fde5eb
key-files:
  created:
    - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-LINE-CHECKS.md
    - tests/fixtures/sh4/holly_stops.json
    - tests/fixtures/sh4/holly_mutants.json
    - tests/fixtures/sh4/holly_asymmetry.json
  modified:
    - tests/test_core_bound.py
    - tests/test_holly_metadata.py
    - tests/test_holly_model.py
    - tests/fixtures/sh4/holly_literals.json
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "Stop codes are not unified: value refusals stay DB_STOP_UNSUPPORTED_OPCODE, address refusals stay STORE_FAULT or LOAD_FAULT."
  - "The new-core-work rows (pal-load-vcount-624, load-clock-bit-clear, clock-bit-cleared-running) are accepted today and carry the planned stop; the lint requires UNSUPPORTED_OPCODE for them."
  - "A planned asymmetry row (pair d, the two 859-column cases) is allowed only while its word is absent from the suite; the lint refuses it once the suite holds it, so the owning plan must flip it to pinned."
  - "Pending mutants carry null anchors until the plan that lands the code pins them through the append-only repinned list."
requirements-completed: [HOLLY-03, SPG-02, VER-02]
metrics:
  duration: about 45 minutes (start time not recorded; estimated from file timestamps)
  completed: 2026-12-05
---

# Phase 23 Plan 01: Validity gate, refusal table, mutant table, asymmetry data and 859-column literal Summary

The phase starts at 2,938 Core lines with four enforced stages, a 38-row refusal table checked against the Core source (and against a throwaway probe of every row), 25 named mutants (15 killed by the existing suite, one survivor that only 859 columns can kill, 3 equivalents proven to pass), and asymmetry data the lint holds equal to the C suite, with no byte changed under src or include.

## Results

- Task 1 (67e7d5c): LIMITS23 with a literal assert, merged into the stage lookup; 3150 typed as a copy of the existing hard limit with a comment (tools/linux_portable.py untouched). Counted controls: p23-gate WITHIN 2938 and STOP 2939 with both inverse refusals, p23-stops WITHIN 3010 and STOP 3011 with its inverse, p23-scanout and p23-final WITHIN 3150 and STOP 3151 with inverses, a wrong limit, a stale total, and a projection refusal. `23-LINE-CHECKS.md` holds `BASE phase: 367520f` and `LINE CHECK p23-gate: WITHIN total=2938 limit=2938`; `test_core_bound.py --record ... --stage p23-gate --live` prints `PASS: core_bound record stage=p23-gate total=2938 limit=2938 verdict=WITHIN`. STOP22, WARN22, CORE_LIMIT, LIMITS22 and the frozen tables are unchanged.
- Task 2 (f0aa1d5): `holly_stops.json` (schema 1) has 38 rows: 10 value refusals (UNSUPPORTED_OPCODE), 15 address refusals (STORE_FAULT or LOAD_FAULT), 4 accepted rows, 3 new-core-work rows, 6 profile rows (scene, program, diagnostic; ISTNRM store and SPG_STATUS load). The PAL row records that the VBLANK_INT store is accepted and the SPG_LOAD store (step 1) stops. Four literal rows were added and required (`fb-r-ctrl-bit23-clock` community-1 from sources C and K, `progressive-class-vcount-524`, `guest-load-859-columns`, `guest-vint-pair-d`); three conflict rows now name their case id. New group `stops-table` with five planted controls (wrong code, unknown status, duplicate id, absent function, absent literal).
- Task 3 (2d645cd): `holly_mutants.json` has 25 retained rows (19 existing-code with anchors matching once now, 6 pending-core) and 3 excluded equivalents. `holly_asymmetry.json` has 6 pair rows, 14 LOAD rows, 3 mask rows, 10 IMASK rows, 16 sentinel rows and 3 named exemptions. New group `mutants-table` with eight planted controls. `tests/test_holly_model.py` gained the literal 165,438 (out line 26 at 859 columns: 4,466,800 = 27 x 165,437 + 1), a refused plus-25 control (gives 165,437) and 1,575 agreements of both roundings at 858 columns (lines 0..524, frames 0..2); `PASS: holly_model literals=63 controls=8`.
- Verification run at the end: core_bound default and record modes pass; `--group provenance` prints gate 9, model 10, mutants-table 8, stops-table 5 (rows=38), suite 5, table 14 (rows=64), words 5 controls; evidence_contract (`ledger-controls=16/16 public-controls=3/3 public-files=clean`) and tier_contract (`portable=49 local_toolchain=17 controls=31/31`) pass; `git diff --quiet 367520f -- src include tools/linux_portable.py` is empty. All 56 holly_provenance ledger lines occur exactly once in the suite output (checked by script; the ledger now has 549 entries, last pin 229ef32f...).

## Scratch runs (recorded, nothing written in the repository)

Probe of the stop table: each row was turned into a small guest (generated in the scratchpad) and run against the unmodified Core in its profile; every row matched (value refusals stop at the stated step with UNSUPPORTED_OPCODE and the register as fault address, address rows with STORE_FAULT or LOAD_FAULT, accepted rows run on, the three new-core-work rows are accepted today, diagnostic rows needed a doubling sequence because that profile has no PC-relative loads).

Mutant run of the 15 existing-code rows whose group exists now (Release flags of the lane, `-std=c17 -O1 -Wall -Wextra -Wpedantic`, no warnings, first failing line of `--group <g>`):

| Mutant | Group | First failing row | Result |
|---|---|---|---|
| vblank-bits-swapped | bits | pair-a (the first stderr line is a diagnostic `bits sweep: n=133483 value=0x00000008 expected=0x00000010`, the FAIL line follows) | killed |
| vblank-fields-swapped | schedule | pair-a-four-frames (test_holly_state.c:1709) | killed |
| wrap-off-by-one | schedule | pair-a-four-frames (:1699) | killed |
| ceil-plus-25 | status | none | SURVIVED (all existing rows are 858 columns); killed only by the planned case col859-out26-before |
| status-wrap-off-by-one | status | frame-wrap (:1808) | killed |
| auto-clear-on-accept | reenter | uncleared (:845) | killed |
| no-latch-while-masked | latch | unmask (:865) | killed |
| write-zero-clears | ack | phase-1 (:755) | killed |
| write-clears-all | ack | phase-1 (:755) | killed |
| iml4-level-as-6 | levels | iml4 (:956) | killed |
| intevt-level4-as-level2 | levels | iml4 (:956) | killed |
| imask-compare-ge | accept-matrix | l6-imask6 (:845) | killed |
| slot-rule-dropped | slot | slot (:665) | killed |
| tie-goes-to-tmu | priority | irl6-wins-tie-with-tmu6 (:1635) | killed |
| imask-changed-on-accept | entry-state | level6-imask5 (:1187) | killed |

Not runnable now (group absent): tmu-first-fire-dropped (determinism), retime-accepted (stops), reset-keeps-holly (determinism), old-profile-holly-window (profiles). The three excluded equivalents (fire-order-swap, host-holly-read-refusal-removed, status-split-form) each passed the whole unmodified-group suite, as did the baseline.

## Line record

| Stage | Limit | Measured |
|---|---|---|
| p23-gate | 2,938 | 2,938 WITHIN |
| p23-stops | 3,010 | not yet measured (no Core edit) |
| p23-scanout, p23-final | 3,150 | not yet measured |

No limit was raised. The Core is unchanged since 367520f.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] Plus-25 rounding helper scaled in the wrong unit**
- **Found during:** Task 3 (model literal)
- **Issue:** my first plus-25 offset function added 25 to a numerator in hertz (200,000,000 x pixels), so it matched the ceiling at 858 columns by accident of units being wrong in the other direction (it differed at line 1).
- **Fix:** the helper now divides both clocks by one megahertz first, as the Core does (pixels x 200 + 25 over 27).
- **Files modified:** tests/test_holly_model.py
- **Commit:** 2d645cd

**2. [Rule 2 - Missing critical] Two extra planted controls**
- The plan counted six planted controls for the mutant and asymmetry lint; the lint also has the duplicated-IML and duplicated-IMASK rules the must-have text names, so two more controls (eight in all) prove them. Ledger lines and the pin cover all eight.

### Additions that follow from the plan text
- Mutant rows carry a `lands_with` label (stops, clock-mask, scanout) for the pending rows; asymmetry rows carry a `state` (pinned, planned, control) and planned rows a `lands_with` label. A planned row is refused by the lint once its word appears in the suite.
- `case` for each existing-code mutant is the first failing suite row (`row=` in the current suite output). The suite does not print `case=` yet, so a lane that judges by ` case=<id> ` (plan 23-04) must either read `row=` or wait for the stops group to print case ids.

**Total deviations:** 1 auto-fixed bug (own code), 1 added check. **Impact:** none on scope; counts in the plan (25 retained, 3 excluded) hold.

## Known Stubs

None. The pending mutants (null anchors) and the planned asymmetry rows are tracked contract rows, not stubs.

## Threat Flags

None. The only new input is fixture JSON read through the strict loader; the source pages for the clock bit were re-read into the scratchpad only (page text not copied).

## Blockers and next actor

- Orchestrator: before plan 23-03 starts, one fresh-context review of holly_stops.json, holly_mutants.json and holly_asymmetry.json against src/, recorded as `.planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-01-REVIEW.md` (first line `REVIEW: PASS` or `REVIEW: FINDINGS`). The executor cannot spawn it.
- Plan 23-02 must update `guest-fb-r-ctrl-store` and the asymmetry sentinel rows for the clock prologue arrays; the `mutants-table` lint will refuse any edit of db_holly.c, db_cpu.c or dreamblast.c that moves an existing-code anchor until the anchor is updated and a repinned entry appended.

## Self-Check: PASSED

Created files exist: 23-LINE-CHECKS.md, holly_stops.json, holly_mutants.json, holly_asymmetry.json. Commits 67e7d5c, f0aa1d5 and 2d645cd are ancestors of HEAD; `git rev-list --count 84ed580..HEAD` measured 3 before this summary commit. All task acceptance criteria re-run and pass.
