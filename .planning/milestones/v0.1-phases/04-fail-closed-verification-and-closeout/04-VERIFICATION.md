---
phase: 04-fail-closed-verification-and-closeout
verified: 2026-11-10T02:53:32Z
status: passed
score: 7/7
covered_files:
  - .github/workflows/check.yml
  - .planning/milestones/v0.1-phases/04-fail-closed-verification-and-closeout/04-01-PLAN.md
  - .planning/milestones/v0.1-phases/04-fail-closed-verification-and-closeout/04-01-SUMMARY.md
  - CMakeLists.txt
  - README.md
  - cmake/DreamblastConfig.cmake.in
  - docs/libfuturo-fit.md
  - docs/measurement.json
  - docs/verification.md
  - include/dreamblast/dreamblast.h
  - scripts/check.sh
  - src/dreamblast.c
  - tests/consumer/CMakeLists.txt
  - tests/consumer/main.c
  - tests/fixtures/sh4/cpu.json
  - tests/fixtures/sh4/mailbox.json
  - tests/fixtures/sh4/mailbox.words
  - tests/required-suites.json
  - tests/test_api.c
  - tests/test_cpu.c
  - tests/test_cpu_metadata.py
  - tests/test_guest.py
  - tests/test_harness.py
  - tests/test_measure.py
  - tests/test_package.py
  - tools/check.py
  - tools/diagnostic_harness.py
  - tools/dreamblast-benchmark.c
  - tools/dreamblast-headless.c
  - tools/encode_fixture.py
  - tools/measure.py
  - tools/verification.py
covered_digest: "v4:sha256:3c77e35f19043791251ba69a69de52e6ea5a9a339faf6fee4fd509dcd2ea0d24"
behavior_unverified: 0
overrides_applied: 0
re_verification:
  previous_status: gaps_found
  previous_score: 6/7
  gaps_closed:
    - "Malformed inventory evidence now produces a terminal failed report and failure stage."
    - "Verification source identity includes nested consumer CMakeLists.txt."
  gaps_remaining: []
  regressions: []
---

# Phase 4: Fail-closed verification and closeout — Verification Report

**Phase Goal:** As a developer, I want to reproduce diagnostic evidence, so that I can judge failures and measured limits.
**Verified:** 2026-11-10T02:53:32Z
**Status:** passed
**Re-verification:** Yes — after gap closure

## User Flow Coverage

| Step | Expected | Evidence in codebase | Status |
|---|---|---|---|
| Run the canonical check in the selected local profiles | Release and Debug Clang ASan+UBSan run every required suite and record fresh results | Both commands exited 0; seven required suites passed in each profile, including installed consumer and measurement checks. | ✓ |
| Distinguish guest outcomes from host failures | Real-core guest cases and controlled host doubles produce distinct, corroborated classifications | `tests/test_harness.py` exercises actual guest faults, no progress, missing output, semantic mismatches, timeout and malformed/foreign child records. Its driver-level malformed-inventory control now verifies an inventory-stage failure is persisted. | ✓ |
| Judge the recorded measurements and limits | Exact artifacts support the fixed-work report, with hosted and hardware limits stated plainly | Regenerated report matches the current Release build, executable/archive/source hashes (including `tests/consumer/CMakeLists.txt`), fixture, fresh passing check evidence and all validated raw samples. The docs explain host-time and qualification limits. | ✓ |

## Observable Truths

