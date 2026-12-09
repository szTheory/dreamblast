# Phase 20: Float Breadth and Judge - Context

**Gathered:** 2026-12-05
**Status:** Ready for planning

<domain>
## Phase Boundary

Phase 20 executes the remaining single-precision (PR=0) forms: FDIV, FSQRT, FMAC, FLOAT, FTRC, FCMP/EQ, FCMP/GT, FABS, FNEG, FLDI0, FLDI1, FLDS and FSTS in the scene and program profiles (the diagnostic profile keeps refusing them), plus the SR.FD FPU-disable exception at EXPEVT H'800 (H'820 in a delay slot). Every executed float form is judged against admitted vectors or accounted for in a pre-written exclusion ledger. Hard cases get manual-cited literals written before code, a retained named-mutant lane, and determinism evidence across split budgets, reset and interleaved instances. Out of scope: PR=1, FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS, FPSCR enable bits and exception traps for arithmetic, new public API (API revision 6 stays), the compiled float guest extension (Phase 21).

</domain>

<decisions>
## Implementation Decisions

### Evidence order and gate
- Plan 1 writes no Core code: fixes the remaining-form list, per-form evidence route and ledger predictions, extends the exact-rational Python model (div, sqrt via integer isqrt, fmac, float, ftrc, neg, abs, compare, ldi), cross-checks the model against the corpus, and freezes predictions from encoding and initial state only, never from a Core run — **Reversibility:** costly — predictions and pins are referenced by every later plan and the lane fails on any change.
- Batches, each one Core change, one lane re-run and one line check: A = FD exception plus FCMP/EQ, FCMP/GT, FLOAT, FTRC, FABS, FNEG, FLDI0, FLDI1, FLDS, FSTS (the forms the Phase 21 guest needs, so a stop at the bound still ships the most useful set); B = FDIV and FSQRT; C = FMAC last. Batch A is the end-to-end tracer family for the hard gate (judged, literals, mutant) with a projected line total before batch B starts — **Reversibility:** reversible — order is a plan-level choice.
- Projected Core growth (estimate, not measured): about +80 for A, +65 for B, +60 for C, +40 contingency, ending near 2,815 against the 2,835 warn and 3,150 stop. The Core-bound stage limits are re-set per batch from measured totals — **Reversibility:** reversible — numbers are re-measured each batch.
- Extract one shared round-and-pack helper (used by mul, add, div, sqrt, fmac) at the start of batch B, and use mask-based decode rows so FSTS/FLDS/FLOAT/FTRC/FNEG/FABS/FSQRT/FLDI0/FLDI1 share rows — **Reversibility:** reversible — internal structure; the vector lane is re-run on every Core change.
- Re-run the integer judge hash, the float lane and the pins after every Core change (regression sweep as in Phase 19) — **Reversibility:** reversible.

