---
phase: 28-visible-result-native-scene-host-and-pvr-test-card
fixed_at: 2026-12-10T19:58:26Z
review_path: .planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-REVIEW.md
iteration: 3
findings_in_scope: 1
fixed: 1
skipped: 0
status: all_fixed
---

# Phase 28: Code Review Fix Report

**Fixed at:** 2026-12-10T19:58:26Z
**Source review:** `.planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-REVIEW.md`
**Iteration:** 3

**Summary:**
- Findings in scope: 1 warning (`WR-15`)
- Fixed: 1
- Skipped: 0

Iteration 3 closes the single remaining warning from the iteration-3 review. The eleven Info findings (`IN-01` through `IN-12`, less `IN-08`) remain out of scope in `28-REVIEW.md` and were not touched.

The hard constraints hold after the fix: no `src/`, `include/` or `loader/` change; `DB_API_REVISION` stays 8; the interactive paths and `tools/check_host.py`'s admitted identity are unchanged; no native host source changed. No test was weakened and the existing fail-closed manifest checks (`WR-14`) are untouched.

## Fixed Issues

### WR-15: The report write in `finally` escapes as a traceback when the run directory is unavailable

**Files modified:** `tools/check_test_card_host.py`
**Commit:** `ff46f75`
**Applied fix:** Wrapped the terminal `common.write(run_dir / "report.json", report)` in `run()`'s `finally` block in `try/except OSError`. When the destination is unavailable the write failure is reported to stderr (`report write failed: ...`) and the structured result is still returned, so `main()` prints its `JSON` payload plus the `FAIL:` marker and exits non-zero instead of letting the `finally`-raised exception escape as a traceback. No other behaviour changed.

## Verification

Verification ran in the main checkout (`workflow.use_worktrees` is `false`), not an isolated worktree, so these commands are reproducible from this tree.

Both reproduced failure shapes now fail closed:

- **Shape 1 — regular file at `testcard-host-check/runs`:** `python3 -I tools/check_test_card_host.py --stage all --build-dir build-p28-wr15-shape1` printed the structured JSON with `status: "failed"`, `failure_category: "HARNESS_ERROR"`, then `FAIL: testcard native lane HARNESS_ERROR ...`, exited `1`, and wrote `report write failed: [Errno 20] Not a directory ...` to stderr. No traceback.
- **Shape 2 — unwritable (`chmod 555`) build directory:** the same invocation against `build-p28-wr15-shape2` printed the structured JSON (`status: "failed"`, `failure_category: "HARNESS_ERROR"`), then the `FAIL:` marker, exited `1`, and wrote `report write failed: [Errno 2] No such file or directory ...` to stderr. No traceback.

Regression re-runs:

- `python3 -I tests/test_pvr_test_card_fixture.py build-p28/db-pvr-testcard` — all 12 ledgered `CONTROL` lines plus `PASS: pvr_test_card_provenance` (exit 0).
- `python3 -I tests/test_pvr_test_card_contract.py build-p28/db-pvr-testcard` — all nine `CONTROL` lines plus `PASS: pvr_test_card_contract` (exit 0).
- `python3 -I tools/check_test_card_host.py --stage all --build-dir build-p28-testcard` (background) — `PASS: testcard native lane passed ...`, exit 0. The positive lane plus the `wrong-pixel` and `missing-output` controls all reported `PASS`, with `window_visible`, `eight_bar_pixels`, `sentinel_pixel`, `reset_replay`, `clean_close`, `capture_unavailable_with_reason`, `provider_frame_digest`, `wrong_expected_pixel_control` and `missing_output_control` observed.
- `python3 -I -c "import ast; ast.parse(open('tools/check_test_card_host.py').read())"` — parses cleanly.

The two scratch build directories created for the failure-shape reproduction were removed afterwards.

---

_Fixed: 2026-12-10T19:58:26Z_
_Fixer: Claude (gsd-code-fixer)_
_Iteration: 3_
