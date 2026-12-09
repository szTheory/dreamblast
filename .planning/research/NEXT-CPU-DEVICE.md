# Next Milestone CPU and Device Scope

**Checked:** 2026-11-10  
**Question:** Should the next milestone run source-built homebrew, or first add a timing/device scheduler?  
**Confidence:** Medium. Current local behavior and upstream build requirements are checked; compiler output and hardware-clock qualification are not.

## Recommendation

Prefer a bounded, original, source-built freestanding guest that exercises the already qualified interactive scene through the public Core and native host. Start with a small C program plus only the handwritten SH-4 assembly needed for startup, and compile to a flat image. Do not link KallistiOS or claim general compiled-software support. Make emitted instructions and the binary recipe explicit acceptance evidence; retain an assembly-only fallback if the available compiler cannot target the supported subset without a disproportionate CPU expansion.

Do not make a guest-time scheduler the next milestone. The current components deliberately use different units: `db_run` counts retired instructions, framebuffer copy observes guest-written VRAM, and `db_advance_audio` advances PCM sample frames. No checked source establishes a sufficiently accurate SH-4-to-PVR/AICA timing contract for integrating them as retail guest time. A scheduler could be useful as a deterministic synthetic profile, but it would need a visible approximation label and would not itself improve hardware timing accuracy. Revisit when a specific guest journey needs a sourced common timebase.

## Current evidence

**Observed locally:** The scene profile implements 16 MiB RAM, an 8 MiB VRAM aperture and four selected PVR registers, one framebuffer copy mode, one guest-polled Maple controller transaction, and narrow AICA PCM16 playback. Its exclusions include cycles/timing, FPU, MMU, caches, 3D, full Maple and full AICA. CPU execution returns after a retired-instruction budget; audio sample advancement is a separate call; input submission changes host-supplied logical state without advancing guest time. The portable host owns pacing and presentation. See [`dreamblast.c`](../../src/dreamblast.c), [`dreamblast.h`](../../include/dreamblast/dreamblast.h), and [scene CPU/video research](SCENE-CPU-VIDEO.md), [scene input/audio research](SCENE-INPUT-AUDIO.md).

**Observed upstream:** KallistiOS' current pinned source is `38aeee7e9b4e9ad764c4f82a287edee8d228b355` (also current `master` at check time). Its Dreamcast toolchain targets `sh-elf`; the toolchain builder supplies Binutils, GCC and Newlib. The simple `hello` example links with KOS rules and `kos-cc`; its `main` calls `printf`, and omitting `KOS_INIT_FLAGS` selects default KOS initialization before `main`. It is therefore not a drop-in fixture for the present direct-load profile: the example is an ELF linked with a runtime, while the current API accepts a bounded raw image and supports a small instruction subset. Sources: [KOS toolchain guide](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/utils/kos-chain/README.md), [hello Makefile](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/examples/dreamcast/hello/Makefile), [hello source](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/examples/dreamcast/hello/hello.c), and [Dreamcast compiler flags](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/environ_dreamcast.sh).

## Options

| Route | Value | Cost and limit |
|---|---|---|
| Original freestanding C + small assembly startup | Source and expected behavior are project-owned; avoids external guest code and runtime initialization; can reuse current scene devices and native host. | Requires an SH-4 compiler/toolchain and a disassembly gate. Compiler flags, startup, ABI, literal pools and helper calls may emit instructions not currently implemented. A successful build alone does not prove the guest is supported. |
| Existing KallistiOS example | A credible real SDK-origin guest, with upstream source, build recipe and ecosystem relevance. KOS exposes framebuffer, PVR, audio and controller examples in addition to `hello`. | The `hello` route uses KOS runtime initialization and `printf`; a richer interactive example pulls more CPU, ELF/startup, device and possibly port dependencies. This is a much larger compatibility step than the existing scene, and each linked component and binary needs exact provenance and attribution. KOS' BSD-like KOS License permits source/binary redistribution with notices and attribution, but artifact-level license checks remain required. |
| Timing/device scheduler | Could unify CPU and device advancement and make event ordering explicit. | There is no established common timing contract. Renesas documents SH-4 instruction execution timing, but this alone does not specify cache/bus contention or PVR/AICA event timing. Assigning each retired instruction a device-time cost would be an approximation, not retail accuracy. A synthetic scheduler adds API/state complexity without a new usable guest route. |

## Graphics, audio, input, and accuracy boundary

- **Graphics:** A guest can write a bounded 320×240 RGB565 framebuffer through VRAM and selected PVR state. No tile accelerator, render lists, textures, 3D, scanout deadline or VBlank timing is qualified. KOS' SDK-level video examples can guide source intent, not establish PVR accuracy.
- **Input:** Host-supplied buttons, triggers and axes reach a guest only through the implemented port-A controller GETCOND path. Sampling is tied to guest polls, not a scheduler-defined frame boundary; broader Maple devices, timing, interrupt behavior and hotplug are outside the profile.
- **Audio:** Guest-programmed PCM16 can be emitted by separately advancing sample frames. The AICA ARM/DSP, general voices, envelopes, effects and synchronized CPU/device time are unqualified. Callback consumption proves host integration, not physical audibility.
- **CPU and timing:** The current guest ISA is a narrow subset and has no general exception, FPU, MMU, cache or console reset support. Renesas' SH-4 timing tables are useful instruction evidence, but do not qualify all Dreamcast silicon, memory effects or peripheral schedules. Keep instruction budgets, audio samples and host presentation distinct until a later timing research slice supports a common unit.

## Candidate acceptance boundary

1. Keep the guest source, startup, compiler/toolchain identity, flags, link/flatten recipe, output digest and applicable rights together; create no redistributable external content without documented permission.
2. Build a deterministic flat image from original source and run it via the independently built public-API consumer and native scene host. The guest must produce semantic frame/audio results and react to fixed logical input using the existing guest-visible paths.
3. Record and gate every emitted opcode against the implemented subset; fail explicitly on unsupported instructions. If normal C code generation needs broad CPU/runtime work, use the authored assembly route for this milestone and record C as a later compatibility target.
4. Preserve independent expected frame, input-response and PCM checks plus wrong-result/missing-output controls. Keep the current host pacing labeled as host policy; do not introduce an emulated-cycle, frame-time or VBlank claim.
5. State exclusions plainly: no KOS runtime compatibility, ELF loader, firmware boot, general game compatibility, retail timing accuracy, broader PVR/AICA/Maple support, or hardware-output claims.

## What could change this recommendation

Choose the KOS example route only if a pinned example can be built and reduced to a small, clearly licensed executable whose actual disassembly and runtime/device needs fit a bounded phase. Choose the scheduler route if a named guest behavior requires cross-device ordering and primary documentation or an independently tested approximation defines its timebase and limits. If compilation requires more CPU/runtime work than the original guest can validate, prefer assembly for this milestone over pretending a compiler toolchain is enough.

## Primary references

- [KOS repository and example catalog](https://github.com/KallistiOS/KallistiOS/tree/38aeee7e9b4e9ad764c4f82a287edee8d228b355)
- [KOS license terms](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/doc/license/LICENSE.KOS)
- [Renesas SH-4 Software Manual](https://www.renesas.com/en/document/mas/sh-4-software-manual?r=1055166)
- [Sega Dreamcast hardware specification outline](https://segaretro.org/images/8/8b/Dreamcast_Hardware_Specification_Outline.pdf)

The license and manufacturer documents are evidence references only; this research did not acquire protected SDKs, copy code, or admit a third-party binary.
