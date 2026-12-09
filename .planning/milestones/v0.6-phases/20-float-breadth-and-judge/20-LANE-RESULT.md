# Phase 20 Float Lane Result

One record for the float lane of this phase. Each batch appends its own section and ends it with one verdict line. Counts, rule names, file names and zero-based record indices only: no record value appears here.

## Batch A lane (plan 20-07, 2026-12-05)

### What was run

`python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build/db-vector-judge`, headless, in the background, against the ignored corpus (every manifest file hash-verified by the run).

`PASS: float_vectors files=46 admitted=1752 excluded=21248 pending=0 refused=3 controls=7/7 rejected`

This equals the stage A line frozen in the breadth census (files=46, admitted=1752, excluded=21248, refused=3 where refused means in-lane files not yet judged). The ledger was rebuilt from the frozen predictions only (`python3 -I tools/vectors.py float-ledger`) and compared byte for byte; the run equalled it on the first execution, so no prediction, ledger count or Core code was adjusted. The closure line reads `CLOSURE composition judged=46 refused_by_design=3 lane_files=49 refused_form_pins=6 excluded_double_precision=11 total=66`.

Harness rule table (11 rules, order identical to the ledger and the frozen predictions): fd-set, reserved-rm, dn-clear, enable-bits, pr-set, sz-pr-set, fpscr-write-refused, nan-pattern, nan-operand-or-result, ftrc-disagree, unaligned-data. Predicates read the opcode and the recorded vector only.

Integer lane: the full integer judge output hash equals `build-vectors/integer-judge.sha256`.

### Judged forms (10 files, 500 records each)

| Form | Admitted | Excluded by rule (rule: count) | Predicted (admitted, excluded, per rule) | Equal |
|---|---|---|---|---|
| FCMP/EQ | 55 | fd-set 263, reserved-rm 132, dn-clear 50 | same | yes |
| FCMP/GT | 67 | fd-set 234, reserved-rm 130, dn-clear 69 | same | yes |
| FLOAT | 65 | fd-set 251, reserved-rm 122, dn-clear 62 | same | yes |
| FTRC | 53 | fd-set 239, reserved-rm 144, dn-clear 58, ftrc-disagree 6 | same | yes |
| FABS | 65 | fd-set 258, reserved-rm 109, dn-clear 68 | same | yes |
| FNEG | 64 | fd-set 236, reserved-rm 141, dn-clear 59 | same | yes |
| FLDI0 | 59 | fd-set 242, reserved-rm 127, dn-clear 72 | same | yes |
| FLDI1 | 65 | fd-set 236, reserved-rm 128, dn-clear 71 | same | yes |
| FLDS | 58 | fd-set 258, reserved-rm 135, dn-clear 49 | same | yes |
| FSTS | 80 | fd-set 226, reserved-rm 138, dn-clear 56 | same | yes |

The ten files add admitted 631 (1121 + 631 = 1752), excluded 4369 (16879 + 4369 = 21248), failed 0.

### Still refused (not yet judged, undecoded in the Core)

| Form | Batch |
|---|---|
| FDIV | B |
| FSQRT | B |
| FMAC | C |

### FTRC disagreements (ftrc-disagree, listed by id, never compared, never rewritten)

Pinned count 6, all excluded under ftrc-disagree inside the FTRC excluded total. The manual table gives +MAX for positive overflow and the Core follows the manual.

- 1111mmmm00111101_sz0_pr0.json.bin#206
- 1111mmmm00111101_sz0_pr0.json.bin#210
- 1111mmmm00111101_sz0_pr0.json.bin#359
- 1111mmmm00111101_sz0_pr0.json.bin#399
- 1111mmmm00111101_sz0_pr0.json.bin#402
- 1111mmmm00111101_sz0_pr0.json.bin#470

### NaN-rule counts and declared absences

nan-pattern 0 and nan-operand-or-result 0 at this stage: the forms that carry the new NaN predicates (FDIV, FSQRT, FMAC) are not judged until batches B and C. FCMP, FLOAT, FTRC (apart from the disagreement), FABS, FNEG, FLDS, FSTS and FLDI records with NaN sources are compared, not excluded. Declared absences at stage A: enable-bits, pr-set, sz-pr-set, nan-pattern, nan-operand-or-result. fpscr-write-refused (125) and unaligned-data (1105) come from the 36 earlier files and are not absences.

### New reject controls

