# Phase 23: Holly Breadth, Scan-Out and Compiled Video Guest - Context

**Gathered:** 2026-12-05
**Status:** Ready for planning

<domain>
## Phase Boundary

HOLLY-03, SPG-02, SPG-03, VID-01, VID-02, VID-03, VER-02: pin and test every access outside the modelled Holly and SPG slice as an unsupported stop with the machine unchanged; SPG_STATUS line bits; determinism across split budgets, reset and two interleaved instances; the TMU-before-SPG order at a shared boundary; scan-out of the 320x240 RGB565 tuple and a VGA 640x480 RGB555 tuple from a named-format table; an original compiled C video guest through installed and relocated SDK consumers with failing controls; a retained lane of about 22 named mutants.
Out of scope: HBlank, interlace, PAL behaviour, ISTEXT/ISTERR sources, PVR/TA rendering, outside-program gate and font shim (Phase 24), hosted CI, publication, NAOMI-class systems.

Sources: ROADMAP Phase 23, REQUIREMENTS, AUTONOMY.md, Phase 22 CONTEXT/SUMMARYs/VERIFICATION, research/V07-*.md, and four specialist reports gathered 2026-12-05 (device breadth, scan-out, compiled guest and SDK, adversarial verification). Labels: [OBS] observed in source, [INF] inferred, [UNK] unknown.
</domain>

<decisions>
## Implementation Decisions

### Wave order and gates (one executor at a time, no worktrees, native runs in the background)
- W0 plan: pin the stop table (observed stop code per row), the mutant list with killing groups and cases, the asymmetry lint, the 859-column schedule case from the independent model, and a line-record stage at 2,938, all before any Core edit. W1: stops red first, then only the missing Core edits, plus the mutant-lane skeleton. W2: determinism groups. W3: full mutant lane and its self-controls, inventory and ledger updates. W4: scan-out (droppable). W5: compiled guest, installed and relocated consumers, controls. W6: final Release then sanitizer check, line record, docs. — **Reversibility:** reversible — sequencing.
- Re-run the Phase 22 literals, model and tracer guest on every Core change (`holly-fast`: provenance, model, `holly_state --group tracer`); full groups run in the plan check. Mutant lane runs in the portable tier only, never concurrently with the full check.

### Refusal table (HOLLY-03, SPG-02)
- Pin one table with the observed stop reason per row; do not unify stop codes. Value refusals stop as unsupported opcode; unmapped words, sub-word and unaligned accesses stop as load or store fault. The requirement's "unsupported stop" is read as "a tested stop with nothing changed", with the code named per row. [OBS: both mechanisms exist today] — **Reversibility:** costly once pinned (stop codes are observable).
- Already refusing, needing tests only [OBS]: IML bits outside 3 and 4 (including bit 5), STATUS write, different LOAD or VBLANK_INT while running, stray LOAD bits, LOAD line above vcount, SPG_HBLANK_INT, ISTEXT/ISTERR mask words, sub-word and unaligned, SOF2, border, SPG_CONTROL, VRAM 64-bit alias. Accepted-and-ignored rows are pinned too: ISTEXT/ISTERR writes, ISTNRM bits other than 3 and 4.
- New Core work (small): reject LOAD and VBLANK_INT values that are not the one declared progressive 640x480 class (PAL shapes), and refuse SPG_LOAD in the video profile while FB_R_CTRL bit 23 (27 MHz clock) is clear. Do not add retiming code: mid-frame retiming is the existing different-value refusal. Do not widen accepts to ease a test and no catch-all address-range refusal.
- A refused access leaves the snapshot, RAM, Holly wake and TMU state byte-identical.

### SPG_STATUS and determinism (SPG-02, SPG-03)
- No Core change for the line: bits 9:0 are the current line, bits 10 and up are zero by construction once PAL is refused. Add a boundary sweep against the independent model at the anchor, line boundaries, the wrap and the exact event instruction. Bits 8:0 other flags (field, blank, vsync) are zero by declaration, labelled declared not sourced.
- Split-budget test compares a run split at event-1, event and event+1 and at a delivery boundary against an unsplit run (snapshot, STATUS, ISTNRM). Reset postcondition: ISTNRM, masks, LOAD, VBLANK_INT and the running flag are zero, profile and image kept; a reset mid-frame then re-run matches a fresh instance. This reset postcondition is a declared simplification, recorded as such. Interleaved test runs two instances with different programs and different budget sequences against each own solo run; add a file-scope mutable state check for the Holly and TMU code.
- TMU-before-SPG order: build the coincidence from observed event times (run the first instance until bit 3 latches, read retired, program TCOR on a second instance to underflow at that instruction), never from the declared ratio. Cover Holly higher, TMU higher and equal levels. Mutant: swap the two fire calls. — **Reversibility:** reversible — tests.

