---
phase: 27-breadth-debt-and-exact-artifact-closeout
reviewed: 2026-12-10T02:57:16Z
depth: standard
files_reviewed: 37
files_reviewed_list:
  - include/dreamblast/dreamblast.h
  - src/db_internal.h
  - src/dreamblast.c
  - loader/dreamblast_elf.c
  - loader/dreamblast_elf.h
  - tests/consumer/CMakeLists.txt
  - tests/consumer/elf.c
  - tests/consumer/main.c
  - tests/elf_loader_cases.h
  - tests/elf_loader_mutant_harness.c
  - tests/fixtures/sh4/elf_mutants.json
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
  - tests/test_elf_mutation_lane.py
  - tests/test_float_pins.py
  - tests/test_loader_bound.py
  - tests/test_measure.py
  - tests/test_scene_qualification.py
  - tests/test_serial_metadata.py
  - tests/test_tier_contract.py
  - tools/verification.py
  - tools/macos/SceneHost.m
  - README.md
  - docs/compiled-guest.md
  - docs/verification.md
  - .github/workflows/check.yml
  - .github/workflows/release.yml
  - CMakeLists.txt
  - LICENSE
findings:
  critical: 0
  warning: 4
  info: 6
  total: 10
  necessity: 0
status: issues_found
---

# Phase 27: Code Review Report

**Reviewed:** 2026-12-10T02:57:16Z
**Depth:** standard
**Files Reviewed:** 37
**Status:** issues_found

## Summary

This is the v0.8 milestone independent review of the product diff from the annotated `v0.7` tag (`e2ca96e`) to the current tree. The loader, Core wiring, tests, fixtures, tools, public docs, CMake and both workflows were read in full; claims were checked against the live repository, not the phase summaries.

The bounded ELF32 loader itself is in good shape. I independently verified the 26 refusal rows and 10 positive rows against the enum, the refusal offsets, the reserved region (`[ram_base, ram_base + 0x4000)`), the ELF-profile boot state (SR `0x400000F0`, VBR 0, FPSCR `0x00040000`, PR `0xFFFFFFF0` sentinel, SP `0x8CFFFFFC`, T 0), and the 17-row stub ledger. The loader has no allocation, I/O or mutable global state, and refused calls leave the caller buffer and success metadata untouched. The mutation lane kills all 14 named mutants with 8/8 self-controls; the provenance, loader-bound, tier-contract, evidence-contract, float-pin, core-bound and serial-lane suites all pass at the current tree. The canonical inventory and control-ledger pin agree at 78 = 56 + 22 (`sha256 8db5dfb7...`, 636 entries), and the public loader sentence matches 314 lines / stop 350 / warning 315 / API revision 1.

The findings below are the gaps I could prove. The highest-impact one is verification-integrity rather than runtime: the new `loader/` product tree is not in the evidence source identity, the package identity, or the public-file scan, so a loader change can escape the exact-artifact and public-text guards. One 32-bit program-header offset computation can truncate for inputs above 4 GiB (not reachable through the shipped 128 KiB profile, but reachable through the installed public loader API). Several public prose sentences still state the current API revision as 7, directly contradicting the header (8) and `docs/verification.md:1112`. The release workflow's `gh release create` step is not idempotent.

Checks run: `test_elf_loader_metadata.py --group provenance` (PASS), `test_loader_bound.py` (PASS 314/3047), `test_elf_mutation_lane.py` (14/14 killed, 8/8 controls), `test_elf_loader_state` (6 groups, 1800 checks), `test_float_pins.py --group all` (PASS), `test_core_bound.py` (PASS 3047), `test_evidence_contract.py` (PASS, ledger pin and 4/4 public controls), `test_tier_contract.py` (PASS 56/22/78, 31/31 controls), `test_serial_metadata.py` (10/10 killed, 4/4 controls), and the scene-qualification inventory test. The freeze hashes in `27-FREEZE.md` match the live `src/`, `include/` and `loader/` bytes.

## Narrative Findings (AI reviewer)

