---
phase: 27-breadth-debt-and-exact-artifact-closeout
plan: "05"
recorded: 2026-12-10
---

# Phase 27 qualification record (QUAL-22)

This record fixes the exact v0.8 artifact and records the four FINAL REF
qualification runs. It is a planning record only; no product file is changed.

FINAL REF: 459cc5a09756dd093b208a956a53eb6be67dd98b

FINAL REF is the commit that follows the independent review (`27-REVIEW.md`) and
its fix pass (`27-REVIEW-FIX.md`), the refreshed freeze (`27-FREEZE.md`) and the
public count sweep. The product tree is clean at this commit and the Core and
loader freeze diffs are empty (see the rules below). The only changes after the
product tree are planning records; planning commits after FINAL REF are allowed.

## Preconditions checked before FINAL REF

- `27-REVIEW.md` exists.
- `27-REVIEW-FIX.md` exists and carries a `## Scoped re-review` heading; all ten
  findings are dispositioned and the scoped re-review addresses each.
- `27-FREEZE.md` and `27-BUDGET.md` exist; `27-BUDGET.md` carries
  `SETTLED TESTS TIMEOUT: 180` (numeric, not `PENDING`).
- Public count sweep: `python3 -I tests/test_evidence_contract.py --group public`
  passes (`GROUP public pass controls=4`). The inventory sentence reads
  78 / 56 / 22; `README.md` and `docs/verification.md` read `lists 56 now`; the
  Core-size sentence in `docs/verification.md` states 3,047; the loader sentence
  in `docs/compiled-guest.md` states 333 against stop 350 and warning 315.
- Product tree clean: `git status --porcelain -- . ':!.planning'` is empty.
- Core freeze: `git diff --quiet 6788b58b6701fc3583a2add92d53e703192ab667..HEAD -- src include`
  is empty and `git status --porcelain -- src include` is empty.
- Loader freeze: `git diff --quiet 9918bb9741f3dc3b0ff64fcf753cd7fb83e2a9f9..HEAD -- loader`
  is empty and `git status --porcelain -- loader` is empty.

The review fix reopened the freeze and changed `loader/`: the live totals are
Core 3047 (stop 3500, warning 3150) and loader 333 (stop 350, warning 315),
API revision 8, DBELF API revision 1. The refreshed `27-FREEZE.md` is the
authority. The pre-fix breadth record measured a historical loader 314 total;
that value is quoted verbatim below as a historical measurement and is
superseded by the live loader 333.

## Rules

Identity is measured over product files only (everything outside the planning
directory): the product-only identity pair `git diff --quiet "$REF" HEAD -- . ':!.planning'`
plus an empty `git status --porcelain -- . ':!.planning'`, and the two freeze
diffs above (`git diff --quiet <FREEZE COMMIT>..HEAD -- src include` and
`git diff --quiet <LOADER FREEZE COMMIT>..HEAD -- loader`). All of them are
checked before and after every run and recorded as `PAIR before=ok after=ok` on
its own line. Planning commits after FINAL REF are allowed; any product change
after FINAL REF invalidates this evidence and needs a new reference and a full
rerun. The clean clone and the Linux run detach at FINAL REF itself. Every run
was started in the background, one at a time, and waited on; no check, build,
container or lane of this project ran beside another, and no window was
activated and no focus was taken.

The settled local tests-stage bound is `SETTLED TESTS TIMEOUT: 180` from
`27-BUDGET.md`; the container tests bound is 600 s. No bound was changed.

## Recorded failed sanitizer attempts (not hidden)

The host was loaded by another project for a long interval. The sanitizer
tests-stage bound is load-sensitive (27-BUDGET.md records the same effect), so
two attempts failed at the fixed 180 s bound before a quiet window opened. No
bound and no product file changed.

- Sanitizer attempt 1: outcome `failed`, failure_stage `tests-portable`, run_id
  `a3fb3365c3a048b5a956466d876e4583`, tests-portable 180.004 s, total 189.521 s,
  check.json SHA-256 `1a52445348b51c3f663b3d60806e33ac22fffbaa84ecf6e6cf7cd6ed13536a7b`.
