# Dreamblast engineering research

Dated input, 2026-11-09. Hardware facts, external project claims, local code
observations and recommendations are separated below. No Dreamcast emulator,
diagnostic, game, firmware, media, hardware or sibling build/test was run.
Recheck mutable references and exact terms before making requirements or claims.

## Public primary sources and their limits

| Source | Useful evidence and limit |
|---|---|
| [Renesas SH7750/SH7750S/SH7750R hardware manual, Rev. 7.02](https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware?r=1055161) | Manufacturer CPU-family reference for MMU, exceptions, FPU, caches, store queues, DMA and timers. Select the actual Dreamcast CPU variant and applicable errata; this does not specify the whole console. |
| [KallistiOS project](https://github.com/KallistiOS/KallistiOS) | Independently developed Dreamcast SDK/runtime and cross-toolchain/fixture lead. It is guest software, not an emulator or hardware oracle. Pin revision and inspect component/example/assets terms before fixture admission. |
| [KOS PowerVR API](https://kos-docs.dreamcast.wiki/group__pvr.html) | Driver interfaces for geometry, lists, DMA, textures and scene submission expose useful subsystem seams. Host rendering equivalence needs separate evidence. |
| [KOS audio driver](https://kos-docs.dreamcast.wiki/group__audio__driver.html) | SH-4/AICA queues, sound RAM and ARM program loading show distinct sound execution and transfer boundaries. A driver contract is not a complete AICA/DSP specification. |
| [KOS GD-ROM API](https://kos-docs.dreamcast.wiki/group__gdrom.html) | TOC high-density selection, sector sizes, streaming, status, subcode and CD-DA operations show why a flat executable load cannot represent drive behavior. Pin underlying source for exact semantics. |
| [KOS Maple API](https://kos-docs.dreamcast.wiki/group__maple.html) and [controller state](https://kos-docs.dreamcast.wiki/structcont__state__t.html) | Port/unit topology and controller fields distinguish digital buttons, analog axes and triggers. SDK normalized values are not automatically the on-wire packet representation. Capabilities determine which fields a device uses. |
| [SingleStepTests/sh4 README](https://github.com/SingleStepTests/sh4/blob/main/README.md) | Emulator-generated CPU vectors from Reicast; explicitly omit PREF/MACL/MACH under the documented format and reproduce interpreter bugs/host FPU differences. Useful differential regression lead, not independent hardware truth. Recheck the pinned format, access-width/expected-value handling and exact fixture rights. |
| [Flycast](https://github.com/flyinghead/flycast) and [test sources](https://github.com/flyinghead/flycast/tree/master/tests) | Established multiplatform Dreamcast/arcade implementation and test prior art. Project identifies GPL-2.0 licensing; inspect exact files/submodules before any reuse. Neither source availability nor matching its outputs establishes an independent hardware oracle or rights to its test media. |

These were bounded web/document/source reads, not full manual or emulator code
audits. A Sega-authored hardware-outline PDF was discoverable at
https://segaretro.org/images/8/8b/Dreamcast_Hardware_Specification_Outline.pdf
but returned HTTP 403 during this review; it remains an unread lead and is not
relied upon for detailed console facts. No protected SDK files were acquired.

## Hardware and boot research priorities

**Synthesis to investigate:** SH-4 CPU/FPU, Holly/PowerVR graphics, AICA/ARM
sound, GD-ROM and Maple need a coherent event scheduler, not independent
subsystems paced by the host. Establish clock relationships and observable
interrupt/DMA ordering from selected public references and diagnostics. Region,
firmware/configuration, TV rate and VGA/cable mode are separate profile axes.

CPU work must cover access width/alignment, delayed control flow, exception
state, privileged/MMU paths, cache/store queues and guest floating point. A
host C cast, fused multiply-add, fast-math flag, NaN handling or denormal policy
can change guest results. A small portable interpreter is a candidate reference;
JIT/dynarec and host acceleration are later measured options, not prerequisites.
Compare software reference rendering with GPU acceleration for portability,
headless CI, transparency/order accuracy, readbacks, reproducibility and cost.
Bit-identical host-GPU frames across drivers cannot be assumed.

Keep direct-loaded diagnostics, KOS-linked homebrew and firmware/disc boot as
separate named profiles. Document initialized registers/RAM/device state and
any HLE services. Later Windows CE titles may require additional SH-4/MMU and
runtime behavior; do not conflate console software using Windows CE with a
Windows/PC-game runtime project. No title compatibility or Windows CE coverage
was evaluated here. Retail Dreamcast and adjacent arcade machines remain
separate scope choices.

## Media, device and persistence seams

**Recommendation:** model disc layout/sector delivery and emulated drive
completion explicitly. Container parsing, compression and host reads belong
behind a bounded interface. Decide addressing origin, track/session identity,
raw versus cooked sectors, short/missing reads, TOC and audio behavior from
the chosen profile. GDI/CDI/CHD are format candidates, not synonymous images or
a selected support list. Disc replacement needs explicit pending-I/O,
identity, reset and refusal rules. Bound offsets/counts, arithmetic, path
resolution and resource use; reject malformed/missing tracks without silently
changing the session or opening arbitrary sibling files.

Define logical pad axes/triggers and guest sampling, Maple port/unit topology,
VMU storage/LCD outputs and any rumble events separately from physical device
mapping. A memory-card import is not standalone VMU CPU emulation. Console
flash/RTC and per-VMU media have different identity and durability semantics.
Snapshots must include all necessary scheduler/device/pending-output state;
host persistence receipts and wall-clock telemetry are not rewound with it.

## Dated LibFuturo source observation

The inspected experimental C source contract has opaque instances, profiles,
load/reset, bounded advancement, caller-owned A/V buffers, media copy/import
and optional opaque snapshots. It is neither a stable binary ABI nor a sandbox.
Its header presently exposes a uint32 button mask, a contiguous load span,
RGB24/gray/indexed software frames, native S16 audio and synthetic/frame/NES-tick
time units. No Dreamcast profile, analog fields or general disc-source/eject/swap
operation was found. Persistence and snapshots are profile-specific; existing
NES/Muhtari results do not qualify Dreamcast or any browser route for it.

**Recommendation:** compare actual Dreamcast input topology, media requests,
video formats/cadence, audio cadence, VMU identity and snapshot compatibility
with the current contract during initial API work. Keep a truthful native API;
prove a narrowly mapped adapter through an independent installed consumer
before proposing shared changes. Read current LibFuturo-owned public contract
and header at implementation time; no dependency or ABI is accepted by this note.

## Reusable lessons from current emulator work

A focused read of sibling project state, API/contract, tests and workflows
informs these recommendations. Current project-owned records supersede old
setup packs. This guide carries technical lessons without depending on their
private planning histories or copying their hardware facts, stop conditions,
licenses, API signatures or performance budgets.

- One deterministic machine serves runner and host adapters. Define ownership,
  lifecycle, timing, logical input, output validity and error postconditions
  before exposing a contract.
- Distinguish source-tree calls from installed and relocated consumers. Test
  package dependency identity and stale/foreign installations, not only linkage.
- Bind results to exact build/profile/content/input and expected-result source.
  Use fresh state and semantic predicates alongside separate video/audio hashes.
- Preserve wrong-result, no-progress, timeout and harness-error controls. Verify
  that required tests actually ran; a skipped or empty suite cannot turn green.
- A CPU-vector milestone is not playable 3D proof; current early PS1 work is
  useful diagnostic/harness experience, not a mature 3D/media implementation.
- Avoid accumulating thousands of redundant checks or copying expensive CI
  matrices. Measure slow jobs and repeated setup; retain every distinct fault
  class while reducing duplicate work. Broad scheduling limits are not portable
  requirements for this project.
- Qualify exact artifacts and rights before release. Separate planning milestone
  labels from package versions, and local test reports from hosted acceptance.

## Suggested automated evidence ladder

| Layer | Observable proof | Negative control / limit |
|---|---|---|
| API/parser | Two isolated instances, bounded load/run, explicit refusal, malformed executable/media/save handling | Failed load preserves session; short buffers and overflowing ranges refuse before mutation |
| CPU/device | Authored instruction/exception tests, expected registers/memory/interrupt order, pinned differential vectors where admitted | Wrong expected value, access width or timing must fail; emulator-generated vectors retain shared-bug limits |
| Headless guest | Rights-clean source-built guest with mailbox progress, fixed timed input, bounded exit | Infinite/no-progress guest, missing record and crash must fail distinctly |
| Raw A/V | Defined framebuffer geometry and semantic pixels; audio sample/event counts and known signal | Stale/empty frame, silence when a signal is required, wrong pitch/count; raw output is separate from presentation |
| Media/boot/VMU | Track/status/completion behavior, named boot path, save write then fresh-process guest read | Missing sector/track, wrong profile/card identity, truncated import, failed durable write |
| Installed consumer | Public headers and installed package used outside source/build trees, then relocated | Wrong dependency/build or source-tree fallback must be detected |
| Playable path | Admitted homebrew with input-driven scene, sound and continuation through selected host | Repeat fixed interaction from clean state; no broad commercial or hardware claim |

Pin fixtures and build tools; distinguish code, fonts, sound, artwork, embedded
boot material and generated binary rights. KOS examples and SH-4 vectors are
leads pending artifact-level review, not admitted fixtures. Prefer original
small diagnostics for the first proof. Use sanitizer/fuzz/parser checks when
there is real untrusted parsing and meaningful assertions. Keep one fast local
command matching required CI; use broader matrices/fuzzing only for distinct
failure classes. Revisit the expensive path after each CI run and milestone.

## Initial choices still open

Specific machine/boot/media/peripheral profiles; C edition/build matrix; CPU
and renderer strategy; native API and LibFuturo adoption; fixtures; initial
playable host; license/visibility/publication/release channel; first milestone.
GSD must independently check this input, flag stale/conflicting claims and
turn the selected outcome into an observable roadmap. No choice is accepted
merely because it appears as a recommendation in this research guide.
