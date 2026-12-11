---
phase: 29-claim-table-debt-and-exact-artifact-closeout
plan: 02
subsystem: verification-evidence
tags: [debt-triage, info-fixes, ledger-pin, state-archive, review-scope]

# Dependency graph
requires:
  - phase: 29-claim-table-debt-and-exact-artifact-closeout
    plan: 01
    provides: the claim table, the audited public text and the point-in-time 80 = 58 + 22 inventory
provides:
  - a single disposition table with fixed, accepted and deferred rows, each fixed row naming live evidence
  - the six cheap Phase 28 Info fixes with two new ledgered negative controls
  - a re-pinned 661-entry control ledger
  - a short STATE.md with the long history archived verbatim
  - the independent-review scope and hand-back in 29-DISPOSITION.md
affects: [29-03]

actuals:
  tokens: 20968
  tasks: 3
  commits: 2
  plan_head_before: 98354f50a08a7f892ff98d798b8b4ce285a1ae74
  plan_head_after: 02e1996

tech-stack:
  added: []
  patterns:
    - one disposition table where every carried finding has exactly one fixed, accepted or deferred row
    - each fixed row names the live command from the plan's own verification
    - negative controls are exercised, printed and ledgered in the same commit as the fix

key-files:
  created:
    - .planning/phases/29-claim-table-debt-and-exact-artifact-closeout/29-DISPOSITION.md
    - .planning/milestones/v0.9-STATE-HISTORY.md
  modified:
    - .planning/STATE.md
    - tests/test_pvr_test_card_fixture.py
    - tests/test_pvr_test_card_contract.py
    - tests/test_scene_qualification.py
    - tools/check_test_card_host.py
    - tests/required-controls.json
    - tools/verification.py

key-decisions:
  - "IN-03 derives the expected probe triples from the frozen pattern spec (x=0, cumulative y, sentinel x/y) and refuses a changed bar row."
  - "IN-09 parses the public header's DB_SCENE_* and DB_PVR_FB_* constants and cross-checks the manifest profile, entry/load/stack and four register addresses; the four register values stay pinned as the declared recipe."
  - "The two new controls are ledgered as pvr_test_card_provenance full-tier entries, and the contract PASS line moves to nine named negative controls in the same commit as the 661-entry raw ledger pin."
  - "The implementation unit was committed before the review scope was written so PRODUCT COMMITS records the live post-implementation count (30), not a pre-commit guess."
  - "STATE.md keeps the current-state sections and all 14 deferred identifiers; the Performance Metrics, per-plan table, Accumulated Context, Completed Local Milestone, old Operator Next Steps and old Deferred Items table moved verbatim to v0.9-STATE-HISTORY.md."

duration: 12min
completed: 2026-12-10
status: complete
---

# Phase 29 Plan 02: Debt Triage, Six Info Fixes and Review Scope Summary

One authoritative debt table with live evidence, six cheap Phase 28 Info fixes with two new negative
controls, a re-pinned control ledger, a short STATE page backed by a verbatim archive, and a precise
independent-review scope.

## What Was Done

### Task 1: Triage the carried debt and archive the long STATE history

Wrote `29-DISPOSITION.md` with the required columns (`Finding`, `Class`, `Disposition`, `Evidence`,
`Owner`, `Trigger`, `Reason`) and one row per carried finding:

- Fixed: IN-03, IN-04, IN-05, IN-09, IN-10 and IN-11, each naming the Task 2 verification command or
  the printed control line that proves it.
- Deferred with owner `project owner` and a concrete trigger: IN-01, IN-02, IN-06, IN-07, IN-12,
  P18-WR-04, P18-WR-08, P18-WR-09, P19-IN-04, LINUX2-holly_mutation_lane, alias-read-bus,
  holly-stops-deciding-function, suite-video-profile-comment and WR-05 (re-armed to the next
  public-API change or v0.10 planning).
- Accepted with a reason: the older loader pure-transform finding as `V08-IN-02` and the
  26-security-stub-sha record as `V08-security-stub-sha`.

Row-count line: 22 rows; 6 fixed; 2 accepted; 14 deferred.

Moved the long history verbatim to `.planning/milestones/v0.9-STATE-HISTORY.md`: Performance
Metrics with the per-plan table, Accumulated Context decision lists, the old Deferred Items table,
Completed Local Milestone and the old Operator Next Steps. Rewrote `.planning/STATE.md` as a 95-line
current-state page that keeps Project Reference, Current Position, Active Decisions, the triaged
Deferred Items table (all 14 identifiers), Blockers/Concerns, Next Actor, Boundaries and Stops, and
Session, with an explicit archive pointer.

### Task 2: Fix the six cheap Phase 28 Info findings and re-pin the ledger

