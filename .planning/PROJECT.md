# Dreamblast

## What This Is

Dreamblast is a Sega Dreamcast emulator growing toward accurate, useful,
performant play of rights-cleared software. Its deterministic C17 core now runs
original direct-load SH-4 guests, including original source-built C images (one paced
by a TMU0 timer interrupt, one by the progressive vblank interrupt), and unmodified
public-domain serial and video examples through API revision 7 of the installed SDK. Its integer instruction
coverage is judged against a hash-pinned third-party vector corpus (109 forms accounted for, none unjudged)
and a pinned GCC test archive; single-precision floating point (28 forms) is judged against a third-party vector corpus and runs in an original compiled float guest. It models SH-4
system state with TRAPA/RTE exception entry, a declared synthetic timer model and a
declared progressive Holly vblank model (SPG schedule, interrupt status, mask and
write-1-clear, 320x240 RGB565 and 640x480 RGB555 scan-out), and runs a controller-driven RGB565/PCM scene through an optional native macOS
host. Independent semantic and exact-artifact evidence explains this bounded
support. General game compatibility and full console/hardware accuracy remain
future qualification.

## Core Value

Run Dreamcast software faithfully through one deterministic machine with a clear,
usable host interface and evidence that explains its actual limits.

## Current Milestone: v0.9 Visible Result — PVR Test Card

**Goal:** Show the owner the emulator running, then add the cheapest genuinely new visible result: an
original test-card guest that writes a deterministic 320×240 RGB565 frame into scene VRAM and sets the
four modeled framebuffer registers, displayed by the existing native host and checked against an
independent oracle, with no Core change.

**Target features:**
- Owner-observed native scene host run at the current artifact, with fresh automated evidence
  (`window_visible`, exact RGB565 pixels, PCM callback consumption, reset, clean close) and a repeatable runbook.
- Original hand-written SH-4 word-listing test card (eight horizontal colour bars plus a nonzero
  last-pixel sentinel), admitted with source, encoder, digest and rights on the existing scene profile.
- Independent Python pattern oracle and full-frame byte comparison with named negative controls
  (wrong pixel, stride, `FB_ADDR`, truncated fill, refused register tuple, guest fault).
- New strict-descriptor host target for the test card; the existing 484-byte interactive guest and its
  evidence remain unchanged.
- Claim table, debt triage, exact-artifact qualification and local tag `v0.9`.

Not PVR/TA rendering, textures, scan-out, VBlank, frame rate, hardware accuracy, BIOS/disc/KOS, game
compatibility, audibility or physical pixels. Phases continue at 28. Selected 2026-12-10 by the owner
from the verified cross-project recommendation and a five-lens specialist fan-out.

**Phase 28 delivered (2026-12-10):** the existing native scene host ran at a fresh artifact with
`window_visible`, exact RGB565 pixels, 75 PCM callbacks / 15,852 consumed frames, reset ×4 and a clean
close; an original 142-word SH-4 test card (284 bytes, `source_revision` 38,405) writes the eight-bar
frame and the four registers, proved byte-for-byte against a frozen-spec oracle (`2b74b7d8…`) with
nine named negative controls; `dreamblast-testcard-host` displays it under a strict descriptor with
`reset_generation=1` and the provider frame equal to the oracle. No Core change (3,047/3,500; loader
333/350; API revision 8). Code review fixed 15 critical/warning findings; 11 Info findings are
deferred to Phase 29. Owner-observed run remains `pending owner observation`.

## Latest Completed Milestone: v0.8 Bounded ELF32 Loader

**Goal:** Load a built SH-4 ELF32 program as bounded, untrusted input into the deterministic machine, with a
named boot state and a cited ledger for every stub.

**Delivered (2026-12-10):** three phases (25-27), 17/17 requirements. A pure allocation-free ELF32
flattener with 25 refusal reasons, a 36-row deterministic corpus and three fixed sweeps; a
`dreamcast-direct-load-elf` boot profile with a 128 KiB retained image, a 17-row stub citation ledger
and installed/relocated ELF-vs-flat consumer equality; a 14-mutant loader lane; a 78-suite canonical
check (56 portable, 22 local-toolchain); debt triaged (2 fixed, 2 accepted, 9 deferred); exact-artifact
qualification at FINAL REF `459cc5a` with annotated local tag `v0.8`. The Core is 3,047 lines (stop
3,500); the loader is 333 lines (stop 350); API revision 8.

