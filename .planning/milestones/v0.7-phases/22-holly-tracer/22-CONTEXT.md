# Phase 22: Holly Tracer - Context

**Gathered:** 2026-12-05
**Status:** Ready for planning

<domain>
## Phase Boundary

HOLLY-01, HOLLY-02, SPG-01, VER-01, VER-03: a video profile holds ISTNRM bits 3 and 4 and the IML2/4/6 NRM masks plus a progressive vblank-in and vblank-out schedule on a declared 27 MHz against 200 MHz clock; an unmasked vblank enters the existing exception path at the documented INTEVT and level; own cited literals and an independent Python schedule model are committed before any Core change; one original frame-counting guest runs through the public API across several run calls.
Out of scope: HBlank, interlace and PAL, ISTEXT and ISTERR sources, other Holly events, PVR and TA rendering, Maple vblank trigger, NAOMI-class systems, scan-out tuples, compiled C video guest (Phase 23), the outside gate (Phase 24), hosted CI, publication.

Sources: ROADMAP Phase 22, REQUIREMENTS, AUTONOMY.md, and the v0.7 game plan with its three specialist reports and adversarial pass (research/V07-*.md, gathered 2026-12-05). Labels: [OBS] observed, [INF] inferred, [UNK] unknown.
</domain>

<decisions>
## Implementation Decisions

### Plan gate and order
- Hard gate before any Core edit, in this order: (1) literal table with source keys, grades and `derived:` tags; (2) `tools/spg_model.py` written and self-tested, with its predicted event table pinned by hash; (3) verification stop rule applied to bits 3 and 4; (4) run the real Comstedt `video.s` with register writes logged (one plan, input to Phase 24 only, nothing is admitted or committed from it); then the Core tracer. — **Reversibility:** reversible — plan files regenerate before execution.
- Riskiest assumption first: one unmasked vblank delivered through the existing path to a counting handler before any breadth. Phase 23 starts only after the tracer guest passes. — **Reversibility:** reversible — ordering only.
- Stop and report (owner decision) if bit 3 or bit 4 lacks two source lineages, an in-slice row has an unresolved source conflict, the tracer needs a struct change, a host clock, a copied library or an unlicensed third-party corpus, or Phase 22 exceeds one executor or the 3,500 total Core line bound. — **Reversibility:** one-way — proceeding past a failed stop rule bakes an unsourced belief into every later test.

### Oracle and evidence grade
- Own cited literals written first from sources C, N, L, K and R of the NEXT5 ledger, each row tagged with source keys, a grade (`vendor`, `community-2+`, `community-1`, `declared`) and a `derived:` name; emulators corroborate only; a row with an unresolved conflict leaves the slice and becomes a stop test. The C suite, the model and a fixture JSON read one table, and a provenance test fails on three-way disagreement or an untagged literal. — **Reversibility:** costly — the literal table is the contract every later test and mutant reads.
- Claim wording: "agrees with community-grade sources sharing a reverse-engineering lineage plus the Renesas manual; no hardware measurement". Never "hardware accurate", cycle accurate, or a 59.94 Hz claim. Owner accepted community-grade evidence for this slice when v0.7 was selected. — **Reversibility:** reversible — wording.
- Clean-room: emulator source is not read while writing Core code; a fresh-context reviewer re-derives three random literal rows from the cited sources without seeing the table.

### Core shape
- New private `src/db_holly.c` with Holly state; one interrupt-select function replaces the TMU-only request path; video is a scene-style superset profile and scene, program and diagnostic profiles stay frozen. — **Reversibility:** costly — profile identity feeds refusal tables, snapshots of behavior and every consumer.
- Delivery reuses the v0.4 rule (level above SR.IMASK, BL=0, VBR+0x600, IMASK unchanged); IRL is a pure function of IST AND IML, level-triggered so an uncleared source re-enters; highest level wins, IRL wins a tie with TMU0, fixed TMU-before-SPG order at a shared boundary, documented as declared.
- Time: event time is anchor plus ceil(pixels times 200 divided by 27) in uint64 with no float; wrap length is count+1 (declared); one retired instruction is one Iclk (declared); the 21-to-520 line distance is the only schedule value an oracle may pin; a frame is about 3.34 M retired so it spans several 1 M-instruction run calls and tests state this. — **Reversibility:** costly — clock constants are public declared behavior.
- API revision stays 6 unless the tracer proves a need; any revision 7 is additive only (profile id, one format enum, max-frame constant; no new function, no struct change, no snapshot fields). Decision taken at the tracer. — **Reversibility:** one-way — a published revision cannot be withdrawn.
- Core line bound: total across `src/` and `include/` stops at 3,500 (now 2,767; Holly target at most +250, stop rule +350), warn at 90 percent (3,150), checked in every plan.

