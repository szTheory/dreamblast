# Phase 6 AICA PCM16 Decision

**Scope:** Minimum honest, guest-programmed AICA audio for AUDIO-01. This is a
slot-0 PCM16 path, not an AICA compatibility claim. No hardware run or copied
code was used.

## Decision

Support one active slot (slot 0), signed PCM16 from guest AICA RAM, source-rate
pitch, direct DAC output, centered stereo, and a fixed unity envelope/filter
tuple. Keep the API's bounded audio-sample advancement independent from SH-4
retirements. Return raw stereo PCM; the host owns pacing and playback.

Allow either one-shot (`LPCTL=0`) or forward loop (`LPCTL=1`) with validated
`LSA < LEA`. Treat the sample interval as half-open: one-shot outputs indices
`0..LEA-1`, then becomes silent; a forward loop wraps from `LEA` to `LSA`.
Yamaha defines both addresses as sample counts from `SA`; PCM16 counts words,
so each count is one signed 16-bit sample. Its text says non-loop processing
ends when `LEA` is reached. Pinned KOS passes loop end as a length, while MAME
wraps/stops on `>= LEA`; that cross-check supports the half-open reading but is
not an accuracy oracle.

## Supported slot-0 tuple

| Register / field | Required value | Meaning |
|---|---:|---|
| `+0x00` control | `SSCTL=0`, `PCMS=0`, `KYONB=1` on key-on; `KYONEX=1` strobe | Local sound RAM, signed 16-bit PCM, start slot. Bits 14/15 are KYONB/KYONEX. |
| `+0x04` SA low; `+0x00` SA high | Guest RAM byte address; SA must be even | Manual requires even SA for PCM16. Preflight `[SA, SA + 2*LEA)` in the 2 MiB AICA RAM. |
| `+0x08` LSA; `+0x0C` LEA | `LSA=0`; `1 <= LEA <= available_sample_count` for one-shot. For loops, `0 <= LSA < LEA <= available_sample_count`. | Offsets are in PCM16 samples/words from SA, not bytes. `LPCTL` chooses one-shot or forward loop. |
| `+0x18` OCT/FNS | `OCT=0`, `FNS=0` (`0x0000`) | Yamaha says this matches source sampling rate. Reject other pitch/LFO settings. |
| `+0x10` envelope | `D2R=0`, `D1R=0`, `AR=31` (`0x001F`) | With OCT/FNS zero and no key-rate scaling, AR effective rate is 62; Yamaha's attack table gives 0.0 ms. Zero D1R/D2R hold full level. |
| `+0x14` envelope | `LPSLNK=0`, `KRS=0xF`, `DL=0`, `RR=31` (`0x3C1F`) | KRS `F` disables key-rate scaling; RR 31 is only used on key-off. Reject any different envelope tuple. |
| `+0x20` TL/ISEL per Yamaha map | `TL=0`, `ISEL=0` | TL=0 means no attenuation; it is not the direct-DAC send field. Keep nonzero TL unsupported. See address discrepancy below. |
| `+0x24` IMXL/DISDL/DIPAN | `IMXL=0`, `DISDL=0xF`, `DIPAN=0` (`0x00000F00`) | No DSP mix send; direct DAC send is 0 dB; pan code 0 yields 0 dB to both channels. |
| `+0x28` Q; `+0x2C..+0x3C` FLV0..4 | `Q=4`, each `FLV=0x1FFF` | Yamaha documents this tuple as filter-through. There is no separate filter-bypass bit in its field list. |
| Common `+0x2800` | `MONO=0`, `MVOL=0xF` (0 dB) | Keep pan valid and master DAC volume at 0 dB. Ignore unrelated common bits. |

All other slots, PCM8/ADPCM/noise, DSP send/effects, nonzero TL, LFO,
non-unity pitch, alternate envelope/filter values, and key-off/retrigger
behavior beyond the stated key-on strobe are unsupported. Reject a request or
stop the guest explicitly before sample output; do not substitute host sound.

