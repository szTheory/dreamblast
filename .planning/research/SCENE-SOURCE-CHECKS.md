# Independent source checks and scope decisions for scene synthesis

The parent independently fetched pinned KallistiOS source through GitHub after
raw fetches for a nonexistent maple.c path failed. At upstream revision
38aeee7e9b4e9ad764c4f82a287edee8d228b355, maple_queue.c explicitly emits descriptor
word0 as payload length OR port<<16, word1 as physical receive-buffer address,
word2 as command/destination/source/payload-length bytes, and the final marker in
bit31. The source constructs the exact single-packet descriptor needed here:
https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/maple/maple_queue.c

Controller source sets send_buf[0] to MAPLE_FUNC_CONTROLLER and checks that value
on received data. The pinned maple.h defines it as0x01000000. Thus the SH-4
little-endian guest RAM/DMA word is0x01000000 (wire bytes00 00 00 01), not0x00000001.
The earlier input/audio note's protocol integer must not become a wrong guest
word. Source:
https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/maple/controller.c
https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/maple.h

Parent checked the pinned PVR header: P2 register base0xa05f8000 and framebuffer
configuration0x44/0x48, start0x50, size0x5c match the video research. No copied code.
Yamaha manufacturer AICA manual was independently opened at its public mirror:
https://manuals.plus/m/d260f79355dbff7664bdab58c9b8c9bc4b04fa272fdfc7c933ea28a47a167836.pdf
It distinguishes key-on execution from stored key state, pitch0/source rate,
direct send from DSP mix, full direct gain15, master volume and PCM16/8. Its
attack table effective rate62/63 has zero attack time; general envelope/filter/DSP
behavior is not thereby implemented. PDF screenshots were attempted; the tool's
page23 fetch failed, so cross-check register diagrams before coding uncertainbits.
Renesas SH-4 software manual is live and independently opened:
https://www.renesas.com/en/document/mas/sh-4-software-manual

## Candidate honest scope to adjudicate

Use the documented device register/data paths but keep timing qualification
explicit. No source establishes CPU-retirement-to-device-clock timing. A credible
first scene can keep CPU work db_run, framebuffer snapshots and bounded AICA
sample-time advancement as separate public operations. The host coordinates
fixed reproducible input/CPU/sample quanta as a declared presentation policy,
without describing those quanta as Dreamcast cycles/VBlank/frame timing. Input
is latched only for guest Maple polls; no host-made scene pixels or host oscillator.
An integrated accurate console scheduler is future work. Decide whether this
meets the selected original interactive-scene outcome honestly, rather than
inventing a clock ratio to force an integrated frame API.

Bound Maple to exactly one well-formed final portA/unit0 GETCOND descriptor.
Preflight the full request and response range before mutation; reject unsupported
commands/descriptor shapes with explicit guest device stops instead of inventing
unverified general bus errors. Atomic immediate completion may be declared as the
profile approximation, not a hardware DMA duration/interrupt claim.

AICA can be a strict slot0 PCM16, unity pitch, direct DAC full gain/centerpan,
fastest attack/constant sustain, looping original samples path. Unsupported
pitch/format/envelope/DSP/slots should stop or make output refuse explicitly;
never silently play a supported-looking sound for an unimplemented mode.