**Not qualified:** KOS, retail, BIOS, disc or hardware-accuracy support; the Linux translated
`holly_mutation_lane` bound remains deferred; the boot-field generality (WR-05) is deferred to the next
public-API change. The local tag is the milestone marker; nothing is published.

## Prior Completed Milestone: v0.7 Holly Interrupts and Progressive Vblank

**Goal:** Run a program that waits on the video frame: a deterministic progressive vblank
(SPG timing) raising Holly interrupts into the existing SH-4 exception path.

**Delivered (2026-12-05):** three phases (22-24), 17/17 requirements. Holly interrupt status (ISTNRM bits 3
and 4), IML2/4/6 masks and write-1-clear, delivered as INTEVT 0x320/0x360/0x3A0 through the existing exception
path; an SPG progressive schedule on a declared 27 MHz clock against a 200 MHz instruction clock with an
independent Python model; a video profile with named scan-out formats (320x240 RGB565, 640x480 RGB555) and a
refusal table for everything outside the slice (HBlank, interlace, PAL, other sources); an original compiled C
vblank guest through installed and relocated SDK consumers; a 45-mutant lane that kills every mutant; the
public-domain Comstedt `video.s` run under the video profile with a declared original font stand-in and declared
cable-port, cache-control, PREF and register-sequence rules (+47 Core lines); v0.6 debt triaged (1 fixed, 9
accepted, 5 deferred); a 73-suite check (52 portable, 21 local-toolchain) and exact-artifact qualification at
one final reference (Release, sanitizer, background-only native paced lane). The Core is 3,003 lines (stop
3,500); API revision 7 is additive (a second pixel format, a frame-size constant and a public video profile id).

**Not qualified:** hardware accuracy and console timing (the 27 MHz and 200 MHz ratio is declared; sources are
community-grade, sharing a reverse-engineering lineage, plus the Renesas manual), any real frame rate, HBlank,
interlace, PAL, ISTEXT/ISTERR sources, other Holly events, PVR/TA rendering, Maple vblank, NAOMI-class systems,
the Sega ROM font, BIOS/disc, native arm64 Linux, hosted CI, LaunchServices delivery, signing and notarization.
The one Linux portable run at the final reference executed 51 of 52 (`holly_mutation_lane` exceeded its
per-test bound under translation) and is not claimed as a pass. Carried debt: P18-WR-04, WR-08, WR-09, P19-IN-04,
the Linux translated-bound row, an alias-form consistency item and a few public-text corrections (see the audit
and the archive). The local tag is the milestone marker; nothing is published.

## Prior Completed Milestone: v0.6 Single-Precision Float

**Goal:** Run single-precision floating-point SH-4 programs, with results compared bit for bit
against an independent third-party source, so compiled 3D math and SDK-style programs become possible.

**Delivered (2026-12-05):** three phases (19-21), 18/18 requirements. Single-precision FPU state
(FPSCR, FR0-FR15 banks, FPUL) and 28 float decode rows with a refused-form set; an FD (FPU-disable)
exception, FDIV/FSQRT/FMAC and a flush rule drawn from the manual; a third-party float vector lane
(49 files, 1,922 admitted, 22,578 excluded, 66-file closure) and a 29-mutant lane that kills every
mutant; an original compiled float guest (804 bytes, 16 forms) through installed and relocated SDK
consumers; v0.5 debt triaged (12 fixed, 3 accepted, 4 deferred) and a 64-suite check (47 portable,
17 local-toolchain). One Linux portable run passed under translation (47/47) at the final product
ref. The Core is 2,767 lines, under the 3,150 stop; API revision 6 and the public header are unchanged
since Phase 19. Nothing downloaded is committed.

**Not qualified:** hardware accuracy (a vector pass is agreement with an emulator-generated subset),
double precision and PR=1, FIPR/FTRV/matrix forms, float exception enable bits, Holly/vblank,
ELF/disc/BIOS, native arm64 Linux and hosted CI, Linux sanitizer coverage, LaunchServices delivery.
The flush order rests on one manual worked example. The local tag is the milestone marker; nothing
is published. Carried debt: P18-WR-04, WR-08, WR-09, IN-01, P19-IN-02, P19-IN-04 and the declined
Phase 21 review findings (see the milestone audit and archive).

