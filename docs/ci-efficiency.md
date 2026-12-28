# Hosted check lane: measured critical path

Measured local record for the v0.10 hosted check lane: the before/after
critical-path numbers, the method behind them and the decision not to add a
cache.

## Method

- Host: macOS on Apple silicon (`arm64-apple-darwin25.6.0`), 18 logical CPUs.
- Compiler: Apple clang 21.0.0; CMake 4.4.3; Unix Makefiles.
- Configuration: `Release`, `DREAMBLAST_TIER=portable`, `BUILD_TESTING=ON`, in
  a fresh `build-ci-measure` directory.
- Date: 2026-12-12.
- These numbers describe this host only. They are not hosted-runner timings and
  are not a claim about another compiler, a sanitizer build or another
  architecture.
- Build timing: `cmake --build build-ci-measure --parallel 1`, then
  `cmake --build build-ci-measure --target clean` followed by
  `cmake --build build-ci-measure --parallel 4`.
- Suite timing:
  `ctest --test-dir build-ci-measure -E '^vector_contract$' --output-on-failure --output-junit <file>`,
  first serially and then with `--parallel 4`. Each invocation ran the same 57
  suites. `vector_contract` is excluded because the fetched corpus is absent
  from the public repository.

## Before (serial)

- Build: 7.52 s with `--parallel 1`.
- Suites: 83.03 s wall, 57 of 57 passed.
- JUnit per-test sum: 83.01 s.

## After (parallel)

- Build: 2.27 s with `--parallel 4`, 3.31x faster than the serial build
  (7.52 / 2.27).
- Suites: 41.04 s wall with `ctest --parallel 4`, 57 of 57 passed, 2.02x faster
  than the serial suites (83.03 / 41.04).
- JUnit per-test sum: 91.47 s, higher than the 41.04 s wall time because
  concurrently running suites contend for the same cores. The wall time is the
  critical path.
- Slowest suites under `--parallel 4`: `measurement_contract` 14.212 s,
  `holly_mutation_lane` 12.987 s, `installed_consumer` 6.915 s,
  `float_mutation_lane` 6.766 s, `serial_mutation_lane` 5.072 s.

## Hosted lane

Hosted-runner timings were not measured in this phase. The hosted lane uses the
same explicit levels and records its own timings:

- Configure: `-DBUILD_TESTING=ON -DDREAMBLAST_TIER=portable`,
  `-DDREAMBLAST_PLAYER` on for the GCC cell and off for the sanitizer cell, and
  `-DDREAMBLAST_LIBRETRO=ON` in both cells.
- Build: `cmake --build ... --parallel 4` for GCC Release and `--parallel 2`
  for Clang Debug ASan+UBSan.
- Suites: `ctest ... --no-tests=error -E '^vector_contract$' --parallel 4`
  (GCC) or `--parallel 2` (sanitizer), with `--output-junit`.
- Each cell publishes a JUnit-derived step summary with its counts and its five
  slowest suites.

A hosted pass is a smoke lane. It is not Deck qualification, a compatibility
claim or an exact-artifact claim.

## Boot lane

The `required-fast` job runs the four synthetic disc suites (`disc_oracle`, `disc_boot`, `disc_boot_state` and
`disc_fuzz`) as their own step right after the portable build and before the full portable suites. A cheap
step before the configure also runs the six contract scripts that need no build. The lane adds no configure, no
build and no job. The same four suites run again inside the full portable run, which stays the single source of
truth, so the lane pays their wall time twice and buys a disc failure within seconds of the build instead of
after the full inventory.

Method: the Release and the sanitizer (Debug, address and undefined-behavior) configurations of this checkout,
`ctest -R '^disc_' --parallel 4 --output-junit <file>`, run three times each; the table holds the median wall time
and the per-suite seconds of the last run. Host as in Method above (macOS on Apple silicon, 18 logical CPUs),
date 2026-12-15.

**The host was not quiet.** The 1-minute load average was between 50 and 62 on 18 CPUs during these runs, far above
the quiet-host limit of 9, so every figure below is load-inflated and is not a measured cost of the change. The
sanitizer tree was the full-tier tree used by the earlier plans of this phase. A re-time on a quiet host is still
open.

| Configuration | Median wall (3 runs) | disc_oracle | disc_boot | disc_boot_state | disc_fuzz | Sum of suites | Load |
|---|---|---|---|---|---|---|---|
| Release, before (earlier baseline, quiet) | not re-run | 0.37 s | 0.33 s | 0.10 s | 0.12 s | 0.92 s | quiet |
| Release, now | 1.21 s | 1.21 s | 0.92 s | 0.40 s | 0.24 s | 2.77 s | 60 to 62 |
| Sanitizer, before (earlier baseline, quiet) | not re-run | 0.89 s | 1.40 s | 0.30 s | 0.81 s | 3.4 s | quiet |
| Sanitizer, now | 3.70 s | 2.48 s | 3.82 s | 1.61 s | 1.33 s | 9.24 s | 50 to 55 |

The "before" rows are the figures recorded when the four suites were first added, as a baseline for comparison.
They are not measurements of this change, and the "now" rows are not comparable with them at this load. The suites
since gained the reason matrix, the lifecycle cases, the two-fault pairs and the image fuzz target, which is
expected to raise the seconds even on a quiet host.

Duplicate cost, measured on this host at this load: the lane's median wall time, 1.21 s for Release and 3.70 s for
the sanitizer configuration, is paid again inside the full portable run. Against the sanitizer stage of the
canonical local check (a bound of 240 s) this is small; hosted figures would have to be measured to know the share
on a hosted runner.

Hosted figures are pending.

## Caching decision

No ccache, CMake-cache or build-directory cache is added in v0.10. On the
measured host the build is 7.52 s of a 90.55 s serial critical path (about 8%)
and 2.27 s of a 43.31 s parallel critical path (about 5%); the suites dominate.
A cache would add restore/save time, key maintenance and a stale-build failure
mode for little measured benefit, and a cached build directory can hide
configure changes. Measure before caching: revisit ccache only if a hosted
measurement shows the build dominating the critical path.

## Full-tier local check

`scripts/check.sh` and `tools/check.py` remain the canonical evidence driver and
stay serial. They honour the CTest `RUN_SERIAL` markers and the shared
compiled-guest checkpoint, so the full-tier local check is not parallelised.
Parallel CTest is enabled only for the hosted portable smoke lane.

## Before pushing: local replay

Run the cheap gates first, then the full local check, then replay the hosted
workflow locally with `act` before waiting on GitHub:

1. The standard-library token/contract suites (`python3 tests/test_evidence_contract.py
   --group public` and its siblings) — seconds, and they catch the failures that
   would otherwise surface after a build.
2. `sh scripts/check.sh` — the canonical full gate.
3. On Linux x86_64, `python3 tools/check_package.py`, or run it through
   `tools/release/container.sh`. The lane is intentionally unavailable on other
   hosts and reports `unavailable`, never a pass; it does not overwrite a passed
   report from an earlier Linux run.
4. `sh tools/ci/act-replay.sh` for the hosted Ubuntu job (the gcc cell by default; add `--cell
   clang-sanitizers` for the sanitizer cell when time allows; `act -l` lists the jobs). The wrapper builds a
   throwaway image, replays `required-fast` and ends with one last line: `RESULT passed`, `RESULT failed exit=N`
   with the error left in the output, or `UNAVAILABLE: ...` (exit 2) when Docker or `act` cannot run. An
   unavailable replay is a blocker and never a pass. The `macos-15` job cannot be replayed in Docker;
   `sh scripts/check.sh` on the macOS host is its local counterpart. Treat a local replay as evidence about
   the workflow definition, not about hosted-runner timing or cache state.

Replay results on 2026-12-15 (arm64 Docker host, so the image is arm64): the gcc cell ended `RESULT passed`,
including the disc boot lane and the cheap contract step in their places. The sanitizer cell first ended
`RESULT failed exit=1` at the build step: the libretro module link passed `--no-undefined`, which reports
undefined address and undefined-behavior sanitizer symbols because clang does not link the sanitizer runtime into
a shared object. The module now omits `--no-undefined` when sanitizers are on and keeps it otherwise; the sanitizer
cell then ended `RESULT passed`, with the disc boot lane (4 of 4) and the full suites (61 of 61) running inside it.
A hosted run of either cell is still pending.

Push only after the local replay is green, or after the remaining host
difference is understood and stated. The hosted lane stays the authority for
hosted-only behavior; the replay exists to avoid paying for a round trip on a
failure that was already visible locally.

## Container images

The release and libretro container scripts tag their images
`dreamblast-release-ubuntu22-<hash>` and `dreamblast-libretro-ubuntu22-<hash>`,
keyed on the Dockerfile content, and run containers with `--rm`. Editing a
Dockerfile leaves the previous image behind. `tools/release/docker-clean.sh`
lists the stale `dreamblast-*` images and removes them by exact image ID with
`--apply`; it keeps the tags the current Dockerfiles resolve to and skips any
image a container is using. It never removes by glob.

The local replay builds one more throwaway image, `dreamblast-act-replay:<hash>-<run id>`, derived from the stock
act image with `cmake`, `clang` and the clang 18 sanitizer runtime installed (hosted runners preinstall them; the
sanitizer cell cannot link without the runtime package). The hash is taken from the recipe
text and the run id from the process id and the time, so two replays never share a tag. The image is built and
used without pulling. Every container of the replay carries the label `dreamblast-act-replay-run=<run id>`. On
exit, interrupt or termination the wrapper stops and removes only the containers that carry its own run label and
then removes its own image by its exact tag; it never selects by image ancestry or by a name pattern and runs no
bulk cleanup.

## Gate order

Order checks by cost so a long run is never the first thing to fail:
text/token/contract scans, then format/lint, then configure/build, then fast
suites, then slow suites, then packaging/release shape. When a long run fails
for a reason an earlier cheap check could have caught, move the check earlier
instead of re-running the long path.
