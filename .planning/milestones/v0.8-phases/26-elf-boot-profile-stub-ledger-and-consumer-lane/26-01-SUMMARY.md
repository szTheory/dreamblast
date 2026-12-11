---
phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
plan: 01
subsystem: [core, api, testing]
tags: [elf, boot-profile, retained-image, syscall-slots, sh4]

# Dependency graph
requires:
  - phase: 25-bounded-elf32-parser-and-flatten
    provides: dbelf_flatten contract, dbelf_limits and dbelf_image
provides:
  - dreamcast-direct-load-elf profile with declared SR/VBR/FPSCR/PR boot state
  - DB_ELF_PROFILE_ID, DB_ELF_IMAGE_MAX (131072), DB_API_REVISION 8
  - profile-sized retained image (machine->image_capacity)
  - ELF-only db_load reserved-region guard
  - elf_loader_state elf_profile group over boot, 0x10080 .bss, reserved, double-load, syscall slots
affects: [26-02, 26-03, 26-04, 26-05]

actuals:
  tokens: 5642
  tasks: 2
  commits: 2

tech-stack:
  added: []
  patterns:
    - boot fields carried on db_profile and replayed by initialize on create, load and reset
    - retained image sized once from profile.image_max and reused by allocation and validation

key-files:
  created: []
  modified:
    - include/dreamblast/dreamblast.h
    - src/db_internal.h
    - src/dreamblast.c
    - tests/elf_loader_cases.h
    - tests/test_elf_loader_state.c
    - CMakeLists.txt

key-decisions:
  - "Boot state is declared on db_profile (initial_sr/vbr/fpscr/pr) and copied to machine->boot_* once in db_create; initialize replays it so no profile boots from a divergent hard-coded value"
  - "One machine->image_capacity from profile.image_max drives both the scene_image allocation and the db_load capacity check"
  - "The ELF profile sets the program flag (large RAM, exit rule, alias) plus a separate elf marker used only for FPSCR/capacity/reserved differences"

requirements-completed: [BOOT-01, BOOT-02, BOOT-04]

coverage:
  - id: D1
    description: "dreamcast-direct-load-elf boots a flattened ELF with SR 0x400000F0, VBR 0, FPSCR 0x00040000, PR DB_PROGRAM_EXIT, T 0, PC = entry, SP 0x8CFFFFFC, other GPRs 0; a top-level rts stops as program return"
    requirement: BOOT-01
    verification:
      - kind: unit
        ref: "ctest --test-dir build -R '^elf_loader_state$' (GROUP elf_profile pass, checks=56)"
        status: pass
    human_judgment: false
  - id: D2
    description: "0x10080-byte standard-layout non-empty-.bss span loads under the ELF profile's 128 KiB capacity and is refused under the program profile; ELF-profile db_load below 0x8C004000 is refused while the program profile still loads there"
    requirement: BOOT-02
    verification:
      - kind: unit
        ref: "ctest --test-dir build -R '^elf_loader_state$' (bss-* and rs-* checks)"
        status: pass
    human_judgment: false
  - id: D3
    description: "db_reset restores the declared boot state and PC = entry; two fresh ELF loads of the same image are equal in state and RAM; six syscall slots read zero after load and after reset"
    requirement: BOOT-04
    verification:
      - kind: unit
        ref: "ctest --test-dir build -R '^elf_loader_state$' (dl-* and sl-* checks)"
        status: pass
    human_judgment: false

duration: ~10min
completed: 2026-12-09
status: complete
---

# Phase 26 Plan 01: ELF Boot Profile Summary

**Added the dreamcast-direct-load-elf boot profile with a declared SR/VBR/FPSCR/PR boot state, a profile-sized 128 KiB retained image, an ELF-only reserved-region guard, and a green six-group elf_loader_state suite.**

## Performance

- **Duration:** ~10 min
- **Started:** 2026-12-09T21:59:05Z (Phase 26 execution start recorded in STATE.md)
- **Completed:** 2026-12-09T22:08Z
- **Tasks:** 2
- **Files modified:** 6

## Accomplishments
- Added `DB_ELF_PROFILE_ID`, `DB_ELF_IMAGE_MAX` (131072) and `DB_API_REVISION` 8 plus four `db_profile` boot fields (`initial_sr`, `initial_vbr`, `initial_fpscr`, `initial_pr`).
- Moved boot values out of `initialize` into `machine->boot_*` copied once in `db_create`, so create, load and reset all replay the declared state; existing profiles keep identical effective values.
- Sized the retained image from `profile.image_max` (one `machine->image_capacity` feeds both `calloc` and the `db_load`/`db_reset` capacity check).
- Added an ELF-only `db_load` guard refusing spans that begin below `ram_base + 0x4000`.
- Extended the `elf_profile` group with `elf_case_p_std_bss` (0x10080 span), program-profile refusal, reserved-region control, double-load/db_reset equality and six zero syscall-slot reads.

## Task Commits

