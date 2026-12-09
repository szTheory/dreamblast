# Scene milestone research: SH-4 bus and PVR framebuffer

**Checked:** 2026-11-09 (local date)  
**Confidence:** Medium for the narrow address and mode recommendations; no Dreamcast hardware run or independent PVR specification was available.

## Recommendation

Build a separate direct-load profile that lets an original SH-4 guest configure one bounded PVR display mode, write pixels into guest VRAM, and receive a raw frame derived from that VRAM. Use **320×240 progressive RGB565, one framebuffer at VRAM offset zero** as the first mode. The host may copy/convert/present those pixels, but the guest must produce them through CPU stores and guest-visible PVR state. Do not synthesize scene pixels in the host.

This is the smallest honest graphics slice: Dreamcast software can draw directly into the framebuffer, and KallistiOS exposes this path separately from its PVR 3D scene API. It proves guest instruction execution, the SH-4 address path, PVR framebuffer configuration, VRAM writes, raw pixel output, and native presentation. It does **not** prove tile-accelerator geometry, textures, 3D rendering, or game compatibility. A full PVR renderer would add those broad, independent behaviors before this simpler guest-to-screen route is measured.

Keep `dreamcast-direct-load-diagnostic` and its 256-byte RAM/mailbox behavior unchanged. Add a new profile and additive output API; the existing C interface is explicitly experimental, not a stable ABI. If new public fields or calls change the source contract, increment the API revision and retain the current diagnostic's behavior and tests. The new profile should report its narrow exclusions rather than reuse the diagnostic profile name or imply retail boot.

## Source-grounded address and mode contract

Renesas' SH-4 manual distinguishes cacheable P1 (`0x80000000`–`0x9fffffff`) from non-cacheable P2 (`0xa0000000`–`0xbfffffff`). KOS' current `dc/memory.h` uses those segment bases. Its current memory test identifies the standard retail console as 16 MiB, loaded at P1 address `0x8c000000`; the existing diagnostic begins at `0x8c010000`. A new profile can expose the complete 16 MiB P1 RAM window while retaining `0x8c010000` as the authored guest's load/entry address.

KOS HEAD was pinned on 2026-11-09 to `38aeee7e9b4e9ad764c4f82a287edee8d228b355` (committed 2026-11-08). Its `pvr_regs.h` defines the relevant guest addresses:

| Guest address | Meaning | Profile boundary |
|---|---|---|
| `0x8c000000`–`0x8cffffff` | 16 MiB P1 main RAM | Backed by the machine's main-RAM array; only this RAM alias is supported initially. |
| `0xa05f8000 + register offset` | PVR registers through non-cacheable P2 | Accept aligned 32-bit reads/writes for the selected display registers only. Unknown registers and access widths stop explicitly. |
| `0xa5000000`–`0xa57fffff` | Raw 32-bit P2 VRAM aperture, 8 MiB on retail hardware | Backed by a separate VRAM array; scanout reads only the configured bounded range. |

KOS' `vid_set_start(base)` writes the byte offset to `PVR_FB_ADDR` and sets its CPU framebuffer pointer to `0xa5000000 | base`. Thus `PVR_FB_ADDR` is an offset into the raw VRAM window; it is not a host pointer. For 320×240 RGB565, the frame spans `320 × 240 × 2 = 153,600` bytes. Require checked arithmetic and `start + 153,600 <= 8 MiB` before exposing a frame. The initial profile need not model P0/P3 aliases, RAM caching, MMU translation, store queues, DMA, or the full SH-4 map.

The chosen KOS mode table has a 320×240 NTSC progressive mode with 262 scan lines, 857 clocks per line, horizontal/vertical pixel doubling flags, and bitmap window `(164,24)`. Its mode setup sets pixel mode in `PVR_FB_CFG_1` bits 2–3, display enable in bit 0, and configures `PVR_FB_CFG_2`, `PVR_FB_SIZE`, `PVR_RENDER_MODULO`, `PVR_IL_CFG`, `PVR_BORDER_X/Y`, `PVR_SCAN_CLK`, `PVR_VIDEO_CFG`, and `PVR_BITMAP_X/Y`. Source-derived RGB565 setup values include `FB_CFG_1=0x5`, `FB_CFG_2=0x9`, `RENDER_MODULO=80`, `FB_ADDR=0`, `FB_SIZE=0x0013bc9f`, `IL_CFG=0x100`, and `VIDEO_CFG` pixel-doubling bit `0x100`; other mode timing fields follow the pinned KOS NTSC table. These values are implementation leads and a candidate register oracle, not manufacturer PVR documentation or hardware qualification. Reject other pixel formats, interlace, PAL/VGA variations, and out-of-range framebuffer offsets until each is researched and separately tested.

