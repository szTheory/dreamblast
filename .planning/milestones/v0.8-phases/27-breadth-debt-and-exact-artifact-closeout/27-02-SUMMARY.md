---
phase: 27-breadth-debt-and-exact-artifact-closeout
plan: 02
subsystem: testing
tags: [budget, sanitizer, linux-portable, loader-suites, core-limit, evidence]

requires:
  - phase: 25-bounded-elf32-parser-and-flatten
    provides: four portable loader suites and the loader bound
  - phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
    provides: the 78 = 56 + 22 inventory and the local consumer suite
provides:
  - measured sanitizer tests-stage cost at the default 180 s bound
  - recorded loader-suite addition under the sanitizer
  - Linux portable record validated by check-record with 56-suite coverage
affects: [27-03, 27-04, 27-05]

actuals:
  tokens: 2023
  tasks: 2
  commits: 2
  plan_head_before: 6c558efa8d8ba269f4937963443e910c2bf8f8a6
  plan_head_after: 864a060a33ae6df0ab23b84ddd3b9db3df63e308

tech-stack:
  added: []
  patterns: [load-gated background measurement with recorded failed attempt, JUnit as the executed inventory when a failed check omits the executed list]

key-files:
  created:
    - .planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-BUDGET.md
  modified: []

key-decisions:
  - "Keep the 180 s sanitizer tests-stage bound: the passing attempt measured tests-portable 169.795 s of 180 s (10.205 s margin) and the four loader suites add 1.293 s, under the 2 s research target."
  - "Attempt 1 is recorded rather than hidden: it timed out at 180 s at a 5.67 one-minute load, and attempt 2 ran at 3.94 load, matching the v0.7 practice of measuring a passing attempt on a quiet host."
  - "The Linux record is executed and check-record validated; its single failure is the deferred translated holly_mutation_lane 60 s bound, not a coverage gap, and no TIMEOUT or CORE_LIMIT was changed."

patterns-established:
  - "Budget measurement: load-gated background runs, both attempts retained, and the decision line plus machine-readable SETTLED TESTS TIMEOUT in one planning record."

requirements-completed: [VER-07]

coverage:
  - id: D1
    description: "Sanitizer full check passes at the default 180 s tests-stage bound with the four loader suites and a measured addition under 2 s"
    requirement: VER-07
    verification:
      - kind: integration
        ref: "DREAMBLAST_BUILD_DIR=build-p27-san CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON"
        status: pass
    human_judgment: false
  - id: D2
    description: "The Linux portable tier executes the 56-suite portable inventory including the four loader suites and keeps CORE_LIMIT 3150"
    requirement: VER-07
    verification:
      - kind: integration
        ref: "python3 -I tools/linux_portable.py run --ref f386846 --scratch build-p18/plan27-linux-budget --record build-p18/plan27-linux-budget/final.json; python3 -I tools/linux_portable.py check-record --record ... --ref f386846"
        status: pass
    human_judgment: false

duration: 61min
completed: 2026-12-10
status: complete
---

# Phase 27 Plan 02: Sanitizer and Linux Budget Summary

**Measured the sanitizer tests stage at 169.795 s of the unchanged 180 s bound with a 1.293 s loader addition, and recorded a check-record-validated Linux run whose 56 suites include the four loader suites and whose only failure is the deferred translated Holly lane**

## Performance

- **Duration:** ~61 min
- **Started:** 2026-12-10T01:23:00Z
- **Completed:** 2026-12-10T02:24:17Z
- **Tasks:** 2
- **Files modified:** 1

## Accomplishments