- Sanitizer attempt 2: outcome `failed`, failure_stage `tests-portable`, run_id
  `9b92eb4af824491fa0288c12610dc5cb`, tests-portable 180.004 s, total 181.505 s,
  check.json SHA-256 `471ea3e880c339eb30c5aba477dc2380a036c2a620bd6c65e912eccced15fb60`.
- Sanitizer attempt 3 (below, `RUN 3`) passed after the one-minute load average
  fell to 4.47 (threshold 4.5); tests-portable 178.488 s of 180 s, margin 1.512 s.

RUN 1: clean detached clone, portable tier

COMMAND: git clone --no-local --quiet . build-p27-clone; git -C build-p27-clone checkout --quiet --detach 459cc5a09756dd093b208a956a53eb6be67dd98b; in the clone DREAMBLAST_BUILD_DIR=build-clone-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable

EXIT: 0

PASS LINE: PASS: fresh executed evidence validated; tier portable (no compiled or interactive guest evidence); timings in build-local evidence/check.json

OUTCOME: passed

TIER: portable

CONFIGURATION: Release

SUITES: portable=56 local=0 total=56

SECONDS: 132.862

RUN ID: 9f9ce0620b854b3ca0b1851c2a76da96

BUILD IDENTITY: dreamblast-c03b011fdcc68194854ecb867caef467940a58e301c395bc309f324261325ff3

TESTS TIMEOUT: 180

STAGE configure: 1.445
STAGE build: 13.446
STAGE inventory: 0.021
STAGE tests: 117.796
STAGE evidence: 0.009

CHECK.JSON SHA256: 8790a8ee58d1d00787a54f734240f265fe0cda82e04fb75ecad5b8d3e8a3034b

JUNIT SHA256: 1d960b0e6ccbe92588056d7e21a42c717f65b1ad1c491545a0353a5482fe4d2f

PAIR before=ok after=ok

Five slowest portable suites (JUnit seconds): holly_mutation_lane 19.7246,
measurement_contract 15.5831, installed_consumer 10.9836, float_mutation_lane
8.7795, serial_mutation_lane 6.32924.

RUN 2: Release full check

COMMAND: DREAMBLAST_BUILD_DIR=build-p27f-release CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_BUILD_TYPE=Release -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DDREAMBLAST_SANITIZERS=OFF

EXIT: 0

PASS LINE: PASS: fresh executed evidence validated; timings in build-local evidence/check.json

OUTCOME: passed

TIER: full

CONFIGURATION: Release

SUITES: portable=56 local=22 total=78

SECONDS: 134.313

RUN ID: 5f96597da22c4b40a966c92dc1b06c18

BUILD IDENTITY: dreamblast-c03b011fdcc68194854ecb867caef467940a58e301c395bc309f324261325ff3

TESTS TIMEOUT: 180

STAGE configure: 1.158
STAGE build: 9.558
STAGE inventory: 0.028
STAGE tests-portable: 96.156
STAGE tests-local: 26.594
STAGE evidence: 0.371

CHECK.JSON SHA256: 2c41e4a63bb0242481f39930cfdc47b1501bb65004daca5351a519c413ce7d30

JUNIT SHA256: 8766cd90404739cd61fd503201456a066d44c11a66b777f552b0a2eb5732fe7b

PAIR before=ok after=ok

Five slowest suites (JUnit seconds): holly_mutation_lane 17.2894,
measurement_contract 11.3818, installed_consumer 9.97655, float_mutation_lane
6.86821, video_guest_contract 5.78769.

Consumer equality lines from the Release JUnit:

JOURNEY elf installed: flat and ELF machine states equal

JOURNEY elf relocated: flat and ELF machine states equal

RUN 3: Clang sanitizer full check (Debug, AddressSanitizer and UndefinedBehaviorSanitizer)

COMMAND: DREAMBLAST_BUILD_DIR=build-p27f-san CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON

EXIT: 0

PASS LINE: PASS: fresh executed evidence validated; timings in build-local evidence/check.json