### Frame-counting guest
- One original assembled guest through the public API: programs SPG_LOAD and SPG_VBLANK_INT with asymmetric values (in=260, out=21 plus a second pair), unmasks the level-6 vblank, handler counts frames and clears the source; the count is correct across several run calls; the same guest with the interrupt masked does not count. Negative controls: wrong expected count, constant SPG_STATUS, uncleared source re-entry. — **Reversibility:** reversible — a test fixture.

### Amendments after plan check (2026-12-05)
- Owner ruling: "two source lineages" for ISTNRM bits 3 and 4 is read as KallistiOS asic.h plus at least one emulator, independence unproven, claim labelled community-grade shared lineage with no hardware measurement. Plan 22-03 may PASS on this reading and records it; it stops and asks only if a row has an unresolved conflict or either bit lacks even this. — **Reversibility:** one-way — the whole slice rests on it.
- Interrupt select shape: a separate Holly block inserted before the unchanged TMU block that fires TMU first and applies highest level wins and IRL wins a tie. This is behaviourally the locked single selection rule and keeps the pinned mutation anchors byte-identical. It amends the earlier wording "replaces the TMU-only request path". — **Reversibility:** costly — replacing later means re-pinning three anchors.
- Stop rule "struct change" means a public API struct or snapshot field. Private db_machine fields are allowed. — **Reversibility:** reversible — wording.
- The fresh-context re-derivation of three rows is mandatory: no same-context fallback; if no subagent can be spawned the plan stops.
- No plan may raise CORE_LIMIT or any line limit to admit an overrun; a total above 3,117 stops the phase for an owner decision.

### Decided autonomously
- [Checks] Q: "Cheap checks first?" -> Selected: "Model self-test, literal provenance and token lint run before the C suite and sweeps" - ordering of checks.
- [Delivery] Q: "How are agents sequenced?" -> Selected: "One executor at a time, sequential waves, no worktrees; native and container runs in the background only" - execution policy.
- [Tests] Q: "Where do new suites live?" -> Selected: "New files named for Holly and SPG, appended to the required-suites inventory and ledger in the same commit" - renamable with one inventory edit.
- [Docs] Q: "Where is the evidence documented?" -> Selected: "A Holly and SPG section in docs/verification.md with the declared-token list" - prose is editable.
- [Outside gate] Q: "What happens with video.s output in this phase?" -> Selected: "A register-write log only, kept as a research record; the font shim is Phase 24" - no Core dependency.

### Claude's Discretion
Plan-internal task splitting, literal-table file format, handler instruction sequence, exact second asymmetric line pair and cost-table layout are at Claude's discretion within the rules above.

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- src/db_cpu.c exception and interrupt acceptance path and TMU request path from v0.4; tests/mutation_lane.py shared lane helper; tools/float_model.py as the model pattern; tests/test_timer_state.c literal and `derived:` tagging; tests/test_timer_metadata.py provenance suite pattern.

### Established Patterns
- Literals and controls before code with recorded red runs; hash-pinned inputs; append-only ledger pin in tools/verification.py; tier arrays in tests/required-suites.json; background-only native checks; serial Release and sanitizer runs.

### Integration Points
- src/db_internal.h profile table, CMake suite registrations, tests/required-suites.json, docs/verification.md, README limit strings, core_bound suite.
</code_context>

<specifics>
## Specific Ideas

Asymmetric in and out lines (in=260, out=21) so swapped bits or fields are killable; a masked-guest negative control; the 21-to-520 line distance pinned.
</specifics>

<deferred>
## Deferred Ideas

- Scan-out tuples, stop table, mutant lane and compiled video guest (Phase 23).
- video.s run, font shim, debt triage and closeout (Phase 24).
- HBlank, interlace and PAL, ISTEXT and ISTERR, PVR and TA, Maple vblank trigger.
</deferred>
