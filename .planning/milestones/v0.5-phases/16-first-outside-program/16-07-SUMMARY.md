---
phase: 16-first-outside-program
plan: "07"
subsystem: core-forms-and-vector-lane
tags: [program-profile, vector-lane, decode-rows, slot-rules]
requires:
  - phase: 16-first-outside-program
    provides: 16-06 program profile, PR field and the serial_capture suite
provides:
  - Vector lane that models PR, judges each record on the machine that decodes it and refuses a program-only word on the scene profile alone (profile_mismatch)
  - 15 program-only decode rows (OR, DIV0U, DIV1, SHLR, SHLL16, ROTCL, STS PR, LDS PR, MOV.B @Rm+, MOV.B and MOV.W R0,@(disp,Rn), MOV.W @(disp,Rm),R0, BSR, RTS, MOVA), each enrolled in the lane as it was added
  - serial_capture groups forms-registers, forms-memory-branch, slots, decode-sets and seven counted controls
affects: [16-08 serial store decode and drain, 16-09 outside program run]
actuals:
  tokens: 90000
  tasks: 3
  commits: 5
plan_head_before: 197d02be98ef25dc89089089f9cf7a984e667b02
plan_head_after: 64c7498313b4f0619586757199d27b3b5238790d
key-files:
  modified:
    - tests/vector_judge.c
    - tools/vectors.py
    - tests/fixtures/sh4/vector_ledger.json
    - tests/test_vectors.py
    - src/db_cpu.c
    - src/db_internal.h
    - tests/test_system_probe.c
    - tests/serial_capture.c
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "DIV1 shifts Rn in place before the operand is read, so with m equal to n the operand is the shifted value; found by the first lane run (43 of 500 records) and fixed from the manual's in-place operation text."
  - "The serial_capture memory helpers were widened to hold the older profiles (diagnostic owns no heap buffers; scene also owns video and sound RAM), so slot and refusal controls compare the whole machine in every profile."
status: complete
---

# Phase 16 Plan 07: The instruction forms the program needs, judged as added Summary

**The lane now reports files=63, admitted=21041, excluded=10459 (31,500 total), unjudged=0, and the program profile decodes the 15 forms the outside program executes; scene and diagnostic profiles still decode 30,018 and 14,865 words and refuse all 15.**

## What was built

- Task 1 (ee3d767): PR loaded and compared in the judge; a program machine beside the scene machine, chosen per record by the scene decode table; coverage is the union of both; `--only-profile scene` and the `profile_mismatch` reason. The 48 forms kept 14,038 admitted and 9,962 excluded.
- Task 2 oracle (3021081) then code (29baef9): eight forms enrolled with census counts (500 admitted each) before the rows; control `profile_mismatch` (vector_contract 22/22); group forms-registers (30 checks) with hand-derived values. Lane: files=56, admitted=18038, excluded=9962. Pin 3, entries 166.
- Task 3 oracle (f37931d) then code (64c7498): seven forms enrolled (MOV.W store excludes 250 and MOV.W load 247 vectors under the existing unaligned-data rule; the other five admit 500); hand-written slot, PR, fault and decode-set values; width-generic load and store helpers. Pin 4, entries 176.

## Verification

- Lane: `PASS: integer_vectors files=63 admitted=21041 excluded=10459 unjudged=0 controls=3/3 rejected`.
- serial_capture: boot 230, exit 129 (unchanged), forms-registers 30, forms-memory-branch 126, slots 138, decode-sets 365; decode sets 35,443 / 30,018 / 14,865.
- Portable check (35 suites), Release full check (47) and sanitizer full check (47, no report) passed, run serially in build-p16-portable, build-p16 and build-p16-san. No mutation anchor text was touched.
- Core line total (src and include): 1,682 against the 2,517 limit, below the 1,780 plan ceiling and the 1,919 decision point; delta +94 from 1,588.

## Deviations from Plan

**1. [Rule 1 - Bug] DIV1 with m equal to n used the unshifted register as operand.** Found during Task 2 (first lane run, 43 failing records). Fix: the operand is the shifted value when the two fields name the same register. Commit 29baef9.

**2. [Rule 3 - Blocking] serial_capture load_words held 8 words and its whole-machine helpers assumed program-profile buffers.** Widened to 32 words and made NULL-safe for the older profiles (commits 3021081, f37931d, 64c7498).

Process notes: the manual PDFs are not in the workspace and no network was used, so the manual operation text was applied from the plan's quoted values and the lane vectors rather than by reading the pages again; the MOV.B @Rm+,Rn with m equal to n expectation is confirmed by the 500 vectors of the form, not by a fresh page quote. Plan 16-07 was resumed once after a usage-limit stop; no work was redone.

## Known Stubs

None added (the 16-05 `db_drain_serial` stub remains for 16-08).

## Threat Flags

None. T-16-20 is covered by the decode-sets group, the old-profile refusal controls and unchanged probe counts.

## Self-Check: PASSED

Commits ee3d767, 3021081, 29baef9, f37931d, 64c7498 present; tests/serial_capture.c and this file exist.
