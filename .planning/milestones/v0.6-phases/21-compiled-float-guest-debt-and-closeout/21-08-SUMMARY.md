---
phase: 21-compiled-float-guest-debt-and-closeout
plan: "08"
subsystem: qualification
tags: [requalification, final-reference, linux, native-lane, costs, gap-closure]
status: complete

requires:
  - phase: 21-compiled-float-guest-debt-and-closeout
    provides: frozen Core 2c2a565dfcadc4509a750e5ecc3717c85d676c97; review fixes (21-REVIEW-FIX.md); 21-07 records now superseded
provides:
  - outcome-independent public Linux wording
  - FINAL REF 2 with clean-clone, Release, sanitizer, vector lane, float guest and native lane evidence
  - Linux run 3 recorded as EXECUTED FAILED with a classified test defect
  - closure record with verdict STOPPED and QUAL-15 OPEN
affects: [gap-closure plan for the harness_contract test, orchestrator review, verification, audits, archive]

plan_head_before: c62babc7835e0760083ff7affc575c52d7fedade
plan_head_after: 5e422f098480d177e472b6edb82560e09c8482b1
actuals:
  tokens: 15000
  tasks: 3
  commits: 3

key-files:
  created: []
  modified:
    - README.md
    - docs/verification.md
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-QUAL-RECORD.md
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-LINUX-RUN.md
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-CLOSURE.md

key-decisions:
  - "Linux run 3 at FINAL REF 2 executed all 47 portable suites; 46 passed and harness_contract failed as a test defect (it asserts the 180 s default bound while the Linux route exports 600 s). Not retried, no tracked edit after the reference; QUAL-15 stays OPEN and the verdict is STOPPED."

requirements-completed: []
duration: about 40 minutes
completed: 2026-12-05
---

# Phase 21 Plan 08: Re-qualification at FINAL REF 2 Summary

The tree at FINAL REF 2 (`4cf40a92ce1734a025669b3744ac1ea90306bef7`, Core frozen at `2c2a565`, 2767 lines) passed the clean-clone portable check, the Release and sanitizer full checks, the vector lane, the float guest and the native lane, but the final-reference Linux run executed all 47 portable suites and one failed (`harness_contract`, a test defect), so QUAL-15 stays OPEN and the verdict is STOPPED.

## Verdict lines

```
FINAL REF: 4cf40a92ce1734a025669b3744ac1ea90306bef7
LINUX RUN 3: EXECUTED FAILED
QUAL-15: OPEN
NATIVE LANE: EXECUTED PASSED
QUAL RECORD: INCOMPLETE a run failed (Linux run 3, one portable suite)
PHASE 21 EVIDENCE VERDICT: STOPPED
LINE CHECK p21-final: WITHIN total=2767 limit=3150
```

## Runs and costs

| Run | Result | Report seconds |
|---|---|---|
| clean detached clone, portable | passed, 47 of 47, bound 180 | 56.532 (portable tier 51.021) |
| Release full | passed, 64 of 64, 24 float observations | 65.959 (portable 51.948, local 7.989) |
| Clang ASan and UBSan full | passed, 64 of 64, 24 float observations | 102.956 (portable 69.863, local 28.287) |
| float lane | `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected` | not timed |
| integer judge hash | equal to baseline | not timed |
| Linux run 3 | EXECUTED FAILED: 47 executed, 46 passed, 1 failed | 206.604 (container tests stage 179.59 of 600) |
| native paced lane | positive, 3 of 3 controls, qualification passed | 2.7, 2.8, under 1 |

Host load before Linux run 3: samples 7.18, 6.25, 5.02 (quiet at the third sample); `uptime` before the run 4.86 6.48 6.56, after 4.67 5.40 6.05. No container of the recorded image, no dreamblast-named container and no project process were running. Delivery wait: not measured.

## Tasks

1. Tracer (4cf40a9, af1f658): Linux wording made true for every outcome (second run named as an earlier source, denial and promised rerun removed, one sentence that the final-source Linux result is not part of the statement); the count sweep found no stale count; FINAL REF 2 recorded, 21-07 markers renamed as superseded; clean-clone portable passed.
2. Release, sanitizer, vector lane and float guest, public count cross-check, Linux run 3 (records in 5e422f0): all passed except Linux run 3.
3. Native lane and records (5e422f0): native lane passed; qualification record, Linux record and closure written; QUAL-15 not marked in REQUIREMENTS.md.

## Deviations from Plan

**Finding (not a plan deviation):** Linux run 3 failed `harness_contract` at `tests/test_harness.py` line 257: `assert report['tests_timeout_seconds']==180 and all(value==180 ...)` saw `('tests', 600)` because the Linux route exports `DREAMBLAST_TESTS_TIMEOUT_SECONDS=600` into the container and the test inherits it. Classified as a test defect (not Core, not platform). Not retried; no tracked file edited after FINAL REF 2. Fix is a new gap-closure plan: isolate that test from the inherited variable, take a new final reference, repeat the sequence. Next actor: project owner.

Otherwise: the plan was executed as written. The float guest manifest was admitted without a rebuild. The Phase 20 audit records remain `method: manual`. The review findings IN-02, IN-04 and IN-05 remain declined and open.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

The three commits (4cf40a9, af1f658, 5e422f0) exist; the product pair and the Core pin held (`PRODUCT_FINAL_OK`); evidence directory hashes are all noted in the qualification record.
