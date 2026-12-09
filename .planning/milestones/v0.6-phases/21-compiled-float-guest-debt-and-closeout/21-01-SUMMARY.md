---
phase: 21-compiled-float-guest-debt-and-closeout
plan: "01"
subsystem: testing
tags: [linux-portable, verification-tooling, debt-triage, gate]
status: complete

requires:
  - phase: 20-float-breadth-and-judge
    provides: frozen Core (src and include unchanged since 2c2a565), 62-suite check, closure record
provides:
  - Linux portable route fixed (scratch-local note, coded refusals, no-rebuild rule, nonzero exit statuses, shared JUnit validation)
  - one recorded Linux run at a committed reference and a gate verdict (PASSED-AFTER-FIX)
  - keyed disposition of 16 earlier findings and 3 Phase 20 carry-ins
  - Phase 20 validation and security records, two reworded SUMMARY files
affects: [21-02, 21-06, 21-07]

plan_head_before: b0363267029dafb4de07586a3584c4b70579d0fe
plan_head_after: 886e461b7385ee448f53646131d7ba43aeb25cb2
actuals:
  tokens: 24000
  tasks: 3
  commits: 5

tech-stack:
  added: []
  patterns: [one print helper that counts controls, fake process runner recording argv for route controls, uncounted gating controls where a ledger line is pinned]

key-files:
  created:
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-DISPOSITION.md
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-LINUX-RUN.md
    - .planning/phases/20-float-breadth-and-judge/20-VALIDATION.md
    - .planning/phases/20-float-breadth-and-judge/20-SECURITY.md
  modified:
    - tools/linux_portable.py
    - tests/test_linux_portable.py
    - tools/throughput.py
    - tests/test_throughput.py
    - tools/check_paced_host.py
    - tests/test_paced_host.py
    - tools/verification.py
    - tests/test_float_mutation_lane.py
    - README.md
    - docs/verification.md

key-decisions:
  - "The shared JUnit validator is applied strictly only to a passing Linux record; a failed record keeps counter-only parsing so a genuine failure can still be recorded and checked."
  - "The paced latest-pointer gate is uncounted so the pinned ledger line for the paced driver suite stays unchanged (no ledger edit in this plan)."
  - "The Linux failure is a test-table defect (GCC-only warning in three mutant replacement texts), fixed with a control; verdict PASSED-AFTER-FIX, proof deferred to plan 21-07."

requirements-completed: []
---

# Phase 21 Plan 01: Linux gate and debt triage Summary

The Linux route was repaired and run once at a committed reference: it executed all 45 portable suites, 44 passed and the float mutation lane failed on a GCC-only warning in the text of three mutant replacements (a test defect, fixed with a control; the Core was not at fault), and 19 findings now carry one recorded disposition each. QUAL-15 stays open: the final-reference run in plan 21-07 closes it.

Duration: about 1 h 30 min (approximate; start time was not captured before the first command). Run start 2026-12-05T13:27:07Z.

## Verdict lines

```
LINUX RUN 1: EXECUTED FAILED
GATE VERDICT: PASSED-AFTER-FIX
```

Outcome and verdict form an allowed pair of the plan's table: the only failing suite is classified as a test defect with a control that fails when the fix is reverted. Plan 21-02 proceeds. The run record is in 21-LINUX-RUN.md (elapsed 180.931 s; 45 suites: 44 passed, 1 failed, 0 skipped; check-record validation printed and recorded on its `CHECK-RECORD:` line).

## Accomplishments

1. Task 1 (commit dc91c22): preflight note moved into the task scratch (no tracked path touched); reason codes ride on `Refusal`; recorded image gone becomes an unavailable record under `--no-rebuild` with no pull or build argv; `run` exits nonzero for unavailable and failed executed records; the preflight handler no longer hides programming errors. 15 new counted controls (27). The background run was launched at that commit.
2. Task 2 (commit 07df5a1): shared JUnit validation for a passing Linux record (duplicate, renamed and skipped refused; real shape accepted; 4 controls, 31 total); throughput comparison pins the baseline commit and build identity (2 tests); exclusive lock on the native latest pointer with a concurrent-writer gate; duplicate dict key removed with an AST control; `git()` refuses on failure; A/A record written atomically; ledger pins one per source line with the tuples proven unchanged (47 elements).
3. Gate fix (commit 0d2f063): three mutant replacement texts in the float mutation table were split across lines; a Linux-suite control rejects the one-line guarded-statement shape (32 controls).
4. Records (commits 71b9b6e, 886e461): the first-run history in the README and docs is kept and a current-status sentence added; disposition file (9 fixed, 3 accepted, 4 deferred, 3 planned in 21-02); Phase 20 validation and security records (manual, records-based, 58 of 58 threats closed from recorded closure results); two SUMMARY command tokens reworded so the references verifier returns valid for both.

## Control counts

| Suite | Before | After |
|---|---|---|
| tests/test_linux_portable.py (printed `PASS linux portable controls: N`, N equals the CONTROL lines) | 12 | 32 |
| tests/test_throughput.py (unittest tests) | 25 | 31 |
| tests/test_paced_host.py printed line | driver-controls=48/48 qualifier-controls=34/34 | unchanged (new gate is uncounted) |

