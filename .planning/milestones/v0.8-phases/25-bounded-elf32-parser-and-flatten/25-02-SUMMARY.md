---
phase: 25-bounded-elf32-parser-and-flatten
plan: 02
subsystem: loader
tags: [c17, elf32, untrusted-input, table-driven, sweeps, determinism, cmake]

requires:
  - phase: 25-bounded-elf32-parser-and-flatten
    provides: "loader/dreamblast_elf.{h,c}: dbelf_flatten, dbelf_reason_name and the 25-member reason enum"
provides:
  - "36-row elf_loader_state corpus: 26 refusal rows, 10 positive rows"
  - "Three deterministic sweeps: truncation refusal/valid split, 156 header bytes, 96 phdr bytes"
  - "db_load re-validation, db_reset replay and flat-vs-ELF state-hash equality rows"
affects: [25-03, 25-04, 26]

actuals:
  tokens: 10492
  tasks: 3
  commits: 3
  plan_head_before: 6c48670
  plan_head_after: 96b996b

tech-stack:
  added: []
  patterns:
    - "Fixture rows carry the expected reason, name suffix and file offset; builders mutate a synthesized valid image"
    - "Refusal rows canary out with 0xA5 and assert byte-identical output after a refused call"
    - "Fixed offset/value sweep tables with no PRNG; the sweep group reruns and compares a stable outcome hash"

key-files:
  created: []
  modified:
    - tests/elf_loader_cases.h
    - tests/test_elf_loader_state.c

key-decisions:
  - "Edge rows use phoff == length for BAD_PHDR_TABLE and filesz = length - offset + 1 for SEGMENT_FILE_BOUNDS, both of which reach the real checks (phoff 51 would parse a skipped segment)"
  - "Positive rows that span beyond the 64 KiB program profile use the caller-supplied 128 KiB dbelf_limits; only the small single/adjacent/second-image rows feed db_load"
  - "The truncation sweep fixture appends garbage section-header bytes so the valid trailing-truncation prefix set is non-empty while e_sh* is never trusted"

patterns-established:
  - "Table-driven refusal/positive corpus derived from the dbelf_reason enum, never hand-pinned counts"
  - "Group-scoped FAIL group=<g> case=<id> reporting for the future mutation lane"

requirements-completed: [ELF-01, ELF-02, ELF-03, ELF-04, ELF-05, ELF-06, VER-05]

coverage:
  - id: D1
    description: "26 refusal rows pin one stable reason, name and file offset each and leave a 0xA5-canaried output buffer untouched"
    requirement: "ELF-01"
    verification:
      - kind: unit
        ref: "./build/db-elf-loader-state --group refusals"
        status: pass
    human_judgment: false
  - id: D2
    description: "10 positive rows flatten with correct load address, entry, segment count, flags and span, including a garbage-section-header file"
    requirement: "ELF-02"
    verification:
      - kind: unit
        ref: "./build/db-elf-loader-state --group positives"
        status: pass
    human_judgment: false
  - id: D3
    description: "Three deterministic sweeps: no truncation prefix crashes or over-reads, and fixed header/phdr byte mutations refuse or load"
    requirement: "ELF-03"
    verification:
      - kind: unit
        ref: "./build/db-elf-loader-state --group sweep"
        status: pass
    human_judgment: false
  - id: D4
    description: "db_load re-validates a tampered span with state preserved, db_reset replays, and the flat and ELF paths yield equal state and RAM"
    requirement: "ELF-06"
    verification:
      - kind: unit
        ref: "./build/db-elf-loader-state --group load"
        status: pass
    human_judgment: false

duration: 8min
completed: 2026-12-09
status: complete
---

# Phase 25 Plan 02: Bounded ELF32 Parser and Flatten Summary

**A 36-row deterministic corpus plus three fixed sweeps that make every parser refusal attributable and every accepted shape observable, replacing the thin slice with 26 canaried refusal rows, 10 positive rows and 156/96 header-byte sweeps**

## Performance

- **Duration:** 8 min
- **Started:** 2026-12-09T18:45:00Z
- **Completed:** 2026-12-09T18:53:00Z
- **Tasks:** 3
- **Files modified:** 2

