---
phase: 20-float-breadth-and-judge
plan: "05"
subsystem: core-fpu
tags: [sh4, fpu, fd-exception, one-way-contract, regression-sweep]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-04 gate (GATE VERDICT PASSED), 20-03 literals, 20-EVIDENCE manual entry state
provides:
  - SR.FD general exception (EXPEVT H'800 / H'820 in a slot) in the scene and program profiles
  - tests/test_float_literals.c with the fd-exception group (32 literal runs)
  - Phase 19 FD pins and three public docs repinned to the exception behavior
  - 20-REGRESSION.md (red run and FD sweep) and 20-LINE-RECORD.md (p20-fd)
affects: [20-06, 20-08, 20-09, 20-10, 20-12, 20-14, 20-15]
tech-stack:
  added: []
  patterns: [literals and a recorded red run before the Core edit, two-view check (guest handler mailbox plus private fields)]
key-files:
  created:
    - tests/test_float_literals.c
    - .planning/phases/20-float-breadth-and-judge/20-REGRESSION.md
    - .planning/phases/20-float-breadth-and-judge/20-LINE-RECORD.md
  modified:
    - src/db_cpu.c
    - tests/test_fpu_state.c
    - tests/test_system_probe.c
    - docs/verification.md
    - docs/compiled-guest.md
    - README.md
key-decisions:
  - "FD check sits once in the run loop before the unsupported stop; entry retires nothing and consumes no budget (handler's first instruction runs in the same run call)"
  - "Not-taken conditional delayed branch slot is pinned with BF/S (T=1); this Core's not-taken BT/S is an ordinary-instruction model and is recorded as a divergence case"
requirements-completed: [FPU-05]
duration: about 40 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: e7c83ebadc253e486141d046d9e3620ca4b9d683
plan_head_after: 91004ef843f12d4ff8604cb906b9e4e1322941f6
actuals:
  tokens: 24000
  tasks: 3
  commits: 3
---

# Phase 20 Plan 05: FD exception Summary

With SR.FD set, the scene and program profiles now take the general FPU-disable exception at VBR + H'100 for every F-prefix word except H'FFFD plus the FPUL and FPSCR transfers, with the manual entry state, and the whole regression sweep is green.

## Verdict lines

```
RED RUN fd-exception: FAIL group=fd-exception
LINE CHECK p20-fd: WITHIN total=2593 limit=2820
REGRESSION CHECK fd: PASSED
PASS: float_literals groups=1 literals=32
PASS: core_bound record stage=p20-fd total=2593 limit=2820 verdict=WITHIN
PASS: float_vectors files=36 admitted=1121 excluded=16879 pending=0 refused=13 controls=5/5 rejected
```

## What was built

- **Task 1.** `tests/test_float_literals.c` (`--group NAME`, `FAIL group=NAME` first on stderr, `PASS: float_literals groups=N literals=M`). The fd-exception group transcribes the fixture FD cases: each runs with a guest handler at VBR + H'100 that stores EXPEVT (P4 window), SPC, SSR, SGR, SR and a marker, then cross-checks the private fields, retired count and bank exchange. Red run on the unchanged Core recorded before the edit.
- **Task 2.** One check in `db_run` after the fetch and before the `row_index == 0` stop: FPU-space word or decoded `DB_OP_FPU` row, scene or program profile, SR.FD set. SR.BL set stops unsupported with the machine unchanged. Otherwise EXPEVT H'800 or H'820 (pending branch), SPC = pc or pc - 2, pending branch cleared, `enter_exception` at the general vector, `continue` (no retire, no budget). FD half of the `execute_fpu` guard removed; PR=1 half stays. +24 lines in `src/db_cpu.c`; `include/` untouched.
- **Task 3.** `test_fd_policy` and its comment, the `fadd-sr-fd1` probe row and its parallel initializer, and three docs repinned. Full sweep and records.

## Suite results (background, headless, bounded)

| Check | Result | Time |
|---|---|---|
| float_literals fd-exception (and whole suite) | PASS literals=32 | under 1 s |
| ctest fpu_state, system_state_probe, 3 mutation lanes, float_pins, float_breadth_pins, core_bound, evidence_contract | 9 of 9 passed | 9 s (lanes 2.2, 2.3, 3.6 s) |
| integer judge hash vs build-vectors/integer-judge.sha256 | equal (diff empty) | 1 s |
| float lane closure | line equals the prediction | under 1 s |
| `scripts/check.sh` full tier | 60 of 60 passed, evidence validated | 50 s |
| evidence_contract `--group public` | passed (170 files) | under 1 s |

## Deviations from Plan

**1. [Plan vs repo] Fixture slot case uses BT/S with T=0 but this Core treats not-taken BT/S as an ordinary instruction.**
- The Core pins this (tests/serial_capture.c not-taken BT/S is a NOP; the vector judge). Changing it would alter the integer contract, so the Core was not touched.
- The fixture id `fd-slot-fadd-after-branch-not-taken` is realized with BF/S and T=1 (always a delayed branch in this Core; same expected H'820 and SPC = branch address, both profiles). A separate case `fd-bt-s-not-taken-slot-is-ordinary-in-this-core` pins what this Core does (H'800, SPC = the FADD). Open for the orchestrator: whether the BT/S model should later match the fixture literal (an integer-contract decision, not made here).
- Commit: 6751ada.

**2. [Plan vs repo] Program profile cannot read EXPEVT or STC SPC/SSR/SGR/SR.**
- The P4 EXPEVT window and the STC forms are scene-only. The program-profile handler stores only a marker; EXPEVT, SPC, SSR, SGR and SR are checked through the private fields there. Scene checks all values from the guest mailbox.

**3. [Plan vs repo] Non-FPU forms (LDS Rm,MACH H'410A and STS PR,Rn H'022A) decode only in the program profile.**
- The fixture names the scene profile; those two cases run in the program profile.

**4. [Plan addition] `fd-clear-executes-normally`** (same FADD with FD clear, 1.0 + 2.0 = 3.0) added to cover the plan's "FD clear gives normal execution" line.

## Auth gates

None.

## Known Stubs

None.

## Threat Flags

None. The FD entry reuses the existing exception entry; no new surface.

## Self-Check: PASSED

- tests/test_float_literals.c, 20-REGRESSION.md, 20-LINE-RECORD.md exist; commits 803a1ef, 6751ada, 91004ef are ancestors of HEAD; measured commit count 3.
