---
phase: 16-first-outside-program
plan: "09"
subsystem: verification
tags: [outside-program, serial-greeting, determinism-sweep, wrong-output-controls]
requires:
  - phase: 16-first-outside-program
    provides: 16-08 program profile with the uncached alias, serial registers, capture buffer and drain; 16-02 runner and admission; committed literals
provides:
  - The unmodified public-domain serial example runs under dreamcast-direct-load-program and its 15 greeting bytes arrive through db_drain_serial
  - Runner modes whole, sweep, reset and interleave and serial keys in its JSON line
  - Verifier actions greeting and run with eight named wrong-output controls
  - Suite outside_program_run registered (48 suites, 35 portable, 13 local) and ledgered (209 entries)
affects: [16-10 mutation lane, phase 16 verification]
actuals:
  tokens: 14000
  tasks: 2
  commits: 3
plan_head_before: 0851a9c7c23d4182dcabcceddb9ed3e3b28d508f
plan_head_after: 90bb50059f86d3df382012cde8786ae521f34ab6
tech-stack:
  added: []
  patterns:
    - "Verdict function returns ordered named reasons; every control is a private in-memory doctoring of the real report and must be rejected for exactly its own first reason"
key-files:
  created: []
  modified:
    - tools/outside_run.c
    - tools/outside_program.py
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - docs/verification.md
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "serial_pending in the runner line is the number of captured bytes held before the single drain (a capacity-0 query), so it reads 15; the real drain reports 0 left, as the header contract says."
status: complete
---

# Phase 16 Plan 09: The first outside program Summary

**The unmodified, assembled public-domain serial example runs through the project's own runner and Core, its 15 bytes Hello, world! plus CR LF arrive through db_drain_serial, and the run retires exactly the hand-counted 326 instructions with bit rate 26 and the committed final registers, identically across every split, a reset and two interleaved instances.**

## What was built

- Task 1 (3cd2e26, tracer): the runner prints serial_hex, serial_pending, serial_start, serial_end and bit_rate (or "unsupported") and takes an optional `--then N`. The verifier action `greeting` re-checks the source and text (size and hash, no links followed) before each of three bounded child runs and compares every field with the committed literals only: budget 326 then 1 (BUDGET at pc 0xFFFFFFF0, then PROGRAM_RETURN with 0 retired), budget 1000 (return after 326), budget 325 then 2 (BUDGET with a pending slot, then return after 1). It printed `PASS: outside_program_greeting bytes=15 retired=326 bit_rate=26` on the first real run: no triage was needed, no literal, accept row or Core file was touched.
- Task 2 (86e1cdb, 90bb500): runner modes `sweep` (327 splits times drain policies none, 1 and 15, fresh machine each, compared field by field with a whole run), `reset` (mid-output reset with and without a prior drain, offsets restart at 0, a second reset after completion) and `interleave` (two machines in slices of 17 and 5, run once plain and once with one machine reset mid-way). The verifier action `run` adds visible-count checks at the store boundaries from the committed store indices, the three modes and eight controls (wrong_byte, missing_output, extra_byte, wrong_retired, wrong_bit_rate, wrong_final_register, return_alone, wrong_profile), each rejected for its own first reason word; wrong_profile is the real image under the scene profile. Registration: CMake test (full tier, TIMEOUT 120, no skip), required-suites and the qualification test (48, 35, 13), the inventory sentence, 12 ledger lines (209 entries) and the sixth Phase 16 pin element.

## Verification

- `python3 -I tools/outside_program.py run --runner build-p16/db-outside-run` prints 8 CONTROL lines, the SWEEP, RESET and INTERLEAVE lines and `PASS: outside_program_run bytes=15 retired=326 bit_rate=26 stop=program-return` in about 0.8 s.
- Portable check (35 suites, build-p16-portable) passed at the registration commit; Release full check (48 suites, build-p16) passed, outside_program_run in 0.72 s. No sanitizer full check (no Core file changed).
- With build-outside-program moved aside, `ctest -R '^outside_program_run$'` fails with `missing_file: serial.s`; restored afterwards.
- Core line total (src and include): 1,770, unchanged, against the 2,517 limit and the 1,919 decision point.

## Deviations from Plan

**1. [Rule 1 - Spec conflict] serial_pending.** The plan expects serial_pending 15 after the drain, but the header contract (and the 16-08 Core) reports the bytes left after the call, which is 0. The runner now takes a capacity-0 query before the single drain and prints that held count as serial_pending (15); start 0 and end 15 come from the real drain. No Core or literal change.

**2. [Minor] Extra reason words.** The verdict also names wrong_stop, wrong_pc, wrong_offsets, short_output, wrong_second_call, wrong_slot_stop and wrong_visible for mismatches that are not among the eight controls.

Third-run registers are not compared (its snapshot is taken at 325 retired, mid-slot); its bytes, stop, slot state and second call are.

## Known Stubs

None.

## Threat Flags

None. T-16-29 to T-16-32 are covered: the verdict compares greeting, retired count, bit rate, offsets and registers (controls return_alone, wrong_retired, wrong_bit_rate, wrong_final_register); size and hash are re-read before every child run; every child has a deadline and output cap; the suite is full tier only and the image hash is pinned. Nothing downloaded or assembled is committed.

## Self-Check: PASSED

Commits 3cd2e26, 86e1cdb and 90bb500 are present on the branch; the eight files were changed as listed; this file exists.
