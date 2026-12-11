---
phase: 29-claim-table-debt-and-exact-artifact-closeout
plan: "03"
subsystem: verification-evidence
tags: [final-ref, qualification, sanitizer-bound, native-scene, pvr-test-card, linux-record, local-tag]

# Dependency graph
requires:
  - phase: 29-claim-table-debt-and-exact-artifact-closeout
    plan: 01
    provides: the claim table, the audited public text and the 80 = 58 + 22 inventory
  - phase: 29-claim-table-debt-and-exact-artifact-closeout
    plan: 02
    provides: the disposition table, the six Info fixes, the re-pinned ledger and the review scope
provides:
  - FINAL REF 25e9f4a9632c214eb69eaba42e543ba1467edd5d with the four qualification runs recorded
  - the owner-authorized measured tests-stage bound of 240 s, with the measurement and headroom arithmetic
  - a refreshed Core/loader/host freeze record for the new FINAL REF
  - the closure verdict and the annotated local tag v0.9
affects: [milestone close, v0.9 lifecycle]

actuals:
  tokens: 12728
  tasks: 3
  commits: 2
  plan_head_before: 03cf3253723024409c7a965c8a86fd7c3ee40a0b
  plan_head_after: 25e9f4a9632c214eb69eaba42e543ba1467edd5d

tech-stack:
  added: []
  patterns:
    - a measured policy change carries its clean measurement, headroom arithmetic and chosen value in the record
    - every qualification run records the product-only identity pair and both freeze diffs before and after
    - a passed canonical package run binds its scene record to the same run id and canonical check
    - a Linux record is validated with check-record and never presented as a pass

key-files:
  created:
    - .planning/phases/29-claim-table-debt-and-exact-artifact-closeout/29-CLOSURE.md
    - .planning/phases/29-claim-table-debt-and-exact-artifact-closeout/29-03-SUMMARY.md
  modified:
    - .planning/phases/29-claim-table-debt-and-exact-artifact-closeout/29-FREEZE.md
    - .planning/phases/29-claim-table-debt-and-exact-artifact-closeout/29-QUAL-RECORD.md
    - tools/verification.py
    - tests/test_harness.py
    - tests/test_tier_contract.py
    - tests/test_linux_portable.py
    - docs/verification.md
---

# Phase 29 Plan 03: Exact-Artifact Closeout Summary

One-liner: qualified FINAL REF `25e9f4a` at the owner-authorized measured 240 s tests-stage bound,
with a passing Release canonical check and native scene, a passing sanitizer full check, a passing
native test-card lane, an executed Linux record with its one deferred translated-tier failure, and
an annotated local `v0.9` tag.

## What was done

Task 1 and Task 2 had already fixed FINAL REF and recorded the four lanes at the old 180 s bound;
the sanitizer `tests-portable` stage timed out at 180 s after 34 of 58 suites. The owner chose to
raise the bound to a measured value rather than accept the timeout.

- **Measurement.** The sanitizer lane was run at a 900 s override in fresh build dirs. The first
  attempt completed the stage in 268.706 s but failed `installed_consumer` at its own 25 s
  `video-consumer` subprocess bound under host load 37.78; it is kept as history. The clean second
  attempt passed the 58-suite stage in 198.172 s (`tests-local` 153.577 s).
- **Chosen bound.** 198.172 x 1.20 = 237.806; the smallest whole 30 s value at or above it is
  240 s. `TESTS_TIMEOUT_DEFAULT` is 240 s, with the range now 240..900 and the Linux container
  bound left separate at 600 s.
- **Policy and tests.** `tools/verification.py` (constant and docstrings), `tests/test_harness.py`,
  `tests/test_tier_contract.py`, `tests/test_linux_portable.py` and the `docs/verification.md`
  policy sentence were updated in one implementation commit. No control-ledger line changed, so
  the `LEDGER_PINS` digest and 661-entry count are unchanged.
- **Re-freeze and rerun.** The new FINAL REF is `25e9f4a9632c214eb69eaba42e543ba1467edd5d`. The
  host-source digest moved from `e413172a...` to `c9f727b2...` because `tools/verification.py` is
  a host input; `29-FREEZE.md` records the re-freeze. All four lanes were rerun at the new ref:
  Run 1 passed the 80-suite Release check with a validated scene record bound to its run id; Run 2
  passed the sanitizer full check at 240 s (portable 198.552 s, margin 41.448 s); Run 3 passed the
  native test-card lane; Run 4 executed the Linux portable lane with the known deferred
  `holly_mutation_lane` 60 s translated-tier timeout.
- **Closure and tag.** `29-CLOSURE.md` carries exactly one verdict line,
  `CLOSURE: QUALIFIED AT FINAL REF 25e9f4a9632c214eb69eaba42e543ba1467edd5d`, and the annotated
  local tag `v0.9` points at that FINAL REF. Nothing was pushed or published.

## Commits

1. `25e9f4a` `fix(29): raise the tests-stage bound to the measured 240 s` - the implementation,
   test and policy change (5 files).
2. The docs/SUMMARY commit that carries this file and the planning records (`29-FREEZE.md`,
   `29-QUAL-RECORD.md`, `29-CLOSURE.md`, `29-03-SUMMARY.md`).

The annotated tag `v0.9` is on `25e9f4a`, not on the docs/SUMMARY commit.

## Verification

- The adapted qualification verification re-read every retained `check.json`, JUnit, native report
  and Linux record and re-hashed each against the record: PASS.
- `python3 -I tools/linux_portable.py check-record --record build-p18/plan29-final-ref2/final.json
  --ref 25e9f4a...` exits 0 with status `executed`, 58 tests, 1 failure.
- The closure verification found exactly one verdict line, the Core/loader totals, the inventory
  counts, `NOTHING PUBLISHED`, the requirement ids and the annotated tag on FINAL REF: PASS.
- Focused tests `tier_contract`, `harness_contract` and `linux_portable_contract` pass with the new
  bound; the public evidence group passes.

## Deviations from the plan

1. **Owner-authorized bound change.** The plan's literal `TESTS TIMEOUT: 180` assertions are stale.
   The owner authorized a measured value; the record uses 240 s and carries both the clean
   measurement and the failed attempt as history. This is the only product change after the
   review, and it reopened the host-input freeze as the freeze rule requires.
2. **Linux scratch path.** The Linux record was written to `build-p18/plan29-final-ref2/final.json`
   because the tool refuses to overwrite prior evidence. The recorded task image was seeded by
   copying `build-p18/plan29-final/image.json`, so no image was pulled or built and `--network
   none` was used.
3. **Plan verification adaptation.** The plan's Task 2 and closure verifies hardcode the 180 s bound;
   the adapted verifies check 240 s. No evidence was weakened.

## Self-Check

- `29-CLOSURE.md` exists and carries one `CLOSURE: QUALIFIED AT FINAL REF` line.
- `29-QUAL-RECORD.md` exists with the new FINAL REF and the four run sections.
- `29-FREEZE.md` exists with the new FINAL REF and host digest.
- Commit `25e9f4a` is an ancestor of HEAD; tag `v0.9` is annotated and points at it.

## Self-Check: PASSED
