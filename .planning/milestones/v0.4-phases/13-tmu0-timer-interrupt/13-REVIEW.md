---
phase: 13-tmu0-timer-interrupt
reviewed: 2026-11-24T02:58:34Z
depth: standard
files_reviewed: 13
files_reviewed_list:
  - src/dreamblast.c
  - tests/test_timer_state.c
  - tests/test_timer_probe.c
  - tests/test_timer_metadata.py
  - tests/consumer/timer.c
  - tests/consumer/CMakeLists.txt
  - tests/fixtures/sh4/timer.json
  - tests/fixtures/sh4/timer_literals.json
  - tests/test_package.py
  - tests/test_scene_qualification.py
  - tests/required-suites.json
  - CMakeLists.txt
  - docs/verification.md
findings:
  critical: 0
  warning: 5
  info: 6
  total: 11
  necessity: 1
status: issues_found
---

# Phase 13: Code Review Report

**Reviewed:** 2026-11-24T02:58:34Z
**Depth:** standard
**Files Reviewed:** 13
**Status:** issues_found

## Summary

I found no defect in the Core and no critical issue. Every Core finding is Info. The five warnings are test blind spots: single-edit mutants of the Core that change guest-visible behaviour and survive every committed suite. I confirmed each one by running a hand-encoded guest on the real Core and on the mutant and comparing the results.

No structural (fallow) block and no external-reviewer evidence were provided.

**Core.** I traced `src/dreamblast.c` (TMU0 and IPRA registers, `tmu_count`, `tmu_arm`, `tmu_fire`, `tmu_write`, `tmu_request`, the boundary block after the fetch check, `enter_exception`, `resolve_memory`, `system_register`, `read_bus`, `write_bus`, `db_read_memory`, `initialize`) against D-13-04 to D-13-10, the F1 to F12 addenda and the 13-RESEARCH literals.

- The anchor is `retired + 1` for STR0 0-to-1, TCNT writes and TPSC changes. A TCOR write only changes the reload value. UNF-only TCR writes and STR0-unchanged TSTR writes move no phase.
- The reload uses TCOR as of the fire. `tmu_arm` computes `(TCNT + 1) * divisor` in `uint64_t` (at most 2^40) and disarms instead of wrapping near `UINT64_MAX`.
- `tmu_write` validates every refusal before it mutates anything, so a refused TCR or TSTR write is atomic. `MOV.L Rm,@-Rn` commits the pre-decrement only after the bus write succeeds.
- The run-loop order is fetch check first, then timer boundary, then entry followed by `continue`. Entry needs `pending_branch == 0`, level greater than IMASK and BL clear. It consumes no budget and no tick. It saves SPC, SSR and SGR, sets INTEVT 0x400 and MD, RB and BL with the bank exchange, leaves IMASK unchanged, and lands at VBR + 0x600.
- `enter_exception` keeps the TRAPA sequence in the same order of effect. The Phase 12 `trapa-*` mutants are killed by `system_state` and `system_probe`.
- `initialize()` resets every new field, so reset and `db_load` are covered. The only new static is the `const` `tmu_ticks` table, so two instances share nothing mutable.
- `read_bus` and `write_bus` return before any byte-array access for the SYSTEM kind. `db_read_memory` passes `allow_system=0` and now also refuses the kind explicitly.
- Every new resolver branch is gated on `machine->scene`, so the diagnostic profile is dormant.

**Verification I ran** (all in a gitignored build dir `build-review13` and scratch copies; no repo file was touched).

