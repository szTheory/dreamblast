# Phase 19 Float Lane Result

One record for the float lane. Each stage appends its own section and ends it with one verdict line; the tracer section lives in `19-TRACER-RESULT.md`. Counts and rule names only: no record value appears here. Counts below were copied from `tests/fixtures/sh4/vector_float_predictions.json` into `tests/fixtures/sh4/vector_float_ledger.json` by `python3 -I tools/vectors.py float-ledger` (never taken from a run), and the run had to equal them.

## Moves (plan 19-09, 2026-12-05)

### What was run

`python3 -I tools/vectors.py judge --lane float --corpus build-vectors/sh4 --harness build/db-vector-judge`, headless, against the ignored corpus verified in plan 19-02 (every manifest file and the refused-form pins hash-checked on every run). Final line:

`PASS: float_vectors files=27 admitted=715 excluded=12785 pending=9 refused=13 controls=5/5 rejected`

The tracer run judged 4 files (88 admitted, 1912 excluded, 32 pending). This stage judges 23 more: 11500 records, 627 admitted, 10873 excluded by rule, 0 failed. Pending fell from 32 to 9 (the transfers stage only).

Integer lane: the full integer judge output hash equals `build-vectors/integer-judge.sha256` (`HASH_SAME`); `tests/test_vectors.py --harness build/db-vector-judge` reports `PASS: vector_contract controls=77/77 rejected`. `python3 -I tests/test_evidence_contract.py --group public` passed. No file under `src/` or `include/` changed in this plan (the Core is the plan 19-08 Core, 2504 lines).

### Harness changes (derived from the record, never from Core code)

- Access shapes from the encoding and the initial registers: plain `@Rm` and `@Rn`, post-increment (address = Rm, the register update is compared as an integer register), pre-decrement (address = Rn minus the size), R0-indexed (R0 plus Rm for loads, R0 plus Rn for stores). Size 4 for single forms, 8 for pair forms (SZ set). Alignment: single at a multiple of 4, pair at a multiple of 8 (the PAIR-ALIGN decision of the census); the rest is excluded by `unaligned-data`.
- Pair accesses: the corpus records one 8-byte cycle (census ACCESS-SIZES); the Core performs two 4-byte bus accesses. The harness reads each recorded 8-byte cycle as two 4-byte accesses, low word at the recorded address and high word four bytes above (census PAIR-ORDER: the even register holds the low word). The Core was not changed to match the corpus.
- Register views and banks: unchanged from the tracer (BANK-MAP): the recorded `fp1` is the front (FR) view and `fp0` the back (XF) view whatever FPSCR.FR holds, FPSCR.FR only names the physical bank behind each view. XD forms, FRCHG (swaps the views by flipping FR) and FSCHG (no data movement) are therefore compared through the same all-32-register, FPSCR and FPUL comparison.
- No-access forms (register moves, FRCHG, FSCHG): the recorded cycles contain no access and the Core must perform none (`extra_access` otherwise).

### Judged forms (23 files, 500 records each)

