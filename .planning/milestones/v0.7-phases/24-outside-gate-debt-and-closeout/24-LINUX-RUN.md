# Phase 24 Linux portable runs

Run 1 is a defect probe at the phase-entry reference, taken alone and in the background with the recorded local image, `--no-rebuild`, no pull, no build and no network. It is not the final-reference proof (plan 24-08 owns that).

## Run 1 (plan 24-01, defect probe)

| Item | Value |
|---|---|
| Reference | `7f45cac3d3e86507a704531e4655395340afbee6` (HEAD at the start of this plan; the product tree equals the Phase 23 close, `git status --porcelain` outside `.planning` was empty) |
| Command | `python3 -I tools/linux_portable.py run --no-rebuild --ref 7f45cac3d3e86507a704531e4655395340afbee6 --scratch build-p18/plan24/linux1 --record build-p18/plan24/linux1/head.json` |
| Started (UTC) | epoch 1796519437 (command start); container check began epoch 1796519486 and ended 1796519675; command ended epoch 1796519677 |
| Elapsed | 228.086 s from the record; about 240 s wall |
| Stage seconds (container report `head.check.json`) | configure 8.403 s, exit 0; build 180.024 s, no exit code (timed out); total 188.761 s; no test stage was reached |
| Image | `sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f` (recorded task image, reused from the local store; copied into the new scratch as `image.json`) |
| Target and tool versions | not recorded: the container report was written before any version stage; the recorded image identity is the only version evidence of this run |
| Source bundle | 5,503,183 bytes, SHA-256 `06b1525096777ca7edecb5e250f48461c7bbf2d5601034cd7d2bc99506101b8e` |
| Core lines at the reference | 2,956 of the 3,150 stop |
| Suites executed | none: no JUnit report exists (the tests stage never began) |
| Tests stage bound | 600 s (`tests_timeout_seconds`), not reached |
| Mutation lane seconds (holly, timer, paced, serial, float) | not measured: no JUnit report; no native comparison made |
| Exit status of the run | 1 (unavailable record) |

### Quietness record

- Load wait: 40 samples of the one-minute load average, 30 s apart, from 00:50:22Z to 01:09:55Z on the sampling clock, against a threshold of 6.0. The lowest sample was 7.20 (sample 38); the highest 32.68 (sample 40). The threshold was never met and the 1,200 s bound ran out, so the run proceeded and the numbers are recorded as the plan allows.
- Load averages (1, 5, 15 minutes) immediately before the run: 34.13, 20.25, 16.01. Immediately after: 47.78, 39.00, 25.62.
- Process check: the project pattern matched one process, a `ctest` of another project's own build directory (not this project; not touched). No `scripts/check.sh`, `linux_portable.py`, paced-host or qualify process of this project was running.
- Container check: no container of the recorded image was running or present (`docker ps` and `docker ps -a` filtered by the image id and tag both listed zero). Containers of other projects were running and were not touched.
- Nothing else of this project was run while the container was active.

LINUX REF 1: 7f45cac3d3e86507a704531e4655395340afbee6

LINUX RUN 1: UNAVAILABLE (reason code container_timeout; next actor: orchestrator)

RECORD (run 1): build-p18/plan24/linux1/head.json

CHECK-RECORD (run 1): {"reason_code": "container_timeout", "status": "unavailable"}

### What the container evidence shows

Measured: the container check configured in 8.403 s, then the `build` stage (`cmake --build ... --config Release`) hit its 180 s stage bound (`TimeoutExpired ... timed out after 179.9995 seconds`, no exit code) and the check ended with outcome `failed` and `failure_stage: build`. No test ran, so there is no suite result, passing or failing. The record's reason text says "after its 600 s bound": that figure is `tests_timeout_seconds`, which belongs to the tests stage, not to the build stage that actually timed out. The stage report above shows 180 s.

Source observation: Run 4 of Phase 21 on the same image and route measured configure 1.37 s and build 23.06 s on a quiet host; this run's build took more than 7.8 times as long at host load averages of 34 to 48 with no process of this project running (the load source is inferred to be other projects, not identified in full) (one-minute load never fell below 7.20 during the 20 minute wait).

Inference, not reproduced: the build bound was exceeded because the translated amd64 container competed with a heavily loaded host, not because the Phase 23 sources compile slowly. No second run was taken (the allowed retry is for `docker_daemon_unavailable` only), so this was not measured again.

### Classification

| Item | First failure line | Class |
|---|---|---|
| build stage timeout (no suite ran) | `TimeoutExpired: Command '['cmake', '--build', ...]' timed out after 179.9995 seconds` | host load and tool bound (platform difference of the translated tier under load); not a Core defect and not a test defect; no suite failed |
| reason text names the tests-stage bound (600 s) for a build-stage timeout | `the container check stopped at stage build after its 600 s bound` | tool defect (wording) in `tools/linux_portable.py`, not edited in this plan (prohibited); deferred in the disposition record |

Nothing under `src/` or `include/` is implicated. No fix was made, no timeout was widened and no CMake `TIMEOUT` was edited. The Linux run is not repeated in this plan.

Consequence: Run 1 is UNAVAILABLE, so it surfaced no suite defect and gives no pass evidence. The Linux portable lane stays unproven at this tree until the proof run in plan 24-08 on a quiet host. Recommended next step for the orchestrator (not taken here): schedule the plan 24-08 Linux run when the host is quiet, and decide whether the translated tier needs a measured build-stage bound (a tool edit and a new reference, owner decision).

## Run 2 (FINAL REF)

