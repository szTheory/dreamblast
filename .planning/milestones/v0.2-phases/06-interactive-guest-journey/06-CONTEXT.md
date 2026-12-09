# Phase 6: Interactive Guest Journey — Context

Gathered 2026-11-10. Auto-discussion complete; ready for planning.

<domain>
## Phase Boundary

Deliver INPUT-01, AUDIO-01, TIME-01, API-04 and GUEST-02: logical input reaches an
original guest through bounded Maple DMA, then guest VRAM/AICA programming yields
independently checked pixels and PCM. Host presentation remains Phase 7;
broader qualification and closeout remain Phase 8.
</domain>

<decisions>
## Implementation Decisions

### Interface, ownership and time

- **D-01:** Add separate input and PCM advancement calls with new structs. Preserve
  existing public layouts, db_run and snapshots. Move the experimental source API
  to revision 5, coordinating actual validators, benchmark, consumer and docs.
  Test otherwise valid revision-4/3, boolean and foreign records. This applies the
  existing revision policy; it does not introduce stable ABI or another approval.
- **D-02:** Copy logical input into a loaded scene instance: active-high standard
  button mask 0x06fe with named A/B/X/Y/Start/directions, unsigned 0–255 triggers
  and unsigned stick X/Y centered at 128. Reject unknown button bits. Submission
  alone changes no guest RAM, work, framebuffer or sample position. The guest
  observes the state only at its next supported GETCOND poll.
- **D-03:** Caller-owned audio is interleaved signed PCM16 little-endian, left/right,
  44100 sample frames/second, at most 4096 frames per call. Metadata identifies
  format, rate, channels, counts and sample position. Preflight arguments, capacity,
  configuration and counter limits before any mutation. Zero frames advance
  nothing; define zero-count metadata. CPU runs never advance audio; audio calls
  retire no instructions or change VRAM. Replay ordered operations deterministically.
  Host pacing is presentation policy, not cycles, VBlank or hardware synchronization.

### Selected real device paths

- **D-04:** Support exactly one final port A/unit 0 GETCOND descriptor: words
  0x80000001, physical receive address, 0x01002009, 0x01000000. Neutral response:
  08 00 20 03 00 00 00 01 ff ff 00 00 80 80 80 80. A alone changes byte 8 to fb;
  right trigger precedes left. Implement the selected MDSTAR/MDTSEL/MDEN/MDST
  aligned 32-bit registers. Physical DMA RAM 0x0c000000 maps bounded offsets into
  existing P1 RAM. Require table/receive 32-byte alignment, complete 16-byte spans,
  supported enable/software trigger and non-overlap. Copy the request locally,
  preflight everything, then commit response/status atomically. Completion is an
  immediate profile approximation, not hardware latency or IRQ. Unsupported
  packets/flags/commands/functions/ports/ranges stop the faulting guest store
  before partial RAM/device mutation, with an explicit reason and address.
- **D-05:** Add scene-only 2 MiB sound RAM at 0xa0800000 and selected slot-0 AICA
  registers at 0xa0700000. Samples come only from guest sound RAM/registers.
  Support PCM16, unity pitch, center pan, direct send full gain or zero/mute,
  master 15 and zero TL in both disputed locations. Manufacturer filter-through
  is Q=4, FLV0..4=0x1fff; fixed AR=31, D1R=D2R=0, KRS=15, LPSLNK=DL=0, RR=31.
  Exact fields are in PHASE6-AICA-DECISION.md. Nonzero attenuation is excluded
  because manual and software sources disagree on its location. Other slots,
  formats, pitch, filters, envelopes, LFO and DSP explicitly stop/refuse.
- **D-06:** Use half-open one-shot/forward-loop intervals [0, LEA), wrapping to
  LSA. Preflight even SA and the full 2*LEA span. A key-on strobe starts an inactive
  configured voice. General key-off/retrigger and active parameter changes remain
  unsupported unless the guest needs a precise source-backed rule. The guest may
  start one looping voice once and toggle only direct send 0/F. Inactive/muted
  audio is valid silence; scene success still requires the independently expected
  non-silent samples on the activated path. No hardware bit-exact claim is made.