## Accomplishments
- 26 refusal rows cover the 24 non-`DBELF_NONE` reasons exactly once plus the two edge rows; each row asserts status, reason, lowercase name, `reason_file_offset` and a byte-identical 0xA5-canaried `out` buffer.
- 10 positive rows pin single, BSS-tail, exact-capacity, garbage-section-header, page-aligned, entry-in-second-segment, adjacent, odd-filesz, far-apart-span and second-image shapes, with determinism and explicit little-endian byte checks.
- Three sweeps run deterministically: truncation prefixes that cut a critical region refuse, prefixes that cut only trailing garbage load, and 156 header-byte / 96 phdr-byte mutations either refuse or load without a crash or over-read; the group reruns and compares a stable outcome hash.
- The `load` group proves `db_load` refuses a tampered span with machine state preserved, `db_reset` replays the retained image, a second flattened image replaces the first, and the flat path equals the ELF path in state and RAM.
- Full suite: `PASS: elf_loader_state groups=5 checks=1736`, exit 0.

## Task Commits

Each task was committed atomically:

1. **Task 1: Author the 26 refusal rows with canaried output** - `d59f28a` (feat)
2. **Task 2: Author the 10 positive rows plus determinism and load replay** - `387157d` (feat)
3. **Task 3: Author the three deterministic sweeps** - `96b996b` (feat)

**Plan metadata:** the docs commit that records this summary.

## Files Created/Modified
- `tests/elf_loader_cases.h` - Synthesized valid/pair images, patch application, the 26-row refusal table, the 10-row positive table, and the truncation/header/phdr sweep fixtures.
- `tests/test_elf_loader_state.c` - `flat`, `refusals`, `positives`, `sweep` and `load` groups with row-named `FAIL group=<g> case=<id>` reporting.

## Decisions Made
- Both `BAD_PHDR_TABLE` rows use a phoff that actually fails the table-bounds check (`0xFFFFFFFF` and `phoff == length`); the research's literal `phoff 51` would parse a skipped segment and produce `NO_LOAD_SEGMENT` instead.
- The `SEGMENT_FILE_BOUNDS` pair uses `p_offset = 0xFFFFFFFF` for the wrap row and `p_offset = 0x88, p_filesz = 17` (length - offset + 1) for the tail row, keeping `filesz <= memsz` so the file-bounds check is the one that fires.
- Loader positives that exceed the current 64 KiB program `image_max` use the caller-supplied 128 KiB `dbelf_limits`; only small images feed `db_load`.
- The truncation sweep fixture carries garbage `e_shoff`/`e_shentsize`/`e_shnum`/`e_shstrndx` plus trailing bytes, so the valid trailing-truncation prefix set is non-empty.

## Deviations from Plan

None - plan executed as written, with the row-offset corrections noted under Decisions.

## Issues Encountered
- An initial `odd-filesz`/endianness expectation assumed zero tail bytes; the completion word's third byte is `0x0d`, so the copied 23-byte tail is `0x0d` and only the pad byte is zero. Corrected before committing.
- The task-scoped commits required splitting the shared fixture/test edits; each intermediate state was built and run before its commit.

## Known Stubs
None. Every row and sweep is exercised; the suite binary is not yet registered with `add_test` by design (the inventory plan performs that edit).

## Threat Flags
None beyond the plan's threat model. The corpus directly pins T-25-11..T-25-20: file-bounds and span-cap refusals, explicit header/phdr reads with no over-read, 0xA5 output canaries, garbage-section-header non-trust, the address model, overlap, the entry rule, flags classification and segment alignment.

## User Setup Required
None - no external service configuration required.

## Next Phase Readiness
- The `elf_loader_state` corpus is complete and green at 36 rows plus 3 sweeps; plans 03 and 04 add provenance, the loader line bound and the mutant lane over this same suite.
- No ELF or flat binary is committed; all inputs are synthesized at test time from byte constants.

## Self-Check: PASSED

- `tests/elf_loader_cases.h` FOUND
- `tests/test_elf_loader_state.c` FOUND
- Commit `d59f28a` FOUND
- Commit `387157d` FOUND
- Commit `96b996b` FOUND

---
*Phase: 25-bounded-elf32-parser-and-flatten*
*Completed: 2026-12-09*