- **IN-03** — added `PROBE_TRIPLE`, `expected_probe_xy(spec)` and `expected_probes` so
  `check_literal_probes` compares `(x, y, word)` triples; a changed bar row is refused with
  `CONTROL probe-coordinates refused: probe coordinates differ from the pattern spec`.
- **IN-04** — added `PVR_TEST_CARD_CTEST` and a guard loop asserting both `add_test` registrations
  and the joint `set_tests_properties(... TIMEOUT 60)` membership.
- **IN-05** — replaced the local `_manifest_digest` definition with
  `_manifest_digest = launch_services.manifest_digest`; the now-unused `hashlib` and `os` imports
  were removed (IN-10).
- **IN-09** — added `check_header_contract(profile, registers, header_text)` and header parsing for
  `DB_SCENE_*`/`DB_PVR_FB_*`; a changed `DB_SCENE_RAM_SIZE` is refused with
  `CONTROL header-profile refused: manifest profile ram_size differs from DB_SCENE_RAM_SIZE`.
- **IN-10** — removed the unused `import os`.
- **IN-11** — changed the contract PASS line to nine named negative controls in both the suite and
  `tests/required-controls.json`, added the two new provenance controls, and appended the new
  `LEDGER_PINS` element `049ef58f...b75c` with 661 entries in the same commit.

### Task 3: Add the independent-review scope and hand back

Appended `## Review scope` to `29-DISPOSITION.md` with `DIFF BASE: 459cc5a...d98b`, the live
`PRODUCT COMMITS: 30`, the changed files by area, six focus areas, both review record names, the
scoped re-review rule and the post-freeze fix rules. A literal `## Scoped re-review` heading records
the required re-review form, including the `REVIEW FIX: none` path when the review finds nothing.
The executor did not run the review and did not edit a product file in this task.

## Verification

- `python3 -I tests/test_pvr_test_card_fixture.py build-p28/db-pvr-testcard` — passes; prints both
  new `CONTROL` lines and the provenance PASS line.
- `python3 -I tests/test_pvr_test_card_contract.py build-p28/db-pvr-testcard` — passes; prints the
  nine-control PASS line.
- `python3 -I tests/test_scene_qualification.py` — 22 tests, OK; the new CTest guard covers both
  test-card registrations and their timeout membership.
- `python3 -I tests/test_evidence_contract.py` — ledger group 16/16, public group 4/4.
- Task 2 inline assertion — `PASS: six Info fixes and ledger pin 049ef58ff02a 661`.
- Task 1 verify — `PASS: debt triage, short STATE and archive`.
- Task 3 verify — `PASS: review scope (product commits 30)`.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] Removed the now-unused `hashlib` import**
- **Found during:** Task 2 (IN-05)
- **Issue:** Replacing the local `_manifest_digest` with the shared alias left `hashlib` unused, the
  same dead-code class as IN-10's `os` import.
- **Fix:** Removed `import hashlib` together with `import os`.
- **Files modified:** `tools/check_test_card_host.py`
- **Commit:** 02e1996

**2. [Rule 1 - Bug] Fixed the header-expression parser's parenthesis stripping**
- **Found during:** Task 2 (IN-09)
- **Issue:** `value.strip('()')` removed both trailing `)` characters from
  `(DB_PVR_BASE + UINT32_C(0x44))`, leaving an unparsable term.
- **Fix:** Strip only one outer pair of parentheses before splitting on `+`.
- **Files modified:** `tests/test_pvr_test_card_fixture.py`
- **Commit:** 02e1996

No other deviations. The implementation unit was committed before the review scope was written so
the `PRODUCT COMMITS` line records the live post-implementation count.

## Commit Discipline

Two commits per the plan's DOC-01 rule:

1. `02e1996` — `fix(29): close the six Phase 28 Info findings and re-pin the ledger` (the six
   implementation/test files).
2. The docs/SUMMARY unit — `docs(29): triage debt, archive STATE history and scope the review`
   (this SUMMARY, `29-DISPOSITION.md`, `STATE.md`, `v0.9-STATE-HISTORY.md`).

Bookkeeping stays inside the step; no per-task commits.

## Known Stubs

None.

## Threat Flags

None. The changes are local tests, a tool helper, planning records and a ledger pin; no new endpoint,
auth path, file-access pattern or trust boundary was introduced.

## Self-Check: PASSED

- `29-DISPOSITION.md`, `STATE.md`, `v0.9-STATE-HISTORY.md` and all six implementation files exist.
- The implementation commit `02e1996` is an ancestor of HEAD.
- `STATE.md` is 95 lines and carries every deferred identifier; the archive carries every moved
  section and old debt row.
- The control ledger is re-pinned at `049ef58f...b75c` with 661 entries, and the evidence-contract
  ledger group passes.
