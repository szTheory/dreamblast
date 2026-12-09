---
phase: 21-compiled-float-guest-debt-and-closeout
plan: "09"
subsystem: qualification
tags: [requalification, final-reference, linux, native-lane, costs, gap-closure]
status: complete

requires:
  - phase: 21-compiled-float-guest-debt-and-closeout
    provides: frozen Core 2c2a565dfcadc4509a750e5ecc3717c85d676c97; hermetic harness fix f91768ad43f96c8f030bb4000ec2ac95e02614df; 21-07 and 21-08 records now superseded
provides:
  - FINAL REF 3 with clean-clone, Release, sanitizer, host harness proof, vector lane, float guest, Linux run 4 and native lane evidence
  - Linux run 4 recorded as EXECUTED PASSED (47 of 47 portable suites)
  - closure record with verdict PASSED and QUAL-15 SATISFIED
affects: [orchestrator review, phase verification, audits, archive, tag]

plan_head_before: 8be14160602a58af1c4a1b777a1dbdf3f64f62e2
plan_head_after: 3432ac69e056160709bd958c5594368712d8f547
actuals:
  tokens: 14000
  tasks: 3
  commits: 3

key-files:
  created: []
  modified:
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-QUAL-RECORD.md
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-LINUX-RUN.md
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-CLOSURE.md
    - .planning/REQUIREMENTS.md

key-decisions:
  - "FINAL REF 3 is 8be14160602a58af1c4a1b777a1dbdf3f64f62e2 (no public file changed in Task 1, so it is HEAD at that time); identity is measured over product files only."
  - "Linux run 4 executed all 47 portable suites and passed them all, so QUAL-15 is SATISFIED and marked complete."

requirements-completed: [QUAL-15]
duration: about 25 minutes
completed: 2026-12-05
---

# Phase 21 Plan 09: Re-qualification at FINAL REF 3 Summary

The tree at FINAL REF 3 (`8be14160602a58af1c4a1b777a1dbdf3f64f62e2`, Core frozen at `2c2a565`, 2767 lines) passed every run, including the Linux portable run (47 of 47 suites, `harness_contract` included), so QUAL-15 is SATISFIED and the evidence verdict is PASSED.

## Verdict lines

```
FINAL REF: 8be14160602a58af1c4a1b777a1dbdf3f64f62e2
LINUX RUN 4: EXECUTED PASSED
QUAL-15: SATISFIED
NATIVE LANE: EXECUTED PASSED
QUAL RECORD: COMPLETE
PHASE 21 EVIDENCE VERDICT: PASSED
LINE CHECK p21-final: WITHIN total=2767 limit=3150
```

## Runs and costs

| Run | Result | Report seconds |
|---|---|---|
| clean detached clone, portable | passed, 47 of 47, bound 180 | 53.672 (portable tier 48.384) |
| Release full | passed, 64 of 64, 24 float observations | 62.35 (portable 49.439, local 7.279) |
| host harness proof | exit 0 with `DREAMBLAST_TESTS_TIMEOUT_SECONDS=600` exported and unset | 1 and 2 |
| Clang ASan and UBSan full | passed, 64 of 64, 24 float observations | 98.909 (portable 66.944, local 27.549) |
| float lane | `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected` | not timed |
| integer judge hash | equal to baseline | not timed |
| Linux run 4 | EXECUTED PASSED: 47 executed, 47 passed | 222.689 (container tests stage 193.35 of 600) |
| native paced lane | positive, 3 of 3 controls, qualification passed | 3.5, 3.7, about 1 |

Host load before Linux run 4: one sample, 4.03 (quiet at once); `uptime` before 4.03 4.14 4.96, after 5.17 4.80 5.06. No container of the recorded image, no dreamblast-named container, no project process; 14 containers of other projects were left alone. Delivery wait: not measured.

## Tasks

1. Tracer (9e8d209): public wording and count sweep held, no public file changed; FINAL REF 3 recorded, 21-08 markers renamed superseded; clean-clone portable passed.
2. Release, host harness proof, sanitizer, vector lane, float guest, count cross-check, Linux run 4 (c0cc16a): all passed first time, none retried.
3. Native lane and records (3432ac6): native lane passed; qualification record COMPLETE, closure PASSED, QUAL-15 marked complete in REQUIREMENTS.md.

## Deviations from Plan

None - plan executed exactly as written. The float guest manifest was admitted without a rebuild. One of my own early shell commands (a clone setup line with a stray `rm` of a device path) was blocked by the permission classifier and not run; it was resent without the stray command. The Phase 20 audit records remain `method: manual`; IN-02, IN-04 and IN-05 remain declined and open.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

The three commits (9e8d209, c0cc16a, 3432ac6) exist; the product pair and the Core pin held (`PAIR_OK 8be14160...`); `tests/test_evidence_contract.py --group public` passes; every evidence copy in `build-p21c-evidence` has its SHA-256 noted in the qualification record; the closure cross-check (Linux line, check-record output, verdict, QUAL-15 mark) is consistent.