OUTCOME: passed

TIER: full

CONFIGURATION: Debug

SUITES: portable=56 local=22 total=78

SECONDS: 294.665

RUN ID: 8acac8ffdc2b4c5e96963cd71c576a22

BUILD IDENTITY: dreamblast-df6aabf60b2d2b19a35f57ff8f83e7bbea0b0e4db44aa1606db26b80547d0eb1

TESTS TIMEOUT: 180

STAGE configure: 0.280
STAGE build: 0.563
STAGE inventory: 0.009
STAGE tests-portable: 178.488
STAGE tests-local: 114.716
STAGE evidence: 0.219

CHECK.JSON SHA256: 4bb01e26fbefca148e4c92892a0ad57c5b91670e81d117f6967d1d5401c2d8fd

JUNIT SHA256: 4b6f3fb75b1a331e194e3c525c33b18874115485745bc408159933038df62579

PAIR before=ok after=ok

Five slowest suites (JUnit seconds): video_guest_contract 81.4723,
holly_state 46.2697, installed_consumer 45.4158, holly_mutation_lane 12.4457,
integer_vectors 11.534. The sanitizer tests-portable stage ran 178.488 s of its
180 s bound, a margin of 1.512 s (about 0.8 percent); attempt 3 is the passing
run and the two failed attempts are recorded above.

RUN 4: Linux portable at FINAL REF (linux/amd64 translated container)

COMMAND: python3 -I tools/linux_portable.py run --ref 459cc5a09756dd093b208a956a53eb6be67dd98b --scratch build-p18/plan27-final --record build-p18/plan27-final/final.json

The scratch carried the recorded task image `sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f`
(seeded from `build-p18/linux/image.json`, as 27-BUDGET.md did), so no image was
pulled or built and the run used `--network none`.

EXIT: 1

PASS LINE: none; check_outcome failed with one testcase failure (holly_mutation_lane Timeout after 60.0418 s at the CTest TIMEOUT 60)

OUTCOME: failed

TIER: portable

CONFIGURATION: container

SUITES: portable=56 local=0 total=56

SECONDS: 334.668

RUN ID: 789d9847c256683a67c9087eee3b41fc1a0f92b38d5d16d29682cea724993cb3

BUILD IDENTITY: sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f

TESTS TIMEOUT: 600

STAGE configure: 1.631
STAGE build: 32.923
STAGE inventory: 0.080
STAGE tests: 297.370
STAGE container: 334.668

CHECK.JSON SHA256: 0348365d6f43fc805e9871e6150814b8b5084e556636f29cad6047108a6f8f09

JUNIT SHA256: b66f3376210c4b4895a2a50634223dc12edb24183bedb9dcf62d540a16f892f9

PAIR before=ok after=ok

Linux record: `build-p18/plan27-final/final.json` validates with
`python3 -I tools/linux_portable.py check-record --record build-p18/plan27-final/final.json --ref 459cc5a09756dd093b208a956a53eb6be67dd98b`
(exit 0, `CHECK-RECORD: {"check_outcome": "failed", "junit": {"errors": 0, "failures": 1, "skipped": 0, "tests": 56}, "status": "executed"}`).
The JUnit carries 56 testcases, exactly the 56-name `portable` array, and all
four portable loader suites pass: elf_loader_state 0.0226653 s,
elf_loader_provenance 0.159059 s, elf_loader_bound 0.192453 s,
elf_mutation_lane 8.52065 s. The single failure is the known deferred platform
difference `LINUX2-holly_mutation_lane`: the amd64-translated container runs the
lane past its 60 s CTest bound (native Release 17.2894 s in RUN 2). It is not a
Core or test defect, no CTest TIMEOUT and no bound was edited, and this run does
not claim a Linux pass.

FAILURE REASON: LINUX2-holly_mutation_lane (translated-tier 60 s CTest bound; deferred, owner project owner, trigger a native amd64 runner or a measured per-test bound change)

## Inventory, derivations and totals at FINAL REF

