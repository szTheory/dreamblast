---
phase: 27-breadth-debt-and-exact-artifact-closeout
plan: 02
recorded: 2026-12-10
---

# Phase 27 budget record (VER-07)

This record settles the sanitizer tests-stage bound and the Linux portable
budget from measurement at the current tree. It changes no product file, no
bound, no constant and no CMake `TIMEOUT`. Every run was serial and in the
background; no window was activated and no focus was taken.

## Sanitizer full check

Command (both attempts):

```
DREAMBLAST_BUILD_DIR=build-p27-san CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh \
  -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON
```

`DREAMBLAST_TESTS_TIMEOUT_SECONDS` was unset for both attempts, so the tests
stages used the source default `TESTS_TIMEOUT_DEFAULT = 180`. Neither
`TESTS_TIMEOUT_DEFAULT`, `stage_timeout` nor any CMake `TIMEOUT` was edited.

### Attempt 1: FAILED at the 180 s bound (recorded, not hidden)

- load wait: 30 samples of the one-minute load average 30 s apart against a
  6.0 threshold; the lowest sample was 5.67, so the run proceeded at the end of
  the 30-minute bound (the v0.7 threshold used for its first attempt).
- `build-p27-san/attempt1-evidence/check.json`: outcome `failed`,
  failure_stage `tests-portable`, tier `full`, configuration `Debug`,
  `tests_timeout_seconds` 180, run_id `3956e84734fa47a0af809f7dc00f116c`.
- stage seconds: configure 0.511, build 4.710, inventory 0.011,
  tests-portable 180.005 (timed out, no exit code); total 185.648 s.
- 52 of the 56 portable suites completed before the bound; their measured
  seconds sum to 179.79 s, so the stage could not have passed at that load even
  with the remaining suites at zero. The four loader suites passed within it
  (`elf_loader_state` 0.09, `elf_loader_provenance` 0.21,
  `elf_loader_bound` 0.08, `elf_mutation_lane` 1.09 s).
- preserved as `build-p27-san/attempt1-evidence/check.json` SHA-256
  `82f574c7ea7169f55e3f0442c0a582ba691227ae0bf3580e26ee5e3439e81c38`;
  full log `build-p27-san/attempt1-evidence/check.log`.
- no bound was changed; no product file changed.

### Attempt 2: PASSED at the 180 s bound

