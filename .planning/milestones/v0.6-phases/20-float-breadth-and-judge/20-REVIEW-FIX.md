---
phase: 20-float-breadth-and-judge
fixed_at: 2026-12-05T00:00:00Z
review_path: .planning/phases/20-float-breadth-and-judge/20-REVIEW.md
iteration: 1
findings_in_scope: 5
fixed: 5
skipped: 0
status: all_fixed
---

# Phase 20: Code Review Fix Report

Scope: WR-01..WR-03, IN-02, IN-03 (as requested). IN-01, IN-04, IN-05 not attempted.
Edits were made in the main checkout (workflow.use_worktrees is false). Verification: full scripts/check.sh in the main checkout, 62/62 passed.

## Fixed Issues

### WR-01: census output paths
**Files:** `tools/float_census.py` — **Commit:** c1e23b0
Added `rooted()`; `write_json`, `--write-breadth` and `--report-out` now resolve relative paths against the repository root, matching `--check`. No new control (cheap test not added).

### WR-02: zero-admitted guard
**Files:** `tools/vectors.py` — **Commit:** 9f1e8ed
Without a `breadth` key the breadth-name set is empty, so earlier files may admit nothing. Logic fix: requires human verification. No control added, so controls counts and ledger are unchanged.

### WR-03: FSQRT low-exponent class
**Files:** `tools/float_sweep.py` — **Commit:** 3d0b96b
Chose the honest docstring/comment fix: the class holds tiny-normal operands and does not reach the flush edge. The fixture was not regenerated (`float_sweep --check` still PASS records=3802 bytes=202052), so no count or pin changed. Known residue: the 16x2 FSQRT rows still count as literals; the documentation's 8,306 figure is unchanged.

### IN-02: RTE delay-slot FD behavior
**Files:** `docs/verification.md` — **Commit:** 84b6bd6
Added an open item in plain wording.

### IN-03: planning labels
**Files:** `tests/test_core_bound.py` — **Commit:** 41fe747
Reworded the docstring prose only. Stage ids (p20-*) are pinned by tests and left alone. The D-04/D-06 text in `tools/vectors.py` dates from Phase 17 and is outside this phase's diff; left alone.

## Skipped
IN-01, IN-04, IN-05: not attempted (non-trivial or out of requested scope).

---
_Fixer: Claude (gsd-code-fixer)_
