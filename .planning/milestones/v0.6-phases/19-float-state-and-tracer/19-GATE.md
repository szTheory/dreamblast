# Phase 19 Hard Gate Record

Written by plan 19-02 before any Core edit. Every row names the command and its observed result. Corpus composition: 49 judged-set files (36 judged in this phase plus 13 in-lane forms left to the next float phase), 6 refused-form pins, 11 files excluded by name; 49 + 6 + 11 = 66 of the 233-file listing.

## Hard-gate checklist

| # | Item | Command | Observed |
|---|------|---------|----------|
| 1 | Model self-test | `python3 -I tests/test_float_model.py` | `PASS: float_model literals=211 controls=4` |
| 2 | Manifest verify | `python3 -I tools/vectors.py verify --lane float --manifest tests/fixtures/sh4/vector_float_manifest.json --corpus build-vectors/sh4` | `PASS: vectors verify files=49` and `PASS: vectors verify refused_pins=6`; selection at fetch: listing 233, judged 49, refused 6, excluded 11 (`49 + 6 + 11 = 66`); 91,802,000 bytes transferred in the one authorised fetch; combined digest matched the locked value; 55 files installed in the ignored corpus, none tracked |
| 3 | Integer lane untouched | `python3 -I tests/test_vectors.py --harness build/db-vector-judge` | `PASS: vector_contract controls=77/77 rejected`; integer manifest and ledger unchanged against HEAD; integer judge output hash stored in the ignored corpus directory and re-checked equal |
| 4 | Census recorded | `python3 -I tools/float_census.py --corpus build-vectors/sh4 --manifest tests/fixtures/sh4/vector_float_manifest.json --report-out FILE` | counts-only report in 19-CENSUS.md; layout cross-checked against the harness source (8 constants) |
| 5 | Predictions committed with the Core commit | `python3 -I tools/float_census.py ... --check tests/fixtures/sh4/vector_float_predictions.json` | `PASS: float_census files=49 judged=36 refused_by_design=13 refused_pins=6 admitted=1121 excluded=16879 layout=8`; predictions carry Core commit e1d5c14fc33f9f2da00c5e4b7957a7dd0d25fc95 (output of `git log -1 --format=%H -- src include`); committed in 2c695ec before any float Core edit |
| 6 | Anchors pinned, exactly once | `python3 -I tests/test_float_pins.py --group all --stage none` | `PASS: float_pins rows=20 anchors=45 words=6 controls=6` |
| 7 | Float probe opcode list | recorded from the research trial | Allowed in the guest: `fmov.s @Rm,FRn`, `fmov FRm,FRn`, `fmov.s FRm,@Rn`, `fmov.s @Rm+,FRn`, `fmov.s @(R0,Rm),FRn` and register-to-memory stores, `fadd`, `fsub`, `fmul`, `mova` and `add #imm,Rn` for addressing. Must not be emitted (next float phase): `fcmp/gt`, `fcmp/eq`, `ftrc`, `float`, `sts FPUL,Rn`. Under the single-only ABI float arguments arrive in fr4 and fr5 |
| 8 | Core untouched | `git diff --quiet HEAD -- src include` | exit 0 |
| 9 | Model versus corpus | `python3 -I tools/float_census.py --corpus build-vectors/sh4 --manifest tests/fixtures/sh4/vector_float_manifest.json --cross-check` | `PASS: float_census cross-check compared=211 agreed=211 disagreed=0 flush_after_only=0 flush_before_only=0` (fadd 63, fsub 72, fmul 76; screened to SR.FD=0, rounding mode 0 or 1, DN=1, no NaN; every unrelated register, the FPSCR and FPUL also checked unchanged; 3 records have a denormal source and 6 record a flushed zero from a nonzero exact value) |
| 10 | Public-file hygiene | `python3 -I tests/test_evidence_contract.py --group public` | `GROUP public pass controls=3` |
| 11 | Row plan | expectation note | ROW-PLAN below |

FLUSH-RULE: the rule is whether a DN=1 result that is denormal before rounding flushes after rounding or before rounding. Decision sources in order: (1) the manual passages on DN and underflow, as recorded in the project's research notes (section 6.2.3 states that denormal sources and results are flushed to zero when DN=1; it does not state the order relative to rounding, and the effect on flags is unknown); the manual document itself was not re-read in this plan because no document fetch was authorised, so no section text is quoted here; (2) the cross-check running both variants: flush_after_only=0 and flush_before_only=0, so no screened record separates the variants (the 6 flushed-zero records agree under both). The manual does not fix the order and the corpus cannot, so the status is OPEN. Owner-visible open rule: plans 19-03 and 19-10 use flush after rounding by default, no literal exercises the edge where the two variants differ (an exact value just below the minimum normal that rounds up to it), and Phase 20 revisits it with the TestFloat reference.
FLUSH-RULE: OPEN

