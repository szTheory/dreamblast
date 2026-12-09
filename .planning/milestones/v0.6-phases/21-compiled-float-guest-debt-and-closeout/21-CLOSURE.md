# Phase 21 Closure Record

Written by plan 21-07. Every number below was read from a command run in this plan or copied from a record named in the row. FINAL REF is `f747044f7d288b82e22e87d041c3a6c43581a8c6`; every run executed there, with the product-file identity pair holding before and after each run (see 21-QUAL-RECORD.md). Agreement is with an emulator-generated subset and an author-derived model, never hardware accuracy. The Core is frozen at `2c2a565dfcadc4509a750e5ecc3717c85d676c97` (2767 lines).

> The current closure is the section "Closure at FINAL REF 3" below. Everything from the heading "Requirement evidence" down is the plan 21-07 closure at FINAL REF 1 (`f747044f7d288b82e22e87d041c3a6c43581a8c6`). It is superseded and kept as history; its numbers are not evidence for the current tree.

## Closure at FINAL REF 3 (plan 21-09, current)

FINAL REF 3 is `8be14160602a58af1c4a1b777a1dbdf3f64f62e2`; every run executed there with the product-file identity pair and the Core pin holding before and after each run (21-QUAL-RECORD.md, section "Re-qualification at FINAL REF 3"). Core frozen at `2c2a565dfcadc4509a750e5ecc3717c85d676c97` (2767 of 3150, API revision 6). The only product file that differs from FINAL REF 2 is tests/test_harness.py (hermetic fix `f91768ad43f96c8f030bb4000ec2ac95e02614df`, 21-LINUX-FIX.md). Agreement is with an emulator-generated subset and an author-derived model, never hardware accuracy.

### Requirement evidence at FINAL REF 3

