# Phase 6 Maple input decision

## Recommendation

Implement one source-pinned port A/unit 0 controller GETCOND transaction through
the scene profile's Maple DMA registers. Treat completion as an explicit profile
approximation: the `MDST` write completes the whole supported request atomically
and immediately. Do not model a DMA duration, interrupt, vblank trigger, device
chain, or generic Maple error writeback.

| Option | Pros | Cons | Complexity | Recommendation |
|---|---|---|---|---|
| One exact Maple descriptor + GETCOND | Guest sees host input through the expected bus path, source-derived byte oracle, smallest useful emulator surface | Other commands and descriptor forms stop explicitly, immediate completion is not hardware timing | Scene RAM/MMIO/API plus guest fixture; Risk: DMA aliases and partial mutation | Rec if Phase 6 remains the selected original single-pad scene |
| General descriptor-chain / Maple engine | Could support more existing guest software without per-fixture descriptor limits | Requires broad parsing, device addressing, errors and completion behavior not qualified here | Bus parser, queues, device responses and error paths; Risk: attacker-controlled chains and false timing claims | Rec if later adoption evidence requires broader Maple software compatibility |
| Host input register or direct guest callback | Simple host API and low guest work | Guest bypasses Maple; cannot meet INPUT-01 or demonstrate Dreamcast input software path | Small core/API change; Risk: emulator product semantics become host-specific | Rec only for a non-emulation test harness |

## Packet and input contract

The source-checked P2 register addresses are MDSTAR0xa05f6c04,
MDTSEL0xa05f6c10, MDEN0xa05f6c14 and MDST0xa05f6c18. These match
MAPLE_BASE0xa05f6c00 plus offsets04/10/14/18 in the pinned KOSdc/maple.h.


KOS at pinned revision `38aeee7e9b4e9ad764c4f82a287edee8d228b355` emits a
single descriptor with `word0=0x80000001` (one payload word, port A, final),
`word1=<physical receive RAM address>`, and `word2=0x01002009` (GETCOND to
0x20 from host address 0). Its controller driver sends one function word,
`0x01000000`, stored little-endian as `00 00 00 01`. Do not use the distinct
`0x00000001` value from the earlier protocol summary.

The expected response is 16 bytes: header `08 00 20 03` (Data Transfer,
destination host 0, source port A/unit 0 at 0x20, three data words), followed by
function bytes `00 00 00 01`, then eight controller bytes. A neutral response is
`08 00 20 03 00 00 00 01 FF FF 00 00 80 80 80 80`. Pressing A alone changes
the condition bytes to `FB FF 00 00 80 80 80 80`. A test with asymmetric
trigger values must show right trigger then left trigger, not the reverse.

Expose a copied logical state, not raw Maple bytes:

```c
typedef struct db_scene_input {
    uint16_t pressed_buttons; /* standard pad mask only: 0x06fe */
    uint8_t right_trigger;     /* 0..255; 0 released */
    uint8_t left_trigger;      /* 0..255; 0 released */
    uint8_t stick_x, stick_y;  /* 0..255; center 128 */
} db_scene_input;
```

Name bits for A/B/X/Y, Start and the four directions. Reject unknown pressed
bits. At GETCOND, encode the button word as active-low `~pressed_buttons`,
little-endian; therefore every unsupported/reserved button bit stays 1. Encode
right trigger, left trigger, X and Y in that order; the standard controller's
unused last two axes are fixed at `0x80`. Start from released buttons, zero
triggers and centered axes. Input submission copies one complete state into the
instance; guest RAM changes only after a valid GETCOND start. A later submission
is visible at the next GETCOND, never through a host-side guest read.

## Bounds and guest slice

- Support only the fixture's `MDSTAR`, software-trigger `MDTSEL`, `MDEN` and
  `MDST` accesses. Map only physical `0x0C000000..0x0CFFFFFF` onto the same
  offsets in scene P1 RAM `0x8C000000..0x8CFFFFFF`; this is the one DMA mapping,
  not a general CPU alias. Sega's example uses `0x0C700000` for the command
  table and `0x0C800000` for the receive buffer.
