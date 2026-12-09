---
phase: 22-holly-tracer
plan: "10"
subsystem: verification
status: complete
tags: [holly, spg, docs, line-check, api-revision]
requires:
  - phase: 22-holly-tracer
    provides: Holly unit, literal table, schedule model, provenance, acceptance, schedule, guest and controls groups (22-01 to 22-09)
provides:
  - Release and Debug sanitizer full checks green, run serially
  - p22-final line check (2,938 of 3,117)
  - API revision record (stays 6)
  - Holly vblank interrupt and SPG schedule evidence section and README limit sentence
affects: []
actuals:
  tokens: 14000
  tasks: 3
  commits: 3
plan_head_before: d05e1b948073d01d7a10716b065084bca200415d
plan_head_after: 67cfcb6254c0506d0ad00599a55909c0149a0706
key-files:
  created:
    - .planning/phases/22-holly-tracer/22-10-API-REVISION.md
  modified:
    - docs/verification.md
    - README.md
    - .planning/phases/22-holly-tracer/22-LINE-CHECKS.md
key-decisions:
  - "The API revision stays 6: the include diff since ff992ec is empty and the digest pin passes."
  - "The older bound prose is dated with 'At the close of the previous milestone'."
metrics:
  duration: about 25 minutes
  completed: 2026-12-05
---

# Phase 22 Plan 10: Final check, line record, API revision and the Holly and SPG documentation Summary

Both full checks pass, the Core stands at 2,938 lines against the 3,117 stop with no limit changed, the API revision stays 6, and the public docs now state the video profile's claim, declared model and non-claims.

## Results

- Release: `DREAMBLAST_BUILD_DIR=build-p22-final sh scripts/check.sh`, exit 0, measured 77 s wall. 49 portable suites (COST 61.523 s) and 17 local-toolchain suites (COST 8.222 s) all passed; holly_state 0.67 s, holly_provenance 0.15 s.
- Debug sanitizer (clang, DREAMBLAST_SANITIZERS=ON, build-p22-san): exit 0, measured 136 s wall. 49 and 17 suites passed (COST 28.923 s local tier); holly_state 16.62 s under the sanitizers. Run after the Release run ended, never together.
- Line check: `LINE CHECK p22-final: WITHIN total=2938 limit=3117` appended; `test_core_bound.py --record ... --stage p22-final --live` passes. 2,938 is below the 3,017 warning level, so no WARN. The public Core size sentence states 2,938 (same number). No limit constant changed: the diff of tools/linux_portable.py since ff992ec has no CORE_LIMIT line.
- API revision: `git diff --stat ff992ec -- include` is empty; float_pins header digest pin passes (rows=20 anchors=45 words=6 source=6 api=2 controls=36); DB_API_REVISION is 6. Owner path not triggered. Record in 22-10-API-REVISION.md.
- Docs: new section "Holly vblank interrupt and SPG schedule evidence" in docs/verification.md (claim, checks with the printed group counts from a real run, two-lineage reading and gate result, independence limit, eight declared tokens, refusals, known divergence, deferred assembler crosscheck, TMU-before-SPG order declared and untested, non-claims). One README limitation sentence. The previous-stop prose is dated. Public scan, core_bound and evidence_contract pass.
- Printed holly_state groups: tracer 103, bits 12, ack 145, negatives 102, latch 121, levels 45, accept-matrix 201, entry-state 72, slot 32, reenter 32, priority 66, schedule 516, status 71, split 81, guest 176, controls 140; six controls.

## Commits

- 59b54ed test(22-10): p22-final line check
- 748ae2c docs(22-10): API revision record
- 67cfcb6 docs(22-10): Holly and SPG evidence section, README sentence

## Deviations from Plan

None - plan executed exactly as written. Elapsed times are wall clock measured around each run.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED
