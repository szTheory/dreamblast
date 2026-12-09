# v0.7 upstream game plan: Holly Interrupts and Progressive Vblank (Phases 22-24)

**Date:** 2026-12-05. Synthesis of three specialist reports plus an adversarial pass. Read before discussing or
planning any v0.7 phase. Nothing here replaces discuss-phase; "Confirm" items are decisions it must still take.
Labels: [OBS] read from a source, [INF] inferred, [UNK] unknown.
Reports: [Holly/SPG semantics](V07-HOLLY-SEMANTICS.md), [verification](V07-VERIFICATION.md),
[outside program and guest](V07-OUTSIDE-PROGRAM-GUEST.md). Earlier evidence reused:
[NEXT5-HOLLY-SOURCES](NEXT5-HOLLY-SOURCES.md), [V06-GAME-PLAN](V06-GAME-PLAN.md).

## Selection

Rolling-roadmap candidate, taken because no stronger candidate appeared: it is the first visible journey and the
interrupt path already exists (v0.4). Needs the owner to accept community-grade Holly evidence (see Decisions).

## Convergence (all three reports agree)

- Slice is progressive only: ISTNRM bits 3 (vblank-in) and 4 (vblank-out), write-1-clear, latched while masked,
  IML2/4/6 NRM masks, SPG_LOAD, SPG_VBLANK_INT, SPG_STATUS line field. HBlank, interlace/PAL, ISTEXT/ISTERR sources,
  status bits 10 and up, other events, mid-frame retiming and sub-word accesses are tested stops, not silent zeros.
- Delivery reuses the v0.4 rule (level > IMASK, BL=0, VBR+0x600, IMASK unchanged); IRL is a pure function of
  IST & IML (levels 6/4/2 give INTEVT 0x320/0x360/0x3A0); level-triggered, so an uncleared source re-enters.
- Time is declared, not measured: 27 MHz pixel clock against the TMU's 200 MHz, 1 retired instruction = 1 Iclk,
  event time = anchor + ceil(pixels*200/27) in uint64 (no float), wrap length count+1 a declared choice, about
  6,356 retired per VGA line and 3.34 M per frame. Oracles may pin the 21-to-520 line distance only.
- Evidence: the SH-4 half is vendor-cited; the Holly/SPG half is community-grade with shared lineage. Claims are
  "agrees with community-grade sources", never hardware accuracy. No third-party vector corpus exists for Holly.
- The roadmap's named outside program, Comstedt `video.s` (public domain per its page), never touches vblank, so
  it cannot be the primary acceptance. It needs one ROM font call, cable-port reads and PREF.

## Recommendations (one per decision)

| Decision | Recommendation | Basis |
|---|---|---|
| Code home | New private `src/db_holly.c`; one interrupt-select function replaces the TMU request path; scene-style profile only | Semantics report |
| Oracle | Own cited literals from C/N/L/K first (each tagged with source keys and grade), emulators corroborate only, conflicting rows become stop tests; add a ~120-line independent Python SPG schedule model committed before the Core change; model and C suite read one literal table | Verification report |
| Mutation lane | About 22 named mutants (swapped in/out bits or fields, wrong level or INTEVT, auto-clear on accept, no latch while masked, write-0-clears, wrap off-by-one, IMASK changed on accept); asymmetric guest values (in=260, out=21 plus a second pair) so swaps are killable | Verification report |
| Tie-break and order | Highest level wins; IRL above TMU0 on a tie (manual Table 19.5); fixed TMU-before-SPG order at a shared boundary; documented as declared | Semantics and verification |
| Journey | Primary acceptance is an original compiled C guest through the installed SDK: program SPG, enable IML6, handler counts frames and clears the source, tile bar, TMU0 delta cross-check. `video.s` is the last, droppable outside-visibility gate | Guest report |
| Scan-out | In but narrow: a table of named framebuffer tuples (existing 320x240 RGB565 and VGA 640x480 RGB555); interlace, SOF2, borders and the VRAM alias window stay out; a coloured control is required because white and black are format-blind | Guest report |
| Profile and API | One new superset profile for the video journey; scene, program and diagnostic profiles frozen. API revision 7 only if needed, additive: profile id, one format enum, max-frame constant; no new function, no struct change, no snapshot fields | Guest and semantics (semantics says 6 can stay; decide in Phase 22) |
| ROM font | If `video.s` stays: a declared shim stub at the font vector returning an original sparse font table; never copy the Sega ROM font; the reader format comes from the program itself | Guest report |
| Core bound | Raise the stop rule: total lines in `src/` and `include/` stop at 3,500 (now 2,767; Holly target at most +250, stop rule +350; scan-out and shim about +150); warn at 90% | Semantics 180-300, guest 500-650 combined |
| Phase shape | 22 tracer: Holly state, SPG schedule, interrupt delivery, literals and model, first frame-counting guest; 23 breadth: stops, mutation lane, scan-out tuples, compiled video guest through installed and relocated SDK; 24 outside gate (`video.s`, droppable), carried debt, closeout | Guest report, merged with verification |
| Debt | Triage the carried items (P18-WR-04, WR-08, WR-09, IN-01, P19-IN-02, P19-IN-04, declined Phase 21 findings); P19-IN-04 trigger is a float-touching change, so it stays deferred. One Linux portable run at the final reference as in v0.6 | Prior milestone practice |
| Cheap checks first | Model self-test, literal three-way provenance, token lint, compile-only gates, core-bound check, then the split sweep; run mutants concurrently, each restricted to its killing group. Suite count 64 to about 70 | Verification report |

## Adversarial pass (main risks and stop rules)

- Journey passes but proves nothing: `video.s` can finish with no interrupt code run; a constant SPG_STATUS can pass
  by budget exhaustion; a font model that shares the shim's table; a TMU cross-check that agrees only because both
  use one declared ratio; a reset that forgets the shim. Each has a named negative control in the reports.
- Every clock constant (27 MHz, 200 MHz, count+1, CPI 1) is declared. The guest must be unable to claim real frame
  rate. Frame time of 3.3 M retired exceeds the 1 M call budget, so a frame is four run calls; tests must say so.
- Requiring FB_R_CTRL bit 23 before SPG_LOAD may stop a real init order (KOS order [UNK]); guests polling status
  bits 11-13 will spin. Both are tested stops; relax only on evidence.
- Hand-handler without read-back re-enters on hardware but not in the Core: documented divergence, not a pass.
- Size: Holly stop +350. If Phase 22 exceeds one executor or passes the bound, drop scan-out tuples and the outside
  gate and rescope.
- Stop rule (verification): if bit 3 or bit 4 cannot be backed by two lineages, or an in-slice row has an unresolved
  source conflict, stop and ask for a hardware measurement or a vendor-document ruling.
- Not qualified: hardware accuracy, interlace/PAL, HBlank, PVR/TA rendering, AICA, Maple, disc, ELF, KOS.

## Decisions discuss-phase and the owner must still confirm

1. Owner: community-grade Holly evidence satisfies the roadmap's swap trigger for this slice (recommend yes, labelled).
2. Owner: Sega developer documents already cited in older notes stay as links, nothing in the v0.7 slice depends on
   them (recommend keep; no re-source needed for this scope).
3. Core bound 3,500 total (recommend); inserted-versus-total stays total.
4. Whether the `video.s` gate stays in scope or is dropped up front (recommend keep as droppable Phase 24 gate).
5. API revision 7 versus staying on 6 (decide at the Phase 22 tracer).
6. The ROM font shim: declared original table (recommend) versus dropping `video.s`.
7. Run the real `video.s` and log its register writes before writing the shim (one plan).