- Fresh Release build and full CTest: 33 of 33 suites passed.
- `test_timer_state.c`, `test_timer_probe.c` and `test_system_state.c` pass under clang ASan and UBSan (`-fno-sanitize-recover=undefined -Werror`).
- The public header and every hash-pinned file are byte-identical to `f7c0729` (`git diff --quiet f7c0729 HEAD` over the header, `tests/test_cpu.c`, `tests/test_scene_framebuffer.c`, `tests/test_interactive_devices.c`, both encoders, `tests/consumer/compiled.c`, `tests/consumer/interactive.c`, the compiled fixture sources and the linker script).
- The Core grew by 311 inserted lines over `src/` and the header since `f7c0729` (`git diff f7c0729 HEAD --numstat`); `src/dreamblast.c` plus the header total 1,305 lines. This matches `docs/verification.md` and is under the 1,200-line bound.
- A scan of every touched public file for `.planning` paths, `D-13-*`, `F1`-style addendum ids, requirement ids, finding ids, personal paths and private-workflow vocabulary found none. The only roadmap vocabulary is "Phase 13", "Phase 14" and "v0.4 bound" in `docs/verification.md`, which has the same precedent in the Phase 12 section (IN-06).
- `tests/test_timer_metadata.py --group provenance` (13 of 13 controls rejected) and `--group crosscheck` (10 guests, 1,758 words equal the `sh-elf-as` output) pass when run by hand.

**Independent differential fuzz.** I wrote a stand-alone fuzzer outside the repo (`.../scratchpad/rev13/fuzz.c`) that includes the Core source. It builds random scene programs that start TMU0 with random TCOR, TCNT, TPSC, UNIE, IPRA and SR values, mix register writes and reads, delay-slot branches and `DT` loops, run a handler that clears UNF and executes RTE, and compare `run(n)` against one-instruction steps and against random splits over every hidden timer, system, bank and RAM field. After every single step it asserts four structural invariants: `armed` implies `STR0`, `tmu_wake` equals its definition, no armed event lies in the past, and TCR holds only supported bits. Result on the real Core: 3,000 programs (about 250 take at least one interrupt), 12,000 splits, 0 divergences, 0 invariant violations.

**Mutation probe.** I built 193 single-edit mutants of `src/dreamblast.c` in scratch copies (148 in the first batch, 45 in the second; harness `mutate.py`, `mutate2.py` and `gaps*.py` in the scratch directory). Each was run against the whole portable C battery (`test_timer_state`, `test_timer_probe`, `test_system_state`, `test_system_probe`, `test_cpu`, `test_api`, `test_compiled_cpu`, `test_scene_framebuffer`, `test_interactive_devices`). The installed-consumer tracer and the Python-driven suites were not in the battery.

- 157 mutants were killed: 138 by `timer_state` (many also by `timer_probe`), 13 only by `timer_probe` (saturation, initialisation and wake-cache internals that no public suite can see) and 6 only by the Phase 12 suites (the TRAPA refactor and the TRA, EXPEVT and INTEVT widths). The 10 committed lane mutants are a small subset of what the suites catch.
- 36 survived: 14 expose real test gaps (WR-01 to WR-05), 4 are behaviourally equivalent but change the hot-path wake cache (IN-02), and 18 are equivalent or killed only by design.

| Class | Survivors |
|-------|-----------|
| Real gap, WR-01 (stopped timer arms) | `fire-no-armed-gate`, `w-tcr-rearm-stopped`, `w-tcnt-no-str0-gate` |
| Real gap, WR-02 (TCOR write while stopped) | `w-tcor-loads-tcnt` |
| Real gap, WR-03 (IPRA store and readback) | `w-ipra-or`, `w-ipra-mask`, `w-ipra-clear-low`, `w-ipra-read-only-top`, `rd-ipra-masked` |
| Real gap, WR-04 (freeze instant) | `w-str0-freeze-plus1`, `w-str0-freeze-minus1`, `w-tcr-freeze-plus1`, `w-tcr-freeze-minus1` |
| Real gap, WR-05 (zero count) | `arm-tcor0-special` |
| Wake-cache only, IN-02 | `fire-no-refresh`, `refresh-wake-or`, `refresh-wake-unf-only`, `run-fire-no-gate` |
| Unreachable or redundant, IN-01 | `resolve-length-eq-width`, `count-divisor-clamp`, `req-no-unf`, `ent-no-md`, `count-ge-to-gt`, `count-le-to-lt`, `rd-tstr` (equal to `STR0` except at a saturated anchor) |
| Equivalent rewrite | `sysreg-tcor-width1` (the width-2 branch returns first), `fire-rearm-now`, `fire-eq`, `ent-keep-pending`, `rd-tcnt-uses-event`, `rd-ipra-extended`, `fire-set-unf-after-arm` |
| No-op edit (my harness) | `count-anchor-plus`, `read-tcr-zero-ext-lost` |
| Survive by design (D-13-03) | `obs-refusal-removed`, `obs-allow-system` (the pair `obs-both` is killed) |

