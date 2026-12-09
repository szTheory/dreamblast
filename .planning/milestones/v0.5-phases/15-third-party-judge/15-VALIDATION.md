---
phase: "15"
slug: "third-party-judge"
# status lifecycle: draft (seeded by plan-phase) → validated (set by validate-phase §6)
# audit-milestone §5.5 distinguishes NOT-VALIDATED (draft) from PARTIAL (validated + nyquist_compliant: false) (#2117)
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-12-01"
---

# Phase 15 — Validation Strategy

> Per-phase validation contract for feedback sampling during execution.
> Detail and sources: [15-RESEARCH.md](15-RESEARCH.md), "Validation Architecture".

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest over C programs and standard-library Python |
| **Config file** | `CMakeLists.txt`, `tests/required-suites.json`, `tests/required-controls.json` |
| **Quick run command** | `cmake --build build-p15-portable && ctest --test-dir build-p15-portable -R '^(vector_contract\|evidence_contract\|measurement_contract)$' --output-on-failure` |
| **Full suite command** | `DREAMBLAST_BUILD_DIR=build-p15 sh scripts/check.sh`, then (never alongside) `DREAMBLAST_BUILD_DIR=build-p15-san sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON` |
| **Portable command** | `DREAMBLAST_BUILD_DIR=build-p15-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` |
| **Estimated runtime** | ~26 s Release, ~36 s sanitizer (v0.4 records) |

Hazard: the configured `test_command` (`sh scripts/check.sh`) builds into `build/` and
rewrites unpreserved v0.4 records. Nothing may run it before step zero is done. Every
plan, wave or regression gate in this phase sets `DREAMBLAST_BUILD_DIR` to a
`build-p15*` directory; `.planning/config.json` stays unedited. From the end of 15-03,
full checks also need the fetched corpus. Between the guest recipe commit and the
rebuild (inside 15-05) only the portable tier passes.

---

## Sampling Rate

- **After every task commit:** quick or portable command
- **After the seam, CPU move, source list and rebuild, dispatch and final plans:** both full commands, serially
- **Before `/gsd-verify-work`:** both full commands green, vector lane run on the final Core
- **Max feedback latency:** 60 seconds for sampling; longer plan commands run in the background with an expected duration stated in the plan

---

## Per-Task Verification Map

Seeded by requirement; plan and task IDs follow the PLAN files.

| Requirement | Observable signal | Command | Negative control | Must exist first | Status |
|-------------|-------------------|---------|------------------|------------------|--------|
| JUDGE-01 | Every file verified, PASS counts | `sh scripts/check-vectors.sh` | Missing, altered, truncated file; empty corpus gives `missing_corpus`, non-zero | Manifest checked against the pinned corpus | ✅ green |
| JUDGE-02 | Admitted plus excluded equals total and equals ledger; coverage clean | `ctest --test-dir build-p15 -R '^(vector_contract\|integer_vectors)$'` | Count drift, unused rule, unknown rule, bad sum, decoded word with no pattern, half-decoded pattern, unjudged list that differs from the census-derived list | Rules and citations committed before first run | ✅ green |
| JUDGE-03 | Full checks pass; sweep diff empty; mutant result and first-failure lines equal; guest counts equal; `include/` unchanged | Full commands; sweep | Sweep reports differences against a one-row mutant; one-byte edit per `src/` file changes identity; source list differs from CMake list | Saved mutant lines, guest counts, pre-split Core commit | ✅ green |
| JUDGE-04 | Three distinct reasons | `vector_contract`; `integer_vectors` on an in-memory admitted record | Wrong register, missing access, extra access; access reason outranks register reason | Synthetic project-authored records | ✅ green |
| QUAL-07 | Check report ledger digest equals last pin; every control this phase adds is a ledger entry (pins: 42, 86, 110, 113, 117, 133) | Portable command | Deleted entry, changed byte, stale earlier element, wrong count, empty history, empty reason, malformed digest and non-positive count each refused with pin reason; the four decode table check lines in system_state_probe are ledgered | First pin entry before any ledger edit | ✅ green |
| QUAL-10 | No vendor-link hits outside `.planning/`; MAME links pinned; audit rows equal the universe recomputed at the recorded base commit | `git grep -nE 'segaretro\|manuals\.plus' -- . ':!.planning'` (empty); audit row count against the universe command | Provenance suite fails on edited manifest until digest deliberately updated | Audit record listing each URL and disposition | ✅ green |
| QUAL-11 | Prose and `.DS_Store` edits stay current | `measurement_contract` | Source, tests, tools, CMake, fixture edits stale; injected identifier refused at each acceptance path | Shared public-text helper | ✅ green |

*Status: ✅ green · ✅ green · ❌ red · ⚠️ flaky*

### Planning decisions and assertion kinds

- The locked "assert at most 255 rows and disjoint rows" is realized as a `_Static_assert` for the row limit plus a test-level check of disjointness in `tests/test_system_probe.c` (a runtime assert would abort a widened-mask mutant instead of letting it fail in its group). The test-level check prints four fixed lines, all ledgered.
- The throughput rule that decides the plain-switch fallback is: median B/A ratio above 1.05 and above the largest baseline A/A pair ratio. It is a trigger only, not a speed comparison (Phase 18) and not a pass threshold.
- The lane has a fourth action, `census`, beside the locked fetch, verify and judge: read-only, no network, needed so rules and counts are fixed from inputs before the Core first runs a vector.
- Positive assertions, not ledgered controls: the old-versus-new sweep result and its one-row mutant negative control (run by `run-sweep.sh` outside the canonical check, recorded in 15-SWEEP-RESULT.md); the throughput records; the link audit row-count command. Every control that runs inside the canonical check is a ledger entry.
- Corpus rights basis: fetch-only, hash-pinned use under the owner decision of 2026-12-01; nothing downloaded is stored or redistributed; the caveat in `NEXT4-VERIFICATION-DELIVERY.md` stands (a permissive top-level notice does not settle every file), so no rights are inferred from the upstream licence.

---

## Wave 0 Requirements

- [x] `tools/vectors.py`, `scripts/check-vectors.sh`
- [x] `tests/vector_judge.c`, `tests/test_vectors.py`
- [x] Vector manifest and ledger JSON under `tests/fixtures/sh4/`
- [x] `tools/throughput.c` and runner
- [x] Ledger pin helper; old-versus-new sweep program (kept in the phase directory)

No framework install.

---

## Manual-Only Verifications

All phase behaviors have automated verification. The link audit's dispositions are
checked by review of the audit record.

---

## Validation Sign-Off

- [x] All tasks have `<automated>` verify or Wave 0 dependencies
- [x] Sampling continuity: no 3 consecutive tasks without automated verify
- [x] Wave 0 covers all MISSING references
- [x] No watch-mode flags
- [x] Feedback latency < 60s
- [x] `nyquist_compliant: true` set in frontmatter

**Approval:** validated 2026-12-01 from the independent phase verification and the final Release and sanitizer full checks (44 of 44 each)
