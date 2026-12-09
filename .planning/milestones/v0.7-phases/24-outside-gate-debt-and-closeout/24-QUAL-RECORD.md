---
phase: 24-outside-gate-debt-and-closeout
plan: "08"
recorded: 2026-12-06
---

# Phase 24 qualification record

FINAL REF: 13f2315b8f56e9bfff66e62cdece8afeace7a3a3

FINAL REF is the commit `docs(24-08): mark the two full-check cost figures as measured on an earlier tree`, the last public-file change before the runs. It sits on top of the review-fix record commit 4eee9a6; the only change since 4eee9a6 is one added sentence in the "Check costs" section of `docs/verification.md` saying that the two full-check cost figures there were measured on an earlier tree of this milestone and are historical measurements (the review fix pass changed tests, tools and documents after those figures were taken). No other public count needed a change: the outside group count (1337), the suite inventory (73: 52 portable, 21 local-toolchain), the mutant count (45 of 45) and the Core size (3,003) equal the printed lines of the runs below.

## Rules

Identity is measured over product files only (everything outside the planning directory): `git diff --quiet "$REF" HEAD -- . ':!.planning'` and an empty `git status --porcelain -- . ':!.planning'` (the product-only identity pair), plus `git diff --quiet 618f5d4eece193a1b18cff6798e3108e0d5c733b -- src include` (the CORE FREEZE commit of 24-FREEZE.md, Core total 3003). The three together were checked by a script before and after every run and are recorded as `PAIR before=ok after=ok` per run. Planning commits after FINAL REF are allowed; any product-file change after FINAL REF invalidates this evidence and needs a new reference and a full rerun. The clean clone and the Linux run detach at FINAL REF itself. Every run was started in the background, one at a time, never beside another check, build, container or lane of this project; no window was activated and no focus was taken.

Context since the freeze (recorded, not hidden): the orchestrator ran a deep review (24-REVIEW.md) and the fix pass changed tests, tools, README and docs only (commits b84d2a5 to ba5179e and the record commit 4eee9a6); `git diff --quiet 618f5d4 -- src include` held throughout, so CORE FREEZE still stands. Cost figures in the public guide and in 24-COST-RECORD.md were measured on the tree before the fix pass and are historical; the figures in this record are the exact-artifact figures.

## Host and load

arm64 macOS, 18 logical processors, shared with another project that loads the machine. Load averages are the one-minute figure from `uptime`. The sanitizer and Linux runs waited in the background for the one-minute load average to fall to the threshold before starting; no timeout, bound or CMake TIMEOUT was widened.

## Run 1: clean detached clone, portable tier

Command: `git clone --no-local --quiet . build-p24-clone`, `git -C build-p24-clone checkout --quiet --detach 13f2315b8f56e9bfff66e62cdece8afeace7a3a3`, then in the clone `DREAMBLAST_BUILD_DIR=build-clone-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable`.

PAIR before=ok after=ok

exit 0

PASS: fresh executed evidence validated; tier portable (no compiled or interactive guest evidence); timings in build-local evidence/check.json

- outcome passed, tier portable, configuration Release, run_id bd73a9acc75f4f53bc06ebdaae325062, build identity `dreamblast-851ef825aed6bef5ed94f7f167a729191fb35e80c25e2af79a5e5b071e8b59fa`
- suites: portable 52 of 52 (the inventory holds 52 portable); portable suites summed 84.680 s; whole check 94.656 s (wall 97 s); tests-stage bound 180 s
- stage seconds: configure 0.866, build 8.988, inventory 0.021, tests 84.718, evidence 0.005
- five slowest: holly_mutation_lane 16.178, measurement_contract 10.880, installed_consumer 6.951, float_mutation_lane 5.893, serial_mutation_lane 4.525
- evidence: `build-p24-evidence/final-clone-check.json` SHA-256 `fcf629880fe307b7544341ca1b6e85bb6fb31addcb56590501b93094a0bf7162`; ctest XML `final-build-clone-portable-ctest.xml` SHA-256 `c82bf76f61c50956ca2fbdd3a15ca486eff5720fed5d7cd3904e16b60e3d1c52`
- load: not sampled per run; `uptime` samples taken just before and after the batch read 7.5 to 9.7; no wait threshold was applied to this run

## Run 2: Release full check