`CONTROL ftrc_wrong_fpul rejected` (an expected FPUL one unit off, reason wrong_register, field fpul) and `CONTROL fcmp_gt_wrong_t rejected` (the T bit expected the other way, reason wrong_register, field sr) in the lane; four contract controls (`judged_without_records`, `unused_rule_undeclared`, `harness_rule_order_differs`, `breadth_file_moved`) in `float_vector_contract` (`controls=27`).

### Scope of the claim

These counts are agreement with an emulator-generated subset of vectors, never hardware accuracy.

FULL CHECK a-lane: PASSED

BATCH A LANE VERDICT: PASSED

## Batch B lane

Run (plan 20-11) after the batch B Core and the ledger rebuilt from the frozen predictions (`python3 -I tools/vectors.py float-ledger`, compared byte for byte):

`PASS: float_vectors files=48 admitted=1865 excluded=22135 pending=0 refused=1 controls=8/8 rejected`

This equals the stage A+B line frozen in the breadth census (files=48, admitted=1865, excluded=22135, refused=1). The first run equalled it: no prediction, ledger count, harness rule or Core line was adjusted, and the harness rule table (11 rules, same order) is unchanged from batch A. The closure line reads `CLOSURE composition judged=48 refused_by_design=1 lane_files=49 refused_form_pins=6 excluded_double_precision=11 total=66`. Contract suite: `PASS: float_vector_contract controls=28`.

| Form | Admitted | Excluded by rule (rule: count) | Predicted (admitted, excluded, per rule) | Equal |
|---|---|---|---|---|
| FDIV | 80 | fd-set 204, reserved-rm 138, dn-clear 78 | same | yes |
| FSQRT | 33 | fd-set 258, reserved-rm 123, dn-clear 64, nan-pattern 22 | same | yes |

The two files add admitted 113 (1752 + 113 = 1865) and excluded 887 (21248 + 887 = 22135), failed 0.

### Still refused (not yet judged, undecoded in the Core)

| Form | Batch |
|---|---|
| FMAC | C |

### NaN-pattern records (ledgered under the pre-written rule, never rewritten)

All 22 sit in the FSQRT file and are square roots of negative values whose recorded result is a NaN other than H'7FBFFFFF; none has a NaN source. Record indices in `1111nnnn01101101_sz0_pr0.json.bin`: #35, #65, #81, #118, #132, #144, #153, #274, #275, #278, #293, #340, #358, #376, #386, #435, #445, #453, #483, #485, #488, #490. The FDIV file has no nan-pattern record. nan-operand-or-result stays a declared absence (0). Disagreement list for FTRC is unchanged from batch A (6 records, pinned).

### New reject control

`CONTROL fdiv_wrong_fr rejected` (first admitted FDIV record, expected FRn one ulp off, reason wrong_register, field fr) in the lane; `CONTROL float fdiv_moved rejected` (FDIV moved between judged and refused) in `float_vector_contract`. Every earlier control passes. Integer lane: unchanged (verified in the batch B sweep).

### Scope of the claim

These counts are agreement with an emulator-generated subset of vectors, never hardware accuracy.

BATCH B LANE VERDICT: PASSED

## Batch C lane and closure (plan 20-13)

Run (plan 20-13, in the background, headless) after the harness rule table was left exactly as plan 20-07 wrote it, the landed batch constant became A+B+C and the ledger was rebuilt from the frozen predictions only (`python3 -I tools/vectors.py float-ledger`, compared byte for byte against the committed file):

`CLOSURE composition judged=49 refused_by_design=0 lane_files=49 refused_form_pins=6 excluded_double_precision=11 total=66`

`PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`

This equals the final stage A+B+C line frozen in the breadth census (files=49, admitted=1922, excluded=22578, refused=0). The first run equalled it: no prediction, ledger count, harness rule or Core line was adjusted, and every one of the 49 FILE lines (total, admitted, excluded, failed=0) equals the per-file prediction. Contract suite: `PASS: float_vector_contract controls=30`. Before the change the lane was red by design (unjudged_mismatch, 256 decoded words, first f00e).

### Closure table (per file)

Compared equals admitted here: every admitted record was compared bit for bit and agreed (failed 0 in all 49 files). The 29 ledgered records (6 FTRC, 23 NaN pattern) are excluded by their rules and counted inside the excluded column.

