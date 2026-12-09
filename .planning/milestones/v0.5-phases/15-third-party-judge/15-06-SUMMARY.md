---
phase: 15-third-party-judge
plan: "06"
subsystem: cpu-core
tags: [decode-table, row-table, equivalence-sweep, throughput, ledger-pin]

requires:
  - phase: 15-05
    provides: derived Core source list, guests rebuilt once, ledger count 113
provides:
  - one static decode row table (48 rows) expanded per instance into a 64 KiB index and executed by one switch
  - four ledgered table check lines in system_state_probe and a fifth ledger pin element (count 117)
  - old-versus-new equivalence sweep (538 million cases, zero differences) with a widened-row negative control
  - throughput record of the table Core against the baseline (no measured loss)
affects: [15-07, 16, 17, 18]

actuals:
  tokens: 9000
  tasks: 3
  commits: 3

plan_head_before: ca04fb4ab43f2ce04e920c03bda60b13c114134e
plan_head_after: 94e869fffc9d6564c28b1fcc8da42ee3698ed839
commits: 3
status: complete

tech-stack:
  added: []
  patterns:
    - "Decode is data: rows of mask, match, profile bits, slot-illegal bit and operation; later phases append rows"
    - "A word with no row in the active profile is unsupported and never slot-illegal"
    - "Row disjointness is a test-level assertion, not a runtime assert, so a widened-mask mutant fails in its group"

key-files:
  created:
    - .planning/phases/15-third-party-judge/sweep/db_sweep.c
    - .planning/phases/15-third-party-judge/sweep/run-sweep.sh
    - .planning/phases/15-third-party-judge/15-SWEEP-RESULT.md
    - .planning/phases/15-third-party-judge/15-THROUGHPUT-AFTER-TABLE.json
  modified:
    - src/db_cpu.c
    - src/db_internal.h
    - src/dreamblast.c
    - tests/test_system_probe.c
    - tests/test_paced_metadata.py
    - tests/required-controls.json
    - tools/verification.py

key-decisions:
  - "Row limit is a _Static_assert (at most 255 rows); disjointness is checked in the system-state probe, with no runtime assert in db_create"
  - "Operations: system forms share one DB_OP_SYSTEM row operation and keep execute_system verbatim, so their arm statements and mutant anchors are untouched"
  - "No measured loss (median B/A ratios 0.50, 0.66 and 0.57 against a 1.05 trigger), so the plain-switch fallback does not apply"

requirements-completed: []

coverage:
  - id: D1
    description: "Decode through one row table with an index per instance; 14865 diagnostic and 30018 scene words decode, 48 rows, no overlap"
    requirement: "JUDGE-03"
    verification:
      - kind: integration
        ref: "build-p15/db-system-probe (four CONTROL table- lines)"
        status: pass
  - id: D2
    description: "Old Core and table Core agree over all words, both profiles and every seed; a widened row is detected"
    requirement: "JUDGE-03"
    verification:
      - kind: other
        ref: "sh .planning/phases/15-third-party-judge/sweep/run-sweep.sh"
        status: pass
---

# Phase 15 Plan 06: Row table dispatch Summary

**The chain of decode tests is now a 48-row static table, expanded into a per-instance 64 KiB index and run through one switch, and it is proven equivalent to the pre-split Core over 538 million cases with no measured loss in speed.**

## Accomplishments

