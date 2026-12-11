---
phase: "27"
slug: "breadth-debt-and-exact-artifact-closeout"
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-12-10"
updated: "2026-12-10"
---

# Phase 27 — Validation Strategy

> Per-phase validation contract for the v0.8 closeout.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest + Python 3 stdlib; C17 |
| **Config file** | `CMakeLists.txt`, `tests/required-suites.json` (78 = 56 portable + 22 local-toolchain) |
| **Quick run command** | `ctest --test-dir build -R '^(elf_loader_state|elf_loader_provenance|elf_loader_bound|elf_mutation_lane)$' --no-tests=error` |
| **Full suite command** | `sh scripts/check.sh` (full tier; serial, background-only) |
| **Estimated runtime** | portable ~81 s, local-toolchain ~17 s; sanitizer tests-portable ~178 s of the 180 s bound |

---

## Per-Task Verification Map

| Task ID | Plan | Requirement | Test Type | Automated Command | Status |
|---------|------|-------------|-----------|-------------------|--------|
| 27-01-01 | 27-01 | VER-04 | integration (full) | `DREAMBLAST_BUILD_DIR=build-p27-breadth sh scripts/check.sh` + check.json/PASS-line assertions | ✅ green |
| 27-01-02 | 27-01 | VER-04 | provenance | `validate_ledger_pin` + registration-commit checks | ✅ green |
| 27-02-01 | 27-02 | VER-07 | measurement | sanitizer full check at the default 180 s bound + JUnit stage times | ✅ green (settled 180) |
| 27-02-02 | 27-02 | VER-07 | integration (Linux) | `tools/linux_portable.py` record + `check-record` | ✅ executed, 55/56 with the deferred holly bound |
| 27-03-01 | 27-03 | QUAL-21 | record | disposition JSON assertions (13 unique rows) | ✅ green |
| 27-03-02 | 27-03 | QUAL-21 | evidence | `tests/test_evidence_contract.py --group public` + prose greps | ✅ green |
| 27-04-01 | 27-04 | QUAL-23 | record | `test_loader_bound.py --record … --live` + freeze hashes | ✅ green |
| 27-04-02 | 27-04 | QUAL-23 | record | `27-REVIEW-SCOPE.md` structure + diff-base check | ✅ green |
| 27-05-01 | 27-05 | QUAL-22 | record | review records exist + public group + FINAL REF rules | ✅ green |
| 27-05-02 | 27-05 | QUAL-22 | integration (4 runs) | clone portable, Release full, sanitizer full, Linux portable | ✅ 3 passed; Linux 55/56 deferred |
| 27-05-03 | 27-05 | QUAL-23 | record | closure verdict + annotated tag on FINAL REF | ✅ QUALIFIED, tag local only |

*Status: ✅ green · ❌ red · ⚠️ deferred with owner and trigger*

---

## Manual-Only Verifications

| Behavior | Requirement | Why Manual | Test Instructions |
|----------|-------------|------------|-------------------|
| Linux translated `holly_mutation_lane` 60 s bound | VER-07 | Known platform difference under amd64 translation; native Release is 17.29 s | Owner decision: accept the deferred bound, or reopen with a measured per-test bound change and a new FINAL REF |
| WR-02 / IN-06 loader arithmetic intent | QUAL-22 | Bounds/logic change; orchestrator human-read the two commits and found them sound | Re-read `loader/dreamblast_elf.c` and the length-cap/odd-cap assertions |

*All other phase behaviors have automated verification.*

---

## Validation Sign-Off

- [x] All tasks have an `<automated>` verify and a `<fails_when>` sibling
- [x] Every runnable command carries a `[VALIDATED: …]` line
- [x] Sampling continuity: no 3 consecutive tasks without automated verify
- [x] No watch-mode flags
- [x] `nyquist_compliant: true` set in frontmatter

**Approval:** validated 2026-12-10

## Validation Audit 2026-12-10

| Metric | Count |
|--------|-------|
| Gaps found | 1 |
| Resolved | 1 |
| Escalated | 2 |

The one gap (stale `p25-final` loader total) was fixed in commit `3184636` and re-verified. Two items are manual by nature: the deferred Linux translated bound (owner accept-or-reopen) and the human read of the two loader logic changes (done, sound).
