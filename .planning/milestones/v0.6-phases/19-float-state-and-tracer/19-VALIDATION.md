---
phase: "19"
slug: "float-state-and-tracer"
status: draft
nyquist_compliant: false
wave_0_complete: false
created: "2026-12-05"
---

# Phase 19 — Validation Strategy

Source: the Validation Architecture section of 19-RESEARCH.md. Expected values are written before code.

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest over C probes and `python3 -I` tests; no third-party framework |
| **Config file** | CMakeLists.txt; tests/required-suites.json |
| **Quick run command** | `ctest --test-dir build -R 'fpu_state|system_state_probe|float_vector_contract|tier_contract'` and `python3 -I tests/test_float_model.py` |
| **Full suite command** | `scripts/check.sh` (Release), then the sanitizer build serially |
| **Estimated runtime** | quick under 1 min; full per prior phases |

## Sampling Rate

- **After every task commit:** cheap source/hash/model checks, then the quick set
- **After every plan wave:** portable tier, the three mutation lanes, float vector judge
- **Before verify-work:** full suite green, installed and relocated consumers, Core line count against 3,150
- **Native checks:** background only

## Per-Task Verification Map

| Requirement | Test Type | Automated Command | File Exists | Status |
|-------------|-----------|-------------------|-------------|--------|
| FPU-02 | private C unit | `ctest -R fpu_state` | ❌ W0 | ⬜ pending |
| FPU-04 | system probe + unit, whole-machine memcmp | `ctest -R 'system_state_probe|fpu_state'` | partial | ⬜ pending |
| FVEC-01 | synthetic contract + corpus lane | `ctest -R 'float_vector_contract|float_vectors'` | ❌ W0 | ⬜ pending |
| GUEST-01 | guest controls + installed/relocated consumers | `ctest -R 'float_guest|installed_consumer'` | ❌ W0 | ⬜ pending |

## Wave 0 Requirements

- [ ] tools/float_model.py, tests/test_float_model.py
- [ ] float vector manifest, ledger and `--lane float`
- [ ] tests/test_fpu_state.c with literals first, CMake entry, required-suites names
- [ ] anchor pin script for the mutation lanes
- [ ] tools/float_guest.py, fixtures, tests/consumer/float.c
- [ ] Core line guard and CORE_LIMIT update

## Manual-Only Verifications

None. Native lanes run in the background only.

## Validation Sign-Off

- [ ] Every task has automated verify or a Wave 0 dependency
- [ ] Negative controls from the research fail by named reason
- [ ] `nyquist_compliant: true` set after verification