| File | Form | Admitted | Excluded by rule | Compared | Failed |
|---|---|---|---|---|---|
| 0000nnnn01011010_sz0_pr0.json.bin | sts-fpul | 67 | fd-set 257, reserved-rm 109, dn-clear 67 | 67 | 0 |
| 0000nnnn01101010_sz0_pr0.json.bin | sts-fpscr | 75 | fd-set 242, reserved-rm 124, dn-clear 59 | 75 | 0 |
| 0100mmmm01010110_sz0_pr0.json.bin | lds-l-fpul | 18 | fd-set 254, reserved-rm 121, dn-clear 63, unaligned-data 44 | 18 | 0 |
| 0100mmmm01011010_sz0_pr0.json.bin | lds-fpul | 73 | fd-set 238, reserved-rm 115, dn-clear 74 | 73 | 0 |
| 0100mmmm01100110_sz0_pr0.json.bin | lds-l-fpscr | 0 | fd-set 245, reserved-rm 134, dn-clear 64, fpscr-write-refused 57 | 0 | 0 |
| 0100mmmm01101010_sz0_pr0.json.bin | lds-fpscr | 0 | fd-set 264, reserved-rm 112, dn-clear 56, fpscr-write-refused 68 | 0 | 0 |
| 0100nnnn01010010_sz0_pr0.json.bin | sts-l-fpul | 16 | fd-set 252, reserved-rm 126, dn-clear 61, unaligned-data 45 | 16 | 0 |
| 0100nnnn01100010_sz0_pr0.json.bin | sts-l-fpscr | 9 | fd-set 274, reserved-rm 123, dn-clear 55, unaligned-data 39 | 9 | 0 |
| 1111001111111101_sz0_pr0.json.bin | fschg | 59 | fd-set 258, reserved-rm 119, dn-clear 64 | 59 | 0 |
| 1111101111111101_sz0_pr0.json.bin | frchg | 74 | fd-set 242, reserved-rm 126, dn-clear 58 | 74 | 0 |
| 1111nnn0mmm01100_sz1_pr0.json.bin | pair-dr-from-dr | 57 | fd-set 256, reserved-rm 115, dn-clear 72 | 57 | 0 |
| 1111nnn0mmm11100_sz1_pr0.json.bin | pair-dr-from-xd | 76 | fd-set 223, reserved-rm 132, dn-clear 69 | 76 | 0 |
| 1111nnn0mmmm0110_sz1_pr0.json.bin | pair-dr-load-indexed | 10 | fd-set 254, reserved-rm 110, dn-clear 70, unaligned-data 56 | 10 | 0 |
| 1111nnn0mmmm1000_sz1_pr0.json.bin | pair-dr-load | 6 | fd-set 237, reserved-rm 131, dn-clear 66, unaligned-data 60 | 6 | 0 |
| 1111nnn0mmmm1001_sz1_pr0.json.bin | pair-dr-load-postinc | 9 | fd-set 266, reserved-rm 113, dn-clear 58, unaligned-data 54 | 9 | 0 |
| 1111nnn1mmm01100_sz1_pr0.json.bin | pair-xd-from-dr | 67 | fd-set 239, reserved-rm 132, dn-clear 62 | 67 | 0 |
| 1111nnn1mmm11100_sz1_pr0.json.bin | pair-xd-from-xd | 59 | fd-set 241, reserved-rm 140, dn-clear 60 | 59 | 0 |
| 1111nnn1mmmm0110_sz1_pr0.json.bin | pair-xd-load-indexed | 6 | fd-set 241, reserved-rm 118, dn-clear 60, unaligned-data 75 | 6 | 0 |
| 1111nnn1mmmm1000_sz1_pr0.json.bin | pair-xd-load | 9 | fd-set 255, reserved-rm 137, dn-clear 60, unaligned-data 39 | 9 | 0 |
| 1111nnn1mmmm1001_sz1_pr0.json.bin | pair-xd-load-postinc | 8 | fd-set 253, reserved-rm 118, dn-clear 57, unaligned-data 64 | 8 | 0 |
| 1111nnnnmmm00111_sz1_pr0.json.bin | pair-dr-store-indexed | 7 | fd-set 251, reserved-rm 131, dn-clear 55, unaligned-data 56 | 7 | 0 |
| 1111nnnnmmm01010_sz1_pr0.json.bin | pair-dr-store | 10 | fd-set 233, reserved-rm 132, dn-clear 63, unaligned-data 62 | 10 | 0 |
| 1111nnnnmmm01011_sz1_pr0.json.bin | pair-dr-store-predec | 4 | fd-set 244, reserved-rm 132, dn-clear 57, unaligned-data 63 | 4 | 0 |
| 1111nnnnmmm10111_sz1_pr0.json.bin | pair-xd-store-indexed | 8 | fd-set 238, reserved-rm 133, dn-clear 69, unaligned-data 52 | 8 | 0 |
| 1111nnnnmmm11010_sz1_pr0.json.bin | pair-xd-store | 12 | fd-set 248, reserved-rm 126, dn-clear 64, unaligned-data 50 | 12 | 0 |
| 1111nnnnmmm11011_sz1_pr0.json.bin | pair-xd-store-predec | 7 | fd-set 241, reserved-rm 110, dn-clear 74, unaligned-data 68 | 7 | 0 |
| 1111nnnnmmmm0000_sz0_pr0.json.bin | fadd | 63 | fd-set 258, reserved-rm 118, dn-clear 61 | 63 | 0 |
| 1111nnnnmmmm0001_sz0_pr0.json.bin | fsub | 72 | fd-set 246, reserved-rm 112, dn-clear 70 | 72 | 0 |
| 1111nnnnmmmm0010_sz0_pr0.json.bin | fmul | 76 | fd-set 250, reserved-rm 120, dn-clear 54 | 76 | 0 |
| 1111nnnnmmmm0110_sz0_pr0.json.bin | fmov-s-load-indexed | 18 | fd-set 248, reserved-rm 132, dn-clear 59, unaligned-data 43 | 18 | 0 |
| 1111nnnnmmmm0111_sz0_pr0.json.bin | fmov-s-store-indexed | 16 | fd-set 238, reserved-rm 137, dn-clear 61, unaligned-data 48 | 16 | 0 |
| 1111nnnnmmmm1000_sz0_pr0.json.bin | fmov-s-load | 15 | fd-set 231, reserved-rm 132, dn-clear 59, unaligned-data 63 | 15 | 0 |
| 1111nnnnmmmm1001_sz0_pr0.json.bin | fmov-s-load-postinc | 10 | fd-set 257, reserved-rm 124, dn-clear 66, unaligned-data 43 | 10 | 0 |
| 1111nnnnmmmm1010_sz0_pr0.json.bin | fmov-s-store | 10 | fd-set 246, reserved-rm 144, dn-clear 64, unaligned-data 36 | 10 | 0 |
| 1111nnnnmmmm1011_sz0_pr0.json.bin | fmov-s-store-predec | 16 | fd-set 248, reserved-rm 119, dn-clear 72, unaligned-data 45 | 16 | 0 |
| 1111nnnnmmmm1100_sz0_pr0.json.bin | fmov | 79 | fd-set 236, reserved-rm 117, dn-clear 68 | 79 | 0 |
| 1111mmmm00011101_sz0_pr0.json.bin | flds | 58 | fd-set 258, reserved-rm 135, dn-clear 49 | 58 | 0 |
| 1111mmmm00111101_sz0_pr0.json.bin | ftrc | 53 | fd-set 239, reserved-rm 144, dn-clear 58, ftrc-disagree 6 | 53 | 0 |
| 1111nnnn00001101_sz0_pr0.json.bin | fsts | 80 | fd-set 226, reserved-rm 138, dn-clear 56 | 80 | 0 |
| 1111nnnn00101101_sz0_pr0.json.bin | float | 65 | fd-set 251, reserved-rm 122, dn-clear 62 | 65 | 0 |
| 1111nnnn01001101_sz0_pr0.json.bin | fneg | 64 | fd-set 236, reserved-rm 141, dn-clear 59 | 64 | 0 |
| 1111nnnn01011101_sz0_pr0.json.bin | fabs | 65 | fd-set 258, reserved-rm 109, dn-clear 68 | 65 | 0 |
| 1111nnnn01101101_sz0_pr0.json.bin | fsqrt | 33 | fd-set 258, reserved-rm 123, dn-clear 64, nan-pattern 22 | 33 | 0 |
| 1111nnnn10001101_sz0_pr0.json.bin | fldi0 | 59 | fd-set 242, reserved-rm 127, dn-clear 72 | 59 | 0 |
| 1111nnnn10011101_sz0_pr0.json.bin | fldi1 | 65 | fd-set 236, reserved-rm 128, dn-clear 71 | 65 | 0 |
| 1111nnnnmmmm0011_sz0_pr0.json.bin | fdiv | 80 | fd-set 204, reserved-rm 138, dn-clear 78 | 80 | 0 |
| 1111nnnnmmmm0100_sz0_pr0.json.bin | fcmp-eq | 55 | fd-set 263, reserved-rm 132, dn-clear 50 | 55 | 0 |
| 1111nnnnmmmm0101_sz0_pr0.json.bin | fcmp-gt | 67 | fd-set 234, reserved-rm 130, dn-clear 69 | 67 | 0 |
| 1111nnnnmmmm1110_sz0_pr0.json.bin | fmac | 57 | fd-set 238, reserved-rm 132, dn-clear 72, nan-pattern 1 | 57 | 0 |

