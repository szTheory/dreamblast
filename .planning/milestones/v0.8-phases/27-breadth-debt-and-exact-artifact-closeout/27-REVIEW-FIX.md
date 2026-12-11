---
phase: 27-breadth-debt-and-exact-artifact-closeout
fixed_at: 2026-12-10T03:19:48Z
review_path: .planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-REVIEW.md
iteration: 1
findings_in_scope: 10
fixed: 10
skipped: 0
status: all_fixed
---

# Phase 27: Code Review Fix Report

**Fixed at:** 2026-12-10T03:19:48Z
**Source review:** `.planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-REVIEW.md`
**Iteration:** 1
**Final fix head:** `79b06ce` (base before the fix pass: `8f84d98`, the committed review report)

**Summary:**
- Findings in scope: 10 (4 warnings, 6 info)
- Fixed: 10
- Skipped: 0

All ten findings were fixed. Two loader findings (`WR-02`, `IN-06`) are arithmetic/logic
changes and are marked **fixed: requires human verification** below; the rest are mechanical or
text corrections. Fixes that touch `src`, `include` or `loader` reopened the freeze; `27-FREEZE.md`
was refreshed at `925c906` and the new FINAL REF is left to plan 27-05.

## Fixed Issues

### WR-01: Loader source is outside the evidence source identity and the installed package identity

**Files modified:** `tools/verification.py`, `tools/measure.py`, `CMakeLists.txt`, `tests/test_measure.py`, `tests/test_compiled_qualification.py`, `tests/test_harness.py`
**Commits:** `3fd079b`, `79b06ce`
**Applied fix:** Added `loader` to `verification_source_paths` and to the derived `core_source_paths`
set, so `source_files_manifest()` and `verification_source_hashes()` now hash
`loader/dreamblast_elf.c` and `.h`. Added `elf_archive` to `measure.artifact_hashes` and to the
`targets-*.json` evidence, so the loader archive is part of the check evidence and is compared by
the evidence validators. Added the two loader sources to the CMake `_db_identity_inputs`, so
`Dreamblast_BUILD_ID` (and the installed package identity) changes with a loader edit. Updated the
`measurement_contract` and `compiled_qualification_contract` fixtures to carry the new
`elf_archive` key, and added `test_measure.py` controls: a synthetic `stale-loader` source edit is
refused, and the Core/loader per-source identity loop now includes `loader/` (`CONTROL
stale-loader refused`, `CONTROL core-identity-per-source-change detected`). A follow-up commit
`79b06ce` added `elf_archive` to the `harness_contract` targets fixture, which the first canonical
run exposed.

**Proof of the exact-artifact property:** `tests/test_measure.py` now fails a passing check when a
loader byte changes (`CONTROL stale-loader refused`) and the real per-source identity loop proves a
one-byte edit to `loader/dreamblast_elf.c` changes the build identity. The canonical check reruns
both clean.

### WR-02: Program-header record offset is computed in 32 bits and can truncate

**Files modified:** `loader/dreamblast_elf.c`, `tests/test_elf_loader_state.c`
**Commit:** `6c2c934`
**Applied fix:** Refused any input longer than `UINT32_MAX` before any offset arithmetic
(`DBELF_TOO_LARGE`, offset capped at `UINT32_MAX`), so `reason_file_offset` and the record offset
stay representable. The program-header record offset is now computed in `uint64_t`
(`record_wide`) and every field read uses a `size_t` byte offset, so the offset cannot wrap. Added
a direct regression assertion (`length-cap`, `length-cap-reason`, `length-cap-offset`) guarded by
`#if SIZE_MAX > UINT32_MAX`.
**Status:** fixed: requires human verification (bounds/logic change).

### WR-03: Public prose still states the current API revision as 7

