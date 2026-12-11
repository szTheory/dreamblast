---
phase: 25-bounded-elf32-parser-and-flatten
plan: 01
subsystem: loader
tags: [c17, elf32, untrusted-input, plan-then-commit, cmake, ctest]

requires: []
provides:
  - "Public loader API: dbelf_flatten, dbelf_reason_name, DBELF_API_REVISION 1"
  - "25-member dbelf_reason enum and lowercase snake_case name table"
  - "dreamblast_elf static library exported as Dreamblast::elf"
  - "db-elf-loader-state executable proving flatten -> db_load -> program-return"
affects: [25-02, 25-03, 25-04, 26]

actuals:
  tokens: 6770
  tasks: 2
  commits: 2
  plan_head_before: 4e4f68d
  plan_head_after: 6e36f85

tech-stack:
  added: []
  patterns:
    - "Pure plan-then-commit parser: validate the whole input before writing out"
    - "Explicit little-endian byte-shift reads; no struct cast of input bytes"
    - "uint64_t difference-form bounds arithmetic"

key-files:
  created:
    - loader/dreamblast_elf.h
    - loader/dreamblast_elf.c
    - tests/elf_loader_cases.h
    - tests/test_elf_loader_state.c
  modified:
    - CMakeLists.txt

key-decisions:
  - "The loader checks EI_VERSION only and ignores OSABI/ABIVERSION, which do not affect loading"
  - "e_phnum 0 or above the enforced bound of 16 is refused as a bad program-header count"
  - "Each accepted segment carries its record offset so segment-level refusals report attributable byte offsets"
  - "The reason-name table is a static const array; the source uses only memset/memcpy, no allocation or I/O"

patterns-established:
  - "Separate counted loader tree built as Dreamblast::elf beside the Core identity"
  - "Test-only synthesized ELF bytes with no committed binary"

requirements-completed: [ELF-01, ELF-04, ELF-05, ELF-06]

coverage:
  - id: D1
    description: "Pure allocation-free ELF32 flattener returning a contiguous image or one stable refusal"
    requirement: "ELF-01"
    verification:
      - kind: unit
        ref: "./build/db-elf-loader-state --group flat"
        status: pass
    human_judgment: false
  - id: D2
    description: "Flattened span loads through db_load and runs to a program-return stop"
    requirement: "ELF-06"
    verification:
      - kind: unit
        ref: "./build/db-elf-loader-state --group load"
        status: pass
    human_judgment: false

duration: 4min
completed: 2026-12-09
status: complete
---

# Phase 25 Plan 01: Bounded ELF32 Parser and Flatten Summary

**Pure allocation-free ELF32 flattener with all 25 refusal reasons, exported as Dreamblast::elf, proven end to end by a synthesized image that flattens, loads and runs to a program-return stop**

## Performance

- **Duration:** 4 min
- **Started:** 2026-12-09T18:41:00Z
- **Completed:** 2026-12-09T18:43:26Z
- **Tasks:** 2
- **Files modified:** 5

## Accomplishments
- `dbelf_flatten(elf, len, limits, out, capacity, info)` implements the complete parser: header/subset checks, per-segment file bounds, RAM window and reserved-region policy, alignment, overlap, span cap, and the file-backed executable entry rule, all in `uint64_t` difference form.
- Plan-then-commit: a refusal writes nothing to `out` and leaves success metadata untouched; the suite canaries `out` with `0xA5` and confirms it is byte-identical after a refused call.
- `dreamblast_elf` builds clean under `db_strict` (C17, extensions off, `-Wall -Wextra -Wpedantic -Werror`) and installs/exports as `Dreamblast::elf` with its own `DBELF_API_REVISION 1`; the Core identity is untouched.
- The synthesized single-segment ELF32/LE/ET_EXEC/EM_SH image flattens to a 24-byte span, `db_load`s, and runs the hand-assembled payload to `DB_STOP_PROGRAM_RETURN` with the expected completion word visible in RAM.

## Task Commits

1. **Task 1: Create the pure bounded ELF32 loader module and its build target** - `d11fc99` (feat)
2. **Task 2: Prove flatten-plus-load runs a synthesized valid ELF end to end** - `6e36f85` (feat)

**Plan metadata:** the docs commit that records this summary.

## Files Created/Modified
- `loader/dreamblast_elf.h` - Public loader contract: status/reason enums, limits/image structs, `dbelf_flatten`, `dbelf_reason_name`, `DBELF_API_REVISION`.
- `loader/dreamblast_elf.c` - Pure plan-then-commit parser wiring all 25 reasons; explicit LE reads, static const name table, no allocation/I/O/mutable global.
- `tests/elf_loader_cases.h` - Test-only run-time synthesized valid image; no committed binary.
- `tests/test_elf_loader_state.c` - `flat` and `load` groups with a canaried refusal row.
- `CMakeLists.txt` - `dreamblast_elf` target, alias, install/export, and the `db-elf-loader-state` executable (no `add_test` yet by design).

## Decisions Made
- Check `EI_VERSION` at byte 6 only; do not reject OSABI/ABIVERSION, which do not affect loading.
- Treat `e_phnum == 0` or above the enforced `DBELF_PH_MAX` of 16 as `DBELF_BAD_PHNUM`; `DBELF_NO_LOAD_SEGMENT` covers zero-`p_memsz` sole loads.
- Use `size_t` length comparisons guarded by casts to `uint64_t`; cap `reason_file_offset` at `UINT32_MAX` for oversized inputs.

## Deviations from Plan

None - plan executed exactly as written.

## Issues Encountered
None.

## Known Stubs
None. The parser is complete; only the test corpus is intentionally thin here and expands in later plans.

## Threat Flags
None beyond the plan's threat model: the parser is the only new trust-boundary surface and its mitigations (file bounds, span cap, explicit reads, plan-then-commit, no section-header reads, address model, overlap, entry rule, flags class, segment policy) are all implemented.

## User Setup Required
None - no external service configuration required.

## Next Phase Readiness
- The loader contract and `Dreamblast::elf` target are frozen for Phase 26 consumers; the Core API and `DB_API_REVISION 7` are unchanged.
- Plan 02 expands the refusal, positive and sweep corpus over the same `elf_loader_state` suite; plan 03/04 add provenance, the loader bound and the mutant lane.
- `git ls-files -- loader` is exactly the header and source (2 files); no `add_test` is registered for the loader yet.

## Self-Check: PASSED

- `loader/dreamblast_elf.h` FOUND
- `loader/dreamblast_elf.c` FOUND
- `tests/elf_loader_cases.h` FOUND
- `tests/test_elf_loader_state.c` FOUND
- Commit `d11fc99` FOUND
- Commit `6e36f85` FOUND

---
*Phase: 25-bounded-elf32-parser-and-flatten*
*Completed: 2026-12-09*