Each fix was reverted once and the matching control failed: flock removal, baseline commit and identity checks, `git()` status check, atomic replace, pin line join, strict JUnit validation (two forms), no-rebuild branch, preflight handler, exit status function, scratch note path, and the mutant line shape.

## Suite results

| Suite | Result | Time |
|---|---|---|
| tests/test_linux_portable.py | PASS 32 controls | a few seconds |
| tests/test_throughput.py | Ran 31 tests OK | 0.9 s |
| tests/test_paced_host.py | PASS driver-controls=48/48 qualifier-controls=34/34 | 2 s |
| tests/test_tier_contract.py | PASS portable=45 local_toolchain=17 controls=12/12 | under 5 s |
| tests/test_evidence_contract.py --group public | GROUP public pass controls=3 | under 1 s |
| tests/test_evidence_contract.py --group ledger | GROUP ledger pass controls=16 | under 1 s |
| tests/test_float_breadth_pins.py | PASS rows=8 words=16 literals=195 sweep=3802 anchors=21 source=5 controls=28 | under 1 s |
| float_mutation_lane (local, clang) | passed | 3.4 s |
| Linux portable run (45 suites, GCC 13.3, x86-64 translated) | 44 passed, 1 failed (float_mutation_lane) | 180.9 s |
| scripts/check.sh full (background, at the final tree) | 62 of 62 passed, exit 0 | 52 s |
| GCC diagnostic container (offline, one-off, unmutated Core plus 21 mutated copies, syntax-only) | all clean; old text reproduced the warning | well under 1 min |

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] Shared JUnit validator must not refuse a failed record**
- **Found during:** Task 2
- **Issue:** Applying the shared validator unconditionally would refuse any executed record with a failing suite, so a genuine failure could not pass `check-record` (and the plan requires a `CHECK-RECORD:` line for an executed failure).
- **Fix:** strict validation for a passing record; a failed record keeps counter-only parsing. Controls cover the strict path.
- **Files modified:** tools/linux_portable.py, tests/test_linux_portable.py
- **Commit:** 07df5a1

**2. [Rule 1 - Bug] Existing Linux test fixtures did not use the real JUnit shape**
- **Found during:** Task 2
- **Issue:** the fixtures used a `testsuites` root without time or status, which the shared validator rejects; the existing skipped-test control then reported a different message.
- **Fix:** fixtures use the shape ctest writes; the existing skipped-test control expects the shared validator's message.
- **Commit:** 07df5a1

**3. [Rule 3 - Blocking] Paced latest-pointer controls left uncounted**
- **Found during:** Task 2
- **Issue:** counting them would change the printed paced driver line, which is pinned in the controls ledger; the plan lists no ledger file for this plan.
- **Fix:** the gate fails the suite through the problems list but is not counted; the printed line is unchanged.
- **Commit:** 07df5a1

**4. [Rule 1 - Bug, test defect found by the gate] GCC-only warning in three mutant replacements**
- **Found during:** Task 3 (Linux run result); a second and third instance of the same shape were found by the new control.
- **Fix:** replacement texts split across lines; control added to the Linux suite.
- **Files modified:** tests/test_float_mutation_lane.py, tests/test_linux_portable.py
- **Commit:** 0d2f063

**5. [Plan variance] Preflight handler also catches `subprocess.TimeoutExpired`** beside `(Refusal, OSError)`, since a timed-out preflight command is environmental, not a programming error.

**6. [Plan variance] Phase 20 audit records written by hand.** The two audit skills spawn their own agents, which this executor cannot start; both files say `method: manual`, cite the recorded closure results and re-ran no suite.

**7. [Plan variance] One extra offline diagnostic container** (same local image, no network) compiled the Core mutants with GCC to classify and check the fix. It is not a second portable run; the final proof remains plan 21-07.

**Total deviations:** 4 auto-fixed, 3 plan variances. **Impact:** none on the Core; the pinned corpus tool, toolchain lock and public headers are untouched.

## Issues Encountered

- A shell `source` of a reference document in the middle of the run hung and was killed; no files were affected (the docs commit 71b9b6e had completed).
- Task 2 notes: native paced records are stale for this tree because `tools/check_paced_host.py` is a hashed input; plan 21-07 reruns the native lane.

## Known Stubs

None.

## Threat Flags

None. The new lock file is created inside the owned native scratch directory with `O_NOFOLLOW` and a regular-file check.

## Next Phase Readiness

Plan 21-02 may proceed (verdict PASSED-AFTER-FIX). Open for later plans: the Linux run on the final reference (21-07), the ledger and inventory registration of the Linux suite (21-06), the Phase 20 carry-ins P20-IN-01, P20-IN-04 and P20-IN-05 (21-02), and a rerun of the native paced lane (21-07).

## Self-Check: PASSED

Created files exist (21-DISPOSITION.md, 21-LINUX-RUN.md, 20-VALIDATION.md, 20-SECURITY.md); commits dc91c22, 07df5a1, 0d2f063, 71b9b6e and 886e461 are ancestors of HEAD; `git log -1 --format=%H -- src include` prints 2c2a565dfcadc4509a750e5ecc3717c85d676c97.
