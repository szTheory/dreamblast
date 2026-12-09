---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
plan: "05"
subsystem: verification
status: complete
tags: [holly, determinism, tmu-order, split-stability, reset, same-source-probe]
requires:
  - phase: 23-04
    provides: mutation lane skeleton, crosscheck group, p23-stops record
provides:
  - determinism group in the Holly state suite (coincidence at three level relations, split, reset, interleave)
  - holly_state_probe, a portable same-source probe (atomic, hidden, reset, static groups)
  - tmu-first-fire-dropped and reset-keeps-holly moved from pending-core to existing-code and killed by their cases
  - reset-clears-holly-state recorded as a declared simplification with a planted removal control
affects: [23-06]
actuals:
  tokens: 95000
  tasks: 3
  commits: 4
plan_head_before: 2dfb9f858be4e22ae3a6cc5d14d335c9800058ae
plan_head_after: c8edfb51ed5cc1cef81e9487e80758d959a42ae0
key-files:
  created:
    - tests/test_holly_probe.c
  modified:
    - tests/test_holly_state.c
    - tests/test_holly_metadata.py
    - tests/fixtures/sh4/holly.json
    - tests/fixtures/sh4/holly_asymmetry.json
    - tests/fixtures/sh4/holly_mutants.json
    - tests/required-suites.json
    - tests/required-controls.json
    - tests/test_scene_qualification.py
    - tools/verification.py
    - CMakeLists.txt
    - docs/verification.md
    - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-LINE-CHECKS.md
key-decisions:
  - "E is found by bisecting run budgets on fresh instances until the first log word is written (monotone), less the five handler instructions up to that store; it is never computed from the clock relation."
  - "The TSTR store is padded with ten nops (instruction 43) so that E minus the timer anchor is a multiple of 16; the padding moves the TSTR store, not E."
  - "The reset check reads four registers (ISTNRM, STATUS, SPG_LOAD, SPG_VBLANK_INT) once before the status guest writes anything; interrupt masks are checked by the probe (hidden fields), not by a guest read."
  - "The probe covers the 38 video-profile refusal rows of the stop table; the six scene, program and diagnostic profile rows stay with the profiles group of the state suite."
requirements-completed: []
metrics:
  core_lines: 2945
---

# Phase 23 Plan 05: Determinism group and Holly state probe Summary

The order of TMU0 and the SPG at a shared boundary is now tested from observed entry instants at all three level relations, results do not depend on budget slicing, reset or a second instance, and a portable same-source probe covers refusals, hidden state, reset values and file-scope state. No file under src/ or include/ changed after the recorded base (`git diff --quiet 2dfb9f8 -- src include` exits 0; core_bound reports 2,945 lines).

## Tasks and commits

| Task | Commit | Subject |
| ---- | ------ | ------- |
| base | 4b91999 | docs(23-05): record the Core base for the determinism plan |
| 1 | fd26940 | test(23-05): TMU-before-SPG coincidence from observed entry instants |
| 2 | 585dac4 | test(23-05): split, reset and interleave cases with the reset rule as data |
| 3 | c8edfb5 | test(23-05): same-source Holly probe registered as a portable suite |

## Measured results