**Files modified:** `docs/verification.md`, `README.md`, `docs/compiled-guest.md`
**Commit:** `db94e9b`
**Applied fix:** `docs/verification.md:195` now states the current revision is 8 and describes
revision 7 in the past tense; `README.md:106`, `README.md:495` and `docs/compiled-guest.md:443`
now say revision 8. `docs/verification.md:1112` already said revision 8; the contradiction is
gone. The `evidence_contract` public group passes with no forbidden text.

### WR-04: Release workflow's `gh release create` is not idempotent

**Files modified:** `.github/workflows/release.yml`, `docs/verification.md`
**Commit:** `0071cf2`
**Applied fix:** The release step is now create-or-upload: if `gh release view "$GITHUB_REF_NAME"`
succeeds it runs `gh release upload ... --clobber`, otherwise `gh release create` makes the release.
A re-run after a partial failure converges. The shape is recorded in `docs/verification.md`. The
workflow was not run; the YAML step was re-read and its block structure confirmed.

### IN-01: Installed loader header does not document the reserved region or the input-length bound

**Files modified:** `loader/dreamblast_elf.h`, `docs/compiled-guest.md`
**Commit:** `9918bb9` (with IN-02)
**Applied fix:** The `dbelf_limits` comment now documents the hard-coded reserved region
`[ram_base, ram_base + 0x4000)`, the `image_max + 64 KiB` (`DBELF_LENGTH_SLACK`) input bound, and
that `image_max` caps the span rounded up to an even length. `docs/compiled-guest.md` states the
live loader total (333 lines) against stop 350 / warning 315 and loader API revision 1.

### IN-02: Loader header does not state that `out` must be disjoint from `elf`

**Files modified:** `loader/dreamblast_elf.h`
**Commit:** `9918bb9` (with IN-01)
**Applied fix:** The `dbelf_flatten` comment now states that `out`, `elf` and `info` must be
disjoint spans because the loader zero-fills `out` before copying from `elf`.

### IN-03: Public-file scan omits the new `loader/` tree

**Files modified:** `tests/test_evidence_contract.py`
**Commit:** `fda2384`
**Applied fix:** Added `loader` to `PUBLIC_ROOTS`, so the installed loader header and source are
scanned for forbidden identifiers and paths. The public group passes (`PUBLIC-FILES scanned=211`,
`public-controls=4/4`); no new counted control was added, so the control ledger and its pin are
unchanged.

### IN-04: Stub-ledger validation has no control for unprofiled rows, and eight rows claim video coverage their cited tests do not exercise

**Files modified:** `tests/fixtures/sh4/elf_stub_literals.json`, `tests/test_elf_loader_metadata.py`
**Commit:** `4d840d3`
**Applied fix:** Verified against the suite sources that `system_state` and `timer_state` construct
only `DB_SCENE_PROFILE_ID` machines, so the eight rows (`p4-tra`, `p4-expevt`, `p4-intevt`, `tstr`,
`tcor0`, `tcnt0`, `tcr0`, `ipra`) now list only `dreamcast-direct-load-scene` — the profile their
cited test actually exercises. `holly_state` genuinely covers the video profile for the timer/INTEVT/
IPRA paths, but its data labels are not exact-once, and a single `test` field cannot back two
profiles; narrowing the list is the non-fabricating fix. Added five counted negative controls
(unknown profile, empty profiles, invalid width, invalid access, invalid address) and raised
`EXPECTED_STUB_CONTROLS` to 12. The row count stays 17; the ledger digest is updated to
`eea6f77a…`.

### IN-05: Native host static-assert message still says revision-7

**Files modified:** `tools/macos/SceneHost.m`
**Commit:** `eb1d9dc`
**Applied fix:** The assert message now says "revision-8 framebuffer layout"; the assert itself was
already `DB_API_REVISION == 8U`.

### IN-06: Odd caller-supplied `image_max` can produce an output one byte larger than the declared cap

