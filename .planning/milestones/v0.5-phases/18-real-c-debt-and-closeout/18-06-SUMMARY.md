---
phase: 18-real-c-debt-and-closeout
plan: 06
subsystem: testing
tags: [Dreamcast, C, GCC, qualification, throughput, Linux]

requires:
  - phase: 18-real-c-debt-and-closeout
    provides: frozen source, pinned inputs, and the revision 5 throughput baseline
provides:
  - exact-artifact portable, Release, sanitizer, GCC, Linux, and throughput evidence
  - validated schema 2 closing A/B measurement for API revisions 5 and 6
affects: [18-07, phase-18-verification, v0.5-closeout]

actuals:
  tokens: 18583
  tasks: 2
  commits: 2

tech-stack:
  added: []
  patterns:
    - frozen artifact identity is checked separately from dated planning evidence
    - paired throughput results state the measurement band without inventing a pass threshold

key-files:
  created:
    - .planning/phases/18-real-c-debt-and-closeout/18-HEADLESS-EVIDENCE.md
    - .planning/phases/18-real-c-debt-and-closeout/18-06-SUMMARY.md
  modified:
    - docs/measurement.json
    - .planning/STATE.md
    - .planning/ROADMAP.md

key-decisions:
  - "Retain the schema 2 A/B record only after all 30 alternating workload pairs and build checks validate."
  - "Keep the Linux new-image cleanup defect documented; the final run used the already retained verified image."
  - "Report workload medians and the 5% measurement band without defining a performance pass threshold."

patterns-established:
  - "A final measurement record is copied and hashed beside its run evidence before plan closeout."
  - "A quiet-host wait with no recorded start timestamp is reported as unmeasured rather than inferred."

requirements-completed: [QUAL-05, QUAL-06, QUAL-08, QUAL-09, QUAL-12]
coverage:
  - id: D1
    description: "The frozen Core passed portable, Release and sanitizer qualification with current vector and outside-program checks."
    requirement: QUAL-05
    verification:
      - kind: integration
        ref: ".planning/phases/18-real-c-debt-and-closeout/18-HEADLESS-EVIDENCE.md — portable 36/36; Release and sanitizer 50/50; 167-file vector verification"
        status: pass
    human_judgment: false
  - id: D2
    description: "The closing A/B record contains ten alternating pairs per workload and at least 500 million retired instructions per sample."
    requirement: QUAL-06
    verification:
      - kind: integration
        ref: "python3 -I tools/throughput.py --validate-record docs/measurement.json"
        status: pass
    human_judgment: false
  - id: D3
    description: "The approved Linux container route passed all 36 portable cases for the frozen ref."
    requirement: QUAL-09
    verification:
      - kind: integration
        ref: ".planning/phases/18-real-c-debt-and-closeout/18-HEADLESS-EVIDENCE.md — retained Linux final.json and check report"
        status: pass
    human_judgment: false
  - id: D4
    description: "The manifested GCC corpus has recorded pass floors, skips, failures and repeat-budget conflicts at both optimization levels."
    requirement: QUAL-05
    verification:
      - kind: integration
        ref: ".planning/phases/18-real-c-debt-and-closeout/18-HEADLESS-EVIDENCE.md — final GCC corpus record"
        status: pass
    human_judgment: false
  - id: D5
    description: "Public text, source pins, and the retained evidence copy agree with the frozen candidate and validated measurement."
    requirement: QUAL-08
    verification:
      - kind: other
        ref: "python3 -I tests/test_evidence_contract.py --group public; python3 -I tools/vectors.py verify; SHA-256 comparison of measurement copies"
        status: pass
    human_judgment: false

duration: "A/B 122.170 s; quiet-host wait not precisely measured"
completed: 2026-12-04
status: complete
---

# Plan 18-06: Frozen headless artifact qualification

**The frozen API revision 6 artifact passed its required headless checks and a validated three-workload paired throughput comparison.**

## Performance

- **Measured lane costs:** clean portable 43.050 s; Release 51.815 s; Clang sanitizer 83.135 s; GCC corpus 60.441 s; Linux portable 142.68 s; closing A/B 122.170 s.
- **Quiet-host wait:** not precisely timed; this session resumed while waiting, so no start timestamp was available. Load readings were sampled during the wait and recorded around the A/B run.
- **Completed:** 2026-12-04 19:49:17 -0500
- **Tasks:** 2
- **Files changed:** 5

## Accomplishments

- Froze and qualified commit `3f78d9a92a18fffa48fac13b880e6f82b8144294`. The clean portable clone passed 36/36 cases; Release and Clang/Debug sanitizer passed 50/50 each; vector verification passed all 167 pinned files.
- Bound the exact Release and sanitizer reports, guest lanes, GCC corpus, and Linux portable result to the frozen source. The final Linux run passed 36/36 cases with networking disabled and no host mounts.
- Replaced the preserved API-revision-3 measurement with a schema 2 revision 5/6 comparison: ten alternating 500-million-instruction pairs for each of three workloads. AppleClang 21.0.0.21000101 and effective Release options match across arms.
- Recorded median paired final/baseline time ratios of 0.5172 for diagnostic-branch, 0.6762 for interactive-neutral, and 0.6153 for system-forms. The record defines a 5% measurement band and no performance pass threshold.
- Confirmed the frozen non-planning tracked tree and public documentation hashes remain unchanged; only the expected `docs/measurement.json` output differs from the frozen ref.

## Task Commits

1. **Tasks 18-06-1 and 18-06-2 evidence** — `60872ca` (`docs: qualify Plan 18-06 headless artifact`)
2. **Plan summary and state transition** — recorded with this summary.

## Files Created/Modified

- `.planning/phases/18-real-c-debt-and-closeout/18-HEADLESS-EVIDENCE.md` — exact headless results, identities, costs, controls, and limitations.
- `docs/measurement.json` — validated schema 2 paired comparison; raw record SHA-256 is `e05aa548d3a1dcf0ccdf098adef5bf2eb594db8f3d32ec863f45027b23af3cd0`.
- `.planning/STATE.md` and `.planning/ROADMAP.md` — progress advanced to Plan 18-07.

## Decisions Made

- Used the retained verified Ubuntu image after the helper's empty-cache path stopped before tests on an undefined cleanup variable. The final offline container run passed; the helper defect remains documented for the new-image branch.
- Kept measured throughput descriptive. The paired result does not establish general guest performance or an acceptance threshold.
- Left the original API-revision-3 measurement available as preserved pre-run evidence.

## Deviations from Plan

No scope change. The Linux helper cleanup failure was resolved through the approved retained-image route before the final run; no test ran in the failed attempt.

## Issues Encountered

- The first Linux helper invocation built an image and then failed during cleanup before tests because `buildx_config` was undefined. No test ran; the task-created duplicate image and scratch were removed. The later run reused the retained image with the same approved base digest and Dockerfile identity and passed.
- The quiet-host wait began before this resumed session and had no recorded start time. Its duration is left unmeasured instead of inferred.

## User Setup Required

None.

## Next Phase Readiness

Plan 18-07 is ready. It may run only the current paced-native positive and named controls in the background on the frozen Release SDK. Preserve the prior Phase 14 evidence first. Do not run own-window input or the older 216-byte and 484-byte native lanes. Independent verification and local milestone closeout follow Plan 18-07.

---
*Phase: 18-real-c-debt-and-closeout*
*Completed: 2026-12-04*
