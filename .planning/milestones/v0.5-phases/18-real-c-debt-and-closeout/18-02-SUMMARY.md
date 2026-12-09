---
phase: 18-real-c-debt-and-closeout
plan: 02
subsystem: testing
tags: [gcc, sh4, program-profile, bounded-runner]

# Dependency graph
requires:
  - phase: 18-real-c-debt-and-closeout
    provides: pinned archive/toolchain preflight and portable Linux runner patterns
provides:
  - First pinned GCC C test executed through the public program profile
  - Bounded runner and independent return/failure protocol controls
affects: [18-03 GCC corpus classification, 18-06 final qualification]

# Actuals
actuals:
  tokens: 11350
  tasks: 2
  commits: 2

# Tech tracking
tech-stack:
  added: []
  patterns: [bounded pinned-archive reads, strict guest-stop protocol, process-group timeouts]

key-files:
  created:
    - tools/gcc_torture.py
    - tools/gcc_torture_run.c
    - tests/fixtures/sh4/torture_start.S
    - tests/fixtures/sh4/torture.ld
    - tests/test_gcc_torture.py
  modified:
    - CMakeLists.txt

key-decisions:
  - "Use 20000121-1.c as the first -Os tracer because it has an explicit zero return and needs no headers or directives."
  - "Only accept a return at DB_PROGRAM_EXIT with DB_STOP_PROGRAM_RETURN, exit tag 0x45, and R0 zero; tag abort as 0x46."

patterns-established:
  - "Hash and validate the pinned archive and retained toolchain before reading selected source members."
  - "Read unsupported opcodes through the public memory API and interpret TRAPA only at the matching guest PC and stop."

requirements-completed: []

coverage:
  - id: D1
    description: "Pinned GCC test 20000121-1.c compiled freestanding and returned through the public program profile."
    requirement: QUAL-05
    verification:
      - kind: integration
        ref: build-p18/gcc/tracer-verified.json
        status: pass
    human_judgment: false
  - id: D2
    description: "Original guest bytes and synthetic children exercise tagged returns, named stops, malformed output, timeout, output bounds, and harness refusal."
    verification:
      - kind: unit
        ref: tests/test_gcc_torture.py#protocol
        status: pass
    human_judgment: false

# Metrics
duration: 25m
completed: 2026-12-04
status: complete
---

# Phase 18 Plan 02: GCC program tracer

**The first pinned GCC C test now executes through the public program profile, with bounded inputs and tagged return/failure classification.**

## Task Commits

1. **Task 1: Execute one retained GCC case end to end with a tagged return** — `ba62912`
2. **Task 2: Prove refusal and timeout classification with original controls** — `cedb1bc`

## Performance

- **Duration:** about 25 minutes, measured from the GSD phase-start timestamp
- **Started:** 2026-12-04T16:01:58Z
- **Completed:** 2026-12-04T16:27:05Z
- **Tasks:** 2
- **Files modified:** 6

## Accomplishments

- Added an `EXCLUDE_FROM_ALL` `db-gcc-torture-run` target and a freestanding SH-4 startup/linker layout with `NOLOAD` BSS, a 64 KiB image limit, and a 64 KiB stack reserve.
- Added archive SHA-512/size verification, retained-toolchain attestation, safe tar member scanning, bounded source/include reads, per-process timeouts, and private ignored build scratch.
- Ran GCC 16.2.0 test `20000121-1.c` at `-Os`: source SHA-256 `5b93de04401f74c32ca0163f36e2d0c2c517e7fe3b4f0588b7c4f6258ec6a835`; generated image 56 bytes, SHA-256 `5cc52152ce1bb0811b419a245517c75dbc7fce2b1d4a7294deb80fa64c4b85d6`.
- The guest retired 9 instructions and stopped at `0xfffffff0` with `DB_STOP_PROGRAM_RETURN`, R1 `0x45`, and R0 `0`. The execution record also pins the Core identity, runner binary, startup/linker sources, compiler flags, and retained GCC/binutils identities.
- Added original guest controls for successful, abort, nonzero, wrong-tag, stray-return, TRAPA, unsupported-opcode, load-fault, and budget routes, plus synthetic malformed-output, timeout, overflow, and harness-refusal cases. All passed.

**Plan metadata:** included in the plan completion commit.

## Files Created/Modified

- `tools/gcc_torture.py` — bounded archive/toolchain preflight, source extraction, compile/link flow, and execution record.
- `tools/gcc_torture_run.c` — strict public-API program runner with bounded chunking and stop-state protocol.
- `tests/fixtures/sh4/torture_start.S` and `tests/fixtures/sh4/torture.ld` — startup, tagged exits, image/BSS bounds, and stack reserve.
- `tests/test_gcc_torture.py` — independent protocol and host-process controls.
- `CMakeLists.txt` — excluded-by-default runner target.

## Decisions Made

- The first tracer uses `20000121-1.c`, an ordinary test with an explicit zero return and no source includes or GCC directives.
- A pass requires the declared exit PC, return stop, expected tag, and zero result. Abort, wrong tags, stray returns, TRAPA, other unsupported words, guest faults, budget exhaustion, and harness failures stay distinct.

## Deviations from Plan

None. The first link attempt exposed SH-4's leading underscore on C symbols; the startup was corrected to call `_main` and define `_abort`/`_exit`, then the planned end-to-end check passed.

## Issues Encountered

The initial startup referenced undecorated `main`, so the cross-linker could not resolve the SH-4 C symbol `_main`. The project-authored assembly was corrected and the actual pinned test passed on the next run.

## User Setup Required

None.

## Next Phase Readiness

Plan 18-03 can extend the same bounded lane to both optimization levels, the closed directive subset, project-owned stubs, full input hashes, and the first complete outcome baseline. QUAL-05 remains pending until that corpus is fully classified and the final lane is qualified.

---
*Phase: 18-real-c-debt-and-closeout*
*Completed: 2026-12-04*

## Self-Check: PASSED

- Both task commits exist in the current history.
- The new files are present, and each plan verification command passed after the final implementation changes.
- The pinned tracer record shows the expected tagged zero return; the independent protocol group passed every named control.
