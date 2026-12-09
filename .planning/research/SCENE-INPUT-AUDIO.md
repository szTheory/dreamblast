# Scene Input and Audio Research

**Scope:** Minimum honest guest-driven controller and audio path for the first Dreamblast scene. This is not a full-console coverage proposal.

**Researched:** 2026-11-09  
**Confidence:** MEDIUM — manufacturer documentation is available through public mirrors and cross-checks with upstream KallistiOS; the Maple DMA descriptor’s complete bit layout remains unresolved in the accessible sources.

## Follow-up status (2026-11-10)

The selected Maple descriptor and guest-word byte order are resolved in
SCENE-SOURCE-CHECKS.md and PHASE6-MAPLE-DECISION.md. The request function in SH-4
little-endian RAM is0x01000000, bytes00 00 00 01. The earlier open descriptor gate
and protocol-integer wording below are historical research, not current blockers.
PHASE6-AICA-DECISION.md provides the selected zero-TL/filter-through PCM tuple and
explicitly defers nonzero attenuation because sources disagree on its location.

## Recommendation

Use the actual Maple DMA transaction path for the guest’s controller poll, and a real AICA PCM slot for guest-programmed sound. The host API supplies logical controller state and receives raw stereo PCM; it does not invent a guest-visible input register or generate an unrelated host oscillator.

Bound the first slice to one standard controller on port A/unit 0 and one signed PCM16 AICA slot using local AICA RAM and direct-to-DAC output. A scene can then be independently checked against expected Maple response bytes and expected PCM samples. Do not claim cycle accuracy: the current SH-4 instruction retirement budget is a work bound, not elapsed machine time.

## Maple input findings

