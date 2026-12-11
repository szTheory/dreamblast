---
phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
verified: 2026-12-10T05:45:18Z
status: passed
score: 15/15 must-haves verified
covered_files: [".planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-01-PLAN.md", ".planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-01-SUMMARY.md", ".planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-02-PLAN.md", ".planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-02-SUMMARY.md", ".planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-03-PLAN.md", ".planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-03-SUMMARY.md", ".planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-04-PLAN.md", ".planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-04-SUMMARY.md", ".planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-05-PLAN.md", ".planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-05-SUMMARY.md", "CMakeLists.txt", "README.md", "docs/compiled-guest.md", "docs/verification.md", "include/dreamblast/dreamblast.h", "loader/dreamblast_elf.c", "loader/dreamblast_elf.h", "src/db_internal.h", "src/dreamblast.c", "tests/consumer/CMakeLists.txt", "tests/consumer/elf.c", "tests/consumer/main.c", "tests/elf_loader_cases.h", "tests/fixtures/sh4/elf_mutants.json", "tests/fixtures/sh4/elf_stub_literals.json", "tests/fixtures/sh4/float_pins.json", "tests/host-consumer/CMakeLists.txt", "tests/host-consumer/scene_contract.c", "tests/required-controls.json", "tests/required-suites.json", "tests/test_api.c", "tests/test_compiled_qualification.py", "tests/test_elf_consumers.py", "tests/test_elf_loader_metadata.py", "tests/test_elf_loader_state.c", "tests/test_evidence_contract.py", "tests/test_float_pins.py", "tests/test_harness.py", "tests/test_loader_bound.py", "tests/test_measure.py", "tests/test_scene_qualification.py", "tests/test_serial_metadata.py", "tools/macos/SceneHost.m", "tools/measure.py", "tools/verification.py"]
covered_digest: "v4:sha256:b5a67a46a2cfd25256e2cc5be4ede3f42d6e44b9e80f44a5222cfd876f814966"
behavior_unverified: 0
overrides_applied: 0
re_verification:
  previous_status: passed
  previous_score: 15/15
  gaps_closed: []
  gaps_remaining: []
  regressions: []
---

# Phase 26: ELF Boot Profile, Stub Ledger and Consumer Lane Verification Report

**Phase Goal:** An ELF guest runs under a named boot state with a documented per-stub ledger, and installed/relocated SDK consumers load a toolchain-built ELF to the same machine state as the flat-binary path.
**Verified:** 2026-12-10T05:45:18Z
**Status:** passed
**Re-verification:** Yes — after the phase 27 review fixes

## Goal Achievement

### Observable Truths

