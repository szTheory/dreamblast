# Roadmap: Dreamblast

Dreamblast grows toward accurate, useful, performant Dreamcast software play
through one deterministic portable-C machine and a clear native API.

## Milestones

- **v0.1 Diagnostic Foundation** — Phases1–4, locally complete2026-11-09; [archive](milestones/v0.1-ROADMAP.md).
- **v0.2 Interactive Scene** — Phases5–8, locally complete2026-11-10; [archive](milestones/v0.2-ROADMAP.md).
- **v0.3 Compiled Homebrew** — Phases9–11, locally complete2026-11-10. [Roadmap](milestones/v0.3-ROADMAP.md), [requirements](milestones/v0.3-REQUIREMENTS.md), [audit](milestones/v0.3-MILESTONE-AUDIT.md).
- **v0.4 Timed Interrupts** — Phases12–14, locally complete 2026-11-25. [Roadmap](milestones/v0.4-ROADMAP.md), [requirements](milestones/v0.4-REQUIREMENTS.md), [audit](milestones/v0.4-MILESTONE-AUDIT.md).
- **v0.5 Outside Programs and Integer Breadth** — Phases15–18, locally complete 2026-12-04. [Roadmap](milestones/v0.5-ROADMAP.md), [requirements](milestones/v0.5-REQUIREMENTS.md), [audit](milestones/v0.5-MILESTONE-AUDIT.md).
- **v0.6 Single-Precision Float** — Phases 19–21, locally complete 2026-12-05. [Roadmap](milestones/v0.6-ROADMAP.md), [requirements](milestones/v0.6-REQUIREMENTS.md), [audit](milestones/v0.6-MILESTONE-AUDIT.md).
- **v0.7 Holly Interrupts and Progressive Vblank** — Phases 22–24, locally complete 2026-12-05. [Roadmap](milestones/v0.7-ROADMAP.md), [requirements](milestones/v0.7-REQUIREMENTS.md), [audit](milestones/v0.7-MILESTONE-AUDIT.md).
- **v0.8 Bounded ELF32 Loader** — Phases 25+, in progress (selected 2026-12-06; [game plan](research/V08-GAME-PLAN.md)).

<details>
<summary>v0.3 Compiled Homebrew — locally complete</summary>

- [x] **Phase 9: Compiled C Feasibility Tracer** — 2/2 plans, independently verified.
- [x] **Phase 10: Compiled Interactive Journey** — 2/2 plans, independently verified.
- [x] **Phase 11: Qualification and Local Closeout** — 1/1 plan, independently verified; actual archive/tag/cleanup recorded in [closeout](milestones/v0.3-phases/11-qualification-and-local-closeout/11-CLOSEOUT.md).

</details>

<details>
<summary>v0.4 Timed Interrupts — locally complete 2026-11-25</summary>

- [x] **Phase 12: System State and Exception Entry Tracer** — 2/2 plans, independently verified; TRAPA entry, RTE, SR/SSR/SPC/VBR/SGR, private P4 window.
- [x] **Phase 13: TMU0 Timer Interrupt** — 2/2 plans, independently verified; synthetic time model, IPRA gating, split/reset/isolation determinism, mutation lane.
- [x] **Phase 14: Compiled Paced Journey and Closeout** — 4/4 plans, independently verified; paced compiled guest, tier split, control ledger, exact-artifact qualification, background-only native lane.

Archive: [roadmap](milestones/v0.4-ROADMAP.md), [requirements](milestones/v0.4-REQUIREMENTS.md), [audit](milestones/v0.4-MILESTONE-AUDIT.md), [integration](v0.4-INTEGRATION.md), [frozen evidence copies](v0.4-EVIDENCE/). Core size: 323 inserted lines (bound 1,200, reading confirmed by the owner); 1,317 total lines.

</details>

<details>
<summary>v0.5 Outside Programs and Integer Breadth — locally complete 2026-12-04</summary>

- [x] **Phase 15: Third-Party Judge** — 7/7 plans, independently verified.
- [x] **Phase 16: First Outside Program** — 11/11 plans, independently verified.
- [x] **Phase 17: Integer Breadth** — 11/11 plans, independently verified; validation and security closed.
- [x] **Phase 18: Real C, Debt and Closeout** — 7/7 plans, independently verified.

Archive: [roadmap](milestones/v0.5-ROADMAP.md), [requirements](milestones/v0.5-REQUIREMENTS.md), [audit](milestones/v0.5-MILESTONE-AUDIT.md).