| Form | File | Total | Admitted | Excluded by rule (rule: count) | Failed |
|---|---|---|---|---|---|
| fschg | 1111001111111101_sz0_pr0 | 500 | 59 | fd-set 258, reserved-rm 119, dn-clear 64 | 0 |
| frchg | 1111101111111101_sz0_pr0 | 500 | 74 | fd-set 242, reserved-rm 126, dn-clear 58 | 0 |
| fmov | 1111nnnnmmmm1100_sz0_pr0 | 500 | 79 | fd-set 236, reserved-rm 117, dn-clear 68 | 0 |
| fmov-s-load-indexed | 1111nnnnmmmm0110_sz0_pr0 | 500 | 18 | fd-set 248, reserved-rm 132, dn-clear 59, unaligned-data 43 | 0 |
| fmov-s-store-indexed | 1111nnnnmmmm0111_sz0_pr0 | 500 | 16 | fd-set 238, reserved-rm 137, dn-clear 61, unaligned-data 48 | 0 |
| fmov-s-load-postinc | 1111nnnnmmmm1001_sz0_pr0 | 500 | 10 | fd-set 257, reserved-rm 124, dn-clear 66, unaligned-data 43 | 0 |
| fmov-s-store-predec | 1111nnnnmmmm1011_sz0_pr0 | 500 | 16 | fd-set 248, reserved-rm 119, dn-clear 72, unaligned-data 45 | 0 |
| pair-dr-from-dr | 1111nnn0mmm01100_sz1_pr0 | 500 | 57 | fd-set 256, reserved-rm 115, dn-clear 72 | 0 |
| pair-dr-from-xd | 1111nnn0mmm11100_sz1_pr0 | 500 | 76 | fd-set 223, reserved-rm 132, dn-clear 69 | 0 |
| pair-xd-from-dr | 1111nnn1mmm01100_sz1_pr0 | 500 | 67 | fd-set 239, reserved-rm 132, dn-clear 62 | 0 |
| pair-xd-from-xd | 1111nnn1mmm11100_sz1_pr0 | 500 | 59 | fd-set 241, reserved-rm 140, dn-clear 60 | 0 |
| pair-dr-load | 1111nnn0mmmm1000_sz1_pr0 | 500 | 6 | fd-set 237, reserved-rm 131, dn-clear 66, unaligned-data 60 | 0 |
| pair-dr-load-indexed | 1111nnn0mmmm0110_sz1_pr0 | 500 | 10 | fd-set 254, reserved-rm 110, dn-clear 70, unaligned-data 56 | 0 |
| pair-dr-load-postinc | 1111nnn0mmmm1001_sz1_pr0 | 500 | 9 | fd-set 266, reserved-rm 113, dn-clear 58, unaligned-data 54 | 0 |
| pair-xd-load | 1111nnn1mmmm1000_sz1_pr0 | 500 | 9 | fd-set 255, reserved-rm 137, dn-clear 60, unaligned-data 39 | 0 |
| pair-xd-load-indexed | 1111nnn1mmmm0110_sz1_pr0 | 500 | 6 | fd-set 241, reserved-rm 118, dn-clear 60, unaligned-data 75 | 0 |
| pair-xd-load-postinc | 1111nnn1mmmm1001_sz1_pr0 | 500 | 8 | fd-set 253, reserved-rm 118, dn-clear 57, unaligned-data 64 | 0 |
| pair-dr-store | 1111nnnnmmm01010_sz1_pr0 | 500 | 10 | fd-set 233, reserved-rm 132, dn-clear 63, unaligned-data 62 | 0 |
| pair-dr-store-indexed | 1111nnnnmmm00111_sz1_pr0 | 500 | 7 | fd-set 251, reserved-rm 131, dn-clear 55, unaligned-data 56 | 0 |
| pair-dr-store-predec | 1111nnnnmmm01011_sz1_pr0 | 500 | 4 | fd-set 244, reserved-rm 132, dn-clear 57, unaligned-data 63 | 0 |
| pair-xd-store | 1111nnnnmmm11010_sz1_pr0 | 500 | 12 | fd-set 248, reserved-rm 126, dn-clear 64, unaligned-data 50 | 0 |
| pair-xd-store-indexed | 1111nnnnmmm10111_sz1_pr0 | 500 | 8 | fd-set 238, reserved-rm 133, dn-clear 69, unaligned-data 52 | 0 |
| pair-xd-store-predec | 1111nnnnmmm11011_sz1_pr0 | 500 | 7 | fd-set 241, reserved-rm 110, dn-clear 74, unaligned-data 68 | 0 |
| **Moves total** | 23 files | 11500 | 627 | fd-set 5647, reserved-rm 2884, dn-clear 1464, unaligned-data 878 | 0 |

Every per-file count equals the prediction entry exactly (the lane compares the harness report with the ledger and stops on any difference). The single-precision forms already judged in the tracer (fmov-s-load, fmov-s-store, fadd, lds-fpscr) keep their tracer counts and are unchanged.

Rules that fired in this stage: fd-set, reserved-rm, dn-clear, unaligned-data. Declared absences (zero everywhere, kept in the ordered list): enable-bits, pr-set, sz-pr-set, nan-operand-or-result. fpscr-write-refused fires only in the FPSCR load files (not in this stage).

### Disagreements

