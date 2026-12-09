---
phase: 21-compiled-float-guest-debt-and-closeout
plan: "07"
recorded: 2026-12-05
---

# Phase 21 qualification record

> Everything above the section "Re-qualification at FINAL REF 2" is the plan 21-07 record at FINAL REF 1. It is superseded and kept as history only: product files changed afterwards (tools/check.py, tools/verification.py, tools/linux_portable.py, tools/float_guest.py, tests/consumer/float.c, tests/fixtures/sh4/compiled_float.json, tests/fixtures/sh4/float_literals.json, tests/required-controls.json, tests/test_float_guest.py, tests/test_harness.py, tests/test_linux_portable.py, tests/test_tier_contract.py, README.md, docs/compiled-guest.md, docs/verification.md). Its runs, counts, hashes and native records are not evidence for the current tree.

FINAL REF 1 (SUPERSEDED): f747044f7d288b82e22e87d041c3a6c43581a8c6

Core commit (`git log -1 --format=%H -- src include`): `2c2a565dfcadc4509a750e5ecc3717c85d676c97`, equal to the freeze record. Core total 2767 of 3150, API revision 6.

Rules used by every run below: identity and cleanliness are measured over product files only (everything outside the planning directory): `git diff --quiet "$REF" HEAD -- . ':!.planning'` and an empty `git status --porcelain -- . ':!.planning'`, with REF the line above, checked before and after each run, plus `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py`. Planning commits after FINAL REF are allowed. Any product-file change after FINAL REF invalidates this evidence and needs a new final reference and a full rerun. The clean clone and the Linux run detach at FINAL REF itself.

The final public wording (the section "What is and is not qualified" in the verification guide, README and compiled guide pointers) was committed before FINAL REF; FINAL REF is that commit.

## Run 1: clean detached clone, portable tier

Command: `git clone --no-local --quiet . build-p21-clone`, `git -C build-p21-clone checkout --quiet --detach f747044f7d288b82e22e87d041c3a6c43581a8c6`, then inside the clone `DREAMBLAST_BUILD_DIR=build-clone-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable`, run in the background.

- Result: `PASS: fresh executed evidence validated; tier portable (no compiled or interactive guest evidence); timings in build-local evidence/check.json`; exit 0; outcome passed, tier portable, 47 suites executed.
- Build identity: `dreamblast-a35c9fc912888756785144983ea7ebab806cd5e4ef6b69832e1f453858c763b9`.
- Cost lines: `COST tier=portable suites=47 seconds=58.581`; slowest `measurement_contract` 9.293, `float_mutation_lane` 5.905, `installed_consumer` 5.024, `serial_mutation_lane` 4.908, `host_driver_contract` 3.864.
- Seconds: check total 64.713 (report), wall 65 (clone start to end).
- The clone had no retained toolchain or corpus. The product-only identity pair held before and after (`git diff --quiet` over product files and an empty product status).
- p21-final line re-validated live at this reference: `PASS: core_bound record stage=p21-final total=2767 limit=3150 verdict=WITHIN`.

## Run 2: Release full check (background, alone)

Command: `DREAMBLAST_BUILD_DIR=build-p21-release CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DDREAMBLAST_SANITIZERS=OFF`. Exit 0; `PASS: fresh executed evidence validated; timings in build-local evidence/check.json`.

- outcome passed, tier full, configuration Release, 64 suites executed, 24 float guest observations.
- Build identity: `dreamblast-a35c9fc912888756785144983ea7ebab806cd5e4ef6b69832e1f453858c763b9` (equal to the clean-clone portable identity, as expected for one source tree).
- Seconds: check total 79.775 (wall 80); stages configure 0.549, build 5.767, inventory 0.012, tests-portable 63.158, tests-local 9.503, evidence 0.308.
- Costs: `COST tier=portable suites=47 seconds=63.131`; `COST tier=local_toolchain suites=17 seconds=9.486`; slowest `measurement_contract` 8.691, `float_mutation_lane` 7.025, `installed_consumer` 6.010, `serial_mutation_lane` 5.580, `host_driver_contract` 3.859 (the second invocation ran the portable suites first, then the local-toolchain suites).
- Delivery wait: not measured (no `delivery_wait_seconds` key in the report).
- Evidence copies in `build-p21-evidence/` (ignored, never committed), SHA-256:
  - `release-check.json` `5a969cd2aae03c37dab3bb619abbf31993c851ff83897b51341edd6f0ffcab46`
  - `release-ctest.xml` `a85c700b66fe4e26ae49eb15d2107182758e9787519cd3bb1c31df7df15b58c8`
  - `release-float-controls.json` `71c04fc17f6b0971735fc607224a04711bfb4ff5e1a3011658affc433999382a` (equal to `float_guest.controls_sha256` in the report)
- Product identity pair held before and after.

## Run 3: Clang sanitizer full check (background, after Release ended)

Command: `DREAMBLAST_BUILD_DIR=build-p21-san CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON`. Exit 0; same PASS line. This is Clang with AddressSanitizer and UndefinedBehaviorSanitizer on the native macOS host; a Linux sanitizer run is not part of the evidence.

