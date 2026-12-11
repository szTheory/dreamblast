---
phase: 29-claim-table-debt-and-exact-artifact-closeout
plan: "03"
recorded: 2026-12-10
---

# Phase 29 Core and loader freeze record

This record fixes the exact source artifact before the v0.9 FINAL REF qualification runs. It covers the
Core (`src/` and `include/`), the loader (`loader/`) and the native host input list. It changes no product
file.

## Freeze rule

From this record on, a change under `src`, `include`, `loader` or any file in the host input list below
is a stop finding: it is reported to the orchestrator, not fixed. A fix inside any of those trees or
files reopens this freeze and needs a new `29-FREEZE.md` record with refreshed commits, totals and
hashes, a new FINAL REF and a full rerun. Review fixes outside `src`, `include`, `loader` and the host
input list were applied by the orchestrator before this record and committed as a product commit; they
do not reopen the freeze. Every qualification run in `29-QUAL-RECORD.md` checks the two freeze diffs
before and after the run.

## Re-freeze after the owner-authorized bound change

The owner authorized raising the sanitizer tests-stage bound to a measured value. That change edits
`tools/verification.py`, which is one of the host input files below, so it reopens this freeze as the
freeze rule requires. The refreshed record keeps the same Core and loader freeze commits and totals
(no `src`, `include` or `loader` file changed) and records the new host-source digest and the new
FINAL REF.

FINAL REF: 25e9f4a9632c214eb69eaba42e543ba1467edd5d

The prior host-source digest was `e413172a9dd735bd66cd7dce21e57bf2a06aa1e23033f14e75455e4e088dad51`;
it changed only because `tools/verification.py` changed. The bound change is the measured
`TESTS_TIMEOUT_DEFAULT = 240` (sanitizer `tests-portable` 198.172 s for the 58-suite inventory, plus
20 percent headroom, rounded up to the next 30 s). No Core or loader file changed.

## Identity

CORE FREEZE COMMIT: 6788b58b6701fc3583a2add92d53e703192ab667
LOADER FREEZE COMMIT: 9918bb9741f3dc3b0ff64fcf753cd7fb83e2a9f9
CORE TOTAL: 3047
CORE STOP: 3500
CORE WARN: 3150
LOADER TOTAL: 333
LOADER STOP: 350
LOADER WARN: 315
API REVISION: 8
HOST SOURCE SHA256: c9f727b29bd627b1f1af572d9044ad5d14c2882410424e440e3fcaa1d43ba2f4

The first line is the last commit that touched `src` or `include` (`git log -1 --format=%H -- src include`);
the second is the last commit that touched `loader` (`git log -1 --format=%H -- loader`). Neither moved in
this milestone: no review fix and no Phase 29 plan touched those trees.

`CORE TOTAL` is the live tracked newline count over `src` and `include` from `tracked_core_lines()` in
`tools/linux_portable.py`. `LOADER TOTAL` is the live tracked newline count over `loader` with the same rule.
The stop and warning values match `tests/test_loader_bound.py` (loader stop 350, warning 315) and
`tests/test_core_bound.py` (Core stop 3500, warning 3150). `API REVISION` is `DB_API_REVISION` in
`include/dreamblast/dreamblast.h`.

`HOST SOURCE SHA256` is `_manifest_digest(_source_hashes(HOST_INPUTS))` from
`tools/check_test_card_host.py`, computed over the live bytes of the host input list below.

## Host input list

The native host identity inputs are the `HOST_INPUTS` tuple in `tools/check_test_card_host.py`:

```
tools/macos/SceneHost.h
tools/macos/SceneHost.m
tools/macos/CMakeLists.txt
tools/macos/testcard_selftest.m
tools/check_host.py
tools/check_test_card_host.py
tools/compiled_artifact.py
tools/verification.py
tests/test_pvr_test_card.c
tools/encode_pvr_test_card.py
tools/test_card_oracle.py
tests/fixtures/sh4/test_card_pattern.json
tests/fixtures/sh4/pvr_test_card.json
```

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
HOST FREEZE: sha256=c9f727b29bd627b1f1af572d9044ad5d14c2882410424e440e3fcaa1d43ba2f4 inputs=13
```
