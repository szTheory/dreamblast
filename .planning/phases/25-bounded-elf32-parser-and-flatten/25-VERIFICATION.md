---
phase: 25-bounded-elf32-parser-and-flatten
verified: 2026-12-09T19:45:45Z
status: passed
score: 15/15 must-haves verified
covered_files: ["CMakeLists.txt", "docs/compiled-guest.md", "docs/verification.md", "loader/dreamblast_elf.c", "loader/dreamblast_elf.h", "tests/elf_loader_cases.h", "tests/elf_loader_mutant_harness.c", "tests/fixtures/sh4/elf_mutants.json", "tests/required-controls.json", "tests/required-suites.json", "tests/test_elf_loader_metadata.py", "tests/test_elf_loader_state.c", "tests/test_elf_mutation_lane.py", "tests/test_loader_bound.py", "tests/test_measure.py", "tests/test_scene_qualification.py", "tools/verification.py"]
covered_digest: "v4:sha256:f0d87ca58db2b15cc04e485d059a4957b9412d8ddca74963220f914e3e13e236"
behavior_unverified: 0
overrides_applied: 0
gaps: []
---

# Phase 25: Bounded ELF32 Parser and Flatten Verification Report

**Phase Goal:** A caller can pass untrusted ELF32 bytes to a pure, allocation-free loader module and receive either a flattened SH-4 load image or a single stable, attributable refusal that changes nothing, on a separately counted tree with its own line bound.
**Verified:** 2026-12-09T19:45:45Z
**Status:** passed
**Re-verification:** No — initial verification

## Goal Achievement

### Observable Truths

