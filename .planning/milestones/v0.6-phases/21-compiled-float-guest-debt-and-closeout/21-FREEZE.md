---
phase: 21-compiled-float-guest-debt-and-closeout
plan: "02"
recorded: 2026-12-05
---

# Phase 21 Core freeze record

This record fixes the final Core identity of the milestone. All test-only carry-ins from Phase 20 are finished before it (plan 21-02: the case-checked mutants, the exact saved status register literal and the bounded sweep read), so the freeze holds the final test state.

## Freeze rule

From this record on, a change to anything under `src` or `include`, to `tools/sh4-toolchain.json` or to the public header is a stop finding: it is reported, not fixed. Later plans prove zero Core change with a commit comparison and a record check (commands below). The scene profile's stale unsupported-features string (it still names the FPU although the profile executes the single-precision forms) is a documented limit stated in the public verification document and is not edited, because a Core edit would count against the 3,150 stop and force the vector lane and every later artifact again.

## Identity

Last commit that touched `src` or `include` (`git log -1 --format=%H -- src include`):

```
2c2a565dfcadc4509a750e5ecc3717c85d676c97
```

Core total (tracked lines under `src` and `include`, measured by `tests/test_core_bound.py`): 2767. Public API revision (`DB_API_REVISION` in the public header): 6. Stop 3150, warning 2835.

SHA-256 of each tracked file under `src` and `include` and of the toolchain lock (output of `git ls-files src include | xargs shasum -a 256` and `shasum -a 256 tools/sh4-toolchain.json`, copied verbatim):

```
0d1af195cf2fd8c757d532c2ebbda74a915c46efdce4273e7ca1edc49eb62db8  include/dreamblast/dreamblast.h
d4dba18d07a875a5246b9d1cdeea1ad0a1331f9628bb896c86996d5d3f2b25f0  src/db_cpu.c
02b819bc338b234680043e02f7220c18252f3ad2e3824edead5babd0063acffe  src/db_fpu.c
20d4d26b82529386b712cad5b1a3f09ebef5ed00074cb219e96b3475fc8b9038  src/db_internal.h
d0f7144d837dedb229d9cb5b22ba9c5e37a7211cff0c1142620821899d462753  src/dreamblast.c
f736bfcbb599bf472addf8f7160f0d877cd504f0b0e4d8a9b07020092d128181  tools/sh4-toolchain.json
```

## Record lines

```
CORE FREEZE: commit=2c2a565dfcadc4509a750e5ecc3717c85d676c97 lines=2767 api_revision=6 stop=3150 warn=2835
LINE CHECK p21-freeze: WITHIN total=2767 limit=3150
```

## Check commands

- Core, lock and header unchanged: `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py` (exit 0), and `git log -1 --format=%H -- src include` prints the commit above.
- Record validated against a live measurement: `python3 -I tests/test_core_bound.py --record .planning/phases/21-compiled-float-guest-debt-and-closeout/21-FREEZE.md --stage p21-freeze --live`.
- Public sentence (total, stop, warning, API revision) validated against the live measurement and the header: `python3 -I tests/test_core_bound.py`.