None. No record disagreed on the first run, so no Core, harness-defect or prediction change was needed, no amendment was made, and no regression sweep beyond the plan 19-08 sweep was due (no Core file changed).

### Reject controls

5 of 5 rejected (wrong_register, wrong_fpscr, wrong_result, missing_access, extra_access), as in the tracer; the pair splitting adds no path that bypasses them.

### Remaining pending list: 9 files, hash-checked, never judged, never counted as passed

Judged by plan 19-11 (stage `transfers`): sts-fpul, sts-fpscr, lds-l-fpul, lds-fpul, lds-l-fpscr, sts-l-fpul, sts-l-fpscr, fsub, fmul. Refused by design (13 files, unchanged): flds, ftrc, fsts, float, fneg, fabs, fsqrt, fldi0, fldi1, fdiv, fcmp-eq, fcmp-gt, fmac.

### What this result is and is not

Agreement here is agreement with an emulator-generated subset of vectors (627 admitted records over 23 files), not hardware accuracy. The corpus cannot show: address-error behaviour for misaligned singles or pairs (the corpus performed those accesses and they are excluded by rule, never rewritten); SR.FD behaviour (about half of the records, excluded by rule); behaviour with FPSCR rounding mode 2 or 3 or DN clear (excluded by rule); NaN handling in moves (none of these forms inspects values); the atomicity of a pair store against a faulting second word (the corpus records one 8-byte cycle and cannot show the split); and any effect of FPSCR.SZ=1 together with PR=1 (no such record exists). Pair register moves, pair memory moves, XD selection, FRCHG and FSCHG have admitted evidence only at the counts shown.

### Core size

Unchanged by this plan: 2504 lines against the moves limit of 2540 (`LINE CHECK moves: WITHIN total=2504 limit=2540`, plan 19-08).

MOVES VERDICT: PASSED


## Transfers (plan 19-11, 2026-12-05)

### What was run

`python3 -I tools/vectors.py judge --lane float --corpus build-vectors/sh4 --harness build/db-vector-judge`, headless, against the ignored corpus (hash-checked on every run). Final line:

`PASS: float_vectors files=36 admitted=1121 excluded=16879 pending=0 refused=13 controls=5/5 rejected`

The ledger was regenerated from `tests/fixtures/sh4/vector_float_predictions.json` by `python3 -I tools/vectors.py float-ledger` (36 judged, 0 pending, 13 refused); the run equalled it file by file. This stage judges 9 more files (4500 records, 406 admitted, 4094 excluded by rule, 0 failed). Pending fell from 9 to 0.

Integer lane: the full integer judge output hash equals `build-vectors/integer-judge.sha256` (`HASH_SAME`); `tests/test_vectors.py --harness build/db-vector-judge` reports `PASS: vector_contract controls=77/77 rejected`; `scripts/check.sh` passed 54 of 54; `tests/test_evidence_contract.py --group public` passed. No file under `src/` or `include/` changed (the Core is the plan 19-10 Core, 2563 lines, `LINE CHECK transfers: WITHIN total=2563 limit=2630`).

### Harness changes (derived from the record, never from Core code)

- Transfer accesses from the encoding and the initial registers: post-increment load (LDS.L, read of 4 bytes at Rm) and pre-decrement store (STS.L, write of 4 bytes at Rn minus 4); the register forms of LDS and STS have no access and the Core must perform none. Alignment at a multiple of 4 (rule `unaligned-data`).
- Comparison: the final FPSCR against the recorded final FPSCR masked to its low 22 bits, FPUL against the recorded final FPUL (the transferred word), plus the whole register file and the integer registers (Rm after post-increment, Rn after pre-decrement), as for every float file.
- Refusal rule `fpscr-write-refused` now also covers LDS.L FPSCR, from the first recorded 4-byte read of the record (the word the load would store); a refused value is excluded by rule, never counted as passed.
- FSUB and FMUL use the FADD comparison: destination in bits 11..8, source in bits 7..4, FSUB computes destination minus source from the recorded vector; the NaN screen of the arithmetic forms covers all three.
- Coverage in the float lane: the coverage bus read now carries DN, so the Core's FPSCR screen accepts the memory load of it and the lane's coverage check sees the 16 LDS.L FPSCR words as decoded (before: refused, so `unjudged_mismatch` stopped the run). The coverage word set changed only by those 16 words; the integer lane's coverage is untouched.