| Requirement | Plan | Artifact | Command | Observed result |
|---|---|---|---|---|
| GUEST-02 widened compiled float guest | 21-03, 21-04, 21-06, 21-09 | compiled float guest, consumer, guest tool | Release full check (`build-p21c-release`); `release-float-controls.json` | `PASS: float_guest_contract installed relocated controls=16/16`; `PASS: float_guest provenance controls=35`; `PASS: float admission`; 24 observations in both full checks; installed and relocated journeys carry the Release identity `dreamblast-a35c9fc9...`; vector lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected` |
| GUEST-03 bounded outside float program search | 21-05 | 21-OUTSIDE-SEARCH.md | search record | `SEARCH RESULT: none found, search bounded and not exhaustive`; `GUEST-03 STATUS: RECORDED`; unchanged, not re-run |
| QUAL-13 Core bound and API revision | 21-02, 21-06, 21-07, 21-09 | 21-FREEZE.md, 21-LINE-RECORD.md | `python3 -I tests/test_core_bound.py --record ... --stage p21-final --live` at FINAL REF 3 | `PASS: core_bound record stage=p21-final total=2767 limit=3150 verdict=WITHIN`; LINE CHECK p21-final: WITHIN total=2767 limit=3150; `LINE CHECK p21-freeze: WITHIN total=2767 limit=3150`; API revision 6; `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py` exits 0 |
| QUAL-14 portable float tests first, costs, order, float block | 21-06, 21-07, 21-09 | tools/check.py report | Release and sanitizer full checks | both reports: outcome passed, tier full, 64 suites, stage order configure, build, inventory, tests-portable, tests-local, evidence, `tests_timeout_seconds` 180, ledger pin 486 entries, 24-observation float block; `PASS: float_mutation_lane baseline=pass killed=29/29 self-controls=8/8` in the portable tier; costs below |
| QUAL-15 deferred findings triaged; Linux and throughput suites covered; one Linux portable run at HEAD | 21-01, 21-06, 21-07, 21-08, 21-09 | 21-DISPOSITION.md, 21-LINUX-RUN.md, tests/required-suites.json | disposition check; registration check; four Linux runs | 19 dispositions: 12 fixed, 3 accepted, 4 deferred; `linux_portable_contract` and `throughput_contract` registered and passing in the clean-clone, Release, sanitizer and Linux runs; the run at the final tree executed 47 of 47 portable suites and every one passed (four-run table) |
| QUAL-16 exact-artifact qualification and costs | 21-09 | 21-QUAL-RECORD.md | the run table | clean clone 47 of 47; Release 64 of 64; sanitizer 64 of 64; host harness proof with the Linux bound exported; float lane and integer judge hash on the Release binaries; Linux run 4 executed and passed; native lane executed and passed; `QUAL RECORD: COMPLETE` |

### QUAL-15 four-run table

| Run | Reference | Outcome | Source |
|---|---|---|---|
| LINUX RUN 1 | `dc91c22ba3d82c2cef24b4f3d4ed6b088934b38a` (earlier reference) | `LINUX RUN 1: EXECUTED FAILED` (45 suites: 44 passed, 1 failed, a test defect fixed afterwards); `GATE VERDICT: PASSED-AFTER-FIX` | 21-LINUX-RUN.md |
| LINUX RUN 2 | FINAL REF 1 `f747044f7d288b82e22e87d041c3a6c43581a8c6` | UNAVAILABLE (`invalid_runtime_evidence`, fixed 180 s test-stage bound reached); superseded | 21-LINUX-RUN.md |
| LINUX RUN 3 | FINAL REF 2 `4cf40a92ce1734a025669b3744ac1ea90306bef7` | EXECUTED FAILED (`harness_contract`, test defect: inherited 600 s Linux bound); fixed in f91768ad; superseded | 21-LINUX-RUN.md, 21-LINUX-FIX.md |
| LINUX RUN 4 | FINAL REF 3 `8be14160602a58af1c4a1b777a1dbdf3f64f62e2` | `LINUX RUN 4: EXECUTED PASSED`: 47 executed, 47 passed; check-record `{"check_outcome": "passed", "junit": {"errors": 0, "failures": 0, "skipped": 0, "tests": 47}, "status": "executed"}` | 21-LINUX-RUN.md |

Derivation by the plan's table: LINUX RUN 4 EXECUTED PASSED gives SATISFIED. The run at the final tree executed every portable suite and passed, which also covers the run 1 and run 3 defects that were fixed (the run 1 mutant-text defect and the run 3 inherited-variable defect did not recur; the float mutation lane and `harness_contract` passed on Linux).

QUAL-15: SATISFIED. Linux run 4 at FINAL REF 3 executed all 47 portable suites and passed them all (portable tier only, linux/amd64 translated container on an arm64 host).

### Roadmap criteria at FINAL REF 3

| ROADMAP criterion | Evidence | Result |
|---|---|---|
| 1. Widened compiled float guest identical across split budgets, reset and two instances; wrong-value, wrong-rounding and refused-profile controls fail; folding and contraction cannot pass | Release float block, `release-float-controls.json` | passed: 16 of 16 controls, provenance controls=35, 24 observations in both full checks |
| 2. Bounded outside float program search recorded | 21-OUTSIDE-SEARCH.md | `SEARCH RESULT: none found, search bounded and not exhaustive`; nothing admitted |
| 3. Core line count against the 3,150 stop with API revision 6; float suites in the portable tier | p21-final line, reports | 2767 of 3150; the float suites ran in the 47 portable suites of every run, including Linux; passed |
| 4. Deferred findings triaged; two untested suites covered; one Linux portable run at HEAD covered or recorded unavailable | 21-DISPOSITION.md, 21-LINUX-RUN.md | triage complete; both suites registered and passing; Linux run 4 executed and passed at the final tree: satisfied |
| 5. Exact-artifact qualification with costs; vector lane and float guest on the same artifact; native lane in the background | 21-QUAL-RECORD.md | clean clone, Release, sanitizer, vector lane, float guest, Linux and native lane passed; costs recorded; the record reads COMPLETE |

### Costs at FINAL REF 3 (as measured; no estimate)

| Run | Suites | Check total (report) | Portable tier | Local-toolchain tier | Five slowest | `tests_timeout_seconds` |
|---|---|---|---|---|---|---|
| clean-clone portable | 47 | 53.672 s | 48.384 s | n/a | measurement_contract 7.144, float_mutation_lane 4.560, installed_consumer 3.870, host_driver_contract 3.861, serial_mutation_lane 3.538 | 180 |
| Release full | 64 | 62.35 s | 49.439 s | 7.279 s | measurement_contract 7.185, float_mutation_lane 4.505, installed_consumer 4.451, host_driver_contract 3.849, serial_mutation_lane 3.518 | 180 |
| Sanitizer full (Clang, Debug) | 64 | 98.909 s | 66.944 s | 27.549 s | integer_vectors 11.204, measurement_contract 7.350, installed_consumer 6.135, float_mutation_lane 4.520, host_driver_contract 3.822 | 180 |
| Linux container (portable, linux/amd64 translated) | 47 | 222.689 s elapsed (record) | 193.232 s | n/a | float_mutation_lane 40.167, paced_mutation_lane 26.539, installed_consumer 23.567, measurement_contract 20.087, serial_mutation_lane 19.633 | 600 |

Stage seconds, Release: configure 0.475, build 4.564, inventory 0.010, tests-portable 49.458, tests-local 7.292, evidence 0.222. Sanitizer: configure 0.435, build 3.393, inventory 0.010, tests-portable 66.964, tests-local 27.561, evidence 0.229. Clean clone: configure 0.488, build 4.729, inventory 0.010, tests 48.405, evidence 0.003. Linux run 4 container stages: configure 1.48, build 25.46, inventory 0.06, tests 193.35 (bound 600), evidence 0.01; host load before the run 4.03 4.14 4.96 (first sample 4.03, quiet at once), after the run 5.17 4.80 5.06. Host harness proof with the variable exported: 1 s; unset: 2 s. Native lane (tool-reported): positive 3.5 s, controls 3.7 s, qualification about 1 s. `delivery wait: not measured` (no value was supplied).

### Unqualified and open items

Not claimed: hardware accuracy and physical hardware; double precision, FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS; float exception traps and enable bits; the open rules (flush order resting on one worked example, cause and flag bits never set by arithmetic, 8-byte pair alignment not confirmed by manual text, status-register loads resting on hand-derived literals); any outside float program (the one search found none, its queries and candidates were not retained); hosted CI; native arm64 Linux; LaunchServices delivery; signing and notarization. The Linux run covers the portable tier only (no Linux sanitizer, no local-toolchain tier). The four deferred triage findings are held with owner and trigger in 21-DISPOSITION.md. Review findings declined by instruction, owner project owner: IN-02 (static form coverage), IN-04 (the edited pin history), IN-05 (the per-scratch first-attempt guard). The public Linux wording states that the final-source result is not part of the statement, so no public file claims a Linux pass for this tree.

### Deviations

1. None in the plan sequence: every run passed first time and none was retried. No public file changed (the count sweep found no stale count and the Linux wording was already true for every outcome).
2. The Phase 20 validation and security audit records written in plan 21-01 are `method: manual`: the audit skills spawn agents the executor cannot start, so those records cite recorded closure results and re-ran no suite.
3. Every 21-07 and 21-08 record, hash and native record is superseded for this tree; this plan's records replace them. The hermetic fix commit `f91768ad43f96c8f030bb4000ec2ac95e02614df` (21-LINUX-FIX.md) is the only product difference from FINAL REF 2. The native lane's hashed inputs include `tools/check_paced_host.py`, which an earlier plan edited; its hash in this run's record, `4c6fb4bb...`, equals `shasum -a 256 tools/check_paced_host.py`.
4. The build identity names the frozen Core and equals FINAL REF 1's and FINAL REF 2's; runs are tied by run_id, p21c directories and the product pair.
5. FINAL REF 3 is the commit before the planning commit that recorded it; identity is measured over product files only, so the later planning commits do not matter.
6. Wall seconds are epoch differences rounded to whole seconds; report seconds are used in the tables.

### Workflow steps left to the orchestrator (not claimed)

Independent review, phase verification, the security audit, the integration audit, local archive and the local annotated tag are run by the orchestrator next. This plan claims none of them.

### Verdict

PHASE 21 EVIDENCE VERDICT: PASSED

## Closure at FINAL REF 2 (plan 21-08, superseded by the closure at FINAL REF 3)

> This is the plan 21-08 closure at FINAL REF 2. It is superseded (tests/test_harness.py changed afterwards, commit f91768ad43f96c8f030bb4000ec2ac95e02614df) and kept as history; its numbers are not evidence for the current tree.

FINAL REF 2 is `4cf40a92ce1734a025669b3744ac1ea90306bef7`; every run executed there with the product-file identity pair and the Core pin holding before and after each run (21-QUAL-RECORD.md, section "Re-qualification at FINAL REF 2"). Core frozen at `2c2a565dfcadc4509a750e5ecc3717c85d676c97` (2767 of 3150, API revision 6). Agreement is with an emulator-generated subset and an author-derived model, never hardware accuracy.

### Requirement evidence at FINAL REF 2

| Requirement | Plan | Artifact | Command | Observed result |
|---|---|---|---|---|
| GUEST-02 widened compiled float guest | 21-03, 21-04, 21-06, 21-08 | compiled float guest, consumer, guest tool | Release full check (`build-p21b-release`); `release-float-controls.json` | `PASS: float_guest_contract installed relocated controls=16/16`; `PASS: float_guest provenance controls=35`; `PASS: float admission`; 24 observations, `controls_sha256` `2cf585fc...` equal to the hash of the copy; installed and relocated journeys carry the Release identity; vector lane `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected` |
| GUEST-03 bounded outside float program search | 21-05 | 21-OUTSIDE-SEARCH.md | search record | `SEARCH RESULT: none found, search bounded and not exhaustive`; `GUEST-03 STATUS: RECORDED`; unchanged, not re-run |
| QUAL-13 Core bound and API revision | 21-02, 21-06, 21-07, 21-08 | 21-FREEZE.md, 21-LINE-RECORD.md | `python3 -I tests/test_core_bound.py --record ... --stage p21-final --live` at FINAL REF 2 | `PASS: core_bound record stage=p21-final total=2767 limit=3150 verdict=WITHIN`; LINE CHECK p21-final: WITHIN total=2767 limit=3150; `LINE CHECK p21-freeze: WITHIN total=2767 limit=3150`; API revision 6; `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py` exits 0 |
| QUAL-14 portable float tests first, costs, order, float block | 21-06, 21-07, 21-08 | tools/check.py report | Release and sanitizer full checks | both reports: outcome passed, tier full, 64 suites, stage order configure, build, inventory, tests-portable, tests-local, evidence, `tests_timeout_seconds` 180, ledger pin 486 entries, 24-observation float block; `PASS: float_mutation_lane baseline=pass killed=29/29 self-controls=8/8` in the portable tier; costs below |
| QUAL-15 deferred findings triaged; Linux and throughput suites covered; one Linux portable run at HEAD | 21-01, 21-06, 21-07, 21-08 | 21-DISPOSITION.md, 21-LINUX-RUN.md, tests/required-suites.json | disposition check; registration check; three Linux runs | 19 dispositions: 12 fixed, 3 accepted, 4 deferred; `linux_portable_contract` and `throughput_contract` registered and passing in the Release, sanitizer and clean-clone runs; the run at the final tree executed and one suite failed (three-run table) |
| QUAL-16 exact-artifact qualification and costs | 21-08 | 21-QUAL-RECORD.md | the run table | clean clone 47 of 47; Release 64 of 64; sanitizer 64 of 64; float lane and integer judge hash on the Release binaries; native lane executed and passed; Linux run 3 executed with one failed suite; `QUAL RECORD: INCOMPLETE` because that run failed |

### QUAL-15 three-run table

| Run | Reference | Outcome | Source |
|---|---|---|---|
| LINUX RUN 1 | `dc91c22ba3d82c2cef24b4f3d4ed6b088934b38a` (earlier reference) | `LINUX RUN 1: EXECUTED FAILED` (45 suites: 44 passed, 1 failed, a test defect fixed afterwards); `GATE VERDICT: PASSED-AFTER-FIX` | 21-LINUX-RUN.md |
| LINUX RUN 2 | FINAL REF 1 `f747044f7d288b82e22e87d041c3a6c43581a8c6` | UNAVAILABLE (`invalid_runtime_evidence`, fixed 180 s test-stage bound reached); superseded | 21-LINUX-RUN.md |
| LINUX RUN 3 | FINAL REF 2 `4cf40a92ce1734a025669b3744ac1ea90306bef7` | `LINUX RUN 3: EXECUTED FAILED`: 47 executed, 46 passed, 1 failed (`harness_contract`, test defect: it asserts the default 180 s bound but the Linux route exports 600 s); check-record `{"check_outcome": "failed", "junit": {"errors": 0, "failures": 1, "skipped": 0, "tests": 47}, "status": "executed"}`; the earlier run 1 mutant-text defect did not recur and the float mutation lane passed on Linux | 21-LINUX-RUN.md |

Derivation by the plan's table: LINUX RUN 3 EXECUTED FAILED gives OPEN with the classified failure. The explicit test-stage bound worked as designed (tests stage 179.59 s of 600 s); the failure is a test that was never exercised under the Linux route's own bound. Not retried, no tracked file edited; the fix is a new plan with a new final reference.

SUPERSEDED QUAL-15 2: OPEN. Classified failure: `harness_contract` (tests/test_harness.py line 257) failed on Linux because the test asserts the default 180 second tests-stage bound while the Linux route exports `DREAMBLAST_TESTS_TIMEOUT_SECONDS=600` into the container and the in-process check reads it; test defect, not a Core defect and not a platform difference of the product. Next actor: project owner, through a fix plan that isolates that test from the inherited variable, a new final reference and a repeat of the evidence sequence (REQUIREMENTS.md is not changed).

### Roadmap criteria at FINAL REF 2

| ROADMAP criterion | Evidence | Result |
|---|---|---|
| 1. Widened compiled float guest identical across split budgets, reset and two instances; wrong-value, wrong-rounding and refused-profile controls fail; folding and contraction cannot pass | Release float block, `release-float-controls.json` | passed: 16 of 16 controls, provenance controls=35, 24 observations in both full checks |
| 2. Bounded outside float program search recorded | 21-OUTSIDE-SEARCH.md | `SEARCH RESULT: none found, search bounded and not exhaustive`; nothing admitted |
| 3. Core line count against the 3,150 stop with API revision 6; float suites in the portable tier | p21-final line, reports | 2767 of 3150; the float suites ran in the 47 portable suites of every run; passed |
| 4. Deferred findings triaged; two untested suites covered; one Linux portable run at HEAD covered or recorded unavailable | 21-DISPOSITION.md, 21-LINUX-RUN.md | triage complete and both suites registered and passing; the Linux run at the final tree executed and failed one suite (test defect), so the criterion is not satisfied: QUAL-15 OPEN |
| 5. Exact-artifact qualification with costs; vector lane and float guest on the same artifact; native lane in the background | 21-QUAL-RECORD.md | clean clone, Release, sanitizer, vector lane, float guest and native lane passed; costs recorded; the record reads INCOMPLETE because of the Linux failure |

### Costs at FINAL REF 2 (as measured; no estimate)

| Run | Suites | Check total (report) | Portable tier | Local-toolchain tier | Five slowest | `tests_timeout_seconds` |
|---|---|---|---|---|---|---|
| clean-clone portable | 47 | 56.532 s | 51.021 s | n/a | measurement_contract 7.695, float_mutation_lane 4.944, installed_consumer 4.095, serial_mutation_lane 3.921, host_driver_contract 3.811 | 180 |
| Release full | 64 | 65.959 s | 51.948 s | 7.989 s | measurement_contract 7.680, float_mutation_lane 4.888, installed_consumer 4.815, serial_mutation_lane 3.859, host_driver_contract 3.812 | 180 |
| Sanitizer full (Clang, Debug) | 64 | 102.956 s | 69.863 s | 28.287 s | integer_vectors 11.325, measurement_contract 7.740, installed_consumer 6.876, float_mutation_lane 4.890, float_vectors 4.138 | 180 |

Stage seconds, Release: configure 0.499, build 4.883, inventory 0.009, tests-portable 51.969, tests-local 8.003, evidence 0.253. Sanitizer: configure 0.495, build 3.676, inventory 0.012, tests-portable 69.885, tests-local 28.3, evidence 0.241. Clean clone: configure 0.474, build 4.967, inventory 0.009, tests 51.042, evidence 0.004. Linux run 3: 206.604 s elapsed; container stages configure 1.37, build 23.55, inventory 0.05, tests 179.59 (bound 600), total 204.606; host load before the run 4.86 6.48 6.56 after a quiet sample at 5.02 (samples 7.18, 6.25, 5.02), after the run 4.67 5.40 6.05. Native lane: positive 2.7 s, controls 2.8 s, qualification under one second (tool-reported). `delivery wait: not measured` (no value was supplied).

### Unqualified and open items

Not claimed: hardware accuracy and physical hardware; double precision, FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS; float exception traps and enable bits; the open rules (flush order resting on one worked example, cause and flag bits never set by arithmetic, 8-byte pair alignment not confirmed by manual text, status-register loads resting on hand-derived literals); any outside float program (the one search found none, its queries and candidates were not retained); hosted CI; native arm64 Linux; LaunchServices delivery; signing and notarization. The Linux run covers the portable tier only, and no Linux run has completed with every portable suite passing on the final tree (QUAL-15 OPEN). The four deferred triage findings are held with owner and trigger in 21-DISPOSITION.md. Review findings declined by instruction, owner project owner: IN-02 (static form coverage), IN-04 (the edited pin history), IN-05 (the per-scratch first-attempt guard). The public Linux wording states that the final-source result is not part of the statement, so no public file claims a Linux pass or a Linux failure for this tree.

### Deviations

1. Linux run 3 executed and failed one suite (`harness_contract`, test defect). Classified, not retried, not hidden; no tracked file was edited after FINAL REF 2 (an edit would invalidate the evidence). The plan's table turns this into QUAL-15 OPEN and the verdict STOPPED.
2. The Phase 20 validation and security audit records written in plan 21-01 are `method: manual`: the audit skills spawn agents the executor cannot start, so those records cite recorded closure results and re-ran no suite.
3. Every 21-07 record, hash and native record is superseded for this tree; this plan's records replace them. The native lane's hashed inputs include `tools/check_paced_host.py`, which an earlier plan edited; its hash in this run's record, `4c6fb4bb...`, equals `shasum -a 256 tools/check_paced_host.py`.
4. The public count sweep found no stale count; only the Linux wording changed (before FINAL REF 2). The build identity names the frozen Core and equals FINAL REF 1's; runs are tied by run_id, p21b directories and the product pair.
5. Wall seconds are epoch differences rounded to whole seconds; report seconds are used in the tables.

### Workflow steps left to the orchestrator (not claimed)

Independent review, phase verification, the security audit, the integration audit, local archive and the local annotated tag are run by the orchestrator next. This plan claims none of them. The fix plan for the Linux test defect is a new gap-closure plan and a new final reference.

### Verdict

SUPERSEDED VERDICT 2: STOPPED

## Requirement evidence

| Requirement | Plan | Artifact | Command | Observed result |
|---|---|---|---|---|
| GUEST-02 widened compiled float guest with independent controls | 21-03, 21-04, 21-06 | compiled float guest, consumer, guest tool, literals | Release full check (64 suites incl. `float_guest_contract`, `float_guest_provenance`, `float_guest_admission`); `release-float-controls.json` | 804-byte image using all sixteen forms; 21 result words and four tiles equal the exact-rational model literals (retired=4710); determinism: 183 split budgets, reset and two staggered instances, both lanes; sixteen failing controls (eight per lane, each with its own exit code and reason, e.g. `CONTROL float installed-wrong-ulp reason=semantic_mismatch exit=77`, `installed-diagnostic-load reason=profile_refused exit=76`, `installed-unsupported reason=unsupported_instruction exit=75`) and `PASS: float_guest_contract installed relocated controls=16/16`; `PASS: float_guest provenance controls=25`; Release report float block with 24 observations, `controls_sha256` equal to the hash of the copied controls file; installed and relocated journeys carry the Release build identity |
| GUEST-03 bounded search for an outside float program | 21-05 | 21-OUTSIDE-SEARCH.md, one public paragraph | search record | `SEARCH RESULT: none found, search bounded and not exhaustive`; `GUEST-03 STATUS: RECORDED`; nothing fetched, admitted or committed; the eight queries and candidate names were not retained by the earlier session and are not reconstructed |
| QUAL-13 Core bound and API revision | 21-02, 21-06, 21-07 | 21-FREEZE.md, 21-LINE-RECORD.md, tests/test_core_bound.py | `python3 -I tests/test_core_bound.py --record ... --stage p21-final --live` at FINAL REF | `CORE FREEZE: commit=2c2a565dfcadc4509a750e5ecc3717c85d676c97 lines=2767 api_revision=6 stop=3150 warn=2835`; `LINE CHECK p21-freeze: WITHIN total=2767 limit=3150`; `LINE CHECK p21-final: WITHIN total=2767 limit=3150`; `PASS: core_bound record stage=p21-final total=2767 limit=3150 verdict=WITHIN`; public API revision 6; `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py` exits 0 |
| QUAL-14 portable float tests first, costs, order, float block | 21-06, 21-07 | tools/check.py report, 21-ORDER-PROBE.md | the Release and sanitizer full checks | `ORDER MECHANISM: two-invocations`; inventory 64 suites (47 portable, 17 local-toolchain) from policy arrays; the float contract, literals, pins and mutation lane (`PASS: float_mutation_lane baseline=pass killed=29/29 self-controls=8/8`) run in the portable tier; both full reports carry `suite_order`, the cost table and the 24-observation float block; cost tables in the costs section below |
| QUAL-15 deferred findings triaged; Linux and throughput suites covered; one Linux portable run at HEAD | 21-01, 21-06, 21-07 | 21-DISPOSITION.md, 21-LINUX-RUN.md, tests/required-suites.json | disposition check; registration check; two Linux runs | 19 dispositions: 12 fixed, 3 accepted, 4 deferred (none still planned); `linux_portable_contract` and `throughput_contract` registered in the required and portable arrays and passed in the Release and sanitizer full checks and in the clean-clone portable check; two-run table below |
| QUAL-16 exact-artifact qualification and costs | 21-07 | 21-QUAL-RECORD.md | the run table | clean-clone portable 47 of 47; Release 64 of 64; sanitizer 64 of 64; float lane and integer judge on the Release binaries; native lane executed and passed; second Linux run unavailable; costs recorded as measured; independent review, verification, audits, archive and tag remain with the orchestrator |

### QUAL-15 two-run table

| Run | Reference | Outcome | Source |
|---|---|---|---|
| LINUX RUN 1 | `dc91c22ba3d82c2cef24b4f3d4ed6b088934b38a` (earlier reference, plan 21-01) | `LINUX RUN 1: EXECUTED FAILED` (45 suites: 44 passed, 1 failed, a test defect fixed afterwards); `GATE VERDICT: PASSED-AFTER-FIX` | 21-LINUX-RUN.md |
| LINUX RUN 2 | FINAL REF `f747044f7d288b82e22e87d041c3a6c43581a8c6` | `LINUX RUN 2: UNAVAILABLE` (reason code `invalid_runtime_evidence`): the in-container tests stage reached its 180 s bound with no ctest report, 212.772 s elapsed | 21-LINUX-RUN.md |

Derivation by the plan's table: run 2 UNAVAILABLE gives OPEN, whatever run 1 was, because no executed run exists at the final tree; run 1 was an executed run at an earlier reference and is not a run at HEAD.

SUPERSEDED QUAL-15 1: OPEN. Reason: the second Linux portable run at the final reference produced no suite results (`invalid_runtime_evidence`; the check's tests stage hit its 180 s bound inside the translated container, most likely because the bound is too tight for 47 suites on a loaded host, inferred and not reproduced). Next actor: project owner, through a fix plan that raises or parameterizes that bound, a new final reference and a rerun of the evidence sequence on a quiet host. The fixed first-run defect (GCC misleading indentation in three mutant replacement texts) has not been shown fixed by a full Linux run; the offline compile of all mutated Core copies under GCC 13.3 is the only Linux evidence for it.

## Roadmap criteria

| ROADMAP criterion | Evidence | Result |
|---|---|---|
| 1. Widened compiled float guest gives identical tile and bit patterns across split budgets, reset and two instances; wrong-value, wrong-rounding and refused-profile controls fail; constant folding and FMAC contraction cannot make it pass | Release full check, float guest block; controls file | 21 words and four tiles equal the model; 183 split checks, reset and two-instance cases passed in both lanes; sixteen controls fail for their own exit code and reason, including `contract-fast`, `nearest-only` and `phase-swapped` mutants that must differ from the admitted image; admitted fused multiply-add words 2 against 4 in the contraction mutant |
| 2. Bounded outside float program search recorded | 21-OUTSIDE-SEARCH.md | `SEARCH RESULT: none found, search bounded and not exhaustive`; nothing admitted |
| 3. Core line count against the 3,150 stop with API revision 6; canonical check runs the float contract, literals, properties and killed-mutant tests in the portable tier | line records, full check reports | 2767 of 3150 (warning 2835 not reached), API revision 6; the float suites are in the 47 portable suites and the first invocation of the full tier |
| 4. Deferred findings triaged; the two untested suites covered; one Linux portable run at HEAD covered or recorded unavailable (a missing run keeps the requirement open) | 21-DISPOSITION.md, registration, 21-LINUX-RUN.md | triage complete (12 fixed, 3 accepted, 4 deferred); both suites registered and passing; run at HEAD recorded unavailable with reason, so the requirement stays open: QUAL-15: OPEN |
| 5. Exact-artifact qualification (existing guests and background-only native lane included, vector lane and float guest on the same artifact), with costs recorded; review, verification, audit and archive follow | 21-QUAL-RECORD.md | qualification evidence complete as recorded; existing compiled, interactive and paced guests passed in both full checks; native lane executed and passed; costs below; the workflow steps are pending (below) |

## Costs (as measured; no estimate)

| Run | Suites | Check total (report) | Portable tier (47) | Local-toolchain tier (17) | Five slowest |
|---|---|---|---|---|---|
| clean-clone portable | 47 | 64.713 s | 58.581 s | n/a | measurement_contract 9.293, float_mutation_lane 5.905, installed_consumer 5.024, serial_mutation_lane 4.908, host_driver_contract 3.864 |
| Release full | 64 | 79.775 s | 63.131 s | 9.486 s | measurement_contract 8.691, float_mutation_lane 7.025, installed_consumer 6.010, serial_mutation_lane 5.580, host_driver_contract 3.859 |
| Sanitizer full (Clang, Debug) | 64 | 123.489 s | 82.267 s | 34.742 s | integer_vectors 14.456, measurement_contract 9.294, installed_consumer 8.775, float_mutation_lane 6.058, float_vectors 5.147 |

Stage seconds of the Release run: configure 0.549, build 5.767, inventory 0.012, tests-portable 63.158, tests-local 9.503, evidence 0.308. Sanitizer: configure 0.68, build 5.09, tests-portable 82.29, tests-local 34.76, evidence 0.26. Linux run 2: 212.772 s elapsed (configure 1.610, build 27.976, inventory 0.062, tests stage stopped at 180.006). Native lane: positive 3.1 s, controls 3.3 s, qualification under one second (tool-reported). `delivery wait: not measured` (no value was supplied).

## Unqualified and open items (copied from the public section)

Not claimed: hardware accuracy and physical hardware; double precision, FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS; float exception traps and enable bits; the open rules (flush order resting on one worked example, cause and flag bits never set by arithmetic, 8-byte pair alignment not confirmed by manual text, status-register loads resting on hand-derived literals); any outside float program (the one search found none, its queries and candidates were not retained); hosted CI; native arm64 Linux; LaunchServices delivery; signing and notarization. The Linux run covers the portable tier only, and no Linux run has yet completed the portable tier on the final tree (QUAL-15: OPEN). Deferred triage findings (4) are held with owner and trigger in 21-DISPOSITION.md. The scene profile's stale unsupported-features string is a documented limit and was not edited. A not-taken BT/S and a float word in an RTE delay slot are documented divergences from the manual's wording.

## Deviations

1. Second Linux run unavailable (`invalid_runtime_evidence`): classified above, not re-run, not hidden; the plan's table turns this into QUAL-15: OPEN and the verdict variant `PASSED-QUAL-15-OPEN`. A fix is a tool edit and needs a new final reference and a full rerun, so it is not made inside this plan.
2. The Phase 20 audit records written in plan 21-01 are `method: manual`: the audit skills spawn agents the executor cannot start, so those records cite the recorded closure results and re-ran no suite.
3. The compiled, interactive and paced guest blocks in the check report carry manifest, image, observation and control hashes, not a per-block build identity string, so the plan's wording that each block carries the same identity does not hold literally. What is recorded: one check-level `build_identity`, equal to the Release identity file and to the installed and relocated float journeys, with the other guests passing in the same check on the same build.
4. Public Linux wording: the plan expected stale-sounding sentences to be updated with the second run's result; because the result was unknown before FINAL REF and public files may not change afterwards, the public text was made independent of the outcome (the final-source Linux result is "recorded in the qualification evidence and not claimed here").
5. Native records retained from earlier phases are stale for this tree because plan 21-01 edited `tools/check_paced_host.py` (a hashed input); this plan's three native records replace them and were taken on this tree.
6. The clean clone wall time is rounded to whole seconds (epoch difference); report seconds are used in the tables.

## Pending workflow steps (not claimed here)

Independent review, phase verification, the security audit, the integration audit, local archive and the local annotated tag are run by the orchestrator next. This plan claims none of them, and edits no requirements, roadmap or state records beyond the standard plan-completion commands.

## Verdict

SUPERSEDED VERDICT 1: PASSED-QUAL-15-OPEN
