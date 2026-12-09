---
phase: 15-third-party-judge
plan: "05"
subsystem: verification
tags: [core-source-list, build-identity, guest-rebuild, ledger-pin]

requires:
  - phase: 15-04
    provides: split Core in two units and core-inputs.txt
provides:
  - core_source_paths in tools/verification.py as the one derived Core source list
  - three pinned control lines (list equals CMake, shortened list rejected, per-source identity change detected)
  - fourth ledger pin element (count 113)
  - guests rebuilt once with unchanged reviewed images, manifests refreshed
affects: [15-06, 15-07]

actuals:
  tokens: 14000
  tasks: 2
  commits: 2

plan_head_before: 696b028f5515feebf7321d1836905bfd3ec170a7
plan_head_after: 708c2167dd8ab5aacd48a504d9f9902820de98f1
commits: 2
status: complete

tech-stack:
  added: []
  patterns:
    - "Every list of Core inputs derives from core_source_paths, loaded with runpy"
    - "CMake identity inputs are sorted so they equal the helper list exactly"

key-files:
  created: []
  modified:
    - tools/verification.py
    - tools/compiled_artifact.py
    - tools/interactive_guest.py
    - tools/paced_guest.py
    - tools/check_host.py
    - tools/check_interactive_host.py
    - tests/test_package.py
    - tests/test_measure.py
    - CMakeLists.txt
    - tests/required-controls.json
    - .planning/phases/15-third-party-judge/15-SPLIT-RECORD.md

key-decisions:
  - "CMake sorts the identity source names so core-inputs.txt equals the helper list in order, not only as a set"
  - "The identity control runs cmake from a temporary copy with BUILD_TESTING=OFF and appends one byte to each src file and the public header in turn"

requirements-completed: []

duration: 25min
completed: 2026-12-01
---

# Phase 15 Plan 05: One derived Core source list Summary

**The single-file Core lists are gone: one derived list feeds every recipe, driver and consumer test, three pinned controls prove it matches what CMake builds, and the guests were rebuilt once with identical images, mutant results and compiled counts in Release and sanitizer builds.**

## Accomplishments

- `core_source_paths(source_root)` returns the public header, sorted `src/*.c` and `src/*.h`, `CMakeLists.txt` and the package template. It replaces the literal lists in the compiled, continuing and timer-paced recipes, both host drivers and the consumer test.
- `measurement_contract` takes `core-inputs.txt` as a third argument, requires equality with the helper, rejects each one-entry-shorter list and shows that a one-byte change in each source file (header included) changes the build identity in a temporary copy. It prints the three fixed control lines and still finishes in about 3 s of its 60 s timeout.
- The three lines are required ledger entries; the fourth pin element holds 113 entries (110 plus 3), as the plan's arithmetic predicted.
- Single rebuild with the retained toolchain, no bootstrap: images unchanged at 172, 216 and 1,552 bytes; the builders accepted them against the reviewed digests. Manifest digests are in the split record.
- The consumer-record guard gap from plan 15-04 is closed.

## Task Commits

1. Task 1: derived list, controls, ledger and pin - `da9b84b`
2. Task 2: rebuild record and final comparisons - `708c216`

## Results

- Portable 33 of 33 after the recipe commit (the first run hit the known metadata-file refusal and the identical rerun passed). Full Release 44 of 44 (36 s), full sanitizer 44 of 44 (51 s), run serially in the background.
- Vector lane `PASS: integer_vectors files=48 admitted=14038 excluded=9962 unjudged=0 controls=3/3 rejected` in both harnesses.
- The 35 mutant lines and first failing lines equal the baseline file in both configurations; compiled `installed` and `relocated` output equals the preserved v0.4 record (neutral=1280, pressed=1280).
- `src/` plus `include/`: 1,406 lines, unchanged, against the 2,517 limit. `include/` is identical to the v0.4 tag.

## Deviations from Plan

None - plan executed as written. The plan names no ordering for the CMake identity list; sorting it is the smallest edit that makes exact equality hold.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

- da9b84b and 708c216 are ancestors of HEAD; the split record, ledger and helper exist.