## Prior Completed Milestone: v0.5 Outside Programs and Integer Breadth

**Goal:** Run software this project did not write, with integer instruction behavior
checked against third-party evidence.

**Delivered (2026-12-04):** four phases, 36 plans, 19/19 requirements. A behavior-preserving CPU split with a
private test seam and a fetch-only, hash-pinned vector lane; an unmodified public-domain serial example through
the installed SDK under a named program profile; the remaining integer forms (109 accounted for: judged,
manual-oracle or tested-unsupported); and self-checking GCC test programs (1,692 sources, pass floors 1,265 and
1,224), a paired throughput comparison, one Linux portable run (36/36 under translation) and exact-artifact
native qualification. The Core is 2,294 lines, under the 2,517 stop. Release and sanitizer checks pass 50 of 50
suites. Nothing downloaded is committed. Research: [recommendation](research/NEXT5-RECOMMENDATION.md).

**Not qualified:** hardware accuracy (a vector pass is agreement with an emulator-generated subset), FPU,
Holly/vblank, ELF/disc/BIOS, LaunchServices delivery of the paced app, native arm64 Linux and hosted CI,
the older native lanes and own-window key delivery. The local tag is the milestone marker; nothing is published.
Carried debt: 16 deferred code-review findings for the verification tooling (see the milestone archive).

## Requirements

### Validated

- ✓ Strict portable-C build, explicit diagnostic profile, real public-API guest
  execution, reproducible original fixture and semantic rejection controls — Phase 1.
- ✓ Selected integer/memory-width/unsigned-extension and delayed-flow behavior,
  instruction-budget continuation and explicit stable faults — Phase 2.
- ✓ Native reset, copied ownership/two-instance lifecycle and independently built
  installed/relocated consumer with exact identity controls — Phase 3.

- ✓ Fail-closed actual guest/host controls, fresh executed evidence, sanitizer
  propagation, exact-artifact local measurements and current LibFuturo comparison
  — Phase 4 / v0.1.
- ✓ All 15 selected requirements, cross-phase integration and rights admission
  verified for the local diagnostic scope — v0.1.

- ✓ Separate bounded scene profile, sourced loop/literal CPU behavior, guest-written
  two-page RGB565 snapshots, copied output/refusal/reset/isolation and original
  fixture admission — Phase5 / v0.2. Both build profiles, review and verification pass.

- ✓ Copied logical input, exact bounded Maple transaction, guest-programmed PCM,
  independent operation replay and strict interactive fixture admission — Phase 6 /
  v0.2. Both build profiles, clean review and independent verification pass.

- ✓ Optional installed-SDK AppKit/Audio Queue host, ordinary window controls,
  guest drawing/PCM consumption, safe reset/close and relocated consumer — Phase 7.

- ✓ Exact-artifact scene qualification, meaningful semantic controls, recurring
  portable guards, gated native CI definition and explicit measurement/adopter
  limits — Phase8. Release and sanitizer/native evidence and independent review
  pass; local milestone audit and archive are complete.

- ✓ Pinned bounded local GNU SH-4 tools, original compiled C tracer and strict
  current source/tool/recipe/image/rights admission; installed/relocated input-to-
  pixels and explicit rejection controls — Phase9 / v0.3.
- ✓ Original continuing216-byte C scene, full-frame SDK lifecycle checks, exact
  reset/isolation/refused-load continuation, sourced scene-only predecrement store
  and affected real native keyboard/drawing/reset evidence — Phase10 / v0.3.

- ✓ Exact-artifact qualification of both guests, Release and sanitizer executed
  evidence, affected native lanes, measured delivery, independent phase/integration
  audit and actual local archive/tag/cleanup — Phase11 / v0.3;12/12requirements.

- ✓ SH-4 system state (SR, SSR, SPC, VBR, STC-only SGR), TRAPA exception entry at
  VBR+0x100, RTE with delay slot, and a private EXPEVT/INTEVT/TRA window, all cited
  to the Renesas SH7750 manual with author-derived literals written before the
  implementation and unchanged existing behavior — Phase12 / v0.4.

