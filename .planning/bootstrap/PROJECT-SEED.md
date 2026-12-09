# Project idea: Dreamblast

## Owner direction and North Star

Build **Dreamblast**, a high-quality Sega Dreamcast emulator. The name and
project are selected. Prefer portable C for emulator/core implementation;
choose edition and toolchain from evidence, reopening Rust/C++ only for a
concrete requirement. Carry forward the established autonomous emulator
workflow in AUTONOMY.md. This seed is research input, not frozen requirements,
a stable API/ABI, a selected dependency, license or first milestone.

Aim for faithful, performant, useful Dreamcast play through one deterministic
machine and clear host/core boundaries. Grow from independently verifiable
slices toward playable rights-cleared software, then broader compatibility
and measured performance. Keep a clean native API and evaluate LibFuturo from
the initial architecture work. Strong evidence should serve playable outcomes.
Established Dreamcast emulators exist; identify concrete adopter value instead
of claiming a vacant market. Name selection is not trademark clearance.

## Discover and select explicit profiles

Retail Sega Dreamcast is the baseline. NAOMI, NAOMI 2 and Atomiswave are
adjacent arcade platforms with distinct hardware/firmware/I/O/media; their
support in another emulator does not put them in this project's first scope.
Research and decide:

- Retail model/board, firmware and flash identity, region and boot behavior;
  TV timing, interlace/progressive output and cable/VGA mode separately.
- SH-4 integer/FPU state, rounding and exceptional values, delay slots,
  exceptions, MMU/cache/store queues, DMA, timers and memory aliases. Portable
  C does not imply host float operations automatically match guest behavior.
- Holly/PowerVR2 tile-accelerator submission, geometry/textures, rendering,
  scanout, DMA/interrupt ordering and observability. Compare software reference
  rendering and accelerated backends before choosing the initial route.
- AICA audio, ARM-side execution, sample/DSP behavior, shared-memory transfers,
  CD-DA and exact scheduling. Document what a narrow audio proof leaves out.
- Boot strategies: authored direct-load diagnostic versus source-built homebrew
  runtime versus firmware boot. Each proves a different boundary; a diagnostic
  loaded into RAM is not BIOS or disc-boot qualification. BIOS HLE and original
  boot ROM use are alternatives to investigate, not selected shortcuts.
- GD-ROM drive command/status behavior, TOC, density/session/track layout,
  logical addressing, sector sizes, audio and error/completion timing; container
  and boot loader choices (GDI, CDI, CHD or other formats) remain explicit.
  Disc swapping and multi-disc identity need their own semantics.
- Maple bus topology, pads with analog stick/triggers and digital buttons,
  connected ports/units, VMUs, rumble and other peripherals. Distinguish VMU
  memory-card storage, LCD output and standalone VMU execution. Keyboard,
  mouse, gun, microphone, network/modem/BBA and unusual controllers are separate
  future qualifications, not automatic first-milestone requirements.
- Console flash/configuration/RTC versus per-VMU persistent storage; injected
  deterministic time; host durability and machine snapshot identity/recovery.
- Native API, headless runner, installed consumer, initial host and supported
  build matrix; dependency budget; truthful LibFuturo fit and optional libretro
  bridging without weakening the native contract.
- Fixture source and rights, independent expected results, security bounds,
  performance goals, license, visibility, publication and release/version policy.

Keep deferred capabilities visible with promotion evidence. Do not silently
turn all the topics above into first-milestone acceptance requirements.

## Candidate delivery sequence for GSD to evaluate

Consider a named retail profile and explicit clean direct-load boot state,
an authored SH-4 guest diagnostic, bounded headless execution and semantic
memory/mailbox assertions through a public API and independent installed
consumer. Add wrong-result and no-progress controls. Expand that proof to real
input-driven video/audio, source-built homebrew and actual media/boot behavior,
with separately named scope and evidence. A CPU-only or framebuffer test
proves no general 3D, sound, disc or commercial-game compatibility.

This sequence is a proposal, not a selected first milestone. Compare it with a
small source-built homebrew vertical slice and a firmware-first route. Explain
prerequisites and observable end-user/developer benefit, and preserve a useful
playable journey in the rolling roadmap.

## Core, host and LibFuturo

The machine owns guest behavior; host wall clocks, files, physical input,
presentation and durable writes stay outside it. Define content/profile and
buffer ownership, bounded advancement and overshoot, analog sampling/device
identity, raw video/audio, media request/completion timing, reset/eject/replace,
save import/export and refused-operation postconditions before freezing API.
A disc source can be a portable helper or host adapter; choose its placement
and deterministic completion policy from actual requirements.

The 2026-11-09 LibFuturo contract review found opaque instances, profile-defined
bounded execution, caller-owned output buffers, persistence and optional
snapshots. It has no Dreamcast profile; input is a button mask without analog
fields; load consumes a contiguous content span with no general sector-source,
eject/swap interface; current time units are synthetic steps, frames and a
NES-specific tick. Map these honestly to Dreamcast before selecting adoption
or narrowly proposing shared changes. Do not relabel Dreamcast time as NES time,
lose analog controls or flatten disc semantics just to make an adapter compile.
Recheck the current contract before relying on this dated observation.

## Evidence and workflow

EMULATOR-DNA.md supplies source links, known oracle limitations and verification
recommendations. Recheck material claims independently and report conflicts.
Follow AUTONOMY.md for automated checks, fixture provenance, milestone research,
rolling roadmap and exact-artifact releases. Scope/API, license, visibility,
release channel, protected content, physical tests and paid services remain
subject to their real decisions/authority. No private reference corpus is needed
to build, test or understand this project.
