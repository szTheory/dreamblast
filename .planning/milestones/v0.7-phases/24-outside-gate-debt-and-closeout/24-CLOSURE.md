---
phase: 24-outside-gate-debt-and-closeout
plan: "08"
recorded: 2026-12-06
---

# Phase 24 closure record

Written by plan 24-08. Every number below was read from a command run in this plan or copied from a record named in the row. Agreement is with an emulator-generated subset and an author-derived model, never hardware accuracy. Measured, inferred and unknown items are labelled.

CLOSURE: QUALIFIED AT FINAL REF 13f2315b8f56e9bfff66e62cdece8afeace7a3a3

Basis for that verdict (the plan's rule): every run executed at FINAL REF with the product-only identity pair and the Core pin holding before and after each run (24-QUAL-RECORD.md); the native lane ran and passed, so no public no-native-observation sentence is needed; the Linux run was executed (not unavailable). Two recorded non-clean results sit inside the verdict and are not hidden: the first sanitizer attempt failed at the fixed tests-stage bound and the second passed with a 3.189 s margin, and Linux run 2 is EXECUTED FAILED (one platform-difference timeout, deferred). The verdict means the exact artifact was qualified by the run table with those results recorded; it does not mean the Linux portable tier passed 52 of 52.

## Core and line stages

Core frozen at `618f5d4eece193a1b18cff6798e3108e0d5c733b`: 3003 lines, API revision 7 (additive: profile id, format enum, max-frame constant; no revision 8), stop 3,500, warning 3,150. `git diff --quiet 618f5d4eece193a1b18cff6798e3108e0d5c733b -- src include` exits 0 at FINAL REF and after every run.

| Stage | Line | Total | Limit |
|---|---|---|---|
| p24-gate | `LINE CHECK p24-gate: WITHIN total=3003 limit=3060` | 3003 | 3060 (phase budget) |
| p24-freeze | `LINE CHECK p24-freeze: WITHIN total=3003 limit=3150` | 3003 | 3150 |
| p24-final | `LINE CHECK p24-final: WITHIN total=3003 limit=3150`; live at FINAL REF `PASS: core_bound record stage=p24-final total=3003 limit=3150 verdict=WITHIN` | 3003 | 3150 |

## Outside gate

`OUTSIDE GATE: PASSED (core delta +47 lines, total 3003, mutants 13/13 killed)` (24-OUTSIDE-GATE.md). The review fix pass added outside checks (the outside group now prints 1337 checks, was 879) without a Core edit or a new mutant row (45 of 45 retained).

## Debt counts

24-DISPOSITION.md: 15 rows (the 14 carried findings: 1 fixed, 9 accepted, 4 deferred; plus the Linux run 2 row `LINUX2-holly_mutation_lane`, deferred). Totals: 1 fixed, 9 accepted, 5 deferred. Every row has an owner and trigger where deferred.

## Requirement evidence map

| Requirement | Evidence line | Source | Mark |
|---|---|---|---|
| OUT-01 video.s run under the video profile with declared rules | `OUTSIDE GATE: PASSED (core delta +47 lines, total 3003, mutants 13/13 killed)`; `tools/outside_video.py run` passes in the Release full check as `outside_video_run`; independent model suite `outside_video_model` passes in every run | 24-OUTSIDE-GATE.md, 24-QUAL-RECORD.md runs 1 to 3 | marked |
| QUAL-17 Core within 3,500 with warning at 90 percent, API revision stated | `PASS: core_bound record stage=p24-final total=3003 limit=3150 verdict=WITHIN` validated live at FINAL REF; API revision 7 stated above | 24-LINE-RECORD.md "FINAL REF re-validation" | marked |
| QUAL-18 canonical check runs the Holly suites and mutation lane in the portable tier and the video guest and outside run in the local-toolchain tier, cheap checks first, mutants concurrent, costs recorded | Release full and sanitizer full reports: outcome passed, tier full, 52 portable and 21 local-toolchain suites, stage order configure, build, inventory, tests-portable, tests-local, evidence; costs in the run table and below | 24-QUAL-RECORD.md runs 2 and 3b, final reports | marked |
| QUAL-19 carried debt triaged; one Linux portable run at the final reference covered or recorded unavailable | every carried finding has one disposition (24-DISPOSITION.md); `LINUX RUN 2: EXECUTED FAILED`, one failing suite classified (platform difference) and dispositioned (`LINUX2-holly_mutation_lane`, deferred); check-record JSON agrees | 24-LINUX-RUN.md Run 2, 24-DISPOSITION.md | marked (the plan's rule for an executed failed run with every failure classified and dispositioned); see the owner decision below |
| QUAL-20 final qualification, review, verification, integration audit, local archive | all runs of this record passed or were recorded; independent review and fix pass done (24-REVIEW.md, 24-REVIEW-FIX.md); phase verification, integration audit and archive are the orchestrator's steps | this record | NOT marked by this plan (follows the orchestrator's integration audit) |

## Costs (measured, from the FINAL REF reports; no estimate)

| Run | Suites | Check total (report) | Portable tier | Local-toolchain tier | Five slowest | `tests_timeout_seconds` |
|---|---|---|---|---|---|---|
| clean-clone portable | 52 | 94.656 s | 84.680 s | n/a | holly_mutation_lane 16.178, measurement_contract 10.880, installed_consumer 6.951, float_mutation_lane 5.893, serial_mutation_lane 4.525 | 180 |
| Release full | 73 (52 + 21) | 99.256 s | 78.149 s | 13.593 s | holly_mutation_lane 14.486, measurement_contract 9.414, installed_consumer 7.180, float_mutation_lane 5.968, serial_mutation_lane 4.130 | 180 |
| Sanitizer full (Clang, Debug), attempt 2 | 73 (52 + 21) | 287.856 s | 176.784 s (stage 176.811 s, margin 3.189 s) | 109.504 s | video_guest_contract 80.287, holly_state 45.307, installed_consumer 43.226, holly_mutation_lane 13.530, integer_vectors 10.941 | 180 |
| Sanitizer full, attempt 1 (failed) | 41 of 52 passed | 185.494 s | stopped at the 180 s bound | not reached | holly_state 49.32, installed_consumer 47.53 | 180 |
| Linux container (portable, linux/amd64 translated) | 52 (51 passed, 1 timeout) | 318.314 s elapsed (record) | tests stage 285.111 s | n/a | holly_mutation_lane 60.038 (timeout), float_mutation_lane 48.381, paced_mutation_lane 31.770, installed_consumer 24.825, measurement_contract 23.511 | 600 |
| Native paced lane | n/a | positive 2.7 s, controls 2.8 s, qualification about 1 s (tool-reported) | n/a | n/a | n/a | n/a |

Delivery wait: not measured (no value supplied).

The public guide's two full-check cost figures were measured on the earlier tree and are marked as historical there (the sentence added before FINAL REF); the figures above are the exact-artifact figures. The sanitizer stage margin shrank from about 8 percent (165.735 s, earlier tree) to 1.8 percent (176.811 s); inferred, not isolated: the larger Holly state suite plus host load.

## Native lane

`PASS: paced qualification release=0ba1670186d748ccbad2674643e0ded9 sanitizer=fcd834cd1db04a66b1f952d79d96a28a native=8b2577bb501e46949bf6138bd6f3146d own-window=unavailable`. Ran last, background only, a directly started executable, no window activation and no focus. The preflight was AVAILABLE and the final lane passed, so there is no `NATIVE DISCREPANCY`. The public text (README and verification guide) says the paced-native observation passed on the final artifact; that now holds. The own-window keyboard and reset lanes were not run and stay unqualified, as the public text says.

## Not claimed

Hardware accuracy and physical hardware; the older 216-byte and 484-byte native lanes and own-window key delivery on the final artifact; Linux sanitizer or local-toolchain tier; native arm64 Linux; the hardware meaning of the video.s register writes (a research observation; only the declared acceptance rules are tested); hosted CI; LaunchServices delivery; signing and notarization. The Linux portable tier did not fully pass at FINAL REF (51 of 52).

## Deviations from the plan

1. One public file changed before FINAL REF: a sentence in the "Check costs" section of `docs/verification.md` marking the two full-check cost figures as measured on an earlier tree (the plan allows public text changes before FINAL REF; the count sweep found no stale count, only stale cost figures). The evidence contract test passed after the edit.
2. Sanitizer attempt 1 failed at the fixed 180 s tests-stage bound (41 of 52 suites passed) and was retried once after waiting for a stricter load threshold (4.5 against the plan's 6.0). The retry passed. Attempts and figures are recorded in 24-QUAL-RECORD.md; no bound was widened.
3. Linux run 2 was not retried: the failure is a deterministic per-test bound overrun on the translated tier (inferred from native versus translated ratios), and the plan allows a retry only for `docker_daemon_unavailable`.
4. The first pre-run load samples for the clean clone and Release runs were not gated on a load threshold (only the sanitizer and Linux runs were, as the plan says).
5. The qualification files named `release-*` and `sanitizer-*` in `build-p24-evidence` are earlier, pre-review-fix figures kept from plan 24-05; this plan's files carry the `final-` prefix.

## Owner decisions

OWNER DECISION NEEDED: Linux run 2 is EXECUTED FAILED on one suite, `holly_mutation_lane`, which exceeds its 60 s per-test bound under amd64 translation (14.486 s natively). Choose: accept the deferred row (trigger: a native amd64 runner), or authorise a measured per-test bound change for the translated tier, which is a CMake edit, a new FINAL REF and a full rerun. QUAL-19 is marked on the plan's rule (failure classified and dispositioned); the owner may reopen it.

OWNER DECISION NEEDED: the sanitizer full check passes with a 3.189 s margin on the 180 s tests-stage bound and failed once at this ref on a moderately loaded host; the same bound was exceeded earlier in plan 24-05. Choose: accept, or authorise a measured bound change (new FINAL REF and full rerun). No change was made.

## Owed orchestrator steps (not claimed by this plan)

Phase verification; refresh of the stale Phase 22 and 23 verification fingerprints with a dated regression note (fresh retained regression evidence is the Release, sanitizer and clean-clone runs above); milestone audit with the integration checker; QUAL-20 marking after that audit; local archive; state and roadmap progress. STATE.md and ROADMAP.md were left untouched by this plan.

OWNER DECISION RECORDED 2026-12-05: Linux run 2 deferred row accepted (QUAL-19 stays closed; no Linux pass claimed); sanitizer stage margin accepted as recorded; no bound changed.
