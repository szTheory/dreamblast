# Rolling roadmap refresh (after v0.4 selection)

**Date:** 2026-11-23. **State:** proposal; only v0.4 (phases 12-14) is selected. Labels: [OBS] observed (repo or fetched source), [INF] inferred, [UNK] unknown.
Reuses [NEXT4-RECOMMENDATION](NEXT4-RECOMMENDATION.md) and its lens reports ([CPU/device](NEXT4-CPU-DEVICE.md), [boot/media](NEXT4-BOOT-MEDIA.md), [adopter/graphics](NEXT4-ADOPTER-GRAPHICS.md), [verification](NEXT4-VERIFICATION-DELIVERY.md)); [LibFuturo fit](../../docs/libfuturo-fit.md); [ROADMAP](../ROADMAP.md); [LESSONS](../LESSONS.md). Lenses applied: CPU/device, PVR, AICA, input/VMU, media/firmware/rights, API/host, security, QA, performance, CI/release, adopter value. New fetches this session were few (below); other-emulator remarks are prior-art citations only, no code.

New evidence this session:
- [OBS] Guessed dreamcast.wiki URLs for Holly interrupts and the Tile Accelerator returned 404, and segaretro.org returned an Anubis bot block to the fetcher. The Holly/PVR source gap is therefore still open, not newly closed.
- [OBS] A web search lists Sega's official [AICA (FQ8005) Sound-block User's Manual](https://segaretro.org/images/d/de/AICA_E.pdf) (slot registers from 0x00800080, DSP regs 0x00802000). Not read this session [UNK content]. If it holds, AICA register-level work has a primary source that PVR and Holly lack.
- [OBS] libretro reports say Flycast's HLE BIOS reaches roughly 90% compatibility and a real BIOS is preferred for accuracy ([libretro](https://docs.libretro.com/library/flycast/)). Secondary and possibly dated [UNK].

## 1. Dependency graph (what blocks what)

```
v0.4: exceptions/SR/VBR + TMU0 irq + paced compiled guest + portable/local CI tiers
  |
  +--> [vector lane + flat profile] (independent of v0.4; needs only integer Core)
  |        |--> integer breadth ---> FPU subset (needs exception machinery for FP-disable)
  |        |                              |--> compiled float guests; KOS (FPSCR/libgcc); 3D vertices
  |        '--> regression net for any later cached-interpreter/dynarec
  +--> Holly ISTNRM/IML + SPG vblank  [BLOCKED on bit-level primary source]
  |        '--> master-clock/scheduler decision --> vblank-paced guests, render-done IRQ,
  |             Maple DMA IRQ, AICA/ARM7 timing, API work-unit freeze, LibFuturo adapter
  +--> P4 stubs (CCR/MMUCR/WDT/UBC/store queue) + ELF loader + HLE boot-state [needs stub ledger]
  |
  +--> PVR TA/ISP/TSP  [spec gap; polled first slice not blocked by IRQ; realistic form needs Holly]
  +--> AICA register-level [no CPU blocker; source: Sega AICA manual, UNK content] --> ARM7 core [needs scheduler]
  +--> Maple memory-card/VMU persistence [needs host durable-write contract; independent of timing]
  +--> Disc: host parser (ISO9660/GDI) --> GD-ROM device/BIOS syscalls (needs Holly IRQ) --> CDI
  '--> KOS hello = join of: FPU + Holly/vblank + P4 stubs + ELF + SPU park + Maple DMA + GD syscalls + SCIF/dbgio
                 --> retail-like software (owner-held media/firmware, separate authority)
```
[INF] Only two items are source-blocked (Holly bits, PVR TA/ISP/TSP); everything else is effort- or authority-blocked. That is why a source-ledger spike goes first.

## 2. Near term / mid term / long term

Size S/M/L/XL are relative [INF]. Oracle quality: A author-derived and manual-cited (weak independence), B third-party differential (shares reference bugs), C real third-party guest binary, D literal pixels/samples chosen by hand.

### Near term
| # | Item | Value | Prereq | Size | Oracle | Rights/authority |
|---|---|---|---|---|---|---|
| N0 | **v0.4 Timed Interrupts** (selected) | Unblocks KOS/PVR/AICA paths; paced adopter guest | none | L (1,200-line stop rule) | A, with negative controls | none new |
| N1 | **Source-ledger spike** (research only, run in background during v0.4): primary sources + rights status for Holly ISTNRM/SPG, PVR TA/ISP/TSP, AICA, GD-ROM, Maple memory card | Decides whether Holly can go before the vector lane; removes the only hard source block | none | S | n/a | Cite only, never commit Sega documents; owner may need to fetch via a browser (Anubis block) |
| N2 | **Core modularization** (split the 859-line single `dreamblast.c` into cpu/mem/devices units under existing tests) | v0.4 adds up to ~1,200 lines, so a ~2,000-line one-file Core [INF] is the next review/merge bottleneck | v0.4 closed | S | existing 22 suites | none |
| N3 | **v0.5 Differential SH-4 Core** (section 3) | Independent breadth oracle, FPU, float guests, JIT safety net | v0.4 exception machinery for FP-disable | L | B + A | Fetch-only vectors; license decision before committing any derived data |

### Mid term (ordering is a proposal; Holly/vector swap trigger in section 5)
| # | Item | Value | Prereq | Size | Oracle | Rights/authority |
|---|---|---|---|---|---|---|
| M1 | **v0.6 Holly + SPG vblank + master clock** with a written scheduler decision (single event queue vs lazy counters; reconcile v0.4 synthetic TMU model) and a vblank-paced guest | Canonical frame pacing; unblocks render-done IRQ, Maple DMA, GD, audio sync | N1 sources found, v0.4 | L | A/D; weak unless hardware observation | Hardware observation needs owner authority [UNK if required] |
| M2 | **v0.7 PVR TA opaque flat triangle** (software rasterizer, polled then IRQ) as deterministic reference renderer | First 3D-capable guest; reference for any later GPU renderer | N1 sources, M1 for IRQ form | L (XL with textures) | D only; fill rules/Z precision [UNK] | Spec gaps; label interior-pixel claims |
| M3 | **v0.8 Homebrew image**: bounded ELF32 loader, named HLE boot-state profile, P4 stubs with a per-stub citation ledger, optional host-side scramble transform | Runs KOS-linked ELFs at 0x8C010000; first parser attack surface | v0.4, v0.5 | M | independent Python ELF writer + reject corpus; C for scramble | No firmware or IP.BIN; KOS tool files treated non-admitted (no license header [OBS from NEXT4-BOOT-MEDIA]) |
| M4 | **AICA register-level extension** (loop points, volume, ADPCM, envelope) as a parallel track, no ARM7 | Audible variety for original guests; sample-advance model unchanged | AICA manual read | M | D (sample-exact); audibility unclaimable in CI | Cite Sega manual only |
| M5 | **VMU/Maple memory card persistence** (128 KiB image import/validate, block read/write, host-owned durable write with receipt) | Saves for playable software | Maple memory-function protocol sourced [UNK] | M | A + image-structure checks | Save/image inventories are user data: no committed samples |
| M6 | Optional second host (SDL3-class, zlib) | Linux/Windows adopters, headless pacing tests | none | S-M | same digests as headless | New dependency; owner decision |

### Long term
| # | Item | Value | Prereq | Size | Oracle | Gates |
|---|---|---|---|---|---|---|
| L1 | **KOS hello** (exit gate, not a claim until a stub ledger and negative controls exist) | First real SDK-origin guest | FPU, M1, M3, SPU park, Maple DMA, GD syscall surface | XL | C | Newlib/KOS toolchain rights audit; KOS attribution |
| L2 | Disc device: host ISO9660 then GDI then CDI, then GD-ROM registers/syscalls | Boot from media | M1, M3 | L-XL | self-written generators plus independent reference | Fuzz parsers; owner-held discs need authority |
| L3 | ARM7 core + AICA DSP | KOS audio, retail audio | scheduler, M4 | XL | D | AICA/ARM docs |
| L4 | Textures, translucency, full TA; optional GPU host renderer | Retail-class graphics | M2 | XL | D plus reference renderer | none beyond sources |
| L5 | Performance: measure, then threaded/cached interpreter, then dynarec | Realtime on modest hosts | v0.5 vector lane, measured shortfall | XL | B (JIT vs interpreter differential) | JIT needs host seams (macOS MAP_JIT/entitlement, no JIT on some platforms) [INF] |
| L6 | Real BIOS/flash lane, save states, API stabilization, LibFuturo adapter | Accuracy and ecosystem fit | M1 clock/frame unit settled | M each | A/B | Owner-held firmware; adapter needs consumer evidence |
| L7 | Rights-cleared compatibility corpus, publication/release | The actual product claim | license, remote, corpus decisions | ongoing | C | Section 4 |

## 3. Proposed v0.5: "Differential SH-4 Core" (phases 15-17; proposal only)

**Rationale.** After v0.4 every oracle is author-derived from the manual, and each later milestone widens that shared-reading risk. v0.5 adds the only third-party corpus found ([SingleStepTests/sh4](https://github.com/SingleStepTests/sh4), MIT data, about 116,500 vectors, Reicast-generated [OBS from NEXT4-VERIFICATION]), fetched by pinned commit and per-file SHA-256 and never committed, behind a flat-address test profile. Phase 15 is the vector harness and integer/branch/delay-slot/RB admission, with per-encoding exclusions and a mutation control. Phase 16 is a bounded FPU subset (FPSCR PR/SZ, FP-disable exception reusing v0.4 SSR/SPC/EXPEVT, single-precision first) with a stated tolerance policy. Phase 17 is an original compiled-C guest using float math through the SDK and native host, plus closeout. This is adopter-visible, avoids Holly/PVR source gaps, is on every KOS/3D path, and doubles as the regression net a later cached interpreter or dynarec needs. Disagreements are investigated against the SH7750 manual, never auto-resolved toward Reicast, and no pass is described as hardware accuracy.

**Rejected alternatives**
1. **Holly + SPG vblank first.** Higher adopter value but [OBS] only register addresses are sourced; bit meanings and SPG programming are not. Reconsider first if N1 finds primary sources (swap trigger, section 5).
2. **ELF loader + homebrew-image profile.** Small, but adds no guest capability (NEXT4 already rejected it); fold into M3 when KOS linking is the goal.
3. **PVR TA triangle.** Weakest oracle (no public pixel-exact spec found [OBS]) and realistic use needs Holly; a self-authored renderer against self-authored pixels is not independent.
(Also not now: SDL host, ARM7, API freeze, LibFuturo adapter; each lacks a stable clock/work unit or is off the critical path.)

## 4. Open owner decisions and when they become blocking

| Decision | Blocks when [INF] |
|---|---|
| **Project license** | Before committing any third-party-derived data or an attributed copy (permissive project cannot absorb GPL-lineage code); before first remote or publication. v0.5 stays fetch-only so it is not yet blocking. Decide by end of v0.5. |
| **Remote/visibility/hosted CI spend** | Hosted workflow has never run [OBS]; QUAL-02 only defines prerequisites. Blocks measured hosted critical path and any release. Decide by v0.6 so CI cost is measured before the matrix grows. |
| **Publication/release channel, trademark clearance** | Only at first release; name clearance is separately unestablished [OBS]. |
| **Owner-held hardware observation** | Useful at M1 (vblank/SPG) and M2 (PVR edge rules); needs explicit physical-test authority. Not blocking v0.4-v0.5. |
| **Owner-held BIOS/flash, discs, saves** | Real-BIOS lane (L6), media journeys (L2), retail claims. Blocks nothing before v0.8; user-supplied paths only, never committed. |
| **Which software counts as "rights-cleared"** (permissive homebrew list, KOS examples, own builds) | Before L1/L7 claims; start a corpus ledger at v0.8. |
| **New dependencies** (SDL3, JIT helpers, fuzzers) and **LibFuturo adoption** | At M6 / L6; flat-tree preference means local code first. |
| **Platform targets beyond macOS** | When M6 or CI matrix expansion is chosen. |

## 5. Risks and ordering assumptions

- **[INF] Adversarial pass on ordering.** (a) Is v0.5-before-Holly avoidance of the hard problem? Holly is source-blocked, not effort-blocked, so N1 runs in parallel; swap v0.5/v0.6 if N1 yields bit-level primary sources before the v0.5 discussion, because frame pacing is the larger adopter win. (b) Do vectors waste a milestone on non-adopter work? Mitigated by phase 17 and by their JIT-regression value. (c) FPU may need host-FPU-independent NaN/denormal/rounding behavior; if the tolerance policy cannot be settled, cut phase 16 to integer-only plus FP-disable and move FPU to a later milestone (NEXT4-VERIFICATION already marked it cuttable).
- **Time model calcification.** v0.4's synthetic TMU relation must not leak into the API. M1 must decide one master-clock/scheduler relation before AICA, SPG and Maple timing add more clocks. Prior art: Flycast's own TMU source comment says it "has been bugged many times" [OBS from NEXT4-CPU-DEVICE]; MAME-style per-device timers and Dolphin-style scheduler downcounts are alternatives to evaluate then [INF].
- **Stub-as-claim.** Each KOS-startup stub (CCR, MMUCR, WDT, UBC, store queue, flashrom, syscalls) is a compatibility claim: require a source or label per stub (cheap ledger check in the canonical gate).
- **Delivery wait dominated every past milestone** (builds took tens of seconds; handoffs took hours [OBS LESSONS]). Cheap guards: one executor per phase, artifact-first handoffs, no report-only phases, source frozen before final gates, record per-phase wait time, and run N1 as a background read-only spike so it never sits on the critical path.
- **Cheap consistency checks to add as items land:** the 1,200-line stop rule enforced by a script; a claims-ledger grep that doc claims match `unsupported` strings; the portable/local tier test (QUAL-02); stub ledger; vector-lane counts (encodings, vectors, skipped-by-policy) in evidence so exclusions cannot read as passes.
- **Security.** ELF, scramble, ISO/GDI/CDI, VMU images and save states are bounded untrusted input (caps first, checked 64-bit arithmetic, atomic failure, no sibling-file opening); each parser gets mutation corpora under ASan/UBSan, with the generator kept independent of the parser.
- **Performance.** [UNK] No interpreter-vs-realtime figure for retail-class load exists yet; measure on KOS-scale workloads before choosing cached interpreter vs dynarec. JIT would sit behind a host seam so the portable-C Core stays buildable without it [INF]. Software rasterizer stays the deterministic reference; a GPU renderer would be an optional host-side consumer [INF, prior art: other emulators ship both].
- **Rights.** Sega-era documents are cite-only; KOS tool files without license headers are non-admitted; vector data licensing (MIT data from a GPL-lineage generator) is unresolved [OBS], so fetch-only.
- **Assumption:** v0.4 lands without exceeding scope; if exception entry needs FPU/MMU/ASIC work, the phase-12 hard gate stops and this ordering is re-derived.