- ✓ TMU0 timer interrupt on a declared synthetic model (16/64/256 retired
  instructions per tick at /4, /16, /64; not cycle-accurate): registers, UNF/UNIE,
  IPRA level gating against SR.IMASK and BL, INTEVT 0x400 at VBR+0x600, split-budget,
  reset and two-instance determinism, a retained mutation lane — Phase13 / v0.4.

- ✓ Original compiled-C guest whose scene advances only inside timer-interrupt
  handlers through installed/relocated SDK consumers and a background-only native
  lane; portable/local-toolchain tier split of 42 required suites; control ledger;
  exact-artifact qualification; documented independence limit, time model and
  unqualified claims; independent review, verification, integration audit and local
  archive — Phase14 / v0.4; 14/14 requirements.

- ✓ Third-party instruction judge — Phase15 / v0.5: the CPU lives in a separate private unit with
  table dispatch and a test-only memory seam (public header unchanged; old-versus-new sweep with zero
  differences); a fetch-only, hash-pinned vector lane checks all 48 decoded integer forms (14,038 admitted
  vectors agree, 9,962 excluded under seven pre-written rules, none unjudged); the control ledger and its
  pin, prose-free source identity and an audit of vendor-document links are in place. The lane's first
  finding changed one declared model choice (SSR loads store the source unmasked, per the manual's operation
  text). A vector pass is agreement with an emulator-generated subset, not hardware accuracy.

- ✓ First outside Dreamcast program — Phase16 / v0.5: an unmodified public-domain
  serial example runs under a named boot-state profile, and installed and relocated
  SDK consumers receive the exact greeting across split budgets, reset and two
  instances. The profile's register and RAM boundary, refusal controls, evidence
  limits and stale native-host evidence are documented.

- ✓ Integer breadth — Phase17 / v0.5: the remaining integer forms are admitted only in the program
  profile, each judged by third-party vectors, a prewritten manual oracle or a tested unsupported stop
  (cache, MMU and sleep forms stay unsupported); counts reconcile admitted plus excluded to the manifest with
  none unjudged.

- ✓ Real C, debt and closeout — Phase18 / v0.5: self-checking GCC test programs with a pinned outcome
  floor, a validated paired throughput record, one Linux portable run, v0.4 debt and the source-link audit
  closed, and exact-artifact native qualification of the background paced lane by direct executable launch.

- ✓ Single-precision float — Phases 19-21 / v0.6: FPU state and 28 decode rows, FD exception, FDIV/FSQRT/FMAC
  and the manual-derived flush rule; a hash-pinned third-party vector lane (agreement with an
  emulator-generated subset, never hardware accuracy) with a 29-mutant lane; an original compiled float guest
  through installed and relocated consumers; v0.5 debt triaged and one Linux portable run at the final ref.

- ✓ Holly vblank — Phases 22-24 / v0.7: Holly interrupt state and delivery, SPG progressive schedule, video
  profile with scan-out and refusal table, original compiled vblank guest through installed and relocated
  consumers, an independent schedule model with a 45-mutant lane, the public-domain `video.s` outside example
  under declared rules, v0.6 debt triaged and exact-artifact qualification at one final reference.

### Active

v0.9 Visible Result — PVR Test Card requirements are being defined in `REQUIREMENTS.md`; v0.8 requirements are archived in `milestones/v0.8-REQUIREMENTS.md`.

### Out of Scope

- NAOMI, NAOMI 2, and Atomiswave in the initial scope: adjacent systems need their
  own hardware, firmware, media, and I/O qualifications.
- Protected firmware, games, saves, or SDK material without documented permission.
- Publication, remote repository creation, license selection, and releases until
  the owner resolves the applicable decisions.
- Physical hardware use, owner-held files, paid services, destructive operations,
  sibling modifications, and later milestone execution without applicable authority.

## Context

The inspected starting directory contained only instructions, workflow settings,
and a research seed. Those files were preserved byte-for-byte and committed as a
baseline. The GSD new-project and autonomous workflows initialized and completed the selected
first milestone after the owner accepted the diagnostic recommendation.

Research was performed inline using current primary sources. See
[research synthesis](research/SUMMARY.md) and [claim checks](research/SOURCES.md).
Existing emulators already serve Dreamcast users. The proposed initial adopter
benefit is an inspectable portable core and reproducible developer diagnostic;
market demand and player compatibility remain unvalidated.