1. **Task 1: Wire the ELF boot profile through the Core** - `b4ca680` (feat)
2. **Task 2: Expand the ELF-profile state group** - `3986f9b` (test)

**Plan metadata:** see the final docs commit recorded in STATE/ROADMAP.

## Files Created/Modified
- `include/dreamblast/dreamblast.h` - ELF profile id, 128 KiB image max, revision 8, four boot fields
- `src/db_internal.h` - `DB_ELF_FPSCR_INITIAL`, `db_machine.elf`, `.image_capacity`, `.boot_*`
- `src/dreamblast.c` - ELF profile branch, boot/capacity copying, boot replay in `initialize`, ELF reserved guard in `db_load`
- `tests/elf_loader_cases.h` - `elf_case_p_std_bss` standard-layout non-empty-`.bss` builder
- `tests/test_elf_loader_state.c` - `group_elf_profile` (boot state, window, reserved, double-load, syscall slots)
- `CMakeLists.txt` - `db-elf-loader-state` reads private `src/` headers

## Decisions Made
- Boot fields live on the public `db_profile` so adopters see the declaration; the machine copies them once in `db_create`.
- The ELF profile is the program profile plus an `elf` marker: `machine->program` is true for both (large RAM, exit rule), and `machine->elf` gates only the FPSCR initial value, the retained capacity and the reserved guard.
- `large_ram()` is intentionally unchanged; the ELF profile reaches the 16 MiB path through `program`.

## Deviations from Plan

### TDD gate deviation (Task 2)

**Task 2 declared `tdd="true"` but its two files are test/fixture sources only.** The behaviour it exercises (128 KiB capacity, reserved guard) was implemented in Task 1, so the new group went green on first run (checks=56) — the TDD fail-fast "unexpected GREEN → feature already exists" case. A RED commit would have required breaking the Task 1 implementation on purpose or committing a deliberately failing fixture, neither of which is meaningful for a test-only task. Both commits are present in order: `b4ca680` (feat, Task 1) then `3986f9b` (test, Task 2). See TDD Gate Compliance below.

No other deviations. The plan executed as written.

## TDD Gate Compliance

| Gate | Status | Notes |
|------|--------|-------|
| RED | n/a | Task 2 is test/fixture-only; the covered behaviour already existed from Task 1, so no intentional RED was possible. |
| GREEN | ✓ | `3986f9b` passes `ctest -R '^elf_loader_state$'` with groups=6, checks=1800. |
| REFACTOR | — | Not needed. |

## Issues Encountered
- The full 56-suite canonical gate was run for information: 51 pass, 5 fail, all from planned pin/anchor drift that later Phase 26 plans own. The plan's own gate (`elf_loader_state`) is green. Deferred details below.

## Deferred Issues

`ctest --test-dir build` (56 suites, 98 s): 51 passed, 5 failed. None is an `elf_loader_state` failure and none is outside the phase's stated follow-up work; all are hard-coded anchors/pins on text this plan intentionally changed.

| Suite | Failure | Cause | Owner |
|-------|---------|-------|-------|
| `api_contract` | `DB_API_REVISION == 7U` assertion | revision bump to 8 | Plan 26-05 (revision-7 pin sweep, named in the plan) |
| `installed_consumer` | `_Static_assert(DB_API_REVISION==7U)` in `tests/consumer/main.c` | revision bump to 8 | Plan 26-05 (revision-7 pin sweep, named in the plan) |
| `float_pins` | `anchor_count: serial/boot-pr-wrong` occurs 0 times | anchor text was `machine->pr = machine->program != 0U ? DB_PROGRAM_EXIT : 0U`, replaced by `machine->pr = machine->boot_pr` | Phase 26 pin sync (26-05) |
| `serial_mutation_lane` | mutation anchor matches 0 times | same `boot-pr-wrong` mutation anchor as above | Phase 26 pin sync (26-05) |
| `core_bound` | "public sentence states 3003 lines, measured 3047" | Core grew by 44 lines (well under the 3,500 stop); the public line-count sentence needs its planned update | Phase 26 docs/inventory plan (26-04/26-05) |

Fix-attempts were not made because the plan constrains `files_modified` to the six implementation files and explicitly defers the full portable gate to plan 26-05.

## Known Stubs
None.

## Threat Flags
None beyond the plan's `<threat_model>`; the boot fields, capacity and reserved guard are the planned mitigations T-26-01/02/03.

## User Setup Required
None - no external service configuration required.

## Next Phase Readiness
- Plan 26-02 (stub ledger) can resolve `elf_loader_state:<label>` against the new labels; all six `sl-*` labels and every `ep-*`/`rs-*`/`bss-*`/`dl-*` label appear exactly once in the suite source.
- Plans 26-03..26-05 build on `DB_ELF_PROFILE_ID`, the 128 KiB window and `DB_API_REVISION` 8; 26-05 owns the revision-pin sweep and the full portable gate.

---
*Phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane*
*Completed: 2026-12-09*

## Self-Check: PASSED

All six declared files and both task commits (`b4ca680`, `3986f9b`) exist; SUMMARY.md is written.