### Judged forms (9 files, 500 records each)

| Form | File | Total | Admitted | Excluded by rule (rule: count) | Failed |
|---|---|---|---|---|---|
| sts-fpul | 0000nnnn01011010_sz0_pr0 | 500 | 67 | fd-set 257, reserved-rm 109, dn-clear 67 | 0 |
| sts-fpscr | 0000nnnn01101010_sz0_pr0 | 500 | 75 | fd-set 242, reserved-rm 124, dn-clear 59 | 0 |
| lds-fpul | 0100mmmm01011010_sz0_pr0 | 500 | 73 | fd-set 238, reserved-rm 115, dn-clear 74 | 0 |
| lds-l-fpul | 0100mmmm01010110_sz0_pr0 | 500 | 18 | fd-set 254, reserved-rm 121, dn-clear 63, unaligned-data 44 | 0 |
| lds-l-fpscr | 0100mmmm01100110_sz0_pr0 | 500 | 0 | fd-set 245, reserved-rm 134, dn-clear 64, fpscr-write-refused 57 | 0 |
| sts-l-fpul | 0100nnnn01010010_sz0_pr0 | 500 | 16 | fd-set 252, reserved-rm 126, dn-clear 61, unaligned-data 45 | 0 |
| sts-l-fpscr | 0100nnnn01100010_sz0_pr0 | 500 | 9 | fd-set 274, reserved-rm 123, dn-clear 55, unaligned-data 39 | 0 |
| fsub | 1111nnnnmmmm0001_sz0_pr0 | 500 | 72 | fd-set 246, reserved-rm 112, dn-clear 70 | 0 |
| fmul | 1111nnnnmmmm0010_sz0_pr0 | 500 | 76 | fd-set 250, reserved-rm 120, dn-clear 54 | 0 |
| **Transfers total** | 9 files | 4500 | 406 | | 0 |

Every per-file count equals the prediction entry exactly. Rules that fired in this stage: fd-set, reserved-rm, dn-clear, unaligned-data, fpscr-write-refused. Declared absences (zero everywhere): enable-bits, pr-set, sz-pr-set, nan-operand-or-result. LDS Rm,FPSCR (judged in the tracer) and LDS.L @Rm+,FPSCR admit no record: every record that survives the earlier rules holds a value the policy refuses, so those two forms have no admitted evidence at all.

### Disagreements

None. No record disagreed, so no Core, harness-defect, prediction or ledger amendment was needed and no regression sweep beyond plan 19-10's was due. FLUSH-RULE stays OPEN: this stage does not decide it (no failure arose that would force a choice; the order of flush and rounding was not varied).

### Reject controls

5 of 5 rejected (wrong_register, wrong_fpscr, wrong_result, missing_access, extra_access).

### Remaining pending list: 0 files

Nothing is pending. Refused by design (13 files, unchanged, hash-checked, never judged): flds, ftrc, fsts, float, fneg, fabs, fsqrt, fldi0, fldi1, fdiv, fcmp-eq, fcmp-gt, fmac.

### What this result is and is not

Agreement here is agreement with an emulator-generated subset of vectors (406 admitted records over 9 files), not hardware accuracy. The corpus cannot show: address-error behaviour for misaligned transfers (excluded by rule, never rewritten); SR.FD behaviour; behaviour with rounding mode 2 or 3 or DN clear; NaN results and payloads (no record admitted); overflow, inexact, underflow or invalid cause and flag bits with enables set, or the flush order at denormals; accepted FPSCR loads (none admitted); and the SH-4 cause and flag bits beyond what the admitted records show. FSUB and FMUL have admitted evidence only at the counts shown, in single precision with DN set and round to nearest or zero.

### Core size

Unchanged by this plan: 2563 lines against the transfers limit of 2630.

TRANSFERS VERDICT: PASSED

## Policy: SR.FD=1 refusal (plan 19-12)

Dated 2026-12-05.