The current LibFuturo local contract was read independently. Its useful ownership
and bounded-execution patterns coexist with gaps for Dreamcast controls, media,
and time. No Dreamcast adapter or route was built or qualified.

## Constraints

- **Implementation:** Prefer portable C. Choose its edition and toolchain from
  evidence; reopen Rust or C++ only for a concrete requirement.
- **Architecture:** One deterministic machine; host-owned clocks, files, physical
  input, presentation, and durable writes. Define lifecycle, ownership, bounds,
  input sampling, output validity, reset, replacement, and error postconditions.
- **Profiles:** Retail Dreamcast baseline; separate machine, boot/firmware, region,
  TV/cable, media, and peripherals. A diagnostic boot state is not console reset.
- **Accuracy:** Evidence must distinguish specified behavior, differential
  agreement, repeatability, measured results, and unknown hardware behavior.
- **Verification:** One canonical local check aligned with required fast CI;
  meaningful failure controls and independent installed/relocated consumers as
  the corresponding boundaries exist. Never count skipped evidence as passing.
- **Rights:** Record exact provenance and permission for code, assets, test
  binaries, firmware, and media before admission or redistribution.
- **Authority:** Follow [AUTONOMY.md](AUTONOMY.md). Routine authorized builds,
  tests, reviews, fixes, and bounded retests do not need repeated permission.
- **Configuration:** Preserve the installed project settings. GSD currently warns
  that the `preferences` object is unrecognized; its relevant direction remains
  enforceable through AGENTS.md and AUTONOMY.md, not that parser field.

## Key Decisions

| Decision | Rationale | Outcome |
|----------|-----------|---------|
| Dreamblast name | Owner selected | Accepted; trademark clearance not established |
| Dreamcast retail baseline and portable-C preference | Owner direction | Accepted |
| Preserve preparation pack and settings | Existing work must survive setup | Baseline recorded |
| First milestone: native diagnostic foundation (A) | Owner accepted the recommendation on 2026-11-09 | Locally complete and verified; no public release |
| Strict C17, experimental native source API | Phase 1 build/guest evidence supports the minimal route | Selected locally; broader targets unqualified |
| LibFuturo adoption | Current contract has material gaps, including no standalone reset declaration | Unselected; early and closeout comparisons recorded |
| Original interactive scene and native host | Owner-selected v0.2 vertical journey | Verified locally; no general game/hardware claim |
| Separate retired work, snapshots and sample advancement | Avoid inventing a Dreamcast clock relation | Retained in Core/host and artifact-bound measurements |
| Useful automated OS seams and strict failure controls | Reduce human UAT and false qualification | Verified; optional capture/audibility remain explicit limits |
| Small dependency tree | Portable C17 Core and private system host frameworks suffice | No new third-party runtime dependency |
| v0.3 Compiled Homebrew | Owner selected recommendation 1 after specialist/adversarial research | Original compiled feasibility and continuing SDK/native journey pass; Locally complete and independently verified; no public release |
| v0.4 Timed Interrupts | Owner selected the researched recommendation 2026-11-23 | Sourced exception entry, TMU0 interrupt and paced compiled guest pass; locally complete and independently verified; no public release |
| First outside Dreamcast program | v0.5 selected a public-domain serial example through the installed SDK | Phase 16 passed installed and relocated journeys under a separate direct-load program profile; broader retail compatibility remains unqualified |
| SSR loads store the source unmasked | The manual's operation text masks SR loads but not SSR loads; the vector lane found the Core's mask had no source (orchestrator decision under AUTONOMY.md, 2026-12-01) | Applied with manual-derived literals written first; reversible by one commit; hardware readback of SSR reserved bits unknown |
| Core size bound reading | Owner confirmed 2026-11-25: the 1,200-line bound limits inserted lines | 323 inserted (183 + 128 + 12); total 1,317 informational |
| Native checks background only | Owner answered 2026-11-25 | Own-window key delivery and older native lanes unrun and unqualified |
| v0.5 Outside Programs and Integer Breadth | Owner selected the researched recommendation 2026-12-01 over float and vblank scopes | Delivered; locally complete and independently verified; no public release |
| Fetch-only third-party test inputs | Owner approved 2026-12-01: hash-pinned test vectors and the public-domain serial example; no downloaded data, source or binary committed, project-authored hashes, names, counts, rules and expected results are | Applied; no downloaded data, source or binary is committed |
| v0.5 Core size limit | Owner chose net growth 2026-12-01: total lines in `src/` and `include/` may not pass 2,517 (1,317 + 1,200) | Core ends at 2,294 lines, under the 2,517 stop |
| Sega developer-document links | Owner chose 2026-12-01 to audit them in v0.5, then re-source or remove any a value rests on alone | Audited in Phase 15; no vendor-document link remains in tracked non-planning files |
| Yamaha audio-manual links | Owner chose 2026-12-01 to replace them too with pinned community or emulator sources, labelled lower grade | Audited with the Sega links; none remain in tracked non-planning files |
| Linux build environment | Owner chose 2026-12-01: build a small image from official Ubuntu 24.04 with distribution packages; no images from other projects | Official Ubuntu 24.04 image with distribution packages; frozen-ref portable tier passed 36/36 under translation; native arm64 Linux and hosted CI unqualified |
| Cache and memory-management forms | Owner chose 2026-12-01: tested unsupported stops in v0.5 | Tested unsupported stops; PREF to RAM is a no-op |
| v0.6 Single-Precision Float | Owner selected float over Holly/vblank 2026-12-04 | Delivered; locally complete and independently verified; no public release |
| Float flush rule | Adopted from the manual's single worked example (orchestrator decision under AUTONOMY.md) | Applied; rests on one example; reversible |
| v0.6 Core size limit | Stop 3,150 (net growth) | Core ends at 2,767 lines |
| Float vector lane claims | Agreement with an emulator-generated subset only | Applied; no hardware-accuracy claim |
| License, visibility, publication, release channel | Material owner decisions | Open; no remote or release created |
| v0.8 ELF boot profile and stub ledger | Owner-approved v0.8 milestone; Phase 26 adds a direct-load ELF profile, a 17-row stub citation ledger and an installed/relocated ELF-vs-flat consumer lane | Delivered in Phase 26; 78-suite canonical check green; the boot-field generality (WR-05) is deferred to Phase 27 debt triage |
| v0.9 Visible Result — PVR Test Card | Owner selected the visible-result recommendation 2026-12-10 after a five-lens fan-out and adversarial pass | Active: existing host run, original test-card guest, independent oracle, no Core change |

