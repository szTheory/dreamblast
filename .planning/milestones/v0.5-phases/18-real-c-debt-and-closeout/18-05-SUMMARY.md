---
phase: 18-real-c-debt-and-closeout
plan: 05
subsystem: documentation
tags: [qualification, gcc, portability, evidence]

# Dependency graph
requires:
  - phase: 18-real-c-debt-and-closeout
    provides: GCC outcomes, translated Ubuntu failure, vector counts and A/B contract
provides:
  - Reconciled public guest/compiler/portability/throughput claims
  - Reviewed field-wise serial snapshot comparison correction
  - Pre-freeze candidate hashes, finding triage and pending evidence plan
affects: [18-06, 18-07, QUAL-05, QUAL-06, QUAL-08, QUAL-09, QUAL-12]

# Actuals
actuals:
  tokens: 9558
  tasks: 2
  commits: 6

# Tech tracking
tech-stack:
  added: []
  patterns: [field-wise public struct assertions, frozen public wording hashes]

key-files:
  created: [.planning/phases/18-real-c-debt-and-closeout/18-FREEZE-INPUTS.md, .planning/phases/18-real-c-debt-and-closeout/18-PREFREEZE-REVIEW.md]
  modified: [README.md, docs/compiled-guest.md, docs/verification.md, tests/serial_capture.c]

key-decisions:
  - "Compare all five db_serial_snapshot fields; never compare unspecified padding bytes."
  - "Keep the failed translated Ubuntu result distinct from unavailable; rerun the reviewed candidate in Plan 18-06."
  - "Choose serial portable, Release and sanitizer checks because no repeated parallel experiment qualifies both portable configurations."
  - "Keep the one-pair throughput record as trial evidence; the closing A/B record remains a Plan 18-06 output."

requirements-completed: []

# Metrics
duration: not fully measured
completed: 2026-12-04
status: complete
---

# Phase 18 Plan 05: Public evidence and freeze handoff

**Public claims now match the admitted guests and measured evidence, and the reviewed candidate is ready for exact-artifact checks.**

## Accomplishments

- Reconciled the three original guest image sizes, the separate 484-byte native
  resource, the program-profile serial example, the current 151-file vector
  results and the two optimization levels in the GCC C-torture lane.
- Documented the first translated Ubuntu result as a failure with 34 of 36
  portable suites passing. The two failures shared a bytewise comparison of
  `db_serial_snapshot`; the test now compares its five defined fields.
- Kept the older 216-byte and 484-byte native lanes and own-window key delivery
  unqualified on the final artifact. The required background paced-native
  observation remains separate and makes no physical display, audio or timing
  claim.
- Preserved the closing throughput contract: three separate workloads, ten
  alternating pairs minimum, 500 million retired instructions per sample and a
  5% measurement band with no pass threshold. The final data destination is
  `docs/measurement.json`.
- Triaged the two GCC guest-fault cases, budget outcomes and non-qualifying
  throughput smoke. None justifies a Core change; the specific dispositions and
  costs are in [freeze inputs](18-FREEZE-INPUTS.md).
- Recorded independent Standards and Spec review in
  [pre-freeze review](18-PREFREEZE-REVIEW.md). Review accepted the test
  correction and found no source/security concern. A minor duplicate field
  comparison was removed by reusing the existing matcher.

## Verification

- Fresh Release build plus `serial_capture` and `serial_mutation_lane`: 2/2
  passed in 4.03 seconds.
- `python3 -I tests/test_evidence_contract.py --group public`: passed all three
  public-text controls across the public file set.
- `git diff --check`: passed.
- Core remains unchanged at 2,294 lines against the 2,517-line limit.

## Remaining work

The focused native tests do not replace the translated Ubuntu rerun. Plan 18-06
must freeze the reviewed commit, rerun the portable tier in a clean detached
clone, execute serial full Release and sanitizer checks, and bind the final
vector, outside-program, GCC, Linux and paired-throughput records to that
commit. The background paced-native run remains for Plan 18-07.

No user action is needed before continuing.

---
*Phase: 18-real-c-debt-and-closeout*
*Plan: 05*
