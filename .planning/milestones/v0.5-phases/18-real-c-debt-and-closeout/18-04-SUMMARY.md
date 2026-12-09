---
phase: 18-real-c-debt-and-closeout
plan: 04
subsystem: testing
tags: [throughput, compile-commands, provenance, sh4]

# Dependency graph
requires:
  - phase: 18-real-c-debt-and-closeout
    provides: Revision 6 Core and the retained Phase 15 revision 5 throughput baseline
provides:
  - Revision-checked, compile-database-verified A/B throughput trials
  - Bounded trial records that cannot validate as final qualification
  - Synthetic closing-record acceptance and rejection controls
affects: [18-05, 18-06, QUAL-06, QUAL-12]

# Actuals
actuals:
  tokens: 19268
  tasks: 2
  commits: 6

# Tech tracking
tech-stack:
  added: []
  patterns: [ordered compile-command normalization, raw-pair summary recomputation]

key-files:
  created: [tests/test_throughput.py, .planning/phases/18-real-c-debt-and-closeout/18-THROUGHPUT-PREFLIGHT.md]
  modified: [tools/throughput.py]

key-decisions:
  - "Keep the Phase 15 A/A path and record shape separate from explicit revision 5/6 A/B mode."
  - "Normalize path values while retaining compiler switches and argument order; reject unrecognized absolute paths."
  - "The pre-freeze one-pair smoke remains status=trial; the 5% band is a measurement limit, not a pass threshold."

patterns-established:
  - "Select compile database rows by their built target and require exact coverage of the target's declared C translation units."
  - "Bind each paired sample to the workload, API revision, build identity, binary hash and exact retired work."

requirements-completed: []
coverage:
  - id: D1
    description: "The baseline and final trial arms report API revisions 5 and 6 with verified checkout, build and binary identities."
    requirement: QUAL-06
    verification:
      - kind: integration
        ref: .planning/phases/18-real-c-debt-and-closeout/18-THROUGHPUT-PREFLIGHT.md
        status: pass
    human_judgment: false
  - id: D2
    description: "Actual compile database rows have matched ordered Release options and normalized path values."
    verification:
      - kind: unit
        ref: tests/test_throughput.py#test_compile_path_normalization_preserves_switches
        status: pass
      - kind: integration
        ref: python3 -I tools/throughput.py --baseline-revision 5 --final-revision 6 --trial
        status: pass
    human_judgment: false
  - id: D3
    description: "The closing schema recomputes summaries and refuses malformed, undersized or mismatched records."
    requirement: QUAL-12
    verification:
      - kind: unit
        ref: python3 -I tests/test_throughput.py
        status: pass
    human_judgment: false

# Metrics
duration: not fully measured
completed: 2026-12-04
status: complete
---

# Phase 18 Plan 04: Revision-checked throughput preflight

**The A/B runner now binds each trial to the actual revision, build, binary, compile commands and fixed workload inputs.**

## Performance

- **Duration:** not fully measured
- **Started:** not fully measured
- **Completed:** 2026-12-04
- **Tasks:** 2
- **Files modified:** 6 (excluding the preserved user configuration)

## Accomplishments

- Rebuilt the pinned API revision 5 baseline and the revision 6 trial using
  AppleClang 21.0.0.21000101, Release, sanitizers OFF and the same Unix
  Makefiles generator. The baseline checkout commit and build identity match
  the retained Phase 15 record.
- Added compile database checks for every declared Core C translation unit and
  `tools/throughput.c`. The Core file set may differ by revision, while compiler
  options must match; the workload driver source itself is pinned equal.
- Added revision-specific sample verification, a one-pair trial mode and a
  read-only qualification-record validator. Qualification requires ten or more
  alternating pairs of at least 500 million retired instructions per sample.
- Added 25 synthetic contract controls. They cover provenance and work
  mismatches, malformed or oversized data, option and generator drift,
  missing coverage, ratio direction and trial promotion.
