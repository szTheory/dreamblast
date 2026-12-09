---
phase: "14"
slug: "compiled-paced-journey-and-closeout"
# status lifecycle: draft (seeded by plan-phase) → validated (set by validate-phase §6)
# audit-milestone §5.5 distinguishes NOT-VALIDATED (draft) from PARTIAL (validated + nyquist_compliant: true) (#2117)
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-11-23"
---

# Phase 14 — Validation Strategy

> Per-phase validation contract for feedback sampling during execution. Source: 14-RESEARCH.md "Validation Architecture".

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | Strict C17 suites with a local CHECK macro under CTest; Python stdlib scripts run as `python3 -I` with assertions required |
| **Config file** | `CMakeLists.txt` (with `DREAMBLAST_TIER=portable|full`), `tests/required-suites.json` (schema 2 after 14-01), the hard-coded sets in `tests/test_scene_qualification.py`, `tests/required-controls.json` (after 14-04) |
| **Quick run command** | `cmake -S . -B build-p14 -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release && cmake --build build-p14 --config Release && ctest --test-dir build-p14 -C Release --no-tests=error --output-on-failure -R '^(<task suites>)$'` |
| **Full suite command** | `DREAMBLAST_BUILD_DIR=build-p14 sh scripts/check.sh` |
| **Sanitizer lane (after Release, never concurrently)** | `DREAMBLAST_BUILD_DIR=build-p14-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` |
| **Portable lane** | fresh clone of the branch in a temporary directory with no build directory: `DREAMBLAST_BUILD_DIR=build-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` (expect tier portable, no guest blocks) |
| **Native lane (background)** | `python3 -I tools/check_paced_host.py verify-positive|verify-controls --build-dir build-p14 --config Release --scratch build-phase14 --toolchain build-phase9 --timeout 60` |
| **Estimated runtime** | quick 2-6 s; Release about 20-30 s, sanitizer about 30-40 s at the measured host load of 7-10; portable about 19 s measured before Phase 14 suites |

---

## Sampling Rate

- **After every task commit:** the quick command for that task's suites plus `scene_qualification_contract`; a task that edits `src/dreamblast.c` ends with the full canonical check.
- **After every plan:** Release then sanitizer full checks, serially, plus the pinned-file guard commands.
- **Before `/gsd-verify-work`:** both configurations green, fresh-clone portable check green, native background positive and controls, qualifier PASS, Core insertion count with total lines, benchmark before and after, public identifier scan.
- **Max feedback latency:** about 40 s for a full configuration; about 6 s for the quick command.

---

## Per-Task Verification Map

