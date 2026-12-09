# Phase 24 cost record (plan 24-05)

Every number below is copied from a check report (`evidence/check.json`) or a printed line of this plan. Nothing is estimated.

SANITIZER FULL CHECK: PASSED on the third run (after two recorded timeouts, one test bound changed; see below).

## Host

Apple clang 21.0.0 (clang-2100.1.1.101), arm64 macOS 26.6.2, 18 logical processors. Both full checks ran serially with `CTEST_PARALLEL_LEVEL=1`, one after the other, in the background, with no other check, build or lane of this project beside them. The host was shared: another project ran builds and tests on the same machine throughout, so the one-minute load average sampled before and during the runs was 10 to 18 on 18 processors (measured with `uptime`). The sanitizer figures are load-affected; the Release figures were taken while the load was also high (about 14 to 18 before the run).

## Release full check

- Command: `DREAMBLAST_BUILD_DIR=build-p24-check-release CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DDREAMBLAST_SANITIZERS=OFF`
- run_id: c62cd03047164e57b3d99bfc23b90384
- build identity prefix: dreamblast-e483715bd278
- outcome passed, tier full, configuration Release, total 102.258 s, tests_timeout_seconds 180
- The build directory had been built by an earlier plain build in this plan, so the build stage below is a warm incremental build, not a cold build.

| Tier | Suites | Summed suite seconds | Five slowest suites (seconds) |
| ---- | ------ | -------------------- | ----------------------------- |
| portable | 52 | 84.632 | holly_mutation_lane 14.899, measurement_contract 9.178, float_mutation_lane 7.543, installed_consumer 7.079, serial_mutation_lane 5.819 |
| local-toolchain | 21 | 15.854 | video_guest_contract 4.281, outside_program_consumers 3.742, integer_vectors 1.334, video_guest_admission 0.833, interactive_guest_admission 0.678 |

Stage seconds: configure 0.357, build 0.631 (warm), inventory 0.014, tests-portable 84.670, tests-local 15.875, evidence 0.284. The tests-stage bound was 180 s.

## Sanitizer full check (Clang, Debug, sanitizers on)

Command: `DREAMBLAST_BUILD_DIR=build-p24-check-san CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON`, serial, background, after the Release check.

### Passing run (measured, from the report)

- run_id e3d52d6678474a1a968b98619eafd8c6, build identity prefix dreamblast-d3af846e5a19, outcome passed, tier full, configuration Debug, total 283.374 s, tests_timeout_seconds 180, stage order configure, build, inventory, tests-portable, tests-local, evidence.
- The orchestrator ran this check on a quiet host (load1 4.93 at start, reported by the orchestrator, not measured by me). The report copy is `build-p24-evidence/sanitizer-check.json` (ignored directory), SHA-256 176c1d913fc39a114b657dc43aed4534e31f441a349b3bdb4b3d2ff2337dd831, with the ctest XML files beside it.

| Tier | Suites | Summed suite seconds | Five slowest suites (seconds) |
| ---- | ------ | -------------------- | ----------------------------- |
| portable | 52 | 165.710 | holly_state 43.530, installed_consumer 42.181, holly_mutation_lane 11.928, measurement_contract 8.170, holly_state_probe 5.473 |
| local-toolchain | 21 | 114.415 | video_guest_contract 83.733, integer_vectors 11.724, float_vectors 4.149, outside_program_consumers 3.328, outside_program_run 3.049 |

Stage seconds: configure 0.274, build 2.324, inventory 0.011, tests-portable 165.735, tests-local 114.430, evidence 0.250.

Margin: tests-portable took 165.735 s against the 180 s tests-stage bound, a margin of 14.265 s (about 8 percent). The bound was not widened, and the margin is thin: a loaded host exceeded it twice.

### Recorded history (earlier attempts, kept)

- Attempt 1: tests-portable timed out at 180 s after 33 of 52 suites had passed.
- Attempt 2: run_id f0d49bb313554087926e0b6ac69de42c, outcome failed, failure_stage tests-portable, TimeoutExpired after 180 s, total 182.669 s; 38 suites passed with a summed 176.35 s (holly_state 59.47 s, installed_consumer 45.83 s). Host load 10 to 18 on 18 processors from another project.
- Attempt 3 (orchestrator): portable stage passed but video_guest_contract hit its 30 s ctest bound.
- Change f405593: only the CMake TIMEOUT of video_guest_contract moved from 30 to 150 (video_guest_admission stays 30); no Core change, no other limit changed. Measured justification (orchestrator): 19 guest executions at about 4.2 s each under the Debug sanitizer build (about 80 s) against 5.6 s in total under Release; a Core A/B of the Phase 23 video-timer group on the old and new Release binaries gave 0.41 s and 0.44 s, so no Core slowdown was seen. Inferred, not measured: the guest executions are slow because of sanitizer instrumentation of the guest tool path, not because of the outside work.
- Unknown: how much of the earlier portable overruns was host load. installed_consumer took about 6 s in the plan 21 sanitizer record and 42 to 46 s in these runs.

## Order evidence (QUAL-18)

- Stage order in the Release report: configure, build, inventory, tests-portable, tests-local, evidence.
- Portable tier holds the cheap Holly and outside suites first: holly_provenance, holly_state, holly_state_probe, holly_mutation_lane and the outside_video_model suite, with the serial and float mutation lanes; the order executed is the report's `suite_order`.
- Local-toolchain tier holds video_guest_admission, video_guest_contract and the outside image run (outside_video_run, passed in the Release run).
- Mutation lane concurrency: the printed line `TIMING mutants=45 workers=4 wall=9.1 s mean-per-mutant=0.8 s` and `PROJECTED full lane mutants=45 workers=4 about 9 s` (from a ctest run of the lane alone on the Release build). Mutants run concurrently inside the lane; the lane was never run beside a full check.

DELIVERY WAIT: not measured