| # | Truth | Status | Evidence |
|---|-------|--------|----------|
| 1 | A valid ELF32 flattens to one contiguous image with load address, entry, segment count and length, gaps and BSS tails zero-filled | ✓ VERIFIED | `loader/dreamblast_elf.c:201-236` computes `min_start`/`max_end`, memsets `length`, then `memcpy`s each file-backed segment. `elf_loader_state` `flat`/`positives`/`load` groups pass (10 positive rows incl. `bss-tail`, `far-apart`, `odd-filesz`). |
| 2 | The loader is pure: no allocation, no I/O, no mutable global, no machine dependency, explicit little-endian reads with no struct-cast alias | ✓ VERIFIED | Only `<string.h>`; `static const reason_names[]`; `le16`/`le32` byte shifts. Provenance scan passed (`scans=clean`) against forbidden calls, mutable globals, `Elf32_*` casts and packed structs. |
| 3 | Every malformed/out-of-subset input is refused with exactly one stable reason plus a file offset | ✓ VERIFIED | 25-member `dbelf_reason` enum; 26 refusal rows each assert status, reason, `dbelf_reason_name()`, `reason_file_offset`, and a 0xA5-canaried output; provenance derives 25 reasons / 26 refusal rows. |
| 4 | All bounds arithmetic is `uint64_t` difference-form; span checked against `image_max` before zero-fill; no over-read, wrap, or write before full acceptance | ✓ VERIFIED | `dreamblast_elf.c:86-88,110-113,138-140,151-159,209-222` use difference form; plan is validated before the single `memset`/`memcpy`; 14-mutant lane kills `sum-instead-of-difference` and `write-before-validate`. |
| 5 | A refused call leaves the caller's output buffer byte-identical; success is deterministic and host-endian independent | ✓ VERIFIED | Refusal rows canary `out` with `0xA5` and assert unchanged; `positives` determinism (two flattens equal) and endian checks pass; `CANARY` also verified on `DBELF_CAPACITY`. |
| 6 | `db_load` re-validates the flattened span; reset replays; media replacement re-flattens; flat path equals ELF path | ✓ VERIFIED | `load` group: tampered span refused by `db_load` with snapshot preserved, `db_reset` replay, second-image replacement, and `snapshot_equal` + `memcmp` RAM equality between flat/ELF paths. |
| 7 | Accepts only ELF32/LE/ET_EXEC/EM_SH/PT_LOAD/P1 SH-4 class; refuses PIC/FDPIC; ignores section headers | ✓ VERIFIED | `machine_class_accepted` refuses 0x100/0x8000 and accepts {9,0xc,0x10,0x11,0x12}; no `e_shoff`/`e_shnum`/`e_shentsize`/`e_shstrndx` read (`grep` rc=1); `garbage-sections` positive row loads. |
| 8 | 36-row corpus (26 refusal + 10 positive) plus 3 sweeps, each refusal canaried with exact reason and offset | ✓ VERIFIED | Provenance suite derives `reasons=25 refusal_rows=26 positive_rows=10`; sweep tables are 52×3=156 header bytes and 32×3=96 phdr bytes with a 151-prefix refusal / 48-prefix valid truncation split. |
| 9 | Boundary, degenerate and ordering behavior is pinned one step either side | ✓ VERIFIED | `exact-capacity` positive vs `span-too-large` refusal; `too-small`/`too-large` length boundaries; `adjacent` positive vs `segment-overlap`; `far-apart` address-ordered span; NULL/zero-length `DBELF_INVALID_ARGUMENT` with untouched canary. |
| 10 | A 14-mutant named lane kills each mutant in its named group/case, with a passing baseline and eight self-controls | ✓ VERIFIED | Live run: `PASS: elf_mutation_lane baseline=pass killed=14/14 self-controls=8/8`; mutant fixture has exactly 14 `existing-code` rows whose anchors are exact-once in `loader/dreamblast_elf.c`. |
| 11 | Provenance derives 25/26/10/14 mechanically and rejects committed binaries and forbidden loader constructs | ✓ VERIFIED | `tests/test_elf_loader_metadata.py` parses the header enum and table bodies (no hand-pinned names/rows); scans tracked files for ELF magic and loader source for allocation/I/O/globals/struct-casts; run prints `derived: reasons=25 refusal_rows=26 positive_rows=10 mutants=14`. |
| 12 | The loader is a separately counted tree with stop 350 / warn 315 and three validated stage records | ✓ VERIFIED | `git ls-files -- loader` is exactly two files totalling 314 lines; `PASS: loader_bound lines=314 stop=350 warn=315 core=3003 core_stop=3500`; `25-LINE-CHECKS.md` p25-gate/tracer/final all record 314/350; p25-final validates `--live`. |
| 13 | Four anti-metric-game controls plus 350/351/empty boundary and live Core side-by-side | ✓ VERIFIED | `test_loader_bound.py` runs no-overlap, no-smuggling, no-dodge, no-stale-record with `expect_failure`; `check_total(351)` raises, `check_total(350)` passes, `check_measured(0)` raises; Core total read live via `tracked_core_lines()`, never predicted. |
| 14 | Canonical inventory is exact: 56 portable + 21 local = 77, four suites registered, tier ledger line and pin, public docs | ✓ VERIFIED | `required-suites.json` = 77/56/21; ctest enumerates 56 with `elf_loader_state/provenance/bound/mutation_lane`; `tier_contract` passes `portable=56 local_toolchain=21 controls=31/31`; `LEDGER_PINS` last digest `3d8289c4…e4e74`/631 matches `required-controls.json`; `docs/verification.md` states 77/56/21; `evidence_contract` passes. |
| 15 | Phase adds no Core entry point/profile id/API revision 8 and commits no ELF/flat binary | ✓ VERIFIED | `DB_API_REVISION` still `UINT32_C(7)`; `git diff 4e4f68d..HEAD -- src include` is empty; 4 profile ids unchanged; no tracked `.elf`/`.bin` and no committed `\x7fELF` bytes; provenance binary scan clean; loader absent from `_db_identity_inputs`/`core-inputs.txt`/`tracked_core_lines()`. |

**Score:** 15/15 truths verified (0 present-behavior-unverified)

### Required Artifacts