### Per-rule totals (49 files, 24500 records)

| Rule | Records | Predicted |
|---|---|---|
| fd-set | 12047 | 12047 |
| reserved-rm | 6173 | 6173 |
| dn-clear | 3099 | 3099 |
| fpscr-write-refused | 125 | 125 |
| unaligned-data | 1105 | 1105 |
| ftrc-disagree | 6 | 6 |
| nan-pattern | 23 | 23 |
| enable-bits | 0 | 0 (declared absence) |
| pr-set | 0 | 0 (declared absence) |
| sz-pr-set | 0 | 0 (declared absence) |
| nan-operand-or-result | 0 | 0 (declared absence) |

Admitted 1922 plus excluded 22578 equals 24500.

### Closure of the 66 files

| Group | Files |
|---|---|
| judged in the lane | 49 |
| refused-form pins (hash-pinned, never judged, never counted as passed) | 6 |
| excluded double-precision (PR=1) files | 11 |
| total | 66 |
| refused by design inside the lane | 0 (was 1 before this plan) |

The six refused-form pins by name: 1111mmm010111101_sz0_pr0.json.bin, 1111nn0111111101_sz0_pr0.json.bin, 1111nnmm11101101_sz0_pr0.json.bin, 1111nnn010101101_sz0_pr0.json.bin, 1111nnn011111101_sz0_pr0.json.bin, 1111nnnn01111101_sz0_pr0.json.bin. The 11 double-precision files are the pinned listing's single-precision-opcode files (word pattern starting 1111) whose names end in `_pr1.json.bin`; they are selected by name only (`excluded_pr1`), the manifest pins their count (11) and the selection check refuses any other count; none is fetched, hashed or judged. The listing itself is not stored in the repository, so the individual names are not repeated here.

