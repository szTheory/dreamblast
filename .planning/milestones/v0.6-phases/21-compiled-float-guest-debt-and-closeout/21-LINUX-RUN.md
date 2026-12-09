# Phase 21 Linux portable run (plan 21-01, hard gate)

Written by plan 21-01. One run was taken before any Core freeze, at a committed reference, with the already-local recorded image, `--no-rebuild`, no pull and no network, in the background and headless.

| Item | Value |
|---|---|
| Reference | `dc91c22ba3d82c2cef24b4f3d4ed6b088934b38a` (first commit of this plan, the route fixes; the Core is unchanged since `2c2a565dfcadc4509a750e5ecc3717c85d676c97`) |
| Command | `python3 -I tools/linux_portable.py run --no-rebuild --ref <ref> --scratch build-p18/plan21/linux --record build-p18/plan21/linux/final.json` |
| Started (UTC) | 2026-12-05T13:27:07Z (epoch 1796477227); container check began epoch 1796477232 and ended 1796477411 |
| Elapsed | 180.931 s from the record (container check 179.237 s; configure 1.37 s, build 23.06 s, tests 154.70 s) |
| Image | `sha256:77aa10b83dc0` (recorded task image, reused from the local store; base `ubuntu:24.04` digest `ubuntu@sha256:168a88cc61bd...`) |
| Target | `linux/amd64`, `uname -m` x86_64, translated on an arm64 host; GCC 13.3.0, CMake 3.28.3, Python 3.12.3 |
| Source bundle | 4,418,744 bytes, SHA-256 `b4bc89940cd8...` |
| Core lines at the reference | 2,767 of the 3,150 stop |
| Suites executed | 45 (portable inventory); 44 passed, 1 failed, 0 skipped, 0 errors |
| Exit status of the run | 0 for the tool; 1 inside the container (the check failed at the tests stage) |

LINUX RUN 1: EXECUTED FAILED

CHECK-RECORD: {"check_outcome": "failed", "junit": {"errors": 0, "failures": 1, "skipped": 0, "tests": 45}, "status": "executed"}

## Failing suites

| Suite | First failure line | Classification |
|---|---|---|
| `float_mutation_lane` (ctest 36/45) | `AssertionError: lane error: mutant fsqrt-negzero-as-positive compiled with a warning: ... the latter is misleadingly indented as if it were guarded by the 'if'` | test defect (see below) |

Every other suite passed, including the Release unit suites, the float literal and pin suites, the vector lanes, the evidence contract and the outside-program contract.

## Cause and classification

The mutation lane edits a copy of the Core with a replacement text and refuses any copy that compiles with a warning. The replacement for the mutant `fsqrt-negzero-as-positive` put two statements on one line after an `if` (`if (...) return 0U; if (...) return a;`). Apple clang does not warn about that shape, GCC 13 does (`-Wmisleading-indentation`, part of `-Wall`), so the lane stopped on Linux. The unmutated Core compiled warning-free under GCC in the same suite run (the baseline line printed before the failure), so this is not a Core defect and not a platform difference of the Core. It is a defect in the text of three mutant replacements in the test table: `fsqrt-negzero-as-positive` (the one that stopped the lane), `flush-before-rounding` and `flush-after-rounding` (the same shape, found by the new control; the lane stops at the first, so only one failing line was visible).

Fix: each replacement now breaks the line after the guarded statement. Anchors, semantics, the group each mutant must be caught by and every pinned anchor digest are unchanged. The anchor pin suite still passes (`PASS: float_breadth_pins ... anchors=21`), and the lane passes locally (21 of 21 killed).

Targeted offline check of the fix (not a second portable run): one diagnostic container from the same local image, `--network none`, non-root, capability-dropped, compiled the unmutated Core and all 21 mutated Core copies with GCC 13.3.0 (`-std=c17 -O1 -Wall -Wextra -Wpedantic -fsyntax-only`). Result: unmutated and all 21 mutants clean; the old `fsqrt-negzero-as-positive` text reproduced the warning. This covers the Core compile of each mutant, not the full lane (suite compile and run); the full proof is plan 21-07's run on the final reference.

FIXED DEFECTS:
- test defect: three mutant replacements in the float mutation lane table put a guarded statement and a second statement on one line, which GCC 13 reports as misleading indentation and the lane treats as a lane error; control: mutant-replacements-keep-a-guarded-statement-alone-on-its-line

The run is not repeated in this plan. Plan 21-07's run on the final reference is the proof for this fix; until then the requirement stays open.

No file under `src/` or `include/` changed: `git diff --quiet dc91c22ba3d82c2cef24b4f3d4ed6b088934b38a -- src include` holds, and `git log -1 --format=%H -- src include` prints `2c2a565dfcadc4509a750e5ecc3717c85d676c97`.

Other observations: the earlier tool defects (preflight note path, reason codes, no-rebuild rule, exit statuses) were fixed before this run and behaved as designed: the note was written inside the task scratch, the recorded image was found locally and no pull or build command was issued.

GATE VERDICT: PASSED-AFTER-FIX

## Run 2 (plan 21-07, FINAL REF 1; superseded by Run 3)

Run alone, in the background, headless, with the already-local recorded image copied into a new scratch (`docker image inspect` of `sha256:77aa10b83dc0` succeeded read-only), `--no-rebuild`, no pull and no network.

| Item | Value |
|---|---|
| Reference | `f747044f7d288b82e22e87d041c3a6c43581a8c6` (FINAL REF; Core unchanged since `2c2a565dfcadc4509a750e5ecc3717c85d676c97`) |
| Command | `python3 -I tools/linux_portable.py run --no-rebuild --ref f747044f7d288b82e22e87d041c3a6c43581a8c6 --scratch build-p18/plan21/linux2 --record build-p18/plan21/linux2/final.json` |
| Elapsed | 212.772 s from the record; wall about 213 s |
| Source bundle | 4,535,128 bytes, SHA-256 `9394a39999df...` |
| Record | `status: unavailable`, `reason_code: invalid_runtime_evidence`, reason "container exited without both bounded check.json and JUnit evidence" |
| Suites executed | none counted: no JUnit report was produced (47 expected) |

