---
phase: 19-float-state-and-tracer
plan: "13"
subsystem: float-vector-lane-closure
tags: [vectors, closure, synthetic-contract, inventory, control-ledger]
requires: ["19-12"]
provides:
  - "judge --lane float --closure: refuses pending files, refused files judged, a composition other than 49 + 6 + 11"
  - "portable ctest float_vector_contract (23 counted controls, synthetic corpus in a temporary directory)"
  - "local-toolchain ctest float_vectors (fails, never skips, on a missing corpus or harness)"
  - "inventory of 56 suites (41 portable, 15 local-toolchain); control ledger 374 entries with its pin"
  - "scripts/check-vectors.sh judging both lanes, fetching float files only when one is missing"
affects: [19-14]
key-files:
  created:
    - tests/test_float_vectors.py
  modified:
    - tools/vectors.py
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/required-controls.json
    - tools/verification.py
    - docs/verification.md
    - scripts/check-vectors.sh
    - tests/test_scene_qualification.py
    - .planning/phases/19-float-state-and-tracer/19-LANE-RESULT.md
key-decisions:
  - "Closure sums are read from the ledger and manifest and compared with the pinned composition: 36 judged + 13 refused-by-design = 49; 49 + 6 pins + 11 excluded = 66"
  - "The committed float ledger already had pending=0 after plan 19-11, so it was not edited"
requirements-completed: [FVEC-01]
duration: 55 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: db77e278fae830987ff49b2c5ba6e07e98e600d5
plan_head_after: f182a095d520cb0bb02d8d950a8086a5ad5dde7d
actuals:
  tokens: 45000
  tasks: 2
  commits: 3
---

# Phase 19 Plan 13: Float lane closure Summary

The float vector lane is closed and registered: one closure run hash-checks all 55 pinned files, judges 36 files and 1121 admitted records, and a synthetic contract proves the failure modes without any downloaded data.

## Results

- Closure line: `CLOSURE composition judged=36 refused_by_design=13 lane_files=49 refused_form_pins=6 excluded_double_precision=11 total=66`; run line `PASS: float_vectors files=36 admitted=1121 excluded=16879 pending=0 refused=13 controls=5/5 rejected`. Sums match the plan (J + D = 49, 49 + 6 + 11 = 66).
- Tool: `check_float_closure` and `--closure`; `judge_float_corpus` gained `forms`, `control_forms`, `closure` and `expected` parameters (defaults keep the lane unchanged); `check_float_ledger` gained `forms`.
- Contract: `PASS: float_vector_contract controls=23`. Controls: missing, altered and truncated judged file; missing and altered refused-form pin; manifests with 48 and 50 judged entries; pin lists of 5 and 7; ledger count off by one (judge and static); unused rule; rule order; refused file and refused pin listed as judged; refused file without reason; pending at closure; composition sum; unlisted word; one-ulp-wrong result; wrong register; wrong FPSCR; judged pattern refused. The integer synthetic output hash is pinned and equals the hash produced by the tool as it stood before the float lane existed.
- Integer lane: judge output hash equals build-vectors/integer-judge.sha256; integer synthetic contract 77/77.
- Inventory: 56 suites, 41 portable and 15 local-toolchain (computed, equal to the planned sentence now in the docs); control ledger 344 to 374 entries, pin appended.
- Verification: portable and full builds in separate directories, targeted ctest 8 of 8 and 5 of 5; `scripts/check.sh` passes 56 of 56 (50 s wall clock). Public evidence group and tier contract pass.
- Closure section appended to 19-LANE-RESULT.md. Claim limit stated: agreement with an emulator-generated subset, never hardware accuracy. Open rules shown: FLUSH-RULE (OPEN), CAUSE-CLEAR deviation.
- No change under src or include, so no regression sweep was due.

CLOSURE VERDICT: PASSED

## Deviations from Plan

**1. [Rule 3 - Blocking] tests/test_scene_qualification.py mirrors the inventory.** The first full check failed in scene_qualification_contract because that test pins the required, portable and local sets and their sizes (40 and 14). Updated to include the two new suites and sizes 41 and 15. Commit 6750b51.

**2. [Plan wording] Ledger not edited.** The plan lists vector_float_ledger.json, but plan 19-11 had already left pending at 0 with 13 refused entries each carrying a reason; closure mode proves it, so no byte changed.

**3. Build directories inside the repository build tree.** core_bound enumerates tracked files from the current directory, so the portable and full builds ran under the ignored build directory rather than the scratch area.

## Known Stubs

None.

## Self-Check: PASSED

Files found: tests/test_float_vectors.py, 19-LANE-RESULT.md closure section. Commits 795fb05, 6750b51, f182a09 are ancestors of HEAD.