Decision: a float form executed while SR.FD is 1 stops with the unsupported-opcode stop, retires nothing and leaves the whole machine unchanged. The same guard refuses every float form while FPSCR.PR is 1.

Why: the FPU-disable exception (EXPEVT H'800, H'820 in a delay slot) belongs to Phase 20. Until then the project refuses rather than guess an exception model. Corpus records with FD=1 are excluded by rule, never rewritten, as the transfers stage already recorded (rule fd-set).

Source: 19-RESEARCH.md Open Question 1 and assumption A3.

Reversible: yes. Phase 20 replaces the refusal with the exception; the guard is the first statement of the FPU executor and the literal tests in the state suite and the system probe name the policy, so the replacement is a deliberate, visible change.

Judged counts: the guard changed no judged float count (see the float lane line in the regression section of plan 19-12).

POLICY RECORDED: FD1-REFUSAL

## Closure (plan 19-13)

Dated 2026-12-05. Lane closure with no Core change: nothing under src or include changed in this plan, so no regression sweep was due.

### Composition (read from the pinned manifest and the committed ledger)

- Lane files: 49 = judged files J (36) + in-lane refused-by-design files D (13).
- Refused-form pins: 6 (FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS), a separate hash-checked list, never judged.
- Excluded by name rule (double precision): 11, counted only.
- 49 + 6 + 11 = 66. The closure run prints it and refuses any other sum: `CLOSURE composition judged=36 refused_by_design=13 lane_files=49 refused_form_pins=6 excluded_double_precision=11 total=66`.
- Every one of the 55 pinned files (49 + 6) is hash-checked on each run; nothing pending, refused or unjudged is counted as passed. Pending: 0.

### Counts per judged form (500 records per file)

| Form | Admitted | Excluded by rule (rule: count) |
|---|---|---|
| sts-fpul | 67 | fd-set 257, reserved-rm 109, dn-clear 67 |
| sts-fpscr | 75 | fd-set 242, reserved-rm 124, dn-clear 59 |
| lds-l-fpul | 18 | fd-set 254, reserved-rm 121, dn-clear 63, unaligned-data 44 |
| lds-fpul | 73 | fd-set 238, reserved-rm 115, dn-clear 74 |
| lds-l-fpscr | 0 | fd-set 245, reserved-rm 134, dn-clear 64, fpscr-write-refused 57 |
| lds-fpscr | 0 | fd-set 264, reserved-rm 112, dn-clear 56, fpscr-write-refused 68 |
| sts-l-fpul | 16 | fd-set 252, reserved-rm 126, dn-clear 61, unaligned-data 45 |
| sts-l-fpscr | 9 | fd-set 274, reserved-rm 123, dn-clear 55, unaligned-data 39 |
| fschg | 59 | fd-set 258, reserved-rm 119, dn-clear 64 |
| frchg | 74 | fd-set 242, reserved-rm 126, dn-clear 58 |
| pair-dr-from-dr | 57 | fd-set 256, reserved-rm 115, dn-clear 72 |
| pair-dr-from-xd | 76 | fd-set 223, reserved-rm 132, dn-clear 69 |
| pair-dr-load-indexed | 10 | fd-set 254, reserved-rm 110, dn-clear 70, unaligned-data 56 |
| pair-dr-load | 6 | fd-set 237, reserved-rm 131, dn-clear 66, unaligned-data 60 |
| pair-dr-load-postinc | 9 | fd-set 266, reserved-rm 113, dn-clear 58, unaligned-data 54 |
| pair-xd-from-dr | 67 | fd-set 239, reserved-rm 132, dn-clear 62 |
| pair-xd-from-xd | 59 | fd-set 241, reserved-rm 140, dn-clear 60 |
| pair-xd-load-indexed | 6 | fd-set 241, reserved-rm 118, dn-clear 60, unaligned-data 75 |
| pair-xd-load | 9 | fd-set 255, reserved-rm 137, dn-clear 60, unaligned-data 39 |
| pair-xd-load-postinc | 8 | fd-set 253, reserved-rm 118, dn-clear 57, unaligned-data 64 |
| pair-dr-store-indexed | 7 | fd-set 251, reserved-rm 131, dn-clear 55, unaligned-data 56 |
| pair-dr-store | 10 | fd-set 233, reserved-rm 132, dn-clear 63, unaligned-data 62 |
| pair-dr-store-predec | 4 | fd-set 244, reserved-rm 132, dn-clear 57, unaligned-data 63 |
| pair-xd-store-indexed | 8 | fd-set 238, reserved-rm 133, dn-clear 69, unaligned-data 52 |
| pair-xd-store | 12 | fd-set 248, reserved-rm 126, dn-clear 64, unaligned-data 50 |
| pair-xd-store-predec | 7 | fd-set 241, reserved-rm 110, dn-clear 74, unaligned-data 68 |
| fadd | 63 | fd-set 258, reserved-rm 118, dn-clear 61 |
| fsub | 72 | fd-set 246, reserved-rm 112, dn-clear 70 |
| fmul | 76 | fd-set 250, reserved-rm 120, dn-clear 54 |
| fmov-s-load-indexed | 18 | fd-set 248, reserved-rm 132, dn-clear 59, unaligned-data 43 |
| fmov-s-store-indexed | 16 | fd-set 238, reserved-rm 137, dn-clear 61, unaligned-data 48 |
| fmov-s-load | 15 | fd-set 231, reserved-rm 132, dn-clear 59, unaligned-data 63 |
| fmov-s-load-postinc | 10 | fd-set 257, reserved-rm 124, dn-clear 66, unaligned-data 43 |
| fmov-s-store | 10 | fd-set 246, reserved-rm 144, dn-clear 64, unaligned-data 36 |
| fmov-s-store-predec | 16 | fd-set 248, reserved-rm 119, dn-clear 72, unaligned-data 45 |
| fmov | 79 | fd-set 236, reserved-rm 117, dn-clear 68 |
| **Total, 36 files** | 1121 | fd-set 8904, reserved-rm 4474, dn-clear 2271, unaligned-data 1105, fpscr-write-refused 125 |

