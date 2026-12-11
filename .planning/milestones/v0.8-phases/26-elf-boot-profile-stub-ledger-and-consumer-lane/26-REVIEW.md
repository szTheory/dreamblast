---
phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
reviewed: 2026-12-09T00:00:00Z
depth: standard
files_reviewed: 26
files_reviewed_list:
  - CMakeLists.txt
  - docs/compiled-guest.md
  - docs/verification.md
  - include/dreamblast/dreamblast.h
  - src/db_internal.h
  - src/dreamblast.c
  - tests/consumer/CMakeLists.txt
  - tests/consumer/elf.c
  - tests/consumer/main.c
  - tests/elf_loader_cases.h
  - tests/fixtures/sh4/elf_stub_literals.json
  - tests/fixtures/sh4/float_pins.json
  - tests/host-consumer/CMakeLists.txt
  - tests/host-consumer/scene_contract.c
  - tests/required-controls.json
  - tests/required-suites.json
  - tests/test_api.c
  - tests/test_elf_consumers.py
  - tests/test_elf_loader_metadata.py
  - tests/test_elf_loader_state.c
  - tests/test_float_pins.py
  - tests/test_loader_bound.py
  - tests/test_scene_qualification.py
  - tests/test_serial_metadata.py
  - tools/macos/SceneHost.m
  - tools/verification.py
findings:
  critical: 0
  warning: 5
  info: 3
  total: 8
  necessity: 1
status: issues_found
---

# Phase 26: Code Review Report

**Reviewed:** 2026-12-09
**Depth:** standard
**Files Reviewed:** 26
**Status:** issues_found

## Summary

Phase 26 adds the `dreamcast-direct-load-elf` boot profile, wires its declared boot state through
`db_get_profile`/`db_create`/`initialize`, adds a 17-row stub citation ledger, adds the
ELF-vs-flat installed/relocated consumer lane, and updates the public boot-state documentation.
The implementation is generally coherent and well-guarded: the loader is a bounded pure transform,
the new profile's SR/VBR/FPSCR/PR/SP/GPR/T values match the documented boot state, the reserved
region is refused for both loader segments and direct loads, and the new consumer compares the
flattened ELF and objcopy flat paths under the same profile.

I verified the claims against the repository rather than the summaries:

- `db-elf-loader-state` builds and passes (6 groups, 1,800 checks); `db-api-contract` passes.
- `tests/test_elf_consumers.py` passes installed and relocated, including both malformed controls.
- `tests/test_elf_loader_metadata.py --group provenance` passes with the 17-row ledger and its digest.
- `tests/test_loader_bound.py` passes (314 loader lines, 3,047 Core lines); `tests/test_core_bound.py`
  passes; `tests/test_float_pins.py` passes; `tests/test_scene_qualification.py` passes;
  `tests/test_evidence_contract.py` and `tests/test_tier_contract.py` pass with the 78/56/22 inventory.
- A loader probe on the retained `build-phase9/guest/guest.elf` flattens to exactly the 172-byte
  `guest.bin` at 0x8C010000 (status OK, one segment, entry 0x8C010000), so the consumer's positive
  claim is real, not a vacuous hash comparison.

No Critical (data-loss, security, or crash) defect was found. The findings below are contract and
documentation mismatches, a provenance over-claim, and test-reliability gaps. The necessity rubric
(`~/.claude/gsd-core/references/necessity-review.md`) was read before classifying WR-05.

## Narrative Findings (AI reviewer)

### Warnings

### WR-01: Public `db_drain_serial` contract says only the program profile is supported, but the ELF profile supports it

