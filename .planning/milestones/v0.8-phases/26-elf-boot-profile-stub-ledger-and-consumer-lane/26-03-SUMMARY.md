---
phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
plan: "03"
subsystem: testing
tags: [elf-loader, consumer, installed-sdk, relocated-sdk, equality, malformed-refusal, inventory]

# Dependency graph
requires:
  - phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
    provides: the DB_ELF_PROFILE_ID boot profile (26-01), the stub ledger pin (26-02) and the revision-8 pin sweep (26-05)
  - phase: 25-bounded-elf32-parser-and-flatten
    provides: dbelf_flatten, dbelf_limits and dbelf_reason_name
provides:
  - "An installed/relocated elf-consumer proving the flattened ELF and the objcopy flat binary load to the same machine state"
  - "Both malformed paths (bad magic, truncated program-header table) refused with the documented reason and snapshot/RAM unchanged"
  - "elf_consumer_contract registered as a local-toolchain suite and the canonical inventory completed to 78 = 56 + 22"
  - "The control ledger re-pinned at 636 entries (8db5dfb7d828...)"
affects: [26-04, phase-27]

actuals:
  tokens: 8560
  tasks: 2
  commits: 2
  plan_head_before: 6320ec038956f2de20f38163f639da7bbb56e20b
  plan_head_after: fd6059a

tech-stack:
  added: []
  patterns:
    - "Installed/relocated consumer hashes db_snapshot fields plus the loaded RAM span for equality"
    - "Malformed-input proof loads the valid flat image first so the unchanged assertion is not vacuous"
    - "Manifest artifact SHA-256 verified before the consumer runs; malformed fixtures are byte mutations in private temp files"

key-files:
  created:
    - tests/consumer/elf.c
    - tests/test_elf_consumers.py
  modified:
    - tests/consumer/CMakeLists.txt
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - tests/required-controls.json
    - tools/verification.py
    - docs/verification.md

key-decisions:
  - "The positive proof hashes the full snapshot field list plus the loaded RAM span; flatten reproduces guest.bin byte-for-byte, so the two hashes are equal"
  - "Malformed modes load the valid guest.bin at DB_PROGRAM_ENTRY first, then require snapshot and a 128 KiB RAM hash to be byte-identical after the refusal"
  - "The harness verifies the manifest guest.elf/guest.bin hashes and builds the consumer installed and relocated with the original prefix hidden"
  - "The six inventory edits and the new control-ledger pin land in one commit so validate_tier_inventory never sees an extra suite"

patterns-established:
  - "Consumer equality claim: pin the admitted artifact hashes, force installed and relocated builds, compare positive lines byte-for-byte"
  - "Refusal proof: load valid state, snapshot and hash, feed mutated bytes, re-snapshot and require equality"

requirements-completed: [CONS-01, CONS-02, CONS-03]

coverage:
  - id: D1
    description: "An installed and relocated elf-consumer flattens guest.elf, loads it under DB_ELF_PROFILE_ID, and hashes the machine state and RAM equal to the flat guest.bin load"
    requirement: CONS-01
    verification:
      - kind: integration
        ref: "ctest --test-dir build -R '^elf_consumer_contract$' --output-on-failure"
        status: pass
    human_judgment: false
  - id: D2
    description: "Bad-magic and truncated-program-header inputs return bad_magic/bad_phdr_table and leave db_inspect and RAM byte-identical"
    requirement: CONS-02
    verification:
      - kind: integration
        ref: "ctest --test-dir build -R '^elf_consumer_contract$' (both CONTROL lines)"
        status: pass
    human_judgment: false
  - id: D3
    description: "No ELF or flat binary is committed; malformed fixtures are byte mutations in private temp files; the canonical inventory is 78 = 56 + 22 with a re-pinned control ledger"
    requirement: CONS-03
    verification:
      - kind: integration
        ref: "sh scripts/check.sh (78 suites, elf_consumer_contract executed, control ledger pin verified)"
        status: pass
    human_judgment: false

duration: ~12min
completed: 2026-12-09
status: complete
---

# Phase 26 Plan 03: ELF Consumer Lane and Inventory Completion Summary

**An installed/relocated SDK consumer proves the flattened ELF and the objcopy flat binary load to the same machine state, both malformed ELF paths are refused with the documented reason and leave the machine byte-identical, and the canonical inventory is complete at 78 = 56 + 22 with a re-pinned control ledger.**

## Performance

- **Duration:** ~12 min
- **Started:** 2026-12-09T23:05Z (after the 26-02 completion commit `6320ec0`)
- **Completed:** 2026-12-09T23:16Z
- **Tasks:** 2
- **Files modified:** 9

## Accomplishments