LINUX RUN 2: UNAVAILABLE (reason code invalid_runtime_evidence; next actor: project owner, through a fix plan for the check's tests-stage bound followed by a new final reference and a rerun)

CHECK-RECORD: {"reason_code": "invalid_runtime_evidence", "status": "unavailable"}

### What the container evidence shows

The in-container check wrote its own report (`final.check.json`, kept in the scratch): configure 1.610 s, build 27.976 s, inventory 0.062 s, then the `tests` stage ended at 180.006 s with `exit_code: null` and the error `TimeoutExpired: Command '['ctest', ...]' timed out after 179.9999666660442 seconds`. The ctest command therefore never finished and wrote no JUnit file, so the run tool refused the record as invalid runtime evidence. No suite result exists, passing or failing, so nothing here shows a suite failure and nothing here shows a pass.

### Classification (not hidden)

- Not a Core defect: no source under `src/` or `include/` is implicated, and no suite reported a failure.
- Most likely cause: a tool bound, not a test: `tools/check.py` gives every stage a 180 second bound (`stage(..., timeout=180)`). Run 1 took 154.70 s for 45 suites in this translated `linux/amd64` container; this run has 47 suites (the two newly registered ones) and the host was loaded by other work (load averages 5.5 to 8 at the end of the run), so the translated tests stage did not finish inside the bound. This is a measurement of this run; the cause is inferred from the stage report and the bound, and was not separately reproduced. No second run was taken: re-running until it fits would hide the finding.
- Consequence by the plan's table: run 2 UNAVAILABLE gives QUAL-15 OPEN. Run 1 (an executed run at an earlier reference, GATE VERDICT above) is not a run at the final tree.
- Recommended next step (not taken here): raise or parameterize the tests stage bound for the translated Linux tier (a tool edit), then take a new final reference, rerun the evidence sequence, and take the Linux run alone again on a quiet host. Any such edit invalidates every record of this plan, which is why it is not made inside this plan.

## Run 3 (plan 21-08, FINAL REF 2; superseded by Run 4)

Run alone, in the background, headless, with the default route (no pull, no build, no rebuild option), the recorded local image copied into a new scratch (`docker image inspect` of `sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f` succeeded read-only), no network (the container is run with networking disabled by the tool). One attempt only; no retry (the outcome was an executed run, not `docker_daemon_unavailable`).

| Item | Value |
|---|---|
| Reference | `4cf40a92ce1734a025669b3744ac1ea90306bef7` (FINAL REF 2; Core unchanged since `2c2a565dfcadc4509a750e5ecc3717c85d676c97`) |
| Command | `python3 -I tools/linux_portable.py run --ref 4cf40a92ce1734a025669b3744ac1ea90306bef7 --scratch build-p18/plan21/linux3 --record build-p18/plan21/linux3/final.json` |
| Started / ended (epoch) | 1796483409 / 1796483615 (wall 206 s) |
| Elapsed | 206.604 s from the record; exit status 1 (the check failed inside the container, the tool reported `status executed`) |
| Image | `sha256:77aa10b83dc0` (task image `dreamblast-phase18-portable:a32559f9bb614da49ca7bca6d583dcf7`, base `ubuntu:24.04`) |
| Target | `linux/amd64`, translated on an arm64 host; GCC 13.3.0, CMake 3.28.3, Python 3.12.3 (as printed by the container check output) |
| Source bundle | 4,604,005 bytes, SHA-256 `381f55f7f6156cbd6af1470cc398d16320048b79fa0b73f23a3a40913ba62221` |
| Suites executed | 47 of 47 portable; 46 passed, 1 failed, 0 errors, 0 skipped (junit `time` 179 s) |
| Container check | tier portable, outcome failed, `tests_timeout_seconds` 600; stages configure 1.37 s, build 23.55 s, inventory 0.05 s, tests 179.59 s (exit code 8); total 204.606 s |

The test stage finished in 179.59 s, well inside the 600 s bound: the earlier bound problem (run 2) did not recur.

### Host quietness record (before the run)

- `uptime` immediately before the quietness poll: load averages 7.18 7.11 6.76.
- Samples (1 minute load average, threshold 6.0, one sample every 30 s, at most 41 samples): LOAD 0 = 7.18 (15:09:02Z), LOAD 1 = 6.25 (15:09:32Z), LOAD 2 = 5.02 (15:10:02Z); the first QUIET sample was sample 2. The bound did not run out.
- No container of the recorded image (empty), no container whose name contains dreamblast (empty), no process of this project (empty). Containers of other projects were present on the host and were not touched.
- `uptime` immediately before the run: 4.86 6.48 6.56. After the run: 4.67 5.40 6.05.
- Copies: `build-p21b-evidence/linux3-quiet.log`, `linux3-run.log`.

LINUX RUN 3: EXECUTED FAILED

CHECK-RECORD (run 3): {"check_outcome": "failed", "junit": {"errors": 0, "failures": 1, "skipped": 0, "tests": 47}, "status": "executed"}

### Classification (not hidden, not retried)

| Suite | First failure line | Classification |
|---|---|---|
| `harness_contract` (ctest, 0.925 s) | `AssertionError: [('configure', 180), ('build', 180), ('inventory', 180), ('tests', 600), ('tests', 600)]` raised by `tests/test_harness.py` line 257: `assert report['tests_timeout_seconds']==180 and all(value==180 for _,value in controlled_check.last_timeouts)` | test defect |

Cause: that test asserts that the check's tests-stage bound is the host default of 180 seconds. The Linux route exports `DREAMBLAST_TESTS_TIMEOUT_SECONDS=600` in the container, the test runs the check in-process and the check reads that inherited environment value, so the test saw 600 and its assertion about the default failed. The macOS host runs have no such variable and pass. The assertion does not isolate the test from the environment it inherits. This is neither a Core defect (no source under `src/` or `include/` is implicated; the other 46 suites, including the float suites and the vector lanes, passed) nor a platform difference of the product; it is a defect in a test that was never exercised under the Linux route's own bound, introduced by the review fix that added the explicit bound. The line `FAIL: inventory: invalid inventory document shape` printed earlier in the same output belongs to a deliberate refusal control and is not the failure.

Not repaired here: a test edit after FINAL REF 2 would invalidate the evidence. The fix is a new plan: clear or pin the variable inside that test (for example by running the default-bound check with the variable removed from the test's environment), then take a new final reference and repeat the sequence. Next actor: the project owner, through a fix plan.

Evidence copies in `build-p21b-evidence/` (ignored, never committed): `linux3-final.json` `524d695952d369b800f76f94fdcaa3627f1137dfb825501d27135d420bd414ea`; `linux3-final.check.json` `9a46014893a179d269158a88eca5bd3e09b8888f6958bbf5b086c843ff9219de`; `linux3-final.junit.xml` `8b00ed6b6296213ea444ae3766a3e58c6964179b8bcf338db2f248b821abb24e`; `linux3-quiet.log` `f835fca5f05a052fbf94eeb41b54b181a6b1b2fdb04f346261ce3f4bf6a9dadb`; `linux3-run.log` `32addf8f94dceb1bc09d3c910676512ba90d85bc5de4a73a8acc9366c714011b`.

## Run 4 (plan 21-09, FINAL REF 3)

Run alone, in the background, headless, with the default route (no pull, no build, no rebuild option), the recorded local image record copied into the new scratch `build-p18/plan21/linux4` (only `image.json` was read from the earlier scratch; `docker image inspect` of `sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f` succeeded read-only), no network (the container is run with networking disabled by the tool). One attempt; no retry. It is the proof of the hermetic fix `f91768ad43f96c8f030bb4000ec2ac95e02614df` for the defect run 3 found (see 21-LINUX-FIX.md).

| Item | Value |
|---|---|
| Reference | `8be14160602a58af1c4a1b777a1dbdf3f64f62e2` (FINAL REF 3; Core unchanged since `2c2a565dfcadc4509a750e5ecc3717c85d676c97`) |
| Command | `python3 -I tools/linux_portable.py run --ref 8be14160602a58af1c4a1b777a1dbdf3f64f62e2 --scratch build-p18/plan21/linux4 --record build-p18/plan21/linux4/final.json` |
| Started / ended (epoch) | 1796484854 / 1796485077 (wall 223 s) |
| Elapsed | 222.689 s from the record; exit status 0 |
| Image | `sha256:77aa10b83dc0` (task image `dreamblast-phase18-portable:a32559f9bb614da49ca7bca6d583dcf7`, base `ubuntu:24.04`) |
| Target | `linux/amd64`, translated on an arm64 host; GCC 13.3.0 (Ubuntu 13.3.0-6ubuntu2~24.04.1), CMake 3.28.3, Python 3.12.3 |
| Source bundle | 4,617,686 bytes, SHA-256 `7c41793a80bb96561711ffd9194453a9f232dd3872f8bd20350725f39171a823` |
| Suites executed | 47 of 47 portable; 47 passed, 0 failed, 0 errors, 0 skipped |
| Container check | tier portable, outcome passed, `tests_timeout_seconds` 600; stages configure 1.48 s, build 25.46 s, inventory 0.06 s, tests 193.35 s, evidence 0.01 s; `COST tier=portable suites=47 seconds=193.232`; slowest `float_mutation_lane` 40.167, `paced_mutation_lane` 26.539, `installed_consumer` 23.567, `measurement_contract` 20.087, `serial_mutation_lane` 19.633; `harness_contract` passed in 2.73 s under the 600 s bound |

### Host quietness record (before the run)

- Samples (1 minute load average, threshold 6.0, one sample every 30 s, at most 41 samples): LOAD 0 = 4.03; the first sample was QUIET. The bound did not run out. `uptime` immediately before the run: 4.03 4.14 4.96. After the run: 5.17 4.80 5.06.
- No container of the recorded image (empty), no container whose name contains dreamblast (empty), no process of this project (empty). Fourteen containers of other projects were present on the host and were not touched.
- Copies: `build-p21c-evidence/linux4-quiet.log`, `linux4-run.log`.

LINUX RUN 4: EXECUTED PASSED

CHECK-RECORD (run 4): {"check_outcome": "passed", "junit": {"errors": 0, "failures": 0, "skipped": 0, "tests": 47}, "status": "executed"}

### Classification

Every portable suite executed and passed at the final reference; no failure to classify. The earlier findings (run 1 mutant text, run 2 fixed test-stage bound, run 3 inherited variable in `harness_contract`) did not recur.

Evidence copies in `build-p21c-evidence/` (ignored, never committed): `linux4-final.json` `017d2918606dd072a458e3681288827539d745de19b1c197d123e266840c6815`; `linux4-final.check.json` `7dbcb6e4673bf32628a627104c82fa51a4b9be32159b63cf9023262e2e3f0053`; `linux4-final.junit.xml` `a0aa91d8997f09f2e99551cccc154525e3dab276e77eac86e73416591f570598`; `linux4-quiet.log` `326e6528bef1751a35d29afcbe22936cf2d9d1d46556f997c77e1e1c41f6531b`; `linux4-run.log` `ba25c39c5159824c2dde4c3144aa6bceb83cb8c83bbe174c2b916dd808342cb2`; `linux4-checkrecord.out` `860cc7bd3d84c4213859ba33e7f811218bfcaefa6c9c8efae949bc3304e911d6`.
