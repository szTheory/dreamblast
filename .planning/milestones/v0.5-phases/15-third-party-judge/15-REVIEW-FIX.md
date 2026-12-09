---
phase: 15
fixed_at: 2026-12-01T00:00:00Z
review_path: .planning/phases/15-third-party-judge/15-REVIEW.md
iteration: 1
findings_in_scope: 5
fixed: 5
skipped: 0
status: all_fixed
---

# Phase 15: Code Review Fix Report

**Fixed at:** 2026-12-01
**Source review:** .planning/phases/15-third-party-judge/15-REVIEW.md
**Iteration:** 1

**Summary:**
- Findings in scope: 5
- Fixed: 5
- Skipped: 0

Verification ran in the main checkout (workflow.use_worktrees is false), with the portable check in
`build-p15-portable`. The first run failed once in `harness_contract` with a transient `PermissionError` unrelated
to these edits. That test passed alone and the identical full check passed on rerun (33/33). `tools/vectors.py verify`
passed (167 files). `judge --only nop` printed the new PARTIAL line. `git diff 135786e -- src include` is empty.
The Release, sanitizer and full-tier runs and the full-corpus judge with a rebuilt harness were not run.

## Fixed Issues

### WR-01: The offline pin does not bind the manifest's per-file digests

**Files modified:** `tools/vectors.py`, `tests/test_vectors.py`, `tests/required-controls.json`, `tools/verification.py`
**Commit:** 8f326af (shared with WR-02 and WR-05)
**Applied fix:** Added an `ENTRIES_SHA256` constant, the digest of the 167 manifest entries in `combined_digest` form. `load_manifest` refuses a mismatch. New counted control `doctored_entry`. The ledger gained two lines and its PASS line moved to 21/21. A pin element with 135 entries was appended.

### WR-02: Bootstrap uses an unvalidated directory, redirects checked after the fact

**Files modified:** `tools/vectors.py`, `tests/test_vectors.py`
**Commit:** 8f326af
**Applied fix:** `split_listing` applies `SAFE_DIRECTORY`. A custom redirect handler refuses non-HTTPS or off-allow-list hosts before the redirect is followed. The dead bootstrap scratch directory and its cleanup were removed. New counted control `unsafe_directory`. The redirect and symlink paths still have no direct control (see IN-05, out of scope).

### WR-03: `judge_record` reads an uninitialised result

**Files modified:** `tests/vector_judge.c`
**Commit:** 27b1e12
**Applied fix:** `db_run_result result = {0};`. The second `db_run_result` in the coverage loop is only read after a `DB_OK` check, so it was left alone.

### WR-04: Vacuous assertion and loose refusal matcher

**Files modified:** `tests/test_measure.py`
**Commit:** 40537ed
**Applied fix:** Removed the vacuous assert. The matcher now requires "current public text fails its checks". Added an uncounted assertion that a root without the scanner is refused with a different reason, so a missing scanner cannot count as a pass. No printed lines changed.

### WR-05: `--only` printed PASS

**Files modified:** `tools/vectors.py`
**Commit:** 8f326af
**Applied fix:** A partial run now prints `PARTIAL: vectors judge files=N coverage and reject controls not run` instead of a PASS line. Exit status stays 0, so a PASS scraper no longer accepts it.

Note: WR-01, WR-02 and WR-05 touch the same file and the same test and ledger pin, so they share one commit instead of three.

---

_Fixed: 2026-12-01_
_Fixer: Claude (gsd-code-fixer)_
_Iteration: 1_
