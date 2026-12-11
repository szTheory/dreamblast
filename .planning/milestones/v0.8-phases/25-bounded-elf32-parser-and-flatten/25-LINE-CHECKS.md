# Phase 25 loader line checks

The loader tree is counted separately from the Core with the same newline rule, measured live from
`git ls-files -- loader`. Each stage records the loader total beside the Core total; the loader is never
subtracted from the Core and the Core is never predicted. The loader stop is 350 and the warning is 315.
The loader tree holds only `loader/*.h` and `loader/*.c`.

LINE CHECK p25-gate: WITHIN loader=314 limit=350 core=3003 core_limit=3500
LINE CHECK p25-tracer: WITHIN loader=314 limit=350 core=3003 core_limit=3500
LINE CHECK p25-final: WITHIN loader=333 limit=350 core=3047 core_limit=3500
