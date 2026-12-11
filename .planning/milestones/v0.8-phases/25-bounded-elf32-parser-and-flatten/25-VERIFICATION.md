---
phase: 25-bounded-elf32-parser-and-flatten
verified: 2026-12-10T05:38:13Z
status: passed
score: 15/15 must-haves verified
covered_files: [".planning/phases/25-bounded-elf32-parser-and-flatten/25-01-PLAN.md", ".planning/phases/25-bounded-elf32-parser-and-flatten/25-01-SUMMARY.md", ".planning/phases/25-bounded-elf32-parser-and-flatten/25-02-PLAN.md", ".planning/phases/25-bounded-elf32-parser-and-flatten/25-02-SUMMARY.md", ".planning/phases/25-bounded-elf32-parser-and-flatten/25-03-PLAN.md", ".planning/phases/25-bounded-elf32-parser-and-flatten/25-03-SUMMARY.md", ".planning/phases/25-bounded-elf32-parser-and-flatten/25-04-PLAN.md", ".planning/phases/25-bounded-elf32-parser-and-flatten/25-04-SUMMARY.md", ".planning/phases/25-bounded-elf32-parser-and-flatten/25-LINE-CHECKS.md", "CMakeLists.txt", "docs/compiled-guest.md", "docs/verification.md", "loader/dreamblast_elf.c", "loader/dreamblast_elf.h", "tests/elf_loader_cases.h", "tests/elf_loader_mutant_harness.c", "tests/fixtures/sh4/elf_mutants.json", "tests/required-controls.json", "tests/required-suites.json", "tests/test_elf_loader_metadata.py", "tests/test_elf_loader_state.c", "tests/test_elf_mutation_lane.py", "tests/test_loader_bound.py", "tests/test_measure.py", "tests/test_scene_qualification.py", "tools/verification.py"]
covered_digest: "v4:sha256:8f4f376276a5199a355833f45f8911ffca443d69cbebf3c53f81edb8333f39ff"
behavior_unverified: 0
overrides_applied: 0
re_verification:
  previous_status: passed
  previous_score: 15/15
  gaps_closed: []
  gaps_remaining: []
  regressions: []
gaps: []
---

# Phase 25: Bounded ELF32 Parser and Flatten Verification Report

**Phase Goal:** A caller can pass untrusted ELF32 bytes to a pure, allocation-free loader module and receive either a flattened SH-4 load image or a single stable, attributable refusal that changes nothing, on a separately counted tree with its own line bound.
**Verified:** 2026-12-10T05:38:13Z
**Status:** passed
**Re-verification:** yes — after the phase 27 loader review fixes (WR-02, IN-06, IN-01/IN-02)

## Goal Achievement

### Observable Truths

