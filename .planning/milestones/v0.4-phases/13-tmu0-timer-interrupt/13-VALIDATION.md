---
phase: "13"
slug: tmu0-timer-interrupt
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-11-23"
---

# Phase 13 — Validation Strategy

> Per-phase validation contract. Full detail: the Validation Architecture section of 13-RESEARCH.md.

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | Strict C17 suites with a local CHECK macro under CTest; Python stdlib admission scripts (`python3 -I`) |
| **Config file** | `CMakeLists.txt`, `tests/required-suites.json`, hard-coded set in `tests/test_scene_qualification.py` (same-commit pin rule) |
| **Quick run command** | configure, build, then `ctest -C Release --no-tests=error -R '^(timer_state|timer_state_probe|timer_provenance|timer_mutation_lane|system_state|system_state_probe|dormant_equivalence|api_contract|cpu_diagnostics|compiled_cpu_support|scene_framebuffer|interactive_devices|audio_counter_boundary|scene_qualification_contract)$' --output-on-failure` in an ignored `build*/` directory |
| **Full suite command** | `DREAMBLAST_BUILD_DIR=build-v04 sh scripts/check.sh` (baseline 28/28 suites, CTest about 15 s) |
| **Sanitizer lane** | `DREAMBLAST_BUILD_DIR=build-v04-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` |
| **Estimated runtime** | quick ~2-6 s, full ~16-20 s |

## Sampling Rate

- **After every task commit:** quick run command
- **After every plan wave:** full suite command (Release)
- **Before `/gsd-verify-work`:** full check Release + sanitizer + mutation lane + benchmark before/after + core insertion count + pinned-file guard + local-tier cross-assembly
- **Max feedback latency:** 25 seconds

## Per-Task Verification Map

| Requirement | Behavior | Test Type | Automated Command | File Exists | Status |
|-------------|----------|-----------|-------------------|-------------|--------|
| TMR-01 | Reset values, counting at /4 /16 /64, auto-reload, UNF set/clear, UNIE; refusals for unsupported bits | C unit | `ctest -R timer_state` | ✅ | ✅ green |
| TMR-02 | Entry only for level > IMASK, BL=0, UNIE, UNF; INTEVT, SPC, SSR, SGR, VBR+0x600, RTE; masked/blocked/uncleared/wrong-divisor/wrong-vector controls with distinct reasons | C unit + consumer | `ctest -R "timer_state|installed_consumer"` | ✅ | ✅ green |
| TMR-03 | Literal 16/64/256 pinned; profile and limit strings; units separate | C unit | `ctest -R timer_state` | ✅ | ✅ green |
| TMR-04 | Split sweep, reset/db_load replay, two-instance isolation, hidden-state probe, budget-end boundary | C unit + probe | `ctest -R "timer_state|timer_state_probe"` | ✅ | ✅ green |
| Dormancy | All Phase 12 dormant programs unchanged | dormant driver | `ctest -R dormant_equivalence` | ✅ | ✅ green |
| IN-04 | `db_read_memory` refuses every P4 system address; canary untouched | probe group | `ctest -R timer_state_probe` | ✅ | ✅ green |
| Mutation | Ten exact-once mutants each fail their named group | Python lane | `ctest -R timer_mutation_lane` | ✅ | ✅ green |
| Provenance | Literals, C tables and consumer copies agree | Python admission | `ctest -R timer_provenance` | ✅ | ✅ green |
| Encodings (local tier) | Guest words equal `sh-elf-as` output | Python, toolchain | `ctest -R timer_encoding_crosscheck` | ✅ | ✅ green |

## Wave 0 Requirements

- [x] `tests/test_timer_state.c`, `tests/test_timer_probe.c`
- [x] `tests/fixtures/sh4/timer_literals.json`, `timer.json`, `timer_p4_baseline.json`
- [x] `tests/test_timer_metadata.py`, `tests/test_timer_mutation.py`
- [x] `tests/consumer/timer.c`, consumer target and `tests/test_package.py` case
- [x] CMake `add_test` entries, five new names in `tests/required-suites.json` and the hard-coded set in `tests/test_scene_qualification.py` (same commit)
- [x] `docs/verification.md` Phase 13 section and suite-count updates

## Manual-Only Verifications

All phase behaviors have automated verification.

## Validation Sign-Off

- [x] All tasks have `<automated>` verify or Wave 0 dependencies
- [x] Sampling continuity: no 3 consecutive tasks without automated verify
- [x] Wave 0 covers all MISSING references
- [x] No watch-mode flags
- [x] Feedback latency < 25s
- [x] `nyquist_compliant: true` set in frontmatter

**Approval:** validated 2026-11-23 from fresh executed evidence in 13-VERIFICATION.md (33/33 suites Release and sanitizer, 10/10 lane mutants, 56/58 verifier-owned mutants killed, red-run reproduction); every requirement row has an automated check that the verifier executed. One known test gap (a TCOR0 write after whole ticks have elapsed) is carried to Phase 14.