- outcome passed, tier full, configuration Debug, 64 suites executed, 24 float guest observations.
- Build identity: `dreamblast-2034aac75ef3eccab31...` (prefix; differs from the Release identity, as required).
- Seconds: check total 123.489 (wall 124); stages configure 0.68, build 5.09, tests-portable 82.29, tests-local 34.76, evidence 0.26.
- Costs: `COST tier=portable suites=47 seconds=82.267`; `COST tier=local_toolchain suites=17 seconds=34.742`; slowest `integer_vectors` 14.456, `measurement_contract` 9.294, `installed_consumer` 8.775, `float_mutation_lane` 6.058, `float_vectors` 5.147.
- Delivery wait: not measured.
- Evidence copies, SHA-256: `san-check.json` `94c0c04b7695305903a16270cc74606c8cd8136ea228ed84f842e7a6a8339b20`; `san-ctest.xml` `5a444ecbc4211124612c35683aac58591927ea6d0bbf6c29826cdc8c08850cf2`; `san-float-controls.json` `1485291431e4b705f56208239e5afb4dc58363a10f7a73cf8ba16044518f589e`.
- Product identity pair held before and after.

## Run 4: vector lane and float guest on the same final artifact

Against the Release build (`build-p21-release/db-vector-judge`, the binaries the Release check ran):

- `python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build-p21-release/db-vector-judge` printed `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`.
- The integer judge output hash equals `build-vectors/integer-judge.sha256` (the diff printed nothing, exit 0).
- Identity: the Release `build_identity` equals the contents of `build-p21-release/identity-Release.txt` and equals `core_identity` of the `installed` and `relocated` float guest journeys in `release-float-controls.json` (all `dreamblast-a35c9fc9...c763b9`); the float guest block's `controls_sha256` equals the hash of that copy. The Release report's float_vectors, integer_vectors and float_guest_contract suites are among the 64 passed.
- Note: the compiled, interactive and paced guest blocks of the report carry manifest, image, observation and control hashes, not a per-block identity string; the one `build_identity` key is check-level. They passed in the same full check on the same build, which is what is recorded; no per-block identity is claimed.

## Run 5: second Linux portable run (alone, background)

Recorded in full in 21-LINUX-RUN.md, section "Run 2". Result: `LINUX RUN 2: UNAVAILABLE` with reason code `invalid_runtime_evidence`. The container check ran configure 1.610 s, build 27.976 s and inventory 0.062 s, then its tests stage reached the stage bound of 180 s (`TimeoutExpired`, no ctest report), so no JUnit file exists and the tool refused the record. Elapsed 212.772 s. No suite result exists. Classified as a tool bound too tight for 47 suites under amd64 translation on a loaded host (inferred, not reproduced); not a Core defect. Not re-run. Next actor: project owner, through a fix plan and a new final reference.

## Run 6: native paced lane (last, background only, direct bundle executable)

Commands (each started after the previous ended, in the background, no focus taken, no signing or LaunchServices delivery, own-window `unavailable`):

- `python3 -I tools/check_paced_host.py --build-dir build-p21-release --config Release --scratch build-phase14 --toolchain build-phase9 --timeout 60 verify-positive`: `PASS: paced native positive mode=background ticks=19 draws=40 responder=3 resets=1 own-window=unavailable`; run 92227db7840945e8aaab505289e19e08, build 2.3 s, native 0.5 s, total 3.1 s (wall about 4 s).
- the same arguments with `verify-controls`: `CONTROL paced-native wrong-pixel reason=WRONG_EXPECTED_PIXEL`, `CONTROL paced-native missing-output reason=MISSING_OUTPUT`, `CONTROL paced-native suppress-input reason=SUPPRESSED_INPUT`, `PASS: paced native controls 3/3`; run dd0a1e02824e40119c6f67b7439ed70c, build 2.1 s, native 1.0 s, total 3.3 s (wall about 3 s).
- `python3 -I tools/qualify_paced.py --release build-p21-release --sanitizer build-p21-san --scratch build-phase14 --toolchain build-phase9 --output build-phase14/qualification.json`: `PASS: paced qualification release=93efee0a4c064a24ae98f2951254b389 sanitizer=dda963c200884cf4940e9cf2c1d11dae native=92227db7840945e8aaab505289e19e08 own-window=unavailable`; under one second.
- Records copied immediately with exact names into `build-p21-evidence/`, SHA-256: `native-positive.json` `18d9e488b987cb4e1b864ba67c034aa108fd8e0475bf18220d9f408ee9f69c7d`; `native-controls.json` `4e522dc1a2b6bc197260e98e32269e36ab19805db12c38cb0c342fc623d417f1`; `paced-qualification.json` `3cf327282b6c1f32a35397d59f2deec7465f61f8557d1448f2943509030f5132`.
- Stale retained records: plan 21-01 edited `tools/check_paced_host.py`, which is a hashed input of the native record. The record of this run lists that input at `4c6fb4bb73d502e6ecc28d4b0b5a8f74c475cd6c1a2a718b334528610710aa3e`, equal to `shasum -a 256 tools/check_paced_host.py` on this tree. Every native record and qualification hash retained from an earlier phase is stale for this tree; the three records above replace them and are the first whose input hashes include that edit.
- The lane checks the host's software-rendered pixels from a directly started bundle executable; it is not LaunchServices delivery, physical display output or console timing.

NATIVE LANE 1 (SUPERSEDED): EXECUTED PASSED

## Run table

