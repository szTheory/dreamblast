---
phase: 21-compiled-float-guest-debt-and-closeout
plan: "06"
recorded: 2026-12-05
---

# Phase 21 final Core line record

Live measurement taken after the inventory, order, cost table and float guest block changes of plan 21-06 (no edit under `src` or `include`).

- Tracked lines under `src` and `include`, measured by `tests/test_core_bound.py`: 2767. Stop 3150, warning 2835.
- Public API revision read from the header (`DB_API_REVISION`): 6.
- `git log -1 --format=%H -- src include` prints `2c2a565dfcadc4509a750e5ecc3717c85d676c97`, equal to the commit in `21-FREEZE.md`.
- Comparison with the freeze record: total 2767 equals the freeze total 2767, and `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py` exits 0.

## Record line

```
LINE CHECK p21-final: WITHIN total=2767 limit=3150
```

Validated with `python3 -I tests/test_core_bound.py --record .planning/phases/21-compiled-float-guest-debt-and-closeout/21-LINE-RECORD.md --stage p21-final --live`.
