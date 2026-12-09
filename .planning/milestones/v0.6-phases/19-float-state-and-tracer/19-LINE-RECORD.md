# Phase 19 line record

Measured with `tracked_core_lines` (newline count of tracked files under `src/` and `include/`), after `src/db_fpu.c` is tracked.

## Tracer measurement

| File | Lines |
|---|---|
| include/dreamblast/dreamblast.h | 172 |
| src/db_cpu.c | 1190 |
| src/db_fpu.c | 70 |
| src/db_internal.h | 173 |
| src/dreamblast.c | 831 |
| **Total** | **2436** |

Baseline before Phase 19: 2,294. Tracer delta: +142 (2436 - 2294).

## Rule

A stage is WITHIN when `total + remaining + 500 <= 3150`, where remaining is the projected rest of Phase 19 lines and 500 is reserved for Phase 20.

| Stage | Remaining | Limit |
|---|---|---|
| tracer | 180 | 2470 |
| moves | 110 | 2540 |
| transfers | 20 | 2630 |
| refusals | 0 | 2650 |
| final | 0 | 2650 |

Tracer inputs: 2436 + 180 + 500 = 3116 <= 3150, so the tracer is within its limit of 2470 (headroom 34 lines).

LINE VERDICT: WITHIN total=2436 limit=2470

## Moves measurement (plan 19-08, 2026-12-05)

Measured with `tracked_core_lines` after the moves Core change (all files tracked).

| File | Lines | Change from the tracer measurement |
|---|---|---|
| include/dreamblast/dreamblast.h | 172 | 0 |
| src/db_cpu.c | 1257 | +67 |
| src/db_fpu.c | 70 | 0 |
| src/db_internal.h | 174 | +1 |
| src/dreamblast.c | 831 | 0 |
| **Total** | **2504** | **+68** |

Moves delta: +68 (2504 - 2436), against a projected 110 for the stage. Moves inputs: 2504 + 110 + 500 = 3114 <= 3150, so the stage is within its limit of 2540 (headroom 36 lines). The delta holds seven rows, the register helper, the pair store guard, execute_fmov (single and pair forms) and the FRCHG and FSCHG arms; the SZ bit constant is the one line in the private header.

LINE CHECK moves: WITHIN total=2504 limit=2540

## Transfers measurement (plan 19-10, 2026-12-05)

Measured with `tracked_core_lines` after the transfers Core change (all files tracked).

| File | Lines | Change from the moves measurement |
|---|---|---|
| include/dreamblast/dreamblast.h | 172 | 0 |
| src/db_cpu.c | 1286 | +29 |
| src/db_fpu.c | 98 | +28 |
| src/db_internal.h | 176 | +2 |
| src/dreamblast.c | 831 | 0 |
| **Total** | **2563** | **+59** |

Transfers delta: +59 (2563 - 2504), with 20 lines still projected for the rest of the phase after this stage. Transfers inputs: 2563 + 20 + 500 = 3083 <= 3150, so the stage is within its limit of 2630 (headroom 67 lines). The delta holds nine rows, the transfer and arithmetic arms in the FPU execution function, the combined add, subtract and multiply wrapper, db_fpu_mul and its alias and declaration.

LINE CHECK transfers: WITHIN total=2563 limit=2630

## Refusals measurement (plan 19-12, 2026-12-05)

Measured with `wc -l` over the tracked Core files after the refusals Core change (the FD and PR guard).

| File | Lines | Change from the transfers measurement |
|---|---|---|
| include/dreamblast/dreamblast.h | 172 | 0 |
| src/db_cpu.c | 1292 | +6 |
| src/db_fpu.c | 98 | 0 |
| src/db_internal.h | 176 | 0 |
| src/dreamblast.c | 831 | 0 |
| **Total** | **2569** | **+6** |

Refusals delta: +6 (2569 - 2563): the private FD constant with its blank line, and the guard with its three comment lines. The public header is unchanged.

LINE CHECK refusals: WITHIN total=2569 limit=2650

## Final measurement (plan 19-16, 2026-12-05)

Measured with `wc -l` over the tracked Core files after the closing plan, which edits no source.

| File | Lines | Change from the refusals measurement |
|---|---|---|
| include/dreamblast/dreamblast.h | 172 | 0 |
| src/db_cpu.c | 1292 | 0 |
| src/db_fpu.c | 98 | 0 |
| src/db_internal.h | 176 | 0 |
| src/dreamblast.c | 831 | 0 |
| **Total** | **2569** | **0** |

The total is below the 2,835 warning level; no reason is needed.

LINE CHECK final: WITHIN total=2569 limit=2650
