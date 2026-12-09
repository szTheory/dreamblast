# V0.7 Holly interrupts and SPG progressive vblank: smallest correct design

**Checked:** 2026-12-05. Upstream scoping only: no `src/` or test edits, no code copied from any source (project licence undecided).
Builds on [NEXT5-HOLLY-SOURCES](NEXT5-HOLLY-SOURCES.md) (GO-WITH-LIMITS, progressive-only slice), [NEXT4-CPU-DEVICE](NEXT4-CPU-DEVICE.md), [ROLLING-ROADMAP-REFRESH](ROLLING-ROADMAP-REFRESH.md).
Labels: [OBS] read this session; [INF] inference; [UNK] unknown. "Prior" = ledger claim carried forward, not re-read.

## Re-verified this session [OBS]

- SH7750 Rev.7.02 (downloaded copy of the PDF, text-extracted): Table 19.3 pin code 9 = level 6, B = 4, D = 2, F = none; Table 19.5 INTEVT 0x320 / 0x360 / 0x3A0 for codes 9 / B / D, and IRL rows are listed above every peripheral row in "default priority" (IRL, level mode, has no IPR field); 19.2.4: equal levels resolve by Table 19.5 order; 19.4.1: level > IMASK, accept at an instruction break, IMASK unchanged, VBR+0x600; Table 19.3 note: an IRL level "must not be lowered unless accepted" and a 3-bus-cycle noise filter; 19.2.3: INTEVT may read 0 in a handler when a source is cleared between request recognition and acceptance.
- Flycast `12a7f18b` `holly_intc.cpp`: IRL9/11/13 are pure functions of `IST & IML` (NRM, ERR, EXT), re-evaluated on mask writes; ISTNRM write is `&= ~data`. `spg.cpp`: line cycles = `SH4_MAIN_CLOCK * (hcount+1) / pixel_clock` (integer truncation), `vcount+1` lines, pixel clock 27 MHz halved unless FB_R_CTRL bit 23, events compare on line entry (`vblank_in == line`, `vblank_out == line`), next-event search from the current line, STATUS.scanline = current line, `clc_pvr_scanline += cycles + jitter` (host-time jitter term; we must have none).
- Local core (`src/db_cpu.c`, `src/dreamblast.c`, `src/db_internal.h`, header): TMU0 is lazy: `tmu_anchor/tmu_event/tmu_wake` (retired-instruction time), `tmu_wake = 0` while UNF&UNIE so the loop re-tests every instruction; the run loop tests `tmu_wake <= retired`, calls `tmu_fire`, then `tmu_request` (UNF&UNIE, IPRA level > IMASK, BL=0) with `pending_branch == 0`, sets `intevt = 0x400`, calls `enter_exception(..., VBR+0x600)` and `continue`s without budget or tick. Declared model: 1 retired = 1 Iclk at 200 MHz, Pck = Iclk/4, TMU0 /4 = 16 retired per tick; period TCOR+1. Unsupported TMU values return 0 and `db_run` stops `DB_STOP_UNSUPPORTED_OPCODE` with nothing mutated. Device registers resolve only as aligned 32-bit P2 addresses in the scene profile (`maple_register`, `aica_register`, `pvr_register` by exact address); any other address is an explicit load/store fault stop. Today's PVR window is four stored-only words (FB_R_CTRL `A05F8044` etc.). Current profile strings still list `Holly-INTC,VBlank`.
- Line count: `src/*.c,*.h` = 2,595 plus `include/dreamblast/dreamblast.h` 172 = 2,767 (this is the "Core" figure). [INF]

## (1) Master clock and time: recommendation

**Declare the 27 MHz : 200 MHz ratio as a rational, not a per-line instruction constant.**

