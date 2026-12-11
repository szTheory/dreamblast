---
phase: "28"
slug: "visible-result-native-scene-host-and-pvr-test-card"
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-12-10"
---

# Phase 28 — Validation Strategy

> Per-phase validation contract for feedback sampling during execution.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest (CMake 4.4.3) + Python stdlib `unittest`; canonical driver `tools/check.py` via `scripts/check.sh` |
| **Config file** | `tests/required-suites.json` (schema 2), `tests/required-controls.json` (schema 1), root `CMakeLists.txt` `add_test` block |
| **Quick run command** | `cmake --build build-p28 --target db-pvr-testcard && ctest --test-dir build-p28 -R "pvr_test_card" --output-on-failure` |
| **Full suite command** | `sh scripts/check.sh` (full tier); `sh scripts/check.sh -DDREAMBLAST_TIER=portable` (portable tier) |
| **Native lane command** | `python3 -I tools/check_host.py --stage all --build-dir build-p28-journey` (existing) and `python3 -I tools/check_test_card_host.py --stage all --build-dir build-p28-testcard` (new) |
| **Estimated runtime** | Quick: < 10 s; portable tier: ~37 s; full tier: ~40 s + native lane |

---

## Sampling Rate

- **After every task commit:** Run the quick run command for the touched suite
- **After every plan wave:** Run the portable tier (`sh scripts/check.sh -DDREAMBLAST_TIER=portable`)
- **Before `/gsd-verify-work`:** Full suite green, including the native lane evidence at the recorded artifact
- **Max feedback latency:** 60 seconds for the quick loop; the full tier is a wave gate, not a per-task gate

---

## Per-Task Verification Map

| Task ID | Plan | Wave | Requirement | Threat Ref | Secure Behavior | Test Type | Automated Command | File Exists | Status |
|---------|------|------|-------------|------------|-----------------|-----------|-------------------|-------------|--------|
| 28-01 | existing host journey | 1 | VIS-01 | T-28-01, T-28-02 | Own-window capture stays `unavailable` with a reason; no Screen Recording request | integration | `python3 -I tools/check_host.py --stage all --build-dir build-p28-journey` | ✅ existing | ✅ green |
| 28-02 | frozen spec + independent oracle | 1 | VIS-03 | T-28-03, T-28-04 | Oracle reads only the frozen spec; malformed/oversized specs are refused with no output | unit | `python3 -I tools/test_card_oracle.py --spec tests/fixtures/sh4/test_card_pattern.json --output /tmp/p28-test-card-oracle.bin` | ❌ W0 | ✅ green |
| 28-03 | guest + encoder + manifest + provenance suite | 2 | VIS-02 | T-28-05, T-28-06 | Exact source/encoder/case/spec/rights admission; independence guards; malformed input refused | unit | `python3 -I tests/test_pvr_test_card_fixture.py` | ❌ W0 | ✅ green |
| 28-04 | portable contract + named negatives + inventory pins | 3 | VIS-03 | T-28-07, T-28-08 | Every negative control fails with its distinct named reason; descriptor asserted before bytes | unit/integration | `python3 -I tests/test_pvr_test_card_contract.py build-p28/db-pvr-testcard` | ❌ W0 | ✅ green |
| 28-05 | test-card host target + native lane + evidence | 4 | VIS-04, VIS-05 | T-28-09, T-28-10, T-28-11 | `unavailable` is never a pass; exact guest identity rechecked post-link; no `src/`, `include/`, `loader/` edit | integration | `python3 -I tools/check_test_card_host.py --stage all --build-dir build-p28-testcard` | ❌ W0 | ✅ green |

*Status: ⬜ pending · ✅ green · ❌ red · ⚠️ flaky*

---

## Wave 0 Requirements

- [ ] `tests/test_pvr_test_card.c` — original word listing, probe table and mutant cases
- [ ] `tools/encode_pvr_test_card.py` — bounded stdlib encoder for the new case
- [ ] `tests/fixtures/sh4/pvr_test_card.json` — manifest (source, encoder, profile, rights, case, expectation)
- [ ] `tests/fixtures/sh4/test_card_pattern.json` — pattern spec frozen before the guest
- [ ] `tools/test_card_oracle.py` — independent stdlib oracle
- [ ] `tests/test_pvr_test_card_fixture.py` / `tests/test_pvr_test_card_contract.py` — provenance and contract suites
- [ ] `tools/check_test_card_host.py` — native driver reusing `check_host.py` validators

---

## Manual-Only Verifications

| Behavior | Requirement | Why Manual | Test Instructions |
|----------|-------------|------------|-------------------|
| Owner sees the existing scene host draw the 484-byte guest's frame | VIS-01 | A human-observed window is the requirement; own-window capture may be `unavailable` | Owner runs the prepared `open` command, observes the window, records seen/not-seen in the phase observation file |
| Owner sees the test card in `dreamblast-testcard-host` | VIS-04 | Same: visible result is an observation, not a qualification | Owner runs the prepared `open` command, observes the eight bars and the sentinel pixel, records seen/not-seen |

---

## Validation Sign-Off

- [x] All tasks have `<automated>` verify or Wave 0 dependencies
- [x] Sampling continuity: no 3 consecutive tasks without automated verify
- [x] Wave 0 covers all MISSING references
- [x] No watch-mode flags
- [x] Feedback latency < 60s
- [x] `nyquist_compliant: true` set in frontmatter

## Validation Audit 2026-12-10

| Metric | Count |
|---|---|
| Gaps found | 0 |
| Resolved | 0 |
| Escalated | 0 |

**Approval:** verified 2026-12-10