| Artifact | Expected | Status | Details |
| -------- | -------- | ------ | ------- |
| `loader/dreamblast_elf.h` | Public API: `dbelf_flatten`, `dbelf_reason_name`, `DBELF_API_REVISION`, enums, structs | ✓ VERIFIED | 61 lines; declares the full contract; `DBELF_API_REVISION UINT32_C(1)`. |
| `loader/dreamblast_elf.c` | Pure plan-then-commit parser, 25 reasons, no alloc/I/O/globals | ✓ VERIFIED | 253 lines; complete parser; `static const` name table; only `<string.h>`. |
| `CMakeLists.txt` | `dreamblast_elf` target/alias/install, 4 `add_test` | ✓ VERIFIED | `add_library(dreamblast_elf`, `EXPORT_NAME elf`, `Dreamblast::elf`, install/export, and four loader `add_test`s. |
| `tests/elf_loader_cases.h` | 26 refusal + 10 positive rows, 156/96 sweep tables | ✓ VERIFIED | Row tables + builders present; sweep constants 52×3 and 32×3. |
| `tests/test_elf_loader_state.c` | Portable `elf_loader_state` suite, 5 groups | ✓ VERIFIED | `PASS: elf_loader_state groups=5 checks=1744`. |
| `tests/elf_loader_mutant_harness.c` | Loader-only harness with `FAIL group=` reporting | ✓ VERIFIED | Public-API-only; used by the lane. |
| `tests/fixtures/sh4/elf_mutants.json` | 14 existing-code mutant rows | ✓ VERIFIED | schema 1; 14 rows; exact-once anchors. |
| `tests/test_elf_mutation_lane.py` | Loader-only `cc -O1` lane, 14 kills, 8 controls | ✓ VERIFIED | `PASS: elf_mutation_lane baseline=pass killed=14/14 self-controls=8/8`. |
| `tests/test_elf_loader_metadata.py` | Provenance suite, derived counts + scans | ✓ VERIFIED | `PASS: elf_loader_provenance ... scans=clean`. |
| `tests/test_loader_bound.py` | Loader bound 350/315 + 4 controls + `--record/--live` | ✓ VERIFIED | Default run and p25-final `--live` both pass. |
| `docs/compiled-guest.md` | Corrected ELF sentence + public loader bound sentence | ✓ VERIFIED | Stale "never passed to a general guest ELF loader" gone; loader holds 314 / stop 350 / warn 315 / revision 1. |
| Inventory edits | `required-suites.json`, `test_scene_qualification.py`, `required-controls.json`, `tools/verification.py`, `docs/verification.md` | ✓ VERIFIED | 56/77/21 and ledger pin all consistent. |
| `25-LINE-CHECKS.md` | Three stage records | ✓ VERIFIED | p25-gate/p25-tracer/p25-final = loader 314 / core 3003. |

### Key Link Verification

| From | To | Via | Status | Details |
| ---- | -- | --- | ------ | ------- |
| `tests/test_elf_loader_state.c` | `loader/dreamblast_elf.h` | include + `dbelf_flatten`/`dbelf_reason_name` | ✓ WIRED | Calls compile and pass. |
| `tests/test_elf_loader_state.c` | `src/dreamblast.c` | `db_create`/`db_load`/`db_run`/`db_reset` | ✓ WIRED | `load` group exercises the Core path. |
| `loader/dreamblast_elf.c` | `loader/dreamblast_elf.h` | implements `dbelf_flatten` return/status | ✓ WIRED | One definition, verified by no-smuggling control. |
| `tests/test_loader_bound.py` | `tools/linux_portable.py` | read-only `tracked_core_lines()` | ✓ WIRED | Core total 3003 read live. |
| `tests/test_loader_bound.py` | `docs/compiled-guest.md` | no-dodge sentence read | ✓ WIRED | Exactly one matching public sentence checked against live total. |
| `tools/verification.py` | `tests/required-controls.json` | `LEDGER_PINS` tuple | ✓ WIRED | SHA `3d8289c4…e4e74`, 631 entries; `evidence_contract` passes. |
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
| State corpus (rows + sweeps) | `./build/db-elf-loader-state` | `PASS: elf_loader_state groups=5 checks=1744` | ✓ PASS |
| Provenance derivation + scans | `python3 -I tests/test_elf_loader_metadata.py --group provenance` | `reasons=25 refusal_rows=26 positive_rows=10 mutants=14 scans=clean` | ✓ PASS |
| Loader line bound | `python3 -I tests/test_loader_bound.py` | `lines=314 stop=350 warn=315 core=3003 core_stop=3500` | ✓ PASS |
| p25-final live record | `python3 -I tests/test_loader_bound.py --record … --stage p25-final --live` | `verdict=WITHIN`, exit 0 | ✓ PASS |
| Mutation lane | `python3 -I tests/test_elf_mutation_lane.py --cc cc --loader loader` | `killed=14/14 self-controls=8/8` | ✓ PASS |
| Canonical tier contract | `python3 -I tests/test_tier_contract.py` | `portable=56 local_toolchain=21 controls=31/31` | ✓ PASS |
| Evidence contract + ledger pin | `python3 -I tests/test_evidence_contract.py` | `ledger-controls=16/16 public-controls=4/4` | ✓ PASS |