No structural (fallow) pre-pass was provided, so this section contains only findings from direct code review.

## Warnings

### WR-01: Loader source is outside the evidence source identity and the installed package identity

**File:** `tools/verification.py:31-34`, `tools/verification.py:60-67`, `tools/measure.py:66-73`, `CMakeLists.txt:347`, `CMakeLists.txt:385`
**Issue:** The new product tree `loader/` is not part of the source set that the check hashes. `verification_source_paths` declares `CMakeLists.txt`, `.github/workflows`, `cmake`, `include`, `src`, `tests`, `tools` and `scripts`, but not `loader`; `core_source_paths` likewise lists only the public header, `src/*.c|*.h`, `CMakeLists.txt` and the package config. `measure.artifact_hashes` hashes the Core archive, the runner, the benchmark and the verification sources, but not `libdreamblast_elf.a`. `CMakeLists.txt:385` puts only `$<TARGET_FILE:dreamblast_core>` in `targets-*.json`. The `Dreamblast_BUILD_ID` (and the `identity-<config>.txt` the elf consumer checks) is therefore unchanged by a loader edit.

Consequence: after a passing canonical check, editing `loader/dreamblast_elf.c` or `.h` does not invalidate the recorded `verification_source:*` hashes or the archive hash, and `measure.validate_check` / `check_host.validate_current_canonical_check` will accept the old passing report. The same identity is used by the installed and relocated `elf_consumer_contract`, so a stale elf library can be paired with a matching Core identity. This is exactly the exact-artifact property the new loader suites are meant to protect, and it is not currently covered.
**Fix:**
- Add `"loader"` to the `declared` tuple at `tools/verification.py:34` so `source_files_manifest()` and `verification_source_hashes()` include `loader/dreamblast_elf.c` and `.h`.
- Add the elf archive to `measure.artifact_hashes` (`tools/measure.py:70-73`) and to `targets-*.json` / the check evidence (`CMakeLists.txt:385`), e.g. an `"elf_archive": "$<TARGET_FILE:dreamblast_elf>"` field, and compare it in the evidence validators.
- For the package identity, either add the loader source to `_db_identity_inputs` (`CMakeLists.txt:347`) or add a separate `Dreamblast_ELF_BUILD_ID`; changing the Core identity has pin consequences, so the orchestrator should choose deliberately.
- Add a `test_measure.py` stale-source control for a loader-only edit so a regression in the source set is caught.

### WR-02: Program-header record offset is computed in 32 bits and can truncate

**File:** `loader/dreamblast_elf.c:122-134`
**Issue:** `const uint32_t record = phoff + i * DBELF_PHDR_SIZE;` and the subsequent `le32(elf + record + 4U)` … `le32(elf + record + 28U)` are all evaluated in 32-bit arithmetic. The table bound check is correctly 64-bit (`table_bytes > (uint64_t)elf_length - (uint64_t)phoff`), but `phoff` is a 32-bit field and `elf_length` is `size_t`. If a caller passes an input longer than 4 GiB with `limits->image_max` within 64 KiB of `UINT32_MAX` (the `DBELF_LENGTH_SLACK` check permits this), `phoff` can be near `UINT32_MAX` and `record + 28U` wraps. The reads stay inside the input buffer because the wrapped value is small, so this is not an out-of-bounds read, but the parser then reads the wrong bytes and can mis-attribute or mis-validate a program header. The shipped ELF profile (`image_max = 0x20000`) refuses any input above 192 KiB, so this is not reachable through `DBELF_PROFILE_ID`, but the installed `dbelf_flatten` is a public API that accepts caller-supplied limits.

**Freeze impact:** `loader/` — a fix here reopens the freeze. Report to the orchestrator; do not fix silently.
**Fix:** Compute the record and every field offset in `size_t`/`uint64_t`, e.g. `const uint64_t record = (uint64_t)phoff + (uint64_t)i * DBELF_PHDR_SIZE;`, use `(size_t)record` for the reads, and refuse (or cap) any `elf_length > UINT32_MAX` before parsing so `reason_file_offset` remains representable. The existing table check already proves `record + DBELF_PHDR_SIZE <= elf_length`, so the only change needed is the wider type plus an explicit input-length cap.