| Option | Line time | Relation to TMU | Cost | Verdict |
|---|---|---|---|---|
| A. Synthetic line = N retired (e.g. 6356) | one arbitrary integer, third constant | breaks the single fiction by a few 1e-5 and invents a new knob | cheapest arithmetic | reject: N is unsourced and not derivable from H |
| B. **Pixel clock 27 MHz, 1 retired = 1 Iclk = 5 ns; event time = anchor + ceil(pixels * 200 / 27)** | derived: VGA line = 858 px = 6355.6 retired, frame (525 lines) = 3,336,667 retired | same single fiction as TMU: both say 1 retired = 5 ns. A guest comparing TMU0 /4 ticks per vblank sees about 208,542, near the nominal 208,333 [INF] | one 64-bit mul/div pair, no accumulated drift | **recommend** |
| C. Flycast style integer line cycles `200e6*(H+1)/27e6` truncated, plus accumulator | truncation drift (about 0.0065% here) | same | extra remainder state | reject: B is exact and simpler to state |

- Absolute time `n` (pixel clocks since anchor) maps to `floor((r-a)*27/200)`; an event at pixel `n_e` fires at `t_e = a + ceil(n_e*200/27)`. [INF] Because `t_e` is the ceiling, the STATUS line field changes at exactly the retired count at which the ISTNRM bit latches, and one instruction earlier neither has happened. This is a free, testable invariant and removes the status-versus-latch ordering bug class.
- Declare, in the profile `unsupported`/docs and as named constants: pixel clock 27 MHz (VGA doubled-clock rate, FB_R_CTRL bit 23 = 1), 200 MHz, **wrap length = count+1** for both lines per frame and pixels per line. Flycast/WashingtonDC/lxdream use count+1; MAME and Comstedt's wording read literally (no +1) [prior]; no hardware measurement exists [UNK]. count+1 changes frame length by 0.19% and the in-to-out wrap distance (26 lines vs 25) but not the out-to-in distance (499 lines, 21 to 520). Oracles may pin 21-to-520; any oracle pinning the wrap distance or frame period must cite the declared choice, not a source.
- Anchor = retired of the SPG_LOAD write + 1, the TMU precedent (`tmu_arm(now + 1)`). Before the first SPG_LOAD the SPG is unprogrammed: no events, STATUS reads 0 (declared; reset values conflict across sources, so do not model them [prior]).
- Pixel clock follows FB_R_CTRL bit 23 only as a refusal: SPG_LOAD written while bit 23 = 0, or bit 23 cleared while the SPG runs, stops `DB_STOP_UNSUPPORTED_OPCODE` (4 lines). This makes "progressive VGA only" enforced rather than documented. NTSC 240p later is one more divisor and a vcount range. Footgun [UNK]: if a real homebrew init writes FB_R_CTRL after SPG_LOAD, this ordering rule stops it; check KOS `vid_set_mode` write order at planning and relax to "sampled at first status/event" only if it bites.
- Real-time assertion not made: cycle accuracy, 59.94 Hz and CPI remain unsupported strings.

## (2) Register windows and explicit stops

Scene profile only (where TMU0 lives; the program profile lists `timers`/`interrupts` unsupported [OBS from profile string]). Only aligned 32-bit P2 accesses, same plumbing as Maple/AICA/PVR: one new `holly_register()` index map beside `maple_register`, one new memory kind or a widened PVR kind. Add the logic in a new unit `src/db_holly.c` (like `db_fpu.c`), keeping `db_cpu.c` stable. [INF]