| #   | Truth   | Status     | Evidence       |
| --- | ------- | ---------- | -------------- |
| 1 | [BOOT-01] `db_get_profile("dreamcast-direct-load-elf")` returns ram_base `0x8C000000`, ram_size `0x01000000`, image_max 131072, initial_sr `0x400000F0`, initial_vbr 0, initial_fpscr `0x00040000`, initial_pr `0xFFFFFFF0`, initial_gpr[15] `0x8CFFFFFC` | ✓ VERIFIED | `src/dreamblast.c:310-322` sets every field from `DB_SCENE_RAM_BASE`/`DB_SCENE_RAM_SIZE`/`DB_ELF_IMAGE_MAX`/`DB_SR_INITIAL`/`DB_ELF_FPSCR_INITIAL`/`DB_PROGRAM_EXIT`/`DB_PROGRAM_STACK`; defines at `include/dreamblast/dreamblast.h:12,25,40,73`. Consequences are exercised by `ep-*`, `bss-*`, `rs-*` and the `api_contract` ELF drain case; `elf_loader_state` passes groups=6 checks=1808. |
| 2 | [BOOT-01] After `db_create` + `db_load` the machine boots with PC = entry, SR `0x400000F0`, VBR 0, FPSCR `0x00040000`, PR `0xFFFFFFF0`, T 0, SP `0x8CFFFFFC`, every other GPR 0 | ✓ VERIFIED | `tests/test_elf_loader_state.c:522-536` (`ep-sr`, `ep-vbr`, `ep-fpscr`, `ep-pr`, `ep-t`, `ep-pc`, `ep-sp`, `ep-gpr-zero`); `initialize` replays `machine->boot_*` (`src/dreamblast.c:247-257`). Suite PASS `groups=6 checks=1808`. |
| 3 | [BOOT-01] Every deviation from the SH-4 reset value is documented (round-to-nearest, DN=1, program-exit sentinel) and machine-checked | ✓ VERIFIED | `docs/compiled-guest.md:85-97`; `tests/test_loader_bound.py:144-174` `check_elf_docs` asserts the heading and each phrase exactly once with ten negative controls; `elf_loader_bound` passes. |
| 4 | [BOOT-02] A 65,664-byte (`0x10080`) standard-layout non-empty-`.bss` span loads under the ELF profile and is refused under the program profile | ✓ VERIFIED | `tests/elf_loader_cases.h:407-415` builder; `tests/test_elf_loader_state.c:604-616` (`bss-length` = `0x10080`, `bss-elf` = `DB_OK`, `bss-program` = `DB_INVALID_ARGUMENT`). The literal `0x8C010000–0x8C030000` address bound is not enforced; the accepted WR-02 disposition corrected the public documentation to the actual 128 KiB-span-in-16-MiB-RAM contract and the single enforced reserved region, so the functional claim (128 KiB retained image, non-empty `.bss` loads) is verified. |
| 5 | [BOOT-02] A direct `db_load` below `0x8C004000` is refused for an ELF machine only; reserved loader segments are refused | ✓ VERIFIED | `tests/test_elf_loader_state.c:583-588` (`rs-elf` refused, `rs-program` control `DB_OK`); `loader/dreamblast_elf.c:166-169` refuses `DBELF_RESERVED_REGION`; `src/dreamblast.c:399-401` is the ELF-only `db_load` guard. |
| 6 | [BOOT-03] `DB_API_REVISION` is 8 in the header and every hard-coded revision-7 pin, with the five revision-sensitive suites green and other profiles unchanged | ✓ VERIFIED | `include/dreamblast/dreamblast.h:40` = 8; `float_pins.json` revision 8 and header SHA `8cdafe71…` equals `shasum -a 256 include/dreamblast/dreamblast.h`; grep finds no revision-7 pin; `api_contract`, `installed_consumer`, `host_driver_contract`, `float_pins`, `core_bound` all pass. |
| 7 | [BOOT-04] A top-level `rts` stops as program return; `db_reset` restores the declared boot state and PC = entry; two loads of the same image are byte-equal in state and RAM | ✓ VERIFIED | `tests/test_elf_loader_state.c:541` (`ep-stop` = `DB_STOP_PROGRAM_RETURN`), `:555-566` (`ep-reset-*`), `:654`/`:663` (`dl-state-equal`, `dl-ram-equal`). |
| 8 | [STUB-01] A schema-1 ledger records 17 rows with id/address/width/access/behaviour/profiles/citation/grade/test; a row without a citation or test fails | ✓ VERIFIED | `tests/fixtures/sh4/elf_stub_literals.json` (17 rows, SHA-256 `eea6f77af0b6…`); `tests/test_elf_loader_metadata.py:160-213` rejects missing citation/test and every invalid field; `elf_loader_provenance` PASS reports `stub_rows=17`. |
| 9 | [STUB-02] The ledger documents current behaviour only with honest profile reachability (syscall slots zero, CCR store-only, cable rows video-only, P4 rows scene-only after IN-04) | ✓ VERIFIED | Ledger rows inspected: 8 P4/timer rows `dreamcast-direct-load-scene` (the profile their cited `system_state`/`timer_state` suites construct), `ccr` `dreamcast-direct-load-program` (its cited `serial_capture:ccr-read` test constructs only the program profile), 2 cable rows video, 6 syscall-slot rows ELF; no device-behaviour claim. The phase 27 IN-04 fix narrowed the eight rows from an over-claimed scene/video set to the tested scene profile and added five counted controls; no coverage was fabricated. |
| 10 | [STUB-02] `elf_loader_provenance` pins the ledger (raw SHA-256 + 17 rows), resolves each `suite:label` exact-once, and proves each check with negative controls | ✓ VERIFIED | `tests/test_elf_loader_metadata.py:31-32,53,160-260`; PASS line `stub_rows=17 stub_sha=eea6f77af0b6 stub_controls=12`; live `shasum -a 256 tests/fixtures/sh4/elf_stub_literals.json` equals the pin. |
| 11 | [CONS-01] Installed and relocated SDK consumers flatten the toolchain `guest.elf`, load it under `DB_ELF_PROFILE_ID`, and produce a machine-state hash equal to the flat `guest.bin` path; the two positive PASS lines are byte-identical | ✓ VERIFIED | `tests/consumer/elf.c:109-152` hashes the snapshot field list plus the loaded RAM span; `tests/test_elf_consumers.py:94-164`; run prints `JOURNEY elf installed`, `JOURNEY elf relocated`, `PASS: elf_consumer flat=… elf=… equal=1`; admitted manifest hashes are verified before any consumer run. |
| 12 | [CONS-02] Bad-magic and truncated program-header-table inputs return the documented reason with `db_inspect` and RAM byte-identical | ✓ VERIFIED | `tests/consumer/elf.c:154-198` loads the valid flat image first, then requires `DBELF_REFUSED` + reason and byte-identical snapshot/RAM; `CONTROL elf-bad-magic rejected: bad_magic state=unchanged` and `CONTROL elf-phdr-table rejected: bad_phdr_table state=unchanged`. (Accepted IN-02 observation: the loader is a pure transform, so this proves the consumer does not mutate the machine.) |
| 13 | [CONS-03] No ELF/flat binary is committed; the admitted `guest.elf` lives in ignored scratch and is hash-verified; malformed fixtures are test-time byte mutations; the provenance scan is clean; inventory is 78 = 56 + 22 | ✓ VERIFIED | `git ls-files` has no `.elf`/`.bin`; `tests/test_elf_consumers.py:102-105` verifies both manifest hashes; `:144-160` mutates in temp files; provenance PASS ends `scans=clean`; `tier_contract` prints `portable=56 local_toolchain=22 … full:78` and `scene_qualification_contract` asserts 78/56/22. |
| 14 | [CONS-04] The outside serial example keeps its `objcopy` path; the ELF/flat equality basis and non-re-qualification are recorded in a disposition table, machine-checked | ✓ VERIFIED | `docs/compiled-guest.md:99-111` (Disposition table, literal `objcopy`); `check_elf_docs` asserts exactly one `objcopy` row; `elf_loader_bound` passes. |
| 15 | [BOOT-01/CONS-04] Public documentation names the ELF boot state, 128 KiB span, reserved region and both deviations with no planning vocabulary; `evidence_contract` stays green | ✓ VERIFIED | `docs/compiled-guest.md:85-97`; `evidence_contract` passes `ledger-controls=16/16 public-controls=4/4 public-files=clean`; `core_bound` passes at 3,047 lines and revision 8. |