- load wait: 54 samples of the one-minute load average 30 s apart against a
  4.0 threshold (stricter than v0.7's passing attempt at 4.42); the last sample
  was 3.94, and the run started there. Load averages immediately after the run:
  7.17, 7.38, 9.77 (other-project load).
- `build-p27-san/evidence/check.json`: outcome `passed`, tier `full`,
  configuration `Debug`, `tests_timeout_seconds` 180, run_id
  `d7c40c0df36c41eab140e88c5dd77e70`, build identity
  `dreamblast-030d0f49c4aeafd495e4a6a44a3756e863446d0699b2aab9f7e3a8b3ff788ddb`.
- stage seconds: configure 0.265, build 0.566 (warm from attempt 1),
  inventory 0.009, tests-portable 169.795, tests-local 113.899, evidence 0.244;
  whole check 285.179 s.
- suites: portable 56 of 56 (`COST tier=portable suites=56 seconds=169.772`),
  local-toolchain 22 of 22 (`COST tier=local_toolchain suites=22 seconds=113.881`).
- margin: tests-portable took 169.795 s against its 180 s bound, a margin of
  10.205 s (about 5.7 percent). The v0.7 final-reference baseline was 176.811 s
  of 180 s (a 3.189 s margin); this tree adds the four portable loader suites
  and still measures lower, so the difference is host load, not tree growth.
  Attempt 1 above shows the stage is load-sensitive.
- loader addition (sanitizer JUnit `time` attributes): `elf_loader_state`
  0.081283, `elf_loader_provenance` 0.170531, `elf_loader_bound` 0.063287,
  `elf_mutation_lane` 0.978156; sum 1.293257 s. The research target was at most
  2 s added, so the addition fits.
- evidence hashes: check.json SHA-256
  `bf7792ca974f2f4f7d7ea959e8c714038de4617a00c6ded36963309999b66785`;
  ctest.xml SHA-256
  `a19b458e73210266d3685910a178747b72bfa351b50cf67635c22761aed5c512`.
- no bound was changed; no product file changed.

BUDGET: SANITIZER WITHIN 180 — tests-portable 169.795 s of 180 s, margin 10.205 s; four loader suites add 1.293 s (target ≤ 2 s).

SETTLED TESTS TIMEOUT: 180

### Decision

Keep the 180 s sanitizer tests-stage bound. The measured tests-portable stage
fits with 10.205 s to spare, the four loader suites add 1.293 s, and the bound
is unchanged. Attempt 1 is recorded because it failed at a loaded host; attempt
2 is the measured keep decision.

No product file was changed by this section.

## Linux portable tier

Command:

```
REF=$(git rev-parse HEAD)   # f38684634bd553060bdc5a77d58168580980f6b4
python3 -I tools/linux_portable.py run --ref "$REF" \
  --scratch build-p18/plan27-linux-budget \
  --record build-p18/plan27-linux-budget/final.json
```

The scratch carried the recorded task image
`sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f`
(copied from `build-p18/linux/image.json`), so no image was pulled or built and
the run used `--network none`. It ran alone, in the background, at the current
commit; no other check, build or container of this project ran beside it.

LINUX RECORD: build-p18/plan27-linux-budget/final.json

### Result: executed, check failed at the tests stage

`check-record` over the record and its requested ref:

```
CHECK-RECORD: {"check_outcome": "failed", "junit": {"errors": 0, "failures": 1, "skipped": 0, "tests": 56}, "status": "executed"}
```

- record: status `executed`, ref `f38684634bd553060bdc5a77d58168580980f6b4`,
  exit status 1 (container check exit 8), elapsed 349.893 s,
  platform `linux/amd64`, uname `x86_64`, host `arm64`.
- sidecar `final.check.json`: outcome `failed`, failure_stage `tests`,
  tier `portable`, configuration `Release`, `tests_timeout_seconds` 600.
- stage seconds: configure 1.493, build 31.327, inventory 0.064, tests 313.827.
- tools: gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0, cmake 3.28.3,
  Python 3.12.3.
- source bundle: 6,086,914 bytes, SHA-256
  `39233810e2332c1fe1dcc4c997b6f06815437331f14b90c5bea50624aed364c2`.

### Portable inventory coverage

The JUnit report carries 56 testcases, exactly the 56-name `portable` array of
`tests/required-suites.json`, and includes all four portable loader suites:

| Suite | Seconds |
|---|---|
| `elf_loader_state` | 0.024073 |
| `elf_loader_provenance` | 0.179765 |
| `elf_loader_bound` | 0.221513 |
| `elf_mutation_lane` | 9.427040 |

The one failure is the known translated bound, not a coverage gap:

| Suite | First failure line | Class |
|---|---|---|
| `holly_mutation_lane` | `failure message="Timeout"` after 60.0312 s (CTest `TIMEOUT 60`) | platform difference: the amd64-translated container runs the lane slower than native; the deferred `LINUX2-holly_mutation_lane` item, not a Core or test defect |

Measured beside it: the same suite passed natively at this tree in 11.769 s in
the sanitizer check and about 14.5 s in the v0.7 Release full check. No CTest
`TIMEOUT`, no bound and no `CORE_LIMIT` was edited; the image was not rebuilt
and nothing was pulled. This is not a pass and is not claimed as one.

### Budget constants

- `CORE_LIMIT` stays 3150 in `tools/linux_portable.py`; the preflight recorded
  Core lines 3047 of 3150 at the ref.
- container tests bound 600 s (`CONTAINER_TESTS_TIMEOUT_SECONDS`), not reached
  (tests stage 313.827 s).
- outer bound 1500 s (`CONTAINER_BOUND_SECONDS`), not reached (elapsed 349.893 s).

### Evidence hashes

RECORD SHA256: c18802400ce33e2da7bad158b1b0c973a5d3c886a9e1976893e717eedf292516
CHECK.JSON SHA256: f55438e5beb5c6abcef34479b7afc22e4f1379e81b2d3c1dc09551e49a78222e
JUNIT SHA256: 68b0082a4b829d8ae97d068f1f3f055f00a8bc2271c97f1cdcfe87f5e30f2ae1

### Record-shape note

`tools/check.py` writes the `executed` suite list only when the check passes;
the failed tests stage above therefore has no `executed` field in
`final.check.json`. The executed inventory is taken from the JUnit report,
which validates 56 unique testcases equal to the portable array. The plan's
task-2 verify asserts `check.json['executed']` directly and cannot pass on a
failed stage; that is a plan-verify defect, recorded in `27-02-SUMMARY.md`, not
a missing measurement. No product file was changed by this section.
