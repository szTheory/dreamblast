# Phase 24 line record

One line per stage, validated by tests/test_core_bound.py --record.

BASE p24-03 ec2c0140b0b016e1f1ef8cf2fc73ed17bded75b3
LINE CHECK p24-gate: WITHIN total=3003 limit=3060

## p24-final

Per-file counts of tracked files under src and include (newlines plus one for a missing final newline, the rule of `tracked_core_lines`), measured live at the end of plan 24-05 with no Core edit in this plan:

COUNT include/dreamblast/dreamblast.h 176
COUNT src/db_cpu.c 1400
COUNT src/db_fpu.c 210
COUNT src/db_holly.c 103
COUNT src/db_internal.h 215
COUNT src/dreamblast.c 899

Sum of the per-file counts: 3003.

LINE CHECK p24-final: WITHIN total=3003 limit=3150

Stop 3,500; warning 3,150 (90 percent); the total is 3003.

API revision 7, additive (profile id, format enum, max-frame constant); no revision 8.

Outside gate effect: the verdict is OUTSIDE GATE: PASSED; the total moved from 2,956 to 3,003, a delta of +47 lines, which is the measured core delta recorded in the verdict line. The p24-final total equals the p24-gate total, so plan 24-05 added no Core line.

## FINAL REF re-validation

Re-validated live at FINAL REF `13f2315b8f56e9bfff66e62cdece8afeace7a3a3` by plan 24-08 (the p24-final stage above, `python3 -I tests/test_core_bound.py --record 24-LINE-RECORD.md --stage p24-final --live`), with `git diff --quiet 618f5d4eece193a1b18cff6798e3108e0d5c733b -- src include` exiting 0:

FINAL REF re-validation: PASS: core_bound record stage=p24-final total=3003 limit=3150 verdict=WITHIN
