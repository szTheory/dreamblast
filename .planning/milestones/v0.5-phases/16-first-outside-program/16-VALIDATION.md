---
phase: "16"
slug: "first-outside-program"
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-12-01"
---

# Phase 16 — Validation Strategy

> Per-phase validation contract. Detail and sources: [16-RESEARCH.md](16-RESEARCH.md), section 6.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest over C executables and standard-library Python |
| **Config file** | `CMakeLists.txt`, `tests/required-suites.json`, `tests/required-controls.json` |
| **Quick run command** | `cmake --build build-p16-portable && ctest --test-dir build-p16-portable -R '^(serial_capture\|outside_program_contract\|vector_contract\|api_contract)$' --output-on-failure` (background) |
| **Full suite command** | `DREAMBLAST_BUILD_DIR=build-p16 sh scripts/check.sh`, then (never alongside) `DREAMBLAST_BUILD_DIR=build-p16-san sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON` |
| **Portable command** | `DREAMBLAST_BUILD_DIR=build-p16-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` |
| **Vector lane** | `DREAMBLAST_BUILD_DIR=build-p16 sh scripts/check-vectors.sh` (corpus already present) |
| **Estimated runtime** | ~30 s Release, ~50 s sanitizer (Phase 15 records) |

Hazard: a bare `sh scripts/check.sh` builds into `build/`; always set `DREAMBLAST_BUILD_DIR=build-p16*`. Guests are not rebuilt in this phase.

---

## Sampling Rate

- **After every task commit that changes a file outside `.planning/`:** the portable check (build-p16-portable) and the single suite touched; commits of planning records only need no check
- **After every Core-touching or suite-registering plan (16-01, 16-05 to 16-11):** one serial Release full check (build-p16, background) at the end of the plan
- **Sanitizer full check (build-p16-san, serial, never alongside Release):** at the end of the plans that change Core memory, profile or device paths (16-06, 16-07, 16-08) and at the final plan (16-11); not in 16-05 (header and a stub only) and not in the plans without Core changes
- **Vector lane:** at the end of 16-07 (judged forms change) and in the closing checks of 16-11
- **Ledger pin cadence:** one appended pin element per commit that changes the control ledger is intended (nine in this phase); chain of entry counts 135, 150, 164, 166, 176, 197, 209, 213, 224, 232
- **Before `/gsd-verify-work`:** Release then sanitizer, serially, all green
- **Max feedback latency:** 90 seconds

---

## Per-Requirement Verification Map

| Requirement | Observable signal | Automated check | Negative control | Status |
|-------------|-------------------|-----------------|------------------|--------|
| PROG-01 | Pinned source admission records hash, size, and toolchain; the admitted image runs only under the declared program profile and starts in the declared boot state | `python3 -I tests/test_outside_program.py`; portable and Release full checks | Missing pin/source, truncated or altered source, wrong tool version, and wrong-profile boot each fail with a reason | ✅ green |
| PROG-02 | The outside program emits exactly 15 bytes; 326 instructions retire; SCBRR2 is 26 and final registers match; output is stable across splits, drains, reset, and instances; installed and relocated consumers receive it | Release full check; targeted installed/relocated consumer checks | Wrong/missing/extra bytes and a full serial buffer are detected; drain and resume preserve output | ✅ green |
| PROG-03 | Return stops at the sentinel without retiring it; repeated calls remain stopped, while an exactly ending budget takes precedence | Portable and Release full checks | Wrong sentinel/PR fail; a return by itself does not count as a pass | ✅ green |
| PROG-04 | Only the exact enrolled register/form set is accepted; neighbouring values, widths and alias loads/stores refuse without changing state; old profiles retain prior refusals | Portable, Release, sanitizer full checks; vector lane | Counted controls cover each refusal and dropped cache/transmit-enable gates; original guest and vector rows exercise the added forms | ✅ green |
| Phase criterion 5 | Vector lane judges the expanded set and reports 63 files, 21,041 admitted, 10,459 excluded, zero unjudged | `DREAMBLAST_BUILD_DIR=build-p16 sh scripts/check-vectors.sh` | Removing a form entry or row fails; all 3 rejection controls fire | ✅ green |

*Status: ⬜ pending · ✅ green · ❌ red · ⚠️ flaky*

---

## Per-Task Verification Map

All 26 plan tasks have automated `<automated>` commands. Their plan summaries record the executed checks; the final fresh evidence is the 36-suite portable tier, 50-suite Release tier, 50-suite Clang sanitizer tier, and the vector lane below.

| Task groups | Observable behavior / artifact | Automated command | Status |
|-------------|---------------------------------|--------------------|--------|
| 16-01–16-03 | Pinned source admission, independent reader agreement, literals, and the unchanged-Core red result | `python3 -I tests/test_outside_program.py`; `DREAMBLAST_BUILD_DIR=build-p16-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` | ✅ green |
| 16-04–16-05 | API revision and public header/stub contract | `DREAMBLAST_BUILD_DIR=build-p16-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` | ✅ green |
| 16-06–16-08 | Program profile/boot/return, exact form and register behavior, serial capture/drain and controls | Portable, Release and sanitizer full checks | ✅ green |
| 16-07, 16-11 | Vector judgment and full admitted/excluded census | `DREAMBLAST_BUILD_DIR=build-p16 sh scripts/check-vectors.sh` | ✅ green |
| 16-09–16-11 | Outside-program execution, split/reset/interleave, installed and relocated consumers; pinned image survives replacement of its original path | Portable, Release and sanitizer full checks; `outside_program_contract`, `outside_program_run`, and `outside_program_consumers` | ✅ green |

*Status: ⬜ pending · ✅ green · ❌ red · ⚠️ flaky*

## Wave 0 Requirements

- [x] First-reader values and red result of the unchanged Core on the program (16-02)
- [x] Independent second-reader record (25 rows, Part A before Part B) and literals file (classes M and S) with the verdict derived from agreeing rows (16-03), committed before Core code
- [x] `tests/test_outside_program.py` (16-01) and `tests/serial_capture.c` (16-06) skeletons
- [x] Harness PR support and two-machine support (lane stays 48 of 48 first; 16-07 Task 1)

---

## Manual-Only Verifications

All phase runtime behaviors have automated verification. The source-reading records preserve the research and independent derivation; they are not manual runtime acceptance steps.

---

## Validation Sign-Off

- [x] All tasks have `<automated>` verify or Wave 0 dependencies
- [x] Sampling continuity: no 3 consecutive tasks without automated verify
- [x] Wave 0 covers all MISSING references
- [x] No watch-mode flags
- [x] Feedback latency < 90 s
- [x] `nyquist_compliant: true` set in frontmatter

**Approval:** validated 2026-12-03 from the Phase 16 automated coverage and final portable, Release, sanitizer, and vector checks (36/36, 50/50, 50/50, and 63 corpus files respectively).

## Security Handoff Regression (2026-12-03)

The follow-up for T-16-30 is covered at both boundaries. The POSIX contract test launches a synthetic runner that replaces `work/text.bin` before opening the inherited image descriptor; the installed SDK consumer test uses a disposable decoy path and receives the bytes captured before launch. The fixture reader refuses invalid size metadata, non-regular files, hash mismatches, and images above 65,536 bytes. The focused contract, runner, and consumer suites passed, as did the fresh portable, Release, sanitizer, and vector checks above. Native Windows runner execution remains unqualified.

## Validation Audit 2026-12-03

| Metric | Count |
|---|---|
| Gaps found | 0 |
| Resolved | 0 |
| Escalated | 0 |