Taken at the final reference, alone and in the background, with the recorded local image, `--no-rebuild`, no pull, no build of the image and no network. The image record was copied from `build-p18/plan21/linux4/image.json` into the scratch as `image.json`.

| Item | Value |
|---|---|
| Reference | `13f2315b8f56e9bfff66e62cdece8afeace7a3a3` (FINAL REF; product tree clean; Core inputs equal the CORE FREEZE hashes) |
| Command | `python3 -I tools/linux_portable.py run --no-rebuild --ref 13f2315b8f56e9bfff66e62cdece8afeace7a3a3 --scratch build-p18/plan24/linux2 --record build-p18/plan24/linux2/final.json` |
| Started and ended (epoch) | 1796531162 and 1796531481 (wall 319 s) |
| Elapsed (record) | 318.314 s; exit status of the run 1 (executed record, failed check) |
| Container stage seconds (report `final.check.json`) | configure 1.569 s, exit 0; build 29.463 s, exit 0; inventory 0.080 s, exit 0; tests 285.111 s, exit 8; total 316.281 s |
| Tests stage bound | 600 s (`tests_timeout_seconds`), not reached |
| Check outcome | failed at stage tests (`failure_stage: tests`, `RuntimeError: tests command failed`) |
| Image | `sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f` (the recorded task image; no pull) |
| Target and tool versions | linux/amd64 translated on an arm64 host; cmake 3.28.3, gcc 13.3.0 (Ubuntu 13.3.0-6ubuntu2~24.04.1), Python 3.12.3 |
| Source bundle | 5,584,138 bytes, SHA-256 `5052454055df84947d4ac0865b8560e20dd87f0775a9a5edb518128ed54c8665` |
| Core lines at the reference | 3,003 of the 3,150 limit |
| Suites executed | 52 (JUnit: tests 52, failures 1, errors 0, skipped 0); 51 passed, 1 failed |
| Product identity pair | before=ok after=ok |

Mutation lane seconds on the translated run against their CTest TIMEOUT, with the native Release seconds of Run 2 of the qualification record beside them (measured):

| Lane | Linux seconds | TIMEOUT | Native Release seconds |
|---|---|---|---|
| holly_mutation_lane | 60.038 (timed out) | 60 | 14.486 |
| timer_mutation_lane | 18.766 | 60 | 2.664 |
| paced_mutation_lane | 31.770 | 60 | 2.914 |
| serial_mutation_lane | 22.444 | 120 | 4.130 |
| float_mutation_lane | 48.381 | 180 | 5.968 |

### Quietness record

- Load wait: the first sample of the one-minute load average was 4.14 against the threshold 6.0 (met at sample 0, no wait needed); load averages (1, 5, 15 minutes) immediately before the run 4.14 5.46 6.44; immediately after 7.01 6.03 6.32 (other-project load).
- Process check: no `check.sh`, `linux_portable.py`, paced-host, `qualify_paced.py` or `ctest` process was running (`pgrep` printed nothing) before the run.
- Container check: no container of the recorded image id existed (`docker ps -a --filter ancestor=<image id>` counted zero); containers of other projects were present and were not touched.
- Nothing else of this project ran while the container was active.

LINUX REF 2: 13f2315b8f56e9bfff66e62cdece8afeace7a3a3

LINUX RUN 2: EXECUTED FAILED

RECORD (run 2): build-p18/plan24/linux2/final.json

CHECK-RECORD (run 2): {"check_outcome": "failed", "junit": {"errors": 0, "failures": 1, "skipped": 0, "tests": 52}, "status": "executed"}

Evidence (ignored directory `build-p24-evidence`): `linux2-final.json` SHA-256 `c8293766333799cafc278f317bb2775470cffa6c21038d2ba978fa98b124a745`, `linux2-final.junit.xml` `7c14da5ae0d2129414d295e5a1220cd6b5992595d535c4a856ed902c4c8b3df0`, `linux2-final.check.json` `5654b4ee9cc4c786d2acf04a22b02b5c010388944daa67273d3f2ce8eaed7aa4`.

### Classification

| Suite | First failure line (JUnit) | Class |
|---|---|---|
| holly_mutation_lane | `failure message="Timeout"` after 60.0377 s (CTest TIMEOUT 60 set for the lane in `CMakeLists.txt`) | platform difference: the amd64-translated container runs the mutation lane about four times slower than native; not a Core defect and not a test defect |

Measured: the same suite passed natively in the Release full check at the same reference in 14.486 s (and in the clean clone in 16.178 s) and in the sanitizer check; the other four mutation lanes passed on Linux with more or less of their bound used (see the table); the suite exceeded its bound only on the translated run. Source observation: Run 4 of Phase 21 measured the float lane about nine times slower under translation (40.2 s against 4.5 s), and this run measures the float lane at 8.1 times (48.4 against 6.0). Inference, not measured: the Holly lane, which gained mutant rows and the larger outside group in this phase, needs about 4 to 8 times its native seconds under translation, so a retry on a quieter host would still exceed 60 s; for that reason no retry was taken (the plan allows one retry only for `docker_daemon_unavailable`). Unknown: the Holly lane's exact translated runtime without a bound (not measured; the bound was not widened).

Nothing under `src/` or `include/` is implicated. No TIMEOUT was edited, no bound widened, no image rebuilt or pulled. The portable tier result on Linux is therefore: 51 of 52 suites passed; the one failure is a recorded platform difference with a deferred disposition (`LINUX2-holly_mutation_lane` in 24-DISPOSITION.md). This is not a pass and is not claimed as one.