### Probe Execution

| Probe | Command | Result | Status |
| ----- | ------- | ------ | ------ |
| (none declared) | — | Phase 25 declares no `scripts/*/tests/probe-*.sh`; behavior is covered by the CTest suites above | N/A |

### Requirements Coverage

| Requirement | Source Plan | Description | Status | Evidence |
| ----------- | ----------- | ----------- | ------ | -------- |
| ELF-01 | 25-01, 25-02 | Untrusted ELF32 → one contiguous flat image with no allocation/I/O/global state | ✓ SATISFIED | Truths 1–2; flat/positive groups; provenance purity scan |
| ELF-02 | 25-02 | Accept only ELF32/LE/ET_EXEC/EM_SH/PT_LOAD/P1 class; refuse PIC/FDPIC; ignore section headers | ✓ SATISFIED | Truth 7; flags/type/machine rows + `garbage-sections` positive |
| ELF-03 | 25-02 | Every refusal attributable to one reason + file offset | ✓ SATISFIED | Truth 3; 26 rows assert reason/name/offset |
| ELF-04 | 25-01, 25-02, 25-04 | All bounds `uint64_t` difference-form; span before zero-fill; no over-read/wrap/write-before-accept | ✓ SATISFIED | Truth 4; arithmetic/`write-before-validate` mutants killed |
| ELF-05 | 25-01, 25-02 | Refusal leaves output/machine byte-identical; success deterministic; host-endian independent | ✓ SATISFIED | Truth 5; canaries + determinism + endian checks |
| ELF-06 | 25-01, 25-02 | `db_load` single mutation site, re-validates; media replacement; reset replay | ✓ SATISFIED | Truth 6; load group rows |
| ELF-07 | 25-03 | Separately counted loader tree, stop 350/warn 315, four controls, no stale record | ✓ SATISFIED | Truths 12–13; bound suite + live p25-final |
| VER-05 | 25-02 | Deterministic corpus: one refusal row per reason + edge rows, positive rows, three sweeps | ✓ SATISFIED | Truths 8–9; derived 26/10 + 156/96 + truncation split |
| VER-06 | 25-04 | ~14 named loader mutants compiled against `loader/*.c`, each dies to its named reason | ✓ SATISFIED | Truth 10; 14/14 kills, 8/8 self-controls |

All 9 requirement IDs mapped to Phase 25 in REQUIREMENTS.md are claimed by plans and verified. No orphaned requirements.

### Anti-Patterns Found

| File | Line | Pattern | Severity | Impact |
| ---- | ---- | ------- | -------- | ------ |
| (none) | — | No `TBD`/`FIXME`/`XXX`/`PLACEHOLDER` in any phase-modified product file; no stub return, no committed binary | — | None |

### Human Verification Required

None. The validation strategy records "Manual-Only Verifications: None — all phase behaviors have automated verification," and every must-have was verified by an executing test or direct code inspection.

### Gaps Summary

No gaps. The phase goal is achieved:

- The pure `loader/dreamblast_elf.{h,c}` module (253 + 61 lines) flattens untrusted ELF32 bytes into a contiguous image or one stable, canaried refusal, with `uint64_t` difference-form bounds, explicit LE reads, plan-then-commit, and no allocation/I/O/mutable globals.
- The deterministic corpus (26 refusal + 10 positive rows, three sweeps) and the loader-only 14-mutant lane (14/14 killed, 8/8 self-controls) prove the refusal arithmetic and acceptance shapes.
- The loader is counted separately at 314 lines against stop 350 / warn 315, with live Core (3003) recorded side by side, four anti-metric-game controls, and a live-validated p25-final record.
- The canonical inventory is exact at 56 portable + 21 local = 77 with the four suites registered, the tier ledger line and pin consistent, and `DB_API_REVISION` still 7 with no Core source change and no committed binary.

Two code-review warnings (WR-01 odd-entry refusal, WR-02 odd-span rounding) were fixed by folding cases into existing rows; the negative-coverage proof and the current `checks=1744` suite run confirm both regressions are now caught.

---

_Verified: 2026-12-09T19:45:45Z_
_Verifier: Claude (gsd-verifier)_