</details>

All 19 v0.5 requirements are archived in [requirements](milestones/v0.5-REQUIREMENTS.md).

<details>
<summary>v0.6 Single-Precision Float — locally complete 2026-12-05</summary>

- [x] **Phase 19: Float State and Tracer** — 16/16 plans, independently verified.
- [x] **Phase 20: Float Breadth and Judge** — 16/16 plans, independently verified.
- [x] **Phase 21: Compiled Float Guest, Debt and Closeout** — 9/9 plans, independently verified.

Archive: [roadmap](milestones/v0.6-ROADMAP.md), [requirements](milestones/v0.6-REQUIREMENTS.md), [audit](milestones/v0.6-MILESTONE-AUDIT.md). Core size: 2,767 lines (stop 3,150); API revision 6 unchanged.

</details>

All 18 v0.6 requirements are archived in [requirements](milestones/v0.6-REQUIREMENTS.md).

<details>
<summary>v0.7 Holly Interrupts and Progressive Vblank — locally complete 2026-12-05</summary>

- [x] **Phase 22: Holly Tracer** — 10/10 plans, independently verified.
- [x] **Phase 23: Holly Breadth, Scan-Out and Compiled Video Guest** — 12/12 plans, independently verified.
- [x] **Phase 24: Outside Gate, Debt and Closeout** — 8/8 plans, independently verified; final reference 13f2315.

Archive: [roadmap](milestones/v0.7-ROADMAP.md), [requirements](milestones/v0.7-REQUIREMENTS.md), [audit](milestones/v0.7-MILESTONE-AUDIT.md). Core size: 3,003 lines (stop 3,500); API revision 7.

</details>

All 17 v0.7 requirements are archived in [requirements](milestones/v0.7-REQUIREMENTS.md).

## Rolling Dreamcast Path

Refreshed 2026-12-09 at v0.8 start from the [v0.8 game plan](research/V08-GAME-PLAN.md). Earlier reasoning:
[rolling refresh](research/ROLLING-ROADMAP-REFRESH.md), [v0.7 game plan](research/V07-GAME-PLAN.md),
[v0.6 game plan](research/V06-GAME-PLAN.md). v0.8 is selected; everything below is a proposal re-decided at each
milestone start.

**Near term**
- **v0.5 Outside Programs and Integer Breadth** (Phases 15–18, complete 2026-12-04): third-party
  instruction judge, first outside program, integer breadth, self-checking C and closeout.
- **v0.6 Single-Precision Float** (Phases 19–21, complete 2026-12-05): float state and
  instructions on PR=0 only, judged bit for bit by the same fetch-only vector lane plus own manual-cited
  literals, with an original compiled float guest through the installed SDK. Chosen over Holly/vblank
  because compiled 3D math and SDK programs need float and the comparison source is bit-level.
- **v0.7 Holly Interrupts and Progressive Vblank** (Phases 22–24, complete 2026-12-05): with a
  public-domain video example as the droppable outside gate: the first visible journey from software the
  project did not write. The owner accepted community-grade [sources](research/NEXT5-HOLLY-SOURCES.md)
  (labelled); the master-clock decision is a declared relation and the example's ROM font call gets an
  original stand-in.
- **v0.8 Bounded ELF32 Loader** (Phases 25+, selected 2026-12-06): a separate portable `dreamblast-elf`
  module that flattens a built SH-4 ELF32 into the existing flat-image contract, with a named boot state,
  a cited stub ledger, negative controls and mutants, and installed/relocated SDK consumers. First
  untrusted container; own line bound. See the [game plan](research/V08-GAME-PLAN.md).

**Mid term (dependency order):** further public-domain example programs as outside gates (input, then
tile accelerator); double precision, FIPR, FTRV, FSCA and FSRRA as their own milestone if a program needs
them (needs its own erratum and decode-width decision); PVR opaque flat triangle through a deterministic
software reference renderer (blocked on a pixel-exact source); AICA register-level extension (source
rights ruling) and memory-card persistence (community sources found) as parallel tracks; optional second
host (new dependency, owner decision).

