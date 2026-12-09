# Phase 19 Tracer Result

Written by plan 19-07. Counts and rule names only: no record value appears here. The counts below were copied from `tests/fixtures/sh4/vector_float_predictions.json` into `tests/fixtures/sh4/vector_float_ledger.json` by `python3 -I tools/vectors.py float-ledger` (never taken from a run), and the run then had to equal them.

## What was run

`python3 -I tools/vectors.py judge --lane float --corpus build-vectors/sh4 --harness build/db-vector-judge`, headless, against the ignored corpus verified in plan 19-02 (all 49 judged-set files and the 6 refused-form pins hash-checked on every run). Observed final line:

`PASS: float_vectors files=4 admitted=88 excluded=1912 pending=32 refused=13 controls=5/5 rejected`

Integer lane: the full integer judge output hash equals the baseline captured by plan 19-02 (`HASH_SAME`), `python3 -I tests/test_vectors.py --harness build/db-vector-judge` reports `PASS: vector_contract controls=77/77 rejected`, and `git diff --quiet HEAD -- src include` plus the integer manifest and ledger is clean (no Core file changed in this plan).

## Judged forms (the four tracer forms)

| Form | File | Total | Admitted | Excluded by rule (rule: count) | Failed |
|---|---|---|---|---|---|
| lds-fpscr (LDS Rm,FPSCR) | 0100mmmm01101010_sz0_pr0 | 500 | 0 | fd-set 264, reserved-rm 112, dn-clear 56, fpscr-write-refused 68 | 0 |
| fmov-s-load (FMOV.S @Rm,FRn) | 1111nnnnmmmm1000_sz0_pr0 | 500 | 15 | fd-set 231, reserved-rm 132, dn-clear 59, unaligned-data 63 | 0 |
| fmov-s-store (FMOV.S FRm,@Rn) | 1111nnnnmmmm1010_sz0_pr0 | 500 | 10 | fd-set 246, reserved-rm 144, dn-clear 64, unaligned-data 36 | 0 |
| fadd (FADD FRm,FRn) | 1111nnnnmmmm0000_sz0_pr0 | 500 | 63 | fd-set 258, reserved-rm 118, dn-clear 61 | 0 |
| **Total** | 4 files | 2000 | 88 | 1912 | 0 |

Every per-file count equals the prediction entry exactly (the lane compares the harness report with the ledger and stops on any difference, `count_drift`). No disagreement was found, so no Core, harness or prediction change was needed and no amendment was made.

Rules that fired: fd-set, reserved-rm, dn-clear, fpscr-write-refused, unaligned-data. Rules that matched no record in these four files and in the whole predicted corpus (declared absences, kept in the ordered rule list with zero counts): enable-bits, pr-set, sz-pr-set, nan-operand-or-result.

Compared per admitted record: all 32 float registers (front view from the recorded fp1, back view from the recorded fp0, FPSCR.FR only naming the physical bank behind each view), FPSCR (masked to its low 22 bits, the value the Core must hold), FPUL, every integer register, the recorded bus accesses (one 4-byte read for the load, one 4-byte write for the store, none for FADD and the FPSCR load) and the fetch sequence.

The FPSCR load admits 0 records: every record that passes the first screens writes a value the Core refuses, and those records are excluded by rule, never rewritten or counted as passed. That form therefore has no admitted corpus evidence and relies on the hand-derived literals of plan 19-03.

## Reject controls (5 of 5 rejected, each for its own reason and field)

| Control | Meaning |
|---|---|
| wrong_register | the FADD sum is expected in the source field (FRm) instead of the destination field (FRn, bits 11..8) with the destination unchanged |
| wrong_fpscr | the expected final FPSCR has one bit flipped |
| wrong_result | the expected destination is one unit in the last place off |
| missing_access | the record expects a write the Core never performs |
| extra_access | the record expects no read, but the Core performs one |

## Pending list (hash-checked, never judged here, never counted as passed): 32 files

Judged by plan 19-09 (stage `moves`, 23 files): fschg, frchg, fmov, fmov-s-load-indexed, fmov-s-store-indexed, fmov-s-load-postinc, fmov-s-store-predec, and the sixteen pair files (pair-dr-from-dr, pair-dr-from-xd, pair-xd-from-dr, pair-xd-from-xd, pair-dr-load, pair-dr-load-indexed, pair-dr-load-postinc, pair-xd-load, pair-xd-load-indexed, pair-xd-load-postinc, pair-dr-store, pair-dr-store-indexed, pair-dr-store-predec, pair-xd-store, pair-xd-store-indexed, pair-xd-store-predec).

Judged by plan 19-11 (stage `transfers`, 9 files): sts-fpul, sts-fpscr, lds-l-fpul, lds-fpul, lds-l-fpscr, sts-l-fpul, sts-l-fpscr, fsub, fmul.

## Refused by design (13 files, hash-checked, never judged)

flds, ftrc, fsts, float, fneg, fabs, fsqrt, fldi0, fldi1, fdiv, fcmp-eq, fcmp-gt, fmac. Each carries its reason in the ledger. Separately, 6 refused-form pins (FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS) and 11 double-precision files excluded by name are outside the 49 (49 + 6 + 11 = 66).

## What this result is and is not

Agreement here is agreement with an emulator-generated subset of vectors, not hardware accuracy. The corpus cannot show: FPSCR cause and flag bits being set by arithmetic (every initial cause, flag and enable bit is zero and arithmetic never changes them in the corpus); NaN behaviour (NaN operands and results are excluded by rule, and in these files no NaN record survives the earlier rules); SR.FD behaviour (about half of the records have SR.FD set and are excluded, never rewritten); FPSCR load behaviour (0 admitted records); the flush-before or flush-after-rounding order (FLUSH-RULE stays OPEN in the gate record). The plan text also mentions a FADD file for the SZ=1 variant; the pinned corpus has no such file (the FADD file exists for SZ=0 only), so the FADD result is for SZ=0.

## Core size

Measured with `python3 -I tests/test_core_bound.py --record 19-LINE-RECORD.md --stage tracer`: `PASS: core_bound record stage=tracer total=2436 limit=2470 verdict=WITHIN`. This plan changed no Core file, so the total is the tracer measurement (2436, headroom 34).

## Gate

All four forms agree with the admitted vectors at the predicted counts with failed=0, all five controls reject, the integer output hash is unchanged. This record is the completion gate of the tracer Core change: plan 19-08 may start.

TRACER VERDICT: PASSED
