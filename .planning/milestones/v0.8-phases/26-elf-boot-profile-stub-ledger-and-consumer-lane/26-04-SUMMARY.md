---
phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
plan: "04"
subsystem: docs
tags: [elf-loader, boot-profile, documentation, evidence-contract, loader-bound]

# Dependency graph
requires:
  - phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
    provides: the DB_ELF_PROFILE_ID boot state (26-01), the stub ledger (26-02) and the consumer lane (26-03)
  - phase: 25-bounded-elf32-parser-and-flatten
    provides: dbelf_flatten, the 128 KiB loader window and the reserved-region refusal
provides:
  - "Public documentation of the ELF boot state, the 128 KiB window, the loader-owned reserved region and both boot-state deviations"
  - "A disposition table recording the outside serial example's objcopy path and the flat-vs-ELF equality basis"
  - "A check_elf_docs resident in elf_loader_bound asserting the deviation phrases and the objcopy row exactly once"
affects: [phase-27]

actuals:
  tokens: 1871
  tasks: 2
  commits: 2
  plan_head_before: 3a66b8def73c9438c66d77629fbf2aa77c3c3ecc
  plan_head_after: 9518362

tech-stack:
  added: []
  patterns:
    - "Documentation claims are asserted by the same suite that bounds the loader, not only by the public-vocabulary scan"
    - "Exact-once phrase counts make an absent or duplicated public claim fail with a named message"

key-files:
  created: []
  modified:
    - docs/compiled-guest.md
    - tests/test_loader_bound.py

key-decisions:
  - "The deviation phrases and the objcopy disposition row are counted in the whole public file, so a second copy anywhere fails the gate"
  - "The docs resident runs in the default path after check_public, so the PASS line prints only after both public checks pass"
  - "The synthetic good document in the controls keeps the real docs out of the negative controls and proves each missing and doubled form raises"

requirements-completed: [BOOT-01, CONS-04]

coverage:
  - id: D1
    description: "docs/compiled-guest.md names the ELF profile, PC = entry, SR/VBR/FPSCR/SP/GPR/PR/T boot state, the 128 KiB window, the loader-owned [0x8C000000, 0x8C004000) region and the reset/load/rts behaviour"
    requirement: BOOT-01
    verification:
      - kind: integration
        ref: "ctest --test-dir build -R '^elf_loader_bound$' --output-on-failure"
        status: pass
    human_judgment: false
  - id: D2
    description: "The documentation states round-to-nearest with DN=1 and the program-exit sentinel as deviations from the SH-4 reset value"
    requirement: BOOT-01
    verification:
      - kind: integration
        ref: "ctest --test-dir build -R '^elf_loader_bound$' (check_elf_docs phrases)"
        status: pass
    human_judgment: false
  - id: D3
    description: "A disposition table records the outside serial example's objcopy path and that flat-vs-ELF equality loads the same admitted guest.bin under the ELF profile, re-qualifying no admitted evidence"
    requirement: CONS-04
    verification:
      - kind: integration
        ref: "ctest --test-dir build -R '^elf_loader_bound$' (objcopy row) and -R '^evidence_contract$'"
        status: pass
    human_judgment: false

duration: ~2min
completed: 2026-12-09
status: complete
---

# Phase 26 Plan 04: ELF Boot-Profile Documentation and Disposition Summary

**Published the direct-load ELF boot state, its two deviations from the SH-4 reset value and the objcopy divergence disposition, and made the key phrases a hard exact-once gate in elf_loader_bound.**

## Performance

- **Duration:** ~2 min
- **Started:** 2026-12-09T23:20:10Z
- **Completed:** 2026-12-09T23:22:18Z
- **Tasks:** 2
- **Files modified:** 2

## Accomplishments

