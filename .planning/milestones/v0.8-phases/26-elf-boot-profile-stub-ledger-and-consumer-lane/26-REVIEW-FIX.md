---
phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
fixed_at: 2026-12-10T00:00:02Z
review_path: .planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-REVIEW.md
iteration: 1
findings_in_scope: 8
fixed: 6
skipped: 2
status: partial
---

# Phase 26: Code Review Fix Report

**Fixed at:** 2026-12-10T00:00:02Z
**Source review:** `.planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-REVIEW.md`
**Iteration:** 1

**Summary:**
- Findings in scope: 8 (5 warnings + 3 info; the orchestrator's scope decisions explicitly included IN-01 and IN-03 despite the default `critical+warning` scope)
- Fixed: 6
- Skipped/deferred: 2

## Fixed Issues

### WR-01: Public `db_drain_serial` contract says only the program profile is supported

**Files modified:** `include/dreamblast/dreamblast.h`, `tests/test_api.c`, `tests/fixtures/sh4/float_pins.json`
**Commit:** `6788b58`
**Applied fix:** Rewrote the public `db_drain_serial` comment to state that the program and ELF profiles share the program profile's device map and both support transmit capture, with every other profile returning `DB_UNSUPPORTED`. Added an `api_contract` case that creates a `dreamcast-direct-load-elf` machine, loads the guest at `DB_PROGRAM_ENTRY`, and asserts `db_drain_serial` returns `DB_OK` with zeroed snapshot fields. Because the header text changed, the pinned public-header SHA-256 in `tests/fixtures/sh4/float_pins.json` was recomputed (`8cdafe71...`). The comment was kept at its original physical line count so the Core line total stays 3,047.

### WR-02: The documented ELF profile window is not enforced

**Files modified:** `docs/compiled-guest.md`
**Commit:** `6481e10`
**Applied fix:** Replaced the false "profile window is `0x8C010000`-`0x8C030000`" claim with the actual contract: the loader bounds the flattened span to the 128 KiB `image_max`, `db_load` enforces the same 128 KiB capacity inside the 16 MiB RAM at base `0x8C000000`, there is no enforced `0x8C010000`-`0x8C030000` window, and the only address region the Core refuses is the loader-owned `[0x8C000000, 0x8C004000)`. No loader or `db_load` behavior was changed, so the committed `elf_case_p_second_image` fixture (which loads at `0x8C030000`) remains valid.

### WR-03: `docs/verification.md` still describes revision-7 behavior in current-state sections

**Files modified:** `docs/verification.md`
**Commit:** `0e44e28`
**Applied fix:** Updated the current-state statements only: the standalone consumer's declarations (line ~290), the native-host staleness note (line ~375), the fixed replay's API revision (line ~377), and the restated native-host note (line ~1236) now say revision 8. The native lane's disposition is stated: its evidence is stale after the revision 8 change, was deliberately not refreshed, and is re-run at final milestone qualification. Historical Phase 6/float/video descriptions of revision 7 (lines ~968, ~1117, ~1272) were left untouched.

### WR-04: Stub ledger over-claims profile coverage, and the validator never checks `profiles`

**Files modified:** `tests/test_elf_loader_metadata.py`, `tests/fixtures/sh4/elf_stub_literals.json`
**Commit:** `579be11`
**Applied fix:** `validate_stub_ledger` now validates each row's `address` as an 8-digit hex word and each `profiles` list as non-empty, duplicate-free, and drawn only from the five known profile ids (`KNOWN_PROFILES`). The ledger rows were aligned to what their cited test actually exercises, after reading each cited suite source:
- `ccr` (`serial_capture:ccr-read`): the cited test creates `dreamcast-direct-load-program` only (`tests/serial_capture.c:2485`, reset at `:3346`), so its profiles are now just `dreamcast-direct-load-program`.
- `sysinfo`/`romfont`/`flashrom`/`gd-misc`/`gd2`/`menu` (`elf_loader_state:sl-*`): the cited test creates a `DB_ELF_PROFILE_ID` machine (`tests/test_elf_loader_state.c:484`, slots read at `:509-514`), so the ELF profile is genuinely exercised and was retained; the unverified scene/video/program entries were removed, leaving `dreamcast-direct-load-elf`.

No new test coverage was fabricated. The raw SHA-256 pin was recomputed to `4df74e79...`, and `STUB_LEDGER_ROWS` remains 17.

Note on the scope decision: the orchestrator's predicate was "remove the ELF profile from any ledger row whose cited test does not exercise the ELF profile". Verification showed the six syscall rows' cited test *does* exercise the ELF profile, so ELF was kept there and the non-ELF over-claims (the same reviewer finding) were removed instead. The `ccr` row's cited test does not exercise ELF, so ELF was removed there.

### IN-01: Host consumer's PASS line still prints `revision=7`

**Files modified:** `tests/host-consumer/scene_contract.c`
**Commit:** `4071cf7`
**Applied fix:** Replaced the literal `revision=7` with a `printf` that derives the value from `DB_API_REVISION` (`revision=%u`), so the printed evidence cannot drift from the header. `tools/check_host.py` still matches the `PASS: independent scene consumer` prefix.

### IN-03: `stub_ledger_controls` does not assert its control count

**Files modified:** `tests/test_elf_loader_metadata.py`
**Commit:** `e59fbfc`
**Applied fix:** Added `EXPECTED_STUB_CONTROLS = 7` and raise `ProvenanceError` unless exactly seven controls are accepted, so deleting a control can no longer silently pass.

## Skipped / Deferred Issues

### WR-05: Generality without instantiation — constant SR/VBR/T boot fields

**File:** `include/dreamblast/dreamblast.h:73`, `src/db_internal.h:108`, `src/dreamblast.c:291-335`, `src/dreamblast.c:355-358`
**Reason:** Deferred by the orchestrator to Phase 27 carried-debt triage (QUAL-21). Removing `initial_sr`/`initial_vbr`/`boot_sr`/`boot_vbr`/`boot_t` and restoring hardcoded initialization is a scope decision, not a correctness fix, and no code change was made.
**Original issue:** Phase 26 adds SR/VBR/T boot fields that are constant for every profile; only `initial_fpscr` and `initial_pr` vary. The reviewer recommended keeping the varying fields and dropping the constant data-driven ones, or recording a concrete planned profile that needs different values.

### IN-02: The ELF consumer's malformed-mode "state=unchanged" assertion is structurally vacuous

**File:** `tests/consumer/elf.c:154-198`, `tests/test_elf_consumers.py:144-158`
**Reason:** Accepted observation, no change per the orchestrator. `dbelf_flatten` is a pure transform with no machine parameter; the assertion proves the consumer itself does not mutate the machine between the two hashes. It is not a loader-effect check, and the pinned `state=unchanged` control remains accurate for what it tests.
**Original issue:** The malformed-mode assertion cannot observe a loader effect on the machine because the loader never receives it.

## Verification

- Environment: edits and commits were made in the main checkout; `workflow.use_worktrees` is `false`, so no isolated worktree was created and the gate results are reproducible from this tree.
- `cmake --build build`: passed.
- `ctest --test-dir build -R '^(elf_loader_state|elf_loader_provenance|api_contract|elf_loader_bound|evidence_contract|host_driver_contract)$' --output-on-failure`: 6/6 passed.
- `sh scripts/check.sh` (full tier): passed. Portable tier 56/56 suites and local-toolchain tier 22/22 suites passed; `PASS: fresh executed evidence validated`.
- The first full-tier run exposed two consequences of the WR-01 header edit (`float_pins` pinned header digest and `core_bound` line total). The header comment was re-wrapped to its original line count (Core stays 3,047) and the pinned digest was recomputed; the re-run passed cleanly.

---

_Fixed: 2026-12-10T00:00:02Z_
_Fixer: Claude (gsd-code-fixer)_
_Iteration: 1_