The Yamaha slot register map places TL/ISEL at `+0x20` and IMXL/DISDL/DIPAN at
`+0x24`; it describes TL as attenuation applied through the envelope. Its
mixer table assigns `F` to 0 dB for DISDL/MVOL and `0` pan to 0 dB on both
channels. The manual's filter-through tuple is `Q=4H`, `FLV*=1FFFH`. Sources:
[Yamaha AICA FQ8005 User's Manual, Ver. 1.00, register map pp. 6–7 and field
descriptions pp. 8–13, 28–29](https://manuals.plus/m/d260f79355dbff7664bdab58c9b8c9bc4b04fa272fdfc7c933ea28a47a167836.pdf).

Pinned KOS revision `38aeee7e9b4e9ad764c4f82a287edee8d228b355` confirms the
slot stride and key-on register path, PCM16/SA/LSA/LEA/pitch fields, byte
`+0x24` pan + `+0x25` DISDL, and common `+0x2800` MVOL write. Its
[`aica.c`](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/sound/arm/aica.c)
uses a direct-send value of `F`, center pan code `0`, pitch formula
`44100*2^OCT*(1+FNS/1024)`, and writes `KYONEX|KYONB` together. Its comment says
`+0x28=0x24` turns off the LPF, but it does not set the Yamaha-documented
`FLV*=1FFF` values; do not use that comment as the filter oracle.

## Address discrepancy and remaining unknown

Yamaha's table labels `TL[7:0]` at `+0x20`, while the pinned KOS driver writes
the calculated TL byte at `+0x29`; MAME's source independently decodes TL from
the high byte at `+0x28`. KOS and MAME are not hardware-accuracy oracles, and
the available manual text does not resolve this conflict. It does not block a
zero-TL-only profile if the implementation requires zero at `+0x20` and at
the candidate TL high byte `+0x29`. It blocks any nonzero TL support, which
remains explicitly refused. Do not silently choose KOS/MAME's address over
Yamaha's diagram.

Another limit: the Yamaha description and MAME's `>= LEA` path support a
half-open boundary, but only hardware testing could establish complete sample
fetch/interpolation edge behavior. Restrict pitch to exact unity (`OCT=FNS=0`)
so fractional interpolation is not part of the supported contract. KOS's
direct driver source is a useful register-write example, not the expected
sample oracle.

Cross-checks: [pinned KOS `aica.h`](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/sound/arm/aica.h),
[pinned KOS `aica_comm.h`](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/sound/aica_comm.h),
[MAME AICA field and sample logic](https://github.com/mamedev/mame/blob/master/src/devices/sound/aica.cpp).
MAME is a secondary implementation check only.

## Independent oracle and controls

For one-shot: write original samples at `SA=0x100`:
`[-32768, -1, 0, 1, 12345, -12345, 32767]`; set `LSA=0`, `LEA=7`,
`LPCTL=0`, then advance 7 output frames. Expected output is each listed value
duplicated to left/right, in order; the next frame is `(0,0)`. This literal
oracle follows unity pitch, unity gain, center pan and filter-through settings;
it is not a hardware measurement.

For loop boundary: write `[100, 200, 300, 400, 500, 600]`; set `LSA=2`,
`LEA=5`, `LPCTL=1`. Expected mono-source sequence is
`100, 200, 300, 400, 500, 300, 400, 500, ...`, duplicated to stereo. This
distinguishes inclusive/exclusive end and loop-start behavior.

Negative controls: odd SA; PCM8 selector; nonzero OCT/FNS or LFO; unsupported
AR/KRS/decay values; nonzero TL; wrong direct send/master/pan; wrong filter
tuple; other active slot; `LSA >= LEA`; LEA beyond RAM; missing key-on; output
capacity too small. A refused advance must preserve caller output and sample
position; invalid setup must not emit plausible samples.

## Alternatives

| Option | Pros | Cons | Complexity | Recommendation |
|---|---|---|---|---|
| One-shot only (`LPCTL=0`, `LSA=0`, bounded `LEA`) | Smallest state machine and oracle; enough for input-triggered scene cues | Cannot provide a sustained loop; key-off behavior remains outside scope | 1 slot + sample cursor; risk: exclusive end and slot completion | Rec if the scene only needs finite cues |
| One-shot plus forward loop (`LPCTL=1`, fixed `LSA<LEA`) | Still a small state machine; supports sustained scene sound; boundary has a literal repeating oracle | Adds wrap/remainder state and loop tests | 1 slot + bounded wrap arithmetic; risk: incorrect LEA/LSA edge | Rec if scene needs a looped sound bed; keep all other loop modes unsupported |

**Rationale:** Use the shared strict tuple with one-shot and, if the scene uses
it, the manufacturer-documented forward loop. This meets AUDIO-01 with guest
RAM as the only sample source and gives TIME-01 a separate caller-owned sample
unit. Freeze all gains at unity and TL at zero so the sample oracle is literal;
leave nonzero TL unavailable until the manual/driver address conflict is
resolved from authoritative evidence.
