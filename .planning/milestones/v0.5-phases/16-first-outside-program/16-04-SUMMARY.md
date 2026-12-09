---
phase: 16-first-outside-program
plan: "04"
subsystem: testing
tags: [api-revision, evidence-checkers, mechanical]
requires:
  - phase: 16-first-outside-program
    provides: 16-03 gate re-check PASSED
provides:
  - Native-host and compiled-qualification checkers and their synthetic-record tests require API revision 6
affects: [16-05 revision pins coupled to the built header]
actuals:
  tokens: 1500
  tasks: 1
  commits: 1
plan_head_before: c07651ab687a5dfec5f282bc4eb05ccbf455c76c
plan_head_after: 5898fa1
key-files:
  modified:
    - tools/check_host.py
    - tools/check_interactive_host.py
    - tools/check_paced_host.py
    - tools/qualify_compiled.py
    - tests/test_host_check.py
    - tests/test_interactive_host.py
    - tests/test_paced_host.py
    - tests/test_scene_qualification.py
    - tests/test_compiled_qualification.py
key-decisions:
  - "No file in the list proved coupled to the built header, so none moved to 16-05."
status: complete
---

# Phase 16 Plan 04: Revision 6 pins for native-lane and compiled-qualification checkers Summary

**Nine tool and test files moved from revision 5 to 6 in one commit (5898fa1): 16 one-line edits, no other change, portable check green with the header still at revision 5.**

## What happened

- Task 1 (5898fa1): the observation label became installed_api_revision_6; the api_revision comparisons in check_host (six, plus the assignment and returned value), check_interactive_host (two), check_paced_host (one) and qualify_compiled (one) became 6; the five synthetic records became 6. The commit stat is 9 files, 16 insertions and 16 deletions.
- Grep gate: 16 lines before, 0 after. The scope gate passes: nothing under src, include, tools/macos, tests/consumer, tests/host-consumer, test_harness.py or test_measure.py differs from main, and tools/verification.py still reads API_REVISION = 5.
- Portable check (build-p16-portable, background): 34 of 34 tests passed; `PASS: fresh executed evidence validated; tier portable`.
- Core line total (src and include, all files): 1,519 lines, unchanged by this plan; below the 1,919 decision point and the 2,517 limit.

## Deviations from Plan

None - plan executed exactly as written.

## Known Stubs

None.

## Handoff

16-05 moves the header and the pins coupled to it. Native-lane evidence that hashes these tools is now stale and is not refreshed (the native lane was not run). Requirements were not marked complete, as instructed.

## Self-Check: PASSED