Command: `DREAMBLAST_BUILD_DIR=build-p24f-release CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DDREAMBLAST_SANITIZERS=OFF`. `build-phase23/video-controls.json` was copied right after it to `build-p24-evidence/release-video-controls.json`.

PAIR before=ok after=ok

exit 0

PASS: fresh executed evidence validated; timings in build-local evidence/check.json

- outcome passed, tier full, configuration Release, run_id 0ba1670186d748ccbad2674643e0ded9, build identity `dreamblast-851ef825aed6bef5ed94f7f167a729191fb35e80c25e2af79a5e5b071e8b59fa` (equal to the clone's, as expected for the same tree)
- suites: portable 52 of 52 (`COST tier=portable suites=52 seconds=78.149`), local-toolchain 21 of 21 (`COST tier=local_toolchain suites=21 seconds=13.593`); whole check 99.256 s (wall 100 s); tests-stage bound 180 s
- stage seconds (order as run): configure 0.520, build 6.307, inventory 0.010, tests-portable 78.173, tests-local 13.608, evidence 0.247
- five slowest: holly_mutation_lane 14.486, measurement_contract 9.414, installed_consumer 7.180, float_mutation_lane 5.968, serial_mutation_lane 4.130; local-toolchain slowest: video_guest_contract 3.909, outside_program_consumers 3.061, integer_vectors 1.113, video_guest_admission 0.740, interactive_guest_admission 0.588
- evidence: `final-release-check.json` SHA-256 `57f451062e78245088cd9cb356a995d6e18b9d81910bd0deaf0490d23896878a`; ctest XML `final-build-p24f-release-ctest.xml` `db660332b1eeddbec0659021e4f02862c942738da6b7aa176b692f74db61dd92`, `...-ctest-portable.xml` `56b25df07e298f7a74b771c11875aef3aa63e20a181bc3d950ea8460c4e78342`, `...-ctest-local.xml` `25fa0b45cf6c78a718500b2c0901c98cc6a14d44903ed98652f4079fda42f0dc`; `release-video-controls.json` `de683627c61d9164695de462cefeb04a352b7097647ca7146f2da05cb6624fbe`
- load: not sampled per run (see Run 1)

## Run 3: Clang sanitizer full check (Debug, AddressSanitizer and UndefinedBehaviorSanitizer)

Command: `DREAMBLAST_BUILD_DIR=build-p24f-san CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON`, after the Release check ended.

### Attempt 1: FAILED (recorded, not hidden)

PAIR before=ok after=ok

run_id bd84a9e6a99c4f51aea626db0157344c, outcome failed, failure_stage tests-portable: `FAIL: tests-portable: Command '['ctest', ...]' timed out after 180 seconds` (the fixed tests-stage bound). 41 of 52 portable suites had passed when the bound was reached (configure 0.507, build 4.621, inventory 0.011, tests-portable 180.004; total 185.494 s, wall 185 s). The load wait ended at one-minute load 5.56 (threshold 6.0 met); the load during the run was not sampled. Suite seconds in that attempt (CTest output): holly_state 49.32, installed_consumer 47.53, holly_mutation_lane 12.93, measurement_contract 9.56, holly_state_probe 6.82. Evidence: `final-sanitizer-attempt1-check.json` SHA-256 `4cee571e318281487171fea8a6772dcc64076d29fe573531192002771be58cf5`, `final-sanitizer-attempt1.log` `ab2822433c912caf16de9e008df773bcd146c7194f1cb56e4a7db1beef7a7ecf`. No bound was widened and no CMake TIMEOUT was edited; no product file changed.

### Attempt 2: PASSED, after waiting for a quieter host

Before attempt 2 the run waited in the background for the one-minute load average to be 4.5 or lower (a stricter threshold than the 6.0 of the plan; 37 samples 30 s apart, last sample 4.42). Load at the start 4.42 6.32 6.98; at the end 4.62 5.64 6.53.

PAIR before=ok after=ok

exit 0

PASS: fresh executed evidence validated; timings in build-local evidence/check.json

- outcome passed, tier full, configuration Debug, run_id fcd834cd1db04a66b1f952d79d96a28a, build identity `dreamblast-d3af846e5a194efef49336f94d7affcebd25632e693e04251fc3e63a2a77b601` (differs from the Release identity, as it must)
- suites: portable 52 of 52 (`COST tier=portable suites=52 seconds=176.784`), local-toolchain 21 of 21 (`COST tier=local_toolchain suites=21 seconds=109.504`); whole check 287.856 s (wall 288 s)
- stage seconds: configure 0.303, build 0.607 (warm directory from attempt 1), inventory 0.011, tests-portable 176.811, tests-local 109.522, evidence 0.209
- margin: tests-portable took 176.811 s against its 180 s bound, a margin of 3.189 s (about 1.8 percent). Measured: the pass is thin, attempt 1 of this ref exceeded the bound, and the cost record lists two earlier bound overruns at the earlier tree. The five slowest: video_guest_contract 80.287, holly_state 45.307, installed_consumer 43.226, holly_mutation_lane 13.530, integer_vectors 10.941. Compared with the pre-review sanitizer record (165.710 s portable, holly_state 43.530): the fix pass added to the Holly state suite (outside group 879 to 1,337 checks); inferred, not isolated, that this and host load account for the difference.
- evidence: `final-sanitizer-check.json` SHA-256 `fccb85499b6aaa4268e7a1ec3f5819050c7236390fa2b3bf01edca657f32da39`; ctest XML `final-build-p24f-san-ctest.xml` `fe891a9d09c15e44a9dfe2d49b895d26e530a4d0f2079c77687fa06389210dcc`, `...-ctest-portable.xml` `22834c79866fdc2ffcca6aea22ac4527a2a02cb699da217440c21560ccfdba11`, `...-ctest-local.xml` `d252cc3e418bb51b6739e45cde8e30354d20032237eac6bdfb39a8860a590852`

Tier order evidence (QUAL-18): the Release and sanitizer reports show the stage order configure, build, inventory, tests-portable, tests-local, evidence; the portable tier (Holly state, probe, mutation lane, outside video model and the serial and float lanes) runs before the local-toolchain tier (video guest admission, video guest contract, outside image run).

## Run 4: vector lane on the Release harness

VECTOR LANE: retained (corpus `build-vectors/sh4` and `build-vectors/integer-judge.sha256` present)

PAIR before=ok after=ok

Integer judge: `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build-p24f-release/db-vector-judge`, exit 0, output `build-p24-evidence/integer-judge.out`, SHA-256 `626c4dd0c9e7c5a41069f01e0596bca4f9994088379e880e5a81beff14a47303`, equal to the first field of `build-vectors/integer-judge.sha256`.

Float lane closure (exit 0, about 1 s):

PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected

The judge also printed `PASS: vectors verify files=167`.

## Run 5: video guest core identity

From `build-p24-evidence/release-video-controls.json` (SHA-256 `de683627c61d9164695de462cefeb04a352b7097647ca7146f2da05cb6624fbe`, copied right after Run 2): the `core_identity` of the `installed` case and of the `relocated` case both equal the Release build identity `dreamblast-851ef825aed6bef5ed94f7f167a729191fb35e80c25e2af79a5e5b071e8b59fa`; the sanitizer identity `dreamblast-d3af846e5a194...` differs. The ten control cases carry no identity field (as designed).

VIDEO IDENTITY: installed=relocated=release, sanitizer differs

## Run 6: Linux portable run 2 at FINAL REF

Recorded in 24-LINUX-RUN.md, section "Run 2 (FINAL REF)": `LINUX RUN 2: EXECUTED FAILED`, one failing suite (`holly_mutation_lane`, 60 s per-test timeout on the translated run), classified as a platform difference and given a deferred disposition row `LINUX2-holly_mutation_lane`. PAIR before=ok after=ok. Evidence: `linux2-final.json` SHA-256 `c8293766333799cafc278f317bb2775470cffa6c21038d2ba978fa98b124a745`, `linux2-final.junit.xml` `7c14da5ae0d2129414d295e5a1220cd6b5992595d535c4a856ed902c4c8b3df0`, `linux2-final.check.json` `5654b4ee9cc4c786d2acf04a22b02b5c010388944daa67273d3f2ce8eaed7aa4`.

## Run 7: native paced lane (last, background only, own window unavailable)

Started after the Linux run ended, alone, in the background, directly started bundle executable, no window activation, no focus. Commands: `check_paced_host.py --build-dir build-p24f-release --config Release --scratch build-phase14 --toolchain build-phase9 --timeout 60 verify-positive`, then `verify-controls`, then `qualify_paced.py --release build-p24f-release --sanitizer build-p24f-san --scratch build-phase14 --toolchain build-phase9 --output build-phase14/qualification.json`. All three exit 0. Load at the start 7.10 6.12 6.35 (the lane needs no quiet host).

PAIR before=ok after=ok

PASS: paced native positive mode=background ticks=19 draws=40 responder=3 resets=1 own-window=unavailable

INFO: paced native run=8b2577bb501e46949bf6138bd6f3146d build=2.0s native=0.5s total=2.7s

CONTROL paced-native wrong-pixel reason=WRONG_EXPECTED_PIXEL

CONTROL paced-native missing-output reason=MISSING_OUTPUT

CONTROL paced-native suppress-input reason=SUPPRESSED_INPUT

PASS: paced native controls 3/3

INFO: paced native run=12df04d81bb648f588668142a3f80b95 build=1.7s native=0.8s total=2.8s

PASS: paced qualification release=0ba1670186d748ccbad2674643e0ded9 sanitizer=fcd834cd1db04a66b1f952d79d96a28a native=8b2577bb501e46949bf6138bd6f3146d own-window=unavailable

The qualification names the FINAL REF Release run (0ba16701...) and the passing FINAL REF sanitizer run (fcd834cd...). The native preflight of plan 24-06 was AVAILABLE and the final lane passed, so there is no native discrepancy. Evidence (ignored directory): `native-qualification.json` SHA-256 `004cb6f426423ff6a57dc9608d47a228a585e09e0254466bf42c536e62788045`, `native-positive-record.json` `b50e2ded6681eb8c1a73797f8171b4f0be3375722d89ad608d52eb77ddd2487d`, `native-controls-record.json` `ebf717697fa9fbab445276b8a720fbd362f67a3a02fdfd619f05ccef3235ff23`, `native-paced-controls.json` `d80ec848862f9e00fe1912e2437ded6544aa64ed736325e9197fa71384438297`, `native-paced-positive.json` `ea0e5485fd503a3ce7b49a8b7584e496d668870209a96eeb1366ad28e511f48f` (a record older than this run; kept because the lane's hashed inputs name it), `native-latest.json` `6e9ba3ec453d0933de9e6fe06c3d24bc2ae67a58e9c2c08d109b1432436733c1`. The lane checks the host's software-rendered pixels from a directly started executable; it is not LaunchServices delivery, physical display output, audible sound or console timing.

## Run table

| Run | Scope | Result | Counts | Seconds (report) | Identity prefix | Evidence file | SHA-256 prefix |
|---|---|---|---|---|---|---|---|
| 1 | clean detached clone, portable | passed | 52 portable | 94.656 | dreamblast-851ef825aed6 | final-clone-check.json | fcf629880fe3 |
| 2 | Release full check | passed | 52 portable, 21 local | 99.256 | dreamblast-851ef825aed6 | final-release-check.json | 57f451062e78 |
| 3a | sanitizer full check, attempt 1 | FAILED (tests-portable bound 180 s, 41 of 52 passed) | 41 of 52 | 185.494 | dreamblast-d3af846e5a19 | final-sanitizer-attempt1-check.json | 4cee571e3182 |
| 3b | sanitizer full check, attempt 2 | passed (margin 3.189 s) | 52 portable, 21 local | 287.856 | dreamblast-d3af846e5a19 | final-sanitizer-check.json | fccb85499b6a |
| 4 | integer judge hash and float closure | passed | 49 files, 1922 admitted, 9/9 controls | about 2 | Release harness | integer-judge.out | 626c4dd0c9e7 |
| 5 | video guest identity installed and relocated | passed | 2 of 2 equal the Release identity | n/a | dreamblast-851ef825aed6 | release-video-controls.json | de683627c61d |
| 6 | Linux portable run 2 (amd64 translated) | EXECUTED FAILED (1 of 52, platform difference) | 51 passed, 1 timeout | 318.314 | linux build dreamblast-7223f2edbc8c | linux2-final.json | c8293766333 |
| 7 | native paced lane | passed | positive, controls 3/3, qualification | about 6 (tool 2.7 + 2.8 + about 1) | Release run 0ba16701, sanitizer fcd834cd | native-qualification.json | 004cb6f42642 |

QUAL RECORD: COMPLETE (one failed attempt and one executed-failed Linux suite are recorded above, not hidden)