- Observed entry E on instance A (Holly alone) is 1,652,475 retired; the saved SPC is 0x8C01005A. Instance C (TMU0 alone, IML6 0) with TCNT0 = 103,276 (anchor 43, 16 retired per count, (E - 43) / 16 - 1) enters at the same E with the same SPC. Instance B enters at E in all three cases: holly-higher (IPRA level 4) 0x320 then 0x400, tmu-higher (level 8) 0x400 then 0x320, equal (level 6) 0x320 then 0x400. After both handlers ISTNRM bit 3 and TCR0.UNF read clear, and the first entry's read-back shows the other source still pending.
- Controls: TCNT0 one count early enters at E - 16 and one late at E + 16, both refused as not coincident. In a scratch copy the dropped first timer fire fails coincide-tmu-higher and nothing else (holly-higher and equal ran before it in a reordered copy and passed); the fire-order swap passes the whole group.
- Determinism group: 2,084 checks, 1.0 s Release. Splits at event - 1, event, event + 1 (ISTNRM reads 0x10, 0x18, 0x18; STATUS reads 259, 260, 260) and at the delivery boundary equal the unsplit runs. Reset after the in event leaves all four registers at power-on and the re-run equals a fresh instance. Two interleaved instances with budget lists {1, 1000, 7, 1000000, 13, 999} and {999999, 2, 31, 1000000, 5, 17} equal their solo runs and the cross control differs. Every budget is at most 1,000,000.
- Lane: 27 of 28 existing-code mutants killed by their pinned group and case; tmu-first-fire-dropped by determinism/coincide-tmu-higher, reset-keeps-holly by determinism/reset-mid-frame (about 1.8 s each). The 28th, vblank-bits-swapped, is not judged killed because of a pre-existing first-line problem (see Deferred issues). Retained count is 31.
- Probe: atomic 268 checks (38 refusal rows, SPG stopped and running, TMU0 idle and in flight, twice each), hidden 52 splits within three of each status change, entry and return, reset and static pass; planted mutable static refused; a scratch Core with an added file-scope variable and one with a pre-validation write each fail the probe. 0.5 s Release, 5.4 s sanitizer. Full state suite under the sanitizers 33.0 s (timeout 60).
- Crosscheck: `PASS: holly_encoding_crosscheck guests=27 words=1088 controls=3/3 rejected` against build-phase9. Inventory 68 suites, 50 portable, 18 local-toolchain. Ledger 554 entries, one pin element appended after each ledger change.
- Full portable ctest (Release, build-p23): 49 of 50 pass; timer_mutation_lane fails (pre-existing, below).

## Deviations from Plan

**1. [Plan wording] The probe's atomic group covers the 38 video-profile refusal rows.** The six scene, program and diagnostic profile refusal rows keep their coverage in the profiles group; the probe's step guest is built for the video profile image layout. The running-SPG variant applies to rows whose refusal is the first access.

**2. [Plan wording] Interrupt masks are not read back by a guest in the reset case.** A guest that sets a mask also rewrites it after a reset, so the reset-mid-frame case reads ISTNRM, STATUS, SPG_LOAD and SPG_VBLANK_INT before the guest writes them; the probe's reset group checks the mask and every other hidden field.

**3. [Rule 3] Registration touched more files than the plan lists.** tests/test_scene_qualification.py carries the expected inventory sets and the 49 portable count; both were moved to the new inventory. holly_mutants.json changed for the two flipped rows.

**4. [Rule 2] Two extra guard controls.** planted-simplification-removed (provenance) and planted-probe-row-disagreement (probe rows against the stop table) keep the new data from drifting; both are in the ledger.

## Plan verify annotations

- Task 1 determinism verify `[HEAD=error:1]`: before the group existed the suite exits 2 (unknown group), not 1.
- Task 1 and Task 3 BASE check `[HEAD=error:1]` matched (exit 1 while the BASE line was absent); exit 0 after it was recorded and at the end.
- Task 3 ctest verify `[HEAD=0]` observed 0 before the probe existed; it passes now with the probe registered.
- The guard-mutation clauses were not run as separate planted runs; the lane results above show the mutants for this plan are killed.

## Deferred issues

- timer_mutation_lane fails at its first step: the explicit system-memory refusal text in db_read_memory no longer matches (`DB_MEMORY_SYSTEM || DB_MEMORY_HOLLY`, from commit 8be1265 in the Holly tracer work). Not caused by this plan; the timer metadata test needs its anchor updated.
- The full Holly mutation lane stops at vblank-bits-swapped: the bits group prints a diagnostic ("bits sweep: ...") before its FAIL line, and the lane judges the first stderr line. The lane or the suite needs to agree on which line is judged. Present since the bits group was written; the 23-04 slice did not include this mutant.

## Known Stubs

None.

## Threat Flags

None. T-23-11 mitigated by the static scan and the interleave case; T-23-12 mitigated by observed-entry coincidence with the early and late controls.

## Self-Check: PASSED

tests/test_holly_probe.c and this summary exist; commits 4b91999, fd26940, 585dac4, c8edfb5 are ancestors of HEAD; the Core is unchanged since the recorded base.