- Recorded the measured one-million-instruction smoke trial and all limitations
  in [18-THROUGHPUT-PREFLIGHT.md](18-THROUGHPUT-PREFLIGHT.md).

## Task Commits

1. **Task 18-04-1: two-arm contract and real trial** — `cda4575`, `7ba3457`, `74bc3f6`, `e85a2cf`
2. **Task 18-04-2: record validation controls** — included in the same implementation commits

**Plan metadata:** recorded separately with the summary and state updates.

## Files Created/Modified

- `tools/throughput.py` — revision-checked A/B execution, compile-command verification, trial mode and record validation.
- `tests/test_throughput.py` — 25 contract and normalization controls.
- `18-THROUGHPUT-PREFLIGHT.md` — baseline provenance, matching options and the bounded trial observations.

## Decisions Made

- Keep A/A noise measurement in its existing mode. Closing A/B measurements require the explicit revision 5 and revision 6 arguments.
- Keep path values out of public records, preserve compile switches and argument order, and refuse unknown absolute paths.
- Interpret changes below 5% as below the measurement band. No performance pass threshold is defined.

## Deviations from Plan

### Auto-fixed Issues

**1. Review finding: verify the baseline checkout commit directly**
- **Found during:** independent Spec review
- **Issue:** the first implementation recorded the pinned commit without checking the configured checkout.
- **Fix:** rebuilt from a detached Git checkout and require the configured source tree's `HEAD` to match the pinned revision.
- **Verification:** the actual trial read the revision 5 commit from Git and matched the Phase 15 build identity.
- **Committed in:** `7ba3457`

**2. Review finding: preserve dependency switches and redact path values**
- **Found during:** independent Spec and Standards reviews
- **Issue:** dropping `-MT`/`-MQ` could hide argument drift, and unrecognized path-bearing options could expose local paths in a trial.
- **Fix:** retain compiler switches, replace output/dependency/input values with placeholders, normalize known roots and refuse any remaining absolute path.
- **Verification:** synthetic normalization and private-path refusal controls passed; the public-text group passed.
- **Committed in:** `7ba3457`, `74bc3f6`

**3. Review finding: bound record reads and validate effective optimization**
- **Found during:** independent Spec and Standards reviews
- **Issue:** oversized files were read before checking the bound; `-O0` could override an earlier Release optimization; trial mode needed the same arm-path validation.
- **Fix:** read at most 8 MiB plus one byte, require the last optimization flag to be non-debug, and run the arm contract before any trial samples.
- **Verification:** oversized-record and `-O3` then `-O0` rejection controls passed; the actual trial completed with no absolute paths in its record.
- **Committed in:** `74bc3f6`

**4. Review finding: report actual pair counts**
- **Found during:** final Spec review
- **Issue:** the validator accepted more than ten pairs but printed only the minimum.
- **Fix:** return and print each workload's actual pair count.
- **Verification:** an eleven-pair synthetic record was accepted and its exact count appeared in the command output.
- **Committed in:** `e85a2cf`

---

**Total deviations:** 3 review-driven correctness hardenings. **Impact:** all stayed within the planned measurement contract and path-protection scope.

## Issues Encountered

- The first option comparison mislabeled a build include directory as part of
  the source root because the build lived inside the checkout. Checking the
  more-specific build root first fixed path normalization without changing
  compiler flags.
- The public-text control rejected a direct planning-directory reference and a
  literal home-directory path in a synthetic control. The runtime now pins the
  historical identity directly, and the synthetic path is assembled at runtime.

## User Setup Required

None.

## Next Phase Readiness

Plan 18-05 can now reconcile public wording and explicitly triage the GCC
timeouts and guest faults. The one-pair A/B trial is only harness evidence; the
source-freeze comparison remains required in Plan 18-06. No user action is
needed before continuing.

---
*Phase: 18-real-c-debt-and-closeout*
*Completed: 2026-12-04*