## Prior Completed Milestone: v0.4 Timed Interrupts

**Goal:** Give guests a sourced, bounded SH-4 exception/interrupt and TMU0 timer
foundation, shown by a compiled-C guest paced by that interrupt through the
existing SDK and native host.

**Target features:**
- SH-4 system state and exception entry: SR/SSR/SPC/SGR/VBR, LDC/STC, RTE, TRAPA,
  BL/RB/IMASK semantics, cited from the Renesas SH7750 manual.
- TMU0 timer interrupt (TSTR/TCOR/TCNT/TCR, IPRA level, INTEVT) delivered at
  instruction boundaries on a declared synthetic profile time model, with
  budget-split continuation, reset and isolation.
- Compiled-C guest whose loop is paced by the interrupt, exact-artifact
  qualification, and a portable/local-toolchain split of required suites.

**Selected limits:** The time model is a declared synthetic relation, not
Dreamcast hardware timing. No FPU, MMU/cache, Holly/ASIC/vblank, AICA/ARM7, KOS
runtime, ELF/disc/BIOS, API freeze or LibFuturo adapter. Oracle literals are
author-derived from the manual (cited, written before implementation) with
negative controls; that independence limit is recorded.
Research: [recommendation](research/NEXT4-RECOMMENDATION.md).

**Delivered (2026-11-25):** three phases, 8 plans (2 + 2 + 4) plus review-fix rounds, 14/14 requirements. The Core grew by 323 inserted lines (1,317 total with the
header); API revision 5 and the public header are unchanged. Release and sanitizer checks
pass 42 of 42 suites, the portable tier passes 32 of 32 in a fresh clone, the native paced lane
passes in the background, and `qualify_paced` binds the exact artifacts. Qualified: the declared
synthetic model only. Not qualified: hardware timing, Holly/ASIC/VBlank, KOS, retail software,
FPU, physical output, SH7091 equivalence, own-window key delivery, the older native lanes on the
v0.4 Core, Linux and hosted CI. The local tag is the milestone marker; nothing is published.