**Files modified:** `loader/dreamblast_elf.c`, `tests/test_elf_loader_state.c`, `tests/fixtures/sh4/elf_mutants.json`
**Commit:** `d33aaee`
**Applied fix:** The span is rounded up to an even length in `uint64_t` and compared against
`image_max` before the capacity check, so an accepted `length` never exceeds `image_max`, including
when `image_max` is odd. Added a direct regression assertion (`odd-cap-*`) using the odd-23 span
with `image_max = 23`, and updated the `memsz-cap-dropped` mutant anchor to the new guard line.
The mutation lane still kills 14/14.
**Status:** fixed: requires human verification (boundary/logic change).

## Verification

Verification ran in the **main checkout** (`workflow.use_worktrees=false`), against the tree at
`79b06ce`; the numbers are reproducible from that commit.

- Canonical check `sh scripts/check.sh` (serial, background): **PASS**. Portable tier 56/56,
  local-toolchain tier 22/22, `PASS: fresh executed evidence validated`.
- Focused loader suites inside the canonical run: `elf_loader_state` (6 groups, 1808 checks),
  `elf_loader_provenance` (stub_rows=17, stub_controls=12), `elf_loader_bound`
  (lines=333, core=3047), `elf_mutation_lane` (14/14 killed, 8/8 controls), and
  `elf_consumer_contract` (full tier) all passed.
- Contract suites inside the canonical run: `evidence_contract`, `tier_contract`,
  `measurement_contract`, `compiled_qualification_contract`, `harness_contract` all passed.
- Loader compiles clean under `-std=c17 -Wall -Wextra -Wpedantic -Werror`.

## Scoped re-review

This section judges only the fix commits above against the findings they claim to address. It reads
each fix diff, not the whole product diff.

- **WR-01 (`3fd079b`, `79b06ce`):** the diff adds `loader` to `verification_source_paths`, adds a
  `loader`-derived component to `core_source_paths`, adds `elf_archive` to `artifact_hashes` and the
  CMake `targets-*.json`/`_db_identity_inputs`, and updates the three test fixtures. `test_measure.py`
  proves a loader edit invalidates the check (`stale-loader`) and a per-source identity change
  (`core-identity-per-source-change`). Addresses the finding. No `src`/`include`/`loader` source was
  changed by this fix, so the freeze is unaffected by it.
- **WR-02 (`6c2c934`):** the diff refuses `elf_length > UINT32_MAX` before parsing and computes the
  record offset in 64 bits. The regression assertion is present and passes. Addresses the truncation
  path; the logic change is flagged for human verification.
- **WR-03 (`db94e9b`):** four present-tense revision-7 claims become revision-8/past-tense. No new
  defect; the public scan passes.
- **WR-04 (`0071cf2`):** the release step is create-or-upload and the docs record it. No workflow was
  run, as scoped.
- **IN-01/IN-02 (`9918bb9`):** header comments only (reserved region, input bound, disjointness),
  plus the live loader-total sentence. Line count stays within 350/315 (333).
- **IN-03 (`fda2384`):** one tuple element (`loader`) added to `PUBLIC_ROOTS`; the scan passes.
- **IN-04 (`4d840d3`):** the eight rows' `profiles` are narrowed to the cited scene test; five
  counted controls are added; the digest is refreshed and the row count stays 17. No coverage was
  fabricated.
- **IN-05 (`eb1d9dc`):** assert-message text only.
- **IN-06 (`d33aaee`):** the rounded span is capped against `image_max`; the odd-`image_max`
  assertion and the updated mutant anchor are present; the mutation lane is 14/14. The boundary
  logic change is flagged for human verification.

**Freeze check:** the fix commits that touch `loader/` are `6c2c934`, `d33aaee` and `9918bb9`. No
fix touched `src` or `include`. `27-FREEZE.md` was refreshed at `925c906` with the new loader freeze
commit (`9918bb9`), the live totals (Core 3047, loader 333), the API revisions, and the refreshed
per-file SHA-256 values, and it records that the new FINAL REF is left to plan 27-05.

**Suites:** the suites named above were rerun in the canonical check and pass.

---

_Fixed: 2026-12-10T03:19:48Z_
_Fixer: Claude (gsd-code-fixer)_
_Iteration: 1_
