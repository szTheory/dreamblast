# v0.7 Holly interrupts and progressive SPG vblank: verification plan

**Checked:** 2026-12-05. Research input, nothing decided. [OBS] read this session, [INF] inferred or recommended, [UNK] unknown.
Reads: AGENTS.md, AUTONOMY.md (verification and efficiency), [NEXT5-HOLLY-SOURCES](NEXT5-HOLLY-SOURCES.md) (keys C/N/L/K/M/F/X/W/R below are that ledger's), [V06-FLOAT-VERIFICATION](V06-FLOAT-VERIFICATION.md), [V06-GAME-PLAN](V06-GAME-PLAN.md), `docs/verification.md` (Phase 13 timer section, check costs, CI), `tests/mutation_lane.py`, `tests/test_timer_metadata.py`, structure of `tests/test_timer_state.c`.
No emulator or console was run. No source or tests were edited. Third-party pages were read through WebFetch only (section 7).

## 0. Verdict

[INF] The v0.4 timer pattern transfers almost whole: a synthetic, declared time base, a C suite whose expected values are author-derived literals each tagged `derived: <name>`, a portable named-mutant lane, a provenance suite that pins the guest words and literal table, a split/reset/isolation sweep, and a local-tier assembler crosscheck. What does NOT transfer is the strength of the oracle: the SH-4 half (IRL levels, INTEVT, IMASK, VBR+0x600) is vendor-cited; the Holly/SPG half (bit positions, which line raises which bit, write-1-clear, latch) is community-grade with shared lineage. The plan must therefore (a) make every Holly literal carry its source key and a grade, (b) split passing claims into "vendor-cited" and "community-agreed", and (c) put the heaviest mutation pressure on the Holly half, where one wrong belief would pass every test.

## 1. Independent oracle (decision 1)

**Recommendation: three layers, in this order; add the Python schedule model.**

1. [INF] **Own cited literals first.** One table (section 2.A) of expected values written from C, N, L, K (pinned revisions in NEXT5) and R before any Core edit. Each row: value, source keys, agreement grade (`vendor`, `community-2+`, `community-1`, `declared`), and a `derived:` name that the C suite and the provenance suite both reference, as in `test_timer_state.c`. Rows graded `declared` (wrap length count+1, synthetic instructions-per-line) are labelled choices, never "sourced".
2. [INF] **Emulators as corroboration only.** For each `community` row record whether at least one of M, F, W, X agrees (NEXT5 already did most of this). A row where the best pair is only {K, L, N, C} (one lineage) is graded `community-1`. A disagreement (e.g. VBLANK_INT reset value `00150104` vs `01500104`, SPG_STATUS bits 11-13, SPG_CONTROL `[7:6]`) removes the row from the slice and makes it a stop-on-unsupported test, never a coin flip.
3. [INF] **Independent Python schedule model, yes, small.** `tools/spg_model.py` (stdlib, integers only, no import from any other repo tool or C text) computes, from `(vcount, vblank_in, vblank_out, line_cost, start index)`, the exact retired-index of every vblank-in and vblank-out event over N frames, the SPG_STATUS line at every index, and the interrupt entry index given a handler latency of zero. It is the analogue of `float_model.py`. It is justified because the C core will compute events incrementally (a next-event deadline, like `tmu_event`) while the model computes them in closed form (`index = start + line_cost * (frame*(vcount+1) + line)`): two different algorithms, so an off-by-one or a drift after reschedule shows as a diff. Keep it under about 120 lines; cap rows; its self-controls (a deliberately wrong wrap must disagree with a hand-computed three-frame table) mirror v0.6.

**Avoiding circularity [INF]:**
- The model and the C suite take their numbers from the literal table (section 2.A), not from each other; a provenance test fails if a literal in the C suite, the model default table and the fixture JSON differ (three-way, like timer.json vs words).
- The model is written first and committed before the Core change, with its own predicted event table pinned by hash; Core results are compared after, never used to fix the model.
- Never derive an expected value by running the Core and pasting it. The provenance suite scans suite literals for the `derived:` tag and fails a literal without one.
- Do not read emulator code while writing Core code (clean-room discipline; licenses GPL, GPL-2+, GPL-3+ are incompatible with an undecided project license). One author may write the literal table, and a second pass (specialist reviewer, a fresh context) re-derives three random rows from the cited sources without seeing the table.
- The Holly half has no second independent family (all lineage shares Comstedt). That limit is recorded as a claim limit (section 2.C), not engineered away.

## 2. Checkable from sources vs hardware only (decision 2)

### 2.A Checkable from sources before code [OBS from NEXT5 unless marked]

| # | Fact | Grade |
|---|---|---|
| 1 | ISTNRM `A05F6900`, ISTEXT `6904`, ISTERR `6908`; mask words at `6910/6920/6930` +0/4/8 | community (K, L, N, M, X) |
| 2 | ISTNRM bit 3 = vblank-in, bit 4 = vblank-out; bit 5 = HBlank event (stop) | community-2+ (K, F, M, W, X) |
| 3 | SPG_VBLANK_INT `[9:0]` = in-line, `[25:16]` = out-line; SPG_LOAD `[9:0]` hcount, `[25:16]` vcount | community-2+ (C, N, K, F, M, W, X) |
| 4 | Selective write-1-to-clear on ISTNRM; write 0 keeps; ISTEXT ignores writes | community (L comment, N, K, M, F, W, X); ISTEXT is emulator-only |
| 5 | Latch while masked; level asserted while any `IST & IML` word is nonzero | community (N implies, M, F, X) |
| 6 | IML2/4/6 -> pins D/B/9 -> level 2/4/6 -> INTEVT `3A0`/`360`/`320`; highest active level wins | vendor (R 19.2.2, Table 19.3, 19.5) plus community wiring |
| 7 | Acceptance: level > SR.IMASK, BL=0, between instructions; IMASK unchanged; SPC/SSR/SGR saved; MD/RB/BL set; VBR+0x600 | vendor (R 19.4.1) |
| 8 | Re-entry if source not cleared before BL drops; IPRA irrelevant for IRL | vendor (R) |
| 9 | One in and one out event per frame; in-line to out-line distance `(vcount+1) - in + out` (progressive, any wrap) | derived from 3 [INF] |
| 10 | Within-frame order: with out < in, vblank-out precedes vblank-in; `in-out` lines apart | derived from 3 [INF] |

[OBS NEXT5] Not checkable from sources, only by hardware or a vendor bit table: pixel clock and Hz; SH-4 to video ratio; whether wrap is count or count+1; where inside a line the event fires; interrupt latency and clear/mask races (e.g. ack-then-immediate-reacquire windows); SPG_STATUS bits 10-13 polarity; register reset values (VBLANK_INT conflict); interlace line numbering; reserved-bit and external-source behaviour; behaviour of writes with bits 31:30; whether bits 3 and 4 can both be pending coalesced; effect of reprogramming SPG mid-frame. [UNK] whether an event occurring while the same bit is still pending coalesces (all emulators say yes, set-bit semantics; hardware unseen).

### 2.B Declared synthetic choices (must be loud)

[INF] Instructions per scanline (a constant, suggested as a power of two such as 64 so the model is exact and splits are testable), wrap length (use count+1, declared; or make it a profile constant), reset phase (line 0 at retired 0 after reset), event position within line (start of line). Tokens added to `unsupported`/`declared` strings in the style of `TMU0-time-synthetic`: `SPG-time-synthetic`, `SPG-wrap-declared`, `Holly-ext-err`, `HBlank`, `interlace-PAL`, `SPG-status-bits-10-31`, `SPG-retime-mid-frame`.

### 2.C Claim wording

[INF] Allowed: "Holly ISTNRM bits 3/4, the level-2/4/6 mask words and SPG_VBLANK_INT/SPG_LOAD behave as documented by [C, N, L, K] and as implemented by [named emulators, revisions], and the SH-4 acceptance sequence follows the Renesas manual Rev. 7.02; line time is a declared synthetic constant." Required qualifier in docs: "Agreement with community-grade sources that share a reverse-engineering lineage; no hardware measurement, no vendor bit table." Forbidden: "hardware accurate", "cycle accurate", "verified against Dreamcast", any retail-timing or 59.94 Hz claim, any statement that hides the count+1 choice. Add the same exclusions as the v0.4 section ("No interrupt response latency...").

## 3. Mutation lane (decision 3)

[INF] A `holly_mutation_lane` suite (portable, needs only a C compiler) built on `tests/mutation_lane.py` exactly like `timer_mutation_lane`: exact-once text anchors on a scratch Core copy; killed only by exit 1 and the first stderr line `FAIL group=<g> case=<id>`; a baseline control, the anchor-zero and anchor-twice self-controls, and `EXPECTED_MUTANTS` pinned so deleting a row fails. Group names are proposals. Each mutant must be killed by the named group, not by any group.

| Mutant id | Edit (conceptual) | Must be killed by group |
|---|---|---|
| `vblank-in-out-bits-swapped` | raise bit 4 at the in-line and bit 3 at the out-line | `bits` (literal: in-line raises bit 3 only) |
| `vblank-fields-swapped` | read `[9:0]` as out-line and `[25:16]` as in-line | `schedule` (guest programs asymmetric values, e.g. in=260, out=21) |
| `symmetric-trap` | a case with in==out must expect both bits on one line | `schedule`; guards against tests that only use asymmetric values |
| `iml-level-wrong` (IML4 maps to level 6, or 2 maps to 4) | wrong level for a mask word | `levels` (three guests, one per word, expect INTEVT and the accept matrix) |
| `intevt-wrong` (`320`/`360`/`3A0` rotated) | wrong INTEVT | `levels` |
| `highest-level-loses` | lowest active mask word wins | `priority` (two pending, both levels unmasked) |
| `imask-compare-ge` | `level >= IMASK` | `accept-matrix` (level == IMASK must not enter) |
| `auto-clear-on-accept` | clear ISTNRM bit on entry | `ack` (handler reads ISTNRM and must still see the bit; second entry if not cleared) |
| `no-latch-while-masked` | event dropped when mask word is 0 | `latch` (event, enable later, entry after enable) |
| `write-zero-clears` | write 0 clears bit | `ack` (write mask without the bit, bit stays) |
| `write-clears-all` | any write clears all | `ack` (write-1 on bit 3 must keep bit 4) |
| `write-one-sets` / `write-one-noop` | write-1 sets or does nothing | `ack` |
| `istext-writable` | write-1 clears ISTEXT | `negatives` (ISTEXT write ignored) |
| `imask-changed-on-accept` | set IMASK to the level on entry | `entry-state` (SR in handler equals SR at entry with MD/RB/BL set; v0.4 already has this form) |
| `wrap-off-by-one` | wrap at vcount not vcount+1 | `schedule` and the model cross-check (event index diff of one line per frame) |
| `wrap-reset-phase` | line counter not reset on db_reset | `reset` |
| `spc-delay-slot-wrong` | entry in a delay slot without slot rule | `slot` (reuse v0.4 guest shape) |
| `level-held-by-bl-lost` | request dropped when BL set | `accept-matrix` |
| `reenter-suppressed` | no re-entry when bit still set | `ack` (handler returns without clearing: second entry expected) |
| `ack-race-no-readback` | n/a: not modelled | not a mutant; documented simplification |
| `event-at-start-only-once` | only first frame raises events | `schedule` (at least 3 frames) |
| `setup-write-lost` | SPG_VBLANK_INT write while stopped ignored | `register` (read-back, widths) |
| `rtc-or-summary-bit` | bits 30/31 summary set | `negatives` (summary bits are `ext`/`err` territory: expected stop or 0 per ruling) |

Notes [INF]: the in/out swaps and field swaps are the Holly analogue of float's double-rounding mutant: a symmetric test would miss them, so the lane's asymmetric values (in=260, out=21, plus a second pair such as in=300, out=40) are mandatory and checked by a provenance test that rejects equal in/out in all but one named control. Mutants 1 and 2 are cheap to confuse with each other: both must be killed by different groups, so one literal is bit-level and one is schedule-level.

## 4. Negative controls and stops (decision 4)

[INF] Each is a tested stop (`UNSUPPORTED_OPCODE`-style, state unchanged, register address as `fault_address`, store word as `opcode`, retired unchanged), with a literal for the stop token and a controlled alteration that must fail the control.
- **HBlank:** write of SPG_HBLANK_INT (`0C8`) with any value, and a mask word enabling bit 5 (NRM mask bit 5). [OBS] bit 5 naming conflict (K "HBLANK_BEGIN", L "VSync"); stop on write, not on read. Control: a version that silently accepts must fail `negatives`.
- **Interlace/PAL:** SPG_CONTROL write with `[4]=1` or `[7:6]` outside the VGA programming; SPG_LOAD with vcount 624 or 312 patterns [INF] only as a stop on SPG_CONTROL, not on LOAD values. Conflict on `[7:6]` encoding means do not decode it: whitelist the one exact word K writes (`100`h) and stop on everything else.
- **ISTEXT/ISTERR/summary:** reads of `6904/6908` return 0 (declared) or stop (rule: pick one; recommend stop on write, read 0); mask words `+4/+8` writes of nonzero stop; NRM bits 30/31 never set (negative control: a source of ISTEXT must not raise 31).
- **Status bits 10-31 of SPG_STATUS:** reads return bits 10-31 = 0 (declared) and a control proves the stop rule is consistent; bits 11-13 conflict among sources (M, F/W, X), so never test a value there beyond "zero".
- **Mid-frame retiming:** write to SPG_LOAD or SPG_VBLANK_INT while the SPG is running (after the first retire of a frame) stops. Exception: a write before the first scanline is programmed or while "stopped" (define a stopped state, e.g. before SPG_LOAD is first written). Control: a version that retimes silently must break `schedule` in the split sweep.
- **Other:** other ISTNRM bits written 1 (render done, list done, DMA) are stubs with no source: write-1-clear of an unsourced bit stops or is a no-op? [INF] recommend no-op with a pinned control, because KOS/Linux write full words to clear.
- **Bus-width and alignment:** 8/16-bit access to ISTNRM/mask/SPG registers: stop (follow v0.4 `LOAD_FAULT/STORE_FAULT` pattern), with a regression table file (like `timer.json`, the pre-Holly Core's 77-line baseline) so that existing refusals do not drift.
- **Diagnostic profile unchanged:** every access keeps its pre-Holly behaviour; table captured before the change and checked after (regression evidence, not an oracle).

## 5. Determinism, split, reset, isolation (decision 5)

[INF] Mirror v0.4 `suite_timer_*` groups:
- **Split sweep:** for each guest, run(a)+run(b) == run(a+b) for every split at the interesting indices (just before, at and after each scheduled event, at the first index after the handler enters, and at the deadline-minus-one of the next frame); compare retired, pc, GPRs, t, flags and the 128 KiB RAM digest. Specifically test a call budget that ends exactly at a due boundary (the entry waits to the next call).
- **Isolation:** two instances, one with SPG running and one idle; run interleaved with different budgets; digests equal to the single-instance runs; no static or file-scope state (a mutant `static`-izing the next-event deadline must be killed by `isolation`).
- **Reset:** program SPG, mask words, SR.IMASK, pending bits, then `db_reset`: all read back reset values; the first vblank-in after reset is at the same retired index as in a fresh instance (`wrap-reset-phase` mutant). Reset while an interrupt is pending must not enter afterwards.
- **Determinism:** same guest, same budget, ten runs, equal digests; plus a run with guest writes after a `db_run` returning `BUDGET` (host does nothing between calls).
- **Reset-vs-media:** media replacement and reset postconditions follow the existing API; no new API revision (recommend, [INF], same as v0.6: guests report through RAM).
- **Snapshot:** no snapshot field is added (as v0.4 timer); the claim is "no new field". If a field is added, a layout test is needed; avoid it.
- **Separation:** the SPG schedule clock is separate from the audio counter, the TMU tick and the call budget; a control shows TMU and SPG deadlines interleave deterministically at the same instruction boundary (fixed order, e.g. TMU before SPG, pinned and declared).

## 6. Cheap checks before long suites, and CI critical path (decision 6)

[INF] Order, all background by default (project rule):
1. **Pre-code (minutes):** run the Python model self-test, the literal-table provenance check (three-way agreement), the `unsupported` token ledger lint (no emptied token, new tokens present), and a scan that every anchor of the mutant table occurs exactly once in the current Core (only valid after the Core change; before it, the lane's zero-match control proves the mechanism).
2. **Compile-only gates:** `-std=c17 -Wall -Wextra -Wpedantic` of the new suite and probe; the portable Core bound check (the v0.6 line-count stop, `core_bound`) before running anything; SH-4 word crosscheck (`sh-elf-as` in the local tier) comparing assembled guest words to the C arrays.
3. **Fast portable:** `holly_state_probe` (stops, refusal table), `holly_provenance`, `holly_state` with a group filter, then the mutation lane.
4. **Long:** the split sweep (it multiplies cases; cap budget per case, as `CHILD_TIMEOUT` already caps children at 60 s) and the full tier last.

**CI [OBS]:** 64 suites; portable 62.6 s total and local 9.7 s on the measured host (docs, Check costs); slowest are `measurement_contract` 9.4 s, `float_mutation_lane` 6.7 s, `installed_consumer` 5.8 s, `serial_mutation_lane` 5.0 s. [INF] Adding about 4 portable suites (probe, provenance, state, mutation lane) and 1 local crosscheck is about 70 suites; budget: the new mutation lane has about 20 mutants each a compile and a run of the whole suite, so it will exceed `timer_mutation_lane` (ten mutants) and likely `float_mutation_lane`: run mutants concurrently (the timer lane imports `concurrent.futures` already), keep the Holly suite compile in one object where possible, and keep each mutant's suite run restricted to the killing group via the group argument (the lane already passes a group), never the whole suite. Avoid growing `required-suites.json` by one suite per concern; fold provenance and the model self-test into one portable suite. Bottleneck risk: the model-vs-Core diff over many frames is cheap (closed form); the split sweep is the long pole, so keep the matrix to boundary cases not every index. CI stays `workflow_dispatch` only; the two fast cells (GCC Release, Clang ASan+UBSan) will both run the new suites, so ASan/UBSan must stay clean (address arithmetic on mask words, shifts of 25..16 fields).

## 7. Third-party corpora as admitted comparisons (decision 7)

[OBS] read this session via WebFetch (README or file header) unless noted. Nothing admitted; each is "fetch-only, never committed, never redistributed" at best.

| Candidate | Rights found | Provenance of values | Fit |
|---|---|---|---|
| [fpgadc/dreamcast-tests](https://github.com/fpgadc/dreamcast-tests) | No LICENSE file seen in the root listing (page truncated, so not ruled out); no statement on code, framebuffers or fitted data. No licence for referenced KOS/dc-load/nulldc3 | README says framebuffers captured from one console and from a nulldc3 refsw build; early results used a local patch and an "uncommitted working tree"; some models were fitted to the data | **Not admitted.** No Holly interrupt, SPG or vblank content visible (README text); created 2026-11-17. Unlicensed means unadmitted. If it later gains a licence and SPG tests, treat as a hardware lead, one console only |
| [lxdream test/testdisp.c](https://github.com/lxdream/lxdream/blob/b3575f0af9f8251ab37d08c4206d97187c8a0fcd/test/testdisp.c) at `b3575f0a` | Header quoted: "Copyright (c) 2006 Nathan Keynes", GPL v2 or later. Redistributable but copyleft; the project licence is undecided | Author-written expectations, no recorded console run [UNK]; uses polling and TMU2 for timing; checks SYNCSTAT `0x202A`, `0x226C`, `0x1400` in PAL interlace | **Cite only, as a corroborating literal.** It does not reference ISTNRM (so cannot corroborate bits 3/4 directly, only the event-wait order and VPOSEVENT line values); interlace/PAL, out of slice. Do not copy code or compare tables into the repo. Facts (a register value and a line number) stay citable as an observation of what the author expected. Not an oracle for the progressive slice |
| KallistiOS `examples/dreamcast` at `9cb0ce9e` | [OBS] page did not state a licence (only that `LICENSE.KOS` exists at repo level per NEXT5); BSD-style | n/a | **No example exercises vblank, ASIC or IRQ** (directories listed: video, pvr only). The `asic.c`/`vblank.c` kernel sources are K already cited. Not a test corpus; usable only as a corpus for the guest author's recollection of how a handler acks |
| Emulator guest tests/traces (M, F, W) | [UNK] not read; none was seen that exercises interrupts | | Do not assume existence |

[INF] Conclusion: no existing corpus can serve as an admitted comparison for this slice. The oracle stays own literals plus the Python model, with emulator source as cited corroboration. A homebrew measurement on a retail console (owner-gated, NEXT5 item 4) is the only route to a stronger grade.

## 8. Footguns and lessons from other emulators [INF unless marked]

- [OBS NEXT5] Bit 5 is "vsync" in K's comment and "HBLANK_BEGIN" in its enum; a test written from names alone would encode the wrong event. Use bit positions and the register table, never names.
- [OBS NEXT5] K's `ASIC_IRQ9` enum maps to `6910` against its own comment: derive levels from the wiring table, not from enum names.
- [OBS NEXT5] VBLANK_INT and VBLANK reset values are swapped between sources (`00150104` vs `01500104`): never rely on reset values, guests program them (as the slice states).
- Emulator common failures (general knowledge; [UNK] for specific tickets): (a) vblank-in/out confusion where games poll bit 3 versus bit 4 and a swapped emulator "works" for some games and hangs others; (b) acknowledging by writing the whole status word back (write-1-clear) so a handler that writes `0xFFFFFFFF` clears events it did not handle: model write-1 selectivity and test with unrelated pending bits; (c) scheduling events from a free-running host timer so a split run diverges: the v0.4 design avoids it; (d) re-entering the handler forever when the source is cleared late, or never when the mask changes: test both; (e) interlace line-number math in progressive code paths; (f) recalculating the event deadline on every register write (retime on write of unrelated registers jumps the phase): add a control that unrelated writes do not move the next event.
- Idempotence trap: `db_run` split at the exact event index must neither lose nor duplicate the event (the "call budget ends at a due boundary" case).
- Handler convention: a guest handler that clears the source and does not read back before RTE re-enters on hardware (R 19.4.1 advises read-back); the Core, which has no latency, will not re-enter. Document this as a known divergence, not a pass.
- Lineage trap: five sources agreeing is not five measurements (Comstedt lineage). The ledger records grade, not count.
- Constants trap: a model with the same integer wrap as the Core is circular if the wrap is also the declared choice: the model's wrap literal must be read from the literal table (declared, graded), with a control that changing the table and not the Core fails.

## 9. Adversarial pass

- **"The slice only checks the Core's own choices."** True for line time, wrap, phase; mitigated by loud declared tokens and by not claiming retail timing. The sourced content (bit positions, field layout, clear semantics, IRL wiring, INTEVT) is checkable and mutated.
- **Both bits swapped together with a swapped literal:** the mutant list kills swapped Core, not a wrongly sourced literal; independence between C and K/N plus emulators is the only defence. Mitigation: grade `community-2+` for bit 3/4 (seven sources) and require every in/out literal to cite two keys from different lineages (one of C/N/L/K plus one of M/F/W/X).
- **Test mirrors Core:** if the guest uses the same constants (`0x6900`) that the Core uses, a wrong shared constant passes. Mitigation: the suite does not include `db_internal.h` register constants; guests are hand-assembled words with their addresses typed in the suite from the literal table.
- **Mutation lane theatre:** a mutant killed by every test proves nothing; the lane pins the killing group and `case`, as v0.4 did.
- **Model drift:** the model only helps if it can disagree. Pin one planted wrong model value (control) that makes the cross-check fail.
- **Scope creep:** stub bits (render done, DMA) and ISTEXT tempt "just in case" support; keep them as stops with sourced refusals, and name the next actor (owner ruling) for adding any.
- **Rights:** the earlier notes cite Sega developer documents (NEXT5 section 6, owner ruling pending); no literal in section 2.A depends on them. Keep it so; the provenance suite should reject a literal whose source key is not in {R, C, N, L, K, M, F, W, X} or a declared choice.
- **Stop rule:** if the literal table cannot reach two lineages for bit 3 or bit 4, or an unresolved source conflict remains for any row in the slice, stop and ask the owner (hardware measurement or vendor document ruling) instead of passing on one lineage.

## 10. Proposed suite list (portable unless marked)

`holly_model` (Python model self-test and predicted event table), `holly_provenance` (literal three-way agreement, source-key lint, regression table for the diagnostic and scene refusals), `holly_state_probe`, `holly_state` (groups: bits, levels, priority, latch, ack, accept-matrix, entry-state, slot, schedule, reset, isolation, split, negatives), `holly_mutation_lane`, and local `holly_encoding_crosscheck`. Net +6 (64 to 70; portable 53, local 18) but fold `holly_model` into `holly_provenance` if the suite-count budget matters (net +5). Ordering for fail-fast: model, provenance, probe, state, mutation lane.