### Original scene, lifecycle and verification

- **D-07:** A new original word-listed guest configures framebuffer/PCM, polls
  Maple and changes actual VRAM pixels and PCM output from A-button state. Add
  only needed TST/branch behavior. Use independent literal packet/pixel/sample
  oracles, then mutate each cause. No fabricated host pixels, oscillator or asset.
- **D-08:** Reset restores the copied accepted guest and clears device RAM/registers,
  input to neutral, voice and sample state. Keep refusal guarantees. Test copied
  buffers, two instances, destruction order, rejected replacement, capacity/limit
  refusals, malformed packets/voices and ordered replay including split/zero audio.
- **D-09:** Admit a separate original fixture/encoder/manifest. Preserve Phase 5
  and old CPU/mailbox pins unless actual fixture semantics change. Strict JSON
  duplicate/non-finite rejection and bounded read(max+1) precede hashing/decoding.
  Record exact source/recipe/binary/data/oracle and item rights: local use authorized,
  redistribution pending. Use standard C17/Python tools and no new dependency.
- **D-10:** Begin with a real red guest/device tracer. Require meaningful native
  device and interactive admission tests alongside all nine existing suites.
  Finish with sequential Release and isolated Clang Debug ASan/UBSan checks.
  When shared files evolve, the verifier uses fresh retained regression evidence
  and updates Phase 5's dated proof/fingerprint without reopening its discussion.

### Builder Discretion

Function names and bounded fixture organization are reversible implementation
choices. Prefer the existing core's clear bus/lifecycle seams. Small private
modules are justified only if they reduce actual coupling or implementation time;
avoid speculative refactoring. Include every actual core input in build identity.
Disjoint workers may help only with clear ownership and coherent integration;
workers must preserve others' edits and leave Git operations to one executor.
</decisions>

<canonical_refs>
- AGENTS.md and .planning/AUTONOMY.md
- .planning/PROJECT.md, .planning/ROADMAP.md, .planning/REQUIREMENTS.md
- .planning/LESSONS.md
- .planning/research/PHASE6-AICA-DECISION.md
- .planning/research/PHASE6-MAPLE-DECISION.md
- .planning/research/PHASE6-API-VERIFY.md
- .planning/research/SCENE-SOURCE-CHECKS.md
- .planning/research/SCENE-SUMMARY.md
- include/dreamblast/dreamblast.h and src/dreamblast.c
- .planning/phases/05-guest-framebuffer-journey/05-VERIFICATION.md
- tests/test_scene_framebuffer.c and tests/test_scene_fixture.py
- tools/encode_scene_fixture.py, tools/check.py, tools/verification.py, tools/measure.py
</canonical_refs>

## Fan-out and Adversarial Synthesis

Three specialist passes covered AICA fields/edges, Maple packets/input/safety and
API/replay/lifecycle/product/security/verification. Parent independently checked
Yamaha's filter-through and gain/pan statements. Zero TL avoids the remaining
attenuation-layout conflict. General filters, envelopes and clocks remain outside.

Selected real bounded devices over fabricated input or a host oscillator; separate
units over an invented clock ratio; revision 5 over redefining exact revision checks;
original fixtures over external toolchains; literal oracles over self-produced hashes.
Adversarial controls cover byte order, overlapping DMA, stale output, unsupported
modes, loop ends, partial refusal and missing guest polls. The API advisor repeated
an old descriptor gap; canonical pinned source checks resolved it, and its note was
corrected rather than treating stale research as a new blocker.

<deferred>
Native host/installed scene consumer: Phase 7. E2E, CI, measurement and fit: Phase 8.
Full Maple, AICA ARM/DSP, retail boot, 3D, hardware timing and publication excluded.
</deferred>