The 10 committed lane mutants all die in their named groups (the lane passed in my CTest run). The lane omits any anchor off-by-one, BL-check, IPRA, stopped-timer or freeze-instant mutant, which is exactly where the real gaps sit.

## Warnings

### WR-01: Test gap: a stopped timer can be armed and fire, and nothing detects it

**File:** `src/dreamblast.c:722`, `src/dreamblast.c:752`, `src/dreamblast.c:758` (suite: `tests/test_timer_state.c`, `tests/test_timer_probe.c:286-296` and `:398-446`)
**Issue:** Three mutants make a timer with `STR0 = 0` arm or reload, and all three survive every suite:
- `fire-no-armed-gate`: drop `machine->tmu_armed != 0U &&` from `tmu_fire`.
- `w-tcr-rearm-stopped`: `if (rescaled && machine->tmu_str0 != 0U) tmu_arm(...)` becomes `if (rescaled) tmu_arm(...)`.
- `w-tcnt-no-str0-gate`: arm on a TCNT write of 0 while stopped.

The only "stopped timer never underflows" row is matrix row 14, which never starts the timer. No guest keeps a masked or blocked request (UNF and UNIE asserted, `tmu_wake == 0`) across a TSTR stop. No guest changes TPSC, or writes TCNT 0, while stopped with a small count and then idles past the span.

I ran guests on the real Core and on each mutant (hand-encoded words; build scripts `gaps.py` and `gaps3.py` in the scratch directory).
- **Stop with an asserted, masked request** (TCOR = TCNT = 3, /4, IPRA level 8, reset IMASK 15, STR0 set, 100 NOPs, STR0 cleared, 200 NOPs, read TCNT). Real: TCNT stays frozen at 1. Mutant: it reloads to 3 and the stopped timer keeps running.
- **TPSC 0 to 1 written while stopped, with TCNT = TCOR = 2** (400 NOPs, read TCR). Real: TCR reads 0x001 (UNF clear). Mutant: TCR reads 0x101 (UNF set).
- **TCNT = 0 written while stopped** (100 NOPs, read TCR and TCNT). Real: UNF stays 0 and TCNT stays 0. Mutant: UNF set, TCNT 0xFFFFFFFF.

A zombie timer on a stopped TMU0 is a visible behaviour error in the one state a guest must be able to rely on.

**Fix:** Add three small scene guests to `tests/test_timer_state.c` (each with a literal expectation in the new tables and a derived tag), and add the structural invariants to the probe so the whole class is closed:
1. In `group_hidden`, after every single step of `stepper`, assert `tmu_armed == 0 || tmu_str0 == 1` and `tmu_wake == (UNF && UNIE ? 0 : armed ? event : UINT64_MAX)` and `!armed || tmu_event >= state.retired`. In a 500-program random run these invariants caught `fire-no-armed-gate` (program 77), `w-tcr-rearm-stopped` (program 1), `w-tcnt-no-str0-gate` (program 15) and `fire-no-refresh` (program 5). They did not catch the freeze-instant mutants of WR-04.
2. Run each of the three scenarios above through `suite_timer_*` with literal expected TCR and TCNT values.
3. Add one lane mutant (for example `fire-no-armed-gate`), expected in group `period` or a new `stopped` group, and raise `EXPECTED_MUTANTS`.

### WR-02: Test gap: a TCOR write while STR0 is clear is never shown to leave TCNT alone

**File:** `src/dreamblast.c:748` (suite: `tests/test_timer_state.c`, guests `case_timer_tracer_words`, `suite_timer_drive_words`, `suite_timer_resync_words`)
**Issue:** Mutant `w-tcor-loads-tcnt` (`if (machine->tmu_str0 == 0U) machine->tmu_tcnt = value;` after the TCOR store) survives. D-13-06 says a TCOR write "leaves TCNT and the tick phase untouched". The suites test that only for a running timer (resync block B2). Every guest that writes TCOR while stopped either writes TCNT afterwards or writes the same value to both (`3`, `3`), so the mutant is invisible.