KOS' PVR header documents the P2 register base and VRAM apertures; its video driver documents the display modes and writes. There is no public manufacturer PVR register manual among the sources checked here. Preserve this source limitation in reports.

## CPU, bus, and memory work

The present diagnostic decoder already has sign-extended immediate `MOV`/`ADD`, register `MOV`/`ADD`, byte/word/longword loads and stores, `EXTU.B/W`, `BRA`, `JMP`, and `NOP`. The bus currently routes all data and instruction access to the 256-byte diagnostic RAM array, so those existing store instructions cannot reach PVR VRAM or MMIO.

For a compact guest that fills VRAM in a loop and configures registers without compiler output, add only the instructions the authored fixture needs:

- `MOV.L @(disp,PC),Rn` for full-width PVR/VRAM addresses and color constants; follow the SH-4 PC alignment rule exactly.
- `DT Rn` plus non-delayed `BF` and the SR T bit for a bounded loop. The current snapshot has no SR/T representation. `ADD #imm,Rn` already supplies a two-byte pixel-pointer increment, and `MOV.W Rm,@Rn` is already decoded.
- Keep delayed-branch behavior for existing `BRA`/`JMP`; do not silently route conditional branches through that path. A branch test must cover target, fall-through, and instruction-budget boundaries.

Use bytewise little-endian RAM/VRAM backing and width/alignment checks. Route only the P1 RAM, P2 VRAM, and explicitly implemented PVR register windows; never treat an arbitrary address as RAM. Preflight a whole access before mutation. Unmapped access, unsupported PVR register/format, bad alignment, and out-of-range VRAM should produce distinct or clearly attributed guest stops with no partial state/output update. P2 writes to VRAM are non-cacheable in the selected map; do not claim P1 cache behavior or coherence with future DMA.

A practical per-instance budget is 16 MiB RAM + 8 MiB VRAM, plus a small PVR-register state and caller-owned frame buffer. Keep the old diagnostic's tiny storage path intact; allocate the larger backing only for the new profile. Cap direct-load image size independently of the full RAM size and preserve load/reset refusal postconditions. Initialize this profile as a named direct-load test state, not a retail console reset: zero/defined RAM and PVR state, guest entry, stack at the top of P1 RAM, no BIOS, flash, firmware, or inherited cable state.

## Output and time semantics

Return caller-owned pixel storage with explicit `width`, `height`, `stride`, pixel format (`RGB565`), byte/pixel capacity rules, and a valid/sequence marker. Copy from the guest-selected VRAM offset only after the guest has enabled and configured the supported mode. The native host may scale or convert for presentation; the frame's pixel values must still come from guest VRAM, without host scene drawing, procedural substitution, or hidden asset loading. Refused output requests must leave caller output unchanged.

`db_run` currently budgets retired instructions, not SH-4 cycles. Do not call each API return a video frame or claim 60 Hz, VBlank, audio synchronization, or hardware timing on that basis. The integrated interactive profile needs a bounded guest-time/event boundary that produces frame-ready output and samples logical input deterministically. Until that scheduler exists, call the result a **framebuffer snapshot**, not timed scanout. The mode table's lines/clocks are not enough by themselves to establish a CPU-cycle-to-video-clock model; research that relationship before making cadence or accuracy claims.

## Alternatives and adversarial checks