Sega’s system architecture guide names the Maple registers at bus addresses `0x005F6C04` (SB_MDSTAR, DMA table), `0x005F6C10` (SB_MDTSEL, trigger selection), `0x005F6C14` (SB_MDEN, enable), and `0x005F6C18` (SB_MDST, start/status). KallistiOS exposes the SH-4 alias base `0xA05F6C00` with the same offsets, and `0xA05F6C80` for bus speed. Sega’s example table has one three-word descriptor per port, shows port encoding in bits 17:16 and the final-entry marker in bit 31, and gives example result-buffer addresses. [Sega Dreamcast/Dev.Box System Architecture, Maple section](https://segaretro.org/images/7/78/DreamcastDevBoxSystemArchitecture.pdf) · [KallistiOS `maple.h`, pinned at `38aeee7e9b4e9ad764c4f82a287edee8d228b355`](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/maple.h)

For the pad transaction, send Maple GETCOND (`0x09`) to address `0x20`, with one payload word containing controller function `0x00000001`. The normal response is Data Transfer (`0x08`), followed by the function word and eight condition bytes. Do not confuse this function identifier with the `0x01000000` controller function *mask* used in device-info data. [Maple Bus protocol notes](https://dreamcast.wiki/Maple_bus) · [Marcus Comstedt, Maple Bus](https://mc.pp.se/dc/maplebus.html)

The Sega standard controller condition bytes are:

| Byte | Fields and wire semantics |
|---|---|
| 0 | Active-low: right bit 7, left 6, down 5, up 4, Start 3, A 2, B 1; bit 0 fixed 1. |
| 1 | X bit 2 and Y bit 1 active-low; other documented bits fixed 1. |
| 2–3 | Analog triggers, 0–255. |
| 4–5 | Analog X/Y, centered at `0x80`, range 0–255. |
| 6–7 | Fixed `0x80`. |

The KallistiOS normalized controller API uses pressed-as-1 and centered-at-0 values; that is a host/SDK representation, not the raw Maple wire encoding. The scene fixture should make this conversion explicit. C/Z fields in the broader KOS structure are not standard pad condition bits in Sega’s response layout. [Sega Maple Bus 1.0 Controller specification](https://segaretro.org/images/0/0e/01_sdhwr100e.pdf) · [KallistiOS controller header, pinned revision](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/maple/controller.h)

**Evidence limit:** Sega’s public example is enough to establish the register path and demonstrate descriptor fields, but not enough to implement a general descriptor parser safely: its printed table does not document every low descriptor bit, and the public KOS header documents Maple frames/registers rather than the hardware DMA descriptor packing. The community protocol page labels LAST/PORT/GUN/LENGTH but the accessible text does not expose every bit position. Before implementation, pin a public upstream driver/source passage or another primary reference for the complete descriptor packing and DMA result/error writeback. Keep this bounded to one command and controller; do not substitute a fabricated input register to avoid the gap.

## AICA PCM findings

The Yamaha AICA manual documents signed linear PCM8/PCM16, 64 slots, sample/loop addresses, pitch, envelope, per-slot level and pan. Each slot has `0x80`-byte stride. The SH-4-visible register window is `0xA0700000`; slot 0 begins there. AICA sound RAM is separately visible at `0xA0800000`. Relevant slot fields include control at `+0x00` (`KYONEX` bit 15, `KYONB` bit 14, `SSCTL` bit 10, `LPCTL` bit 9, PCM format bits 8:7, sample-address high bits 6:0), sample address low at `+0x04`, loop start/end at `+0x08/+0x0C`, pitch (`OCT`/`FNS`) at `+0x18`, input/total-level fields at `+0x20`, and direct level/pan at `+0x24` (`DISDL` bits 11:8, `DIPAN` bits 4:0). Use the Yamaha register descriptions as the definition; MAME’s public AICA implementation is a useful cross-check, not a hardware oracle. [Yamaha AICA (FQ8005) Sound-block User’s Manual](https://manuals.plus/m/d260f79355dbff7664bdab58c9b8c9bc4b04fa272fdfc7c933ea28a47a167836.pdf) · [Linux SH AICA driver, address-map cross-check](https://github.com/torvalds/linux/blob/master/sound/sh/aica.c) · [MAME AICA field definitions](https://github.com/mamedev/mame/blob/master/src/devices/sound/aica.cpp)

The direct-to-DAC route is selected by `DISDL`; `IMXL` instead sends slot output into the DSP mix path. That makes a narrow, guest-visible PCM implementation possible without inventing a host tone and without claiming to emulate the AICA ARM processor or DSP. The Sega architecture document lists 44.1 kHz PCM capability; it does not supply a mapping from SH-4 retired instructions to sound samples. [Sega Dreamcast/Dev.Box System Architecture, AICA section](https://segaretro.org/images/7/78/DreamcastDevBoxSystemArchitecture.pdf)

For the first audio fixture, have original guest code write a deterministic signed PCM16 table into AICA RAM, configure one slot at documented unity pitch (`OCT=0`, `FNS=0`) with a simple checked envelope/direct level, then key it on. Begin centered pan and a known repeatable waveform; add loop boundaries, pan extremes, PCM8, or variable pitch only as separate semantic checks. Compare emitted host samples to independently calculated expected values or a separately authored oracle, not values generated by the AICA code under test. The direct sample route is sufficient to implement sound honestly within that stated subset; it is not evidence for full AICA compatibility.

## Scheduling and product boundary

Keep deterministic machine time distinct from SH-4 instruction-work limits. Introduce an explicit bounded guest-time advancement/scheduling unit before the scene depends on frame sampling or audio duration; produce audio at the documented output rate and use fixed event ordering. The available sources do not establish an exact SH-4-to-AICA clock ratio, so do not imply cycle-accurate timing or advance device time by equating it to retired instructions. The host owns physical-device mapping, wall-clock pacing, audio presentation, and raw PCM consumption; the guest-visible Maple/AICA behavior stays in the machine.

This slice needs no proprietary SDK or copied code: use original handwritten guest instructions/data and original expected results. Do not bundle Sega firmware, commercial game content, third-party samples, or KOS/MAME implementation code. Cite those projects as behavioral references only.

## Material open points for the implementation plan

1. Find and pin a public source that defines the full Maple DMA descriptor bit layout and completion/error writeback before implementing guest-programmable DMA. Until then, the exact input transaction cannot be specified completely from the reviewed public-source set.
2. Define the first guest-time advancement unit and deterministic input-sampling boundary. Do not derive either from instruction retirement or claim cycle accuracy.
3. Specify the smallest AICA envelope/key-on behavior that supports the fixture; verify exact register semantics against the Yamaha manual. Full ARM/DSP, non-PCM formats, effects, and general pitch behavior are out of this scene’s scope.

## Source notes

- Sega manuals above are mirrored public PDFs; use them as evidence summaries and do not copy their content into Dreamblast.
- The KallistiOS links are pinned to upstream revision `38aeee7e9b4e9ad764c4f82a287edee8d228b355` (2026-11-08). Its normalized APIs are software-layer evidence, not substitutes for raw hardware semantics.
- Confidence is MEDIUM because the input protocol and AICA PCM block are well described and cross-checked, while complete Maple DMA descriptor semantics and the SH-4/device-time relationship remain unproven here.
