---
phase: 16-first-outside-program
plan: "08"
subsystem: core-devices
tags: [program-profile, uncached-alias, serial-capture, drain, cache-control-register]
requires:
  - phase: 16-first-outside-program
    provides: 16-05 revision 6 drain stub and header contract, 16-06 program profile, 16-07 program-only decode rows
provides:
  - Uncached alias 0xAC000000 to 0xACFFFFFF as a RAM view for instruction fetch and PC-relative reads only (program profile)
  - Cache control register accepting exactly a 32-bit write of 0x090D from the alias, no effect, no read
  - Eight serial registers accepting exactly the gate record's rows, with instant transmit capture into a 4,096-byte buffer
  - Real db_drain_serial body and the serial-full stop (DB_STOP_SERIAL_FULL, nothing retired)
  - serial_capture groups alias, registers and drain with 18 counted controls
affects: [16-09 outside program run, 16-10 mutation lane over the accept sets]
actuals:
  tokens: 60000
  tasks: 3
  commits: 3
plan_head_before: 6a9489a4fb6d4b5fa605938eea04ee03151ee29e
plan_head_after: aa3d907a44918ae60776b6deb42b34217f5bdfba
tech-stack:
  added: []
  patterns:
    - "Table-driven access guests assembled by a small helper (setup stores, one access, optional jump into the alias) with whole-machine memcmp after every refusal, twice"
key-files:
  created: []
  modified:
    - tests/serial_capture.c
    - src/dreamblast.c
    - src/db_internal.h
    - src/db_cpu.c
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "SCBRR2 accepts exactly the value 0x1A (26), per the gate record and amendment A-12; the plan's task text said any byte and is superseded."
  - "Serial store values are masked to the access width before the exact-value test (a MOV.B or MOV.W stores the low byte or word of the register), the same rule the timer registers already use."
  - "The drain reports pending as the bytes left after the call, so end_offset - start_offset equals copied plus pending as the header says; with nothing to copy, start_offset is the offset of the next byte."
  - "The drain tail is zeroed after a memmove so a drained machine compares equal to one that never held the bytes."
  - "A SERIAL_FULL stop reports the SCFTDR2 address as its fault address, like every other refused device store."
requirements-completed: [PROG-02, PROG-04]
status: complete
---

# Phase 16 Plan 08: The devices the outside program needs, as exact accept sets Summary

**The program profile now runs from the uncached alias, accepts the cache register and the eight serial registers by exact address, width and value, captures transmitted bytes into a 4,096-byte buffer the host drains, and stops with SERIAL_FULL instead of dropping a byte; every refusal leaves the machine unchanged.**

## What was built

- Task 1 (543c649, red by design): groups alias, registers and drain in `tests/serial_capture.c`, with every expected value written by hand from the guest words and the gate record's accept table (cited by address in the comments). It compiled against the 16-05 header and failed in the alias group first.
  - alias: a P1 guest jumps into the alias and runs MOV #5,R1 and MOV #7,R2 from there (five retired, pc 0xAC01000C, R0 0xAC010008); PC-relative long and word literals read through the alias (0x12348678, sign-extended 0xFFFF8678); fetches at 0xAD000000, 0xABFFFFFE and 0xA0000000 stop FETCH_FAULT, a fetch at 0xACFFFFFE stops UNSUPPORTED_OPCODE on the zero word; alias loads and stores refuse; the scene profile still faults at the alias.
  - registers: 16 accepted rows (one retired instruction each, inert rows leave the rest of the machine byte for byte equal); refusal tables for cache value, PC outside the alias, width and read, serial neighbours (including the area-7 spellings), widths, values, unlisted reads, transmit disabled and FIFO reset; the observer refuses every device address at every width.
  - drain: a 17-byte original unrolled writer (7 setup instructions, then two per byte, so (r - 7) / 2 bytes are visible after r retired), partial drains of 1, 15 and the rest with exact offsets, drain timing independence (one instruction at a time against one run), bit rate register 26, reset, successful and refused load, argument and profile refusals, and a 4,097-byte loop writer that stops SERIAL_FULL at 16,392 retired with R3 4096 and R2 1, loses nothing across a drain and ends with all 4,097 bytes in order.
