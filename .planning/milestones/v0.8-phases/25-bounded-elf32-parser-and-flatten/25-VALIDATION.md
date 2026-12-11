---
phase: "25"
slug: "bounded-elf32-parser-and-flatten"
# status lifecycle: draft (seeded by plan-phase) → validated (set by validate-phase §6)
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-12-09"
---

# Phase 25 — Validation Strategy

> Per-phase validation contract for feedback sampling during execution.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest 4.4.3 + Python 3.15.2 stdlib; C17 (Apple clang 21.0.0) |
| **Config file** | `CMakeLists.txt` (`BUILD_TESTING`, `DREAMBLAST_TIER`, `add_test`, `set_tests_properties`) |
| **Quick run command** | `ctest --test-dir build -R '^(elf_loader_state|elf_loader_provenance|elf_loader_bound|elf_mutation_lane)$'` |
| **Full suite command** | `sh scripts/check.sh` |
| **Estimated runtime** | ~2 s added in the portable tier; full check ~40 s Release / ~70 s sanitizer |

---

## Sampling Rate

- **After every task commit:** Run the focused suite for the file touched (`elf_loader_state`, `elf_loader_bound`, `elf_loader_provenance` or `elf_mutation_lane`).
- **After every plan wave:** Run `sh scripts/check.sh -DDREAMBLAST_TIER=portable`.
- **Before `/gsd-verify-work`:** Full suite must be green.
- **Max feedback latency:** 60 seconds for a focused suite.

---

## Per-Task Verification Map

| Task ID | Plan | Wave | Requirement | Threat Ref | Secure Behavior | Test Type | Automated Command | File Exists | Status |
|---------|------|------|-------------|------------|-----------------|-----------|-------------------|-------------|--------|
| 25-01-01 | 01 | 1 | ELF-01, ELF-04, ELF-05 | 25-01 T-25-01..04, T-25-06..10 | Pure plan-then-commit parser; all 25 reasons wired; `uint64_t` difference-form bounds; refusal leaves `out` untouched | unit (C build) | `cmake --build build --target dreamblast_elf` | ✅ | ✅ green |
| 25-01-02 | 01 | 1 | ELF-06 | 25-01 T-25-04, T-25-08 | Flatten then `db_load` then run to program-return; `db_load` re-validates the flattened span | unit (C) | `./build/db-elf-loader-state` | ✅ | ✅ green |
| 25-02-01 | 02 | 2 | ELF-03, ELF-05, VER-05 | 25-02 T-25-13, T-25-14, T-25-16, T-25-17 | 26 refusal rows: one stable reason + file offset + `dbelf_reason_name` + canaried `out` unchanged | unit (C) | `./build/db-elf-loader-state --group refusals` | ✅ | ✅ green |
| 25-02-02 | 02 | 2 | ELF-01, ELF-02, ELF-05, ELF-06, VER-05 | 25-02 T-25-12, T-25-15, T-25-18 | 10 positive rows, `info.flags`, `DBELF_CAPACITY`, determinism/endianness, `db_load`/`db_reset`/media-replacement replay | unit (C) | `./build/db-elf-loader-state --group positives && ./build/db-elf-loader-state --group load` | ✅ | ✅ green |
| 25-02-03 | 02 | 2 | ELF-04, VER-05 | 25-02 T-25-13 | Three sweeps (truncation refusal/valid split, 156/96 byte tables): no over-read or crash on any prefix/mutation | unit (C) | `./build/db-elf-loader-state --group sweep` | ✅ | ✅ green |
| 25-04-01 | 04 | 3 | VER-06 | 25-04 T-25-31..40 | Loader-only harness (multiple cases per group, `reason_file_offset` + canary assert) + 14-row exact-once mutant table | smoke compile + run | `cc -std=c17 -O1 -Wall -Wextra -Wpedantic -Iloader -Itests tests/elf_loader_mutant_harness.c loader/dreamblast_elf.c -o /tmp/elf-harness-smoke && /tmp/elf-harness-smoke --group header` | ✅ | ✅ green |
| 25-04-02 | 04 | 3 | VER-06, ELF-04 | 25-04 T-25-31, T-25-32, T-25-34, T-25-35, T-25-36, T-25-37, T-25-38 | Baseline + 14 kills (each to its named group/case) + 8 self-controls | mutation (Python) | `python3 -I tests/test_elf_mutation_lane.py --cc cc --loader loader` | ✅ | ✅ green |
| 25-03-01 | 03 | 4 | ELF-07 (derives VER-05/06) | 25-03 T-25-23 | Provenance: mechanical 25/26/10/14 derivation + no-binary / no-allocation / no-struct-cast scans | unit (Python) | `python3 -I tests/test_elf_loader_metadata.py --group provenance` | ✅ | ✅ green |
| 25-03-02 | 03 | 4 | ELF-07 | 25-03 T-25-SC | Loader line bound stop 350 / warn 315 + no-overlap / no-smuggling / no-dodge / no-stale-record controls | unit (Python) | `python3 -I tests/test_loader_bound.py` | ✅ | ✅ green |
| 25-03-03 | 03 | 4 | ELF-07 | 25-03 T-25-SC | Six-coordinated inventory edit (56 portable + 21 local = 77) + p25-final record validation | integration (CTest) | `sh scripts/check.sh -DDREAMBLAST_TIER=portable && python3 -I tests/test_loader_bound.py --record .planning/phases/25-bounded-elf32-parser-and-flatten/25-LINE-CHECKS.md --stage p25-final --live` | ✅ | ✅ green |

