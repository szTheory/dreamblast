# Phase 20 line record

Measured with `tests/test_core_bound.py` (newline count of tracked files under `src/` and `include/`). Rule: a stage is WITHIN when the measured total is at most the stage limit (limit = 3150 - 100 - remaining projection of the later Phase 20 stages); the 100 lines are the reserve.

## FD stage (plan 20-05)

Baseline before this plan: 2569 lines (plan 20-04 gate record). The FD check, two named constants and the comment edits add 24 lines (2569 to 2593); the diff is in src/db_cpu.c only, nothing under include/.

LINE CHECK p20-fd: WITHIN total=2593 limit=2820

## Batch A measurement (plan 20-06)

Measured with `python3 -I tests/test_core_bound.py` after the batch A Core commit: total 2673 lines (2593 before; +80 across src/db_cpu.c +39, src/db_fpu.c +39 and src/db_internal.h +4; nothing under include/). Against the batch A stage limit of 2885 the measured verdict is WITHIN (212 lines of headroom); against the 3150 stop it leaves 477. This is a measurement, not the formal stage record: the `LINE CHECK p20-a` and `PROJECTION p20-a` lines are appended once by plan 20-08, which must read the live total again. The batch A Core ran 24 lines above the gate's 2649 expectation for this stage.

## Batch A closeout (plan 20-08)

Live total measured with `python3 -I tests/test_core_bound.py` after the batch A Core commit, with no Core edit since: 2673 lines. Projected remaining after batch A: 165 (batch B 65, batch C 60, contingency 40), so the projection total is 2673 + 165 = 2838.

LINE CHECK p20-a: WITHIN total=2673 limit=2885

PROJECTION p20-a: WITHIN total=2838 limit=3050

| Measure | Value | Basis |
|---|---|---|
| Lines added by batch A | 80 | 2673 minus the p20-fd total of 2593 |
| Gate expectation for batch A | 56 | 2649 minus 2593 |
| Batch A growth against its expectation | 1.43x | 80 / 56 |
| Lines per pinned row | 16 | 80 lines across the five pinned batch A rows |
| Revised batch B estimate (FDIV, FSQRT, shared round-and-pack helper) | about 93 | 65 scaled by the measured 1.43x |
| Revised batch C estimate (FMAC wide exact adder) | about 86 | 60 scaled by the measured 1.43x |

Both revised estimates differ from 65 and 60 by more than 15 lines, so the revised projection is written here and reported; the table limits stay as they are (a limit change is an amendment commit with its own reason). Under the revised estimates the end of batch B is 2673 + 93 = 2766 (limit 2950) and the end of batch C is 2766 + 86 = 2852 (limit 3010); with the 40 line contingency kept the projection is 2892, against the 3050 final limit and the 3150 stop that leaves 258 lines of slack. The remaining plan therefore still fits at the measured growth rate; nothing is trimmed and no limit moves.

BATCH B START: ALLOWED

## Batch B measurement (plan 20-10)

Measured with `python3 -I tests/test_core_bound.py` after the batch B Core commits: total 2714 lines (2673 before). By commit: shared round-and-pack extraction -22 (2651), grid flush rule +2 (2653), FDIV and FSQRT +61 (2714); nothing under include/. Net batch B growth is 41 lines, against the revised estimate of about 93. This is a measurement; the formal `LINE CHECK p20-b` record and projection follow the batch B closeout.

LINE CHECK p20-b-core: WITHIN total=2714 limit=2950

## Batch B closeout (plan 20-11)

Live total measured with `python3 -I tests/test_core_bound.py` after the batch B Core commits, with no Core edit since (`git diff --quiet HEAD -- src include` held): 2714 lines. Projected remaining after batch B: 100 (batch C 60 and contingency 40), so the projection total is 2714 + 100 = 2814.

LINE CHECK p20-b: WITHIN total=2714 limit=2950

PROJECTION p20-b: WITHIN total=2814 limit=3050

| Measure | Value | Basis |
|---|---|---|
| Lines added by batch B | 41 | 2714 minus the p20-a total of 2673 (extraction -22, grid rule +2, FDIV and FSQRT +61) |
| Gate expectation for batch B | 65 | the original batch B budget |
| Batch B growth against its original expectation | 0.63x | 41 / 65 |
| Batches A and B together | 121 lines against 121 expected | 80 + 41 against 56 + 65; ratio 1.00x |
| Revised batch C estimate (FMAC wide exact adder) | about 60 | the original 60 at the combined ratio 1.00x; the shared round-and-pack extraction lowered the lines per form, and the wide adder is the one new algorithm left, so the upper reading is the earlier 86 |

The revised estimate of about 60 equals the projection's 60 and differs from the earlier revised 86 by more than 15 lines; both are recorded here. At the upper reading the end of batch C is 2714 + 86 = 2800 (limit 3010) and with the 40 line contingency 2840, against the 3050 final limit and the 3150 stop. The limits stay as they are and nothing is trimmed.

BATCH C START: ALLOWED

## Batch C measurement (plan 20-12)

Measured with `python3 -I tests/test_core_bound.py` after the batch C Core commit: total 2767 lines (2714 before). By file: src/db_fpu.c +44, src/db_cpu.c +7, src/db_internal.h +2; nothing under include/. Batch C growth is 53 lines, against the revised estimate of about 60 and the upper reading of 86. This is a measurement; the formal `LINE CHECK p20-c` record and the final projection follow the batch C closeout.

LINE CHECK p20-c-core: WITHIN total=2767 limit=3010

## Batch C closeout (plan 20-13)

Measured with `python3 -I tests/test_core_bound.py` after the batch C judging (no Core file changed in this plan): total 2767 lines.

LINE CHECK p20-c: WITHIN total=2767 limit=3010

PROJECTION p20-c: WITHIN total=2807 limit=3050

## Final measurement (plan 20-16)

Measured with `python3 -I tests/test_core_bound.py` (`PASS: core_bound lines=2767 stop=3150 warn=2835`) after the documentation commit; no file under src/ or include/ changed in this plan. The total equals the batch C total (2767): the phase added no Core line after batch C. The default stop (3150) is not reached and the warning (2835) is not reached (2767 is 68 below the warning and 283 below the stop).

LINE CHECK p20-final: WITHIN total=2767 limit=3050