| Run | Configuration | Result | Suites | Seconds (report) | Identity prefix | Evidence |
|---|---|---|---|---|---|---|
| clean detached clone | portable tier | passed | 47 of 47 | 64.713 (wall 65) | `dreamblast-a35c9fc9` | clone check.json (ignored) |
| Release | full tier | passed | 64 of 64 | 79.775 (wall 80) | `dreamblast-a35c9fc9` | release-check.json `5a969cd2...` |
| Sanitizer (Clang, ASan and UBSan, macOS) | full tier, Debug | passed | 64 of 64 | 123.489 (wall 124) | `dreamblast-2034aac7` | san-check.json `94c0c04b...` |
| float vector lane | on the Release binaries | passed | `files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected` | not separately timed | | |
| integer judge hash | on the Release binaries | equal to baseline | | | | |
| float guest | Release float block | 24 observations, one identity | | | | release-float-controls.json `71c04fc1...` |
| second Linux run | translated linux/amd64 container | UNAVAILABLE `invalid_runtime_evidence` | none counted (47 expected) | 212.772 | | final.json in scratch |
| native paced lane | Release, direct bundle, background | passed | positive, 3 of 3 controls, qualification | 3.1 + 3.3 + under 1 | | native-positive.json `18d9e488...` |

Delivery wait: not measured (no value supplied).

Product identity pair before and after every run: held. Core pin: `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py` held.

QUAL RECORD 1 (SUPERSEDED): COMPLETE

## Re-qualification at FINAL REF 2

> This section is the plan 21-08 record at FINAL REF 2. It is superseded because tests/test_harness.py changed afterwards (commit f91768ad43f96c8f030bb4000ec2ac95e02614df, the only product file that differs from FINAL REF 2 to the current tree). It is kept as history only and is not evidence for the current tree.

FINAL REF 2 (SUPERSEDED): 4cf40a92ce1734a025669b3744ac1ea90306bef7

Plan 21-08, recorded 2026-12-05. Core commit (`git log -1 --format=%H -- src include`): `2c2a565dfcadc4509a750e5ecc3717c85d676c97`, equal to the freeze record.

Rules: identity and cleanliness are measured over product files only: `git diff --quiet "$REF" HEAD -- . ':!.planning'` and an empty `git status --porcelain -- . ':!.planning'`, REF read from the line above, before and after each run, plus `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py`. Planning commits after FINAL REF 2 are allowed. Any product-file change after it invalidates this evidence and needs a new final reference and a full rerun. The clone and the Linux run detach at FINAL REF 2 itself.

The build identity names the frozen Core, so it is expected to equal FINAL REF 1's identity; this run is distinguished by its run_id values, its own build directories (prefix p21b) and the product-only identity pair.

Public count sweep (before FINAL REF 2): 64 suites, 47 portable, 17 local-toolchain; provenance controls=35; Linux contract 41; tier contract 31 of 31; ledger 486 entries; literal, model, mutant, vector and guest control numbers equal the printed lines of the last full check. No count needed a change; only the Linux wording changed (public commit `4cf40a92`).

## Run 1: clean detached clone, portable tier

`git clone --no-local --quiet . build-p21b-clone`, `git -C build-p21b-clone checkout --quiet --detach 4cf40a92ce1734a025669b3744ac1ea90306bef7`, then inside the clone `DREAMBLAST_BUILD_DIR=build-clone-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable`, background. Exit 0; `PASS: fresh executed evidence validated; tier portable (no compiled or interactive guest evidence); timings in build-local evidence/check.json`.

- outcome passed, tier portable, 47 suites executed, `tests_timeout_seconds` 180, run_id `28d5dedb3c864e67a78ff741431ccb12`, identity `dreamblast-a35c9fc912888756785144983ea7ebab806cd5e4ef6b69832e1f453858c763b9`.
- Seconds: check total 56.532 (wall 56); stages configure 0.474, build 4.967, inventory 0.009, tests 51.042, evidence 0.004.
- Costs: `COST tier=portable suites=47 seconds=51.021`; slowest `measurement_contract` 7.695, `float_mutation_lane` 4.944, `installed_consumer` 4.095, `serial_mutation_lane` 3.921, `host_driver_contract` 3.811.
- p21-final line re-validated live at FINAL REF 2: `PASS: core_bound record stage=p21-final total=2767 limit=3150 verdict=WITHIN`.
- Evidence (ignored): `clone-check.json` `e5c5fe2311ab8ff56378d5007c3f531104ab4eaf269d8e2c697d6dc260bd6d93`; `clone-run.log` `384f4043c2c5504015a04a96fc612a22ee666c542045bde15da623fb6bc0d0d8`.

## Run 2: Float guest admission and Release full check (background, alone)

`python3 -I tools/float_guest.py admit` printed `PASS: float admission` with the retained manifest (no rebuild was needed). Then `DREAMBLAST_BUILD_DIR=build-p21b-release CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DDREAMBLAST_SANITIZERS=OFF`. Exit 0, same PASS line.