**File:** `include/dreamblast/dreamblast.h:159-173`, `src/dreamblast.c:352-353`, `src/dreamblast.c:575-591`
**Category:** contract
**Issue:** `db_create` sets `machine->program = 1` for `DB_ELF_PROFILE_ID`, so `db_drain_serial` passes
its `machine->program == 0U` guard and returns `DB_OK` on a loaded ELF machine. I confirmed this with a
probe linked against the built Core: `db_drain_serial` on a loaded ELF machine returns 0 (`DB_OK`), while
the public header states "Only the program profile supports it; every other profile returns
`DB_UNSUPPORTED`." The ELF profile also inherits the program profile's serial register map and uncached
alias. A caller that feature-detects `DB_UNSUPPORTED` will mis-classify the new profile. The behavior
appears intentional (the `db_get_profile` comment says "no device behavior changes"), so the defect is
the stale public contract.
**Fix:** Either gate transmit capture on an explicit serial/program flag and return `DB_UNSUPPORTED` for
the ELF profile, or update the header comment to state that the ELF profile shares the program profile's
device map (including transmit capture). Add a test for the chosen contract; `test_api.c` currently
exercises only the diagnostic and scene profiles for this call.

### WR-02: The documented ELF profile window is not enforced

**File:** `docs/compiled-guest.md:87-96`, `src/dreamblast.c:310-322`, `src/dreamblast.c:392-401`
**Category:** contract
**Issue:** The new documentation says "The profile window is `0x8C010000`-`0x8C030000` (128 KiB, a
profile-sized retained image) inside a 16 MiB RAM at base `0x8C000000`." The code does not enforce that
address window. `db_load` only refuses `address < ram_base + 0x4000` for the ELF profile, and the loader
only bounds the *total span* to `image_max` (128 KiB) while allowing segments anywhere in the 16 MiB RAM.
I confirmed with a probe that `db_load` accepts a direct load at `0x8C004000` and at `0x8C100000` under
the ELF profile. The loader's own positive fixture `elf_case_p_second_image` places a 24-byte image at
`0x8C030000`, which extends past the documented upper bound. The only enforced region is the
`[0x8C000000, 0x8C004000)` loader reservation.
**Fix:** Enforce the window for the ELF profile (e.g. require `address >= DB_PROGRAM_ENTRY` and
`address + length <= DB_PROGRAM_ENTRY + DB_ELF_IMAGE_MAX` in `db_load`, and pass matching limits to
`dbelf_flatten`), or correct the documentation to state the actual bound (16 MiB RAM, 128 KiB span,
reserved region `[0x8C000000, 0x8C004000)`). Add a negative test for the chosen rule.

### WR-03: `docs/verification.md` still describes revision-7 behavior in current-state sections

**File:** `docs/verification.md:290`, `docs/verification.md:375`, `docs/verification.md:377`, `docs/verification.md:1236`
**Category:** documentation
**Issue:** The API revision was bumped to 8 and the host consumer/replay metadata now require 8
(`tests/host-consumer/scene_contract.c:12` asserts revision 8; its replay metadata writes
`"api_revision":8`; `tools/check_host.py:885` requires `replay.api_revision == API_REVISION`, which is 8).
The verification guide still says the standalone consumer uses "revision-7 C declarations" (line 290),
the fixed replay "uses API revision 7" (line 377), and the native-host evidence is "stale after the
revision 7 change" (lines 375 and 1236). The revision-8 header/`SceneHost.m` change also makes the
native evidence stale again, so the stated cause is now wrong.
**Fix:** Update the current-state statements to revision 8 / "after the revision 8 change" and state the
native lane's disposition for this change. Leave the historical Phase 6/float/video descriptions of
revision 7 alone; they describe the state at those milestones.

### WR-04: Stub ledger over-claims profile coverage, and the validator never checks `profiles`

**File:** `tests/fixtures/sh4/elf_stub_literals.json:220-241`, `tests/test_elf_loader_metadata.py:151-195`
**Category:** test reliability
**Issue:** The `ccr` ledger row lists `dreamcast-direct-load-elf` in `profiles`, but its cited test
`serial_capture:ccr-read` runs only `dreamcast-direct-load-program` (`tests/serial_capture.c:2485`
sets `access_profile = "dreamcast-direct-load-program"`). The ledger validator checks only that the label
occurs exactly once in the suite source; it never validates `profiles` (or the `address` format, or the
`behaviour`/citation field types). A row can therefore claim a profile it does not test and still pass.
The `sysinfo`/`romfont`/`flashrom`/`gd-misc`/`gd2`/`menu` rows likewise list scene, video, program and
ELF while their cited `elf_loader_state` test exercises only the ELF profile.
**Fix:** Validate `profiles` against the known profile IDs (non-empty, no duplicates) and `address` as a
hex word, and add at least one ELF-specific case for each row that lists the ELF profile (or remove ELF
from rows whose cited test does not cover it). If one citation per row is intended, document that and
drop the unverified profile entries.

