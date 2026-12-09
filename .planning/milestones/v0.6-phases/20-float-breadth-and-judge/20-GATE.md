# Phase 20 Hard Gate Record

Written by plan 20-04 before any Core edit. Every row names the command run now and its observed result. Corpus composition: 49 judged-set files (36 judged in Phase 19 plus 13 remaining in-lane forms), 6 refused-form pins, 11 double-precision files excluded by name; 49 + 6 + 11 = 66 of the 233-file listing. Core commit under test: cc1191e87c7c9cb12daed5090c0d15160eda58a5 (the last commit touching src and include).

## Hard-gate checklist

| # | Item | Command | Observed |
|---|------|---------|----------|
| 1 | Remaining-form list | read from 20-EVIDENCE.md section 1 and 20-CENSUS.md section 1 | 13 forms in three batches. Batch A (10): FCMP/EQ, FCMP/GT, FLOAT, FTRC, FABS, FNEG, FLDI0, FLDI1, FLDS, FSTS. Batch B (2): FDIV, FSQRT. Batch C (1): FMAC. Six forms stay refused (FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS; the six pinned files `1111mmm010111101`, `1111nn0111111101`, `1111nnmm11101101`, `1111nnn010101101`, `1111nnn011111101`, `1111nnnn01111101`, all `_sz0_pr0.json.bin`). The 11 double-precision files are the `1111...` files whose name ends `_pr1.json.bin`; they are excluded by name and only counted (`excluded_pr1` = 11 in the float manifest) |
| 2 | Per-form evidence route | read from 20-EVIDENCE.md section 6 (ROUTE table), form by form | 13 rows, each with batch, manual section, model function, corpus file pattern, literal group and expected ledger rules; plus the fd-exception and fpscr literal groups. Routes unchanged since plan 20-01 |
| 3 | Model self-test | `python3 -I tests/test_float_model.py` | `PASS: float_model literals=498 controls=14` |
| 4 | Model versus corpus | `python3 -I tools/float_census.py --corpus build-vectors/sh4 --manifest tests/fixtures/sh4/vector_float_manifest.json --cross-check` | `PASS: float_census breadth cross-check compared=830 agreed=801 ledgered=29 disagreed=0 flush_after_only=0 flush_before_only=0`; the flush-variant info line reports after_agreed=170 before_agreed=170 grid_agreed=170 over 193 records, 0 records separate the variants; the Phase 19 line (compared=211 agreed=211) is part of the same run's contract |
| 5 | Frozen predictions, commit order | same command with `--check tests/fixtures/sh4/vector_float_predictions.json`; `git log -1 --format=%H -- src include` | `PASS: float_census breadth files=13 admitted=801 excluded=5699 disagreements=6 stages=3` and `PASS: float_census files=49 judged=36 refused_by_design=13 refused_pins=6 admitted=1121 excluded=16879 layout=8`; the frozen line in 20-CENSUS.md reads `PREDICTIONS FROZEN: breadth files=13 admitted=801 excluded=5699 disagreements=6`; `git log -1 --format=%H -- src include` prints cc1191e87c7c9cb12daed5090c0d15160eda58a5, equal to the `breadth_core_commit` value in the predictions file, and the predictions commit 0aa18c5 precedes every Phase 20 Core edit (there is none yet) |
| 6 | Own literals file | `python3 -I tests/test_float_breadth_pins.py --group literals --stage none` | `PASS: float_breadth_pins group=literals literals=176 fd_cases=16 pending=4`; counted literals by group: rounding 18, denormal 20, nan 21, convert 22, compare 18, bits 15, fpscr 13, div 17, sqrt 14, fmac 18 (total 176); pending group flush-grid 4 (not counted); 16 FPU-disable entry cases. Every counted literal agrees with the independent model |
| 7 | Row and word pin plan | `python3 -I tests/test_float_breadth_pins.py --group all --stage none` | `PASS: float_breadth_pins rows=8 words=16 literals=176 sweep=3802 controls=12` preceded by the PENDING line below; sweep check `python3 -I tools/float_sweep.py --check tests/fixtures/sh4/float_sweep.inc` gives `PASS: float_sweep records=3802 bytes=202052` |
| 8 | Integer judge baseline | `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build/db-vector-judge \| sha256sum \| diff - build-vectors/integer-judge.sha256` | exit 0, no output: the fresh output hash equals the stored Phase 19 baseline, which stays the reference through this phase |
| 9 | Core and recipe files untouched | `git diff --quiet HEAD -- src include`; `git diff --quiet 4ab7877 HEAD -- tools/float_guest.py tools/paced_guest.py tools/compiled_artifact.py tools/compiled_guest.py tools/sh4-toolchain.json tests/fixtures/sh4/compiled_float.c tests/fixtures/sh4/compiled_float.json tests/fixtures/sh4/compiled_float.ld tests/fixtures/sh4/float_pins.json` | both exit 0 (4ab7877 is the last Phase 19 commit that touched the recipe files; no Phase 20 commit changed them) |
| 10 | Public hygiene | `python3 -I tests/test_evidence_contract.py --group public` | `GROUP public pass controls=3` |
| 11 | FD one-way contract | recorded decision | The owner pre-authorized adopting the recorded FD decisions (entry state from the manual: EXPEVT H'800 and H'820 in a slot, SPC = pc or pc - 2, SSR, SGR, SR MD RB BL set, PC = VBR + H'100; the faulting instruction retires nothing and consumes no budget), so no human checkpoint is added. Plan 20-05 must cite the 20-EVIDENCE.md section (3 and 5) for every entry-state value |
| 12 | Registration | `python3 -I tests/test_tier_contract.py`; `python3 -I tests/test_scene_qualification.py` | `PASS: tier_contract portable=43 local_toolchain=17 controls=12/12 rejected configure=portable:43 full:60`; scene qualification `Ran 21 tests ... OK`; docs sentence reads 60 suites: 43 portable and 17 local-toolchain |
| 13 | Line bound baseline and validator | `python3 -I tests/test_core_bound.py` | `PASS: core_bound lines=2569 stop=3150 warn=2835`; Phase 20 limits 2820, 2885, 2950, 3010, 3050 asserted; Phase 19 limits unchanged |

The registered suite prints one pending line and then its PASS line, so the PASS contract is unchanged. Exact output of the pending group, which is reported separately and never counted as passed:

```
PENDING: group=flush-grid literals=4 expected value is the grid reading, red until the Core adopts the rule; not counted as passed
PASS: float_breadth_pins rows=8 words=16 literals=176 sweep=3802 controls=12
```

## Flush-rule decision

FLUSH-RULE: DECIDED-BY-MANUAL-EXAMPLE

Decision (orchestrator amendment, 20-AMENDMENT-FLUSH.md): the Core flush rule for all arithmetic forms is `grid`: round on the denormal grid (multiples of 2^-149), then flush a result that is still denormal. Only `grid` reproduces the manual's worked example (6.7.1: FMUL H'00FFF000 * H'3F000800, round to nearest, DN = 1, result H'00800000); `after` and `before` both give zero. The corpus agrees with all three variants on 404 of 404 comparable records (211 Phase 19 plus 193 breadth) and separates none, so the evidence limit is one worked example and no corpus separation, and hardware agreement is unproven. Consequences recorded here:

- The Phase 19 default (flush after rounding) is superseded.
- The Core change lands in plan 20-10 inside the shared round-and-pack helper extraction (one tail for multiply, add, divide, square root and fused multiply-add); the existing Phase 19 multiply and add tests are repinned in that plan and the manual example literal turns from red to green there.
- Until plan 20-10 the literal group `flush-grid` is pending (expected red, named in the pin test), prints the PENDING line above and is not counted as passed. The sweep expectations also use `grid`; no sweep record separates the variants (0 of 3802), so only the manual example literal changes colour at the rule change.
- Mutants: `flush-before-rounding` is kept and `flush-after-rounding` is added, killed by the manual-example literal (see the design table).
- Documentation (plan 20-16) states the rule, its single-example evidence and that hardware agreement is unproven.

## Mutant and anchor design

Anchor strategy for every mutant: the Core file and a textual anchor that matches exactly once; the anchor text is chosen when the code lands and pinned by lane, id and digest in the mutant table of the literals suite. Every mutant is judged by the literals suite alone; the corpus lane is never invoked for a mutant. Plan 20-09 lands the early set against the first batch-A code; plan 20-14 lands the rest after the shared helper extraction of plan 20-10, so the extraction cannot strand an anchor.

| Mutant | Core file and anchor | Group that must kill it | Literal ids expected to fail | Lands in |
|---|---|---|---|---|
| rn-for-rz | src/db_cpu.c, the rounding-mode branch of the round-and-pack helper | rounding | rounding literals under round toward zero (FLOAT, FDIV, FMUL ties) | 20-14 |
| dn-ignored | src/db_cpu.c, `flush_operand` | denormal | denormal-source literals (FDIV, FSQRT, FMAC with a denormal operand) | 20-14 |
| fd-ignored | src/db_cpu.c, the FPU-disable check at the FPU dispatch | fd-exception | every FD entry case with SR.FD set | 20-09 |
| host-nan-pattern | src/db_cpu.c, the NaN return of the arithmetic wrapper | nan | nan literals expecting H'7FBFFFFF | 20-14 |
| fmac-two-roundings | src/db_cpu.c, the FMAC arm | fmac | the double-rounding FMAC literals | 20-14 |
| fd-slot-expevt | src/db_cpu.c, the FD entry slot value H'820 replaced by H'800 | fd-exception | the slot cases after a taken and a not-taken branch | 20-09 |
| fsqrt-rounding-ignored | src/db_cpu.c, FSQRT rounding mode | sqrt | sqrt rounding literals under round toward zero | 20-14 |
| ftrc-denormal-not-flushed | src/db_cpu.c, FTRC operand flush | convert | FTRC denormal literal | 20-14 |
| ftrc-nan-max | src/db_cpu.c, FTRC NaN returns H'7FFFFFFF | convert | FTRC qNaN and sNaN literals expecting H'80000000 | 20-14 |
| fmac-addend-dropped | src/db_cpu.c, FMAC addend | fmac | FMAC literals with a nonzero FRn | 20-14 |
| flush-before-rounding | src/db_cpu.c, the flush step of the shared round-and-pack tail, moved before rounding | denormal and flush-grid | manual-example literal and the three edge literals that carry a rounding up to the minimum normal | 20-14 |
| flush-after-rounding | src/db_cpu.c, the flush step of the shared tail, moved after normal-range rounding (the Phase 19 rule) | flush-grid | the manual-example literal (expects H'00800000; the mutant gives zero) | 20-14 |
| ftrc-saturation-off-by-one | src/db_cpu.c, FTRC range bound | convert | H'4EFFFFFF and H'4F000000 boundary literals | 20-14 |
| fcmp-gt-as-ge | src/db_cpu.c, FCMP/GT comparison | compare | equal-operand FCMP/GT literal | 20-14 |
| fpscr-new-form-flag | src/db_cpu.c, a new form sets a flag bit | fpscr | FPSCR-unchanged literals of the new forms | 20-14 |
| div-zero-sign | src/db_cpu.c, FDIV zero-divisor sign | div | signed zero-divisor literals | 20-14 |
| sqrt-negzero-as-poszero | src/db_cpu.c, FSQRT of -0 | sqrt | sqrt(-0) literal | 20-14 |
| fneg-noop | src/db_cpu.c, FNEG | bits | FNEG literals | 20-14 |

The early set of plan 20-09 is `fd-ignored` and `fd-slot-expevt` (the FD entry is the first Core change); everything else is held for plan 20-14. The five named mutants of the plan are rows 1 to 5; the per-group extras are rows 6 to 10; the cheap per-form mutants for the remaining groups (convert, compare, fpscr, div, sqrt, bits) are rows 13 to 18; the two flush mutants are rows 11 and 12.

Controls of the mutant lane: the unmutated baseline passes; an anchor matching zero times is refused; an anchor matching twice is refused; an unchanged anchor (replacement equal to the original) is refused as not a mutation; a comment-only edit survives (reported as surviving, so the lane distinguishes behaviour from text); a one-ulp-wrong expected literal fails the lane; and a mutant is judged by the literals suite alone, with the corpus lane never invoked.

## Line projection

Formula: `total + remaining + 100 <= 3150`, where 100 is the reserve for the next phase and `remaining` is the projected lines still to come at that stage. Measured baseline: `python3 -I tests/test_core_bound.py` prints `PASS: core_bound lines=2569 stop=3150 warn=2835`.

Owner-reviewed estimates (CONTEXT): FD entry about 15 lines, batch A forms about 65, batch B about 65, batch C about 60, contingency 40. Stage limits, asserted in tests/test_core_bound.py:

| Stage | Remaining after stage | Limit (3150 - 100 - remaining) | Expected total |
|---|---|---|---|
| p20-fd | 230 | 2820 | about 2584 |
| p20-a | 165 | 2885 | about 2649 |
| p20-b | 100 | 2950 | about 2714 |
| p20-c | 40 | 3010 | about 2774 |
| p20-final | 0 | 3050 | at most 3050 |

At the baseline the full projection is 2569 + 230 + 100 = 2899, which is under 3150 with 251 lines of slack. Stop rule: a STOP verdict at any stage ships the most useful set in batch order A, B, C and is reported; the executor never resolves it by raising a limit or trimming evidence. A stage limit is re-set only by an amendment commit with a stated reason.

## Open items

| Item | Status and default | Where documented |
|---|---|---|
| FLUSH-RULE | Decided by the manual's worked example: `grid`. Evidence limit: one worked example, no corpus separation, hardware agreement unproven. Phase 19 `after` default superseded; Core change in plan 20-10 | 20-AMENDMENT-FLUSH.md, 20-EVIDENCE.md section 7, this file; docs in plan 20-16 |
| CAUSE-CLEAR | Re-asserted: arithmetic and the new forms never set or clear FPSCR cause and flag bits; written bits are kept. The manual pseudo-code clears the cause bits at the start of an operation, so this is a known deviation by an owner-visible decision. The corpus cannot discriminate: 0 screened records change FPSCR in the 13 files | 20-EVIDENCE.md section 8 item 2, 20-CENSUS.md section 7 |
| 8-byte pair alignment | Stays corpus-derived (pair access aligned only at a multiple of 8, single at a multiple of 4; other records excluded by the unaligned-data rule); the manual's quadword wording supports but does not state it. Out of scope for the new forms, none of which accesses data memory | 20-EVIDENCE.md section 8 item 3 |
| LDS FPSCR evidence | Rests on hand-derived literals (the two corpus files admit zero records); 13 fpscr literals | 20-EVIDENCE.md section 8 item 4 |

## Verdict

Every checklist row is met: the model self-test and the corpus cross-check pass, the predictions are frozen against the Core commit that is still the last Core commit, the own literals and sweep agree with the independent model, the integer judge hash equals the stored baseline, the Core and recipe files are untouched, public hygiene passes and the pin suite is registered in the portable tier. The one pending group (flush-grid) is by design red until plan 20-10 and is not counted. The projection (2899 against 3150) leaves room for all three batches.

GATE VERDICT: PASSED