*Status: ⬜ pending · ✅ green · ❌ red · ⚠️ flaky*

---

## Wave 0 Requirements

- [x] `loader/dreamblast_elf.h` and `loader/dreamblast_elf.c` — API and parser skeleton.
- [x] `tests/elf_loader_cases.h` — shared synthesized ELF bytes and row/sweep tables.
- [x] `tests/test_elf_loader_state.c` — 36 rows, 3 sweeps, Core-dependent positive rows.
- [x] `tests/elf_loader_mutant_harness.c` — loader-only harness for the lane.
- [x] `tests/test_elf_loader_metadata.py` — provenance and no-binary/no-allocation scans.
- [x] `tests/test_loader_bound.py` — bound stages and controls.
- [x] `tests/test_elf_mutation_lane.py` — 14-mutant lane.
- [x] `tests/fixtures/sh4/elf_mutants.json` — mutant table.
- [x] `.planning/phases/25-bounded-elf32-parser-and-flatten/25-LINE-CHECKS.md` — stage record.
- [x] Inventory edits: `CMakeLists.txt`, `tests/required-suites.json`, `tests/test_scene_qualification.py`, `tests/required-controls.json`, `tools/verification.py` `LEDGER_PINS`, `docs/verification.md`, `docs/compiled-guest.md`.
- [x] Framework install: none — CMake, CTest, Python and the C17 compiler are present.

---

## Manual-Only Verifications

| Behavior | Requirement | Why Manual | Test Instructions |
|----------|-------------|------------|-------------------|
| None | — | All phase behaviors have automated verification | — |

*If none: "All phase behaviors have automated verification."*

---

## Validation Sign-Off

- [x] All tasks have `<automated>` verify or Wave 0 dependencies
- [x] Sampling continuity: no 3 consecutive tasks without automated verify
- [x] Wave 0 covers all MISSING references
- [x] No watch-mode flags
- [x] Feedback latency < 60s
- [x] `nyquist_compliant: true` set in frontmatter

**Approval:** approved 2026-12-09

## Validation Audit 2026-12-09

| Metric | Count |
|---|---|
| Gaps found | 0 |
| Resolved | 0 |
| Escalated | 0 |