| Task ID | Plan | Wave | Requirement | Threat Ref | Secure Behavior | Test Type | Automated Command | File Exists | Status |
|---------|------|------|-------------|------------|-----------------|-----------|-------------------|-------------|--------|
| 14-01-01 | 01 | 1 | QUAL-01 | — | stale-anchor mutant killed in a temp copy only | unit + scratch mutant | `build-p14/db-timer-state --group resync`; inline mutant build against `git show 48dc07f:tests/test_timer_state.c` | ✅ suite exists | ✅ green |
| 14-01-02 | 01 | 1 | QUAL-02 | T-14-01, T-14-02 | tier forced on configure; exact-tier inventory | integration | full check in build-p14; fresh-clone portable check; bogus tier refused | ❌ W0 (schema 2) | ✅ green |
| 14-01-03 | 01 | 1 | QUAL-02 | T-14-03, T-14-04 | ten counted tier controls; workflow flag placement | portable suite | `ctest -R '^tier_contract$'`; Release then sanitizer | ❌ W0 `tests/test_tier_contract.py` | ✅ green |
| 14-02-01 | 02 | 2 | PACE-01 | T-14-05 | literals and red run before any Core edit | probe + red run | probe compile with pinned toolchain; ad hoc `paced-red` exits 1 | ❌ W0 `tests/fixtures/sh4/paced_literals.json`, `tests/test_paced_state.c` | ✅ green |
| 14-02-02 | 02 | 2 | PACE-01 | T-14-05, T-14-06 | scene-gated decode; strict admission; three commit save points | tracer (SDK) | full check; `build-p14/db-paced-state --group ...`; `ctest -R '^installed_consumer$' -V` shows JOURNEY paced installed and relocated | ❌ W0 `tools/paced_guest.py`, `tests/consumer/paced.c` | ✅ green |
| 14-02-03 | 02 | 2 | PACE-01, QUAL-01 | T-14-07 | six named-reason controls incl. no-tick timeout; plan ends sanitizer then Release so G14 holds | integration | `python3 -I tools/paced_guest.py verify-controls ...`; sanitizer then Release; `verify-positive` on the Release identity | ✅ | ✅ green |
| 14-03-00 | 03 | 3 | PACE-02 | T-14-11 | owner authority for foreground; default background-only | checkpoint | n/a (owner answer recorded) | n/a | ✅ green |
| 14-03-01 | 03 | 3 | PACE-02 | T-14-10 | G14 (fresh Release check then verify-positive); no key window; zero queued OS events | native (background) | `python3 -I tools/check_paced_host.py verify-positive ...` | ❌ W0 `tools/macos/paced/*`, `tools/check_paced_host.py` | ✅ green |
| 14-03-02 | 03 | 3 | PACE-02, QUAL-01 | T-14-11, T-14-12, T-14-13 | unavailable never counts as passed; paced_state, paced_guest_contract and paced_host_driver_contract registered (37/29/8) | native + portable suite | `verify-controls`; `ctest -R '^(paced_state|installed_consumer|paced_guest_contract|paced_host_driver_contract)$'` | ❌ W0 `tests/test_paced_host.py` | ✅ green |
| 14-03-03 | 03 | 3 | QUAL-01 | T-14-12, T-14-14 | paced digest bound in both configurations | integration + qualifier | Release, sanitizer, native, `python3 -I tools/qualify_paced.py ...` | ❌ W0 `tools/qualify_paced.py` | ✅ green |
| 14-04-01 | 04 | 4 | QUAL-01 | T-14-15, T-14-16 | truncated or missing control output fails | tracer (ledger) | Release then sanitizer with `controls` block; mutated-ledger refusal | ❌ W0 `tests/required-controls.json` | ✅ green |
| 14-04-02 | 04 | 4 | PACE-01, QUAL-01 | T-14-08 | mutants killed; cross-assembly; admission controls (41/31/10) | portable + local suites | `ctest -R '^(paced_guest_admission|paced_provenance|paced_mutation_lane|paced_encoding_crosscheck)$'`; Release with extended ledger | ❌ W0 `tests/test_paced_metadata.py` | ✅ green |
| 14-04-03 | 04 | 4 | QUAL-03 | T-14-17 | no private paths or identifiers in public files | docs gate | phrase and inventory-sentence check; identifier scan; comment-only diff | ✅ docs exist | ✅ green |
| 14-04-04 | 04 | 4 | QUAL-01, QUAL-03 | T-14-16, T-14-17 | eleven counted evidence controls; stable ledgered PASS line | portable suite | `ctest -R '^evidence_contract$'` | ❌ W0 `tests/test_evidence_contract.py` | ✅ green |
| 14-04-05 | 04 | 4 | QUAL-04 | T-14-18, T-14-19 | frozen source; claims only passed evidence; old-lane record matches the owner answer | closeout | serial Release, sanitizer, portable clone, native, qualifier, benchmark after; old-lanes record; Core count; guards | n/a | ✅ green |

*Status: ⬜ pending · ✅ green · ❌ red · ⚠️ flaky*

---

## Wave 0 Requirements

- [x] `tests/test_tier_contract.py`, `tests/test_paced_state.c`, `tests/test_paced_metadata.py`, `tests/consumer/paced.c`, `tests/test_paced_host.py`, `tests/test_evidence_contract.py` — each registered with its tier, inventory entry and hard-coded set entry in one commit
- [x] `tests/fixtures/sh4/paced_literals.json` (manual-cited, committed before the first Core edit) and the recorded red run
- [x] `tests/required-controls.json` and `CTestCustom.cmake` written at configure
- [x] Framework install: none (stdlib Python, C17, CMake)

---

## Manual-Only Verifications

| Behavior | Requirement | Why Manual | Test Instructions |
|----------|-------------|------------|-------------------|
| OS-queue keyboard delivery to the paced native window | PACE-02 | Needs an active key window on the shared computer; not authorised by default | Only if the owner authorises it at 14-03 Task 0: one bounded `verify-own-window --own-window authorised` run, explained before activation; otherwise recorded unavailable, never passed |
| Old 216-byte and 484-byte native lanes on the current Core | QUAL-04 (limit statement) | Same foreground need | Only with the paced-and-old-lanes answer, at 14-04 closeout through the unedited tools; otherwise reported as not re-run |

All other phase behaviors have automated verification; no routine human UAT.

---

## Validation Sign-Off

- [x] All tasks have `<automated>` verify or Wave 0 dependencies
- [x] Sampling continuity: no 3 consecutive tasks without automated verify
- [x] Wave 0 covers all MISSING references
- [x] No watch-mode flags
- [x] Feedback latency < 60s per configuration
- [x] `nyquist_compliant: true` set in frontmatter

**Approval:** validated 2026-11-25 from fresh executed evidence in 14-VERIFICATION.md (42/42 suites Release and sanitizer, 32/32 portable in a fresh clone, native background positive and controls, qualifier, about 103 verifier-owned mutants); every requirement row has an automated check that the verifier executed. Known gaps are listed as warnings in the verification report.
