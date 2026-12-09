---
phase: 16-first-outside-program
fixed_at: 2026-12-03
review_path: .planning/phases/16-first-outside-program/16-REVIEW.md
iteration: 5
findings_in_scope: 3
fixed: 3
skipped: 0
status: all_fixed
---

# Phase 16: Code Review Fix Report

**Fixed at:** 2026-12-03
**Source review:** `.planning/phases/16-first-outside-program/16-REVIEW.md`
**Iteration:** 5

**Summary:**
- Findings in this review: 3
- Fixed: 3
- Skipped: 0

## Fixed Issues

### WR-01: Small sweep budgets are rejected by the default split

**Files modified:** `tools/outside_run.c`, `tools/outside_program.py`
**Applied fix:** Sweep checks its minimum budget and dispatches before reset/interleave split validation. Added a positive sweep run with budget 2 to the outside-program runner checks.
**Status:** verified

### WR-02: Tracked source copies are missed when source and image sizes match

**Files modified:** `tools/outside_program.py`, `tests/test_outside_program.py`
**Applied fix:** Tracked artifact identities are checked as `(size, digest)` pairs, preserving both source and image values when their sizes match. The size prefilter still avoids hashing unrelated repository files. Added a regression that presents a tracked source copy with equal-size, different-hash image metadata.
**Status:** verified

### WR-03: Malformed citation values pass literal validation

**Files modified:** `tools/outside_program.py`, `tests/test_outside_program.py`
**Applied fix:** Citations must be a non-empty string or a non-empty list containing only non-empty strings. Added controls for non-text values, empty lists, whitespace strings, and mixed-type lists.
**Status:** verified

## Previously Fixed Review Findings

- `ab32aa3`: pinned reads use source and text-image caps appropriate to each artifact; a large text-image regression covers the larger limit.
- `0aecf03`: interleave mode derives its guard from the requested budget and optional reset.
- Earlier review rounds also fixed malformed expected literals, record/literal metadata mismatches, visible-formula validation, replay serial-rate comparison, pinned tool hashes, and sweep overflow bounds. The final standard-depth review rechecked these changes across the original 41-file scope.

## Descriptor Handoff Follow-Up

An independent follow-up review initially found three warnings in the new handoff: the consumer test used POSIX-only descriptor syntax on Windows, the runner handoff contract did not launch a real child, and the consumer fixture reader did not cap metadata before reading. All three were fixed:

- The POSIX path uses `/dev/fd` with an inherited descriptor; the consumer and runner use private temporary image files on Windows. Native Windows runner execution remains unqualified because the shared process helper has POSIX-oriented pipe polling and cleanup.
- The contract now launches a synthetic child that replaces `text.bin` before opening the runner's image argument and confirms the received digest matches the pinned bytes.
- The retained consumer image is opened without following links where supported, checked as a regular file, size-limited to 65,536 bytes plus one byte for the EOF check, and hash-verified.

The independent re-review of all four changed source/test files found no remaining issues.

## Verification

The final checks against this handoff implementation passed: portable 36/36, Release 50/50, and Clang sanitizer 50/50. The targeted outside-program contract, admission, run, and consumer suites passed; the independent vector lane verified 63 forms with 21,041 admitted, 10,459 excluded, zero unjudged, and 3/3 rejection controls. The full 41-file phase review was clean, and the four-file follow-up review was clean after the fixes above.

The final standalone vector run also passed: 63 forms, 21,041 admitted, 10,459 excluded, zero unjudged, and 3/3 controls rejected. No required-control output changed, so `tests/required-controls.json` and its ledger pins remain unchanged.

The existing user edit to `.planning/config.json` remains unstaged. Temporary review snapshots were removed.

---
*Fixed: 2026-12-03*
*Iteration: 5*
