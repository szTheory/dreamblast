---
phase: "22"
slug: "holly-tracer"
status: draft
nyquist_compliant: false
wave_0_complete: false
created: "2026-12-05"
---

# Phase 22 — Validation Strategy

> Per-phase validation contract. Full detail: 22-RESEARCH.md "Validation Architecture".

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest C suites plus `python3 -I` suites (tools/check.py) |
| **Config file** | CMakeLists.txt, tests/required-suites.json, tests/required-controls.json |
| **Quick run command** | `python3 -I tests/test_holly_model.py && python3 -I tests/test_holly_metadata.py --group provenance && python3 -I tests/test_core_bound.py` |
| **Full suite command** | `DREAMBLAST_BUILD_DIR=build-p22 sh scripts/check.sh` (background) |
| **Estimated runtime** | quick: seconds; full portable ~60 s |

## Sampling Rate

- **After every task commit:** quick run command
- **After every Core-touching task:** build, `db-holly-state --group <touched>`, plus timer, system, api and core_bound suites
- **After every plan wave:** portable tier in the background, then sanitizer build serially
- **Before verify-work:** full tier and sanitizer green

## Per-Task Verification Map

| Requirement | Test Type | Command | File Exists |
|-------------|-----------|---------|-------------|
| HOLLY-01 | C groups bits, ack, latch, negatives | `build-p22/db-holly-state --group ack` | ❌ W0 |
| HOLLY-02 | C groups levels, accept-matrix, priority, entry-state, slot, reenter | `build-p22/db-holly-state --group accept-matrix` | ❌ W0 |
| SPG-01 | C groups schedule, status, split plus model diff | `python3 -I tests/test_holly_model.py` | ❌ W0 |
| VER-01 | provenance and model self-test | `python3 -I tests/test_holly_metadata.py --group provenance` | ❌ W0 |
| VER-03 | provenance gate record | same | ❌ W0 |
| Frame guest | group guest and controls | `build-p22/db-holly-state --group guest` | ❌ W0 |
| Regression | existing suites | `ctest -R "timer_state|system_state|float_pins|core_bound"` | ✅ |

## Wave 0 Requirements

- [ ] tests/fixtures/sh4/holly_literals.json
- [ ] tools/spg_model.py and tests/test_holly_model.py
- [ ] tests/test_holly_metadata.py and tests/fixtures/sh4/holly.json
- [ ] tests/test_holly_state.c red run recorded before the Core edit
- [ ] tests/test_core_bound.py new constants (3,500 stop, 3,150 warn)
- [ ] required-suites, required-controls, appended LEDGER_PINS element, inventory sentence

## Manual-Only Verifications

All behaviors have automated verification. The owner-facing item is the VER-03 stop-rule verdict on bits 3 and 4.