| Route | Value | Cost and risk | Decision |
|---|---|---|---|
| Host-generated scene or synthetic framebuffer device | Quick visual mock | Cannot prove the guest wrote pixels or configured PVR state; easily passes while bus mapping is broken | Reject for this milestone. |
| Guest CPU + real P2 VRAM + bounded PVR framebuffer configuration and software output copy | Small end-to-end graphics route with a public, source-built guest and no external runtime/asset | Requires correct bus decode, register validation, pixel extraction, memory bounds, and honest time labels; no 3D | Recommend. |
| Full PVR tile accelerator and 3D renderer | Broad graphics compatibility | Adds command lists, tile sorting, texture formats, blending/depth, DMA/interrupt ordering, and much more oracle work | Defer until a scene genuinely needs 3D and a software reference is established. |

Adversarial counterexample: a host that copies a pattern from guest main RAM into the presented frame can look correct while PVR/VRAM is entirely unimplemented. Prevent that by requiring a guest `FB_ADDR` change to select a different known pattern written only through `0xa5000000` VRAM stores; the output must follow the register-selected page. Also mutate a guest pixel literal and require exactly the corresponding output pixel to change. Wrong address, disabled display, wrong format, invalid range, zero budget, malformed fixture, and budget exhaustion must not yield a stale frame counted as fresh success.

Use a hand-authored, original SH-4 instruction fixture with a checked encoding/build note; no KOS binary, Sega SDK code, firmware, game asset, or third-party fixture is needed. An independent semantic oracle should assert the mode descriptor, exact selected VRAM offset, RGB565 pixel values and row/stride, plus unchanged surrounding VRAM. Keep expected pixels as independently written literals or a simple separately reviewed formula; do not compute expectations with the emulator's scanout conversion routine. A generated host-side PPM or native-window screenshot is presentation evidence, not a hardware accuracy oracle.

## Roadmap slices and remaining questions

1. **Guest bus and bounded framebuffer profile:** preserve the existing diagnostic; add 16 MiB P1 RAM, 8 MiB raw P2 VRAM, selected PVR MMIO, the minimal loop/literal instructions, and fault/no-mutation checks.
2. **Guest-written display output:** implement the one 320×240 progressive RGB565 mode, framebuffer bounds/page selection, caller-owned raw output, frame validity, and native presentation using only those guest pixels. State snapshot versus timed scanout clearly.
3. **Interactive scene integration:** only after the separate Maple input, AICA/audio, and guest-time work is qualified, join those devices in an original controller-driven guest. A host-side button register must not be described as Maple, and raw video alone does not complete this milestone.
4. **3D promotion:** add a tile-accelerator/PVR scene path only with a concrete guest requirement, bounded parser/command handling, and independent geometry/pixel expectations.

Open items that can change implementation: the exact SH-4 cycle/video-clock relationship and VBlank behavior for the chosen mode; required initial PVR timing/register state across legitimate console variants; whether the selected project milestone requires real frame cadence before the first native presentation; and the Maple/AICA seams needed for the full controller-driven audiovisual scene. No full renderer or broad timing research is needed to choose the first guest-written framebuffer slice.

## Sources

- [Renesas SH7750/SH7750S/SH7750R hardware manual, Rev. 7.02](https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware?r=1055161) — CPU address areas and cacheability; not the whole Dreamcast memory map.
- [Renesas SH-4 Software Manual, Rev. 6.00](https://www.renesas.com/en/document/mas/sh-4-software-manual) — instruction encodings, PC-relative constants, and delayed/conditional control flow.
- [KallistiOS current checked commit](https://github.com/KallistiOS/KallistiOS/commit/38aeee7e9b4e9ad764c4f82a287edee8d228b355) — public guest SDK/runtime source, not an emulator or manufacturer accuracy oracle.
- [KOS `pvr_regs.h` at that commit](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/pvr/pvr_regs.h) — PVR MMIO base, register offsets, apertures, and retail VRAM size.
- [KOS `video.h` at that commit](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/video.h) and [`video.c`](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/video.c) — named modes, pixel formats, selected 320×240 timing row, display-register writes, and VRAM start-offset handling.
- [KOS `memtest32/main.c` at that commit](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/examples/dreamcast/basic/memtest32/main.c) — standard 16 MiB and modified 32 MiB system RAM observations, load base `0x8c000000`.
- Local contract checked: [current diagnostic source](../../src/dreamblast.c), [public header](../../include/dreamblast/dreamblast.h), and [Phase 2 CPU research](../milestones/v0.1-phases/02-specified-cpu-diagnostic-behavior/02-RESEARCH.md).