- Added a "Direct-load ELF boot profile" subsection to `docs/compiled-guest.md`: the profile id, PC = the ELF entry, SR `0x400000F0`, VBR 0, FPSCR `0x00040000`, SP `0x8CFFFFFC`, other GPRs zero, PR `0xFFFFFFF0`, T 0; the `0x8C010000`-`0x8C030000` 128 KiB window inside 16 MiB RAM at `0x8C000000`; the loader-owned `[0x8C000000, 0x8C004000)` region refused for segments and direct loads; and the top-level `rts` / reset / reload behaviour.
- Stated the two declared deviations explicitly: FPSCR selects round-to-nearest with DN=1 rather than the other profiles' round-to-zero, and PR carries the program-exit sentinel rather than a reset value; the remaining boot fields match the existing project declaration.
- Added a "Disposition" table recording that the outside serial example keeps its `objcopy`-produced flat path in v0.8, that flat-vs-ELF equality means two `db_load`/flatten loads of the same admitted `guest.bin` under the ELF profile (never across the scene or program profile), and that no admitted measurement is re-qualified.
- Added `check_elf_docs` to `tests/test_loader_bound.py`, called from the default path after `check_public`, asserting the subsection heading, the disposition heading and each of `round-to-nearest`, `DN=1`, `program-exit sentinel` and `objcopy` exactly once.
- Added ten negative controls: missing and doubled heading, and missing and doubled forms of each of the four required phrases.

## Task Commits

Each task was committed atomically:

1. **Task 1: Document the ELF boot-state deviations, window, reserved region and the objcopy divergence** - `5fa45ef` (docs)
2. **Task 2: Machine-check the deviation phrases and the disposition table in elf_loader_bound** - `9518362` (test)

**Plan metadata:** recorded in the final docs commit for this plan.

## Files Created/Modified

- `docs/compiled-guest.md` - the boot-profile subsection and the disposition table (modified in `5fa45ef`)
- `tests/test_loader_bound.py` - the `check_elf_docs` resident, its constants and ten negative controls (modified in `9518362`)

## Decisions Made

- The phrase counts are taken over the whole public file, so a duplicated claim anywhere fails, not only a duplicate inside the subsection.
- The controls use a small synthetic good document rather than the real file, so each missing and doubled form is proved without depending on the current documentation.
- `check_elf_docs` runs after `check_public` in the default path, keeping the existing record-mode behaviour and the single PASS line intact.

## Deviations from Plan

### TDD gate deviation (Task 2)

**Task 2 declared `tdd="true"` but the artifact it checks was written by Task 1 of the same plan.** The behaviour under test is the presence of the documentation phrases; by the time Task 2 runs, the real `docs/compiled-guest.md` already satisfies them, so a genuine RED would require reverting Task 1's committed documentation or committing a deliberately failing gate. This is the TDD fail-fast "unexpected GREEN → feature already exists" case already recorded for the test-only tasks in Plans 26-01 and 26-03. The negative controls supply the missing-red evidence: each removed and each doubled phrase is proved to raise `BoundError`.

No other deviations. The plan executed as written.

## TDD Gate Compliance

| Gate | Status | Notes |
|------|--------|-------|
| RED | n/a | The documented artifact pre-exists in Task 1; no intentional RED was possible without reverting a committed task. `workflow.tdd_mode` is false and the plan is `type: execute`. |
| GREEN | ✓ | `9518362` passes `elf_loader_bound` with `check_elf_docs` and the ten controls; `evidence_contract` stays green. |
| REFACTOR | — | Not needed. |

## Issues Encountered

None. The focused `elf_loader_bound` plus `evidence_contract` run passed in 0.27 s; the direct script run printed `PASS: loader_bound lines=314 stop=350 warn=315 core=3047 core_stop=3500`.

## Known Stubs

None.

## Threat Flags

None beyond the plan's `<threat_model>`; `check_elf_docs` is the planned T-26-09 mitigation.

## User Setup Required

None - no external service configuration required.

## Next Phase Readiness

- BOOT-01's "every deviation documented" clause and CONS-04's disposition record now have a hard machine gate, so Phase 27 inherits documentation that cannot silently drift.
- No admitted measurement, loader source or Core code changed; the loader stays at 314 lines and the Core at 3,047.

---

*Phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane*
*Completed: 2026-12-09*

## Self-Check: PASSED

- Both declared files exist.
- Commits `5fa45ef` and `9518362` are ancestors of HEAD.
- `elf_loader_bound` and `evidence_contract` pass on the committed tree.
