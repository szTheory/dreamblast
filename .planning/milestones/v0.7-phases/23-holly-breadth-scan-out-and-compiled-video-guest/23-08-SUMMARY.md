---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
plan: "08"
subsystem: api
tags: [api-revision, header, video-profile, rgb555, pins]
status: complete

requires:
  - phase: 23-holly-breadth-scan-out-and-compiled-video-guest
    provides: 23-07 live checks that follow the header revision
provides:
  - API revision 7 (additive) - DB_PIXEL_FORMAT_RGB555_LE = 2, DB_FRAME_MAX_BYTES 614400, public DB_VIDEO_PROFILE_ID
  - recorded drop-rule decision (keep) with the measured projection
  - classified revision audit (209 rows) and stale native evidence statement
affects: [23-09 row table and VGA scan-out]

key-files:
  created:
    - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-08-REVISION-AUDIT.md
  modified:
    - include/dreamblast/dreamblast.h
    - src/db_internal.h
    - tests/test_api.c
    - tests/consumer/main.c
    - tests/host-consumer/scene_contract.c
    - tests/host-consumer/CMakeLists.txt
    - tests/fixtures/sh4/float_pins.json
    - tests/test_float_pins.py
    - tools/macos/SceneHost.m
    - docs/verification.md
    - docs/compiled-guest.md
    - README.md
    - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-LINE-CHECKS.md

key-decisions:
  - "Drop rule: SCANOUT PROJECTION total=2962 limit=3150 decision=keep; the above-3,040 clause cannot fire under the 3,010 stage cap"
  - "Live-check controls plant header revision + 1 rather than a literal 7"

requirements-completed: [VID-01, VID-03]
duration: ~35 min
completed: 2026-12-05
actuals:
  tokens: 45000
  tasks: 3
  commits: 3
plan_head_before: 509718d
plan_head_after: f6edf08
---

# Phase 23 Plan 08: API revision 7 Summary

Additive API revision 7 (RGB555 format value, max-frame byte constant, public video profile id) with every static pin, the float-pin digest, the bound sentence and public text consistent, and a classified 209-row revision audit.

## Drop rule

`SCANOUT PROJECTION total=2962 limit=3150 decision=keep`, measured on a scratch copy holding the header edits and a drafted row table (struct, two rows, lookup). Base 2,945; header-only commit lands at 2,947 (live, recorded in the docs bound sentence). Limits were not raised.

## Commits

- be7e458 feat(23-08): header revision 7, static pins, digest, bound sentence, live-check controls
- 299724e docs(23-08): classified revision audit, stale native evidence statement
- f6edf08 docs(23-08): README and compiled-guest present-tense revision text

## Measured results

Portable ctest on Release (build-p23, excluding mutation_lane): 46/46 pass at the header commit and after the docs commits. `test_float_pins.py --group all --stage auto`, `test_core_bound.py` (2,947 lines), `test_evidence_contract.py` and the audit completeness gate all pass.

## Line record

Core 2,947 (src + include). p23-stops record unchanged (2,945 within 3,010); p23-scanout and p23-final limits 3,150 untouched.

## Deviations from Plan

**1. [Rule 1 - Bug] 23-07 live-check controls hard-coded a planted revision 7**
- **Found during:** Task 1 (first ctest: 5 failures - harness, host_driver, scene_qualification, paced_host, interactive_host)
- **Issue:** the controls used literal 7 as the "other" revision, which collapses when the header itself is 7.
- **Fix:** they now plant header revision + 1 (and test_measure treats the header revision as the stale one). Tests only; no tool changes.
- **Files:** tests/test_harness.py, test_host_check.py, test_interactive_host.py, test_paced_host.py, test_scene_qualification.py, test_measure.py
- **Commit:** be7e458

**2. Task 2/3 commit split.** The docs/verification.md edits for both tasks landed in one commit (299724e); README and compiled-guest in f6edf08.

## Native evidence

SceneHost.m static asserts changed, so the host-input hashes moved; committed native evidence is marked stale in docs and its re-run is assigned to the final milestone qualification. No native host was launched.

## Known Stubs

None.

## Self-Check: PASSED

Commits be7e458, 299724e, f6edf08 exist; the audit file exists; ctest 46/46.