### Disagreement and ledgered-record ids

- ftrc-disagree (6, FTRC positive saturation, the manual gives +MAX): 1111mmmm00111101_sz0_pr0.json.bin#206, #210, #359, #399, #402, #470.
- nan-pattern (23): 22 in 1111nnnn01101101_sz0_pr0.json.bin (FSQRT; indices #35, #65, #81, #118, #132, #144, #153, #274, #275, #278, #293, #340, #358, #376, #386, #435, #445, #453, #483, #485, #488, #490) and 1 in 1111nnnnmmmm1110_sz0_pr0.json.bin (FMAC, index #336, found by a read-only scan of the corpus file: the only record of that file whose recorded destination is a non-canonical NaN with FD clear, so no earlier rule takes it). The FMAC NaN-pattern record is ledgered, not rewritten.

### Declared absences (named)

Rules with zero matches: enable-bits (no corpus file for these forms sets an exception enable bit), pr-set (no record has PR set after the DN, rounding-mode and FD rules), sz-pr-set (no record has SZ and PR both set), nan-operand-or-result (the one FMAC record with a NaN source is taken first by nan-pattern). Forms with no corpus file in the judged set: the six refused-form pins above (reserved single-precision encodings) and the 11 double-precision files. fpscr-write-refused (125) and unaligned-data (1105) match records from the 36 earlier files and are not absences.

### New reject controls

`CONTROL fmac_wrong_fr rejected` (first admitted FMAC record, expected FRn one ulp off, reason wrong_register, field fr) in the lane; `CONTROL float empty_refused_list rejected` and `CONTROL float fmac_moved rejected` in `float_vector_contract`. The synthetic judging keeps the explicit two-form control tuple (`controls=5/5`).

### Scope of the claim

The lane is agreement with an emulator-generated subset of 49 single-precision files, never hardware accuracy. The 11 double-precision files are excluded by count and name pattern, not judged. Nothing unjudged is counted as passed.

BATCH C LANE VERDICT: PASSED