- On start, copy the four request words locally; require aligned/in-range table
  access, exact one-final-descriptor fields, exact GETCOND header/function,
  32-byte-aligned in-range physical receive address, a complete 16-byte response
  span, and non-overlapping request/response spans. Check arithmetic before
  translating or copying. Build the full response locally, then write it once
  and mark immediate completion. No check may fail after the first write.
- Unsupported port, command, descriptor flags/count, function, alignment or
  range returns an explicit guest device stop before response RAM, DMA state or
  completion status changes. Do not walk arbitrary chains. Keep host API refusal
  (`DB_UNSUPPORTED`/invalid input) distinct from a guest stop.
- Author one original direct-load guest using the Phase 5 bounded explicit-word
  fixture pattern. It configures the known framebuffer, writes one obvious
  guest-VRAM indicator (or small tile) from the polled A-button state, writes a
  short PCM16 waveform to guest AICA RAM, and starts slot-0 direct output from
  guest register writes only when A is pressed. Add only SH-4 `TST Rm,Rn` for
  the active-low button bit; reuse existing `BF`, `DT`, loads, stores and
  immediate add/control-flow operations. No host-created pixel or sound.
- Keep input submission, retired-instruction work, framebuffer snapshot and
  sample advancement as separate instance operations. The host records/replays
  their order; advancing samples never retires instructions, and retired work
  never advances AICA time. This proves deterministic policy, not a console
  clock, vblank, DMA latency or A/V sync.

## Independent evidence and adversarial controls

Use literal packet bytes from the protocol/source mapping, a named VRAM offset
and exact pixel values, and a short independently derived PCM sample vector.
Record exact work waypoints from the guest word listing. Compare released vs A
pressed runs: response bytes differ in A's active-low bit, the actual guest pixel
changes, and AICA samples change only after guest key-on. Repeat the same ordered
API sequence on two instances and after reset. Bind source, bounded encoder,
recipe, generated digest, oracle provenance and per-item rights in the fixture
manifest; retain local-use-only / redistribution-pending policy and use no
external assets.

Negative controls: wrong port/command/function/length, non-final or chained
descriptor, bad address/alignment, overflow, request/response overlap, disabled
or unsupported trigger mode, unknown input bits, wrong response byte order,
mutated guest pixel/sample, missing input poll and reset/replacement refusal.
Assert exact guest stop and unchanged response/device/caller-output state for
each refusal. A valid-looking frame or sample alone does not prove guest origin.

**Rationale:** This profile already has a bounded direct-load scene, independent
guest-written framebuffer oracle, copied-image reset and explicit retired-work
unit. A single KOS-pinned GETCOND path adds meaningful host input while preserving
those boundaries; the exact response and raw input can be tested independently.
Immediate atomic completion and separate sample advancement keep the selected
scene replayable without inventing hardware timing. General Maple support is a
separate future requirement if actual software-adopter evidence asks for it.

## Public primary sources

- [KallistiOS pinned revision](https://github.com/KallistiOS/KallistiOS/commit/38aeee7e9b4e9ad764c4f82a287edee8d228b355): [`maple_queue.c`](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/maple/maple_queue.c), [`maple_utils.c`](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/maple/maple_utils.c), [`controller.c`](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/hardware/maple/controller.c), [`dc/maple.h`](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/maple.h), [`dc/maple/controller.h`](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/kernel/arch/dreamcast/include/dc/maple/controller.h). These qualify the selected software path, not physical DMA timing.
- [Sega Dreamcast/Dev.Box System Architecture, Maple DMA example](https://segaretro.org/images/7/78/DreamcastDevBoxSystemArchitecture.pdf): the four-word single packet, port A GETCOND header, physical command/receive addresses and source/destination address fields.
- [Sega Maple Bus 1.0 Dreamcast Controller specification, §4.1](https://segaretro.org/images/0/0e/01_sdhwr100e.pdf): eight condition bytes, active-low buttons, right/left analog trigger order, centered axes and fixed midpoint for unused axes.
