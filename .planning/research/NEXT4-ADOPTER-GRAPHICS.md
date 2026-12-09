# Next vertical journey: adopter value, graphics/audio/input, native API lens

**Checked:** 2026-11-23. Scope: compare (1) KOS-linked hello/2D, (2) PVR TA/3D triangle, (3) richer AICA/ARM7, (4) second host / API stabilization / LibFuturo. Labels: **[V]** verified from a fetched primary source, **[L]** read in this repo, **[I]** inference, **[U]** unknown. Sizes are rough relative estimates (S/M/L/XL), not measurements. Other projects' code is cited, never copied.

## Observations

**Baseline [L]:** scene profile = 16 MiB RAM, 8 MiB VRAM aperture, 4 PVR registers (FB cfg/addr/size), one polled Maple GETCOND transaction, PCM16 voice advanced by a separate `db_advance_audio` call; no cycles/VBlank/IRQ/FPU/TA/BIOS (`dreamblast.h`, `NEXT-CPU-DEVICE.md`). Revision 5 is explicitly experimental. LibFuturo fit: no adapter, no Dreamcast profile ([libfuturo-fit.md](../../docs/libfuturo-fit.md)).

### 1. KOS-linked hello / 2D
What an *unmodified* trivial KOS program touches before `main` (KOS master, fetched 2026-11-23):
- `hello.c` is just `printf("Hello world!\n")`; KOS init is implicit and runs before `main` [V] ([hello.c](https://github.com/KallistiOS/KallistiOS/blob/master/examples/dreamcast/hello/hello.c)).
- Link layout: default load `0x8c010000` (same as `DB_SCENE_ENTRY`), no `ENTRY()`; `_kos_startup.o` is linked first, `.ocram` at `0x7c001000`, sections for TLS, ctors, eh_frame [V] ([shlelf.xc](https://github.com/KallistiOS/KallistiOS/blob/master/utils/ldscripts/shlelf.xc)). Output is ELF; flat-binary conversion is the usual KOS step [I, not re-fetched].
- `startup.S`: writes SR=`0x500000f0` (MD=1, BL=1, IMASK=0xF), probes 16 vs 32 MiB RAM by writing `0xba`/`0xab` to mirrored P2 addresses, saves VBR, sets FPSCR via libgcc `__set_fpscr(0x00040000)` (DN=1), calls `arch_main`; exit writes MMUCR `0xff000010` [V] ([startup.S](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/kernel/startup.S)).
- `arch_main`: writes CCR (cache), `dma_init`, disables WDT and UBC, zeroes BSS, `arch_auto_init`, ctors, `main`, `exit` [V] ([init.c](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/kernel/init.c)).
- `arch_auto_init`: `mm_init`, `irq_init` (installs VBR table, TRAPA/FPU/TMU handlers), SCIF, dbgio handlers (fb, null, scif, dcload; default selection not shown [U]), `timer_init`, `hardware_sys_init` (ASIC + vblank multiplexer), BIOS `syscall_sysinfo_init`, RTC, thread scheduler, many fs inits, `hardware_periph_init`, optional `irq_enable` + `maple_wait_scan` [V].
- Timers: TMU0 wakeups, TMU2 1 Hz tick with interrupts, TOCR/TSTR [V] ([timer.c](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/kernel/timer.c)). `spu_init` ends with `thd_sleep(10)`, i.e. needs a running scheduler/timer [V] ([spu.c](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/hardware/spu.c)).
- `hardware_periph_init`: `spu_init` (AICA mode reg `0x2800`, ARM7 held in reset via `0x2c00`, G2-FIFO waits, store-queue memset of sound RAM, writes ARM branch-to-self `0xeafffff8`, releases ARM7), `g2_dma_init`, `cdrom_init`, `maple_init`, `vid_init` [V] ([hardware.c](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/hardware/hardware.c)).
- `cdrom_init`: takes a G1 semaphore, performs untimed busy reads of the BIOS area (1 KiB if first word `0xe6ff`, else 2 MiB) with no timeout, calls GD-ROM BIOS syscalls, sends `CD_CMD_INIT` (10 s timeout) [V] ([cdrom.c](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/hardware/cdrom.c)). BIOS syscall vectors `0x8c0000B0/B8/BC/E0` are called through fixed RAM pointers; something must populate them (firmware or HLE) [V/I] ([syscalls.c](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/hardware/syscalls.c)).
- `vid_init`: ~12 PVR video registers (FB cfg 1/2, modulo, size, VPOS IRQ, interlace, border, scan clk, video cfg, bitmap X/Y), cable probe via port at `0xff80002c`/`0xff800030`, write to `0xa0702c00`, clears all VRAM with store queues [V] ([video.c](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/hardware/video.c)).
- `maple_init`: DMA buffer, DMA protection/trigger/speed registers, vblank and Maple-DMA ASIC IRQ handlers; scanning is interrupt-driven, `maple_wait_scan` waits through the thread poller [V] ([maple_init_shutdown.c](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/hardware/maple/maple_init_shutdown.c)).
- Toolchain: KOS builds sh-elf GCC + Binutils + Newlib + KOS libs (existing note, [L] `NEXT-HOMEBREW-ADOPTER.md`); the current Dreamblast toolchain links no libc/libgcc/KOS.

**Conclusion [I]:** an unmodified KOS hello needs, at minimum: VBR/exception entry, SR bank/BL/IMASK semantics, FPSCR/FPU (DN, single-precision ops; libgcc itself may use FPU), CCR and MMUCR/WDT/UBC register stubs, TMU with underflow IRQs, ASIC interrupt controller, VBlank source, store queues and G2 FIFO semantics, AICA register file + ARM7 reset/start, Maple DMA + interrupt scan, GD-ROM/BIOS syscall surface (HLE or firmware), and a console path (dbgio fb is a PVR/VRAM text renderer [U on exact font source]). This is the whole "timing/interrupt foundation" plus firmware-surface decisions. Many pieces can be stubbed to "benign" but each stub is a compatibility claim needing a source. Size **XL**, risk high; verification is good once built (real KOS binary is an independent artifact, BSD-like license with attribution [L]).

### 2. PVR TA / 3D triangle
- The only primary hardware prose fetched (Comstedt, [PowerVR](https://mc.pp.se/dc/pvr.html)) states 32x32 tiles, bin/render two-stage pipeline, and names registers `0xA05F8124/8128/813C` (TA bins/lists), `0xA05F8020/802C/8060/8048/804C` (ISP/TSP) [V]. It does **not** document TA parameter formats, STARTRENDER, region/object-list layout, or ISP/TSP rasterization rules (depth, culling, fill rule) [V: absent]. KOS `pvr_init` programs magic "M" constants, registers vblank + six ASIC done-event handlers (OPAQUEDONE, TRANSDONE, PTDONE, RENDERDONE_TSP...) and builds a bin/vertex pool from texture memory [V] ([pvr_init_shutdown.c](https://github.com/KallistiOS/KallistiOS/blob/master/kernel/arch/dreamcast/hardware/pvr/pvr_init_shutdown.c)).
- Minimum viable slice [I]: guest writes TA command list (polygon header + 3 vertex words, end-of-list) to a TA FIFO/SQ target, STARTRENDER, software renderer bins to 32x32 tiles and fills a flat-colour opaque triangle in the existing RGB565 framebuffer; completion modelled as an ASIC event the guest polls. Excludes textures, translucency, Z modes beyond one, fog, FSAA, modifier volumes. Size **L** for opaque flat only; **XL** with textures.
- Independent oracle: weak. No public pixel-exact spec found [V]; hardware captures are owner-held/unavailable; other emulators are GPL (citable, not copyable, and not ground truth). Workable oracle: literal expected pixels for axis-aligned/interior samples chosen to avoid edge/fill-rule ambiguity, plus a compiled-C guest authored from the register facts above. Edge rules, Z precision, rounding remain [U].
- Foundation need: render-done IRQ and VBlank are what KOS uses; an original guest could poll a status register instead, so a **first slice is not strictly blocked**, but any KOS-style or retail guest is.

### 3. Richer AICA / ARM7
- Without ARM7 execution: PCM loop points, volume/pan, ADPCM, envelope/LFO per channel are register-level and sample-advance-driven, matching the current `db_advance_audio` model; not blocked by CPU timing but oracle quality depends on AICA docs not fetched this round [U].
- With ARM7: KOS parks ARM7 on a branch-to-self at start [V], but every real sound driver (KOS stream/driver) uploads an ARM program, needing an ARM7TDMI core, shared-RAM mailbox, interrupt lines to SH-4 and relative AICA/SH-4 timing, i.e. **blocked on timing** and size **XL**.
- Adopter value: audible variety for original guests (moderate), no path to KOS audio apps without ARM7. Note CI cannot verify audibility; evidence stays sample-exact only (consistent with repo rules).

### 4. Second host, API stabilization, LibFuturo
- Second host (SDL3-class): core API is already host-neutral [L]; SDL license is zlib (no-misrepresentation, keep notice) [V] ([LICENSE.txt](https://raw.githubusercontent.com/libsdl-org/SDL/main/LICENSE.txt)). Value: Linux/Windows adopters and CI-runnable windowless/headless pacing tests; size **S-M**; independent oracle = same framebuffer/PCM digests as headless. Risk: dependency + a second input mapping; no accuracy progress.
- API stabilization: **premature**. Timing, interrupts, frame/VBlank sampling and TA submission will each change the work unit and input sampling semantics (`db_run` budget = instructions, `db_submit_input` "no device time"). Freezing rev5 now would freeze the wrong unit [I].
- LibFuturo: unchanged from [libfuturo-fit.md](../../docs/libfuturo-fit.md); no Dreamcast profile or analog input; do not build an adapter before a guest-visible clock exists.

## Blocked by missing foundations
| Candidate | Timing/IRQ | FPU | Other gate |
|---|---|---|---|
| 1 KOS hello | Hard-blocked (TMU, ASIC, VBlank, exceptions) | Needed (FPSCR set; libgcc) | BIOS syscall/GD-ROM surface, SPU/ARM7 start, Maple DMA, toolchain with Newlib, console path |
| 2 TA/3D | Soft (poll first slice); hard for KOS-style guests | Float vertices if guest uses SH-4 FPU, else integer-coded guest OK | Spec gaps for ISP/TSP |
| 3 AICA register-level | Not blocked | No | AICA doc sourcing |
| 3 AICA + ARM7 | Hard | No | ARM7 core, IPC |
| 4 host / API / LibFuturo | Host: none; API freeze: premature | - | - |

## Recommendation
1. **Most useful next vertical journey: a sourced timed-device/interrupt foundation delivered through an original compiled-C guest** (VBR+exception entry subset, ASIC IRQ + VBlank, TMU underflow, SR.IMASK/BL). Adopter-visible result: a guest animation/input loop paced by guest-visible VBlank, frame-defined input sampling and a defined audio/video cadence, replacing the "host polling" gap. It is the common prerequisite for (1), (2)'s realistic form and (3)-with-ARM7, and is the only candidate that moves all three lenses at once. Size **L**. Oracle: Renesas SH-4 manual TMU/INTC text and independent literal-expected counts, plus negative controls (wrong IMASK, masked IRQ, missed underflow).
2. **Then**, in order of adopter pull: (a) opaque flat TA triangle with polled completion (size L, weak oracle, scope tightly), (b) FPU subset + KOS-startup stubs toward an unmodified hello (XL, only after a source-by-source stub ledger), (c) register-level AICA extensions.
3. **Do not** freeze the native API, adopt LibFuturo, or start ARM7 in this milestone. Add the SDL host only as an optional parallel S-sized slice if the owner wants cross-platform adopters; it is off the critical path.
4. Keep KOS hello as the milestone *exit gate candidate* (stated as a later qualification, not a claim).

## Unknowns
- Default dbgio device for `printf` on a KOS DC build and its dependence on BIOS font syscall (`VEC_BIOFONT` is defined; usage not verified) **[U]**.
- Whether libgcc/Newlib startup paths in a KOS binary use FPU instructions or SH-4 `fsrra`/`fsca` beyond `-m4-single` **[U]**; not verified.
- Flat-binary vs ELF handoff in current KOS makefiles (`Makefile.rules` not fetched) **[U]**.
- TA parameter encodings, region array and ISP/TSP rasterization rules from a primary spec **[U]**; AICA channel/ADPCM/envelope documentation **[U]**.
- Real retail software demands (analog fields, VMU, GD-ROM) not yet sampled against these candidates.

## Risks
- **Foundation creep:** "timing" can balloon into cycle-accurate scheduling; bound to one clock relation per source and keep instructions-vs-time claims explicit.
- **Stub-as-claim:** KOS boot can be passed by stubbing registers; a green hello must be backed by per-device source and negative controls (repo rule: skipped/unavailable is not a pass).
- **Weak 3D oracle:** passing a self-authored renderer against self-authored expectations is not independent; restrict to interior-pixel literals and label fill-rule unknowns.
- **Toolchain cost:** KOS build needs Newlib + KOS libs beyond the 1,940 s GCC-only bootstrap measured in `docs/compiled-guest.md` [L]; rights audit of linked components required.
- **Premature API freeze** and **dependency growth** (SDL) as above.
- External source fetches are summarized by a fetch model, not byte-verified; re-confirm line-level facts at phase planning before relying on them.
