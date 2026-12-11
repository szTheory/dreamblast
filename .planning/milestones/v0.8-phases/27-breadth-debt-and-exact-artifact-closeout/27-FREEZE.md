---
phase: 27-breadth-debt-and-exact-artifact-closeout
plan: "04"
recorded: 2026-12-10
---

# Phase 27 Core and loader freeze record

This record fixes the exact source artifact before the independent review and the single FINAL REF run.
It covers the Core (`src/` and `include/`) and the loader (`loader/`) trees. It changes no product file.

## Freeze rule

From this record on, a change under `src`, `include` or `loader` is a stop finding: it is reported to
the orchestrator, not fixed. A fix inside any of those trees reopens this freeze: it needs a new
`27-FREEZE.md` record with refreshed commits and per-file hashes, and a new FINAL REF and rerun. Review
fixes outside `src`, `include` and `loader` are allowed before FINAL REF and are recorded by the
orchestrator in `27-REVIEW-FIX.md`. Plan 27-05 compares the commits and the per-file hashes below live
before and after every FINAL REF run.

## Identity

FREEZE COMMIT: 6788b58b6701fc3583a2add92d53e703192ab667
LOADER FREEZE COMMIT: 9918bb9741f3dc3b0ff64fcf753cd7fb83e2a9f9

The first line is the last commit that touched `src` or `include`
(`git log -1 --format=%H -- src include`); the second is the last commit that touched `loader`
(`git log -1 --format=%H -- loader`).

REOPENED BY: the phase 27 review fix (commits `6c2c934`, `d33aaee`, `9918bb9` touched `loader/`).
The new FINAL REF is recorded by plan 27-05. The `src`/`include` freeze commit is unchanged because
no review fix touched those trees.

CORE TOTAL: 3047
CORE STOP: 3500
CORE WARN: 3150
LOADER TOTAL: 333
LOADER STOP: 350
LOADER WARN: 315
API REVISION: 8
DBELF API REVISION: 1

`CORE TOTAL` is the live tracked newline count over `src` and `include` from
`tracked_core_lines()` in `tools/linux_portable.py`. `LOADER TOTAL` is the live tracked newline count
over `loader` with the same rule. The stop and warning values match `tests/test_loader_bound.py`
(loader stop 350, warning 315) and the Core stop and warning carried from the line records
(Core stop 3500, warning 3150). `API REVISION` is `DB_API_REVISION` in
`include/dreamblast/dreamblast.h`; `DBELF API REVISION` is `DBELF_API_REVISION` in
`loader/dreamblast_elf.h`.

## Per-file SHA-256

SHA-256 of every tracked file under `src`, `include` and `loader`, computed over the live bytes
(`git ls-files -- src include loader`):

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

## Record lines

```
CORE FREEZE: commit=6788b58b6701fc3583a2add92d53e703192ab667 lines=3047 api_revision=8 stop=3500 warn=3150
LOADER FREEZE: commit=9918bb9741f3dc3b0ff64fcf753cd7fb83e2a9f9 lines=333 api_revision=1 stop=350 warn=315
```