## Historical v0.2 Baseline

v0.1 Diagnostic Foundation and v0.2 Interactive Scene are locally complete and
archived. The normal Core remains portable C17 with an experimental revision5
native API and internal unreleased package version0.0.1. The separate scene
profile runs the original484-byte guest; guest VRAM/PVR, exact Maple GETCOND and
selected AICA PCM produce independently expected output. The private system-SDK
AppKit/Audio Queue host accepts ordinary controls, draws copied guest images,
consumes PCM in real callbacks, resets and closes safely.

Both final Release and isolated ASan/UBSan profiles execute all14required portable
suites. Current native records pass all21required observations and retain2capture
checkpoints as unavailable due to denied access, without prompting. Source,
artifacts, raw output, units and self-test-process memory are bound separately.
Code/security/UI/integration review and independent phase verification pass.
Hosted CI, captured window pixels, audible/device output, hardware timing,
retail boot, broader SH-4/FPU/MMU/cache/exceptions,3D/full AICA/ARM/DSP, media/VMU,
persistence and general playable software remain unqualified. No public release,
remote, protected-content use, paid/physical test or LibFuturo adapter was created.

## Prior Completed Milestone: v0.2 Interactive Scene

**Goal:** Control an original guest-driven audiovisual scene through a real local
native host, with independent semantic evidence and explicit hardware limits.

**Delivered scope:** Separate direct-load scene profile; guest PVR/RGB565 output,
Maple GETCOND logical input and narrow AICA PCM16; caller-owned bounded output and
reset/refusal behavior; AppKit/Audio Queue host using system SDKs; original fixture
rights/digests, replay, installed consumer and automated qualification.

**Selected limits:** CPU work, framebuffer snapshots and audio sample advancement
remain separate units. Host pacing is a reproducible presentation policy, not
Dreamcast cycles, VBlank or synchronized hardware timing. No BIOS/media/3D/full
AICA/ARM/DSP/general Maple, additional target host, adoption or publication.

The owner's latest instruction authorizes applying coherent researched
recommendations and continuing all selected phases through checks/review/fixes,
audit, completion and cleanup. The phase discussion fan-out, dependency preference,
useful automated verification and delivery-time corrections are recorded in
AUTONOMY.md. No milestone after v0.3 is selected.

## Prior Completed Milestone: v0.3 Compiled Homebrew

**Goal:** Compile an original freestanding C guest to SH-4 and run its interactive
scene through the existing public SDK/native host with independently checked
semantics and exact source/build/artifact provenance.

**Delivered features:**
- A pinned workspace-local toolchain route and compiled-C feasibility tracer.
- An original asset-free C guest with guest-polled input, visible state changes,
  bounded continuation/reset and only narrowly justified integer CPU additions.
- Installed/relocated and affected native-host integration evidence, meaningful
  semantic negatives, rights admission, measured build/check costs and local closeout.

The owner selected the [researched recommendation](research/NEXT-RECOMMENDATION.md)
on 2026-11-10 and requested continuation once the roadmap is validated. The toolchain gate demonstrated ordinary compiled C execution through actual
input-dependent pixels; both the172-byte tracer and216-byte continuing guest pass
installed and relocated consumers. Only six narrowly sourced scene integer forms
were added. The read-only final qualifier binds current raw reports across both
configurations and native lanes. Independent review, phase verification and
integration audit pass; the actual local archive/tag/cleanup and final seal are
recorded in the archived Phase11ledger. No in-scope gap, accepted risk or override
remains. Twenty-two recurring portable suites pass in both final configurations;
physical pixels, audibility, hardware timing and general software support remain
unqualified. The next milestone is unselected. Assembly-only substitution, KOS runtime, a general ELF loader,
timing/interrupt foundations, new audio features and broad CPU/device expansion
are excluded. Publication and existing safety/authority boundaries remain intact.

## Evolution

At each phase transition, move verified requirements to Validated, record changed
or rejected requirements, update decisions, and check that the description remains
accurate. At each milestone boundary, review every section, the core value, scope,
qualification gaps, and the next useful playable outcome before selecting scope.

---
*Last updated: 2026-12-10 after starting milestone v0.9*
