---
phase: 24-outside-gate-debt-and-closeout
plan: "07"
recorded: 2026-12-05
---

# Phase 24 Core freeze record

This record fixes the Core identity before the independent review and the single FINAL REF run.

## Freeze rule

From this record on, a change to anything under `src` or `include`, or to the public header, is a stop finding: it is reported to the orchestrator, not fixed. A Core fix would reopen the freeze, rerun the Holly suites and the line record, and need a new CORE FREEZE line. Review fixes outside `src` and `include` stay allowed before FINAL REF and are recorded by the orchestrator in 24-REVIEW-FIX.md. Plan 24-08 compares the commit and the per-file hashes below live before and after every run.

## Identity

Last commit that touched `src` or `include` (`git log -1 --format=%H -- src include`):

```
618f5d4eece193a1b18cff6798e3108e0d5c733b
```

Core total (tracked lines under `src` and `include`, measured by `tests/test_core_bound.py`): 3003. Public API revision (`DB_API_REVISION`): 7. Stop 3500, warning 3150.

SHA-256 of each tracked file under `src` and `include` (Python hashlib over `git ls-files src include`):

```
d1bdc2911e9797ab1274696109a41c5aab436ed5f7166a74b27fe17ef1218306  include/dreamblast/dreamblast.h
aaa42f3d1f6b72325d06d6e590f7eafa6765d93f88d1171f4a9589f4b6833483  src/db_cpu.c
02b819bc338b234680043e02f7220c18252f3ad2e3824edead5babd0063acffe  src/db_fpu.c
fda93a6be86e44593967b203a8c636b77137f4e1b8174b6f1dd2ac1b7463014a  src/db_holly.c
e6780839f3ef918a67fdf960b95b2ee8ad6fda091076909f58847801dad91525  src/db_internal.h
6d968632d858df5844b5ac82d293b87ba057694aea46ae4e2ae15d5320bf1303  src/dreamblast.c
```

## Copied verdict lines

```
OUTSIDE GATE: PASSED (core delta +47 lines, total 3003, mutants 13/13 killed)
NATIVE PREFLIGHT: AVAILABLE
```

Linux run 1 was UNAVAILABLE (container_timeout from host load). QUAL-19 stays open until Linux run 2 executes in plan 24-08 on a quiet host. This record does not claim a Linux result.

## Record lines

```
CORE FREEZE: commit=618f5d4eece193a1b18cff6798e3108e0d5c733b lines=3003 api_revision=7 stop=3500 warn=3150
LINE CHECK p24-freeze: WITHIN total=3003 limit=3150
```