### WR-03: Public prose still states the current API revision as 7

**File:** `docs/verification.md:195`, `README.md:495`, `README.md:106`, `docs/compiled-guest.md:443`
**Issue:** The shipped header defines `DB_API_REVISION` as 8 (`include/dreamblast/dreamblast.h:40`), and `docs/verification.md:1112` says "the public API revision is 8", but `docs/verification.md:195` says "The public experimental source API is revision 7, which adds three symbols to revision 6". That is a present-tense claim and directly contradicts the same document. `README.md:495` tells a reader to build the native host from "the installed revision-7 C package" even though the host's `_Static_assert` now requires revision 8 (`tools/macos/SceneHost.m:27`). `README.md:106` and `docs/compiled-guest.md:443` likewise say the consumers "run unchanged on API revision 7". The public-text scan (`tests/test_evidence_contract.py`) checks forbidden identifiers, the inventory sentence and a fixed phrase list, but not revision consistency, so none of these is caught.
**Fix:** Make the historical statements past tense ("revision 7 added three symbols to revision 6") and update the current build instructions to revision 8. Optionally add a public-text control that the current revision is stated consistently with `header_api_revision()`.

### WR-04: Release workflow's `gh release create` is not idempotent

**File:** `.github/workflows/release.yml:40-47`
**Issue:** The release job runs `gh release create "$GITHUB_REF_NAME" <tarball> --title ... --generate-notes`. If the workflow is re-run after a partial failure (for example the release object was created but the asset upload or a later step failed), `gh release create` fails because the release already exists, and the published release can be left without its asset. A re-run of the same tag therefore does not converge. The workflow has a timeout and a concurrency group, and the checkout is pinned, so this is the remaining re-run hazard.
**Fix:** Make the step converge, e.g. `gh release view "$GITHUB_REF_NAME" >/dev/null 2>&1 || gh release create ...`, or create with `--draft`, upload with `gh release upload --clobber`, then `gh release edit --draft=false`. Record the chosen shape in `docs/verification.md`.

## Info

### IN-01: Installed loader header does not document the reserved region or the input-length bound

**File:** `loader/dreamblast_elf.h:28-32`, `loader/dreamblast_elf.c:86-88`, `loader/dreamblast_elf.c:156-159`
**Issue:** `dbelf_limits` documents `ram_base`, `ram_size` and "the largest flat image the caller accepts", but the loader also unconditionally refuses any segment that overlaps `[ram_base, ram_base + 0x4000)` and refuses an input file longer than `image_max + 0x10000` (`DBELF_LENGTH_SLACK`). The `DBELF_RESERVED_REGION` enum name hints at the first rule, and `docs/compiled-guest.md` states the 16 KiB region, but an external caller of the installed header cannot derive the size or the input-file allowance from the API contract. The reserved size is a hard-coded `DBELF_RESERVED_SIZE`, not a `dbelf_limits` field, so a future profile with a different reserved size cannot be expressed.
**Freeze impact:** `loader/` — a header/contract change reopens the freeze.
**Fix:** Document both rules in `dbelf_limits` / `dbelf_flatten`, and consider adding a `reserved_size` field (or deriving it from the profile) so the loader and `db_load` cannot drift.

### IN-02: Loader header does not state that `out` must be disjoint from `elf`

**File:** `loader/dreamblast_elf.h:46-50`, `loader/dreamblast_elf.c:222-226`
**Issue:** `dbelf_flatten` zero-fills `out` (`memset(out, 0, length)`) before copying from `elf`. If a caller passes overlapping `out`/`elf` spans, the zero-fill corrupts the input before the copy. The Core API explicitly makes "disjoint argument/output/instance spans" a caller precondition (`include/dreamblast/dreamblast.h:114-116`), but the loader header only says "Valid, aligned native pointers are caller preconditions" and does not state disjointness.
**Freeze impact:** `loader/` — a header change reopens the freeze.
**Fix:** State in the `dbelf_flatten` comment that `out`, `elf` and `info` must not overlap, or add an internal overlap check that refuses.