| # | Truth | Status | Evidence |
|---|---|---|---|
| 1 | Real guest outcomes, host timeout/protocol failures, and missing or skipped test evidence are distinguished and exercised. | ✓ VERIFIED | Both canonical runs passed `harness_contract`; its actual-runner controls check the expected result and output, while host doubles cover timeout, missing output, malformed/inconsistent records, foreign identity, nonzero exit and output limits. Inventory/JUnit negatives cover missing, disabled, skipped, failed, errored, duplicate and empty cases. |
| 2 | The fast-CI definition runs the canonical check with distinct compiler/sanitizer coverage and makes no hosted-success claim. | ✓ VERIFIED | `.github/workflows/check.yml` is manual only, false by default, additionally gated by `DREAMBLAST_CI_ENABLED`, read-only, bounded, and has exactly GCC Release and Clang Debug ASan+UBSan. The [GitHub workflow syntax](https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax) and pinned [checkout v7.0.1 release](https://github.com/actions/checkout/releases/tag/v7.0.1) support the static definition. No hosted run is claimed. |
| 3 | LibFuturo fit is compared against delivered native semantics and does not imply adoption or a qualified Dreamcast route. | ✓ VERIFIED | `docs/libfuturo-fit.md` records local contract/header hashes, ownership/work/reset/input/media/A/V mapping gaps, and explicitly says no upstream verification, adapter, dependency or route qualification occurred. |
| 4 | Fixed public-API work and the local check critical path are tied to exact identities and separate host elapsed time from guest work. | ✓ VERIFIED | Regenerated `docs/measurement.json` raw samples validate against the current Release build identity, exact benchmark/runner/archive/source/fixture digests and fresh canonical evidence. All six samples validate; both shapes retire one million instructions with checked state. The docs describe process startup/noise and do not call retirements cycles. |
| 5 | Closeout states unsupported console capabilities and concrete evidence needed for a next playable promotion. | ✓ VERIFIED | `docs/verification.md` distinguishes repeatability from hardware accuracy and names admitted original content, rights, profiles, independent A/V/input expectations, bounded progress, real presentation and adopter evidence. It preserves the full Dreamcast goal and next-milestone boundary. |
| 6 | Every failed inventory-validation path records terminal failure evidence and a failure stage. | ✓ VERIFIED | `validate_inventory()` rejects non-object inventory with `ValueError`. The `harness_contract` test drives `tools/check.py` with valid JSON `[]`, then asserts exit 1 and persisted `check.json` fields `outcome: failed` and `failure_stage: inventory`; this control passed in both canonical profiles. |
| 7 | The check and measurement identity covers the complete verification source set, including the installed-consumer recipe. | ✓ VERIFIED | `verification_source_hashes()` includes `tests/consumer/CMakeLists.txt` while excluding Python caches. `measurement_contract` changes that nested recipe and asserts stale passing evidence is rejected; the final CLI check also refused a changed real recipe without writing a measurement report, then accepted the restored source. The source change control passed in both profiles. |

**Score:** 7/7 truths verified.

## Required Artifacts and Key Links

The GSD artifact query passed all 10 declared artifact checks. Manual source tracing confirmed the harness CTest receives the built runner and selected identity even though the static key-link query missed that indirect CMake argument. The remaining declared links passed the query: canonical shell to checker, checker to inventory/validators, workflow to canonical check, and measurement driver to benchmark.

| Artifact flow | Evidence | Status |
|---|---|---|
| Runner → host harness | CMake passes the built runner and identity; tests invoke real guest bytes and verify report/exit agreement. | ✓ WIRED |
| Canonical check → required inventory/JUnit | `scripts/check.sh` delegates to `tools/check.py`; enabled inventory and fresh JUnit are validated before a passing report, and invalid top-level inventory produces persisted failure evidence. | ✓ WIRED |
| CI → local command | Both matrix cells call `sh scripts/check.sh` with their compiler/configuration/sanitizer. | ✓ WIRED |
| Measurement driver → benchmark → native API | The public API executes the fixed loop; state, work and artifact hashes are validated before samples are accepted. | ✓ FLOWING |

## Behavioral Spot-Checks

| Behavior | Command | Result | Status |
|---|---|---|---|
| Release canonical check | `sh scripts/check.sh -DCMAKE_BUILD_TYPE=Release` | Exit 0; all seven required suites passed. | ✓ PASS |
| Debug sanitizer canonical check | `DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` | Exit 0; all seven required suites passed, including instrumented installed consumer; no sanitizer finding. | ✓ PASS |
| Reject non-object inventory evidence and record driver failure | `harness_contract` in each canonical check | Controlled CTest output `[]` makes the driver exit 1 and persist `outcome: failed`, `failure_stage: inventory`; actual CTest regression suite passes. | ✓ PASS |
| Refuse measurement after evidence-source mutation | `measurement_contract` helper controls in each canonical check; separate root CLI controls recorded in the summary | Automated temporary-file source/recipe mutations reject stale check evidence. Separately, the actual CLI refused changed checkout test/consumer recipe files without output; each exact file was restored. | ✓ PASS |

## Requirements Coverage

| Requirement | Status | Evidence |
|---|---|---|
| VERIFY-02 | ✓ SATISFIED | Distinct real guest and controlled host outcomes, corroborated reports, and required negative controls pass in both profiles. |
| CI-01 | ✓ SATISFIED | The workflow has the declared manual gate and distinct two-profile matrix; hosted execution remains unrun. |
| FIT-01 | ✓ SATISFIED | Early/current fit and adoption/qualification boundaries are recorded in `docs/libfuturo-fit.md`. |
| MEASURE-01 | ✓ SATISFIED | Exact-artifact fixed-work samples and separate local stage timings are recorded; closeout limits and promotion evidence are explicit. |

## Anti-Patterns and Human Verification

No unreferenced debt markers, placeholders, empty implementations or console-log-only implementations were found in the reviewed phase files. No human-only check is required for this headless phase.

## Gaps Summary

The malformed-inventory gap is closed: the driver rejects the valid-JSON wrong shape and persists a terminal failed result with the inventory failure stage. Source identity now includes the installed-consumer CMake recipe, and the changed-recipe control rejects stale evidence. Release and isolated Debug sanitizer checks each pass all seven required suites. The regenerated measurement matches current artifact and source hashes; all raw samples validate. The Phase 4 goal is achieved within the selected diagnostic scope; hosted CI and Dreamcast hardware qualification remain unclaimed.

---

_Verified: 2026-11-10T02:53:32Z_  
_Verifier: gsd-verifier_
