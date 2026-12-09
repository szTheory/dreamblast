---
phase: 21-compiled-float-guest-debt-and-closeout
plan: "07"
subsystem: qualification
tags: [closeout, qualification, final-reference, linux, native-lane, costs]
status: complete

requires:
  - phase: 21-compiled-float-guest-debt-and-closeout
    provides: frozen Core 2c2a565dfcadc4509a750e5ecc3717c85d676c97; inventory 64/47/17, cost table and float block (plans 21-01 to 21-06)
provides:
  - final public statement of what is and is not qualified
  - one final reference with clean-clone, Release, sanitizer, vector lane, float guest and native lane evidence
  - closure record with verdict PASSED-QUAL-15-OPEN
affects: [orchestrator review, verification, audits, archive]

plan_head_before: 442d5597fea5eec4d9f5ab58c1f982459ea508c5
plan_head_after: 3b953ca671d1ba66cc1b81e1078cd1ba3946b080
actuals:
  tokens: 14000
  tasks: 3
  commits: 5

key-files:
  created:
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-QUAL-RECORD.md
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-CLOSURE.md
  modified:
    - README.md
    - docs/verification.md
    - docs/compiled-guest.md
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-LINUX-RUN.md

key-decisions:
  - "The second Linux run is recorded UNAVAILABLE (invalid_runtime_evidence), classified as a tool bound, and not re-run; QUAL-15 is OPEN by the plan's table and the verdict is PASSED-QUAL-15-OPEN."
  - "Public Linux wording was made independent of the second run's outcome before FINAL REF, so no public file needs a change afterwards."

requirements-completed: [GUEST-02, GUEST-03, QUAL-13, QUAL-14, QUAL-16]
duration: about 1 hour
completed: 2026-12-05
---

# Phase 21 Plan 07: Final qualification and closeout evidence Summary

One exact tree (FINAL REF f747044f7d288b82e22e87d041c3a6c43581a8c6, Core frozen at 2c2a565, 2767 lines) passed the clean-clone portable check (47 of 47), the Release and sanitizer full checks (64 of 64 each, serially), the float lane and integer judge on the Release binaries and the native paced lane; the second Linux portable run produced no suite results, so QUAL-15 stays OPEN.

## Verdict lines

```
FINAL REF: f747044f7d288b82e22e87d041c3a6c43581a8c6
LINUX RUN 2: UNAVAILABLE (reason code invalid_runtime_evidence; next actor: project owner, through a fix plan for the check's tests-stage bound followed by a new final reference and a rerun)
QUAL-15: OPEN
NATIVE LANE: EXECUTED PASSED
QUAL RECORD: COMPLETE
PHASE 21 EVIDENCE VERDICT: PASSED-QUAL-15-OPEN
LINE CHECK p21-final: WITHIN total=2767 limit=3150
```

## Runs and costs

| Run | Result | Report seconds |
|---|---|---|
| clean detached clone, portable | passed, 47 of 47 | 64.713 (portable tier 58.581) |
| Release full | passed, 64 of 64, 24 float observations | 79.775 (portable 63.131, local 9.486) |
| Clang ASan and UBSan full | passed, 64 of 64, 24 float observations | 123.489 (portable 82.267, local 34.742) |
| float lane | `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected` | not timed |
| integer judge hash | equal to baseline | not timed |
| second Linux run | UNAVAILABLE `invalid_runtime_evidence` | 212.772 |
| native paced lane | positive, 3 of 3 controls, qualification passed | 3.1, 3.3, under 1 |

Release five slowest: measurement_contract 8.691, float_mutation_lane 7.025, installed_consumer 6.010, serial_mutation_lane 5.580, host_driver_contract 3.859. Sanitizer five slowest: integer_vectors 14.456, measurement_contract 9.294, installed_consumer 8.775, float_mutation_lane 6.058, float_vectors 5.147. Delivery wait: not measured.

## Tasks

1. Tracer (f747044, 2ffd460): final public section "What is and is not qualified", Linux wording made outcome-independent, README and compiled guide pointers; FINAL REF recorded; p21-final re-validated; clean-clone portable check passed.
2. Release, sanitizer, vector lane, float guest (14fe565): evidence copies hashed; one build identity across the Release report, identity file and float journeys.
3. Second Linux run, native lane, closure (88e8ade, 3b953ca): Linux run 2 recorded unavailable with classification; native lane executed and passed (records copied and hashed); closure record written.

## Deviations from Plan

### Findings

**1. [Finding - Linux run 2 unavailable] invalid_runtime_evidence**
- **Found during:** Task 3 step 1
- **Issue:** the in-container check's tests stage hit its fixed 180 s bound (`tools/check.py` stage timeout) with no ctest report, so no JUnit file exists; 47 suites under amd64 translation on a loaded host did not fit (run 1 needed 154.7 s for 45). Cause inferred, not reproduced.
- **Action:** recorded and classified in 21-LINUX-RUN.md; not re-run; not fixed here because a tool edit invalidates FINAL REF. QUAL-15 OPEN by the plan's table. The sequence continued to the native lane and closure because the verdict table has a PASSED-QUAL-15-OPEN variant.
- **Next actor:** project owner / orchestrator (fix plan raising or parameterizing the bound, new final reference, full rerun, Linux run alone on a quiet host).

**2. [Plan variance] Guest blocks carry no per-block identity.** The compiled, interactive and paced blocks hold manifest, image, observation and control hashes only; the identity is the single check-level key (equal to the identity file and the float journeys). Recorded, nothing claimed beyond that.

**3. [Plan variance] Public Linux sentences.** Written to stay true whatever run 2 returned (the result is "recorded in the qualification evidence and not claimed here"), since public files cannot change after FINAL REF.

Other: the 21-01 audit records for Phase 20 are `method: manual` (stated in the closure). Native records retained from earlier phases are stale for this tree (check_paced_host.py edit in 21-01); this run's records replace them.

## Known Stubs

None.

## Threat Flags

None.

## Not done here (orchestrator)

Independent review, phase verification, security and integration audits, local archive and the annotated tag. REQUIREMENTS.md, ROADMAP.md and STATE.md were edited only by the standard plan-completion commands. QUAL-15 is not marked complete.

## Self-Check: PASSED