- outcome passed, tier full, Release, 64 suites executed, 24 float guest observations, `tests_timeout_seconds` 180, stage order configure, build, inventory, tests-portable, tests-local, evidence, control ledger equal to the last pin of tools/verification.py (486 entries), run_id `6714339a3a3e4fbbb354c03b2873670a`.
- Build identity `dreamblast-a35c9fc912888756785144983ea7ebab806cd5e4ef6b69832e1f453858c763b9` (equal to FINAL REF 1's, as expected: it names the frozen Core).
- Seconds: check total 65.959 (wall 66); stages configure 0.499, build 4.883, inventory 0.009, tests-portable 51.969, tests-local 8.003, evidence 0.253.
- Costs: `COST tier=portable suites=47 seconds=51.948`; `COST tier=local_toolchain suites=17 seconds=7.989`; slowest `measurement_contract` 7.680, `float_mutation_lane` 4.888, `installed_consumer` 4.815, `serial_mutation_lane` 3.859, `host_driver_contract` 3.812.
- Delivery wait: not measured (no `delivery_wait_seconds` key; none supplied).
- Evidence (ignored): `release-check.json` `ea6bd9e7802e6fd25615548dae65b7c4dc6a568fd80407bdbe6ef653b3b49e32`; `release-ctest.xml` `7207b0847bc8661a6010a9ab75b607dceb4633e67d2a02d4194460ad24a83217`; `release-float-controls.json` `2cf585fc8e27c758d1304a1ff8743d10d51023d78190a6012225953c0424b228` (equal to `float_guest.controls_sha256`); `release-run.log` `f79716ae64a03a398936d9fa38b3cd6c355ecb231f5c92cad3960a3ce85a44e7`.

## Run 3: Clang sanitizer full check (background, after Release ended)

`DREAMBLAST_BUILD_DIR=build-p21b-san CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON`. Exit 0, same PASS line. Clang with AddressSanitizer and UndefinedBehaviorSanitizer on the native macOS host; a Linux sanitizer run is not part of the evidence.

- outcome passed, tier full, Debug, 64 suites, 24 float guest observations, `tests_timeout_seconds` 180, same stage order and ledger pin, run_id `68b193b2fc26463396e3ef62d9ac29c4`, identity `dreamblast-2034aac75ef3eccab3182a005205a9bae62439ec566ef3ecd703734a04f0346e` (differs from Release, as required).
- Seconds: check total 102.956 (wall 104); stages configure 0.495, build 3.676, inventory 0.012, tests-portable 69.885, tests-local 28.3, evidence 0.241.
- Costs: `COST tier=portable suites=47 seconds=69.863`; `COST tier=local_toolchain suites=17 seconds=28.287`; slowest `integer_vectors` 11.325, `measurement_contract` 7.740, `installed_consumer` 6.876, `float_mutation_lane` 4.890, `float_vectors` 4.138.
- Delivery wait: not measured.
- Evidence (ignored): `san-check.json` `89a958383ea70c054fcb9a49a5e9bf1357e59cf54049e051547c9784da68683d`; `san-ctest.xml` `f6a3c4b48bd4e392238afb8658c209f97b019057e9b71cfd02d95e0f4a4573af`; `san-float-controls.json` `3236385c6812338363f6dcbc133af547f72713baee55a77dcd3997b347cbf5b5`; `san-run.log` `3b959fb6cd03fadbe3e53956d9dd220e91ea7fb41ac12a17e9213d9e99157ed1`.

## Run 4: vector lane and float guest on the same final artifact

Against `build-p21b-release/db-vector-judge`:

- `python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build-p21b-release/db-vector-judge` printed `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected` (equal to the frozen-Core expectation).
- The integer judge output hash equals `build-vectors/integer-judge.sha256` (diff printed nothing).
- Identity: the Release `build_identity` equals the contents of `build-p21b-release/identity-Release.txt` and the `core_identity` of the `installed` and `relocated` float guest journeys in `release-float-controls.json`; Release and sanitizer identities differ; this run is distinguished from FINAL REF 1 by its run_id values, its p21b directories and the product-only pair.
- Public count cross-check against the Release run's printed lines (`release-ctest.xml`): literals 8,306 in 17 groups, 498 model literals, 29 of 29 named mutants killed with 8 of 8 self-controls, 1,922 records, 49 files, 22,578 excluded, 16 failing guest controls: every public number matched (command exit 0, no stale public number).

## Run 5: Linux portable run 3 (alone, background)

Recorded in 21-LINUX-RUN.md, section "Run 3 (plan 21-08, FINAL REF 2)", with the host quietness record. Result: `LINUX RUN 3: EXECUTED FAILED`: 47 of 47 portable suites executed, 46 passed, one failed (`harness_contract`, classified test defect: its assertion of the default 180 second bound sees the 600 second bound that the Linux route exports). Elapsed 206.604 s; container test stage 179.59 s of its 600 s bound. Not retried. No Core defect.

## Run 6: native paced lane (last, background only, direct bundle executable)

Each command started after the previous ended, in the background, no focus taken, no signing, no LaunchServices delivery, own-window `unavailable`:

- `python3 -I tools/check_paced_host.py --build-dir build-p21b-release --config Release --scratch build-phase14 --toolchain build-phase9 --timeout 60 verify-positive`: `PASS: paced native positive mode=background ticks=19 draws=40 responder=3 resets=1 own-window=unavailable`; run e93fc79c061b4817bc192dfd13c2931f, build 2.0 s, native 0.5 s, total 2.7 s (wall 3 s).
- same arguments with `verify-controls`: `CONTROL paced-native wrong-pixel reason=WRONG_EXPECTED_PIXEL`, `missing-output reason=MISSING_OUTPUT`, `suppress-input reason=SUPPRESSED_INPUT`, `PASS: paced native controls 3/3`; run 29b5843d49244f9fb2c43a1afa570943, build 1.7 s, native 0.9 s, total 2.8 s (wall 3 s).
- `python3 -I tools/qualify_paced.py --release build-p21b-release --sanitizer build-p21b-san --scratch build-phase14 --toolchain build-phase9 --output build-phase14/qualification.json`: `PASS: paced qualification release=6714339a3a3e4fbbb354c03b2873670a sanitizer=68b193b2fc26463396e3ef62d9ac29c4 native=e93fc79c061b4817bc192dfd13c2931f own-window=unavailable`; under one second.
- Records copied immediately with exact names (ignored, never committed), SHA-256: `native-positive.json` `246f846b35da7066bfcfdd7b61bb7621d4734e921c0d3f4805690c185691c8be`; `native-controls.json` `8876b42c5755c77fecfdb7a5d75b6916817fa16765cd5d1e65ef7cf61c7e5bf5`; `paced-qualification.json` `2fb346b82ac8bb37ce2fff4afc55fba91120dffd0133acca7581ef1b9c5971fd`; `native-run.log` `3f5ef4850446976982fa5d19f1a9edb1e895c62156d5b365f0948c2e16a1653b`.
- The native record's hashed inputs include `tools/check_paced_host.py` at `4c6fb4bb73d502e6ecc28d4b0b5a8f74c475cd6c1a2a718b334528610710aa3e`, equal to `shasum -a 256 tools/check_paced_host.py` on this tree. Every native record from plan 21-07 or earlier is superseded for this tree (the 21-07 copies stay in `build-p21-evidence`).
- The lane checks the host's software-rendered pixels from a directly started bundle executable; it is not LaunchServices delivery, physical display output or console timing.

NATIVE LANE 2 (SUPERSEDED): EXECUTED PASSED

## Run table

| Run | Configuration | Result | Suites | Seconds (report) | Identity prefix, run_id | Evidence |
|---|---|---|---|---|---|---|
| clean detached clone | portable tier | passed | 47 of 47 | 56.532 (wall 56) | `dreamblast-a35c9fc9`, `28d5dedb` | `clone-check.json` `e5c5fe23...` |
| Release | full tier | passed | 64 of 64 | 65.959 (wall 66) | `dreamblast-a35c9fc9`, `6714339a` | `release-check.json` `ea6bd9e7...` |
| Sanitizer (Clang, ASan and UBSan, macOS) | full tier, Debug | passed | 64 of 64 | 102.956 (wall 104) | `dreamblast-2034aac7`, `68b193b2` | `san-check.json` `89a95838...` |
| float vector lane | on the Release binaries | passed | `files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected` | not separately timed | | |
| integer judge hash | on the Release binaries | equal to baseline | | | | |
| float guest | Release float block | 24 observations, one identity | | | | `release-float-controls.json` `2cf585fc...` |
| Linux run 3 | translated linux/amd64 container, FINAL REF 2 | EXECUTED FAILED (one test defect) | 47 executed, 46 passed, 1 failed | 206.604 | | `linux3-final.json` `524d6959...` |
| native paced lane | Release, direct bundle, background | passed | positive, 3 of 3 controls, qualification | 2.7 + 2.8 + under 1 | `e93fc79c` | `native-positive.json` `246f846b...` |

Delivery wait: not measured (no value supplied).

Product identity pair before and after every run: held (checked before and after each of the clone, Release, sanitizer, vector, Linux and native runs). Core pin: `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py` held. No tracked product file was edited after FINAL REF 2.

Linux run 3 evidence copies (ignored), SHA-256: `linux3-final.json` `524d695952d369b800f76f94fdcaa3627f1137dfb825501d27135d420bd414ea`; `linux3-final.check.json` `9a46014893a179d269158a88eca5bd3e09b8888f6958bbf5b086c843ff9219de`; `linux3-final.junit.xml` `8b00ed6b6296213ea444ae3766a3e58c6964179b8bcf338db2f248b821abb24e`; `linux3-quiet.log` `f835fca5f05a052fbf94eeb41b54b181a6b1b2fdb04f346261ce3f4bf6a9dadb`; `linux3-run.log` `32addf8f94dceb1bc09d3c910676512ba90d85bc5de4a73a8acc9366c714011b`.

QUAL RECORD 2 (SUPERSEDED): INCOMPLETE a run failed: Linux run 3 executed and one portable suite (`harness_contract`) failed as a test defect; the fix is a new plan with a new final reference

## Re-qualification at FINAL REF 3

FINAL REF: 8be14160602a58af1c4a1b777a1dbdf3f64f62e2

Plan 21-09, recorded 2026-12-05. Core commit (`git log -1 --format=%H -- src include`): `2c2a565dfcadc4509a750e5ecc3717c85d676c97`, equal to the freeze record. Hermetic fix commit `f91768ad43f96c8f030bb4000ec2ac95e02614df` (tests/test_harness.py; see 21-LINUX-FIX.md): the product-file difference from FINAL REF 2 is `git diff --name-only 4cf40a92ce1734a025669b3744ac1ea90306bef7 HEAD -- . ':!.planning'` = `tests/test_harness.py` only. The reference is the planning commit at HEAD; no product file differs from the fix commit.

Rules: identity and cleanliness are measured over product files only: `git diff --quiet "$REF" HEAD -- . ':!.planning'` and an empty `git status --porcelain -- . ':!.planning'`, REF read from the line above, before and after each run, plus `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py`. Planning commits after FINAL REF 3 are allowed. Any product-file change after it invalidates this evidence and needs a new final reference and a full rerun, which is a decision for the project owner under the loop cap. The clone and the Linux run detach at FINAL REF 3 itself.

The build identity names the frozen Core, so it is expected to equal FINAL REF 1's and FINAL REF 2's; this run is distinguished by its run_id values, its own build directories (prefix p21c) and the product-only identity pair.

Public wording and count sweep (before FINAL REF 3): the outcome-independent Linux wording, the first-run history phrases, the suite inventory (64 suites, 47 portable, 17 local-toolchain, "it lists 47 now" in both files), provenance controls (printed `controls=35` is the current count; public text equals it), Linux contract 41, tier contract 31 of 31, ledger 486 entries and the whole public evidence contract all held. No count needed a change; no public file changed.

p21-final line re-validated live: `PASS: core_bound record stage=p21-final total=2767 limit=3150 verdict=WITHIN`.

## Run 1: clean detached clone, portable tier

`git clone --no-local --quiet . build-p21c-clone`, `git -C build-p21c-clone checkout --quiet --detach 8be14160602a58af1c4a1b777a1dbdf3f64f62e2`, then inside the clone `DREAMBLAST_BUILD_DIR=build-clone-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable`, background. Exit 0; `PASS: fresh executed evidence validated; tier portable (no compiled or interactive guest evidence); timings in build-local evidence/check.json`.

- outcome passed, tier portable, 47 suites executed, `tests_timeout_seconds` 180, run_id `7b2463c5b21549ab9baf0570d9b3ec28`, identity `dreamblast-a35c9fc912888756785144983ea7ebab806cd5e4ef6b69832e1f453858c763b9`.
- Seconds: check total 53.672 (wall 54); stages configure 0.488, build 4.729, inventory 0.010, tests 48.405, evidence 0.003.
- Costs: `COST tier=portable suites=47 seconds=48.384`; slowest `measurement_contract` 7.144, `float_mutation_lane` 4.560, `installed_consumer` 3.870, `host_driver_contract` 3.861, `serial_mutation_lane` 3.538.
- Evidence (ignored): `clone-check.json` `6c34d21a9e2b5a135b37b70f0766a264180b7a38cd33876db89ed3279b63a9ef`; `clone-run.log` `a90c2628345b6b37ee949682061f8901daad8ce8857d48f6066b9a31243b8374`.

## Run 2: Float guest admission and Release full check (background, alone)

`python3 -I tools/float_guest.py admit` printed `PASS: float admission` with the retained manifest (no rebuild was needed). Then `DREAMBLAST_BUILD_DIR=build-p21c-release CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DDREAMBLAST_SANITIZERS=OFF`. Exit 0, `PASS: fresh executed evidence validated; timings in build-local evidence/check.json`.

- outcome passed, tier full, Release, 64 suites executed, 24 float guest observations, `tests_timeout_seconds` 180, stage order configure, build, inventory, tests-portable, tests-local, evidence, control ledger equal to the last pin of tools/verification.py (486 entries), run_id `e8241aca9f8b42f39c8ad5f4b93d5a29`.
- Build identity `dreamblast-a35c9fc912888756785144983ea7ebab806cd5e4ef6b69832e1f453858c763b9` (equal to FINAL REF 1's and FINAL REF 2's, as expected: it names the frozen Core).
- Seconds: check total 62.35 (wall 62); stages configure 0.475, build 4.564, inventory 0.010, tests-portable 49.458, tests-local 7.292, evidence 0.222.
- Costs: `COST tier=portable suites=47 seconds=49.439`; `COST tier=local_toolchain suites=17 seconds=7.279`; slowest `measurement_contract` 7.185, `float_mutation_lane` 4.505, `installed_consumer` 4.451, `host_driver_contract` 3.849, `serial_mutation_lane` 3.518.
- Delivery wait: not measured (no `delivery_wait_seconds` key; none supplied).
- Host proof of the hermetic suite (background, bounded at 120 s, after the Release run ended): `DREAMBLAST_TESTS_TIMEOUT_SECONDS=600 python3 -I tests/test_harness.py build-p21c-release/dreamblast-headless build-p21c-release/identity-Release.txt` exit 0 in 1 s, and the same command without the variable exit 0 in 2 s, both printing `PASS: harness_contract actual-core classifications, bounded host doubles, invalid evidence and the check evidence wiring rejected`. This is a host proof of the fix only, not a Linux result (run 5 below is the proof that counts).
- Evidence (ignored): `release-check.json` `37a453b9ac978f3828fa1166828488cfea20ef9379db5e915aa4f7541326a38f`; `release-ctest.xml` `855e17d79cc14b623c6ed5deea0ba756d9ef075146f13362565276af77e984f2`; `release-float-controls.json` `2cf585fc8e27c758d1304a1ff8743d10d51023d78190a6012225953c0424b228`; `release-run.log` `9fa07b90c0a7b2103ebbfcb83894d1de1a2189bef443ce48c7392a2824bb69ff`; `harness-proof.log` `c0015005f50c7815e9922d9705d53e4bf4550e1884a77ad9893874ad1c296171`; `harness-exported.log` and `harness-unset.log` (identical output) `dd7f8e989e179b25ead7e30f21c81f338cbf43d278466f8c9c2f765383035c8c`.

## Run 3: Clang sanitizer full check (background, after the harness proof ended)

`DREAMBLAST_BUILD_DIR=build-p21c-san CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON`. Exit 0, same PASS line. Clang with AddressSanitizer and UndefinedBehaviorSanitizer on the native macOS host; a Linux sanitizer run is not part of the evidence.

- outcome passed, tier full, Debug, 64 suites, 24 float guest observations, `tests_timeout_seconds` 180, same stage order and ledger pin, run_id `b4b3bc0cbe6d46c89153e5d5025bf50d`, identity `dreamblast-2034aac75ef3eccab3182a005205a9bae62439ec566ef3ecd703734a04f0346e` (differs from Release, as required).
- Seconds: check total 98.909 (wall 99); stages configure 0.435, build 3.393, inventory 0.010, tests-portable 66.964, tests-local 27.561, evidence 0.229.
- Costs: `COST tier=portable suites=47 seconds=66.944`; `COST tier=local_toolchain suites=17 seconds=27.549`; slowest `integer_vectors` 11.204, `measurement_contract` 7.350, `installed_consumer` 6.135, `float_mutation_lane` 4.520, `host_driver_contract` 3.822.
- Delivery wait: not measured.
- Evidence (ignored): `san-check.json` `848358c8a278b2c724f9412cc16272f8b5d146ba3ba9af76d08123ddc3584196`; `san-ctest.xml` `5f369f8dca29a6b5cd25b44beae90e4f36cd9111ca7749e79f88a290883abdaa`; `san-float-controls.json` `3236385c6812338363f6dcbc133af547f72713baee55a77dcd3997b347cbf5b5`; `san-run.log` `76913e9ee8ffb1bb3457a1fa303df95817913c4cbb53e8c405eb63a7b8377364`.

## Run 4: vector lane and float guest on the same final artifact

Against `build-p21c-release/db-vector-judge`:

- `python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build-p21c-release/db-vector-judge` printed `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected` (equal to the frozen-Core expectation).
- The integer judge output hash (`626c4dd0c9e7c5a41069f01e0596bca4f9994088379e880e5a81beff14a47303`) equals `build-vectors/integer-judge.sha256` (diff printed nothing).
- Identity: the Release `build_identity` equals the contents of `build-p21c-release/identity-Release.txt` and the `core_identity` of the `installed` and `relocated` float guest journeys in `release-float-controls.json`; Release and sanitizer identities differ; this run is distinguished from FINAL REF 1 and FINAL REF 2 by its run_id values, its p21c directories and the product-only pair.
- Public count cross-check against the Release run's printed lines (`release-ctest.xml`): literals 8,306 in 17 groups, 498 model literals, 29 of 29 named mutants killed with 8 of 8 self-controls, 1,922 records, 49 files, 22,578 excluded, 16 failing guest controls: every public number matched (command exit 0, no stale public number).

## Run 5: Linux portable run 4 (alone, background)

Recorded in 21-LINUX-RUN.md, section "Run 4 (plan 21-09, FINAL REF 3)", with the host quietness record (first sample 4.03, quiet at once). Result: `LINUX RUN 4: EXECUTED PASSED`: 47 of 47 portable suites executed and passed, none failed, errored or skipped, including `harness_contract` under the 600 s Linux route bound. Elapsed 222.689 s; container tests stage 193.35 s of its 600 s bound. Not retried.

## Run 6: native paced lane (last, background only, direct bundle executable)

Each command started after the previous ended, in the background, no focus taken, no signing, no LaunchServices delivery, own-window `unavailable`:

- `python3 -I tools/check_paced_host.py --build-dir build-p21c-release --config Release --scratch build-phase14 --toolchain build-phase9 --timeout 60 verify-positive`: `PASS: paced native positive mode=background ticks=19 draws=40 responder=3 resets=1 own-window=unavailable`; run de72a0ea333b40c0a1c74b393401d49a, build 2.7 s, native 0.5 s, total 3.5 s (wall 4 s).
- same arguments with `verify-controls`: `CONTROL paced-native wrong-pixel reason=WRONG_EXPECTED_PIXEL`, `missing-output reason=MISSING_OUTPUT`, `suppress-input reason=SUPPRESSED_INPUT`, `PASS: paced native controls 3/3`; run 73ab13db7410476b8af8f29c9ebb78ac, build 2.5 s, native 0.9 s, total 3.7 s (wall 3 s).
- `python3 -I tools/qualify_paced.py --release build-p21c-release --sanitizer build-p21c-san --scratch build-phase14 --toolchain build-phase9 --output build-phase14/qualification.json`: `PASS: paced qualification release=e8241aca9f8b42f39c8ad5f4b93d5a29 sanitizer=b4b3bc0cbe6d46c89153e5d5025bf50d native=de72a0ea333b40c0a1c74b393401d49a own-window=unavailable`; 1 s (wall).
- Records copied immediately with exact names from the native latest pointer (ignored, never committed): `native-positive.json` `1c5bd8ac06a9dc561396338f7ff0c503018aca85c9c7388ff3502f1c69ac3d68`; `native-controls.json` `95f3c1a8a84d5a0cb129edb85e52c966658367beccd407df8791400340a4b28b`; `paced-qualification.json` `396eb7af00473a7924f8b3d85e14d55c6e3ba3370bc02d690d9959324c7017fb`; `native-run.log` `f25de43a27c2faf8649180af883b8e64868ba98a78703d02f52977d8c1517d53`.
- The native record's hashed inputs include `tools/check_paced_host.py` at `4c6fb4bb73d502e6ecc28d4b0b5a8f74c475cd6c1a2a718b334528610710aa3e`, equal to `shasum -a 256 tools/check_paced_host.py` on this tree. Every native record from plan 21-08 or earlier is superseded for this tree (the earlier copies stay in `build-p21-evidence` and `build-p21b-evidence`).
- The lane checks the host's software-rendered pixels from a directly started bundle executable; it is not LaunchServices delivery, physical display output or console timing.

NATIVE LANE: EXECUTED PASSED

## Run table

| Run | Configuration | Result | Suites | Seconds (report) | Identity prefix, run_id | Evidence |
|---|---|---|---|---|---|---|
| clean detached clone | portable tier | passed | 47 of 47 | 53.672 (wall 54) | `dreamblast-a35c9fc9`, `7b2463c5` | `clone-check.json` `6c34d21a...` |
| Release | full tier | passed | 64 of 64 | 62.35 (wall 62) | `dreamblast-a35c9fc9`, `e8241aca` | `release-check.json` `37a453b9...` |
| host harness proof | variable exported and unset | exit 0 both | one suite | 1 and 2 | | `harness-proof.log` `c0015005...` |
| Sanitizer (Clang, ASan and UBSan, macOS) | full tier, Debug | passed | 64 of 64 | 98.909 (wall 99) | `dreamblast-2034aac7`, `b4b3bc0c` | `san-check.json` `848358c8...` |
| float vector lane | on the Release binaries | passed | `files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected` | not separately timed | | |
| integer judge hash | on the Release binaries | equal to baseline | | | | |
| float guest | Release float block | 24 observations, one identity | | | | `release-float-controls.json` `2cf585fc...` |
| Linux run 4 | translated linux/amd64 container, FINAL REF 3 | EXECUTED PASSED | 47 executed, 47 passed | 222.689 | | `linux4-final.json` `017d2918...` |
| native paced lane | Release, direct bundle, background | passed | positive, 3 of 3 controls, qualification | 3.5 + 3.7 + about 1 | `de72a0ea` | `native-positive.json` `1c5bd8ac...` |

Delivery wait: not measured (no value supplied).

Product identity pair before and after every run: held (checked after the clone, Release, harness proof, sanitizer, vector lane, Linux and native runs, and immediately before the Linux and native runs; every check printed the pair as held). Core pin: `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py` held. No tracked product file was edited after FINAL REF 3.

Full SHA-256 list of the evidence copies in `build-p21c-evidence/` (ignored, never committed):

- `clone-check.json` `6c34d21a9e2b5a135b37b70f0766a264180b7a38cd33876db89ed3279b63a9ef`
- `clone-run.log` `a90c2628345b6b37ee949682061f8901daad8ce8857d48f6066b9a31243b8374`
- `harness-exported.log` `dd7f8e989e179b25ead7e30f21c81f338cbf43d278466f8c9c2f765383035c8c`
- `harness-proof.log` `c0015005f50c7815e9922d9705d53e4bf4550e1884a77ad9893874ad1c296171`
- `harness-unset.log` `dd7f8e989e179b25ead7e30f21c81f338cbf43d278466f8c9c2f765383035c8c`
- `linux4-checkrecord.out` `860cc7bd3d84c4213859ba33e7f811218bfcaefa6c9c8efae949bc3304e911d6`
- `linux4-final.check.json` `7dbcb6e4673bf32628a627104c82fa51a4b9be32159b63cf9023262e2e3f0053`
- `linux4-final.json` `017d2918606dd072a458e3681288827539d745de19b1c197d123e266840c6815`
- `linux4-final.junit.xml` `a0aa91d8997f09f2e99551cccc154525e3dab276e77eac86e73416591f570598`
- `linux4-quiet.log` `326e6528bef1751a35d29afcbe22936cf2d9d1d46556f997c77e1e1c41f6531b`
- `linux4-run.log` `ba25c39c5159824c2dde4c3144aa6bceb83cb8c83bbe174c2b916dd808342cb2`
- `native-controls.json` `95f3c1a8a84d5a0cb129edb85e52c966658367beccd407df8791400340a4b28b`
- `native-positive.json` `1c5bd8ac06a9dc561396338f7ff0c503018aca85c9c7388ff3502f1c69ac3d68`
- `native-run.log` `f25de43a27c2faf8649180af883b8e64868ba98a78703d02f52977d8c1517d53`
- `paced-qualification.json` `396eb7af00473a7924f8b3d85e14d55c6e3ba3370bc02d690d9959324c7017fb`
- `release-check.json` `37a453b9ac978f3828fa1166828488cfea20ef9379db5e915aa4f7541326a38f`
- `release-ctest.xml` `855e17d79cc14b623c6ed5deea0ba756d9ef075146f13362565276af77e984f2`
- `release-float-controls.json` `2cf585fc8e27c758d1304a1ff8743d10d51023d78190a6012225953c0424b228`
- `release-run.log` `9fa07b90c0a7b2103ebbfcb83894d1de1a2189bef443ce48c7392a2824bb69ff`
- `san-check.json` `848358c8a278b2c724f9412cc16272f8b5d146ba3ba9af76d08123ddc3584196`
- `san-ctest.xml` `5f369f8dca29a6b5cd25b44beae90e4f36cd9111ca7749e79f88a290883abdaa`
- `san-float-controls.json` `3236385c6812338363f6dcbc133af547f72713baee55a77dcd3997b347cbf5b5`
- `san-run.log` `76913e9ee8ffb1bb3457a1fa303df95817913c4cbb53e8c405eb63a7b8377364`

QUAL RECORD: COMPLETE

