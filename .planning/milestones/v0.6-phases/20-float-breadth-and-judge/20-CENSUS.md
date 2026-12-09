# Phase 20 Plan 02: Breadth Census

Counts only. No record value is printed or stored here; records are named by file and zero-based index. All numbers come from `tools/float_census.py` run over the hash-verified corpus with the independent model in `tools/float_model.py`. No Core run produced any count. `src/` and `include/` are unchanged by this plan.

## 1. Cross-check of the model against the 13 in-lane files

Screens (same as the Phase 19 forms): SR.FD clear, rounding mode 0 or 1, DN set, no enable bit, PR clear. Compared fields: the destination (register, FPUL or the T bit), every unrelated register (fp0, the other fp1 registers, the general registers except the recorded padding add of R1, FPUL where not a destination, SR except the compare T bit) and FPSCR. FLDS and FTRC read their FRm from bits 11..8.

| Form | Batch | Records | Compared | Agreed | Ledgered | Disagreed | after_only | before_only | fpscr_changed | Admitted | Excluded by rule |
|---|---|---|---|---|---|---|---|---|---|---|---|
| FCMP/EQ | A | 500 | 55 | 55 | 0 | 0 | 0 | 0 | 0 | 55 | fd-set=263 reserved-rm=132 dn-clear=50 |
| FCMP/GT | A | 500 | 67 | 67 | 0 | 0 | 0 | 0 | 0 | 67 | fd-set=234 reserved-rm=130 dn-clear=69 |
| FLOAT | A | 500 | 65 | 65 | 0 | 0 | 0 | 0 | 0 | 65 | fd-set=251 reserved-rm=122 dn-clear=62 |
| FTRC | A | 500 | 59 | 53 | 6 (ftrc) | 0 | 0 | 0 | 0 | 53 | fd-set=239 reserved-rm=144 dn-clear=58 ftrc-disagree=6 |
| FABS | A | 500 | 65 | 65 | 0 | 0 | 0 | 0 | 0 | 65 | fd-set=258 reserved-rm=109 dn-clear=68 |
| FNEG | A | 500 | 64 | 64 | 0 | 0 | 0 | 0 | 0 | 64 | fd-set=236 reserved-rm=141 dn-clear=59 |
| FLDI0 | A | 500 | 59 | 59 | 0 | 0 | 0 | 0 | 0 | 59 | fd-set=242 reserved-rm=127 dn-clear=72 |
| FLDI1 | A | 500 | 65 | 65 | 0 | 0 | 0 | 0 | 0 | 65 | fd-set=236 reserved-rm=128 dn-clear=71 |
| FLDS | A | 500 | 58 | 58 | 0 | 0 | 0 | 0 | 0 | 58 | fd-set=258 reserved-rm=135 dn-clear=49 |
| FSTS | A | 500 | 80 | 80 | 0 | 0 | 0 | 0 | 0 | 80 | fd-set=226 reserved-rm=138 dn-clear=56 |
| FDIV | B | 500 | 80 | 80 | 0 | 0 | 0 | 0 | 0 | 80 | fd-set=204 reserved-rm=138 dn-clear=78 |
| FSQRT | B | 500 | 55 | 33 | 22 (nan) | 0 | 0 | 0 | 0 | 33 | fd-set=258 reserved-rm=123 dn-clear=64 nan-pattern=22 |
| FMAC | C | 500 | 58 | 57 | 1 (nan) | 0 | 0 | 0 | 0 | 57 | fd-set=238 reserved-rm=132 dn-clear=72 nan-pattern=1 |
| Total | | 6500 | 830 | 801 | 29 | 0 | 0 | 0 | 0 | 801 | fd-set=3143 reserved-rm=1699 dn-clear=828 nan-pattern=23 ftrc-disagree=6 |

Result line: `PASS: float_census breadth cross-check compared=830 agreed=801 ledgered=29 disagreed=0 flush_after_only=0 flush_before_only=0`. The Phase 19 line is unchanged: `PASS: float_census cross-check compared=211 agreed=211 disagreed=0 flush_after_only=0 flush_before_only=0`.