On the real Core, TCNT = 5 then TCOR = 9 (stopped) reads TCNT 5. The mutant reads 9.

**Fix:** In the regs or resync guest, write TCNT = 5, then TCOR = 9 while stopped, then read TCNT (expect 5) and TCOR (expect 9). Record the literal id `underflow-reload` (or a new S literal) as the source.

### WR-03: Test gap: IPRA is stored "as written" but only bits 15:12 are ever written or read back after a single store

**File:** `src/dreamblast.c:760` and `src/dreamblast.c:779` (suite: `tests/test_timer_state.c:2096-2115`, `check_drive` at `:2417-2432`)
**Issue:** Five mutants survive: `w-ipra-mask` (`value & 0xF000`), `w-ipra-clear-low` (`& 0xFF00`), `w-ipra-read-only-top` (`& 0xFFF0`), `rd-ipra-masked` (mask on read) and `w-ipra-or` (`|=`). D-13-09 and the S literal `ipra-stored-as-written` say IPRA keeps 16 bits as written and a write replaces the register.

Why the suites miss them:
- The matrix row with IPRA 0x0FFF writes it but `check_drive` never compares mailbox word 10 (the IPRA read-back); it checks words 9 and 11 only.
- The tracer and regs guests only ever store 0x8000 or 0xF000.
- No guest writes IPRA twice with a lower second level, so `|=` is invisible. In the "raise the level" row the OR gives 0xF000 where the store gives 0x8000, and both are above IMASK 7.

With the guest from my `gaps.py` (store 0x8000, then 0x0FF1, IMASK 7), the real Core reads back 0x00000FF1 and takes no interrupt. The `|=` mutant reads back 0xFFFF8FF1 and takes the entry (stops `FETCH_FAULT` at 0x600).

**Fix:**
1. In `check_drive`, add `CHECK(ob->mb[10] == (sign-extended c->ipra2))` using a literal per row, or add a dedicated row with ipra2 = 0x0FF1.
2. Add a "lower the level" row: IPRA 0x8000 then 0x1000 with IMASK 7 must give no entry and a read-back of 0x1000.
3. Add an IPRA = 0x1234 store with a `MOV.W` read-back expecting 0x1234.

### WR-04: Test gap: the freeze instant of a STR0 stop and of a TPSC change is not pinned at a tick edge

**File:** `src/dreamblast.c:743` and `src/dreamblast.c:756` (suite: `tests/test_timer_state.c:1556-1731`, `suite_timer_resync_words`; expected rows at `:2008-2028`)
**Issue:** Four mutants survive, replacing `tmu_count(machine, now)` by `now + 1U` or `now - 1U` in the STR0 stop (`w-str0-freeze-plus1`, `w-str0-freeze-minus1`) and in the TPSC rescale (`w-tcr-freeze-plus1`, `w-tcr-freeze-minus1`). The stop and rescale writes in the resync guest land mid-tick (offsets 41 and 37), so floor division hides an off-by-one of the freeze instant. The anchor (`now + 1`) and the read instant are pinned; the stop and rescale instants are not.

Confirmed by guests: TCNT = TCOR = 3, /4, STR0 store at index s (anchor s + 1), then a stop store at anchor + 32 (a tick edge) or anchor + 31.
- At anchor + 32: real TCNT 1, `now - 1` mutant 2.
- At anchor + 31: real TCNT 2, `now + 1` mutant 1.
- The same split holds for a TPSC 0-to-1 write at the same two offsets.

**Fix:** Add the two edge offsets (anchor + 16k and anchor + 16k - 1) for the STR0 stop and for the TPSC write to the resync guest, each with a literal TCNT expected value derived from `N - floor((t - A) / div)`.

### WR-05: Test gap: TCNT = 0 or TCOR = 0 (a one-tick period) is never exercised

