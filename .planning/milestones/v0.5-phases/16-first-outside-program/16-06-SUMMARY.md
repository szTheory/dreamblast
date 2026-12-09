---
phase: 16-first-outside-program
plan: "06"
subsystem: core-profile
tags: [program-profile, boot-state, exit-sentinel, serial-capture-suite]
requires:
  - phase: 16-first-outside-program
    provides: 16-05 header at API revision 6 with the program profile id, DB_PROGRAM_* constants and DB_STOP_PROGRAM_RETURN
provides:
  - Profile dreamcast-direct-load-program with the declared boot state, 16 MiB RAM, a 65,536-byte image cap and no devices
  - DB_STOP_PROGRAM_RETURN at the exit address 0xFFFFFFF0 with no branch pending, nothing retired
  - Program decode rule (scene integer rows that are not system rows plus MOV.L @Rm+,Rn)
  - Suite serial_capture (groups boot and exit, eleven counted controls) registered, ledgered and pinned
affects: [16-07 and 16-08 add serial store decode and the drain body; 16-09 runs the outside program]
actuals:
  tokens: 70000
  tasks: 2
  commits: 3
plan_head_before: a20e310911c2ee631d16e4f176d47ce5a2593c37
plan_head_after: 64c6389a2c73e46634048d4d0581587971f31ac7
key-files:
  created:
    - tests/serial_capture.c
  modified:
    - src/db_internal.h
    - src/dreamblast.c
    - src/db_cpu.c
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - docs/verification.md
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "Private program flag adds only large RAM and the exit rule; the scene flag stays the device flag (A-02), so framebuffer, input and audio stay DB_UNSUPPORTED with no edit."
  - "The decode rule is computed in db_decode_init from the row bits: DB_ROW_PROGRAM, or a scene row whose op is not DB_OP_SYSTEM. Only the 0x6006 row text changed."
status: complete
---

# Phase 16 Plan 06: Program profile and return stop Summary

**A developer can create dreamcast-direct-load-program, load up to 65,536 bytes, and observe the declared boot state and the documented return stop through the public API; the new suite is registered, ledgered (164 entries) and pinned, and the earlier profiles are unchanged.**

## What was built

- Red step (7ba7a0a): `tests/serial_capture.c` with groups boot and exit and eleven counted controls, plus the `db-serial-capture` target (test not yet registered). It failed to build before the Core edit because the private `program` and `pr` fields did not exist; the failure was a compile error rather than a runtime failure, which still satisfies the red-by-design step (A-10).
- Core (5374807): `program` and `pr` fields and the `large_ram` helper in `db_internal.h`; the third profile branch, RAM-and-image-only allocation (VRAM and sound pointers stay NULL), the boot state and `pr = DB_PROGRAM_EXIT` in `initialize`; `DB_ROW_PROGRAM`, the program decode rule and the sentinel stop in `db_cpu.c`. The sentinel check sits in the already-failing fetch branch, so the hot path gains no instruction.
- Registration (64c6389): CMake test, required and portable lists, expected sets (35 portable, 12 local, 47 total), the inventory sentence, fourteen ledger lines (164 entries) and the second Phase 16 pin (digest 3969e053...a283).

## Verification

- `db-serial-capture` prints `GROUP boot pass checks=230`, `GROUP exit pass checks=129`, the eleven CONTROL lines and the PASS line.
- Portable check (35 suites), Release full check (47) and sanitizer full check (47, no sanitizer report) all pass, run serially in build-p16-portable, build-p16 and build-p16-san.
- Decode counts, old-profile strings and the timer and paced mutation lanes passed unchanged (no anchor text touched).
- Core line total: 1,588 against the 2,517 limit and the 1,919 decision point. Delta +30 from the live 1,558 (plan ceiling 1,640).

## Deviations from Plan

None in code or scope. One process note: the first portable run after the Core edit failed `host_driver_contract` (`test_bounded_child_output_and_deadline_fail_closed`, `PermissionError` killing a child process group under load); the identical command passed on the single rerun, as the hazard notes anticipate. The plan's stated pre-plan Core total was about 1,555; the live count was 1,558.

## Known Stubs

None added. The `db_drain_serial` stub from 16-05 is still the stub; 16-08 replaces it.

## Threat Flags

None. T-16-15 to T-16-19 are covered by the controls above (device calls, VRAM refusal, sentinel and neighbour controls, whole-struct and whole-buffer comparison on each refused load).

## Self-Check: PASSED

Files and commits verified present: tests/serial_capture.c, 7ba7a0a, 5374807, 64c6389.
