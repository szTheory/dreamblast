---
phase: 22-holly-tracer
reviewed: 2026-12-05T00:00:00Z
depth: standard
files_reviewed: 21
files_reviewed_list:
  - src/db_holly.c
  - src/db_cpu.c
  - src/db_internal.h
  - src/dreamblast.c
  - tools/spg_model.py
  - tools/verification.py
  - tests/test_holly_state.c
  - tests/test_holly_metadata.py
  - tests/test_holly_model.py
  - tests/test_core_bound.py
  - CMakeLists.txt
  - tests/required-suites.json
  - tests/required-controls.json
  - tests/fixtures/sh4/holly_literals.json
  - tests/fixtures/sh4/holly.json
  - tests/test_timer_probe.c
  - tests/test_system_probe.c
  - tests/test_audio_counter.c
  - docs/verification.md
  - README.md
  - tests/test_scene_qualification.py
findings:
  critical: 0
  warning: 2
  info: 2
  total: 4
  necessity: 0
status: issues_found
---

# Phase 22: Code Review Report

**Reviewed:** 2026-12-05
**Depth:** standard (with cross-file reading of the Core)
**Status:** issues_found

## Summary

I traced the Core change in `src/db_holly.c`, the run-loop acceptance block in `src/db_cpu.c`, the memory resolution and bus paths in `src/dreamblast.c`, and the guard and ledger changes. I found no critical defects. I checked the following and they hold.

- **Event time:** `spg_time` computes `ceil(pixels*200/27)`. Its guard `pixels <= (UINT64_MAX-26)/200` prevents the `pixels*200+26` overflow. The `anchor + span` overflow is also guarded, and `UINT64_MAX` is treated as disarmed in both `holly_fire` and `holly_refresh`.
- **STATUS line:** `spg_line` splits `floor(d*27/200)` as `d/200*27 + (d%200)*27/200`. This is exact and cannot overflow.
- **Writes and refusals:** `holly_write` validates every refusal before any mutation. The only refusal-path side effect is `holly_refresh`, which is not reached on refusal.
- **Pair stores:** a pair FMOV store cannot reach a Holly word, because `pair_store_ok` excludes `DB_MEMORY_HOLLY`. A refused second write therefore cannot leave a partial mutation.
- **Acceptance:**
  - `level > IMASK`, BL clear and `pending_branch == 0` are tested together.
  - IMASK is unchanged by `enter_exception`.
  - A TMU0 event that is due fires before the Holly decision, and Holly wins an equal-level tie.
  - Both levels read the live SR on every step while a request is asserted, because wake is 0.
- **Window and reset:**
  - The Holly window resolves only with `allow_system == 1`, so the host observer never reaches it. The profile resolution is gated by `machine->video`.
  - `initialize` calls `holly_reset`, so reset and reload clear all Holly state.
- **Project rules:** no floating-point tokens appear in `src/db_holly.c`. The Core measures 2,938 lines and `test_core_bound.py` passes.

The remaining findings concern a latent defense gap, a loosened guard and two consistency issues.

## Warnings

### WR-01: `db_read_memory` has no explicit refusal for `DB_MEMORY_HOLLY`; safety depends on a single `allow_system == 0` argument

**File:** `src/dreamblast.c:378-383` (resolution at `src/dreamblast.c:146-151`)
**Issue:**
- `db_read_memory` explicitly refuses `DB_MEMORY_SYSTEM` (line 382). It does not do the same for the new `DB_MEMORY_HOLLY`.
- If `kind == DB_MEMORY_HOLLY` ever reached this function, it would skip the PVR, MAPLE and AICA branches. It would then fall into the generic `memcpy(destination, source + (address - base), length)`.
- That path uses `scene_vram` with `DB_SCENE_VRAM_BASE`, so the offset would be a huge `address - base` value, an out-of-bounds read.
- Today this is unreachable, because the host call passes `allow_system = 0`. The Holly branch in `resolve_memory` is guarded by `allow_system != 0`.
- The invariant "the host cannot read the Holly window" rests on one literal argument. The new enum value silently inherits the generic memory path.
- The SYSTEM kind is guarded in two places, and Holly should be guarded the same way.

**Fix:**
```c
    if (kind == DB_MEMORY_INVALID) return DB_INVALID_ARGUMENT;
    if (kind == DB_MEMORY_SYSTEM || kind == DB_MEMORY_HOLLY) return DB_INVALID_ARGUMENT;
```

### WR-02: The permanent Core-size guard was loosened from 3150 to 3500 for a phase whose own budget is 3117

**File:** `tests/test_core_bound.py:42-48, 65-67, 95-99` (docs sentence at `docs/verification.md`, "Core size")
**Issue:**
- The phase stages use limits of 2767, 3117 and 3117 (`HOLLY_BASE + HOLLY_STOP_RULE`). Default mode and the public-sentence check now enforce `STOP22 = 3500` with a warning at `WARN22 = 3150`.
- Raising the stop by 350 lines is a global ratchet change. The Core currently measures 2,938, so every later change gets 562 lines of headroom before any failure.
- The per-stage limits are not enforced by default mode, only by record mode. The 3150 warning threshold is now the old stop.
- Nothing in the diff justifies a 3500 stop beyond the phase budget. The frozen older stage limits (`LIMITS`, `LIMITS20`, `LIMITS21`) still reference the old `STOP`, so the guard is inconsistent.

**Fix:** Either keep the default stop at the value the owner approved for this phase, or record an explicit owner decision for 3500. If the phase budget is 3117, set `STOP22 = HOLLY_BASE + HOLLY_STOP_RULE` and `WARN22` below it. Update the docs sentence, the control strings and the `controls()` assertions to match.

## Info

### IN-01: `take_interrupt` helper is used only by the Holly path; the TMU0 path repeats the same call inline

**File:** `src/db_cpu.c:97-100, 664, 672`
**Issue:**
- The new helper `take_interrupt` wraps `enter_exception(machine, machine->state.pc, DB_VECTOR_INTERRUPT)`.
- The adjacent TMU0 block still spells out `enter_exception(machine, machine->state.pc, DB_VECTOR_INTERRUPT)`.
- The helper comment says the TMU path "keeps its own statement". Two spellings of one entry rule can drift apart.

**Fix:** Use `take_interrupt(machine)` in the TMU0 block as well and drop the helper's caveat comment. This is a one-line change with identical behavior.

### IN-02: Phase and plan identifiers appear in public test source comments

**File:** `tests/test_holly_state.c:1, 247, 962, 1224, 1894`
**Issue:**
- The comments read "Phase 22 Holly suite" and "Plan 22-06 groups", "Plan 22-07 groups", "Plan 22-08 groups" and "Plan 22-09 groups".
- AGENTS.md asks that public artifacts stay self-contained and exclude private workspace history.
- Older docs already cite phase numbers, but the numbered plan ids are workspace planning history. They mean nothing to a reader of the repository alone.

**Fix:** Rename the section banners by content, for example "groups: bits, ack, negatives, latch and levels", and refer to the suite as "the Holly suite".

---

_Reviewed: 2026-12-05_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
