---
phase: 19-float-state-and-tracer
plan: "10"
subsystem: cpu-core-float-transfers
tags: [fpul, fpscr, lds, sts, fsub, fmul, stale-bits, line-check]
requires: ["19-09"]
provides:
  - nine stage-transfers rows (174 rows, 32708 scene words, 56074 program words, 14865 diagnostic words)
  - LDS, LDS.L and STS, STS.L for FPUL and FPSCR with validation before Rm changes and store before Rn commits
  - db_fpu_mul beside db_fpu_add; FSUB as add with the second operand's sign flipped
  - literals for the transfers, FSUB, FMUL, the operand order and the stale cause and flag pattern
  - LINE CHECK transfers and REGRESSION CHECK transfers records
affects: [19-11, 19-12]
key-files:
  created: []
  modified:
    - src/db_cpu.c
    - src/db_fpu.c
    - src/db_internal.h
    - tests/test_fpu_state.c
    - tests/test_system_probe.c
    - tests/serial_capture.c
    - tests/test_system_state.c
    - tests/test_system_metadata.py
    - tests/fixtures/sh4/system.json
    - tests/fixtures/sh4/system_literals.json
    - .planning/phases/19-float-state-and-tracer/19-LINE-RECORD.md
    - .planning/phases/19-float-state-and-tracer/19-REGRESSION.md
key-decisions:
  - "FPSCR loads (register and memory form) share one mask-and-screen path; the memory form loads first, screens before Rm advances, then writes"
  - "FADD, FSUB and FMUL share one wrapper (NaN screening, operand flush, rounding mode); none touches cause or flag bits"
  - "FLUSH-RULE stays OPEN: no literal exercises the denormal edge where the two flush orders differ; the multiplier flushes after rounding, like the adder"
requirements-completed: []
duration: 40 min
completed: 2026-12-05
status: complete
commits: 4
plan_head_before: 90d3797901b35538f8eba5e2f9739d06c098a773
plan_head_after: c56d4ea7b1ab628ca2bf6a3a5785b1002ef219d7
actuals:
  tokens: 21000
  tasks: 3
  commits: 4
---

# Phase 19 Plan 10: Transfers, FSUB and FMUL Summary

LDS and STS of FPUL and FPSCR (register and memory forms), FSUB and FMUL now execute in both float profiles, matching expected values written before the code (the new cases were red on an unsupported stop first).

LINE CHECK transfers: WITHIN total=2563 limit=2630
REGRESSION CHECK transfers: PASSED

The judge plan 19-11 follows at once; this stage is complete only with TRANSFERS VERDICT: PASSED, which this plan does not claim. FPU-02 is not marked complete here (it closes with 19-11).

## Accomplishments

- Task 1 (da6aa0a): literals first in `tests/test_fpu_state.c`. Word helper against the nine hand-derived words; FPUL round trip of H'DEADBEEF unmasked, post-increment load and pre-decrement store order; FPSCR reads and stores, mask of H'FFC40001; 12 refused FPSCR values through LDS.L compared by whole-machine memcmp (Rm included); load and store faults of all four memory forms; the stale pattern (H'00050001 and H'0004007D survive FADD, FSUB, FMUL; overflow and invalid operations leave H'00040001); the FSUB operand-order proof (H'F011 gives FR0 = H'40000000, H'F101 writes FR1 = H'C0000000); 21 FSUB and 28 FMUL model-derived rows under both rounding modes (FMUL also with swapped operands); diagnostic profile refuses all nine new words. Red run recorded: failed on the unsupported stop at the first transfer, `src` unchanged.
- Task 2 (b490445): nine one-line rows, transfer arms, a combined add/sub/mul wrapper and `db_fpu_mul`. Pins moved to 174 rows, 32708 scene words, 56074 program words, 14865 diagnostic words. `float_pins --stage transfers` passes (20 rows); fpu_state, system_state_probe, serial_capture, the three mutation lanes, cpu_diagnostics, vector_contract and core_bound pass.
- Task 3 (757c397, c56d4ea): Core total 2563 against 2630 (delta +59: db_cpu.c +29, db_fpu.c +28, db_internal.h +2); regression sweep appended.

## Verification

- `scripts/check.sh` full tier: 54 of 54 passed on the third run (46 s), evidence fresh.
- Integer lane output hash equals build-vectors/integer-judge.sha256.
- `tests/test_evidence_contract.py --group public` passes; `include/` and `tools/sh4-toolchain.json` unchanged.
- No native or GUI run was needed; everything ran headless in the build tree.

## Open rule, owner-visible

FLUSH-RULE is OPEN (see the gate record). The multiplier and adder flush a result that is denormal after rounding, and no literal exercises the edge where flush-before-rounding would differ; `tests/test_fpu_state.c` says so in one comment. Phase 20 revisits it with the TestFloat reference. This plan did not decide it.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Stale neighbour list in the system state suite**
- **Found during:** Task 3 (first full check)
- **Issue:** `tests/test_system_state.c` listed LDS Rm,FPUL, STS FPUL,Rn, STS FPSCR,Rn, STS.L FPUL,@-Rn and STS.L FPSCR,@-Rn as words the Core must refuse; they are now rows by design.
- **Fix:** removed those five words from the list (LDS Rm,FPSCR stays: the zeroed register fails the FPSCR screen).
- **Commit:** 757c397

**2. [Rule 3 - Blocking] Retained system fixture records went stale**
- **Found during:** Task 3 (second full check, system_provenance)
- **Issue:** the fixture holds the list's word count and digest, the five neighbour literals, the literals file digest and a reviewed policy pin.
- **Fix:** removed the five neighbour literals, recomputed the count and digests with that suite's own digest functions and moved the reviewed pin. No Core text was changed to fit a record.
- **Files:** `tests/fixtures/sh4/system.json`, `tests/fixtures/sh4/system_literals.json`, `tests/test_system_metadata.py`
- **Commit:** 757c397

**3. [Scope note] Projection**
- The line projection for this stage was 20 remaining lines for the rest of the phase, not for the stage; the stage delta was +59 and fits (headroom 67). The first LINE-RECORD wording was corrected before commit.

## Known Stubs

None.

## Threat Flags

None. The new load and store arms follow the planned mitigations (validate then increment then write; store then decrement; stale-bit and operand-order literals).

## Self-Check: PASSED

Commits da6aa0a, b490445, 757c397 and c56d4ea exist; `LINE CHECK transfers: WITHIN` and `REGRESSION CHECK transfers: PASSED` each appear once in their records.
