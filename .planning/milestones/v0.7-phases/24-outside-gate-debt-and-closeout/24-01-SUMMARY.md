---
phase: 24-outside-gate-debt-and-closeout
plan: "01"
subsystem: testing
tags: [core-bound, linux-portable, debt-disposition]
requires:
  - phase: 23-holly-breadth-scan-out-and-compiled-video-guest
    provides: Core at 2,956 lines, p23 stage table
provides:
  - Core line limit copies tied to the owned limit with a failing control
  - p24-gate (3060), p24-freeze and p24-final (3150) stages with edge controls
  - LINUX RUN 1 record (UNAVAILABLE, container_timeout)
  - one-row-per-finding carried-debt disposition (14 rows)
affects: [24-03, 24-05, 24-08]
status: complete
requirements-completed: [QUAL-19, QUAL-17]
actuals:
  tokens: 4000
  tasks: 3
  commits: 3
plan_head_before: 7f45cac3d3e86507a704531e4655395340afbee6
plan_head_after: 7dc7a2ed00b45f65112dbc84e6d4ec0f67a9a2ef
key-files:
  created:
    - .planning/phases/24-outside-gate-debt-and-closeout/24-LINUX-RUN.md
    - .planning/phases/24-outside-gate-debt-and-closeout/24-DISPOSITION.md
  modified:
    - tests/test_core_bound.py
key-decisions:
  - "Linux run 1 is recorded UNAVAILABLE (container_timeout), not retried and not widened; the proof run stays with plan 24-08"
duration: about 1h 15m of which about 20 min was the quietness wait
completed: 2026-12-05
---

# Phase 24 Plan 01: Outside-gate debt triage, Linux run 1 and limit tie Summary

`check_limit_copies` ties the two Core line limit literals in `tests/test_core_bound.py` to `CORE_LIMIT` in `tools/linux_portable.py` on every run, three p24 stages are in the table, 14 carried findings have one disposition each, and the Linux portable run at the phase-entry reference timed out in the container build stage (UNAVAILABLE, no suite ran).

## Tasks and commits

| Task | Result | Commit |
|---|---|---|
| 1 Linux run 1 (tracer) | `LINUX RUN 1: UNAVAILABLE (reason code container_timeout; next actor: orchestrator)`; record validated by `check-record` | c2be3c9 |
| 2 Limit copies and p24 stages | `python3 -I tests/test_core_bound.py` prints `PASS: core_bound lines=2956 stop=3500 warn=3150`; second half of the task verify passes | ea6c5f6 |
| 3 Disposition record | 14 rows (1 fixed, 9 accepted, 4 deferred), task verify and `git diff --quiet 0eae4d0 -- src include` pass | 7dc7a2e |

The tracer was taken first as the plan orders it; the commit of Task 2 landed before the Task 1 record commit because the quietness wait (20 minutes) was used to write and test Task 2. The run reference was fixed before that commit (`7f45cac`), so the order does not touch the run.

## Linux run 1 (measured, observed, inferred)

- Measured: configure 8.403 s, build stage stopped at its 180 s bound, no test stage, no JUnit; elapsed 228.086 s; host load 34.13 before and 47.78 after (one-minute); the 1,200 s quietness wait never saw a one-minute load at or below 6.0 (lowest 7.20), so the run proceeded and the numbers are recorded.
- Observed: the record's reason text names a 600 s bound for the build-stage timeout; 600 s is the tests-stage bound. This is a wording defect of `tools/linux_portable.py`, deferred (tool not editable in this plan).
- Inferred, not reproduced: host load (not the Phase 23 sources) caused the build timeout; Phase 21 measured a 23 s build on a quiet host.
- Not a Core defect, no suite defect surfaced; no pass evidence either. The lane remains unproven at this tree until plan 24-08.
- One process matched the project pgrep pattern: another project's `ctest`; it was not touched and is not part of this project.

## Deviations from Plan

**1. [Plan statement against the repo] Quietness precondition not met.** The plan's wait bound ran out with load never at or below 6.0; per the plan the run proceeded and the numbers are recorded. This is the most likely cause of the timeout, and is why Run 1 is UNAVAILABLE rather than a defect finding.

**2. [Plan statement against the repo] No mutation-lane timings.** The plan asks for holly/timer/paced/serial/float mutation lane seconds from the container JUnit report; no report exists, so they are recorded as not measured.

**3. [Tool observation, not fixed] Reason text wording.** Recorded as a deferred item in the disposition prose, not as a LINUX1 row (no suite failed, and the plan's row count rule requires zero LINUX1 rows for an unavailable run).

Otherwise the plan executed as written: no Core edit, no limit changed, no pull or rebuild, no network, no retry, no timeout widened.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

- 24-LINUX-RUN.md, 24-DISPOSITION.md and tests/test_core_bound.py exist; commits c2be3c9, ea6c5f6 and 7dc7a2e are ancestors of HEAD.
- Task 1, 2 and 3 verify commands exit 0; `git diff --quiet 0eae4d0 -- src include` exits 0.