**File:** `src/dreamblast.c:708` (suite: all drive, tracer and count guests)
**Issue:** Mutant `arm-tcor0-special` (`(tcnt + (tcnt == 0 ? 0 : 1)) * divisor`) survives. Every guest uses TCNT and TCOR of 1, 2, 3, 5, 7, 10 or 0xFFFFFFFF. A zero count is the boundary of the period literal `TCOR + 1`: with TCNT = TCOR = 0 the first underflow is one tick after the anchor, not at the anchor.

With TCNT = TCOR = 0 at /4, a TCR read at anchor + 14 must show UNF clear. Real: 0x20. Mutant: 0x120 (it fires at the anchor and then on every boundary).

**Fix:** Add a TCNT = TCOR = 0 row to the model or period cases: first entry delta 16 and period 16 at /4. Add TCOR = 0 to the saturation arithmetic (`span == divisor`).

## Info

### IN-01: Impossible-state guards that no real run can reach (necessity)

**File:** `src/dreamblast.c:226`, `src/dreamblast.c:695`, `src/dreamblast.c:703`, `src/dreamblast.c:859`
**Category:** necessity
**Issue:** Four conditions defend states that cannot occur. Removing them is a decision for a human; I list the evidence.
- `length == width` in `resolve_memory` (`:226`): every caller that passes `allow_system != 0` passes `length == width` (`load32` and `store32` pass 4, 4; the legacy store and load arms pass `width, width`; `db_read_memory` passes `allow_system = 0`). Mutant `resolve-length-eq-width` survives all suites. This is the successor of Phase 12 IN-03, still redundant.
- `select > 2U ? 0U : select` in `tmu_divisor` (`:695`): the only writers of `tmu_tcr` are `initialize` (0), `tmu_write` index 6 (refuses TPSC above 2 at `:754`) and `tmu_fire` (ORs UNF). TPSC above 2 is unreachable. Mutant `count-divisor-clamp` survives.
- `ticks >= tcnt ? 0U : ...` in `tmu_count` (`:703`): the loop-top fire guarantees no underflow is due in `(anchor, retired]`, and saturation disarms, so `ticks <= tcnt` always. At equality both forms give 0. The only test that needs the clamp builds an impossible state by hand (`tests/test_timer_probe.c:484`, anchor `UINT64_MAX - 1000` with TCNT 2). Mutant `count-ge-to-gt` survives.
- `| DB_SR_MD` in `enter_exception` (`:859`): MD is always 1 in the scene profile because `LDC` and `RTE` refuse MD = 0 and the initial SR has MD = 1. This is Phase 12 IN-02 carried into the shared helper. Mutant `ent-no-md` survives. Related: the `UNF` test in `tmu_request` (`:731`) is always true at its only call site (`:996`), so `req-no-unf` survives.

The `length == width` and clamp guards are cheap defence for a future caller or a future writer of TPSC. The Phase 12 review already recorded the other two. I list them because they cost review and test effort.
**Fix:** Either keep them and add a one-line comment naming the invariant, or delete them and rely on the probe invariants proposed in WR-01 (and `assert`-style tests of the writers).

### IN-02: The hot-path wake cache has no behavioural pin, so a silent loss of the one-compare path survives

**File:** `src/dreamblast.c:715-728`, `src/dreamblast.c:994`
**Issue:** `tmu_wake` is a pure performance cache. Four mutants are behaviourally equivalent but turn the one-compare hot path into a per-instruction slow path, and all survive: `fire-no-refresh` (wake stays at the old event after a fire), `refresh-wake-or`, `refresh-wake-unf-only` (wake 0 whenever UNF or either bit is set) and `run-fire-no-gate` (always take the slow path). The benchmark in `docs/verification.md` shows no regression today, and `group_hidden` compares `tmu_wake` between machines but never against its definition, so a regression would not fail any suite. Performance itself is out of scope; the unpinned contract is the finding.
**Fix:** The invariant check in WR-01 (step 1) closes `fire-no-refresh` and the stale-wake class. Add one probe check that after a fire with UNIE clear the wake equals the next event.

### IN-03: Register indices 0 to 7 are bare integers in three functions, and `tmu_request` computes acceptance

