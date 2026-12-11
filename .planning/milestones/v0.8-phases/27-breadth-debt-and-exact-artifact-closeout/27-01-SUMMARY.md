---
phase: 27-breadth-debt-and-exact-artifact-closeout
plan: 01
subsystem: testing
tags: [canonical-check, inventory, elf-loader, provenance, mutation-lane, ledger-pin, evidence]

requires:
  - phase: 25-bounded-elf32-parser-and-flatten
    provides: four portable loader suites, loader bound, provenance and mutation lane
  - phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
    provides: local elf_consumer_contract suite and the 78-suite inventory
provides:
  - measured canonical check evidence for 78 = 56 + 22
  - recorded loader provenance/mutation/bound/sweep derivations
  - registration-commit and ledger-pin provenance
affects: [27-02, 27-03, 27-04, 27-05]

actuals:
  tokens: 921
  tasks: 2
  commits: 2
  plan_head_before: 1fabb4385a8cb7ea065322a8d33224f6cee8a8b7
  plan_head_after: dac2c2fbf4f86a9e7784707a58e738ca35ef929d

tech-stack:
  added: []
  patterns: [background serial canonical check with dedicated build dir, live re-derivation instead of hand-pinned counts]

key-files:
  created:
    - .planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-BREADTH.md
  modified: []

key-decisions:
  - "The canonical check ran in a dedicated build-p27-breadth directory at the default 180 s tests-stage bound, so the evidence is unambiguous."
  - "Every quoted PASS line is re-derived by a live command; the record is accepted only when check.json shows outcome passed, tier full and the exact 78-name executed set."
  - "Registration provenance names the explicit revisions 379fc64 (77 suites) and fd6059a (78 suites) rather than git log -1 on the file."

patterns-established:
  - "Breadth evidence: canonical PASS line plus live derivations plus check.json/JUnit hashes in one planning record."

requirements-completed: [VER-04]

coverage:
  - id: D1
    description: "Canonical full check passes with all 78 required suites (56 portable + 22 local), including the four portable loader suites and elf_consumer_contract"
    requirement: VER-04
    verification:
      - kind: integration
        ref: "DREAMBLAST_BUILD_DIR=build-p27-breadth sh scripts/check.sh"
        status: pass
    human_judgment: false
  - id: D2
    description: "Loader refusal rows, sweeps and mutants are derived mechanically from the final enum and tables"
    requirement: VER-04
    verification:
      - kind: unit
        ref: "tests/test_elf_loader_metadata.py --group provenance; tests/test_elf_mutation_lane.py; tests/test_loader_bound.py; build-p27-breadth/db-elf-loader-state --group sweep"
        status: pass
    human_judgment: false
  - id: D3
    description: "The five loader suites joined the inventory in coordinated one-commit edits with a pinned ledger"
    requirement: VER-04
    verification:
      - kind: unit
        ref: "validate_ledger_pin; git show --name-only 379fc64 fd6059a"
        status: pass
    human_judgment: false

duration: 3min
completed: 2026-12-10
status: complete
---

# Phase 27 Plan 01: Canonical Breadth Evidence Summary

**Measured canonical check evidence: 78 = 56 + 22 with all five loader suites, derived 25/26/10/14/17 counts, 14/14 mutants, loader 314 / Core 3047 and a 636-entry ledger pin**

## Performance

- **Duration:** ~3 min
- **Started:** 2026-12-10T01:19:24Z
- **Completed:** 2026-12-10T01:22:17Z
- **Tasks:** 2
- **Files modified:** 1

## Accomplishments

- Ran the canonical full check at the current tree in `build-p27-breadth`; it passed with 78 executed suites exactly equal to the 78-name required array.
- Confirmed the five loader suites across tiers: `elf_loader_state`, `elf_loader_provenance`, `elf_loader_bound`, `elf_mutation_lane` (portable) and `elf_consumer_contract` (local-toolchain).
- Captured live derivations: provenance `reasons=25 refusal_rows=26 positive_rows=10 mutants=14 stub_rows=17`; mutation lane `killed=14/14 self-controls=8/8`; bound `lines=314 stop=350 warn=315 core=3047 core_stop=3500`; sweep `checks=1409`.
- Confirmed the 636-entry ledger pin digest and that both registration commits carry all six coordinated files.
- Recorded the verbatim PASS lines, inventory counts, registration SHAs and evidence hashes in `27-BREADTH.md`.

## Task Commits

Each task was committed atomically:

1. **Task 1: Run the canonical full check end-to-end and record the breadth evidence** - `5c8e92e` (docs)
2. **Task 2: Confirm the six coordinated edits and the ledger pin on the registration commits** - `dac2c2f` (docs)

**Plan metadata:** pending final metadata commit (SUMMARY, STATE.md, ROADMAP.md)

## Files Created/Modified

- `.planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-BREADTH.md` - canonical PASS line, 78/56/22 inventory, five loader suites, provenance/mutation/bound/sweep lines, registration commits, ledger pin and evidence hashes.

## Decisions Made

- Used a dedicated `build-p27-breadth` directory and the default 180 s tests-stage bound so the evidence maps to one unambiguous run.
- Re-derived every quoted line with a live command rather than trusting the plan text; the recorded provenance stub SHA prefix is `4df74e79f0d8`.
- Named the registration commits by explicit revision (`379fc64`, `fd6059a`) because `git log -1` on `tests/required-suites.json` returns only the most recent one.

## Deviations from Plan

None - plan executed exactly as written.

## Issues Encountered

None.

## User Setup Required

None - no external service configuration required.

## Known Stubs

None. The plan writes a planning record and changes no product file.

## Threat Flags

None. The plan adds no network endpoint, auth path, file access pattern or schema change.

## Next Phase Readiness

- VER-04 breadth evidence is recorded and re-derivable.
- Phase 27 Wave 2 (27-02 sanitizer/Linux budget, 27-03 debt triage) can proceed.

## Self-Check: PASSED

- `27-BREADTH.md` exists and both task commits are ancestors of HEAD.

---
*Phase: 27-breadth-debt-and-exact-artifact-closeout*
*Completed: 2026-12-10*