**Long term:** KOS hello as an exit gate (float, vblank, P4 stubs and ELF arrive by v0.8; still needs SPU
park, Maple DMA, GD syscalls and serial); disc device (ISO9660, GDI, CDI, then GD-ROM syscalls); ARM7 and AICA DSP;
textures/translucency/full TA with optional GPU host renderer; performance work on representative
workloads (cached interpreter, then dynarec behind a host seam, regression-netted by the vector lane);
real BIOS lane, save states, API stabilization, LibFuturo adapter; rights-cleared compatibility corpus
and release.

**Open owner decisions and when they block:** project license (now gates any copied float library, such
as the TinyEMU SoftFP fallback, as well as committing third-party-derived data; own code avoids the gate);
Holly evidence grade (v0.7 selection); remote and hosted CI (never run; decide by v0.7); publication and
trademark clearance (first release); physical hardware observation (Holly and PVR accuracy claims, and any
float hardware-accuracy claim); owner-held firmware, discs and saves (not before ELF or media work); new
dependencies and platforms (second host or adapter). Blocking v0.8: the ELF profile span cap and `.bss`
scope, the loader's own line budget versus the Core bound, the new boot profile and API revision, and
stub-ledger scope (see the [v0.8 game plan](research/V08-GAME-PLAN.md)). Confirm in discuss-phase: own
code versus a copy, total versus inserted lines for the Core bound, the small TestFloat/QEMU reference
fetch, the cause/flag and FTRC NaN policy, the public-domain float program hunt, and guest startup FPSCR.

Retain source/rights admission, independent semantic oracles, installed-consumer
evidence and measured performance. A timer-paced guest, a serial greeting or a float guest is not KOS or
game support.
License, visibility, publication/release channel, remotes/hosted spending,
protected/owner-held content, paid/physical tests, dependency/adapter adoption and
sibling changes retain separate authority boundaries. No public release occurred.

## Phases

- [x] **Phase 25: Bounded ELF32 Parser and Flatten** — Pure, allocation-free loader module, stable attributable refusals, own line bound, deterministic corpus and mutant lane. (completed 2026-12-09)
- [ ] **Phase 26: ELF Boot Profile, Stub Ledger and Consumer Lane** — Named boot state and 128 KiB profile, per-stub citation ledger, installed/relocated SDK consumers with flat/ELF equality.
- [ ] **Phase 27: Breadth, Debt and Exact-Artifact Closeout** — Five suites in the canonical check, sanitizer/Linux budget, debt triage, public-text fixes, exact-artifact closeout.

## Phase Details

### Phase 25: Bounded ELF32 Parser and Flatten

**Goal**: A caller can pass untrusted ELF32 bytes to a pure, allocation-free loader module and receive either a flattened SH-4 load image or a single stable, attributable refusal that changes nothing, on a separately counted tree with its own line bound.

**Depends on**: Nothing
**Requirements**: ELF-01, ELF-02, ELF-03, ELF-04, ELF-05, ELF-06, ELF-07, VER-05, VER-06

**Success Criteria** (what must be TRUE):
  1. A valid built SH-4 ELF32 flattens to one contiguous image (load address, entry, segment count, length) with gaps and BSS tails zero-filled — no allocation, no I/O, no machine dependency.
  2. Every malformed or out-of-subset input is refused with exactly one stable reason plus a file offset; every bounds check uses `uint64_t` difference-form so no input over-reads, wraps, or writes before full acceptance.
  3. A refused call leaves the caller's output buffer and the machine byte-identical; a successful call is deterministic and independent of host endianness.
  4. `db_load` stays the single mutation site and re-validates the flattened span, with reset replaying the retained image and media replacement re-flattening; the loader accepts only ELF32/LE/`ET_EXEC`/`EM_SH`/`PT_LOAD`/P1 with the SH-4 machine class and refuses PIC/FDPIC and everything else.
  5. The loader is a separately counted tree with its own 350-line stop (warn 315) and no-overlap/no-smuggling/no-dodge/no-stale-record controls, pinned by a deterministic refusal/positive/sweep corpus and a ~14-mutant lane over `loader/*.c` where each mutant dies to its named reason.

**Plans**: 4/4 plans complete
**Wave 1**
- [x] 25-01-PLAN.md — End-to-end bounded ELF32 flatten tracer: the pure `dreamblast-elf` module, its `dreamblast::elf` target, and a minimal flatten-then-load-run slice proving `db_load` re-validation.

**Wave 2** *(blocked on Wave 1 completion)*
- [x] 25-02-PLAN.md — Refusal and positive corpus: 26 refusal rows, 10 positive rows and 3 sweeps pinning determinism, endianness and section-header non-trust.

