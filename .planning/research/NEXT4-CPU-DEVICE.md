# Timed-Device / Interrupt Foundation: CPU/Device Lens

**Checked:** 2026-11-23. **Confidence:** MEDIUM-HIGH on SH7750 behaviour (manual read directly), LOW on Holly/SPG vblank semantics (no primary register table found).
**Labels:** [P] primary source read this session; [S] Sega-era document hosted by Segaretro (cite only, do not redistribute); [A] prior art, cited only, no code copied; [I] inference; [U] unknown.
Supersedes the scheduler paragraph of `NEXT-CPU-DEVICE.md` only for the "what would a minimal slice be" question.

## Observations

**Core today** (local source, [`dreamblast.c`](../../src/dreamblast.c), [`dreamblast.h`](../../include/dreamblast/dreamblast.h)): a grep finds no LDC/STC/RTE/TRAPA/SLEEP/VBR/SR-system handling. Budget is retired instructions. `unsupported` strings list `full-exceptions,cycles,FPU,MMU,caches,timing`. No P4 (0xFFxxxxxx) register window exists. So every item below is net-new CPU state, not a device bolt-on.

**SH7750 manual** [P] [Rev.7.02 (Renesas R01UH0456EJ0702)](https://renesas.com/ja/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware) (read from a [mirrored PDF](https://static.chipdip.ru/lib/551/DOC030551492.pdf)):
- TMU (Table 12.2): TOCR FFD80000 (8b), TSTR FFD80004 (8b), TCOR0/TCNT0/TCR0 FFD80008/0C/10 (32/32/16b), ch1 at +0x0C steps (FFD80014/18/1C), ch2 FFD80020/24/28. TCOR/TCNT reset H'FFFFFFFF, TCR H'0000.
- TCR: UNF bit 8 (write 0 clears, write 1 no-op), UNIE bit 5, TPSC2-0 = 000 Pck/4, 001 /16, 010 /64 (/256 and /1024 follow; 101-111 external/RTC).
- Counting (12.3.1): STRn=1 starts a down-counter; on underflow UNF is set, TCOR is copied to TCNT, counting continues; interrupt if UNIE=1. Fig 12.3 shows the count reaching 0 then reloading, so period = TCOR+1 ticks [I] (text never states "+1").
- Interrupt entry (19.4.1, Fig 5.2): accepted at an instruction boundary when level > SR.IMASK and SR.BL=0; INTEVT <- code; SSR<-SR, SPC<-PC, SGR<-R15; SR.MD=RB=BL=1 (IMASK unchanged); PC <- VBR+0x600. TMU0 TUNI0 code H'400 (TUNI1 H'420, TUNI2 H'440), priority from IPRA bits 15-12 (FFD00004); IPRx reset 0 so the timer is masked until the guest writes IPRA. INTEVT at FF000028, EXPEVT FF000024 (Table 5.2, sec 5.3). General exceptions use VBR+0x100, TLB miss VBR+0x400, reset A0000000.
- IRL levels (Table 19.3/5.2): pin code 0x9 -> level 6 -> INTEVT H'320; 0xB -> level 4 -> H'360; 0xD -> level 2 -> H'3A0 (code = 0x200 + 0x20*pincode) [I from table rows].
- Delayed branches (5.6.4): branch + slot are indivisible for exceptions; the current Core already carries pending-branch state, which makes interrupt-at-boundary non-trivial but bounded.

**Dreamcast specifics:**
- [S] [Sega "SH4 restrictions" note, 1999-03-11](https://www.segaretro.org/images/d/dc/SH4_limit990311_e.pdf) (text extracted locally): Pck = 50 MHz; TMU TOCR fixed 0, external clock/input capture unused; only IRL1/IRL2 wired (pin codes 1001/1011/1101 = levels 6/4/2); TMU2 ICPI, RTC, SCI, REF, DMAC-ch0 and GPIO interrupts are never generated.
- [S] [Dreamcast Hardware Specification Outline](https://segaretro.org/images/8/8b/Dreamcast_Hardware_Specification_Outline.pdf): SH4 200 MHz core / 100 MHz bus; Holly is "the interrupt master" and drives IRL1/IRL2; sources are PVR2 core, GD-ROM, AICA, modem, G2 extension. It gives no bit table.
- [S] [Holly interrupt-register procedure, 1999-03-10](https://www.segaretro.org/images/6/62/Holly_int990310_e.pdf): register addresses ISTNRM A05F6900, ISTERR A05F6908, IML2/4/6{NRM,EXT,ERR} at A05F6910/14/18, 20/24/28, 30/34/38 (ISTEXT presumably A05F6904, named but not addressed there [I]); required write-then-dummy-read-twice sequence; INTEVT may read 0 if an interrupt is cleared between detection and acceptance. No bit assignments.
- [A] KOS: ACK/status 0xA05F6900+4n, three mask banks per IRQ level, event code = (register<<8)|bit ([`asic.h`](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/include/dc/asic.h), [`asic.c`](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/hardware/asic.c)). Event 0x0003/0x0004/0x0005 is named VBLANK_BEGIN/END/HBLANK_BEGIN in current master but SCANINT1/SCANINT2/VBLINT in the [older doc](https://cadcdev.sourceforge.net/docs/kos-current/asic_8h.html); [`video.c`](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/hardware/video.c) programs those scanline events through PVR_VPOS_IRQ (scanint1/scanint2). Linux [`sysasic.h`](https://git.zx2c4.com/linux-dev/tree/arch/sh/include/mach-dreamcast/mach/sysasic.h) calls bit 5 "VSync". [U] which line/bit is "vblank" depends on SPG registers.
- [A] Flycast [`tmu.cpp`](https://github.com/flyinghead/flycast/blob/master/core/hw/sh4/modules/tmu.cpp) uses lazy counters plus scheduler events and states in a header comment that it "has been bugged many times"; [`holly_intc.cpp`](https://github.com/flyinghead/flycast/blob/master/core/hw/holly/holly_intc.cpp) confirms IML6->IRL9, IML4->IRL11, IML2->IRL13 and write-1-to-clear ISTNRM. Useful shape; not an oracle.

**What a KOS-linked guest needs before `main`** [A] ([`startup.S`](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/kernel/startup.S), [`init.c`](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/kernel/init.c), [`timer.c`](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/kernel/timer.c)): SR save/load (0x500000F0), VBR save, FPSCR set via libgcc, CCR cache enable, `dma_init`, watchdog/UBC disable, `irq_init`, `timer_init` (TOCR=0, TMU0 for wakeups, TMU2 1 Hz tick, TPSC Pck/4, UNIE, UNF clear), SCIF, ASIC, PVR/Maple init. Both the timer/interrupt path AND the FPU/cache/MMU-register path are on the critical path; neither alone reaches `main`.

## Recommendation

**Slice "SH-4 timer-interrupt tracer" (TMU0 only, no Holly/ASIC)**, new scene-adjacent profile or scene extension decided at discuss-phase:
1. CPU system state: SR {MD,RB,BL,IMASK}, SSR, SPC, SGR, VBR, plus P4 window for EXPEVT/INTEVT; LDC/STC/LDC.L/STC.L for those, RTE (with delay slot), optionally TRAPA (TRA FF000020) and SLEEP.
2. Interrupt accept/entry at retired-instruction boundaries per 19.4.1, honouring the existing pending-branch state (accept only when no branch is pending, or document the choice).
3. INTC subset: IPRA only (TMU0 level), accept level > IMASK and BL=0.
4. TMU0 (TSTR bit0, TCOR0, TCNT0, TCR0 UNF/UNIE/TPSC0-2 for /4,/16,/64). Reads of TCNT0 observe the current count. Channels 1/2 optional.
5. **Declared synthetic time model** (owner-visible label, not hardware accuracy): one retired instruction = K Iclk cycles (default K=1 @200 MHz [S]), Pck = Iclk/4 (50 MHz [S]), so TMU0 /4 decrements every 16 retired instructions. Public API gains no clock; `db_run` budget stays instructions. Real SH-4 CPI differs (superscalar, stalls) [I]; this stays an approximation, listed in `unsupported` as `cycle-accuracy`.
6. Guest-visible acceptance (independent oracle, no emulator output reused):
   - Hand-assembled guest (same assembler path as v0.1/v0.2 fixtures) programs IPRA, VBR, TCOR0=N, TCR0=UNIE|TPSC0, TSTR, sets IMASK=0/BL=0, spins; the handler at VBR+0x600 stores INTEVT, SPC, SSR, a counter, writes TCR0 with UNF=0, executes RTE. Expected values derive from the manual and the declared model: INTEVT==0x400, SR.MD/RB/BL during the handler, SPC equals the interrupted instruction address, a counter equals floor(retired/(16*(N+1))) within a stated +/-1 window at instruction-budget boundaries, TCNT0 reload visible.
   - Negative controls: IPRA=0 (no entry), UNIE=0 (UNF set, no entry), BL=1 (pending, entry after BL cleared), IMASK>=level, UNF not cleared (re-entry, per manual note in Fig 12.2), STR cleared (count frozen), TPSC change (period scales 4x), interrupted-in-delay-slot case, budget split across `db_run` calls (identical result), unsupported-opcode and reset/reload behaviour preserving the existing exact-state tests.
   - Optionally a compiled-C variant reusing the Phase 9/10 toolchain gate (C polling TCNT0 only, no float; check the emitted opcodes).
7. Size: roughly +700 to 1,200 C lines and 25-40 opcodes (system registers, RTE, TRAPA, SLEEP) [I, from existing structure; not estimated by measurement]. One milestone phase for CPU/INTC/TMU plus one for guest/qualification and docs is plausible. Risk MEDIUM.

**Stay out of scope:** Holly ASIC (ISTNRM/IML/IRL routing), PVR SPG vblank/hblank, TMU1/2 interaction, external clock/RTC, DMAC/WDT/SCIF, user break, MMU/TLB exceptions, cache registers, FPU, store queues, power-on reset/boot ROM, claims of cycle-accurate timing, any link between TMU time and AICA samples or host presentation.

**Optional stretch (decide at discuss):** add Holly ISTNRM/IML6 plus IRL9 routing driven only by an explicit, testable synthetic source (not vblank), because bit/line semantics for vblank cannot yet be sourced (see Unknowns). I recommend deferring it to a later milestone when SPG sources are found.

## Comparison with FPU + exceptions (KOS-style)
| Criterion | Timer-interrupt tracer | FPU + general exceptions |
|---|---|---|
| Sourcing | Strong: SH7750 manual chapters 5, 12, 19 and Sega's Pck note | Manual ch.6 plus the SH-4 Software Manual; FIPR/FTRV/FSCA/FSRRA error and inexact-flag behaviour is documented only as bounds (manual 6.6-6.7), so bit-exact oracles are unavailable [P/I] |
| Oracle | Integer arithmetic derivable by hand | Needs reference float vectors from outside (hardware or another emulator); independence is hard |
| Guest unlocked | Interrupt-driven timers, KOS `timer_init`/`irq_init` path, handler/RTE patterns, sleep-style loops | Float math in compiled code (`-m4-single-only`); the existing compiled-C tracer simply avoids floats |
| Reaches KOS `main`? | No (also needs CCR, FPSCR, ASIC, SCIF, PVR/Maple) | No (same reason) |
| Size | ~25-40 opcodes plus state | ~60-100 FP opcodes plus FPSCR PR/SZ/FR modes, FP-disable/FPU exceptions, denormal and rounding modes |
| Risk | Medium, mostly time-model honesty | High, silent numeric divergence; exceptions needed anyway |
Conclusion: the interrupt/exception-entry infrastructure is a prerequisite of both routes (FP-disable and FPU exceptions use the same SSR/SPC/EXPEVT machinery), so doing it first with TMU as the first external source is strictly lower regret. The FPU should follow only when a named guest needs it.

## Unknowns
- [U] Holly vblank: which ISTNRM bit and which SPG register program/clear it; KOS and Linux names conflict; no primary bit table was retrievable. Needs a Holly register document or an independent hardware observation.
- [U] ISTEXT address (A05F6904) only inferred; ISTNRM bits 30/31 summary behaviour comes from Flycast [A] only.
- [U] Retail per-instruction cycle costs and real Pck/Iclk relationship under FRQCR; the model above is a declared approximation. Whether TCNT reads should lag writes by bus delay is unspecified in the text read.
- [U] Whether the IPRA/IPRD reset defaults and TSTR2/INTMSK registers matter for Dreamcast (SH7750 vs 7750S/R variant); Dreamcast SH7750 revision is not sourced.
- [I] Underflow period TCOR+1 and exact tick phase at STR write are inferred from figures, not text.
- [U] Interrupt acceptance relative to cache/TLB/bus effects and the "INTEVT may be 0" race in the Holly note; the Core would be deterministic and would not model it.

## Risks
- Overclaiming time: users may read "TMU works" as hardware timing. Mitigate with explicit `unsupported` strings, a profile/docs label, and a test pinning the model constant K.
- Interrupts at delay slots and during pending branches are the likeliest correctness trap; budget splitting must be tested.
- Scope creep into ASIC/vblank, FPU, caches, or KOS runtime; each needs its own source-driven decision.
- Prior art (Flycast TMU) is self-described as fragile; do not use another emulator as an expected-value oracle.
- Segaretro-hosted Sega documents are cited, not copied or committed; rights status for redistribution is undocumented, so keep only links and our own derived values.
