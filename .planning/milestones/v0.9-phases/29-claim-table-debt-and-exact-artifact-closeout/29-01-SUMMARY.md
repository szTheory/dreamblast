---
phase: 29-claim-table-debt-and-exact-artifact-closeout
plan: 01
subsystem: verification-evidence
tags: [claim-table, inventory, pvr-test-card, ledger-pin, public-text]

# Dependency graph
requires:
  - phase: 28-visible-result-native-scene-host-and-pvr-test-card
    provides: the two registered test-card suites, the 80 = 58 + 22 inventory and the Phase 28 PVR test-card evidence section
provides:
  - a one-page Proves / Does not prove / Proving test table beside "What is and is not qualified"
  - an audited public-text scan for PVR/TA rendering, textures, scan-out, frame rate, hardware accuracy and game compatibility
  - a recorded point-in-time inventory of 80 = 58 + 22 with the control-ledger digest and entry count
affects: [29-02, 29-03]

actuals:
  tokens: 1191
  tasks: 3
  commits: 1
  plan_head_before: 8911487b8ce2c8c04909f7a25c63c5058e1371c3
  plan_head_after: 8911487b8ce2c8c04909f7a25c63c5058e1371c3

tech-stack:
  added: []
  patterns:
    - every claim-table row names a suite in the canonical portable inventory, asserted by a machine check
    - a public-text audit that fails on any un-negated occurrence of the six non-claim families
    - inventory pins re-derived from the live files in one verify rather than stored in the plan

key-files:
  created:
    - .planning/phases/29-claim-table-debt-and-exact-artifact-closeout/29-INVENTORY.md
  modified:
    - docs/verification.md

key-decisions:
  - "The claim table has four rows: full-frame byte equality and descriptor; admitted guest identity, source revision and four-register tuple; eight-bar order, colours and sentinel; unchanged scene profile with Core/loader bounds."
  - "Every 'Does not prove' cell carries a negation; the first row names all six non-claim families and states display is corroboration from the separate background native lane, never a canonical or pixel proof."
  - "All inventory pins already agreed at 80 = 58 + 22, so no pinned file changed and no implementation/test commit was made; zero is within the DOC-01 two-commit limit."
  - "29-INVENTORY.md is labelled POINT-IN-TIME because 29-02's IN-11 re-pin changes the ledger; the enforced pin is the last LEDGER_PINS element after that re-pin."

duration: 2min
completed: 2026-12-10
status: complete
---

# Phase 29 Plan 01: Claim Table and Canonical Inventory Summary

One-page claim/over-claim table wired to canonical portable suites, public overclaim wording audited clean, and the 80 = 58 + 22 inventory recorded with its point-in-time control-ledger pin.

## What Was Done

### Task 1 (tracer): one claim row wired end-to-end

Added `### Claim table` as the first subsection of `## What is and is not qualified` in
`docs/verification.md`, with the exact three-column header `| Proves | Does not prove | Proving test |`
and one row for `pvr_test_card_contract`. The tracer gate re-ran the full `<verify>` under auto mode:
the public group passed (`PUBLIC-FILES scanned=220`) and the inline assertion confirmed the row is
wired to a suite in the canonical portable inventory. Verified end-to-end, so expansion proceeded.

### Task 2: complete the claim table and audit public wording

Expanded the table to four rows:

| Proves | Proving test |
|---|---|
| Full-frame byte equality plus the descriptor | `pvr_test_card_contract` |
| Admitted guest identity, source revision 38,405 and the four-register tuple at workpoint 153,641 | `pvr_test_card_provenance`, `pvr_test_card_contract` |
| Eight-bar order, colours and last-pixel sentinel | `pvr_test_card_provenance`, `pvr_test_card_contract` |
| Unchanged scene profile with Core and loader bounds, API revision 8 | `scene_framebuffer`, `core_bound`, `elf_loader_bound` |

Every proving test is a name in the portable array. The first row's "Does not prove" cell names all
six non-claims (PVR/TA rendering, textures, scan-out, frame rate, hardware accuracy, game
compatibility) and states that display is corroboration from the separate background native lane,
never a canonical or pixel proof.

**Public-text audit (reviewed lines).** The scan covers `README.md` and `docs/verification.md`. Every
occurrence of the six families is already a negation or non-claim, so no positive overclaim needed
correction and `README.md` was not modified.

- `README.md`: 437, 444
- `docs/verification.md`: 267, 442, 951, 963, 1042, 1070, 1111, 1239, 1276, 1277, 1297, 1298, 1299,
  1300, 1311, 1340, 1378, 1381

The machine check fails if any occurrence lacks a negation marker on its line or within the 12
preceding lines; it passed.

### Task 3: verify every inventory pin and record the inventory

All six pin sites already agreed, so no pinned file changed:

| Site | Live value |
|---|---|
| `tests/required-suites.json` | required 80, portable 58, local-toolchain 22; partition holds; both test-card suites in required and portable |
| `tools/verification.py` `LEDGER_PINS` | last element `cb5e4b74…c074`, 659 entries |
| `tests/required-controls.json` | raw SHA-256 `cb5e4b74…c074`, 659 entries |
| `docs/verification.md` | exact inventory sentence 80 / 58 / 22 |
| `tests/test_scene_qualification.py` | asserts 80 / 58 / 22 and the tier partition; 22 tests pass |
| `CMakeLists.txt` | both suites registered and in the 60-second `TIMEOUT` property |

Wrote `29-INVENTORY.md` with the counts, both suite names, the control-ledger digest and entry count,
the exact commands, and a `POINT-IN-TIME` label noting that 29-02's IN-11 re-pin supersedes the
recorded pin.

## Verification

- `python3 -I tests/test_evidence_contract.py --group public` — passed (`PUBLIC-FILES scanned=220`, 4/4 public controls).
- Claim-table inline assertions (Tasks 1 and 2) — passed; 4 rows, three-column header, all proving tests portable, all six non-claim families present.
- Task 3 inventory assertion — `PASS: inventory 80 = 58 + 22; point-in-time ledger pin cb5e4b747ae4 659`.
- `python3 -I tests/test_scene_qualification.py` — 22 tests, OK.

## Deviations from Plan

None - plan executed exactly as written. All inventory pins already agreed, so the implementation/test
commit unit was correctly skipped (zero is within the DOC-01 two-commit limit).

## Commit Discipline

One commit (the docs/SUMMARY unit): `docs/verification.md`, `.planning/phases/29-.../29-INVENTORY.md`
and this SUMMARY. `README.md` was staged but unchanged. No implementation/test commit was needed
because no pinned file changed. STATE.md and ROADMAP.md bookkeeping stays inside the step per the
plan's commit discipline, so it is not a third commit.

## Known Stubs

None.

## Threat Flags

None. The changes are documentation and a planning record; no new endpoint, auth path, file-access
pattern or trust boundary was introduced.

## Self-Check: PASSED

- All eight expected files exist, including the created `29-INVENTORY.md` and this SUMMARY.
- No pinned file changed: `git status --porcelain` is empty for `tests/required-suites.json`,
  `tests/required-controls.json`, `tools/verification.py` and `tests/test_scene_qualification.py`.
- `docs/verification.md` changed by 9 inserted lines (the claim-table subsection).
- The plan's one docs/SUMMARY commit is created immediately after this file; the measured commit
  count for the plan is 1.