The compared count (830) is larger than the admitted count (801) by the 29 ledgered records: the cross-check compares them, the rule table excludes them. The ledgered records agree with the model on every field except the named one. The six FTRC records have a positive source of at least 2^31 (or +INF) and a recorded FPUL other than H'7FFFFFFF, where the manual table gives +MAX (section 9.46). The 23 NaN-pattern records (22 FSQRT, 1 FMAC) have a model result of the canonical qNaN H'7FBFFFFF and a recorded NaN with another pattern (manual 6.2.2). The corpus is not rewritten and the Core is not adjusted to it.

## 2. FLUSH-RULE variants over the corpus (after, before, grid)

Requested by the orchestrator after the third variant `grid` (round on the denormal grid of multiples of 2^-149, then flush a result that is still denormal) was found to be the only one that reproduces the manual's worked FMUL example. Every screened record was recomputed under all three variants; no prediction default changed.

| Set | Records compared | after agreed | before agreed | grid agreed | Records that separate the variants |
|---|---|---|---|---|---|
| FADD, FSUB, FMUL (Phase 19 files, screens of the Phase 19 cross-check) | 211 | 211 | 211 | 211 | 0 |
| FDIV, FSQRT, FMAC (breadth, destination and unrelated state both required) | 193 | 170 | 170 | 170 | 0 |
| All other new forms | no flush step in the operation | not applicable | not applicable | not applicable | 0 |

The 193 breadth records are the 80, 55 and 58 compared records of FDIV, FSQRT and FMAC; 170 = 80 + 33 + 57 agreed and 23 are the ledgered NaN-pattern records, which disagree under every variant for the NaN reason only. No admitted record separates the three variants, so the corpus cannot decide the Core default: the manual's worked example is the only evidence that separates `grid` from `after` and `before`. The FLUSH-RULE status stays OPEN; the decision before Core batch B stays with the orchestrator and owner.

## 3. Ordered rule table

First matching rule wins. The nine Phase 19 rules keep their order for the 36 Phase 19 files; the breadth table is the ordered list below. Citations are to the SH-4 Software Manual (Rev 6.00) sections recorded in the evidence file.

| # | Rule | Fact and citation |
|---|---|---|
| 1 | fd-set | SR.FD is 1 in the initial state; the recorded post-state of an FPU-disable exception is not comparable with the project entry and is excluded (5.6.2) |
| 2 | reserved-rm | rounding mode 2 or 3 is reserved (6.3.2) |
| 3 | dn-clear | DN is 0: denormals are not modelled (6.2.3) |
| 4 | enable-bits | an exception enable bit is set: traps not implemented |
| 5 | pr-set | PR is 1 with SZ 0: double precision not implemented |
| 6 | sz-pr-set | SZ and PR both 1: not implemented |
| 7 | fpscr-write-refused | the stored FPSCR value would be refused |
| 8 | nan-pattern (new) | FDIV, FSQRT or FMAC recorded destination is a NaN other than H'7FBFFFFF; the manual fixes the canonical qNaN (6.2.2) |
| 9 | nan-operand-or-result (extended) | a source or the recorded destination of FADD, FSUB, FMUL, FDIV, FSQRT or FMAC is a NaN (6.2.2); FDIV n and m, FSQRT n, FMAC FR0, m and n |
| 10 | ftrc-disagree (new) | FTRC source is +INF or positive and at least 2^31 and the recorded FPUL is not H'7FFFFFFF; the manual table gives +MAX (9.46) |
| 11 | unaligned-data | effective address not a multiple of the access size |

FCMP, FLOAT, FTRC (other than the disagreement), FABS, FNEG, FLDS, FSTS and FLDI records with NaN sources are compared, not excluded, because the manual fixes their result.

Per-rule totals over the 13 files (6500 records, 801 admitted, 5699 excluded):

| Rule | Count |
|---|---|
| fd-set | 3143 |
| reserved-rm | 1699 |
| dn-clear | 828 |
| enable-bits | 0 |
| pr-set | 0 |
| sz-pr-set | 0 |
| fpscr-write-refused | 0 |
| nan-pattern | 23 |
| nan-operand-or-result | 0 |
| ftrc-disagree | 6 |
| unaligned-data | 0 |

The per-file counts are in the table of section 1 and in the `breadth` key of the predictions file.

## 4. Per-batch cumulative lane totals

The 36 Phase 19 files admit 1121 and exclude 16879 (unchanged). Each row adds the batch to the previous one. Later plans must reproduce these lines (the controls suffix of the lane line is omitted here); the refused count is the number of in-lane files not yet judged, falling from 13.

