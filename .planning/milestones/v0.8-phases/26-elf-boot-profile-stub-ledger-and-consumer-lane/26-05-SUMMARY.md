---
phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
plan: 05
subsystem: [api, testing, docs]
tags: [api-revision, pins, float-pins, core-bound, consumer]

# Dependency graph
requires:
  - phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
    plan: 01
    provides: DB_API_REVISION 8 in the public header and the ELF boot profile
provides:
  - revision-8 assertions in the SDK contract, installed consumer, host consumer and macOS host
  - float-pins api.revision 8, re-measured header digest and a non-vacuous revision control
  - machine-checked Core-size sentence stating 3,047 lines and revision 8
  - refreshed boot-pr mutation anchor for the serial/float pin lanes
affects: [26-03, 26-04, 27]

actuals:
  tokens: 2018
  tasks: 1
  commits: 1

tech-stack:
  added: []
  patterns:
    - every hard-coded API-revision pin is swept in one atomic commit after a header bump
    - negative controls derive their replacement from the pin instead of a literal

key-files:
  created: []
  modified:
    - tests/test_api.c
    - tests/consumer/main.c
    - tests/host-consumer/CMakeLists.txt
    - tests/host-consumer/scene_contract.c
    - tools/macos/SceneHost.m
    - tests/fixtures/sh4/float_pins.json
    - tests/test_float_pins.py
    - tests/test_serial_metadata.py
    - docs/verification.md

key-decisions:
  - "The float-pins revision control bumps from the pinned revision instead of the literal 8, so it keeps failing after the bump"
  - "The stale serial/float boot-pr mutation anchor now tracks machine->pr = machine->boot_pr, the live Core text introduced by plan 26-01"

requirements-completed: [BOOT-03]

coverage:
  - id: D1
    description: "Every hard-coded revision-7 assertion or pin states revision 8 across the SDK contract, installed consumer, host consumer, macOS host, float-pins fixture and machine-checked Core sentence"
    requirement: BOOT-03
    verification:
      - kind: unit
        ref: "ctest --test-dir build -R '^(api_contract|installed_consumer|host_driver_contract|float_pins|core_bound)$' --no-tests=error (5/5 pass)"
        status: pass
    human_judgment: false

duration: ~15min
completed: 2026-12-09
status: complete
---

# Phase 26 Plan 05: Revision-8 Pin Sweep Summary

**Synchronized every hard-coded API revision-7 pin to revision 8 across the SDK contract, both consumers, the macOS host, the float-pins fixture and the machine-checked Core sentence, turning the five revision-sensitive suites green under the full tier.**

## Performance

- **Duration:** ~15 min
- **Started:** 2026-12-09
- **Completed:** 2026-12-09
- **Tasks:** 1
- **Files modified:** 9

## Accomplishments
- `api_contract`, `installed_consumer`, `host_driver_contract`, `float_pins` and `core_bound` all pass under `-DDREAMBLAST_TIER=full`.
- The SDK contract asserts `DB_API_REVISION == 8U`; the installed consumer's two static asserts and the host consumer's CMake check and static assert name revision 8.
- `tools/macos/SceneHost.m` asserts revision 8 with a revision-8 message; the framebuffer-layout assert values are untouched.
- The float-pins fixture records `api.revision` 8 and the live header digest `a6233736…`; `measured_with` now names the revision-8 header.
- The float-pins revision control derives its replacement from the pin (`pins['api']['revision'] + 1`), so it cannot become a no-op after a bump.
- The public Core-size sentence states the live 3,047-line total and revision 8.

## Task Commits

1. **Task 1: Synchronize every revision-8 pin and the Core-size sentence** - `1ea05a2` (fix)

**Plan metadata:** this docs commit.

## Files Created/Modified
- `tests/test_api.c` - revision-8 contract assertion and comment
- `tests/consumer/main.c` - revision-8 static asserts
- `tests/host-consumer/CMakeLists.txt` - expected API revision 8
- `tests/host-consumer/scene_contract.c` - revision-8 static assert and emitted JSON literal
- `tools/macos/SceneHost.m` - revision-8 static assert and message
- `tests/fixtures/sh4/float_pins.json` - api revision 8, header digest, and refreshed boot-pr anchor digest
- `tests/test_float_pins.py` - revision control bumps from the pin
- `tests/test_serial_metadata.py` - boot-pr mutant anchor tracks `machine->pr = machine->boot_pr;`
- `docs/verification.md` - Core-size sentence states 3,047 lines and revision 8

## Decisions Made
- The replacement text in `api_controls` is computed as `pins['api']['revision'] + 1`, keeping the negative control meaningful for every future revision.
- The boot-pr mutation anchor was refreshed to the live `machine->pr = machine->boot_pr;` line; without it `float_pins` fails `anchor_count` for a reason unrelated to the revision.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Refreshed the stale boot-pr mutation anchor**
- **Found during:** Task 1 (pre-edit survey of the float-pins anchor table)
- **Issue:** Plan 26-01 replaced `machine->pr = machine->program != 0U ? DB_PROGRAM_EXIT : 0U;` with `machine->pr = machine->boot_pr;`, so the pinned `serial/boot-pr-wrong` anchor occurred zero times and `float_pins` would fail even after the revision pins were fixed. The broken-windows entry recorded by 26-01 assigns this sync to plan 26-05.
- **Fix:** Updated `tests/test_serial_metadata.py` to the live anchor text and re-computed the fixture's anchor digest.
- **Files modified:** `tests/test_serial_metadata.py`, `tests/fixtures/sh4/float_pins.json`
- **Verification:** `float_pins` and `serial_mutation_lane` both pass; `serial_mutation_lane` was run separately because it shares the anchor table.
- **Committed in:** `1ea05a2`

---

**Total deviations:** 1 auto-fixed (1 blocking)
**Impact on plan:** The fix is a pin sync required for the plan's own green-`float_pins` criterion, with no behavioural change to the Core.

## Issues Encountered
None beyond the stale anchor above.

## Known Stubs
None.

## Threat Flags
None beyond the plan's `<threat_model>`; the revision-8 sweep is the planned T-26-04 mitigation.

## User Setup Required
None - no external service configuration required.

## Next Phase Readiness
- The header revision 8 is now true in every pin; plans 26-03 and 26-04 can build on a green revision-sensitive baseline.
- `docs/verification.md` still carries historical revision-7 prose describing earlier phases; that prose is qualified and is not a pin.

---

*Phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane*
*Completed: 2026-12-09*

## Self-Check: PASSED