**Wave 3** *(blocked on Wave 2 completion)*
- [x] 25-04-PLAN.md — Loader mutation lane: 14 named mutants over the loader tree killed by a loader-only harness.

**Wave 4** *(blocked on Wave 3 completion)*
- [x] 25-03-PLAN.md — Provenance, loader line bound and the canonical inventory: the four portable loader suites registered in one commit at 56 portable + 21 local = 77.

### Phase 26: ELF Boot Profile, Stub Ledger and Consumer Lane

**Goal**: An ELF guest runs under a named boot state with a documented per-stub ledger, and installed/relocated SDK consumers load a toolchain-built ELF to the same machine state as the flat-binary path.

**Depends on**: Phase 25
**Requirements**: BOOT-01, BOOT-02, BOOT-03, BOOT-04, STUB-01, STUB-02, CONS-01, CONS-02, CONS-03, CONS-04

**Success Criteria** (what must be TRUE):
  1. The new `dreamcast-direct-load-elf` profile declares the boot state (PC entry, SR `0x400000F0`, VBR 0, FPSCR `0x00040000` round-to-nearest, SP `0x8CFFFFFC`, GPRs 0, PR program-exit, T 0) with every deviation from the SH-4 reset value documented.
  2. Under that profile a top-level `rts` stops as program return, reset and load restore the declared boot state, and two loads of the same ELF produce equal machine state.
  3. The 128 KiB profile window (`0x8C010000–0x8C030000`) with a profile-sized retained image loads a guest with non-empty `.bss`; the loader-owned `[0x8C000000, 0x8C004000)` is reserved and overlapping segments are refused; adding the profile id is an additive API change that sets `DB_API_REVISION` to 8 while the other profiles behave exactly as before.
  4. A ledger file records every reachable P4, syscall-slot and cable-port stand-in with address, width, access, declared behaviour, citation, grade and test id, and documents current behaviour only; a row without a citation or a test fails the provenance check.
  5. Installed and relocated SDK consumers read a toolchain-built ELF, flatten and load it, and produce a machine-state hash equal to the existing flat-binary path for the same guest, while each consumer's malformed-input path returns the documented reason with the machine untouched; the portable fixture is synthesized in-suite from project-original bytes with no ELF or flat binary committed, and the outside serial example keeps its objcopy path with the divergence recorded.

**Plans**: TBD

### Phase 27: Breadth, Debt and Exact-Artifact Closeout

**Goal**: The full canonical check carries all five loader suites with a settled sanitizer/Linux budget, carried debt is triaged with public-text corrections fixed, and exact-artifact closeout records a tagged local milestone.

**Depends on**: Phase 25, Phase 26
**Requirements**: VER-04, VER-07, QUAL-21, QUAL-22, QUAL-23

**Success Criteria** (what must be TRUE):
  1. Five suites join the canonical check (inventory 78 = 56 + 22) with the six coordinated edits and a ledger pin in one commit, and the refusal rows, sweeps and mutants are derived mechanically from the final reason enum and tables.
  2. The sanitizer tests-stage addition is measured at p25-gate; the 180 s bound is kept only if the measured addition fits the headroom, otherwise the cost is presented before any bound change, and the Linux portable run includes the four portable loader suites while keeping `CORE_LIMIT` 3150.
  3. Carried debt is triaged — each item fixed, deferred with a trigger and owner, or accepted — and the public-text corrections are fixed before FINAL REF.
  4. Final exact-artifact qualification records FINAL REF, the product-only identity pair, Core and loader freeze hashes, totals and bounds, inventory/rows/sweeps/mutants, per-configuration `check.json` and JUnit hashes, stage seconds, the timeout bound, consumer equality lines and the Linux record, with serial background-only runs.
  5. Independent review, phase verification, integration audit and local archive pass; the milestone is tagged locally, nothing is published, and check and delivery-wait costs are recorded.

**Plans**: TBD

## Progress

| Phase | Plans Complete | Status | Completed |
|-------|----------------|--------|-----------|
| 25. Bounded ELF32 Parser and Flatten | 4/4 | Complete    | 2026-12-09 |
| 26. ELF Boot Profile, Stub Ledger and Consumer Lane | 0/0 | Not started | - |
| 27. Breadth, Debt and Exact-Artifact Closeout | 0/0 | Not started | - |