| After batch | Judged files | Records | Admitted | Excluded | Line shape later plans reproduce | Rules matching nothing (declared absences) |
|---|---|---|---|---|---|---|
| A (10 forms) | 46 | 23000 | 1752 | 21248 | `PASS: float_vectors files=46 admitted=1752 excluded=21248 pending=0 refused=3` | enable-bits, pr-set, sz-pr-set, nan-pattern, nan-operand-or-result |
| A + B (FDIV, FSQRT) | 48 | 24000 | 1865 | 22135 | `PASS: float_vectors files=48 admitted=1865 excluded=22135 pending=0 refused=1` | enable-bits, pr-set, sz-pr-set, nan-operand-or-result |
| A + B + C (FMAC) | 49 | 24500 | 1922 | 22578 | `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0` | enable-bits, pr-set, sz-pr-set, nan-operand-or-result |

Note on `fpscr-write-refused` and `unaligned-data`: these two rules do match records in the 36 Phase 19 files (the FPSCR load files and the memory forms), so they are not absences at any stage. The three batches match none of their records, which is a property of the 13 files only.

## 5. Disagreements (ftrc-disagree)

Pinned count: 6. Ids are the file name and the zero-based record index in the corpus file (the corpus is not rewritten, and the Core follows the manual).

- 1111mmmm00111101_sz0_pr0.json.bin#206
- 1111mmmm00111101_sz0_pr0.json.bin#210
- 1111mmmm00111101_sz0_pr0.json.bin#359
- 1111mmmm00111101_sz0_pr0.json.bin#399
- 1111mmmm00111101_sz0_pr0.json.bin#402
- 1111mmmm00111101_sz0_pr0.json.bin#470

Each is counted once under `ftrc-disagree` inside the excluded total. A changed count or id fails `--check`.

## 6. Comparison with the research prototype

Prototype shape: 801 admitted, 3143 fd-set, 1699 reserved rounding mode, 828 DN clear, 23 NaN pattern, 6 FTRC disagreement, 6500 records.

Real counts: identical in every field. No difference to explain. The prototype rule order (FD, reserved RM, DN clear, PR or enable bits, NaN pattern, FTRC disagreement) equals the real order for these files because none of the 13 files has an enable bit, PR, an FPSCR write or an unaligned access, so the Phase 19 rules that sit between the DN rule and the NaN rules change nothing. The extended nan-operand-or-result rule is a declared absence: among the screened FDIV, FSQRT and FMAC records the only record with a NaN source is one FMAC record, and its recorded NaN destination is non-canonical, so nan-pattern (earlier in the order) takes it. The other 22 nan-pattern records (FSQRT) have no NaN source: they are square roots of negative values whose recorded result is a NaN with another pattern.

## 7. FPSCR-change check

Screened records (the screens of section 1) in the 13 files whose final FPSCR differs from the initial FPSCR: 0 in every file (the `fpscr_changed` column). No `fpscr-flags-set` rule was added. The project never sets cause or flag bits, and the recorded vectors do not set them for these forms either, so the evidence and the project agree.

## 8. Declared absences

| Rule | Why it matches nothing in the 13 files |
|---|---|
| enable-bits | the corpus files for these forms never set an exception enable bit |
| pr-set | no record has PR set after the DN, rounding-mode and FD rules |
| sz-pr-set | no record has SZ and PR both set |
| fpscr-write-refused | none of the 13 forms writes FPSCR |
| nan-operand-or-result | the one screened record with a NaN source is taken by nan-pattern first (section 6); the Phase 19 files match it zero times too |
| unaligned-data | none of the 13 forms accesses data memory |

At stage A the rule `nan-pattern` is also unmatched because the forms that carry it (FSQRT in batch B, FMAC in batch C) have not landed; it matches 22 records at A+B and 23 at A+B+C.

## 9. Freeze rule

These predictions are derived from the encodings and the recorded initial and final states only. They are never regenerated from a Core run. An amendment is its own commit with a stated reason, and `--write-breadth` refuses to overwrite an existing breadth key. Phase 19 keys, its ledger and its Core commit are byte-identical to HEAD at the start of this plan. The `breadth_core_commit` is the last commit that touched `src/` or `include/`.

PREDICTIONS FROZEN: breadth files=13 admitted=801 excluded=5699 disagreements=6