| Address | Name | Read | Write | Else |
|---|---|---|---|---|
| A05F6900 | ISTNRM | latched bits 3, 4 only (bits 30/31 read 0: no ISTEXT/ISTERR source exists) | write 1 clears, write 0 keeps; any value accepted (clearing a never-set bit is a no-op) | |
| A05F6904 / 6908 | ISTEXT / ISTERR | 0 | accepted, ignored (KOS-style ack-all writes must not stop) | |
| A05F6910 / 6920 / 6930 | IML2 / IML4 / IML6 NRM | stored value | **bits outside {3,4} nonzero: stop UNSUPPORTED_OPCODE**, nothing mutated. A hang waiting on an unmodelled source is worse than a stop | |
| A05F6914,18 / 6924,28 / 6934,38 | IML EXT / ERR | 0 | zero accepted; nonzero stops | |
| A05F80CC | SPG_VBLANK_INT | stored | `[9:0]` in-line, `[25:16]` out-line; either field > vcount (when programmed) or stray bits stop | |
| A05F80D8 | SPG_LOAD | stored | `[9:0]` hcount, `[25:16]` vcount; first write starts the SPG; identical rewrite is a no-op, **different value while running stops**; hcount < 1 stops [INF]; FB_R_CTRL bit 23 = 0 stops | |
| A05F80D0 | SPG_CONTROL | stored | bit 4 (interlace) = 1 stops; other bits stored raw, no timing effect (sources conflict on `[8]`, `[7:6]`) | |
| A05F810C | SPG_STATUS | `[9:0]` line; bit 10 field = 0; bits 11-31 = 0 (declared, sources conflict) | read-only: write stops | |
| anything else in A05F6800-A05F6FFF and A05F8000-A05F8FFF | | existing load fault | existing store fault | HBLANK_INT/HBLANK/VBLANK (80C8/D4/DC) refused, not stored: a refusal is honest; silent storage would look supported [INF] |

Not mirrored at P0/P1/P3 aliases or narrower widths (existing rule). Hazard [INF]: guests polling STATUS bits 11-13 (vsync/blank, where KOS-era loops look) read 0 and spin to budget; document in `unsupported` as `SPG-STATUS-bits-10-31`.

## (3) Delivery: composition with IMASK/BL and TMU0

Model IRL as a **pure function, no stored IRL state**: `level = 6 if IST&IML6 else 4 if IST&IML4 else 2 if IST&IML2 else 0` (bits 3/4 of NRM only). INTEVT by level: 6 to 0x320, 4 to 0x360, 2 to 0x3A0 [OBS Table 19.5]. This removes the "latched IRL pin disagrees with IST" bug class (Flycast recomputes on every mask/status write for the same reason). [INF]

- **Selection:** replace `tmu_request` by one `intc_select(machine, &intevt)` returning the best level: TMU0 candidate = IPRA[15:12] if UNF&UNIE, IRL candidate as above; highest level wins; **tie goes to IRL** (Table 19.5 lists IRL above TMU0 in default priority [OBS]). Acceptance stays where it is: `pending_branch == 0 && level > SR.IMASK && !BL`, then `intevt = winner`, `enter_exception(.., VBR+0x600)`, `continue` (no budget, no tick). Level 0 never accepts (strict `>`).
- **Level, not edge:** after entry the source is still asserted. Handler must write ISTNRM (1-clear), then LDC SR/RTE. If it does not, RTE restores BL=0 and the same IRL re-enters immediately; that is correct hardware behaviour [OBS 19.4.1 note 2] and a required negative control (bounded by budget). IMASK is unchanged by entry, so a level-6 handler that clears BL without raising IMASK can be re-entered by any level above IMASK, including the same one if not cleared. Guests that want no nesting raise IMASK; model nothing extra.
- **Masked-but-asserted:** while `IST & IML != 0` the wake time must stay 0 (the existing TMU idiom), so a pending request is re-tested each instruction and delivers on the first instruction after BL clears or IMASK drops. Alternative (re-test only at SR/IML/IST writes and RTE) is faster but adds hooks in `set_sr` for no verification gain. [INF]
- **Delayed branch:** same rule as TMU: defer while `pending_branch != 0`; the deferral is already tested for TMU, reuse the fixtures with an IRL source.
- **Clear race, declared:** events due at retired <= r latch at the loop top before the instruction that executes at r; a store executed by that instruction acts on the already-latched state. So an event is never lost to a same-instruction clear, and a clear never un-happens a later event. Multiple events due in one top-of-loop catch-up use a `while`, not an `if`. Hardware's "INTEVT = 0 spurious entry" (19.2.3) and the 3-cycle noise filter are not modelled; list as `interrupt-latency` (already in the string) and `spurious-INTEVT-0`.
- **Latch, not counter:** an event arriving while its bit is set is absorbed; a guest slower than a frame sees one interrupt. Required control.
- **Unmask after latch:** latch while masked, then write IML: delivery follows on the next instruction. Required control. Mask write after latch but before accept: no delivery, bit stays latched.