**Score:** 15/15 truths verified (0 present, behavior-unverified)

### Required Artifacts

| Artifact | Expected    | Status | Details |
| -------- | ----------- | ------ | ------- |
| `include/dreamblast/dreamblast.h` | `DB_ELF_PROFILE_ID`, `DB_ELF_IMAGE_MAX` 131072, four boot fields, `DB_API_REVISION` 8 | ✓ VERIFIED | Defines at lines 12, 25, 40, 73; revision 8; substantive and consumed by `src/dreamblast.c`. |
| `src/db_internal.h` | `DB_ELF_FPSCR_INITIAL`, `elf`, `image_capacity`, `boot_*` | ✓ VERIFIED | Lines 30, 92, 108; read by `src/dreamblast.c` and the state suite. |
| `src/dreamblast.c` | ELF profile branch, boot/capacity copy, boot replay, reserved guard | ✓ VERIFIED | Lines 247-257, 269-322, 352-359, 399-401; wired into create/load/reset. |
| `tests/elf_loader_cases.h` | `elf_case_p_std_bss` builder | ✓ VERIFIED | Lines 407-415; consumed by the state suite. |
| `tests/test_elf_loader_state.c` | `group_elf_profile` (boot, window, reserved, double-load, slots) | ✓ VERIFIED | Group at lines 508-665, registered at line 678; suite passes 1,808 checks. |
| `tests/fixtures/sh4/elf_stub_literals.json` | 17-row schema-1 ledger | ✓ VERIFIED | 17 rows, SHA-256 `eea6f77af0b6…`; eight scene, one program, two video, six ELF rows. |
| `tests/test_elf_loader_metadata.py` | ledger validation, exact-once labels, pin, 12 negative controls | ✓ VERIFIED | `validate_stub_ledger`/`stub_ledger_controls`; PASS reports rows/digest/controls. |
| `tests/consumer/elf.c` | installed/relocated equality + malformed consumer | ✓ VERIFIED | Links Core + elf; hashes snapshot fields and RAM span; pure-refusal unchanged proof. |
| `tests/consumer/CMakeLists.txt` | `elf-consumer` target + Core/elf containment | ✓ VERIFIED | Lines 11-33 containment loop over both targets; lines 115-123 target. |
| `tests/test_elf_consumers.py` | `elf_consumer_contract` harness | ✓ VERIFIED | Manifest hash check, installed/relocated, byte-identical lines, both malformed controls. |
| `CMakeLists.txt` | `add_test(elf_consumer_contract)` with dependency | ✓ VERIFIED | Lines 339-340. |
| `tests/required-suites.json` | suite in `required` + `local_toolchain` | ✓ VERIFIED | `required`=78, `portable`=56, `local_toolchain`=22; suite present in both. |
| `tests/test_scene_qualification.py` | 78/56/22 literal sets | ✓ VERIFIED | Lines 323-325 assert 78/56/22 with disjoint/cover checks. |
| `tests/required-controls.json` | consumer control lines + tier contract 56/22/78 | ✓ VERIFIED | Line 626; SHA-256 `8db5dfb7d828…` = 636 entries. |
| `tools/verification.py` | new last `LEDGER_PINS` element; loader in the source identity | ✓ VERIFIED | Line 729 matches the live control ledger; line 34 adds `loader`. |
| `tools/measure.py` | `elf_archive` in artifact hashes | ✓ VERIFIED | Line 72; loader archive is part of the check evidence. |
| `docs/verification.md` | 78-suite inventory, live Core sentence, revision-8 current-state prose | ✓ VERIFIED | Line 574 (78 = 56 + 22); lines 1114-1115 (3,047 lines, revision 8); WR-03 current-state statements say revision 8. |
| `docs/compiled-guest.md` | boot-profile subsection + disposition table + loader total | ✓ VERIFIED | Lines 85-111; loader 333 lines; one `objcopy` row. |
| `README.md` | public build/consumer prose at revision 8 | ✓ VERIFIED | Lines 106, 495 say revision 8. |
| `loader/dreamblast_elf.c`, `loader/dreamblast_elf.h` | bounded loader, documented reserved/input/disjointness rules, 64-bit header offsets, 333 lines | ✓ VERIFIED | Header lines 30-32, 51; source lines 88-93, 129-132; loader total 333. |
| `tests/test_loader_bound.py` | `check_elf_docs` phrase/table gate | ✓ VERIFIED | Lines 144-174, called at line 289; `elf_loader_bound` passes at lines=333 core=3047. |
| `tests/test_evidence_contract.py` | `loader/` in `PUBLIC_ROOTS` | ✓ VERIFIED | Line 28; `evidence_contract` passes `public-files=clean`. |
| `tests/test_measure.py` | stale-loader and per-source identity controls | ✓ VERIFIED | Lines 98, 133; loader edits invalidate a passing check. |
| Revision-8 pin files (`test_api.c`, `consumer/main.c`, `host-consumer/*`, `SceneHost.m`, `float_pins.json`, `test_float_pins.py`, `test_serial_metadata.py`) | every pin at revision 8 | ✓ VERIFIED | No revision-7 pin remains; five revision-sensitive suites pass. |

