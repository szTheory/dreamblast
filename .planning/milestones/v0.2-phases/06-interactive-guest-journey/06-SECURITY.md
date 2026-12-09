---
phase: 06
status: secured
audited: 2026-11-10
threats_open: 0
---
# Phase 6 security audit

Independent gsd-security-auditor result: SECURED. All thirteen declared rows
were reconciled against the implementation and the two passing canonical
reports at the implementation handoff. The auditor independently recomputed
all 33 verification-source digests in each report; none was stale.

| Threat | Evidence |
|---|---|
| T-06-01 | Maple physical spans, alignment, exact descriptor/function and overlap are checked before response/status commit; malformed request matrix checks unchanged state. |
| T-06-02 | Audio frame/capacity/counter preflight, subtraction-based sound span checks and bounded CPU retirement; maximum and over-limit calls exercised. |
| T-06-03 | Scene-only owned sound allocation, full span resolution, zero/reset, validated voice span and copied output; reset/isolation checks. |
| T-06-04 | Exact AICA tuple and candidate rollback; active changes restricted to direct send; independent literal sample/refusal vectors. |
| T-06-05 | Strict API/profile/build validation, stale/boolean/foreign controls and installed revision assertion. |
| T-06-06 | Replacement validated before initialization/copy; reset restores owned image; copied input and two-instance replay. |
| T-06-07 | Inherited accepted native-pointer precondition: valid aligned disjoint spans and serialized calls. No new process-sandbox claim. |
| T-06-08 | Named device stops/fault addresses before retirement, unchanged-state sentinels and reproducible diagnostics. |
| T-06-09 | Duplicate/non-finite rejection, exact recursive types/inventory before canonical pin, provenance and rights alteration controls. |
| T-06-10 | read(max+1) before decode/hash/regex, word/image caps, bounded native binary read and subprocess deadlines. |
| T-06-11 | Actual regenerated binary, independent words/hash and literal semantic negatives, cause mutations and matching positive controls. |
| T-06-12 | Per-item local-use/pending-redistribution policy, public provenance and exact required suite evidence. |
| T-06-SC | Only local C/Python tests and standard-library imports; no fetched or installed dependency. |

Source anchors: src/dreamblast.c (db_submit_input, db_advance_audio,
maple_start, AICA validation/write path and db_run); tests/test_interactive_devices.c;
tests/test_interactive_fixture.py; tools/encode_interactive_fixture.py;
tools/verification.py; tests/test_harness.py; tests/test_measure.py;
tests/consumer/main.c; tests/required-suites.json.

The original audit disclosed an unexecuted near-maximum audio counter branch.
The subsequent private same-source audio_counter_boundary suite closes that
coverage gap without a public setter. Review also found a diagnostic-profile
fault classification regression; its scene guard fix and public-API regression
are recorded in 06-REVIEW-FIXES.md. Final Release and isolated Debug ASan/UBSan
reports execute all twelve required suites after these changes. Independent
phase verification checks their current source binding. No unregistered threat,
new accepted risk, dependency, publication or hardware qualification is added.
