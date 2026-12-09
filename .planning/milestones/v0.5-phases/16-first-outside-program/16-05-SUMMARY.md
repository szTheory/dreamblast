---
phase: 16-first-outside-program
plan: "05"
subsystem: public-api
tags: [api-revision, serial-drain, header-contract]
requires:
  - phase: 16-first-outside-program
    provides: 16-03 gate re-check PASSED; 16-04 native-lane pins at revision 6
provides:
  - Public header at API revision 6 with the program profile id, program constants, two stop codes, db_serial_snapshot and the db_drain_serial contract
  - Conservative db_drain_serial stub in the library
affects: [16-08 replaces the stub body]
actuals:
  tokens: 9000
  tasks: 2
  commits: 2
plan_head_before: 2e1117aedc41f972e5b708dca350ff169581b5c2
plan_head_after: aca31bc3c53bbe3e851cda83d580708d4c478609
key-files:
  modified:
    - include/dreamblast/dreamblast.h
    - src/dreamblast.c
    - tests/test_api.c
    - tools/verification.py
    - tools/macos/SceneHost.m
    - tests/consumer/main.c
    - tests/host-consumer/CMakeLists.txt
    - tests/host-consumer/scene_contract.c
    - tests/test_harness.py
    - tests/test_measure.py
    - README.md
    - docs/verification.md
key-decisions:
  - "Revision 6 and every header-coupled pin land in one green commit."
status: complete
---

# Phase 16 Plan 05: Revision 6 public contract Summary

**The header now carries the whole serial contract at API revision 6, a tested stub keeps the library in agreement, and every check coupled to the built header moved to 6 in one green commit (885bcfc).**

## What happened

- Task 1 (885bcfc): header gains DB_PROGRAM_PROFILE_ID, DB_PROGRAM_ENTRY/STACK/IMAGE_MAX/EXIT, DB_SERIAL_CAPACITY, DB_STOP_PROGRAM_RETURN (8) and DB_STOP_SERIAL_FULL (9), db_serial_snapshot and db_drain_serial with its full contract comment. The stub returns DB_INVALID_ARGUMENT for NULL machine, NULL out, or NULL destination with non-zero capacity, else DB_UNSUPPORTED, out untouched; its comment notes the unloaded-machine case is transiently DB_UNSUPPORTED until 16-08. test_api.c checks the revision, the stop values and the stub on a loaded diagnostic and a loaded scene machine (PASS line unchanged). Revision pins in verification.py, SceneHost.m, consumer main.c, host-consumer CMake and scene_contract.c, test_harness.py and test_measure.py moved to 6; 5 joined both foreign-revision lists.
- Task 2 (aca31bc): README and docs/verification.md present-tense revision sentences moved to 6; one sentence states native-host evidence hashing SceneHost.m or the host check tools is stale and deliberately not refreshed.

## Verification

- Pin grep gate: 0 matches. Prose grep gate: 0.
- macOS host syntax check passes against the revision 6 header (needed `-DEXPECTED_BUILD_ID='"syntax-check"'`, which the plan's command omitted; the unmodified file needs it too).
- Portable check green at both commits; Release full check green (46 of 46, installed_consumer passed, no guest rebuild).
- Core total (src/ and include/): 1,558 lines, against the starting 1,519, this plan's ceiling of 1,560, the 1,919 decision point and the 2,517 limit.
- Native-lane evidence that hashes SceneHost.m is stale and was not refreshed.

## Deviations from Plan

**1. [Rule 3 - Blocking] Syntax-check flag.** The plan's clang command fails with an undeclared EXPECTED_BUILD_ID (also at the old header); added a dummy define. Not a source change.

**2. Header diff has two deleted lines, not one.** Appending the two stop codes required adding a comma to the `DB_STOP_AICA_FAULT` line, so that line is rewritten with the new names appended. No value changed (7, 8, 9).

No guest recipe, guest source, fixture pin or docs/measurement.json changed. No red commit in this plan. The plan's local tests-first red observation was not performed separately: the new checks and the header were written together and first run green.

## Known Stubs

- src/dreamblast.c db_drain_serial: intentional stub; 16-08 replaces the body.

## Self-Check: PASSED

Commits 885bcfc and aca31bc exist; files listed above exist.