### Numeric behavior (manual to be re-read before pinning)
- Pipeline for every arithmetic form: NaN screen, denormal operand flush (DN=1), exact computation, single rounding, result flush — **Reversibility:** costly — result bits are pinned by literals and vectors.
- Encodings to confirm against the manual before pinning: FDIV F003, FCMP/EQ F004, FCMP/GT F005, FMAC F00E (mask F00F); FSTS F00D, FLDS F01D, FLOAT F02D, FTRC F03D, FNEG F04D, FABS F05D, FSQRT F06D, FLDI0 F08D, FLDI1 F09D (mask F0FF). FDIV and FSUB are FRn = FRn op FRm; FCMP/GT sets T = FRn > FRm; FMAC is FRn = FR0 * FRm + FRn — **Reversibility:** costly — wrong encodings corrupt decode pins.
- FDIV: finite nonzero / 0 gives signed infinity; 0/0 and inf/inf give the canonical NaN; a flushed denormal divisor acts as zero. FSQRT: negative nonzero and -inf give the canonical NaN; sqrt(-0) is -0; a negative denormal flushes to -0 first. FLOAT: int32 FPUL to float with the rounding mode, never NaN or infinity. FTRC: truncate toward zero regardless of RM, saturate to H'7FFFFFFF / H'80000000, a denormal flushes to 0, writes FPUL. FCMP: flushed values, +0 equals -0, any NaN gives T=0, FRn unchanged. FABS/FNEG: sign-bit edit only, no NaN canonicalization, no flush. FLDS/FSTS: raw copy with FPUL. FLDI0/FLDI1: H'00000000 and H'3F800000 — **Reversibility:** costly — each is a pinned literal; items tagged unknown below are ledgered rather than guessed.
- Canonical NaN output H'7FBFFFFF; qNaN and sNaN inputs both give the canonical NaN; NaN payload patterns are ledgered and excluded from vectors, never rewritten — **Reversibility:** costly.
- FTRC of any NaN (quiet or signalling) returns H'80000000 per the manual's special-case table (research correction of the earlier recalled default H'7FFFFFFF); positive overflow and +infinity give H'7FFFFFFF — **Reversibility:** costly — pinned literal; corpus records that disagree go to the FTRC-disagreement ledger rule.
- FMAC is rounded once, using a wide exact adder (separate from fpu_add; the product is 48 bits and the exponent gap is large); the double-rounding case is both a Core literal and a model self-test; whether hardware is fused is unknown, so any corpus disagreement is ledgered — **Reversibility:** costly.
- Cause/flag policy stays as locked in Phase 19: arithmetic and the new forms never set FPSCR cause or flag bits and enable bits stay refused (`CAUSE-CLEAR` deviation re-asserted for Phase 20). A literal and a mutant prove none of the new forms touches FPSCR — **Reversibility:** costly — deviation from the manual stays owner-visible in docs.
- FLUSH-RULE: keep flush after rounding as the ledgered default, add one literal naming the edge (an exact value just under the minimum normal that rounds up to it), keep both variants in the model, re-run the model-versus-corpus cross-check per new form and record the result; if the manual text or a corpus record settles it, adopt that — **Reversibility:** costly — result bits at the edge change; stays owner-visible.

### FD exception
- With SR.FD=1 every FPU-space instruction (arithmetic, FMOV, FRCHG, FSCHG, LDS/STS/LDS.L/STS.L of FPSCR and FPUL, and the refused forms) raises the general exception at the general vector (VBR+H'100) with EXPEVT H'800, or H'820 in a delay slot, detected at decode before any read or write. FD takes priority over the unsupported stop and the FPSCR screen. Entry state: SPC is the instruction address (in a delay slot the address of the branch, pending branch dropped), SSR = SR, SGR = R15, MD, RB and BL set, FD and IMASK unchanged. SR.BL=1 at entry stays an unsupported stop as for TRAPA. Phase 19 tests that pin FD=1 as unsupported are repinned — **Reversibility:** one-way — guest-visible exception behavior and entry state are a published contract for guests; recorded with the manual citation and the repinned tests.
- Entry state must be checked against the manual and the existing exception-entry code before the first Core edit; the FPU-disable exception cannot be observed through the API snapshot, so tests read the handler's results from guest RAM — **Reversibility:** reversible — test method.

### Judging and ledger
- All 13 in-lane files (fdiv, fcmp-eq, fcmp-gt, fmac, flds, fsts, float, ftrc, fneg, fabs, fsqrt, fldi0, fldi1) move from in-lane-by-design to judged as their forms land; the 6 refused-form pins stay refused and the 11 PR=1 files stay excluded by name. A form with no corpus operand records is not counted as judged — **Reversibility:** costly — pinned counts.
- Reuse the ordered rule table; add `nan-pattern` and `ftrc-disagree` rules where counts need them, give every rule a manual citation and a pinned count; an unused rule must be declared as an absence; first matching rule wins; a changed count or unused rule fails the lane. Where a corpus record disagrees with a manual-cited literal, the manual literal stands, the Core follows it, and the record is ledgered by id under a `disagreements` list with a pinned count; an amendment after predictions are frozen is its own commit with a reason — **Reversibility:** costly.
- Independent oracles: Python Fraction arithmetic and `math.isqrt`, no host float, no `fma`, no code shared with the corpus record decoder or the Core; an own seeded boundary sweep is generated, never downloaded data; third-party data stays fetch-only and never committed — **Reversibility:** reversible — oracle internals.
- Corpus claims are agreement with an emulator-generated subset, never hardware accuracy; counted totals of admitted, excluded and unsupported vectors are reported in docs.

### Mutation lane and determinism
- A retained float mutation lane follows the existing textual exact-once anchor pattern (timer/paced/serial lanes) with a shared helper factored out rather than copied a fourth time: unmutated baseline control, zero-match, two-match and unchanged anchor controls, and a 1-ulp-wrong expected literal control, with the exit code and the `FAIL group=` line both required. Named mutants: round-to-nearest for round-toward-zero (group rounding), ignored DN (denormal), ignored FD (fd-exception), host NaN pattern (nan), singly-rounded FMAC replaced by two roundings (fmac), plus one extra cheap mutant per group. Each mutant is killed by its own group with the corpus lane disabled. Anchors are pinned by lane and id; control lines are pinned in the required-controls ledger — **Reversibility:** reversible — test infrastructure, pinned in its own ledger.
- Determinism group: full-state hashes (FR, XF, FPSCR, FPUL, registers, PC, RAM) are equal across split run budgets (1, 3, 7, N-1), after reset and re-run, and across two interleaved instances (different programs and rounding modes); a source scan forbids mutable static data, `fma`, `isnan`, `fenv`, `float` and `double` in the float code — **Reversibility:** reversible.

### API and docs
- API revision 6 stays: no header change and no new stop value. FD handling becomes guest-visible exception behavior and is documented, with the unsupported list (PR=1, FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS, enable bits) and the agreement-not-accuracy caveat, in public text with no requirement IDs or planning paths — **Reversibility:** one-way — public header and stop values are a published contract; staying unchanged keeps that door closed.

### Decided autonomously
- [Delivery] Q: "How many plans and in what order?" → Selected: "about 10 plans in about 7 waves: plan 1 oracles and predictions, batch A Core then judging, batch B Core then judging, batch C Core then judging, then mutants, determinism and a final line record" — plan count is easily changed by the planner.
- [Delivery] Q: "Where does the FD check sit?" → Selected: "once at the FPU decode arm before any state read or write, not as a table flag" — internal structure, undone by moving a check.
- [Verification] Q: "Where do mutant anchors and counts live?" → Selected: "pin tests and the required-controls ledger, as in Phase 19" — test metadata only.
- [Verification] Q: "Sweep inputs for the oracles?" → Selected: "exhaustive boundaries plus a fixed-seed generated set kept as source" — test data only.

### Claude's Discretion
The exact plan split inside each batch, helper names, and test file layout are left to planning.

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- src/db_fpu.c holds pure binary32 add and multiply with round, pack, overflow and flush logic (about 98 lines). tools/float_model.py is the exact-rational model with add, sub and mul. tests/vector_judge.c and tools/vectors.py implement the float lane with a pre-written ledger. The timer, paced and serial mutation lanes provide the anchor pattern. tests/test_float_pins.py and the required-controls ledger pin counts and lines.

### Established Patterns
- Literals written before code with recorded red runs; regression sweep after each Core change; integer judge hash pinned; public-text scan forbids requirement IDs and planning paths; inventory sentence in docs/verification.md equals tests/required-suites.json.

### Integration Points
- Decode table in src/db_cpu.c (174 rows of 255), `execute_fpu`, the FPU arm and exception entry code, pins for decode count and Core-bound constants in tests/test_core_bound.py and tools/linux_portable.py, the vector manifest, predictions and ledger fixtures.

</code_context>

<specifics>
## Specific Ideas

Core is 2,569 lines with a 3,150 stop; keep the Phase 21 compiled-guest needs (fcmp/gt, fcmp/eq, ftrc, float, sts FPUL,Rn, probably fdiv and fsqrt) in the earliest batches. Open owner-visible items carried forward: flush rule, cause/flag deviation, FTRC of NaN, 8-byte pair alignment against the manual text, LDS FPSCR evidence resting on hand-derived literals.

</specifics>

<deferred>
## Deferred Ideas

- PR=1 (double precision), FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS and arithmetic exception enables: not in v0.6.
- Compiled guest use of the new forms and the scene profile's unsupported-string revision: Phase 21.

</deferred>
