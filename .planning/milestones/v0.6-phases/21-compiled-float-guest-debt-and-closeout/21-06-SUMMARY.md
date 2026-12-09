---
phase: 21-compiled-float-guest-debt-and-closeout
plan: "06"
subsystem: verification
tags: [check, inventory, cost-table, order, float-guest-evidence]
status: complete

requires:
  - phase: 21-compiled-float-guest-debt-and-closeout
    provides: frozen Core 2c2a565dfcadc4509a750e5ecc3717c85d676c97; float guest contract and controls (plans 21-01 to 21-05)
provides:
  - required inventory 64 suites (47 portable, 17 local-toolchain) with the Linux portable and throughput suites ledgered
  - full tier runs portable suites first by two CTest invocations, with the order recorded and validated
  - check report cost table (per tier counts and JUnit sums, five slowest, optional supplied delivery wait)
  - float_guest evidence block required in the full tier and refused in the portable tier
  - final line record LINE CHECK p21-final
affects: [21-07]

plan_head_before: d6216396618e52b4a1bc3ea1ecdfa59e4640289a
plan_head_after: 08a95ca66092725e867ad0d5c5c07e1383dca338
actuals:
  tokens: 15700
  tasks: 3
  commits: 3

key-files:
  created:
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-ORDER-PROBE.md
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-LINE-RECORD.md
  modified:
    - CMakeLists.txt
    - docs/verification.md
    - tests/required-suites.json
    - tests/required-controls.json
    - tests/test_scene_qualification.py
    - tests/test_throughput.py
    - tests/test_harness.py
    - tests/test_tier_contract.py
    - tools/check.py
    - tools/verification.py
    - tools/linux_portable.py

key-decisions:
  - "ORDER MECHANISM: two-invocations. The probe showed the JUnit report keeps registration order whatever ctest executed, COST only changes execution, and persisted cost data is a second input, so only separate invocations make the order checkable."
  - "The cost table lists every suite's JUnit seconds per tier so a validator can refuse an omitted or misfiled suite; the delivery wait key exists only when DREAMBLAST_DELIVERY_WAIT_SECONDS holds a valid measurement."
  - "validate_tier_evidence now requires suite_order and costs, so a report without them is refused."

requirements-completed: [QUAL-13, QUAL-14, QUAL-15]
duration: about 1 hour 40 minutes
completed: 2026-12-05
---

# Phase 21 Plan 06: Inventory 64/47/17, cheap-first order, cost table and float guest block Summary

The canonical check now registers and ledgers the Linux portable and throughput suites (64/47/17), runs the portable suites before the local-toolchain suites by two CTest invocations decided by a probe, reports measured costs, and requires a 24-observation float guest block in the full tier. The full Release check passed on this tree.

## Verdict lines

- Inventory: `64 suites: 47 portable and 17 local-toolchain` (policy arrays 64/47/17; was 62/45/17).
- `ORDER MECHANISM: two-invocations`
- `LINE CHECK p21-final: WITHIN total=2767 limit=3150` (validated live; Core commit unchanged at 2c2a565dfcadc4509a750e5ecc3717c85d676c97, API revision 6).
- Full Release check: `PASS: fresh executed evidence validated; timings in build-local evidence/check.json` (outcome passed, tier full, 64 executed, 24 float observations, cost table with both tiers).
- Cost lines of that run (arm64 macOS host, AppleClang 21, Release, warm build):
  - `COST tier=portable suites=47 seconds=62.634`
  - `COST tier=local_toolchain suites=17 seconds=9.713`
  - slowest: `measurement_contract` 9.355, `float_mutation_lane` 6.666, `installed_consumer` 5.805, `serial_mutation_lane` 4.971, `host_driver_contract` 3.869
  - stages: tests-portable 62.66 s, tests-local 9.73 s, evidence 0.26 s, configure 0.35 s, build 2.52 s
  - No delivery wait was measured; the key is absent.
- Earlier portable-tier run (47 suites): 68.139 s summed; ctest reported 100% passed.

## Tasks

1. Tracer (24bad4d): both suites registered in CMake (timeout 60), the policy arrays, the scene qualification sets and the documentation sentence; throughput prints `PASS: throughput_contract tests=31`; 35 ledger entries (32 Linux controls plus its final `PASS linux portable controls: 32` line, the throughput line, the tier contract line) and one pin element (477 entries). Both suites also pass with `env -i PATH=/usr/bin:/bin`. Portable check: 47 executed, passed.
2. Order, costs, mapping text (c625ebf): probe record, two-invocation full tier with merged JUnit, `suite_order`, `costs`, validators and 12 new tier contract controls (tier contract line moved to 24/24), tier mapping sentence and a "Check costs" paragraph with measured numbers.
3. Float block and final record (08a95ca): `float_guest` in the evidence keys; check.py admits before and after, requires the exact 24 cases, contract exit codes and reason words from the guest tool's own constants, journey identity, hash equality, copies `float-controls.json` into evidence; nine harness controls and one tier contract control (25/25); the line record; full Release check.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] Linux portable suite failed under CTest**
- **Found during:** Task 1 portable check (first run)
- **Issue:** `_git_bundle` ran `git rev-parse --git-path objects` in the process directory and joined a relative result to the repository root. CTest runs suites from the build directory, so it resolved `/Users/.../projects/.git` and the suite failed (it passed standalone from the root, which is why it had never been seen as broken).
- **Fix:** run the command with `git -C <repository root>`. Verified from the build directory and from an unrelated directory.
- **Files modified:** tools/linux_portable.py
- **Commit:** 24bad4d

**2. [Plan text vs repo] Mechanism criterion and counts**
- The plan's cost-property criterion (JUnit order follows execution) failed by measurement, so the two-invocation route was taken, as the plan provides. The Linux suite prints 32 control lines, not the plan's 31 (the plan said to copy the printed number); throughput runs 31 tests. The tier contract line had no ledger entry before; it was added in Task 1 and updated in Tasks 2 and 3 (three pin elements for the tier line and Linux/throughput entries in total).
- The tier contract ended with 25 counted controls (12 before), not the plan's minimum 21.

**Total deviations:** 1 auto-fixed bug, 2 plan-text adjustments. **Impact:** none on scope; the bug fix is tooling only and the Core is untouched.

## Deferred / Not done

- The Linux image-build path controls are the existing 32 printed lines (ledgered); no new control was added for the working-directory bug, which the portable check itself now exercises because the suite runs from the build directory.
- Sanitizer run was not part of this plan and was not run.

## Known Stubs

None.

## Threat Flags

None. No new network, authentication or file access surface; the delivery wait value is read from one environment variable and validated.

## Requirements

QUAL-13, QUAL-14 and QUAL-15 are declared by this plan and by plan 21-07, which closes the phase requirements. They are not marked complete here beyond what the shared-ID gate allows.

## Self-Check: PASSED

- Files exist: 21-ORDER-PROBE.md, 21-LINE-RECORD.md, this summary.
- Commits 24bad4d, c625ebf, 08a95ca are ancestors of HEAD.
- `git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include tools/sh4-toolchain.json tools/gcc_torture.py` exits 0.