- Task 2 (b6d4a49): the Core.
  - `src/db_internal.h`: `DB_MEMORY_SERIAL` and `DB_MEMORY_CCR`, the serial state in the machine struct (buffer, pending count, 64-bit stream offset, bit rate register, SCSCR2 and SCFCR2), `alias_view` and `read_refused`.
  - `src/dreamblast.c`: `resolve_memory` produces the two kinds only for the program profile with `allow_system` non-zero (so `db_read_memory` cannot reach them); `serial_store` holds the accept rows; `write_bus` takes the cache value 0x090D only while the pc is in the alias; `read_bus` answers SCFSR2 0x0060 and SCLSR2 0; `initialize` clears every new field; the real `db_drain_serial` replaces the stub.
  - `src/db_cpu.c`: the failing-fetch branch (the sentinel test stays first) and `guest_literal` consult the alias; the two load paths refuse a device without a listed read before any state change. The ordinary RAM path gained no instruction.
- Task 3 (aa3d907): 21 ledger lines (3 GROUP, 18 CONTROL) appended, entries 176 + 21 = 197, fifth Phase 16 pin element (`6d016683...`, 197); earlier pin elements and finalized lines untouched.

## Verification

- serial_capture: boot 230, exit 129, forms-registers 30, forms-memory-branch 126, slots 138, decode-sets 365, alias 514, registers 2,135, drain 450; the suite runs in 0.4 s.
- Portable check (35 suites, mutation lanes and decode counts unchanged), Release full check (47 suites) and sanitizer full check (47 suites, no report) passed, run serially in build-p16-portable, build-p16 and build-p16-san.
- **Core line total (src and include): 1,770** against the 2,517 limit, the 1,919 decision point and the 1,967 warning; delta +88 from 1,682 (the plan estimated +120 to +170). The decision point was not reached.
- No mutation anchor text was edited; the observer anchor in `db_read_memory` is unchanged.

## Deviations from Plan

**1. [Rule 1 - Spec conflict] SCBRR2 accept set.** The plan's must-haves and task text say SCBRR2 "stores and reports any byte". The gate record (re-check under amendment A-12) and the plan's own instruction that the gate table wins say exactly 0x1A. Implemented and tested as exactly 0x1A (refusals for 0x00, 0x19, 0x1B and 0xFF). Files: `src/dreamblast.c`, `tests/serial_capture.c`.

**2. [Rule 2 - Correctness] Serial store values are masked to the access width.** The legacy store arm passes the whole source register to `write_bus`; a MOV.B or MOV.W stores only the low byte or word, so SCFTDR2 captures the low byte (0x180 captures 0x80) and the exact-value rows compare the masked value. This is the rule the timer registers already follow. Not a widening: only the listed values pass after masking.

**3. [Rule 3 - Blocking] `load_words` held 128 bytes.** The 17-byte writer needs 48 words; the buffer was raised to 256 bytes (128 words). Commit 543c649.

Process notes: the manual PDFs are not in the workspace and no network was used; the accept rows were taken from the gate record's table as the plan directs. The hand-derived values (retired counts 16,392 and 16,397, byte visibility (r - 7) / 2, alias pcs, literal values) all matched the Core on the first green run; no expectation was adjusted after seeing a Core result.

## Known Stubs

None. The 16-05 `db_drain_serial` stub is replaced.

## Threat Flags

None beyond the plan's register. T-16-24 to T-16-28 are covered: full-buffer stop without retiring and a 4,097-byte guest (sanitizer run clean), exact address/width/value rows with neighbour, width and value controls, alias absent from `resolve_memory` and `allow_system` 0 for the observer, argument checks first with destination and out preserved, whole-struct memcmp after every refusal twice.

## Self-Check: PASSED

Commits 543c649, b6d4a49 and aa3d907 are present on the branch; tests/serial_capture.c, src/dreamblast.c, src/db_internal.h, src/db_cpu.c, tests/required-controls.json and tools/verification.py were changed as listed; this file exists.