## (4) Line growth and bound

| Part | Estimated added lines [INF, not measured] |
|---|---|
| State fields + reset in `db_machine`/`initialize` | 20 |
| Register index maps, `resolve_memory`/`read_bus`/`write_bus` arms, value validation | 70 |
| SPG: rational time, line from time, next-event search, fire, wake refresh | 70 |
| ISTNRM/IML logic, `intc_select`, run-loop integration, `tmu_request` removal | 40 |
| Profile strings, header comment edits | 10 |
| **Total** | **~210 (range 180-300)** |

Recommended bound: **target <= 250, stop rule at +350** (Core <= ~3,120), the same style as the v0.4 1,200-line stop rule scaled to this slice (v0.4 TMU plus exception entry was the larger part). Tests and fixtures are not counted. Crossing 350 means a source decision (HBlank, interlace, EXT/ERR) leaked in; stop and re-scope instead of continuing.

## (5) API impact: revision 6 can stay

- **No new stop value needed:** reuse `DB_STOP_UNSUPPORTED_OPCODE` as TMU already does for unsupported register values; the name is a misnomer but changing it is churn. Honest alternative if the owner dislikes it: add `DB_STOP_UNSUPPORTED_VALUE` and bump to 7. Not required for correctness. [INF]
- **No video-timing getter:** a getter that returns line or "vblank count" would invite hosts to pace on a declared synthetic clock, against the host-owns-wall-clock rule. Guest-observable state (STATUS line, ISTNRM latch, serial/mailbox writes by the handler) is enough for oracles. `db_inspect` is unchanged.
- **Doc edits only (no ABI change):** the comment on `db_copy_framebuffer` says "not a timed frame, VBlank or display clock"; keep it true by adding that the framebuffer is still not synchronized to the declared SPG; the `db_run` comment gains one line that device time (TMU, SPG) is declared synthetic in retired instructions; profile `unsupported` drops `Holly-INTC,VBlank` and gains `Holly-sources-other-than-vblank,interlace-PAL-NTSC240p,HBlank,SPG-STATUS-bits-10-31,SPG-reset-values,spurious-INTEVT-0`. Whether a profile-string change deserves a revision bump is an owner/convention call; recommend no, since no type, constant or function changes. [INF]
- Reset/load: all Holly state clears with `initialize`; `db_reset` restores the "unprogrammed" SPG. No snapshot support exists, so nothing to serialize.

## Pros / cons of the recommendation

| Pros | Cons |
|---|---|
| One time fiction shared with TMU; one constant ratio; exact, drift-free | 27 MHz, 200 MHz, count+1, and "CPI = 1" are all declared, none hardware-proven |
| IRL stateless: no latch/pin divergence; level re-entry falls out | Per-instruction re-test while a masked source is asserted (cost negligible for a diagnostic interpreter) |
| Refusals everywhere outside {bits 3,4}, masks, LOAD, VBLANK_INT, CONTROL, STATUS | Real guests (KOS init) stop early: acceptable, they need much more than this slice anyway |
| No API revision | Reuses a misleading stop name |

## Anti-patterns and footguns

