# N1 source ledger: Holly interrupts and SPG vblank

**Checked:** 2026-12-01. **Verdict: GO-WITH-LIMITS** (progressive vblank slice, community-grade oracle; details at the end).
Labels: [OBS] fetched and read this session; [INF] inference; [UNK] unknown. Cite-only: no code or document copied into the repo. No emulator or console was run.
Bounded reads of the relevant files and sections, not full audits. Extends [NEXT4-CPU-DEVICE](NEXT4-CPU-DEVICE.md); answers item N1 of [the refresh](ROLLING-ROADMAP-REFRESH.md).

## Sources fetched and read [OBS]

| Key | Source (pinned revision where possible) and author | Kind | Licence / rights |
|---|---|---|---|
| R | [SH7750 hardware manual Rev.7.02](https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware?r=1055161), Renesas; PDF SHA-256 `eaca2e6b83cad904c2518a693e11633664841520d03b6f3ddc6de778368e95bc` | Vendor, public | Renesas copyright, cite only |
| C | Marcus Comstedt, [PowerVR](https://mc.pp.se/dc/pvr.html) (modified 2001-04-25; credits bITmASTER, maiwe), [Maple bus](https://mc.pp.se/dc/maplebus.html), [VMS flash](https://mc.pp.se/dc/vms/flashmem.html) | Community reverse engineering | No licence seen; cite only |
| N | NetBSD `6eadf263`: [`sysasic.c`](https://github.com/NetBSD/src/blob/6eadf263fc2f77e2f07532984b05e8061109d751/sys/arch/dreamcast/dreamcast/sysasic.c), [`pvr.c`](https://github.com/NetBSD/src/blob/6eadf263fc2f77e2f07532984b05e8061109d751/sys/arch/dreamcast/dev/pvr.c) (copyright Comstedt, Thorpe) | OS driver | BSD (file headers) |
| L | Linux `19cc08c1`: [`irq.c`](https://github.com/torvalds/linux/blob/19cc08c1a6a650f8e54c0461ff198be6448f425d/arch/sh/boards/mach-dreamcast/irq.c), [`sysasic.h`](https://github.com/torvalds/linux/blob/19cc08c1a6a650f8e54c0461ff198be6448f425d/arch/sh/include/mach-dreamcast/mach/sysasic.h), [`pvr2fb.c`](https://github.com/torvalds/linux/blob/19cc08c1a6a650f8e54c0461ff198be6448f425d/drivers/video/fbdev/pvr2fb.c) (M. R. Brown, P. Mundt) | OS driver | GPL-2.0 |
| K | KallistiOS `9cb0ce9e`: [`asic.h`](https://github.com/KallistiOS/KallistiOS/blob/9cb0ce9eb1da814d55d7a069c77188daee61be72/kernel/arch/dreamcast/include/dc/asic.h), [`asic.c`](https://github.com/KallistiOS/KallistiOS/blob/9cb0ce9eb1da814d55d7a069c77188daee61be72/kernel/arch/dreamcast/hardware/asic.c), [`video.c`](https://github.com/KallistiOS/KallistiOS/blob/9cb0ce9eb1da814d55d7a069c77188daee61be72/kernel/arch/dreamcast/hardware/video.c), `vblank.c`, `pvr_regs.h`, `maple.h`, `vmu.c` | Homebrew SDK | [KOS licence](https://github.com/KallistiOS/KallistiOS/blob/9cb0ce9eb1da814d55d7a069c77188daee61be72/doc/license/LICENSE.KOS), BSD-style |
| M | MAME `7fda042a`: [`dc.cpp`](https://github.com/mamedev/mame/blob/7fda042a7c8424fcbce57d070d0c844e65e0635e/src/mame/sega/dc.cpp), `dc.h`, [`powervr2.cpp`](https://github.com/mamedev/mame/blob/7fda042a7c8424fcbce57d070d0c844e65e0635e/src/mame/sega/powervr2.cpp), `dccons.cpp` | Emulator | `dc.*`, `dccons.cpp` LGPL-2.1+; `powervr2.*` BSD-3 |
| F | Flycast `12a7f18b`: [`holly_intc.cpp`](https://github.com/flyinghead/flycast/blob/12a7f18b81c0c7dc2e52c29b6615c7fe0d496ee5/core/hw/holly/holly_intc.cpp), `.h`, [`spg.cpp`](https://github.com/flyinghead/flycast/blob/12a7f18b81c0c7dc2e52c29b6615c7fe0d496ee5/core/hw/pvr/spg.cpp), `pvr_regs.h/.cpp` | Emulator | GPL-2.0 (repository) |
| X | lxdream `b3575f0a` (N. Keynes): [`asic.c`](https://github.com/lxdream/lxdream/blob/b3575f0af9f8251ab37d08c4206d97187c8a0fcd/src/asic.c), `asic.h`, `pvr2/pvr2.c`, `clock.h`, [`test/testdisp.c`](https://github.com/lxdream/lxdream/blob/b3575f0af9f8251ab37d08c4206d97187c8a0fcd/test/testdisp.c) | Emulator and guest tests | GPL-2.0+ |
| W | WashingtonDC `3ec558be` (snickerbockers): [`spg.c`](https://github.com/washingtondc-emu/washingtondc/blob/3ec558bef53215c4bf346fff4b564b7f75e0618e/src/libwashdc/hw/pvr2/spg.c), `holly_intc.c/.h` | Emulator | GPL-3.0+ |

**Independence [INF]:** C, N, K's interrupt comment (which credits "the two Marcus's") and possibly L share one reverse-engineering lineage. M, F, W use Sega register names and may derive from the Sega architecture manual or each other. X uses its own names. So "agree" below means cross-source agreement, not hardware proof. Best pairs: one of C/N/L/K plus one emulator.

Anchor statements, as published [OBS]:

- C, `A05F80CC` "Raster event position": `[25:16]` Top, `[9:0]` Bottom. `A05F80D0`: `[8]` VO, `[7:6]` BC, `[4]` I, `[1]` HP, `[0]` VP. `A05F80D8` "Full video size": `[25:16]` Vertical, `[9:0]` Horizontal; "V=624 H=863" for PAL, "V=524 H=857" for NTSC/VGA, V halved when non-interlaced.
- N: `RASEVTPOS_BOTTOM` shifts 0 and `RASEVTPOS_TOP` shifts 16 at `0xcc`; `SYNCSIZE_H` shifts 0 and `SYNCSIZE_V` shifts 16 at `0xd8`.
- K `asic.c` comment, status word `6900`: "bit 2 render complete, 3 scanline 1, 4 scanline 2, 5 vsync". L `sysasic.h`: event 5 is "VSync"; `irq.c`: the status bit "should be rewritten to the ESR to acknowledge".

**Listed only, not opened:** Segaretro-hosted Sega documents: [Dev.Box System Architecture](https://segaretro.org/images/7/78/DreamcastDevBoxSystemArchitecture.pdf), [Holly TA & CORE](https://www.segaretro.org/images/8/82/Holly_TA%26CORE_e.pdf), [Holly interrupt note](https://www.segaretro.org/images/6/62/Holly_int990310_e.pdf), [AICA manual](https://segaretro.org/images/d/de/AICA_E.pdf). They appear to be developer-only material; status [UNK]. Search summaries paraphrased fragments of some; none is used here. `dreamcast.wiki` search for `SPG_VBLANK_INT`: no result. `ludd.ltu.se/~jlo/dc`: 404. No fetched page showed a bot block; the earlier Segaretro block ([refresh](ROLLING-ROADMAP-REFRESH.md)) was not retried. Patents were not searched.

## 1. Holly registers (P2 addresses) [OBS]

| Fact | Agreement | Limit |
|---|---|---|
| ISTNRM `A05F6900`, ISTEXT `A05F6904`, ISTERR `A05F6908` | K, L, N, M, X | Closes NEXT4's inferred ISTEXT address |
| Mask words NRM/EXT/ERR at +0/4/8 from `6910` (IML2), `6920` (IML4), `6930` (IML6). `691x` drives IRL13, `692x` IRL11, `693x` IRL9 | K comment, L, N, M, F, W, X | Trap: current K enum `ASIC_IRQ9`=0 computes `6910`, against its own comment. Do not derive levels from K enum names |
| ISTNRM **bit 3** = vblank-in, event at line `SPG_VBLANK_INT[9:0]`; **bit 4** = vblank-out, line `[25:16]` | K (`VBLANK_BEGIN` 3, `END` 4; comment "scanline 1/2"), F, M, W, X (own names, same wiring) | Strong |
| ISTNRM **bit 5** = horizontal-position event | K "HBLANK_BEGIN" (comment "vsync"), L "VSync", F, M, W, X | [INF] Name conflict explained: `SPG_HBLANK_INT` reset `031D0000` selects once per frame at line 0, so older code called it vsync. Exclude from slice |
| Other NRM bits: 0-2 render done, 7-10 list done, 12 Maple DMA, 14 GD DMA. EXT bits 0 GD-ROM, 1 AICA, 2 modem/8-bit, 3 expansion | K, F, M (GD/Maple also L or N) | Not needed; bit 13's name differs (K "maple error", F "Maple vblank over") |
| ISTNRM bits 30/31 read as OR of ISTEXT/ISTERR | M, F, W, X | Emulators only |
| ISTNRM write 1 clears, write 0 keeps | L comment, N, K, M, F, W, X | Strong. ISTERR same per M, F, W, X |
| ISTEXT ignores writes; clears at the device source | M, F, W, X | Emulators only; L/K writes to it are consistent with no-op [INF] |
| Status latches while masked; level asserted while any `IST & IML` word is nonzero | N clears pending before enabling (implies latch); M, F, X; W omits ERR | Reserved mask bits [UNK]: W truncates, others store |

## 2. Delivery to the SH-4 [OBS unless marked]

- R 19.2.2 and Table 19.3: IRL3-0 encode the priority level; `1111` means none. Table 19.5: INTEVT = `200`+`20`h x pin code, and IRL rows have **no IPR field**. ICR bit 7 `IRLM`, initial 0 = level-encoded. N states the Dreamcast uses IRL mode with fixed priority.
- R 19.4.1: accepted between instructions when level > `SR.IMASK` (and BL=0); INTEVT set; SSR/SPC/SGR saved; MD/RB/BL set; jump to `VBR+600`. IMASK is **not** changed. Handler should clear the source, read it back and wait before dropping BL. Pin priority must not be lowered before acceptance; 3 bus-cycle noise filter.
- Combined with section 1: IML6 -> pins `9` -> level 6 -> INTEVT `320`; IML4 -> `B` -> 4 -> `360`; IML2 -> `D` -> 2 -> `3A0`. Highest active level wins (R encoding; M, W order). Matches NEXT4.

## 3. SPG registers (base `A05F8000`) [OBS]

| Offset, name | Bits | Agreement / conflict |
|---|---|---|
| `0C8` SPG_HBLANK_INT | `[9:0]` compare line, `[13:12]` mode, `[25:16]` horizontal position | F, M, W, X agree on layout; handling of some modes differs. Exclude |
| `0CC` SPG_VBLANK_INT | `[9:0]` vblank-in ("Bottom" raster event), `[25:16]` vblank-out ("Top") | **C, N, K, F, M, W, X agree.** C: raster passing these lines "will generate a raster event (which optionally causes an interrupt)" |
| `0D0` SPG_CONTROL | `[4]` interlace (all); `[8]`; `[7:6]` standard; `[1:0]` polarity | **Conflicts:** `[7:6]` C says 00 NTSC, 01 PAL; K, F, M use 01 NTSC, 10 PAL. `[8]` C "video output enable", F "sync direction". Polarity bit order C vs F swapped. L, N, K write `100`h as base |
| `0D4` / `0DC` SPG_HBLANK / VBLANK | two 10-bit fields `[9:0]`, `[25:16]` | Layout agrees. F/M/W name blank start/end; C/N/K name border stop/start |
| `0D8` SPG_LOAD | `[9:0]` hcount, `[25:16]` vcount | **C, N, L, K, F, M, W, X agree** |
| `10C` SPG_STATUS | `[9:0]` line; `[10]` field; `[11]`-`[13]` blank/sync | Line field: K reads it, F, M, W, X. **Bits 11-13 conflict** (M vsync polarity opposite to F/W; X defines 11 as display active) |
| `044` FB_R_CTRL | `[23]` doubled pixel clock (VGA) | C, N, L, K, F |

Reset values: F, M, W agree on LOAD `01060359`, HBLANK_INT `031D0000`, HBLANK `007E0345`. They **conflict** on VBLANK_INT (`00150104` F, W; `01500104` M) and VBLANK (`01500104` F, M; `00150104` W).

## 4. Mode values and timing

Register values K writes [OBS]; N and L agree on the LOAD totals. VBLANK_INT shown as out/in lines. Last two columns are [INF]: nominal 27 or 13.5 MHz and count+1, with F/W's treatment for interlace (disputed).

| Mode (cable) | vcount, hcount | CONTROL | FB bit 23 | out / in | per count | rate |
|---|---|---|---|---|---|---|
| VGA 640x480p (VGA) | 524, 857 | `100` | 1 | 21 / 520 | 31.78 us | 59.94 Hz frame |
| NTSC 480i (RGB, composite) | 524, 857 | `150` | 0 | 21 / 260 | 31.78 us | 59.94 Hz field |
| NTSC 240p (RGB, composite) | 262, 857 | `100` | 0 | 21 / 260 | 63.56 us | 59.83 Hz frame |
| PAL interlaced (RGB, composite) | 624, 863 | `190` | 0 | 21 / 260 (one 768x576 mode: 24) | 32.00 us | 50.00 Hz field |
| PAL 240p (RGB, composite) | 312, 863 | `100` | 0 | 21 / 260 | 64.00 us | 49.92 Hz frame |

Cable sense [OBS: K, N, L]: configure port at `FF80002C`, read `FF800030[9:8]`: 0 VGA, 2 RGB, 3 composite. K, N, L also write the output select at `A0702C00[9:8]` (composite 3; for RGB K and L write 2, N writes 0).

| Source | Pixel clock | Line length, lines | VGA frame rate [INF] |
|---|---|---|---|
| F; W | 27.000 MHz, 13.5 when not doubled | count+1 | 59.94 Hz |
| M | 26.944080 (VGA), 13.458568 (NTSC), 13.462800 (PAL), doubled if interlaced; selected by CONTROL `[7:6]` | count (no +1) | 60.00 Hz |
| X | 27.068 MHz | count+1 | 60.09 Hz |
| L | 37119 ps (26.94 MHz), 74239 ps TV | writes totals only | n/a |
| C | "doubles the pixel clock"; no frequency | calls the register "the total number of lines and 'pixels'" (literally no +1) | n/a |

- [INF] count+1 is better supported (F, W, X; 858x525 is standard video timing), but M and C's wording read the other way and no non-emulator source states +1. Exact clock and its ratio to the SH-4 clock are [UNK]. 27 MHz against 200 MHz is also non-integer per line (about 6355.6 SH-4 cycles for VGA), which the scheduler decision must handle.
- Interlace is **unresolved**: F halves line time, W doubles the clock (its author comments that vcount does not skip lines, no data given), M shifts compare lines left, X compares at 2n or 2n+1.
- X `testdisp.c` expects, in PAL interlace with VBLANK_INT `00150136`: bit 4 at status line `2A` (2x21), bit 3 at `26C` (2x310), bit 5 at line 0. It supports bit/field wiring and is built for dc-load, but no recorded console run was found [UNK]. Not a hardware observation.

## 5. Other blocks (brief)

| Block | Usable primary source? |
|---|---|
| PVR TA/ISP/TSP | **No public vendor spec found.** What exists: the Sega document (listed, not used), C's overview and display registers, K headers, emulators. New lead: [fpgadc/dreamcast-tests](https://github.com/fpgadc/dreamcast-tests) (created 2026-11-17; README read [OBS]) reports framebuffer comparisons against "one console"; no licence reported, self-described "ai slop", unverified. Still blocked for a pixel-exact oracle |
| AICA | Vendor-grade source is the Yamaha/Sega AICA manual, **not opened**; publication rights [UNK]. [Phase 6](PHASE6-AICA-DECISION.md) cites a copy. K and MAME code exist. Needs owner ruling |
| Maple memory card | **Community-level yes** [OBS: C, K]: commands 10 info, 11 block read, 12 block write (K adds 13 sync); location word partition/phase/block; 128-byte write phases, four per 512-byte block; C gives 256 blocks, 200 user, FAT 254, directory 253, root 255, error bits. Timing and unlisted behaviour [UNK] |

## 6. Rights hygiene to resolve

[OBS] Earlier notes cite Sega developer documents: [NEXT4-CPU-DEVICE](NEXT4-CPU-DEVICE.md) (1999 notes, hardware outline), [Phase 6 Maple](PHASE6-MAPLE-DECISION.md) and [scene input/audio](SCENE-INPUT-AUDIO.md) (Dev.Box architecture, Maple spec), Phase 6 AICA (manual). Whether any shipped literal rests only on them was not audited [UNK]. Nothing in sections 1-4 depends on them.

## Verdict: GO-WITH-LIMITS

**Swap trigger:** read strictly ("bit-level primary sources"), it is **not met** for Holly/SPG: no public vendor bit table was found. It is met only if reverse-engineered documentation plus OS/SDK drivers, corroborated by emulators, count. Recommendation: they are sufficient for the slice below, labelled community-grade; changing roadmap order stays an explicit selection decision.

**Slice:** progressive only (VGA 640x480 values); guest programs SPG_LOAD and SPG_VBLANK_INT (no reliance on reset values); ISTNRM bits 3 and 4; NRM masks for levels 2/4/6; SPG_STATUS `[9:0]`; a **declared synthetic** line time in retired instructions, as with v0.4 TMU. Stop explicitly on, or declare unsupported: HBlank, interlace/PAL, status bits 10-31, ISTEXT/ISTERR sources and summary bits, other events, Maple vblank trigger, rewriting timing mid-frame.

**Checkable from sources before code:** addresses; which line raises bit 3 and bit 4 and their order; latch while masked; selective write-1-clear; INTEVT `320`/`360`/`3A0`; IMASK threshold, BL deferral, IPRA irrelevance, unchanged IMASK, `VBR+600`; re-entry when not cleared; highest level wins; one in and one out event per frame; the 21-to-520 line distance, which does not depend on wrap length. Wrap length (count+1) and the 520-to-21 distance must be a declared choice, not a sourced literal. Include mutation controls (swapped bits or fields, wrong level, auto-clear on accept).

**Oracle limit:** the SH-4 half is vendor-cited. The Holly/SPG half is author-derived from non-vendor sources with shared lineage, weaker than v0.4. Write expected values from C/N/L/K first, emulators as corroboration; copy no code (project licence is undecided).

**Not checkable without hardware:** pixel clock and Hz; SH-4/video ratio; count+1; event position within a line; interrupt latency and clear/mask races; status bits 10-13; reset values; interlace numbering; reserved and external-source behaviour.

**Needed from the owner**
1. Decide whether community-grade evidence satisfies the swap trigger.
2. Rule on the Sega documents already cited (keep as links, or remove and re-source).
3. Nothing to fetch by browser for this verdict. To check document status only, start at [Segaretro's documentation index](https://segaretro.org/Dreamcast_official_documentation).
4. Optional, later: authority for homebrew measurement on a retail console (line period against TMU, status bits, reset values, interlace). It would raise the oracle grade; the bounded slice does not need it.