Inventory, re-derived from `tests/required-suites.json` and asserted by the
`tier_contract` suite in RUN 2:

PASS: tier_contract portable=56 local_toolchain=22 controls=31/31 rejected configure=portable:56 full:78

The inventory is 78 = 56 + 22. The five loader suites are the four portable ones
(`elf_loader_state`, `elf_loader_provenance`, `elf_loader_bound`,
`elf_mutation_lane`) plus the local `elf_consumer_contract`.

Mechanical derivations from the final `dbelf_reason` enum and case tables (RUN 2
JUnit stdout):

PASS: elf_loader_provenance reasons=25 refusal_rows=26 positive_rows=10 mutants=14 stub_rows=17 stub_sha=eea6f77af0b6 stub_controls=12 scans=clean

PASS: elf_mutation_lane baseline=pass killed=14/14 self-controls=8/8

PASS: loader_bound lines=333 stop=350 warn=315 core=3047 core_stop=3500

GROUP sweep pass checks=1409

The `GROUP sweep pass checks=1409` line carries the three sweeps
(header-byte, program-header-byte, and truncation refusal/valid-prefix).

Historical pre-fix breadth line (quoted verbatim from `27-BREADTH.md`, recorded
before the review fix; the historical pre-fix loader 314 total is superseded by
the live loader 333 and the live `stub_controls=12`):

PASS: loader_bound lines=314 stop=350 warn=315 core=3047 core_stop=3500

Totals and bounds at FINAL REF: Core 3047 of stop 3500 (warning 3150); loader 333
of stop 350 (warning 315); API revision 8; DBELF API revision 1.

## Core and loader freeze hashes (QUAL-22)

Core freeze commit `6788b58b6701fc3583a2add92d53e703192ab667`; loader freeze
commit `9918bb9741f3dc3b0ff64fcf753cd7fb83e2a9f9`. The eight tracked per-file
SHA-256 values from `27-FREEZE.md`, unchanged before and after every run:

```
8cdafe711bb4f5ef898bd9a78907ffe70440860bb1dd4100d86bf4eaf3712761  include/dreamblast/dreamblast.h
48c0a0efb03e12166da6e2b010bb24b4bd2ea6b1f4a22152b5cb1f48aae91218  loader/dreamblast_elf.c
95331967362a4738b91e7b85540a52e4fa23ba524bd4803f0b6fa8920ab2677b  loader/dreamblast_elf.h
aaa42f3d1f6b72325d06d6e590f7eafa6765d93f88d1171f4a9589f4b6833483  src/db_cpu.c
02b819bc338b234680043e02f7220c18252f3ad2e3824edead5babd0063acffe  src/db_fpu.c
fda93a6be86e44593967b203a8c636b77137f4e1b8174b6f1dd2ac1b7463014a  src/db_holly.c
bfac0f7d80c7a12153d29e8cf441879f42ebc2593158383b62b33c107f4a5d64  src/db_internal.h
2daee2c663621a7c3dd42ad8509e3b6c335675ba504a59ba9fb6e3f4a4b75fc2  src/dreamblast.c
```

## Run table

| Run | Scope | Result | Counts | Seconds | Identity prefix | Evidence |
|---|---|---|---|---|---|---|
| 1 | clean detached clone, portable tier | passed | 56 portable | 132.862 | dreamblast-c03b011fdcc6 | final-clone-check.json |
| 2 | Release full check | passed | 56 portable, 22 local | 134.313 | dreamblast-c03b011fdcc6 | final-release-check.json |
| 3 | Clang sanitizer full check (Debug) | passed (margin 1.512 s) | 56 portable, 22 local | 294.665 | dreamblast-df6aabf60b2d | final-sanitizer-check.json |
| 4 | Linux portable at FINAL REF (linux/amd64 translated) | executed failed (1 of 56, known deferred platform difference) | 55 passed, 1 timeout | 334.668 | sha256:77aa10b83dc0 | build-p18/plan27-final/final.json |

QUAL RECORD: COMPLETE (two failed sanitizer attempts and the executed-failed
Linux run are recorded above, not hidden)
