---
phase: 19-float-state-and-tracer
plan: "06"
subsystem: core-size-bound
tags: [core-bound, line-budget, verdict]
requires: ["19-05"]
provides:
  - tests/test_core_bound.py guard (stop 3150, warn 2835) and numeric LINE record validator
  - CORE_LIMIT 3150 in the Linux portable tool
  - 19-LINE-RECORD.md with the tracer LINE VERDICT
affects: [19-07, 19-08, 19-10, 19-12, 19-16]
key-files:
  created:
    - tests/test_core_bound.py
    - .planning/phases/19-float-state-and-tracer/19-LINE-RECORD.md
  modified:
    - tools/linux_portable.py
    - CMakeLists.txt
    - tests/required-suites.json
    - docs/verification.md
key-decisions:
  - "Stage limits are 3150 - 500 - remaining: tracer 2470, moves 2540, transfers 2630, refusals 2650, final 2650"
requirements-completed: [FPU-02, FPU-04]
duration: 10 min
completed: 2026-12-05
status: complete
commits: 2
plan_head_before: dbb26fa07980defa3f0c995d76456e2412d5a39c
plan_head_after: cef2cd22711630c320df2ddd98a3580705611eff
actuals:
  tokens: 6000
  tasks: 2
  commits: 2
---

# Phase 19 Plan 06: Core size bound and tracer line verdict Summary

A portable core_bound suite now fails above 3,150 tracked Core lines, warns above 2,835, and validates every recorded LINE line against one integer rule; the tracer measured 2,436 lines (+142 over the 2,294 baseline).

LINE VERDICT: WITHIN total=2436 limit=2470

## Accomplishments

- tests/test_core_bound.py: default guard prints `PASS: core_bound lines=2436 stop=3150 warn=2835`; `--record --stage [--live]` validates exactly one line per stage, limit equal to the table, WITHIN only when total <= limit, and a fresh total under --live. Eight counted controls (3151 fail, 2836 warn, 2835 no warn, WITHIN over limit, wrong limit, two lines, no line, stale total, STOP within limit) run on every invocation.
- Registered ctest core_bound (TIMEOUT 30) in required and portable; the inventory is 54 suites: 40 portable and 14 local-toolchain, and the docs sentence matches.
- CORE_LIMIT raised 2517 to 3150; the synthetic 2517 fixture is untouched and test_linux_portable passes (12 controls).
- 19-LINE-RECORD.md: per-file counts (db_cpu.c 1190, dreamblast.c 831, db_internal.h 173, dreamblast.h 172, db_fpu.c 70), delta +142, headroom 34 lines against the tracer limit.

## Verification

- core_bound default: PASS lines=2436.
- `--record ... --stage tracer --live`: PASS total=2436 limit=2470 verdict=WITHIN.
- tier_contract: PASS portable=40 local_toolchain=14. test_linux_portable: PASS. evidence_contract --group public: pass.
- src/db_fpu.c is tracked. The full check was not rerun; no src/ or include/ file changed.

## Deviations from Plan

None - plan executed exactly as written.

## Known Stubs

None.

## Self-Check: PASSED