### Key Link Verification

| From | To  | Via | Status | Details |
| ---- | --- | --- | ------ | ------- |
| `include/dreamblast/dreamblast.h` | `src/dreamblast.c` | profile id, image max, boot fields, revision | WIRED | `db_get_profile`/`db_create` reference the defines. |
| `src/db_internal.h` | `src/dreamblast.c` | `elf`, `image_capacity`, `boot_*` | WIRED | Set in `db_create`, consumed by `initialize`/`image_capacity`/`db_load`. |
| `tests/test_elf_loader_state.c` | `src/db_internal.h` | private include via `src` include dir | WIRED | `#include "db_internal.h"`; CMake adds `src` at line 132. |
| `tests/elf_loader_cases.h` | `tests/test_elf_loader_state.c` | `elf_case_p_std_bss` builder | WIRED | Builder called at line 597. |
| `tests/fixtures/sh4/elf_stub_literals.json` | `tests/test_elf_loader_metadata.py` | strict parse, validate, pin | WIRED | `validate_stub_ledger` reads and validates the live file. |
| `tests/test_elf_loader_metadata.py` | `tests/test_elf_loader_state.c` | six `sl-*` labels exact-once | WIRED | Provenance PASS; labels present once each (lines 547-552). |
| `tests/consumer/elf.c` | `loader/dreamblast_elf.h` | `dbelf_flatten` + `dbelf_reason_name` + profile limits | WIRED | `limits_for_elf` and malformed path use them. |
| `tests/test_elf_consumers.py` | compiled manifest | `guest.elf`/`guest.bin` SHA-256 | WIRED | `read_pinned` verifies both (lines 102-105). |
| `CMakeLists.txt` | `tests/test_elf_consumers.py` | `add_test(elf_consumer_contract)` | WIRED | Lines 339-340; suite executed by ctest as test 78. |
| `tests/required-suites.json` | `CMakeLists.txt` | inventory arrays + registration | WIRED | `tier_contract` passes with no extra/missing suite. |
| `tools/verification.py` | `tests/required-controls.json` | `validate_ledger_pin` | WIRED | Last pin digest/count equal the live ledger; `evidence_contract` passes. |
| `tools/verification.py`, `tools/measure.py`, `CMakeLists.txt` | `loader/dreamblast_elf.c`/`.h` | source identity + `elf_archive` + build identity | WIRED | WR-01 fix; `test_measure.py` refuses a stale-loader edit and detects a per-source identity change. |
| `docs/compiled-guest.md` | `tests/test_loader_bound.py` | `check_elf_docs` phrases/table | WIRED | `elf_loader_bound` passes. |
| `tests/fixtures/sh4/float_pins.json` | `include/dreamblast/dreamblast.h` | revision 8 + header SHA | WIRED | SHA equals `shasum -a 256 include/dreamblast/dreamblast.h`. |
| `docs/verification.md` | `tools/linux_portable.py` | live Core-size sentence | WIRED | `core_bound` passes against `tracked_core_lines()`. |