Refused by design (13 files, never judged): flds, ftrc, fsts, float, fneg, fabs, fsqrt, fldi0, fldi1, fdiv, fcmp-eq, fcmp-gt, fmac

Records: 36 files x 500 = 18000 = 1121 admitted + 16879 excluded by rule, 0 failed. The 13 refused-by-design files (6500 records) and the 6 refused-form pins are hash-checked and never judged. Run line: `PASS: float_vectors files=36 admitted=1121 excluded=16879 pending=0 refused=13 controls=5/5 rejected`.

### What this result is and is not

These counts are agreement with an emulator-generated subset of vectors, never hardware accuracy.

### Open rules visible to the owner

- FLUSH-RULE: OPEN (19-GATE.md). Neither the manual nor the corpus fixes whether a denormal result flushes before or after rounding; flush after rounding is used by default and no literal exercises the differing edge. Phase 20 revisits it with the TestFloat reference.
- CAUSE-CLEAR: known deviation recorded in 19-GATE.md. The manual clears the FPSCR cause bits at the start of each arithmetic operation; the CONTEXT decision keeps written cause and flag bits untouched. The corpus cannot separate the two.

### Limits

Cause and flag bits are never set in the corpus (every initial cause, flag and enable bit is zero). NaN records and FPSCR.FD records are excluded by rule, not rewritten. Disagreements the corpus holds for FTRC and other forms owned by the next float phase are out of scope here (those files are refused by design). Accepted FPSCR loads have no admitted evidence.

### Controls and cost

Synthetic contract: 23 controls rejected, each for its own reason (portable ctest float_vector_contract, built in a temporary directory, no downloaded data). Integer lane: output hash equals the baseline file; the integer synthetic output hash is pinned in the contract. Inventory: 56 suites, 41 portable and 15 local-toolchain; control ledger 374 entries.

Timings (seconds): float_vector_contract 0.93, float_vectors 0.33, integer_vectors 1.14 (full tier, serial); portable tier configure, build and the eight targeted ctests 7 in total; full tier configure, build and five targeted ctests 6 in total; scripts/check.sh (Release, 56 suites) 50 wall clock, 48.45 ctest.

CLOSURE VERDICT: PASSED