| # | Truth | Status | Evidence |
|---|-------|--------|----------|
| 1 | A valid ELF32 flattens to one contiguous image with load address, entry, segment count and length, gaps and BSS tails zero-filled | ✓ VERIFIED | `loader/dreamblast_elf.c:211-249` computes `min_start`/`max_end`, rounds the span, memsets `length`, then `memcpy`s each file-backed segment and fills `info`. Live run: `GROUP flat pass checks=23`, `GROUP positives pass checks=111` (10 positive rows incl. `bss-tail`, `far-apart`, `odd-filesz`, `exact-capacity`, `adjacent`, `entry-second`, `garbage-sections`, the Phase 26 `elf_profile` builder row). |
| 2 | The loader is pure: no allocation, no I/O, no mutable global, no machine dependency, explicit little-endian reads with no struct-cast alias | ✓ VERIFIED | The only includes are `dreamblast_elf.h` and `<string.h>`; `reason_names[]` is `static const char *const`; `le16`/`le32` are byte shifts; no `malloc`/I/O/mutable static. Strict compile `cc -std=c17 -Wall -Wextra -Wpedantic -Werror` exits 0. Provenance re-run: `scans=clean`. |
| 3 | Every malformed/out-of-subset input is refused with exactly one stable reason plus a file offset | ✓ VERIFIED | Provenance re-derives `reasons=25 refusal_rows=26` from the header enum and table text; each refusal row asserts status, reason, `dbelf_reason_name()`, `reason_file_offset`, and a 0xA5-canaried output. Live: `GROUP refusals pass checks=169`. |
| 4 | All bounds arithmetic is `uint64_t` difference-form; span checked against `image_max` before zero-fill; no over-read, wrap, or write before full acceptance | ✓ VERIFIED | `dreamblast_elf.c:86-88,115-118,146-150,159-164,166-169,219-227` use difference form; plan is validated before the single `memset`/`memcpy`. Phase 27 WR-02 adds an input-length cap (`elf_length > UINT32_MAX` refused at `:90-93`) before offset arithmetic and computes the phdr record offset in 64 bits (`:127-132`). Phase 27 IN-06 rounds the span in `uint64_t` and caps the rounded length against `image_max` (`:220-227`). Live: `length-cap`/`length-cap-reason`/`length-cap-offset` and `odd-cap-*` assertions pass; mutation lane kills `sum-instead-of-difference`, `write-before-validate`, `memsz-cap-dropped` (14/14). |
| 5 | A refused call leaves the caller's output buffer byte-identical; success is deterministic and host-endian independent | ✓ VERIFIED | Refusal rows and the degenerate/`odd-cap` cases canary `out` with `0xA5` (`ELF_CASE_CANARY`) and assert unchanged; `determinism-status`/`determinism-length`/`determinism-bytes` compare two flattens; `endian-code`/`endian-completion` pin little-endian bytes. `CANARY` also verified on `DBELF_CAPACITY`. |
| 6 | `db_load` re-validates the flattened span; reset replays; media replacement re-flattens; flat path equals ELF path | ✓ VERIFIED | Live: `GROUP load pass checks=40`; tampered span refused with snapshot preserved, `db_reset` replay, second-image replacement, and `snapshot_equal` + `memcmp` RAM equality. |
| 7 | Accepts only ELF32/LE/ET_EXEC/EM_SH/PT_LOAD/P1 SH-4 class; refuses PIC/FDPIC; ignores section headers | ✓ VERIFIED | `machine_class_accepted` refuses `0x100`/`0x8000` and accepts {9,0xc,0x10,0x11,0x12}; `grep -nE 'e_shoff|e_shnum|e_shentsize|e_shstrndx' loader/dreamblast_elf.c` returns rc=1 (no reads); `garbage-sections` positive row loads. |
| 8 | 36-row corpus (26 refusal + 10 positive) plus 3 sweeps, each refusal canaried with exact reason and offset | ✓ VERIFIED | Provenance re-derives `reasons=25 refusal_rows=26 positive_rows=10`; live `GROUP sweep pass checks=1409`; sweep constants are the 52-byte header and 32-byte phdr tables with the refusal/valid truncation split (`ELF_CASE_TRUNCATION_VALID_END`). |
| 9 | Boundary, degenerate and ordering behavior is pinned one step either side | ✓ VERIFIED | Rows `exact-capacity` vs `span-too-large`; `too-small`/`too-large` length boundaries; `adjacent` vs `segment-overlap`; `far-apart` address-ordered span; `odd-filesz` asserts `info.length == 24` for a 23-byte span; NULL/zero-length `DBELF_INVALID_ARGUMENT` with untouched canary. |
| 10 | A 14-mutant named lane kills each mutant in its named group/case, with a passing baseline and eight self-controls | ✓ VERIFIED | Live run: `PASS: elf_mutation_lane baseline=pass killed=14/14 self-controls=8/8`. Fixture has exactly 14 `existing-code` rows (`tests/fixtures/sh4/elf_mutants.json`) whose anchors are exact-once in `loader/dreamblast_elf.c`; the lane compiles only `loader/*.c` + harness with `cc -O1 -Wall -Wextra -Wpedantic`, never the Core or `db_internal.h`. |
| 11 | Provenance derives 25/26/10/14 mechanically and rejects committed binaries and forbidden loader constructs | ✓ VERIFIED | Live: `PASS: elf_loader_provenance reasons=25 refusal_rows=26 positive_rows=10 mutants=14 stub_rows=17 stub_sha=eea6f77af0b6 stub_controls=12 scans=clean`. Phase 26 added the 17-row stub ledger; Phase 27 IN-04 raised its negative controls to 12 (additive; the loader counts are unchanged). |
| 12 | The loader is a separately counted tree with stop 350 / warn 315 and validated stage records | ✓ VERIFIED | `git ls-files -- loader` is exactly two files totalling 333 lines; live `PASS: loader_bound lines=333 stop=350 warn=315 core=3047 core_stop=3500` (prints `WARN` because 333 > 315; still under the stop of 350). `25-LINE-CHECKS.md` p25-final now records `WITHIN loader=333 limit=350 core=3047 core_limit=3500` and passes `--record ... --live`. `p25-gate`/`p25-tracer` retain their phase-time `314/3003` snapshots; see Later-Phase Drift. |
| 13 | Four anti-metric-game controls plus 350/351/empty boundary and live Core side-by-side | ✓ VERIFIED | `test_loader_bound.py` still runs no-overlap, no-smuggling, no-dodge and no-stale-record with `expect_failure`; `check_total(351)` raises, `check_total(350)` passes, `check_measured(0)` raises; Core total read live via `tracked_core_lines()` (3047), never predicted. |
| 14 | Canonical inventory is exact: four loader suites registered, tier ledger and pin, public docs | ✓ VERIFIED (re-verified; later-phase update) | At Phase 25 the inventory was 77 = 56 + 21. Phase 26 added `elf_consumer_contract`, so the canonical inventory is now 78 = 56 + 22. `required-suites.json` = 78/56/22; `ctest` enumerates the four loader suites (#49-#52); `tier_contract` re-run: `portable=56 local_toolchain=22 controls=31/31`; `evidence_contract` re-run: `ledger-controls=16/16 public-controls=4/4`; `docs/verification.md` states 78 suites: 56 portable, 22 local-toolchain; `LEDGER_PINS` holds 636 entries. The loader's own four suites and their registration are unchanged. |
| 15 | Phase adds no Core entry point/profile id/API revision 8 and commits no ELF/flat binary | ✓ VERIFIED (re-verified; later-phase note) | The Phase 25 commit range `git diff 4e4f68d..2acae70 -- src include` is empty, so Phase 25 added no Core change. Phase 26 later made the additive change: `DB_API_REVISION` is now `UINT32_C(8)` and a fifth profile id `DB_ELF_PROFILE_ID` exists; the loader still carries `DBELF_API_REVISION UINT32_C(1)`. No tracked `.elf`/`.bin`/`.o`/`.a`/`.so` and no `\x7fELF` bytes in tracked sources; `tracked_core_lines()` enumerates only `src/` and `include/`. See Later-Phase Drift for the Phase 27 identity-input change. |

**Score:** 15/15 truths verified (0 present-behavior-unverified)

### Later-Phase Drift (informational, not gaps)

Later phases changed shared artifacts after Phase 25 completed. These are recorded honestly so the evidence is not misread as phase-25 work:

| Artifact | Phase 25 value | Current value | Cause |
| -------- | -------------- | ------------- | ----- |
| `DB_API_REVISION` | 7 | 8 | Phase 26 added the ELF profile id |
| Profile ids | 4 | 5 (`DB_ELF_PROFILE_ID` added) | Phase 26 |
| Canonical inventory | 77 = 56 + 21 | 78 = 56 + 22 (`elf_consumer_contract`) | Phase 26 |
| `elf_loader_state` | groups=5 checks=1744 | groups=6 checks=1808 (`elf_profile` group; Phase 27 `length-cap`/`odd-cap` assertions) | Phase 26 + Phase 27 |
| Provenance output | reasons/rows/mutants | adds `stub_rows=17 stub_sha=eea6f77af0b6 stub_controls=12` | Phase 26 stub ledger + Phase 27 IN-04 |
| Loader total | 314 | 333 | Phase 27 WR-02/IN-06 code and header comments |
| p25-final recorded | loader 314 / core 3003 | loader 333 / core 3047 (refreshed, passes `--live`) | Phase 26 Core + Phase 27 loader fixes |
| p25-gate / p25-tracer | loader 314 / core 3003 | unchanged (phase-time snapshots; no longer equal live) | Historical stage records, intentionally not rewritten |
| `LEDGER_PINS` | 631 entries | 636 entries | Phase 26/27 control additions |
| `docs/verification.md` inventory sentence | 77: 56 portable, 21 local | 78: 56 portable, 22 local | Phase 26 |
| `core_source_paths()` / `_db_identity_inputs` / generated `build/core-inputs.txt` | loader absent | loader present | Phase 27 WR-01 exact-artifact identity |

**On the identity-input row:** Phase 25's prohibition kept `loader/` out of the Core identity so the loader could never be presented as a Core saving. Phase 27's WR-01 deliberately added `loader/` to `core_source_paths()` and `_db_identity_inputs` so a one-byte loader edit invalidates the build identity (the exact-artifact property; `tests/test_measure.py` `stale-loader` control). This supersedes the literal phase-25 prohibition but not its goal: the line-count separation is intact — `tracked_core_lines()` still enumerates only `src/` and `include/` (Core 3047), the loader is counted separately (333), and the totals are recorded side by side, never subtracted. No loader line enters the Core total.

**On the loader warning:** the loader is now 333 lines, above the 315 warning and 17 lines below the 350 stop. The bound check prints `WARN` and passes; the public sentence in `docs/compiled-guest.md` states 333 / stop 350 / warning 315 / API revision 1. This is a quality signal for a future trim, not a phase-25 goal failure.

### Required Artifacts

| Artifact | Expected | Status | Details |
| -------- | -------- | ------ | ------- |
| `loader/dreamblast_elf.h` | Public API: `dbelf_flatten`, `dbelf_reason_name`, `DBELF_API_REVISION`, enums, structs | ✓ VERIFIED | 67 lines; declares the full contract; `DBELF_API_REVISION UINT32_C(1)`; now documents the hard-coded `[ram_base, ram_base + 0x4000)` reserved region, the `image_max + 64 KiB` input bound, the even-length cap, and `out`/`elf`/`info` disjointness (Phase 27 IN-01/IN-02). |
| `loader/dreamblast_elf.c` | Pure plan-then-commit parser, 25 reasons, no alloc/I/O/globals | ✓ VERIFIED | 266 lines; complete parser; `static const` name table; only `<string.h>`; Phase 27 WR-02/IN-06 arithmetic fixes present. |
| `CMakeLists.txt` | `dreamblast_elf` target/alias/install, 4 `add_test` | ✓ VERIFIED | `add_library(dreamblast_elf` (`:50`), `EXPORT_NAME elf` (`:54`), `Dreamblast::elf` alias (`:55`), install/export (`:379-381`), and four loader `add_test`s (`:255-262`). |
| `tests/elf_loader_cases.h` | 26 refusal + 10 positive rows, 52/32 sweep tables | ✓ VERIFIED | Row tables + builders present; sweep constants 52×3 and 32×3; `ELF_CASE_REFUSAL_COUNT`/`ELF_CASE_POSITIVE_COUNT` derived. |
| `tests/test_elf_loader_state.c` | Portable `elf_loader_state` suite | ✓ VERIFIED | `PASS: elf_loader_state groups=6 checks=1808` (the sixth `elf_profile` group is a Phase 26 addition; `length-cap`/`odd-cap` are Phase 27 regressions). |
| `tests/elf_loader_mutant_harness.c` | Loader-only harness with `FAIL group=` reporting | ✓ VERIFIED | 240 lines; public-API-only; used by the lane. |
| `tests/fixtures/sh4/elf_mutants.json` | 14 existing-code mutant rows | ✓ VERIFIED | schema 1; 14 rows; exact-once anchors; `memsz-cap-dropped` anchor updated to the Phase 27 guard line. |
| `tests/test_elf_mutation_lane.py` | Loader-only `cc -O1` lane, 14 kills, 8 controls | ✓ VERIFIED | `PASS: elf_mutation_lane baseline=pass killed=14/14 self-controls=8/8`. |
| `tests/test_elf_loader_metadata.py` | Provenance suite, derived counts + scans | ✓ VERIFIED | `PASS: elf_loader_provenance ... scans=clean`; 17-row stub ledger with 12 negative controls (Phase 26/27 additive). |
| `tests/test_loader_bound.py` | Loader bound 350/315 + 4 controls + `--record/--live` | ✓ VERIFIED | Default run passes (`lines=333`); p25-final `--live` passes; ELF-docs phrase controls (Phase 26 additive) pass. |
| `docs/compiled-guest.md` | Corrected ELF sentence + public loader bound sentence | ✓ VERIFIED | States 333 lines / stop 350 / warning 315 / revision 1 and the `[0x8C000000, 0x8C004000)` region; Phase 26 ELF boot-profile subsection present. |
| Inventory edits | `required-suites.json`, `test_scene_qualification.py`, `required-controls.json`, `tools/verification.py`, `docs/verification.md` | ✓ VERIFIED | 78/56/22 and the 636-entry ledger pin are consistent. |
| `25-LINE-CHECKS.md` | Three stage records | ✓ VERIFIED | p25-gate/p25-tracer = loader 314 / core 3003 (phase-time); p25-final = loader 333 / core 3047 (refreshed, live-valid). |

### Key Link Verification

| From | To | Via | Status | Details |
| ---- | -- | --- | ------ | ------- |
| `tests/test_elf_loader_state.c` | `loader/dreamblast_elf.h` | include + `dbelf_flatten`/`dbelf_reason_name` | ✓ WIRED | Calls compile and pass. |
| `tests/test_elf_loader_state.c` | `src/dreamblast.c` | `db_create`/`db_load`/`db_run`/`db_reset` | ✓ WIRED | `load` group exercises the Core path (`checks=40`). |
| `loader/dreamblast_elf.c` | `loader/dreamblast_elf.h` | implements `dbelf_flatten` return/status | ✓ WIRED | One definition, verified by the no-smuggling control. |
| `tests/test_loader_bound.py` | `tools/linux_portable.py` | read-only `tracked_core_lines()` | ✓ WIRED | Core total 3047 read live; enumerates only `src/`/`include/`. |
| `tests/test_loader_bound.py` | `docs/compiled-guest.md` | no-dodge sentence read | ✓ WIRED | Exactly one matching public sentence checked against live 333. |
| `tools/verification.py` | `tests/required-controls.json` | `LEDGER_PINS` tuple | ✓ WIRED | 636 entries; `evidence_contract` passes. |
| `tests/test_elf_mutation_lane.py` | harness + `elf_mutants.json` | scratch `cc -O1` compile, table read | ✓ WIRED | 14/14 killed, 8/8 self-controls. |

### Data-Flow Trace (Level 4)

| Artifact | Data Variable | Source | Produces Real Data | Status |
| -------- | ------------- | ------ | ------------------ | ------ |
| `dbelf_flatten` `out` image | flattened bytes / `dbelf_image` fields | parsed `elf` header + `memcpy` from `elf + seg->offset` | Yes — real input bytes, validated then copied | ✓ FLOWING |
| `info.load_address/entry/segments/length/flags` | derived values | `min_start`/`entry`/`plan.segments`/rounded `span`/`e_flags` | Yes | ✓ FLOWING |
| `db_load` machine | flat span | caller `flat` from `dbelf_flatten` | Yes — load group runs payload to program-return | ✓ FLOWING |

### Behavioral Spot-Checks

| Behavior | Command | Result | Status |
| -------- | ------- | ------ | ------ |
| Four loader suites pass via CTest | `ctest --test-dir build -R '^(elf_loader_state\|elf_loader_provenance\|elf_loader_bound\|elf_mutation_lane)$'` | 4/4 passed, 100% | ✓ PASS |
| State corpus (rows + sweeps + Phase 27 regressions) | `./build/db-elf-loader-state` | `PASS: elf_loader_state groups=6 checks=1808` | ✓ PASS |
| Provenance derivation + scans | `python3 -I tests/test_elf_loader_metadata.py --group provenance` | `reasons=25 refusal_rows=26 positive_rows=10 mutants=14 stub_rows=17 stub_sha=eea6f77af0b6 stub_controls=12 scans=clean` | ✓ PASS |
| Loader line bound | `python3 -I tests/test_loader_bound.py` | `WARN: loader total 333 exceeds the warning of 315` / `PASS: loader_bound lines=333 stop=350 warn=315 core=3047 core_stop=3500` | ✓ PASS (warning) |
| p25-final live re-check | `python3 -I tests/test_loader_bound.py --record … --stage p25-final --live` | `PASS: ... loader=333 limit=350 core=3047 core_limit=3500 verdict=WITHIN` | ✓ PASS |
| Mutation lane | `python3 -I tests/test_elf_mutation_lane.py --cc cc --loader loader` | `killed=14/14 self-controls=8/8` | ✓ PASS |
| Canonical tier contract | `python3 -I tests/test_tier_contract.py` | `portable=56 local_toolchain=22 controls=31/31` | ✓ PASS |
| Evidence contract + ledger pin | `python3 -I tests/test_evidence_contract.py` | `ledger-controls=16/16 public-controls=4/4` | ✓ PASS |
| Strict loader compile | `cc -std=c17 -Wall -Wextra -Wpedantic -Werror -Iloader -c loader/dreamblast_elf.c` | exit 0, no diagnostics | ✓ PASS |

### Probe Execution

| Probe | Command | Result | Status |
| ----- | ------- | ------ | ------ |
| (none declared) | — | Phase 25 declares no `scripts/*/tests/probe-*.sh`; behavior is covered by the CTest suites above | N/A |

### Requirements Coverage

| Requirement | Source Plan | Description | Status | Evidence |
| ----------- | ---------- | ----------- | ------ | -------- |
| ELF-01 | 25-01, 25-02 | Untrusted ELF32 → one contiguous flat image with no allocation/I/O/global state | ✓ SATISFIED | Truths 1–2; flat/positive groups; provenance purity scan |
| ELF-02 | 25-02 | Accept only ELF32/LE/ET_EXEC/EM_SH/PT_LOAD/P1 class; refuse PIC/FDPIC; ignore section headers | ✓ SATISFIED | Truth 7; flags/type/machine rows + `garbage-sections` positive |
| ELF-03 | 25-02 | Every refusal attributable to one reason + file offset | ✓ SATISFIED | Truth 3; 26 rows assert reason/name/offset |
| ELF-04 | 25-01, 25-02, 25-04 | All bounds `uint64_t` difference-form; span before zero-fill; no over-read/wrap/write-before-accept | ✓ SATISFIED | Truth 4; arithmetic/`write-before-validate` mutants killed; Phase 27 `length-cap`/`odd-cap` regressions |
| ELF-05 | 25-01, 25-02 | Refusal leaves output/machine byte-identical; success deterministic; host-endian independent | ✓ SATISFIED | Truth 5; canaries + determinism + endian checks |
| ELF-06 | 25-01, 25-02 | `db_load` single mutation site, re-validates; media replacement; reset replay | ✓ SATISFIED | Truth 6; load group rows |
| ELF-07 | 25-03 | Separately counted loader tree, stop 350/warn 315, four controls, no stale record | ✓ SATISFIED | Truths 12–13; bound suite; p25-final live-valid |
| VER-05 | 25-02 | Deterministic corpus: one refusal row per reason + edge rows, positive rows, three sweeps | ✓ SATISFIED | Truths 8–9; derived 26/10 + 52/32 + truncation split |
| VER-06 | 25-04 | ~14 named loader mutants compiled against `loader/*.c`, each dies to its named reason | ✓ SATISFIED | Truth 10; 14/14 kills, 8/8 self-controls |

All 9 requirement IDs mapped to Phase 25 in REQUIREMENTS.md are claimed by plans and verified. No orphaned requirements.

### Anti-Patterns Found

| File | Line | Pattern | Severity | Impact |
| ---- | ---- | ------- | -------- | ------ |
| (none) | — | No `TBD`/`FIXME`/`XXX`/`PLACEHOLDER` in any phase-modified product file; no stub return, no committed binary | — | None |
| `loader/dreamblast_elf.c`, `loader/dreamblast_elf.h` | — | Loader total 333 exceeds the 315 warning (17 lines below the 350 stop) | ℹ️ Info | Bound still holds; the check prints `WARN` and passes. Quality signal for a future trim, not a phase-25 gap. |
| `25-LINE-CHECKS.md` | p25-gate, p25-tracer | Recorded `314/3003` no longer equals live `333/3047` | ℹ️ Info | Historical stage snapshots; p25-final is the refreshed, live-valid closing record. |

### Human Verification Required

None. The Phase 25 validation strategy records "Manual-Only Verifications: None — all phase behaviors have automated verification." The Phase 27 review-fix flagged WR-02 and IN-06 as "requires human verification (bounds/logic change)"; both are discharged by passing behavioral regressions: `length-cap`/`length-cap-reason`/`length-cap-offset` (input cap before offset arithmetic) and `odd-cap-status`/`odd-cap-reason`/`odd-cap-offset`/`odd-cap-canary` (odd `image_max` cannot admit `image_max + 1`), plus the mutation lane's `memsz-cap-dropped` kill. IN-01/IN-02 are documentation-only header comments and were read directly.

### Decision Coverage

Skipped — the gate reports `no trackable decisions` for this phase's CONTEXT.md (the decisions are prose implementation decisions, not trackable IDs). Non-blocking by design.

### Gaps Summary

No gaps. The phase goal is still achieved in the current tree after the Phase 27 loader review fixes:

- The pure `loader/dreamblast_elf.{h,c}` module (266 + 67 = 333 lines) flattens untrusted ELF32 bytes into a contiguous image or one stable, canaried refusal, with `uint64_t` difference-form bounds, explicit LE reads, plan-then-commit, and no allocation/I/O/mutable globals. The Phase 27 WR-02 cap/64-bit-offset fix and IN-06 even-length cap are present and behaviorally exercised.
- The deterministic corpus (26 refusal + 10 positive rows, three sweeps) and the loader-only 14-mutant lane (14/14 killed, 8/8 self-controls) prove the refusal arithmetic and acceptance shapes.
- The loader is counted separately at 333 lines against stop 350 / warn 315, with live Core 3047 recorded side by side, four anti-metric-game controls, and p25-final refreshed and live-valid.
- The canonical inventory has moved to 78 = 56 + 22 and `DB_API_REVISION` to 8, both from Phase 26's additive work; the loader's own four suites and its revision-1 API are unchanged. Phase 25 itself added no Core change (its commit range touches no `src/`/`include/` file).

Two informational drifts are recorded, not gaps: the loader is above its warning (333 > 315, under the 350 stop), and Phase 27 WR-01 moved `loader/` into the build-identity inputs while leaving the line-count separation intact.

---

_Verified: 2026-12-10T05:38:13Z_
_Verifier: Claude (gsd-verifier)_
