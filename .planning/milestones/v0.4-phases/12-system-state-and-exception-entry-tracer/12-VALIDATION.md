---
phase: "12"
slug: system-state-and-exception-entry-tracer
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-11-23"
---

# Phase 12 — Validation Strategy

> Per-phase validation contract. Full detail: the Validation Architecture section of 12-RESEARCH.md.

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | Strict C17 suites with a local CHECK macro run by CTest; Python stdlib admission/provenance scripts (`python3 -I`) |
| **Config file** | `CMakeLists.txt` (`add_test`), `tests/required-suites.json` |
| **Quick run command** | configure, build, then `ctest -C Release -R '^(system_state|dormant_equivalence|api_contract|cpu_diagnostics|compiled_cpu_support|scene_framebuffer|interactive_devices|audio_counter_boundary|cpu_provenance|system_provenance)$' --output-on-failure` in an ignored `build*/` directory |
| **Full suite command** | `DREAMBLAST_BUILD_DIR=build-v04 sh scripts/check.sh` (baseline 22/22 suites, 15.1 s) |
| **Estimated runtime** | quick ~2-5 s, full ~15-20 s |

## Sampling Rate

- **After every task commit:** quick run command
- **After every plan wave:** full suite command (Release)
- **Before `/gsd-verify-work`:** full check Release + sanitizer lane + benchmark before/after + core line delta + local-tier cross-assembly
- **Max feedback latency:** 20 seconds

## Per-Task Verification Map

| Requirement | Behavior | Test Type | Automated Command | File Exists | Status |
|-------------|----------|-----------|-------------------|-------------|--------|
| SYS-01 | LDC/LDC.L/STC/STC.L forms move literal values; SGR STC-only; neighbours and SGR loads stop unsupported | C unit, table-driven | `ctest -R system_state` | ✅ | ✅ green |
| SYS-02 | TRAPA entry state and RTE return incl. slot, installed and relocated | C unit + consumer | `ctest -R "system_state\|installed_consumer"` | ✅ | ✅ green |
| SYS-03 | Dormant equivalence, split sweep, reset/db_load replay, two-instance isolation, slot rule | C unit + dormant driver | `ctest -R "dormant_equivalence\|system_state"` | ✅ | ✅ green |
| SYS-04 | P4 reaches only EXPEVT/INTEVT/TRA; neighbours keep prior refusal in both profiles | C unit | `ctest -R "system_state\|api_contract"` | ✅ | ✅ green |
| Provenance | Literals JSON, C literals and consumer copy agree; tamper controls fail | Python admission | `ctest -R system_provenance` | ✅ | ✅ green |
| Encoding cross-check (local tier) | `sh-elf-as` words equal the literal table (excluding the two SGR loads) | Python, toolchain | `ctest -R system_encoding_crosscheck` | ✅ | ✅ green |

## Wave 0 Requirements

- [x] `tests/test_system_state.c` — SYS-01..04 unit suite and controls
- [x] dormant-equivalence suite with recorded exact state committed first
- [x] `tests/fixtures/sh4/system_literals.json` — per-literal citations, red-run record
- [x] `tests/fixtures/sh4/system.json` + `tests/test_system_metadata.py` — provenance, rights, independence limit
- [x] `tests/consumer/system.c` + consumer target and `tests/test_package.py` run
- [x] Cross-assembly lane (local tier), folded into `tests/test_system_metadata.py --group crosscheck` (CTest `system_encoding_crosscheck`); no separate crosscheck file
- [x] `tests/fixtures/sh4/system_p4_baseline.json` — pre-Phase-12 P4 neighbour stops, compared by `system_provenance` and the 12-02 Task 2 rerun
- [x] `tests/test_scene_qualification.py` expected suite set extended in every commit that changes `tests/required-suites.json`
- [x] CMake `add_test` entries, `tests/required-suites.json` entries, `added[]` extension in `tests/test_compiled_cpu.c`

## Manual-Only Verifications

All phase behaviors have automated verification.

## Validation Sign-Off

- [x] All tasks have `<automated>` verify or Wave 0 dependencies
- [x] Sampling continuity: no 3 consecutive tasks without automated verify
- [x] Wave 0 covers all MISSING references
- [x] No watch-mode flags
- [x] Feedback latency < 20s
- [x] `nyquist_compliant: true` set in frontmatter

**Approval:** validated 2026-11-23 from fresh executed evidence in 12-VERIFICATION.md (28/28 suites Release and sanitizer, mutation sampling, red-run reproduction); no retroactive auditor run was needed because every requirement row has an automated check that the verifier executed.
