---
phase: "26"
slug: "elf-boot-profile-stub-ledger-and-consumer-lane"
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-12-09"
updated: "2026-12-09"
---

# Phase 26 — Validation Strategy

> Per-phase validation contract for feedback sampling during execution.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest 4.4.3 + Python 3.15.2 stdlib; C17 (Apple clang 21.0.0) |
| **Config file** | `CMakeLists.txt` (`BUILD_TESTING`, `DREAMBLAST_TIER`, `add_test`, `set_tests_properties`) |
| **Quick run command** | `ctest --test-dir build -R '^(elf_loader_state|elf_loader_provenance|api_contract)$' --no-tests=error` |
| **Full suite command** | `sh scripts/check.sh` (full tier; defaults to full, so `elf_consumer_contract` runs) |
| **Estimated runtime** | ~3 s added in the portable tier; consumer lane adds local time |

---

## Sampling Rate

- **After every task commit:** the focused suite(s) for the file touched (`elf_loader_state`, `elf_loader_provenance`, `elf_consumer_contract`, `elf_loader_bound`, or the revision-affected suites).
- **After every plan wave:** `sh scripts/check.sh -DDREAMBLAST_TIER=portable` for plans 01/02/05; `sh scripts/check.sh` (full) for plan 03.
- **Before `/gsd-verify-work`:** full suite must be green.
- **Consumer lane:** local tier only, after `compiled_guest_admission` and `installed_consumer`.
- **Max feedback latency:** 60 seconds for a focused suite.

---

## Per-Task Verification Map

| Task ID | Plan | Wave | Requirement | Threat Ref | Secure Behavior | Test Type | Automated Command | File Exists | Status |
|---------|------|------|-------------|------------|-----------------|-----------|-------------------|-------------|--------|
| 26-01-01 | 01 | 1 | BOOT-01, BOOT-04 | T-26-01 | Profile boot state and return/reset behavior | unit (C) | `ctest --test-dir build -R '^elf_loader_state$' --output-on-failure` | ✅ | ✅ green |
| 26-01-02 | 01 | 1 | BOOT-02 | T-26-02 | 128 KiB retained image via standard-layout non-empty `.bss` and reserved region | unit (C) | `ctest --test-dir build -R '^elf_loader_state$' --output-on-failure` | ✅ | ✅ green |
| 26-02-01 | 02 | 2 | STUB-01, STUB-02 | T-26-05 | Ledger rows, citations, grades, test ids, pin | provenance | `ctest --test-dir build -R '^elf_loader_provenance$' --output-on-failure` | ✅ | ✅ green |
| 26-02-02 | 02 | 2 | CONS-03 | T-26-05 | Synthesized fixtures; no committed binary | provenance | `ctest --test-dir build -R '^elf_loader_provenance$' --output-on-failure` | ✅ | ✅ green |
| 26-05-01 | 05 | 2 | BOOT-03 | T-26-04 | API revision 8 synchronized across every pin; other profiles unchanged | unit (C) + full gate | `ctest --test-dir build -R '^(api_contract|installed_consumer|host_driver_contract|float_pins|core_bound)$' --no-tests=error --output-on-failure` | ✅ | ✅ green |
| 26-03-01 | 03 | 3 | CONS-01, CONS-02 | T-26-06 | ELF consumer links both libs; malformed leaves machine untouched (implemented + containment) | integration (local) | `cmake -S . -B build -DDREAMBLAST_TIER=full && cmake --build build && ctest --test-dir build -R '^installed_consumer$' --no-tests=error --output-on-failure` | ✅ | ✅ green |
| 26-03-02 | 03 | 3 | CONS-01, CONS-02, CONS-03 | T-26-07, T-26-08 | elf_consumer_contract registered and executed; inventory 78 = 56 + 22 re-pinned | integration (full) | `sh scripts/check.sh` | ✅ | ✅ green |
| 26-04-01 | 04 | 4 | BOOT-01, CONS-04 | T-26-09 | Boot-state deviations and objcopy divergence documented publicly | provenance | `ctest --test-dir build -R '^evidence_contract$' --output-on-failure` | ✅ | ✅ green |
| 26-04-02 | 04 | 4 | BOOT-01, CONS-04 | T-26-09 | Deviation phrases and disposition table machine-checked | provenance | `ctest --test-dir build -R '^(elf_loader_bound|evidence_contract)$' --output-on-failure` | ✅ | ✅ green |

*Status: ⬜ pending · ✅ green · ❌ red · ⚠️ flaky*

---

## Wave 0 Requirements

- [x] `include/dreamblast/dreamblast.h` — `DB_ELF_PROFILE_ID`, `DB_ELF_IMAGE_MAX`, `DB_API_REVISION` 8, boot fields.
- [x] `src/db_internal.h` / `src/dreamblast.c` — machine boot fields, image capacity, ELF profile branch, `initialize` boot values, reserved guard.
- [x] `tests/elf_loader_cases.h` — `elf_case_p_std_bss` builder for the standard-layout non-empty `.bss` span.
- [x] `tests/test_elf_loader_state.c` — ELF-profile boot/65,664-byte `.bss`/return/double-load/reserved rows.
- [x] `tests/fixtures/sh4/elf_stub_literals.json` — 17-row ledger.
- [x] `tests/test_elf_loader_metadata.py` — ledger validation, test-id resolution, pin, negative controls.
- [x] Revision-8 edits: `tests/test_api.c`, `tests/consumer/main.c`, `tests/host-consumer/CMakeLists.txt`, `tests/host-consumer/scene_contract.c`, `tools/macos/SceneHost.m`, `tests/fixtures/sh4/float_pins.json`, `tests/test_float_pins.py`, `docs/verification.md`.
- [x] Consumer lane: `tests/consumer/elf.c` + `tests/consumer/CMakeLists.txt` (installed/relocated ELF consumer and elf-target containment) and `tests/test_elf_consumers.py` (`elf_consumer_contract` harness).
- [x] Inventory edits: `CMakeLists.txt`, `tests/required-suites.json`, `tests/test_scene_qualification.py`, `tests/required-controls.json`, `tools/verification.py` `LEDGER_PINS`, `docs/verification.md`.
- [x] Disposition table entry and machine-checked deviation phrases in `docs/compiled-guest.md` + `tests/test_loader_bound.py`.
- [x] Framework install: none.

---

## Manual-Only Verifications

| Behavior | Requirement | Why Manual | Test Instructions |
|----------|-------------|------------|-------------------|
| None | — | All phase behaviors have automated verification | — |

*All phase behaviors have automated verification.*

---

## Validation Sign-Off

- [x] All tasks have `<automated>` verify or Wave 0 dependencies
- [x] Every `<automated>` carries a `[VALIDATED: ...]` or `[UNVALIDATABLE: ...]` line
- [x] Sampling continuity: no 3 consecutive tasks without automated verify
- [x] Wave 0 covers all MISSING references
- [x] No watch-mode flags
- [x] Feedback latency < 60s
- [x] `nyquist_compliant: true` set in frontmatter

**Approval:** validated

## Validation Audit 2026-12-09

| Metric | Count |
|--------|-------|
| Gaps found | 0 |
| Resolved | 0 |
| Escalated | 0 |

Re-audited after all five plans executed. The focused phase set
(`elf_loader_state`, `elf_loader_provenance`, `api_contract`, `elf_loader_bound`,
`evidence_contract`, `elf_consumer_contract`) passed 6/6 in 3.55 s, and the full
canonical check passed 78 suites (56 portable + 22 local-toolchain). No task
lacks an automated command; no requirement was escalated to manual-only.
