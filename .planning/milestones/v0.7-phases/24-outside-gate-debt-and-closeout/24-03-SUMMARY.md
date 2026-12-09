---
phase: 24-outside-gate-debt-and-closeout
plan: "03"
subsystem: core
tags: [outside-gate, video-profile, decode, alias, cable-port, register-sequence]
requires:
  - phase: 24-outside-gate-debt-and-closeout
    provides: plan 24-02 host image, runner, model expectation, GATE INPUTS READY
provides:
  - outside group (879 checks) with literal citations, committed red first
  - one Core commit that runs the pinned host image to the declared exit in the video profile
  - p24-gate line at the live total
affects: [24-04, 24-05]
status: complete
requirements-completed: [OUT-01]
actuals:
  tokens: 40000
  tasks: 2
  commits: 7
plan_head_before: ec2c0140b0b016e1f1ef8cf2fc73ed17bded75b3
plan_head_after: 9b9b496ed23f614e2df9b03bef361f90b420b760
key-files:
  created:
    - .planning/phases/24-outside-gate-debt-and-closeout/24-LINE-RECORD.md
  modified:
    - src/db_cpu.c
    - src/dreamblast.c
    - src/db_internal.h
    - tests/test_holly_state.c
    - docs/verification.md
    - .planning/phases/24-outside-gate-debt-and-closeout/24-OUTSIDE-GATE.md
key-decisions:
  - "The deciding function for the Phase 23 rows sof2-store, border-store and spg-control-store moves from resolve_memory to write_bus; fixture rows and stops unchanged"
completed: 2026-12-05
---

# Phase 24 Plan 03: Video example under the video profile Summary

One red-first Core commit lets the pinned public-domain video example run in the video profile to the declared exit (fetch fault at 0), in the first run and after db_reset, with the VRAM digest equal to the independent model expectation fixed in plan 24-02. CORE COMMIT landed; the gate was not dropped.

## Tasks and commits

| Task | Result | Commit |
|---|---|---|
| 1a BASE p24-03 recorded | line record opened | 0b7feb8 |
| 1b Red outside group | `db-holly-state --group outside` and the judged run fail on the unmodified Core; src and include equal BASE | d76a037, record 90cb673 |
| 1c Test-side fixes | literal reach check (`>=`) and the alias guest's missing delay-slot nop | b7ee113 |
| 1d Single Core commit | 3,003 lines (+47) | 618f5d4, record 6727eb0 |
| 2 Regression, invariants, p24-gate | `LINE CHECK p24-gate: WITHIN total=3003 limit=3060` validated live | 9b9b496 |

## Gate results

- Measured: judged run `PASS: outside_video_run exit=fetch-fault pc=0 vram=27c12cd447c7 reset=equal controls=2/2 rejected`; the outside group passes with 879 checks.
- Measured: full Release ctest on the Core as committed: 71 of 71 passed (Holly mutation lane with its existing 32 mutants, probe pins, float, serial, paced, timer and system probe included).
- Measured: Clang ASan and UBSan build: holly_state_probe, api_contract, scene_framebuffer, system_state_probe pass under ctest; the outside group passes; the full holly_state binary passes standalone in about 58 seconds. Under ctest it hit its 60 second timeout on this loaded host (a timeout alone; limit not widened).
- Measured: Core total 3,003 against the gate stage 3,060, warning 3,150, stop 3,500. Public bound sentence updated to 3,003.
- Measured: the model, glyph art and expect.vram_sha256 were not touched; the model digest matched on the first judged run with no fitting.
- Measured: invariants against BASE: include, src/db_fpu.c, the Phase 23 and float pin fixtures and tests/test_system_probe.c unchanged; tests/test_holly_state.c has no deleted line; tools untouched.
- Measured, executed forms: a single-step trace on the relinked image executed all 22 listed rows (163 distinct words); bf.s, bra, jmp and shld are executed existing scene rows; xor, swap.b and muls.w are not executed.

## Core change (inference-free description)

Video profile only: decodes the 22 listed existing program rows by mask and match (no row added or edited); the uncached alias applies to fetch and data views; cache control 0x090D accepted from the alias; cable port long (read-back, reset to 0) and word read 0; ordered eight-store register sequence with a per-instance cursor (SOF2 only with the 640x480 control, later words only with the 640x480 size word, loads never); the cable long and cursor reset with the machine.

## Deviations from Plan

**1. [Rule 1 - Bug] Test harness defects in the red commit.** The literal reach check rejected a zero displacement, and the alias guest ended without its delay-slot nop. Both were test-side faults found at green; fixed in a separate test commit before the Core commit. No Core line was used to compensate.

**2. [Observation]** The Core suite was run on the working-tree Core before the Core commit so that a defect could still be fixed within the one Core commit; the same tree was then committed unchanged.

## Known Stubs

None.

## Threat Flags

None. The new video-profile surfaces (cable port, ordered sequence, cache control, decode widening) are the planned T-24-09 and T-24-10 mitigations and are covered by outside group cases.

## Hand-back

Plan 24-03 ends here. Plan 24-04 owns the one mutant round for the new Core paths (add src/db_internal.h to the Holly metadata file list) and the drop actions, which were not needed.

## Self-Check: PASSED

- Commits 0b7feb8, d76a037, 90cb673, b7ee113, 618f5d4, 6727eb0, 9b9b496 are ancestors of HEAD; exactly one non-revert commit touches src or include, descending from the red commit.
