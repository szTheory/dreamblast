---
phase: 16-first-outside-program
plan: "10"
subsystem: verification
tags: [serial-capture, determinism, mutation-lane, old-profile-refusals]
requires:
  - phase: 16-first-outside-program
    provides: 16-08 program profile with alias, serial registers and drain; 16-09 outside program run and ledger at 209 entries
provides:
  - Groups splits and reset-isolation and controls serial-old-profiles and alias-old-profiles in the serial capture suite
  - Mutation lane serial_mutation_lane (ten mutants, four self-controls) registered in the portable tier
  - 49 suites (36 portable, 13 local-toolchain) and 224 ledger entries
affects: [phase 16 verification, 16-11]
actuals:
  tokens: 30000
  tasks: 2
  commits: 2
plan_head_before: 01e50a4f5da9925e8db91bdf30710c8b03e4d754
plan_head_after: 784b2142c69365cf55b26d82026f6cd2913e741d
tech-stack:
  added: []
  patterns:
    - "Mutation lane copied from the paced lane in its own file, with the internal header added to the exact-once anchor set"
key-files:
  created:
    - tests/test_serial_metadata.py
  modified:
    - tests/serial_capture.c
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - docs/verification.md
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "Both original guests write bit rate 26: the accept table admits exactly 0x1A at SCBRR2, so the two instances differ in bytes, and rate isolation is shown by one instance's reset clearing only its own rate."
  - "The alias-extended-by-one mutant is an equivalent mutant (an address past 0xACFFFFFF maps outside RAM and faults as before); the lane uses the observable end-moved-down edit of the same boundary instead."
status: complete
---

# Phase 16 Plan 10: Portable proof and mutation lane Summary

**An original 15-byte serial guest gives identical bytes, offsets and final state for all 40 budget splits with no drain, a 1-byte drain and a 15-byte drain, survives reset and two interleaved instances, and is refused by the older profiles; a ten-mutant lane kills each guarded rule in its named group.**

## What was built

- Task 1 (2780b75): groups `splits` (5294 checks) and `reset-isolation` (768 checks). The guest is hand assembled with 7 setup instructions, 2 per byte and a 3-instruction tail, 40 retired, byte k visible once r >= 9 + 2k; every expected value is a literal derived by hand before the run, and the suite passed at once. Reset after 20 retired holds 6 bytes (hand formula) and clears them; a load clears and a refused load keeps the buffer; two instances in slices of 3 and 7, with and without a mid-way reset of one, keep their own bytes, offsets and states. Controls `serial-old-profiles` and `alias-old-profiles` cover stores to SCFTDR2, SCSMR2 and CCR, a load of SCFSR2, a jump to 0xAC010008 and the drain call in the scene and diagnostic profiles (STORE_FAULT, LOAD_FAULT, FETCH_FAULT, DB_UNSUPPORTED, machine unchanged twice). The diagnostic profile has no PC-relative load, so its guests take the address from a literal in the last long word of its window through R15. Ledger 213 entries.
- Task 2 (784b214): tests/test_serial_metadata.py with a baseline, ten mutants each killed by its named group (boot, exit x2, registers x4, drain x2, alias), and four self-controls (zero matches, two matches, unchanged text, comment-only). Registered as portable test serial_mutation_lane (TIMEOUT 120); required-suites, qualification test and inventory sentence updated to 49/36/13; 11 ledger lines; 224 entries pinned (eighth Phase 16 element).

## Verification

- Portable check (36 suites, build-p16-portable) passed; Release full check (49 suites, build-p16) passed. serial_mutation_lane prints `PASS: serial_mutation_lane baseline=pass killed=10/10 self-controls=4/4` in about 4 s.
- Timer and paced mutation lanes passed unchanged (their files were not touched).
- No file under src or include changed; Core line total 1,770 against the 2,517 limit.

## Deviations from Plan

**1. [Spec conflict] Bit rates.** The plan asks for different SCBRR2 values per instance, but the gate accepts only 0x1A. Both guests write 26; the first attempt with 9 was refused by the Core as the accept table says, so this is a test correction, not a Core finding.

**2. [Finding] Equivalent mutant.** The named mutant "alias extended by one address" cannot be observed: the alias view subtracts 0x20000000, so anything outside 0xAC000000 to 0xACFFFFFF lands outside RAM and faults identically (the extended edit survived). Reported rather than weakened; the lane carries `alias-range-end-moved-down` (end 0xACFFFFFD), killed by group alias, and notes the equivalence in a comment.

**3. [Minor] Guest shape.** To fit 7 setup instructions with a rate store, the guest uses MOV.B/MOV.W R0,@(disp,R4) forms around R4 = 0xFFE80004 rather than the R1 byte pairs sketched in the plan.

**4. [Minor] Hand count.** Retired 40 and the visibility formula match the plan. The lane's first run after the crash recovery was verified against the plan before commit.

## Known Stubs

None.

## Threat Flags

None. T-16-33 to T-16-36 are covered: private temporary trees only, exact-once anchors with zero- and two-match self-controls, two-instance interleave with reset, each mutant must fail in its named group.

## Self-Check: PASSED

Commits 2780b75 and 784b214 are on the branch; the listed files exist.