### Scan-out (VID-01, VID-03)
- Build last among Core plans with a pre-declared drop rule: if after the stops plan the total is above 3,040, or scan-out would pass the phase stop, drop the VGA row and the revision bump, and keep the existing 320x240 tuple (the compiled guest uses it, so VID-02 never depends on VGA).
- Static table of named rows (id, FB_R_CTRL pattern with bit 23 masked in the video profile, FB_W_CTRL, FB_R_SIZE, width, height, bytes, format enum); `db_copy_framebuffer` takes geometry from the row; the scene profile keeps its exact tuple check and still refuses the VGA tuple. The VGA FB_R_SIZE is derived (`derived:` tag) by the same formula that yields 0x13bc9f. The VGA FB_R_CTRL and FB_W_CTRL words and RGB555 K-bit behaviour are [UNK]: cite a source with a grade or mark them declared; no unsourced value enters a claim.
- Colour controls are test-side: an independent per-format decoder compares asymmetric words (0x1234, 0x07E0, 0x03E0, 0xF800) at row-asymmetric positions, with cross controls (565 data with the VGA size and the reverse) that must stop, and a mutant that flips a row's format.
- Interlace, SOF2, borders, the VRAM alias window and format bits 3:2 equal to 2 or 3 stay tested stops. Scan-out is a memory observation, not synchronised to the SPG.
- Public API: revision 7, additive only, as already allowed in the Phase 22 decisions: one RGB555 format enum value, one max-frame byte constant, and the public video profile id constant the consumer needs. No function, struct or snapshot change; the header digest pin is updated in the same plan; every pin of revision 6 or format 1 is audited. If the VGA row is dropped, the format enum and max-frame constant are dropped with it; the video profile id constant may still land for the compiled guest consumer. — **Reversibility:** one-way once published.

### Compiled video guest (VID-02)
- Clone the timer-paced guest recipe as new files (guest C, linker script copied byte for byte, manifest, `tools/video_guest.py`, `tests/consumer/video.c`, installed and relocated wiring); do not refactor the paced files or touch their recipe pins. Pinned toolchain only, no new dependency, original code, no assets.
- Handler stays within R0-R7 (no multiply, divide or libgcc), writes INTEVT and TCNT0 to a mailbox, clears ISTNRM bit 3, draws an 8-tile binary frame-count bar (green set, red clear) on the 320x240 RGB565 frame, increments the frame count last. Entry programs SPG, clears and unmasks bit 3 at level 6, sets VBR, starts TMU0, then loads SR from a named const word.
- Oracle: a hand-written pixel model plus a pinned SHA-256 of one frame from the independent Python model. TMU0 cross-check does not use the declared 27 and 200 numbers: consumer-observed retired counts against the timer divisor relation, plus a nominal-figure band labelled community-nominal not measured; the claim is coherence with the declared model, never hardware accuracy. The plan states whether the Core implements 3,336,666/7 retired per frame.
- Controls, each run installed and relocated: wrong expected value, unsupported profile (the same image under the scene profile), no tick (SR patched to mask), wrong TMU band. Each must fail before the guest counts as evidence. Check first that TMU0 accepts the reload the cross-check needs [UNK]. Add the deferred local-tier assembler crosscheck for the tracer guest arrays (assembler text written by hand, not regenerated from words).

### Mutant lane (VER-02)
- Use `tests/mutation_lane.py` unchanged in a new holly lane test with exact-once anchors, group-restricted runs and a case id per mutant (group-only matching is too weak). Candidate list of 26 from the adversarial pass, triaged to about 22; each has a recorded non-equivalence reason; the `d/200*27` split form is excluded as an equivalent mutant. The +25 versus +26 mutant is killed by a new 859-column schedule case (the 858-column programs cannot separate it: every event pixel is a multiple of 3).
- New groups: `stops`, `determinism`, `profiles`. Asymmetry lint in the metadata test: in differs from out, columns not a multiple of 3, distinct IML values and IMASK levels, non-uniform mailbox sentinels. Self-controls copied from the float lane (zero-match anchor, double-match anchor, unchanged edit, comment-only survivor, wrong literal, wrong group). Four workers, measure per-mutant cost in the first slice.

### Core line budget
- Current total 2,938. Effective phase stop is 3,150, the existing hard `CORE_LIMIT`; the milestone bound of 3,500 stays and no limit is raised by any plan. Estimated need +60 to +140. Staged records: `p23-gate` 2,938, `p23-stops` at most 3,010, `p23-scanout` and `p23-final` at most 3,150; above any stage limit the plan stops and returns to the owner. Phase 24 keeps a reserve for carried-debt fixes. — **Reversibility:** reversible until a plan commits against it.

### Decided autonomously
- [Tests] Stop-table and mutant-table are data fixtures consumed by the tests, reviewed before Core edits.
- [Docs] The Holly section in docs/verification.md is extended; the TMU-before-SPG order moves from declared-untested to tested.
- [Delivery] The 22-VERIFICATION human item (db_read_memory Holly refusal) was accepted by the owner on 2026-12-05 and is closed.

### Claude's Discretion
Plan-internal task splitting, fixture file formats, handler instruction sequence, tile geometry details and cost-table layout within the rules above.

</decisions>

<specifics>
- Claim wording stays "agrees with community-grade sources sharing a reverse-engineering lineage plus the Renesas manual; no hardware measurement". Never hardware accurate, cycle accurate, or a 59.94 Hz claim.
- Evidence limits carried from Phase 22: bits 3 and 4 rest on the owner's KallistiOS-plus-emulator reading; the latch-while-masked row is emulator behaviour.
</specifics>

<deferred>
HBlank behaviour, interlace/PAL support, ISTEXT/ISTERR sources, rendering, outside gate and font shim (Phase 24), hosted CI.
</deferred>