### Data-Flow Trace (Level 4)

N/A — this phase has no rendered/dynamic-data UI. The "data" artifacts are fixture JSON rows, guest image bytes and machine state; each is consumed directly by an executing test or consumer, and the consumer equality hash is computed from live `db_inspect`/`db_read_memory` output (not a static literal).

### Behavioral Spot-Checks

| Behavior | Command | Result | Status |
| -------- | ------- | ------ | ------ |
| ELF boot state, .bss window, reserved guard, double-load, syscall slots | `ctest --test-dir build -R '^elf_loader_state$' -V` | `PASS: elf_loader_state groups=6 checks=1808`; `GROUP elf_profile pass checks=56` | ✓ PASS |
| Ledger validation/pin/controls | `ctest --test-dir build -R '^elf_loader_provenance$' -V` | `PASS: … stub_rows=17 stub_sha=eea6f77af0b6 stub_controls=12 scans=clean` | ✓ PASS |
| Installed/relocated ELF-vs-flat equality + malformed | `ctest --test-dir build -R '^elf_consumer_contract$' -V` | `JOURNEY elf installed/relocated`; both `CONTROL … state=unchanged`; `PASS: elf_consumer_contract …` | ✓ PASS |
| Docs phrase gate + evidence contract | `ctest --test-dir build -R '^(elf_loader_bound\|evidence_contract)$'` | 2/2 passed; `loader_bound lines=333 … core=3047`; `public-files=clean` | ✓ PASS |
| Revision pins + inventory + Core bound | `ctest --test-dir build -R '^(api_contract\|float_pins\|core_bound\|scene_qualification_contract\|tier_contract)$'` | 5/5 passed; `tier_contract portable=56 local_toolchain=22 … full:78` | ✓ PASS |
| All registered suites | `ctest --test-dir build --output-on-failure` | `100% tests passed out of 78`, 96.98 s, exit 0 | ✓ PASS |
| Canonical gate at FINAL REF (source unchanged since) | `sh scripts/check.sh` recorded at `459cc5a` | 56 portable + 22 local suites, `PASS: fresh executed evidence validated`; `git diff 459cc5a..HEAD` has no non-planning file | ✓ PASS |