- Added `tests/consumer/elf.c`: reads the admitted `guest.elf` and `guest.bin` with bounded reads, derives `dbelf_limits` from `db_get_profile(DB_ELF_PROFILE_ID)`, flattens into the 128 KiB window, loads both under `DB_ELF_PROFILE_ID`, and hashes the snapshot fields (16 GPRs, pc, loaded, retired, pending branch/target, t) plus the loaded RAM span.
- Added malformed modes `bad-magic` and `bad-phdr-table`: each loads the valid flat image first, snapshots and hashes a 128 KiB RAM span, requires `DBELF_REFUSED` with `bad_magic`/`bad_phdr_table`, and re-checks byte-identical state.
- Extended `tests/consumer/CMakeLists.txt` with an `elf-consumer` target linking `Dreamblast::Core` and `Dreamblast::elf`, and generalized the package containment loop to check both imported targets and their empty link dependencies.
- Added `tests/test_elf_consumers.py`: verifies the manifest `guest.elf`/`guest.bin` SHA-256, installs the build to a temp prefix, builds the consumer installed and relocated with the original prefix hidden, compares the two positive PASS lines byte-for-byte, and runs both malformed controls from private temp files.
- Registered `elf_consumer_contract` as a local-toolchain suite and moved the canonical inventory to 78 = 56 + 22 in one commit, re-pinning the control ledger at 636 entries.

## Task Commits

Each task was committed atomically:

1. **Task 1: Add the ELF consumer, elf-target containment and consumer harness** - `1360902` (test)
2. **Task 2: Register elf_consumer_contract and complete the inventory** - `fd6059a` (test)

**Plan metadata:** recorded in the final docs commit for this plan.

## Files Created/Modified

- `tests/consumer/elf.c` - the installed/relocated ELF-vs-flat equality and malformed-mode consumer (created in `1360902`)
- `tests/test_elf_consumers.py` - the `elf_consumer_contract` local-tier harness (created in `1360902`)
- `tests/consumer/CMakeLists.txt` - `elf-consumer` target and the extended Core+elf containment loop (modified in `1360902`)
- `CMakeLists.txt` - full-tier `add_test(elf_consumer_contract)` with `DEPENDS compiled_guest_admission` (modified in `fd6059a`)
- `tests/required-suites.json` - appends the suite to `required` and `local_toolchain` (modified in `fd6059a`)
- `tests/test_scene_qualification.py` - literal sets at 78 = 56 + 22 and explicit length assertions (modified in `fd6059a`)
- `tests/required-controls.json` - five consumer lines and the moved tier-contract line (modified in `fd6059a`)
- `tools/verification.py` - the new last `LEDGER_PINS` element (modified in `fd6059a`)
- `docs/verification.md` - the 78-suite inventory sentence (modified in `fd6059a`)

## Decisions Made

- The positive proof hashes the snapshot field list plus the loaded RAM span; `dbelf_flatten` reproduces the 172-byte `guest.bin` exactly, so both machines hash equal without a special-case length.
- Malformed modes load the valid `guest.bin` at `DB_PROGRAM_ENTRY` (0x8c010000) before the refusal call; the 128 KiB RAM hash makes the "unchanged" assertion meaningful.
- The harness verifies the admitted manifest hashes itself (strict JSON plus SHA-256) and builds installed and relocated consumers with the original prefix hidden; the two positive lines are compared byte-for-byte.
- The six inventory edits and the new pin land in one commit so `validate_tier_inventory` and the portable gate never observe an extra suite.

## Deviations from Plan

### TDD gate deviation (Task 1)

**Task 1 declared `tdd="true"` but its files are test/fixture infrastructure only.** The behaviour it exercises (`dbelf_flatten` and the `DB_ELF_PROFILE_ID` load path) already exists from Plans 25 and 26-01, so a genuine RED would require breaking the loader or committing a deliberately failing fixture. This is the TDD fail-fast "unexpected GREEN → feature already exists" case. The task was committed once as `test(26-03)` and the behaviour was proved by the installed harness and the full-tier gate. See TDD Gate Compliance below.

No other deviations. The plan executed as written.

## TDD Gate Compliance

| Gate | Status | Notes |
|------|--------|-------|
| RED | n/a | Task 1 is consumer/harness infrastructure; the covered behaviour already existed, so no intentional RED was possible. `workflow.tdd_mode` is false and the plan is `type: execute`. |
| GREEN | ✓ | `1360902` builds `elf-consumer` and the harness prints the equality and both malformed PASS lines; `fd6059a` runs the suite under the full tier. |
| REFACTOR | — | Not needed. |

## Issues Encountered

None. The focused `installed_consumer` check passed in 7.02 s, and the full-tier `sh scripts/check.sh` passed 56 portable + 22 local suites in 96.38 s and 22.12 s respectively.

## Known Stubs

None.

## Threat Flags

None beyond the plan's `<threat_model>`; the manifest hash check, the pure-loader unchanged proof and the installed/relocated comparison are the planned mitigations T-26-06/07/08.

## User Setup Required

None - no external service configuration required.

## Next Phase Readiness

- `elf_consumer_contract` is registered and green, so Plan 26-04 and Phase 27 inherit a complete 78 = 56 + 22 inventory with a re-pinned control ledger.
- The admitted `guest.elf`/`guest.bin` remain in ignored `build-phase9/guest`; `git ls-files` shows no committed `.elf` or `.bin`.

---
*Phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane*
*Completed: 2026-12-09*

## Self-Check: PASSED

- All nine declared files exist.
- Commits `1360902` and `fd6059a` are ancestors of HEAD.
- `git ls-files` shows no committed `.elf` or `.bin`.
