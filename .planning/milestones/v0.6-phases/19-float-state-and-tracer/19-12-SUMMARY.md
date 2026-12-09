---
phase: 19-float-state-and-tracer
plan: "12"
subsystem: float-refusals
tags: [fpu, refusals, fd-policy, pr-guard, source-control, api-pin]
requires: ["19-11"]
provides:
  - SR.FD=1 and FPSCR.PR=1 guard at the head of the FPU executor (unsupported stop, machine unchanged)
  - refusal, PR, FD and word sweeps in the state suite; float refusal rows in the whole-machine probe
  - float_pins source group (host float control) and api group (revision 6, header digest)
  - LINE CHECK refusals and REGRESSION CHECK refusals records, POLICY RECORDED line
affects: [19-13]
key-files:
  created: []
  modified:
    - src/db_cpu.c
    - tests/test_fpu_state.c
    - tests/test_system_probe.c
    - tests/test_float_pins.py
    - tests/fixtures/sh4/float_pins.json
    - .planning/phases/19-float-state-and-tracer/19-LANE-RESULT.md
    - .planning/phases/19-float-state-and-tracer/19-LINE-RECORD.md
    - .planning/phases/19-float-state-and-tracer/19-REGRESSION.md
key-decisions:
  - "FD=1 refuses float forms as unsupported until Phase 20 replaces it with the FPU-disable exception (POLICY RECORDED: FD1-REFUSAL)"
  - "The PR guard covers every float form, including LDS and STS transfers, not only arithmetic"
requirements-completed: [FPU-04, FPU-02]
duration: 40 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: cab78c5ee95736de752c326091c37c15bf51f5e0
plan_head_after: 63327a280c8ae1489eaf6326e15d7137d86598b9
actuals:
  tokens: 30000
  tasks: 3
  commits: 3
---

# Phase 19 Plan 12: Refusals Summary

Every float behaviour outside the supported set now stops unsupported with the whole machine unchanged: PR=1, SR.FD=1, the six named approximate and double forms, and every F word the 20 rows do not decode.

## Results

- Red first: before the guard, `fpu_state` stopped at the PR=1 row sweep (FMOV.S load word F358 retired) and `system_state_probe` at the SR.FD row (`fadd-sr-fd1: stop=0 retired=1`). The named-form and non-row sweeps were already green (the decode table refuses them). Commit 99751f5.
- Core: six lines (a private FD constant and the guard with its comment) at the head of execute_fpu. After it, 9 of 9 targeted suites pass.
- Sweeps: named FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS words (eight fields each, plus odd-field FCNVSD and FCNVDS words); the 1,534 non-row F words in both profiles; PR=1 and SZ=1 with PR=1 over five register choices of each of the 20 rows, all 4,096 F words and the named words in both profiles; FD=1 over the same row words, with restored execution after FD is cleared; the diagnostic profile over 4,096 F words and the seven transfer words. Expectations come from a mask and match table pinned to float_pins.json (checked by the pins test).
- Probe: five float rows (LDS PR=1, LDS.L DN clear, FIPR, FD=1 float word, PR=1 transfer) run through the whole-struct and scene, VRAM and sound memcmp twice.
- Controls: source group (13 tokens, each in code and in a comment, 26 controls), api group (revision and one-byte header change rejected), suite-table control. `PASS: float_pins rows=20 anchors=45 words=6 source=5 api=2 controls=35`.
- Lines: `LINE CHECK refusals: WITHIN total=2569 limit=2650`.
- Regression: `REGRESSION CHECK refusals: PASSED` (check.sh 54 of 54, three mutation lanes green, float lane `admitted=1121 ... controls=5/5 rejected`, integer judge hash equals the baseline, public scan passes, include/ and toolchain pin unchanged).

## Deviations from Plan

**1. [Rule 3 - Blocking] FD probe row uses LDC to set SR.FD.** The table cannot set PR through a program, so the PR=1 probe row sets the private FPSCR field through a separate table and parallel array rather than a new field on every existing row (a new field tripped the missing-initializer error). Behaviour unchanged. Commit 99751f5.

**2. Comment wording.** The guard comment avoids the words the new source control forbids (it first read "float" and "double"); reworded before commit.

Otherwise the plan executed as written. The plan commit ledger (protocol 0c) was not created; the base is the commit before the first plan commit (cab78c5).

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

Commits 99751f5, 0c86945 and 63327a2 exist; the files above exist; POLICY RECORDED, LINE CHECK refusals and REGRESSION CHECK refusals lines are present once each.