CAUSE-CLEAR: the manual clears the FPSCR cause bits at the start of each arithmetic operation. The CONTEXT lock is that arithmetic leaves written cause and flag bits alone. The lock stands. The corpus cannot discriminate: every initial cause, flag and enable bit is zero (0 of 500 records in every file) and the final FPSCR never changes for arithmetic and moves. Known deviation by an owner-visible CONTEXT decision, not changed here; listed for the owner as a known limit.

ROW-PLAN: Phase 19 pins 20 decode rows (4 tracer, 7 moves, 9 transfers) where CONTEXT estimated about 40 forms. The difference is by design: mask-based rows cover the register fields, and the SZ=1 pair forms reuse the FMOV rows. This is an expectation note, not a gate condition.

## Evidence

Decisions that follow from the census (19-CENSUS.md):

- PAIR-ORDER (section PAIR-ORDER): the even register of a pair holds the word at the lower address, the odd register the word four bytes above; 6000 of 6000 pair-move memory records, loads and stores, DR and XD alike. Plan 19-08 literals use this order.
- PAIR-ALIGN (section PAIR-ALIGN): the corpus performed pair accesses at every address and recorded no address error; roughly three records in four are not a multiple of 4. The manual requires an address error for misaligned accesses, so the census and the manual disagree and the corpus cannot decide the rule. Rule for the judge and the literals: a pair access is aligned only at a multiple of 8, a single access only at a multiple of 4; all other records are excluded by the unaligned-data rule. Caveat: the manual's quadword alignment statement was not re-read in this plan and must be confirmed against the manual text when plan 19-08 cites it; the exclusion keeps the corpus safe either way.
- BANK-MAP (section BANK-MAP): assumption A1 is FALSE. fp1 is the front (FR) register view and fp0 the back (XF) view for both values of FPSCR.FR: destination changes land in fp1 whether FR is 0 or 1, XD destinations land in fp0 (2438 of 2438 changed records), FRCHG swaps the two views (500 of 500), pair register moves read and write the view named by the odd field bit (2000 of 2000). The harness loads fp1 into the FR view and fp0 into the XF view, and uses FPSCR.FR only to name the physical bank behind each view.
- ACCESS-SIZES (section ACCESS-SIZES): single forms record one 4-byte cycle; pair forms record one 8-byte cycle, not two 4-byte cycles; the recorded cycle address equals the computed effective address in every record. The judge needs 8-byte access handling (access-size check and the 64-bit cycle value fields) in the float lane. The Core may perform a pair as two checked 4-byte accesses; the lane compares the pair as one 8-byte value in the PAIR-ORDER order.
- FD: about half the records have SR.FD set and the corpus executed the instruction anyway; the exclusion rule fd-set removes them, never rewrites them.
- FPSCR loads: the two LDS-to-FPSCR files admit 0 records (every record that passes the initial screens writes a refused value). Those forms have no admitted corpus evidence and rely on hand-derived literals. This is a coverage limit for the owner, not a gate stop.
- Rules that match no record in the corpus (enable-bits, pr-set, sz-pr-set, nan-operand-or-result) stay in the ordered rule list with predicted zero counts. Plans 19-07 and later must keep them in the harness rule table and either allow zero counts or ledger them as declared absences.
- Predicted totals (36 judged files, 18000 records): admitted 1121; excluded fd-set 8904, reserved-rm 4474, dn-clear 2271, fpscr-write-refused 125, unaligned-data 1105.
- In-lane files of forms this phase never executes (13, hash-checked, never judged): fdiv, fcmp-eq, fcmp-gt, fmac, flds, fsts, float, ftrc, fneg, fabs, fsqrt, fldi0, fldi1. 36 + 13 = 49.
- Refused-form pins (6, hash-checked, never judged): FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS.
- Deviation from the expected state of the tree: the integer lane's prepared-evidence path pointed at a phase directory that was archived with the v0.5 milestone, so the integer judge and the integer vector contract could not run at HEAD. The path now points at the archived location; integer output is unchanged (see Observed row 3).

## Stop conditions

| Condition | Result |
|-----------|--------|
| Float selection is not 49 judged, 6 refused-form and 11 excluded | not met: observed 49, 6 and 11 (also 47 PR=0 files starting 1111 = 41 + 6) |
| A cross-check disagreement | not met: disagreed=0 of 211 compared |
| A layout drift | not met: 8 constants equal the harness source; every record header matched |
| An observed access shape the judge cannot express | not met: the 8-byte pair cycle is a shape the current integer judge cannot express, but the float lane of plans 19-07 and 19-09 adds it by design (ACCESS-SIZES decision above); it is not a block |

## Verdict

All checklist rows are met. The one open rule (FLUSH-RULE: OPEN) and the two coverage notes (PAIR-ALIGN manual confirmation, FPSCR-load corpus coverage) are owner-visible and do not block the Core work that follows.

GATE VERDICT: PASSED