- `src/db_cpu.c` holds `db_rows` (mask, match, profile bits, slot-illegal bit, operation) with a `_Static_assert` of at most 255 rows, `db_decode_init` (called once by `db_create`; initialize, load and reset never touch the index) and one switch in `db_run`. Order is unchanged: fetch check, due timer fire and accept, decode, slot-illegal, execute, commit. A word with no row stops as unsupported before any slot check; every refusal still returns before mutation. The separate slot predicate is gone; eleven rows carry the slot-illegal bit.
- Arm statements and local names stay verbatim. A stop inside an arm leaves the switch with `result.stop` set and a single check after the switch ends the run.
- The probe prints four fixed lines: rows disjoint, counts (48 rows, 14,865 diagnostic words, 30,018 scene words), index equals table for every word in both profiles, and a synthetic overlapping pair detected. All four are required ledger entries (suite `system_state_probe`, tiers portable and full) and the fifth pin element holds the new digest with count 117.
- The four row mutants are re-anchored on whole row lines and keep their ids and groups. All 35 mutant results and first failing lines equal the baseline in portable, Release and sanitizer runs.
- Sweep (`sweep/run-sweep.sh`): the pre-split Core (`0bb7d0f`) against the table Core, both profiles, all 65,536 words, with and without a delay slot, 120 seed addresses, four status combinations, three register-seed modes, special program counters (last RAM halfword, one past it and others), a timer-running variant and budget 0. 269,025,280 cases per profile; **0 differing lines**; the widened-row control (AND mask `0xfd00`) differs on 259 lines.
- Throughput (9 samples of 500,000,000 instructions): median B/A pair ratios 0.496 (diagnostic-branch), 0.657 (interactive-neutral) and 0.574 (system-forms), against a 1.05 trigger and a baseline A/A maximum of 1.076. **No loss**, no fallback, no source edit in Task 3. The table Core ran about 1.5 to 2 times faster than the baseline on these workloads; this is evidence for the loss trigger only.
- Both full checks pass (44 of 44), the dormant record reads `checks=111`, compiled guest counts are `neutral=1280 pressed=1280`, and the vector lane prints `PASS: integer_vectors files=48` with both harnesses. `core-commit=135786ec97cb403bc2abfa741753a28a93b195eb` is recorded in `15-SWEEP-RESULT.md`; `src/` and `include/` equal it.
- Source size: **1,519 lines** over `src/*.c`, `src/*.h` and `include/dreamblast/*.h` (was 1,406), below the 1,567 phase warning and the 2,517 limit.

## Task Commits

1. Task 1: row table, index, one switch, re-anchored row mutants, ledgered table checks - `135786e`
2. Task 2: sweep program, script and result - `d47a7a3`
3. Task 3: throughput record and core commit - `94e869f`; the full checks and result table were then appended to the sweep record in the closing docs commit

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Sweep compile against the pre-split header**
- **Found during:** Task 2
- **Issue:** the pre-split `db_internal.h` has no `DB_AICA_SOUND_BASE` or `DB_AICA_SOUND_SIZE`, so the shared sweep program did not compile on the old side.
- **Fix:** `db_sweep.c` defines the two constants (same values) behind an `#ifndef`.
- **Files modified:** `.planning/phases/15-third-party-judge/sweep/db_sweep.c`
- **Commit:** `d47a7a3`

**2. Known flakes, reruns identical, no change:** the first portable check (run while I was still editing inputs) and the second reported "verification inputs/artifacts changed during check" (Finder-rewritten `.DS_Store` under `tools/` and `tests/`); the identical rerun passed. The first full Release run failed only `host_driver_contract` (`test_bounded_child_output_and_deadline_fail_closed`, a deadline test) while machine load was above 10; the identical rerun passed 44 of 44.

Otherwise none; the plan was executed as written. No guest recipe edit, no guest rebuild, `include/` unchanged against v0.4.

## Issues Encountered

None remaining. The 1-minute load average rose to 25 during the throughput run (other work on the shared machine); the arms alternate within each sample and the ratios are far from the trigger.

## Known Stubs

None.

## Threat Flags

None. The 64 KiB index is indexed by a 16-bit word, row indexes are bounded by the static assert, and the sanitizer full check passed (T-15-18, T-15-19 mitigated; T-15-20 accepted).

## Self-Check: PASSED

- `135786e`, `d47a7a3` and `94e869f` are ancestors of HEAD; `src/db_cpu.c`, `sweep/db_sweep.c`, `sweep/run-sweep.sh`, `15-SWEEP-RESULT.md` and `15-THROUGHPUT-AFTER-TABLE.json` exist.
