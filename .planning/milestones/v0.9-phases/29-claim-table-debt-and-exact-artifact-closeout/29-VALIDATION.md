---
phase: "29"
slug: "claim-table-debt-and-exact-artifact-closeout"
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-12-10"
---

# Phase 29 — Validation Strategy

> Per-phase validation contract for feedback sampling during execution.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest (CMake 4.4.3) + Python stdlib `unittest`; canonical driver `tools/check.py` via `scripts/check.sh` |
| **Config file** | `tests/required-suites.json`, `tests/required-controls.json`, root `CMakeLists.txt` `add_test` block |
| **Quick run command** | `python3 -I tests/test_scene_qualification.py && python3 -I tests/test_evidence_contract.py --group public` |
| **Full suite command** | `sh scripts/check.sh` (full tier); `sh scripts/check.sh -DDREAMBLAST_TIER=portable` (portable tier) |
| **Qualification lanes** | Release canonical + scene, Clang sanitizer full, native test-card, Linux portable (Docker) |
| **Estimated runtime** | Quick: < 1 s; portable tier: ~80–110 s; sanitizer: ~344 s; Linux: ~459 s |

---

## Sampling Rate

- **After every task commit:** Run the quick run command
- **After every plan wave:** Run the portable tier
- **Before closeout:** Full suite green, then the four qualification lanes at FINAL REF
- **Max feedback latency:** 60 s for the quick loop; the full tier and lanes are wave/closeout gates

---

## Per-Task Verification Map

| Task ID | Plan | Wave | Requirement | Threat Ref | Secure Behavior | Test Type | Automated Command | File Exists | Status |
|---------|------|------|-------------|------------|-----------------|-----------|-------------------|-------------|--------|
| 29-01 | inventory, claim table, public text | 1 | VER-08, QUAL-24 | T-29-01..03 | Claim table has a "Does not prove" cell per row; public text has no positive overclaim | unit | `python3 -I tests/test_scene_qualification.py` and the claim-table assertion | ✅ | ✅ green |
| 29-02 | debt triage, six Info fixes, STATE archive | 2 | QUAL-25 | T-29-04..06 | Each fix is falsifiable; the ledger re-pin matches; debt rows survive | unit | `python3 -I tests/test_pvr_test_card_fixture.py build-p28/db-pvr-testcard`, contract suite, evidence contract | ✅ | ✅ green |
| 29-03 | FINAL REF qualification and tag | 3 | VER-08, QUAL-25, QUAL-26 | T-29-07..11 | Four lanes recorded; evidence re-hashes; closure verdict derived; tag on FINAL REF | integration | the four qualification lanes and the closure verify | ✅ | ✅ green |

*Status: ⬜ pending · ✅ green · ❌ red · ⚠️ flaky*

---

## Wave 0 Requirements

Existing infrastructure covered all phase requirements; no new test files were required beyond the claim-table assertion and the two portable controls added in 29-02.

---

## Manual-Only Verifications

| Behavior | Requirement | Why Manual | Test Instructions |
|----------|-------------|------------|-------------------|
| Owner sees the existing scene host and the test card on a real display | VIS-01, VIS-04 | A human-observed window is the observation, never a qualification | Owner runs the prepared `open` commands and records seen/not-seen |

---

## Validation Audit 2026-12-10

| Metric | Count |
|---|---|
| Gaps found | 0 |
| Resolved | 0 |
| Escalated | 0 |

**Approval:** verified 2026-12-10
