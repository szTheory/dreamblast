# Phase 23 line checks

One line per stage, validated by tests/test_core_bound.py --record.

BASE phase: 367520f
LINE CHECK p23-gate: WITHIN total=2938 limit=2938
LINE CHECK p23-stops: WITHIN total=2945 limit=3010
BASE p23-05 2dfb9f858be4e22ae3a6cc5d14d335c9800058ae
BASE p23-06 888126a5bb84ebdfa8a1555c9ac78e45895b97f4
BASE p23-07 f05613ba3bce7511db85e0d03cda74cb86712081
SCANOUT PROJECTION total=2962 limit=3150 decision=keep
Projection note: measured on a scratch copy holding this plan's header edits and the row-table edit drafted for the next plan (a static row struct, two rows and a lookup); the scratch total is 2,962 against the 2,945 base. The CONTEXT clause "above 3,040 after the stops plan" cannot fire under the 3,010 stage cap (the stops stage is WITHIN at 2,945); the operative trigger is a projected total above 3,150, which 2,962 does not reach.
LINE CHECK p23-scanout: WITHIN total=2956 limit=3150
BASE p23-10 ccc88dee558773a79a358cd9b414f4855eddca42
BASE p23-11 85e0f11dd1ed1b4559d483cd957325549398bac9
BASE p23-12 fe91f7e74971365a5d50d39686b9e687013c7410
LINE CHECK p23-final: WITHIN total=2956 limit=3150