**File:** `src/dreamblast.c:204-212`, `src/dreamblast.c:740-759`, `src/dreamblast.c:775-779`
**Issue:** `system_register` returns 0 to 7, `tmu_write` branches on `index == 3`, `4`, `5`, `6` and `read_bus` branches on `pvr_index == 0` to `6`, with the only legend in one comment. A transposition in any of the three would be a silent bug (`sysreg-tcor-idx` is caught today only because the suites read both registers). The index also travels through the `pvr_index` parameter, which the Maple and AICA kinds already use. Separately, `tmu_request` (`:730`) also tests IPRA, IMASK and BL, so it is an acceptance predicate, while the docs and the F9 addendum call the request "UNF and UNIE".
**Fix:** Introduce a small `enum { SYS_TRA, SYS_EXPEVT, SYS_INTEVT, SYS_TSTR, SYS_TCOR0, SYS_TCNT0, SYS_TCR0, SYS_IPRA }` used by all three functions, and rename `tmu_request` to `tmu_accepts`.

### IN-04: An orphaned comment in `group_refusals` claims coverage the group does not have

**File:** `tests/test_timer_state.c:2926`
**Issue:** The comment reads "A refusal that follows a running timer changes none of it: the same program still reads the old count after it." No code follows it in this group, and every refusal row runs on an idle timer. The "timer in flight" refusal coverage exists only in the probe (`group_atomic`, `running` loop, `tests/test_timer_probe.c:418-427`), which pokes the hidden fields directly.
**Fix:** Delete the comment or move it to the probe; or add the guest the comment describes (a running timer, a refused TCR write, then a TCNT read).

### IN-05: Printed counts are never compared to a reviewed number, and one lane mutant id names a behaviour it does not implement

**File:** `tests/test_timer_probe.c:566-571`, `tests/test_timer_state.c:3606`, `tests/test_timer_metadata.py:53-55`
**Issue:**
- The probe prints `hidden-splits=145`, `atomic=108` and the suite prints `GROUP ... checks=N`, but nothing compares them to a reviewed value. The only gate that reads one is `GROUP p4-neighbours pass checks=[1-9][0-9]*` (`test_timer_metadata.py:278`), which accepts any non-zero count. Table digests in `timer.json` do pin the row tables, so a deleted row is caught elsewhere; a loop that silently stops iterating is not.
- Lane mutant `unf-not-coalesced` appends `&& UNF == 0` to the fire gate. That stops the timer while UNF is set (no reload, no advance); it does not make underflows queue or toggle UNF. It is killed in group `coalesce`, but the id and the D-13-12 wording ("UNF not coalesced") describe a different edit.
**Fix:** Pin `hidden-splits`, `atomic` and each `GROUP` count in the provenance record (as `EXPECTED_CONTROLS` is) or print and compare them in the probe. Rename the mutant `unf-set-blocks-fire`, or replace it with `machine->tmu_tcr ^= DB_TCR_UNF` (toggle) so the lane kills a real non-coalescing edit.

### IN-06: `docs/verification.md` still carries Phase 12 statements that Phase 13 made stale, and roadmap labels in a public file

**File:** `docs/verification.md:494-500`, `docs/verification.md:538`, `docs/verification.md:597`, `docs/verification.md:623`
**Issue:**
- The Phase 12 section says the scene `unsupported` string "gained `interrupts`, `TMU`" and that an access "outside the three registers" stops `LOAD_FAULT` or `STORE_FAULT`. After Phase 13 the string lost both tokens and there are eight private registers. The new section says so, but the older paragraph is still presented as current and has no "superseded" note.
- The Phase 13 section uses "Phase 13", "owned by Phase 14" (`:597`), "the v0.4 timer work" (`:538`) and "the 1,200-line v0.4 bound" (`:623`). These are roadmap labels, not decision or finding ids, and the Phase 12 section has the same precedent (`:510`, `:534`), so this is not a violation. They will go stale when the roadmap is renumbered.
**Fix:** Add "(superseded in Phase 13: see below)" to the two Phase 12 sentences, or reword them as history. Prefer "the native-host requalification" to "owned by Phase 14" in the public text.

---

_Reviewed: 2026-11-24T02:58:34Z_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