- Ran the Clang sanitizer full check at the current tree with the default 180 s tests-stage bound (no `DREAMBLAST_TESTS_TIMEOUT_SECONDS`). Attempt 1 timed out at 180 s under a 5.67 one-minute load with 52 of 56 portable suites done; attempt 2, started at 3.94 load, passed.
- Measured `tests-portable` at 169.795 s of 180 s (10.205 s margin), `tests-local` at 113.899 s, and the whole check at 285.179 s. The four loader suites add 1.293257 s (`elf_loader_state` 0.081283, `elf_loader_provenance` 0.170531, `elf_loader_bound` 0.063287, `elf_mutation_lane` 0.978156), under the 2 s research target.
- Recorded `BUDGET: SANITIZER WITHIN 180` and `SETTLED TESTS TIMEOUT: 180`; no bound, constant or CMake `TIMEOUT` changed.
- Ran the Linux portable tier at `f386846` in the recorded local image with no pull, build or network. The record is `executed` and `check-record` validates it; the JUnit carries 56 testcases exactly equal to the portable array, including all four loader suites (`elf_mutation_lane` 9.427 s).
- The only Linux failure is `holly_mutation_lane` at its CTest `TIMEOUT 60` (60.0312 s) under amd64 translation, the already-deferred `LINUX2-holly_mutation_lane` platform difference; `CORE_LIMIT` stays 3150 (preflight Core 3047/3150), the 600 s tests bound and 1500 s outer bound were not reached.
- Preserved attempt-1 sanitizer evidence under `build-p27-san/attempt1-evidence/` and recorded both attempts and their load conditions.

## Task Commits

Each task was committed atomically:

1. **Task 1: Measure the sanitizer tests-stage cost at the default 180 s bound** - `f386846` (docs)
2. **Task 2: Run the Linux portable tier and record its loader-suite coverage and CORE_LIMIT** - `864a060` (docs)

**Plan metadata:** final metadata commit (SUMMARY, STATE.md, ROADMAP.md)

## Files Created/Modified

- `.planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-BUDGET.md` - sanitizer attempt 1 and attempt 2 records, stage seconds, loader addition, `BUDGET: SANITIZER WITHIN 180`, `SETTLED TESTS TIMEOUT: 180`, the Linux record, 56-suite coverage, `CORE_LIMIT` 3150 and evidence hashes.

## Decisions Made

- Kept the 180 s sanitizer bound on the measured pass; the failed first attempt is recorded with its load and suite sum rather than discarded, so the load sensitivity is visible.
- Used the JUnit report as the Linux executed inventory because `tools/check.py` writes the `executed` list only on a passing check; the 56 unique testcases equal the portable array and include the four loader suites.
- Did not retry the Linux run: the Holly lane exceeds its 60 s bound under translation at both v0.7 and this run, the item is already deferred, and no bound may be edited.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Plan verification defect] Task 2's automated verify cannot pass on an executed-failed record**
- **Found during:** Task 2 verification
- **Issue:** The plan's verify reads `final.check.json['executed']` and compares it to the portable array. `tools/check.py` writes that field only when the check passes, so a failed tests stage (the known translated Holly lane) has no `executed` key and the command raises `KeyError: 'executed'`. The plan's own must-have and acceptance criteria require an executed record validated by `check-record` with the 56-suite inventory; both hold via the JUnit report.
- **Fix:** No product change. The Linux section records the record status, the `check-record` output, the 56-name JUnit inventory and the four loader seconds, and states that the field is absent by driver design. The failed verify command and its error are recorded here rather than papered over.
- **Files modified:** `.planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-BUDGET.md`
- **Commit:** `864a060`

### Other execution notes

- The sanitizer first attempt failed at the bound under host load. This is not a bound failure of the tree: the plan's own failure path exists, and a second attempt at a stricter load threshold (3.94) passed. Both attempts and their load waits are in `27-BUDGET.md`.

## Issues Encountered

- The shared host stayed above the 6.0 one-minute-load threshold for the first 30-minute wait; the run proceeded at 5.67 and timed out. A second wait at a 4.0 threshold reached 3.94 after 54 samples and the run passed.
- The Linux container ran while a sibling project's test process was active on the shared host; no other check, build or container of this project ran beside it.

## User Setup Required

None - no external service configuration required.

## Known Stubs

None. The plan writes one planning record and changes no product file.

## Threat Flags

None. The plan adds no network endpoint, auth path, file access pattern or schema change; the Linux record is validated by `check-record` and no evidence was fabricated.

## Next Phase Readiness

- VER-07 budget evidence is recorded: the sanitizer bound is settled at 180 s and the Linux portable record is validated.
- Plan 27-05 can read `SETTLED TESTS TIMEOUT: 180` and run the FINAL REF qualification without an owner decision on the bound.

## Self-Check: PASSED

- `27-BUDGET.md` exists; commits `f386846` and `864a060` are ancestors of HEAD; the measured commit count is 2.

---
*Phase: 27-breadth-debt-and-exact-artifact-closeout*
*Completed: 2026-12-10*
