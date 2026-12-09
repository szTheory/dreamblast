---
phase: 15-third-party-judge
plan: "04"
subsystem: core
tags: [cpu-split, private-header, mutation-lanes, throughput-after-split]

requires:
  - phase: 15-03
    provides: vector lane, ledger pin, mutant baseline and throughput baseline of the unsplit Core
provides:
  - src/db_cpu.c holding the seam block, status register helpers, exception entry, instruction semantics and db_run
  - db_ prefixed cross-unit symbols through alias macros in the private header
  - DREAMBLAST_CORE_SOURCES feeding the library, the identity inputs and both mutation lanes, plus core-inputs.txt
  - mutation lanes that take several Core files and count each anchor across all of them
  - split record and throughput record of the move
affects: [15-05, 15-06]

actuals:
  tokens: 40000
  tasks: 2
  commits: 2

plan_head_before: 0bb7d0fe575b2801dbd3aaa95f6b61ce05368ff0
plan_head_after: 7491b78aec8d125a1b3520b44934b0af3d98f05d
commits: 2
status: complete

tech-stack:
  added: []
  patterns:
    - "Cross-unit private symbols are aliased to db_ names by macros, so anchored text stays unchanged"
    - "Small accessors on the fetch and access path are static inline in the private header"

key-files:
  created:
    - src/db_cpu.c
    - .planning/phases/15-third-party-judge/15-SPLIT-RECORD.md
    - .planning/phases/15-third-party-judge/15-THROUGHPUT-AFTER-SPLIT.json
  modified:
    - src/dreamblast.c
    - src/db_internal.h
    - CMakeLists.txt
    - tests/test_audio_counter.c
    - tests/test_system_probe.c
    - tests/test_timer_probe.c
    - tests/test_timer_metadata.py
    - tests/test_paced_metadata.py
    - docs/verification.md

key-decisions:
  - "The guest seam block (fetch, resolve, read, write, literal) moved with the CPU: its helpers are the ones the header list names, and keeping it behind the unit boundary avoids a cross-unit call per instruction"
  - "The three AICA and Maple address predicates, span_contains and the RAM accessors became static inline in the header; the AICA base and size macros moved with them"

requirements-completed: [JUDGE-03]

duration: 50min
completed: 2026-12-01
---

# Phase 15 Plan 04: CPU split Summary

**The CPU now lives in src/db_cpu.c behind the private header, with all 35 mutant results, first failing lines, guest counts and the vector lane identical in the portable, Release and sanitizer configurations and no guest rebuild.**

## Accomplishments

- Moved the seam block and compose_sr through db_run statement for statement; local names and switch arms are verbatim.
- Library exports only `db_` prefixed globals; `db_run` is defined in `src/db_cpu.c`; `include/` is byte-identical to v0.4.
- Both mutation lanes read several Core files, write all of them plus the header into scratch trees, compile every `.c` file and require each anchor exactly once across all files.
- The three same-source probes include both units on an existing blank line, so no line number in them moved and no first failing line drifted.
- Total `src/` plus `include/` lines: 1,406 (phase warning 1,567, limit 2,517).

## Task Commits

1. Task 1: move the CPU - `57d6721`
2. Task 2: split record and throughput record - `7491b78`

## Results

- Portable 33 of 33, full Release 44 of 44, full sanitizer 44 of 44, vector lane `PASS: integer_vectors files=48` in both harnesses, compiled counts equal to the preserved values, mutant and first-failure lines equal to the baseline in all three runs.
- Throughput of the move (pair ratio medians, moved over baseline): diagnostic-branch 1.064, interactive-neutral 1.068, system-forms 0.997, under host load near 10, with wide ranges. This is fallback-trigger evidence for plan 15-06, not a verdict.

## Deviations from Plan

None - plan executed as written. One interpretation: the plan names compose_sr through db_run as the moved range while its header list (resolve, read_bus, write_bus, load_u32) implies the preceding seam block moves too; it moved with the CPU.

## Known gap (stated in the split record)

Until plan 15-05, the consumer-record guard hashes `src/dreamblast.c` and neither `src/db_cpu.c` nor `src/db_internal.h`; the build identity checked on the same records covers both.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

- src/db_cpu.c, 15-SPLIT-RECORD.md and 15-THROUGHPUT-AFTER-SPLIT.json exist; commits 57d6721 and 7491b78 are on the branch.