### Probe Execution

N/A — no `scripts/*/tests/probe-*.sh` exists and no plan/summary declares a probe; the phase's runnable evidence is the CTest suites above.

### Requirements Coverage

| Requirement | Source Plan | Description | Status | Evidence |
| ----------- | ---------- | ----------- | ------ | -------- |
| BOOT-01 | 26-01, 26-04 | Named profile boot state; every deviation documented | ✓ SATISFIED | Truths 1-3, 15; `elf_loader_state` + `elf_loader_bound`. |
| BOOT-02 | 26-01 | 128 KiB profile-sized retained image; non-empty `.bss` loads; reserved region refused | ✓ SATISFIED | Truths 4-5; `bss-*`, `rs-*`, loader reserved refusal. Caveat: the literal `0x8C010000–0x8C030000` address bound is not enforced; the accepted WR-02 disposition corrected the public docs to the actual 128 KiB-span-within-16-MiB contract and the single enforced refusal region (see Gaps Summary). |
| BOOT-03 | 26-05 | Additive profile id, `DB_API_REVISION` 8, other profiles unchanged | ✓ SATISFIED | Truth 6; no revision-7 pin; five suites pass; boot values reproduce prior behavior. |
| BOOT-04 | 26-01 | `rts` program return; reset/load restore; two loads equal | ✓ SATISFIED | Truth 7. |
| STUB-01 | 26-02 | 17-row ledger with citation/grade/test; missing citation/test fails | ✓ SATISFIED | Truth 8. |
| STUB-02 | 26-02 | Current behaviour only; no device changes; validated/pinned | ✓ SATISFIED | Truths 9-10; the IN-04 profile narrowing is the reviewed honest-reachability disposition. |
| CONS-01 | 26-03 | Installed/relocated consumers equal flat path | ✓ SATISFIED | Truth 11. |
| CONS-02 | 26-03 | Malformed path returns documented reason, machine untouched | ✓ SATISFIED | Truth 12 (IN-02 accepted observation). |
| CONS-03 | 26-03 | Fixture posture, no committed binary, provenance scan | ✓ SATISFIED | Truth 13. |
| CONS-04 | 26-04 | `objcopy` disposition recorded, no re-qualification | ✓ SATISFIED | Truth 14. |