### IN-03: Public-file scan omits the new `loader/` tree

**File:** `tests/test_evidence_contract.py:28`
**Issue:** `PUBLIC_ROOTS` covers `README.md`, `docs`, `CMakeLists.txt`, `.github/workflows`, `cmake`, `include`, `src`, `tests`, `tools` and `scripts`, but not `loader`. `loader/dreamblast_elf.h` is installed as a public header, so a planning identifier, home-directory path or other forbidden token added to `loader/` would not be caught by the public group that `require_public_text` runs on every acceptance path.
**Fix:** Add `'loader'` to `PUBLIC_ROOTS` and add a counted control that a planted forbidden token in a synthetic `loader/` file is refused. No product source change; no freeze impact.

### IN-04: Stub-ledger validation has no control for unprofiled rows, and eight rows claim video coverage their cited tests do not exercise

**File:** `tests/test_elf_loader_metadata.py:188-207`, `tests/test_elf_loader_metadata.py:216-250`, `tests/fixtures/sh4/elf_stub_literals.json:44-218`
**Issue:** `validate_stub_ledger` rejects an unknown/empty profile, an invalid width/access/address and an unreachable label, but `stub_ledger_controls` has no counted negative control for the profile/width/access/address branches; a regression that dropped the `KNOWN_PROFILES` check would still pass the committed ledger (all its profiles are valid) and all seven controls. Separately, the eight `p4-tra`, `p4-expevt`, `p4-intevt`, `tstr`, `tcor0`, `tcnt0`, `tcr0` and `ipra` rows list `dreamcast-direct-load-video`, but the cited `system_state` and `timer_state` suites never construct a video-profile machine (`grep -c 'DB_VIDEO_PROFILE_ID\|SUITE_VIDEO_PROFILE' tests/test_system_state.c tests/test_timer_state.c` is `0` in both). `test_holly_state.c` does construct video machines and covers some timer/INTEVT paths, but the ledger does not cite it. The video half of those rows therefore rests on shared-code inheritance, not on the cited test.
**Fix:** Add a counted control for an unknown/empty profile (and invalid width/access/address), bump `EXPECTED_STUB_CONTROLS`, and either cite a video-profile test for the video half (e.g. a `holly_state` line for INTEVT/timer registers, plus new video coverage for TRA/EXPEVT) or narrow `profiles` to the tested set and record the inheritance explicitly. No product source change; no freeze impact.

### IN-05: Native host static-assert message still says revision-7

**File:** `tools/macos/SceneHost.m:29`
**Issue:** The assertion above it requires `DB_API_REVISION == 8U`, but the message text says "The native scene canvas expects the revision-7 framebuffer layout". The layout constants are unchanged, so the assertion is correct; the message is stale and will mislead the next reader.
**Fix:** Change the message to "revision-8 framebuffer layout" or "current framebuffer layout". No freeze impact.

### IN-06: Odd caller-supplied `image_max` can produce an output one byte larger than the declared cap

**File:** `loader/dreamblast_elf.c:210-220`, `loader/dreamblast_elf.h:29`
**Issue:** The span check is `span > image_max`, then `length = round_up_even(span)`. If a caller supplies an odd `image_max` and a span equal to it, `length` becomes `image_max + 1`, which exceeds the header's "largest flat image the caller accepts" description. The capacity check (`out_capacity < length`) prevents any overflow, so this is a contract edge rather than a memory-safety defect; the shipped ELF profile uses the even `0x20000`, so it is not reachable through `DBELF_PROFILE_ID`.
**Freeze impact:** `loader/` — a code/header change reopens the freeze.
**Fix:** Either compare the rounded `length` against `image_max`, reject an odd `image_max` as an invalid argument, or document that the caller must accept up to `image_max + 1` bytes.

---

_Reviewed: 2026-12-10T02:57:16Z_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
