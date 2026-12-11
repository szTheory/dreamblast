---
phase: 27-breadth-debt-and-exact-artifact-closeout
plan: 04
subsystem: verification-closeout
tags: [freeze, line-check, review-scope, exact-artifact, sha256]

# Dependency graph
requires:
  - phase: 27-breadth-debt-and-exact-artifact-closeout
    provides: 27-02 sanitizer and Linux budget record, 27-03 carried-debt disposition
provides:
  - Refreshed p25-final line record at the live Core total 3047
  - 27-FREEZE.md with Core and loader freeze commits, totals, bounds, API revisions and eight per-file SHA-256 values
  - 27-REVIEW-SCOPE.md with the v0.7 diff base, live product-commit count, changed-file areas, focus areas and review rules
affects:
  - 27-05 FINAL REF (uses the freeze record and review scope)
  - The orchestrator's fresh-context review and fix pass

actuals:
  tokens: 2669
  tasks: 2
  commits: 2

tech-stack:
  added: []
  patterns:
    - "Freeze by per-file SHA-256 plus last product commit, verified live before FINAL REF"
    - "Review scope as a planning record that names the diff base, focus areas and record files"

key-files:
  created:
    - .planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-FREEZE.md
    - .planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-REVIEW-SCOPE.md
  modified:
    - .planning/phases/25-bounded-elf32-parser-and-flatten/25-LINE-CHECKS.md

key-decisions:
  - "Recorded PRODUCT COMMITS as the live 34, not the planning estimate 33: the plan-27-03 public-text commit (0e4fd9e) also touches product docs"
  - "Recorded tools/linux_portable.py and tools/check.py as unchanged since the diff base rather than listing them as changed"

patterns-established:
  - "Post-freeze change rule: any src/include/loader change reopens the freeze and needs a new record and FINAL REF"

requirements-completed: [QUAL-23]

coverage:
  - id: D1
    description: "p25-final line record refreshed from Core 3003 to the live 3047 and validated live"
    requirement: QUAL-23
    verification:
      - kind: unit
        ref: "python3 -I tests/test_loader_bound.py --record .planning/phases/25-bounded-elf32-parser-and-flatten/25-LINE-CHECKS.md --stage p25-final --live"
        status: pass
    human_judgment: false
  - id: D2
    description: "27-FREEZE.md records both freeze commits, Core/loader totals and bounds, API revisions, eight live per-file SHA-256 values and the freeze rule"
    requirement: QUAL-23
    verification:
      - kind: integration
        ref: "git diff --quiet <freeze>..HEAD -- src include loader plus live SHA-256 re-hash of all eight files"
        status: pass
    human_judgment: false
  - id: D3
    description: "27-REVIEW-SCOPE.md names the v0.7 diff base, the live product-commit count, changed files by area, focus areas, both review record names and the scoped re-review rule"
    requirement: QUAL-23
    verification:
      - kind: automated_ui
        ref: "grep checks for DIFF BASE, PRODUCT COMMITS, 27-REVIEW.md, 27-REVIEW-FIX.md and ## Scoped re-review"
        status: pass
    human_judgment: false

duration: 4min
completed: 2026-12-10
status: complete
plan_head_before: 4c42b35e2eb142db2c055b0be0cad3bd445f1f5c
plan_head_after: fba99cbf6a5b288e75fccf4bb0e58944b5075792
---

# Phase 27 Plan 04: Freeze the exact artifact and scope the independent review Summary

**Refreshed the stale p25-final record to Core 3047 and froze the eight-file Core/loader artifact by commit and SHA-256, with a review scope ready for the orchestrator's fresh-context pass.**

## Performance

- **Duration:** ~4 min
- **Completed:** 2026-12-10
- **Tasks:** 2
- **Files modified:** 3 (two created, one modified)

## Accomplishments

- `25-LINE-CHECKS.md` `p25-final` now reads `core=3047` (was the stale 3003); `test_loader_bound.py --live` prints PASS.
- `27-FREEZE.md` records `FREEZE COMMIT` 6788b58, `LOADER FREEZE COMMIT` d11fc99, Core 3047/stop 3500/warn 3150, loader 314/stop 350/warn 315, API revisions 8 and 1, and the live SHA-256 of all eight tracked files under `src`, `include` and `loader`.
- `27-REVIEW-SCOPE.md` names the v0.7 base `e2ca96e`, the live 34 product commits since it, 37 changed files by area, seven focus areas, both review record names, the post-freeze fix rule and a `## Scoped re-review` section.
- The plan handed back after Task 2; no review was run and no product file was touched.

## Task Commits

Each task was committed atomically:

1. **Task 1: Refresh the p25-final line and write the freeze record** - `fe87a70` (docs)
2. **Task 2: Prepare the independent review scope and hand back** - `fba99cb` (docs)

**Plan metadata:** committed separately as the plan-completion docs commit.

## Files Created/Modified

- `.planning/phases/25-bounded-elf32-parser-and-flatten/25-LINE-CHECKS.md` - p25-final core total refreshed to 3047; historical gate/tracer lines untouched.
- `.planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-FREEZE.md` - freeze rule, commits, totals, bounds, API revisions and eight per-file hashes.
- `.planning/phases/27-breadth-debt-and-exact-artifact-closeout/27-REVIEW-SCOPE.md` - diff base, product-commit count, changed files by area, focus areas, review records and scoped re-review rule.

## Decisions Made

- Recorded `PRODUCT COMMITS: 34`, the live value recomputed with `git rev-list --count e2ca96e..HEAD -- . ':!.planning'`, rather than the plan's planning-time estimate 33. The plan-27-03 commit `0e4fd9e` touches `README.md` and `docs/verification.md`, which are product files.
- In the scope's tools area, listed `tools/verification.py` and `tools/macos/SceneHost.m` as changed and stated that `tools/linux_portable.py` and `tools/check.py` are unchanged since the diff base, matching the live `git diff --name-only` evidence.

## Deviations from Plan

None - the plan executed as written. The plan anticipated the product-commit recount and instructed recording the live value, so the 33-to-34 difference is not a deviation.

## Issues Encountered

- The first draft of `27-FREEZE.md` transcribed one SHA-256 for `src/dreamblast.c` with three characters missing. The Task 1 automated verify caught the mismatch (7 parsed rows instead of 8) before the commit; the hash was recomputed and corrected, and the full verify then passed. No committed artifact carried the bad value.

## Known Stubs

None.

## Threat Flags

None - this plan changed only planning records and introduced no new network, auth, file-access or schema surface.

## User Setup Required

None - no external service configuration required.

## Next Phase Readiness

- The freeze and review scope are ready. The orchestrator must now run `/gsd-code-review 27` and apply the fix pass, writing `27-REVIEW.md` and `27-REVIEW-FIX.md`, before plan 27-05 (FINAL REF) starts.
- No product file changed in this plan; the Core/loader artifact is frozen at commit 6788b58 / d11fc99 with the recorded hashes.

---
*Phase: 27-breadth-debt-and-exact-artifact-closeout*
*Completed: 2026-12-10*

## Self-Check: PASSED