No orphaned requirements: every Phase 26 requirement ID appears in at least one PLAN `requirements` field.

### Test Quality Audit

| Test File | Linked Req | Active | Skipped | Circular | Assertion Level | Verdict |
|-----------|-----------|--------|---------|----------|-----------------|---------|
| `tests/test_elf_loader_state.c` | BOOT-01/02/04 | 1,808 checks | 0 | No | Value/Behavioral (private state + run outcome) | PASS |
| `tests/test_elf_loader_metadata.py` | STUB-01/02 | 1 group + 12 controls | 0 | No | Value (schema/digest/label/profile counts) | PASS |
| `tests/test_elf_consumers.py` | CONS-01/02/03 | installed+relocated+2 controls | 0 | No | Behavioral (byte-identical PASS lines, state hash) | PASS |
| `tests/test_loader_bound.py` | BOOT-01/CONS-04 | 1 docs resident + 10 controls | 0 | No | Value (exact-once phrase counts) | PASS |

**Disabled tests on requirements:** 0. **Circular patterns detected:** 0 (expected values come from the live loader/machine and admitted manifest hashes, not from the system under test writing its own fixtures). **Insufficient assertions:** 0.

### Decision Coverage

No trackable decisions in `26-CONTEXT.md` (gate returned `skipped: true, total: 0`); the CONTEXT decisions are prose contracts, all reflected in the verified plans and artifacts.

### Anti-Patterns Found

| File | Line | Pattern | Severity | Impact |
| ---- | ---- | ------- | -------- | ------ |
| — | — | No `TBD`/`FIXME`/`XXX`/`TODO`/`HACK`/`PLACEHOLDER`; no empty/stub implementations; no hardcoded-empty rendering props in the phase-covered files | — | None |

### Advisory (New Scope, Unevidenced)

None. No new-scope Step 7 finding lacks deterministic evidence; the re-verification pass found no blocker or warning.

### Human Verification Required

N/A — infrastructure/foundation phase (emulator core, test harness, provenance and documentation gates) with no user-facing elements. All acceptance criteria are programmatically verifiable, and no truth is `PRESENT_BEHAVIOR_UNVERIFIED` or `insufficient_spec`.

### Gaps Summary

None. All 15 merged must-have truths (ROADMAP success criteria plus plan frontmatter detail) are verified against the live codebase, all artifacts exist and are wired, every key link is connected, and the full registered suite set passes 78/78 (56 portable + 22 local-toolchain) on the current tree, which has no non-planning change since FINAL REF `459cc5a`.

Re-verification confirmed each phase 27 review fix in the live tree: the eight P4/timer ledger rows are narrowed to `dreamcast-direct-load-scene`, five counted controls were added (`EXPECTED_STUB_CONTROLS=12`), the ledger digest is `eea6f77af0b6` with 17 rows, the public current-state prose is revision 8, the loader is in the evidence/package identity, the loader total is 333 with the bounds fixes, the loader header documents the reserved/input/disjointness rules, and `loader/` is in the public-file scan. No regressions were found.

Two deviations from the literal plan wording were already reviewed and accepted, and are carried as dispositions rather than gaps: the `0x8C010000–0x8C030000` address bound is documented as unenforced (WR-02, public docs corrected to the actual contract), and the ledger's profile lists name the profile each cited test actually exercises rather than the earlier broader claim (WR-04/IN-04). The deferred WR-05 (constant SR/VBR/T boot fields) remains with its owner and trigger in the Phase 27 QUAL-21 disposition.

---

_Verified: 2026-12-10T05:45:18Z_
_Verifier: Claude (gsd-verifier)_
