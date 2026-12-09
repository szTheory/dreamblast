# v0.6 upstream game plan: Single-Precision Float (Phases 19-21)

**Date:** 2026-12-04. Synthesis of four specialist reports plus an adversarial pass. Read before discussing or
planning any v0.6 phase. Nothing here replaces discuss-phase; "Confirm" items are decisions it must still take.
Labels in the reports: [OBS] read from a source, [INF] inferred, [UNK] unknown.
Reports: [FPU semantics](V06-FPU-SEMANTICS.md), [verification](V06-FLOAT-VERIFICATION.md),
[implementation source](V06-FLOAT-IMPLEMENTATION.md), [guest, API and delivery](V06-GUEST-API-DELIVERY.md).
Earlier evidence reused, not repeated: [NEXT5-DIFFERENTIAL-CPU](NEXT5-DIFFERENTIAL-CPU.md).

## Selection

Owner selected single-precision float over Holly/vblank on 2026-12-04. Holly stays the next candidate (v0.7).

## Convergence (all four reports agree)

- Scope is PR=0 single precision only. FIPR, FTRV, FSCA, FSRRA, FCNVSD/DS and every PR=1 form stay tested stops.
- Reset FPSCR is H'00040001 (round toward zero, DN=1). SH-4 NaN encoding is inverted; use own NaN predicates.
- FMAC rounds once. A host `fma`, host `isnan` or host rounding mode is rejected: no per-instance control.
- API revision 6 stays unchanged: no FPSCR/FR snapshot fields, no new stop value; guests report through RAM.
- The primary evidence is the pinned third-party corpus (41 single-precision files, 20,500 records, plus 8
  FPUL/FPSCR transfer files), with own manual-cited literals where the corpus is thin or wrong.
- Positive journey: an original compiled C float guest (`-m4-single-only -fno-math-errno`, no libgcc) whose
  expected values come from an independent exact-rational Python model. No public-domain outside float program
  was found; allow one time-boxed hunt only.

## Recommendations (one per decision)

| Decision | Recommendation | Basis |
|---|---|---|
| Float source | Write own C17 binary32 code in a new private `src/db_fpu.c`: pure functions on `uint32_t`, rounding mode passed in, no globals. TinyEMU SoftFP (MIT) copy is the fallback if the tracer overruns, and only after the license decision. | No project license exists; a copy would be the first third-party source file. Stock TinyEMU is not strict C17 clean, so a copy is a modified copy anyway. |
| Oracles | TinyEMU, SoftFloat, TestFloat, QEMU refs are fetch-only oracles, never committed; the Core must not use SoftFloat (that makes TestFloat circular). | Verification and implementation reports. |
| Structure | SH-4 wrapper (DN, NaN, FD, PR/SZ/FR, stop-on-unsupported) in `db_cpu.c`; state `fr[32]`, `fpscr`, `fpul` in the private machine. About 40 new decode rows keep the table under the 255 one-byte index limit. | Implementation report. |
| FPSCR policy | Refuse at the FPSCR write (state unchanged) for PR=1, SZ=PR=1, RM=2/3, DN=0 and any enable bit, so reachable state keeps PR=0, DN=1, Enable=0, RM in {0,1}. | FPU report; removes denormal-input and enable-trap modelling from v0.6. |
| FD | Model the general FPU-disable exception (H'800, H'820 in a delay slot, VBR+H'100) with own manual literals; the corpus FD=1 half is excluded, not rewritten. | FPU and verification reports. |
| NaN and FD rewrites | Exclude, do not rewrite, in the vector lane. Report the FD=0-as-recorded count as primary. | Verification report. |
| FTRC | Follow the manual saturation with own literals; exclude and label the corpus disagreement. | FPU report. |
| Cause/flag bits | Confirm in discuss-phase: manual clears cause at the start of the nine arithmetic ops; verification report prefers not modelling cause/flag. Recommendation: keep written bits on LDS, document that arithmetic does not set cause/flag, test the stale-bit pattern. | Reports differ; Flycast PR 2531 is the footgun. |
| Profiles | Float in the scene and program profiles; the diagnostic profile keeps refusing. | Delivery report. |
| Core bound | Stop rule 3,150 total lines in `src/` and `include/` (+856 from 2,294); warn at 90%. Any approved third-party copy is counted separately. | Both implementation and delivery reports (3,150 vs 3,194; take the lower). Confirm whether the bound counts total or inserted lines. |
| Phase shape | Three phases: 19 float tracer (state, transfers, FADD/FSUB/FMUL, FMOV, a pixel through the installed SDK), 20 breadth and judge (remaining forms, pair moves, vector comparison, literals, mutation lane), 21 full compiled guest, debt and closeout. | Delivery report. |
| Debt | Triage the 16 deferred review findings into three buckets; fold the two untested Linux/throughput suites and one Linux run at HEAD. Hosted CI, native arm64 Linux, LaunchServices and the old native lanes stay out. | Delivery report. |
| Optional lanes | GCC torture float lane and GNU sim tests are non-blocking; TestFloat and QEMU `float_madds.ref` need one more small fetch (about 2 MB). | Verification report; fetch is an owner/discuss approval. |

## Shift-left checks (before any Core edit)

Write and self-test the Python exact-rational model; run the corpus census and compute the float file hashes
(about 26 MB, hash-only manifest entries); pre-write the exclusion ledger with predicted counts; pin the
existing MUTANT lines; compile and link the float probe and list its opcodes (done: fmov, fadd, fsub, fmul,
fdiv, fneg, fabs, fcmp/gt, float, ftrc, lds/sts FPUL, fsqrt, no FPSCR/fschg code). The guest must set round
to nearest explicitly or compute under round toward zero and pin `-ffp-contract`. Re-run the vector lane on
every Core change. Native checks run in the background only.

## Adversarial pass (main risks and stop rules)

- Vectors pass but no adopter program ships: Phase 19 must put a pixel through the installed SDK; Phase 21 is
  not optional.
- The corpus never sets FPSCR cause/flag bits and about half is excluded, so agreement says nothing about them
  and hard cases are thin: own literals and TestFloat are required, not decoration.
- The generator host may share the Core's FMAC/FTRC/FSQRT behaviour: each gets its own independent oracle and
  a double-rounding literal ((1+2^-12)^2 with addend -(1+2^-11) gives 2^-24).
- A model sharing the Core's bug, GCC constant folding or `fmac` contraction making a guest pass wrongly:
  separately derived model, pinned flags, a 1-ulp control that must fail, a round-to-nearest mutant.
- Size and scope creep (libgcc, double, FIPR): refused as tested stops; if Phase 19 exceeds one executor or the
  Core passes the bound, ship moves, FD and add/sub/mul only and rescope.
- Claim limit: agreement with an emulator-generated corpus subset, never hardware accuracy.

## Decisions discuss-phase and the owner must still confirm

1. Own code versus TinyEMU copy (recommend own, measured at the tracer); license-before-copy if a copy is used.
2. Core bound: total versus inserted lines (recommend total, 3,150).
3. One more small fetch for TestFloat/SoftFloat tarballs and QEMU refs (recommend yes; fetch-only, not committed).
4. Cause/flag policy and the FTRC NaN result (see table).
5. Whether a bounded hunt for a public-domain float outside program is worth one plan (recommend one time box).
6. Guest startup FPSCR (recommend the guest sets what it needs; the profile does not pre-seed it).