### WR-05: Generality without instantiation — the new SR/VBR/T boot fields are constant for every profile

**File:** `include/dreamblast/dreamblast.h:73`, `src/db_internal.h:108`, `src/dreamblast.c:291-335`, `src/dreamblast.c:355-358`
**Category:** necessity
**Issue:** Phase 26 adds `initial_sr`, `initial_vbr`, `initial_fpscr` and `initial_pr` to the public
`db_profile` struct and `boot_sr`, `boot_vbr`, `boot_fpscr`, `boot_pr` and `boot_t` to `db_machine`.
Only `initial_fpscr` and `initial_pr` actually vary: every `db_get_profile` branch sets
`initial_sr = DB_SR_INITIAL & ~UINT32_C(1)` (0x400000f0) and `initial_vbr = 0U`, and `initial_t` is
never set (it stays 0 from `db_profile profile = {0}`). The `initialize` assignments
`machine->sr = machine->boot_sr`, `machine->vbr = machine->boot_vbr` and
`machine->state.t = machine->boot_t` therefore reproduce the previous hardcoded values for all four
profiles. The new public fields and machine state are a data-driven mechanism with a single value across
the whole lifetime of the stack; the documentation itself says only FPSCR and PR deviate from the
existing declaration (`docs/compiled-guest.md:96`).
**Fix:** Keep the two fields that vary (`initial_fpscr`, `initial_pr`), restore the hardcoded SR/VBR/T
initialization in `initialize`, and drop `boot_sr`/`boot_vbr`/`boot_t` (or record a concrete planned
profile that needs different values). This is a scope decision, not a correctness fix.

### Info

### IN-01: Host consumer's PASS line still prints `revision=7`

**File:** `tests/host-consumer/scene_contract.c:231`
**Category:** documentation
**Issue:** The file's static assert (line 12) and replay metadata (line 116) were updated to revision 8,
but the final line prints `PASS: independent scene consumer; revision=7 ...`. `tools/check_host.py:1359`
only checks the `PASS: independent scene consumer` prefix, so the stale number is not caught and is
retained as misleading evidence output.
**Fix:** Change the printed revision to 8 (or derive it from `DB_API_REVISION`).

### IN-02: The ELF consumer's malformed-mode "state=unchanged" assertion is structurally vacuous

**File:** `tests/consumer/elf.c:154-198`, `tests/test_elf_consumers.py:144-158`
**Category:** test reliability
**Issue:** `dbelf_flatten` is a pure function with no machine parameter. The malformed mode loads the
valid flat image into a machine, calls `dbelf_flatten` on the mutated ELF, and then asserts the machine
is byte-identical. Because the loader never receives the machine, the assertion cannot observe any
loader effect on it; it only proves the consumer's own code did not mutate the machine between the two
hashes. The pinned control lines `state=unchanged` therefore overstate what is tested.
**Fix:** Either drop the machine-unchanged claim from the malformed output, or make the check meaningful
by checking the loader output-buffer canary after refusal (as `test_elf_loader_state.c` does) and
stating that the loader is a pure transform. Alternatively, feed the mutated ELF through the full
flatten-then-load path and require the load to be refused.

### IN-03: `stub_ledger_controls` does not assert its control count

**File:** `tests/test_elf_loader_metadata.py:198-230`, `tests/test_elf_loader_metadata.py:347-353`
**Category:** test reliability
**Issue:** The function runs seven negative controls but returns `accepted` without asserting it equals
7, and the `elf_loader_provenance` PASS line (which reports `stub_controls=7`) is not pinned in
`tests/required-controls.json`. Deleting a control case would silently reduce the count and the suite
would still pass.
**Fix:** Add `assert accepted == 7` (or an `EXPECTED_STUB_CONTROLS` constant), and pin the provenance
PASS line if the count is meant to be evidence.

---

_Reviewed: 2026-12-09_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