- Deriving levels from KOS enum names (`ASIC_IRQ9` computes the wrong word per the ledger): use the manual's pin table and the register addresses, not enum order. [prior]
- Vblank-in/out swap: bit 3 is vblank-in at `[9:0]`, bit 4 is vblank-out at `[25:16]` (K, F, M, W, X agree; C names them Bottom/Top; KOS calls bits "scanline 1/2" and bit 5 "HBLANK_BEGIN" or "vsync"). Mutation controls: swap fields, swap bits, expect fixture failure. [prior]
- Treating bit 5 as vsync; enabling bit 5 or 2 in a mask must stop, not silently hang.
- Auto-clearing ISTNRM on accept (hardware does not; handler must clear). Auto-clearing is the classic "works in the emulator, double-fires on hardware" fault.
- Using host time or jitter for the line (Flycast adds CPU-time jitter): forbidden here, the whole point is determinism.
- Float or double for the 200/27 ratio: use `uint64_t` rational only.
- Mid-run SPG_LOAD rewrite silently re-anchoring (loses events, changes frame phase): stop instead.
- Evaluating the IST latch lazily at read time without the loop-top catch-up: STATUS would show line L while ISTNRM lacks the event. The ceiling-time rule plus a catch-up before every instruction avoids it.
- Writing INTEVT at event time instead of accept time: INTEVT is set only on acceptance (and by guest write), as for TMU0.
- Letting the fixture's expected values come from Flycast/MAME output: oracle values from the manual tables and the declared constants only; emulators corroborate sources, not outputs.

## Lessons from other emulators [OBS Flycast; prior others]

Flycast has integer-truncated line cycles plus jitter and a reset-value disagreement with MAME; MAME and Flycast differ on STATUS vsync polarity and VBLANK_INT reset; WashingtonDC omits ERR in IRL; lxdream compares at 2n or 2n+1 under interlace. All the conflicts are in places this slice excludes (reset values, interlace, STATUS bits 11-13), which is why the refusals above matter more than any extra feature.

## Adversarial pass on my own recommendation

1. **"27/200 looks precise but is invented."** True; it is as invented as TMU's K=1. It is sourced where it can be (27 MHz from F/W, 200 MHz from the Sega outline [prior]) and declared where not. The cheaper option A is equally invented and loses the derivation. Mitigation: pin both constants and the +1 in a test so a change is visible.
2. **"Refusing HBLANK_INT/HBLANK/VBLANK writes makes the slice useless for any real init."** Intended: the slice is for our fixtures. Risk is a planner later adding stores "to make things run" without semantics. Mitigation: any such write needs an inert-store vs stop decision recorded.
3. **"Tie goes to IRL rests on a table order, not an observed collision."** [INF] from Table 19.5 [OBS]; collisions between level-equal IRL and TMU0 need IPRA = 6/4/2 deliberately. Cheap to test, still only manual-derived.
4. **"Re-test every instruction while masked."** Fine for correctness; if a long BL=1 stretch ever matters for speed, move re-tests to SR/IML/IST writes. Not worth it now.
5. **"One instruction = 5 ns makes a polling guest finish a vblank wait in 3.3M instructions, but `DB_MAX_BUDGET` is 1M."** Callers need 4 calls per frame; correct but note for fixture authors. No change to the budget cap.
6. **"Event on line entry at pixel 0 vs real hardware position within the line."** Unknown [UNK]; no guest-observable ordering depends on it except relative to STATUS and TMU, which the ceiling rule fixes. State explicitly that sub-line position is unmodelled.
7. **"DB_STOP_UNSUPPORTED_OPCODE for a register value is a naming lie hosts will misreport."** Real, minor, already true for TMU; a rename belongs to an API 7 decision, not this slice.
8. **Oracle weakness:** the Holly half rests on one lineage of community docs plus emulators; the SH-4 half is vendor-cited. Do not let passing fixtures upgrade any claim to "hardware accurate". Recommend measured console data (optional homebrew run, owner decision) only if timing claims are ever escalated.

## Verification handles for planning (not an implementation plan)

Hand-assembled guests; expected values from the declared constants: bit 3 latches when STATUS line first reads 520, bit 4 when it wraps to 21, status/latch same-retired invariant, IRL level/INTEVT per level, IMASK equal vs one-below, BL deferral, delay-slot deferral, not-cleared re-entry, latch-while-masked, unmask-after-latch, TMU0+IRL simultaneous (tie, higher level either way), budget splitting identical, mutation controls (swapped bits/fields, wrong level, auto-clear on accept, +0 wrap), refusal cases (bit 2/5 mask, interlace, LOAD rewrite, bit 23 clear, STATUS write, HBLANK_INT address).
