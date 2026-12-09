---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
fixed_at: 2026-12-05T00:00:00Z
review_path: .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-REVIEW.md
iteration: 1
findings_in_scope: 4
fixed: 3
skipped: 1
status: partial
---

# Phase 23: Code Review Fix Report

**Summary:** 3 fixed, 1 declined by the orchestrator. No file under `src/` or `include/` changed
(`git diff --quiet 96bedb7 -- src include` is clean). Core total stays 2,956.

## Fixed Issues

### WR-01: exact timer-equality check had no negative control

**Commit:** 9ef28f4
**Files:** `tools/video_guest.py`, `tests/required-controls.json`, `tools/verification.py`, `docs/compiled-guest.md`
**Applied fix:** new `wrong-divisor` control (divisor 4 instead of 16) expects exit 85 and prefix `timer_mismatch`, in the
installed and relocated lanes. Contract line is now `controls=10/10`; two CONTROL lines and the pass line were updated in the
ledger and a pin element was appended (609 entries). No suite added, inventory counts unchanged. The consumer source is
untouched (the divisor already arrives as an argument).

### WR-02: frame-rate window in a public fixture

**Commit:** ceae2e2
**Files:** `tests/fixtures/sh4/video_literals.json`, `tests/fixtures/sh4/compiled_video.json`, `tools/video_guest.py`,
`docs/compiled-guest.md`, `tests/test_evidence_contract.py`, `tests/required-controls.json`, `tools/verification.py`
**Applied fix:** the band is now a one percent window around the model frame length (858 x 525 pixel clocks at the declared
clock ratio, 3,336,667 retired): 3,303,300 to 3,370,034, tagged declared-simplification and community-nominal, not measured.
No Hz figure and no `divisor_window`. `timing()` re-derives the window with integer arithmetic; the reviewed record timing and
the doc sentence follow. The consumer still receives the band as arguments (cross-check stays independent of 27 and 200); the
wrong-band control (625/525 scaling) still excludes the observed differences. The evidence contract now scans the two video
fixtures for frame-rate figures with a planted control (public controls 4/4, ledger pass line and pin updated).
**Note (declined extension):** `tests/fixtures/sh4/holly_literals.json` still holds two older mentions: a negated `59.94 Hz`
entry in its `not_claimed` list (pinned by `tests/test_holly_metadata.py`) and a quoted source anchor. They are outside the
video fixtures, were not part of this finding, and removing them would move the Holly provenance pins, so the new scan is
limited to the video fixtures. The orchestrator may want a separate decision.

### WR-03: accepted side of the running display-control guard unpinned

**Commit:** dd03ded
**Files:** `tests/test_holly_state.c`, `tests/fixtures/sh4/holly_stops.json`, `tests/fixtures/sh4/holly_mutants.json`,
`tests/test_holly_metadata.py`, `tests/test_holly_mutation_lane.py`, `docs/verification.md`, `tests/required-controls.json`,
`tools/verification.py`
**Applied fix:** two accept rows (`clock-bit-kept-running`: bit 23 kept, other bits changed; `clock-word-rewritten-running`:
identical value) in the stops group, mirrored in the stop table JSON and the required-row list. New retained mutant
`clock-change-any-bit` (drops the bit mask in the `write_bus` guard) is killed by group stops, case `clock-bit-kept-running`.
Stops group prints 1,108 checks (was 1,086); the lane kills 32 of 32 (`EXPECTED_MUTANTS` and `EXPECTED_RETAINED` 32); docs and
ledger follow. No guest words were added, so the assembler crosscheck needed no rerun.

## Skipped Issues

### IN-01: redundant `h->running == 0U` conjunct

**File:** `src/db_holly.c:81`
**Reason:** declined by the orchestrator. The conjunct is redundant but harmless, and removing it is a Core edit that moves a
pinned anchor.
**Original issue:** the conjunct cannot change the outcome because `running` implies bit 23 set.

## Verification

All runs were on Release in the main checkout (no worktree), `build-p23`, background:

- `ctest --test-dir build-p23 -C Release --parallel 2`: 51/51 portable tests passed.
- Holly mutation lane: passed, killed=32/32 self-controls=8/8.
- `holly_state` under the sanitizer build `build-p23-san`: passed.
- `python3 -I tests/test_evidence_contract.py`: ledger 16/16, public 4/4, public-files clean.
- `python3 -I tests/test_core_bound.py`: lines=2956 stop=3500.
- Local tier with the `build-phase9` toolchain (video guest rebuilt in `build-phase23`): `video_guest_admission` 12/12 and
  `video_guest_contract` 10/10.

---

_Fixed: 2026-12-05_
_Fixer: Claude (gsd-code-fixer)_
_Iteration: 1_
