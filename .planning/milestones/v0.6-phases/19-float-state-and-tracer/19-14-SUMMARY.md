---
phase: 19-float-state-and-tracer
plan: "14"
subsystem: float-guest-consumer
tags: [consumer, installed-sdk, relocated-sdk, float-guest, package-test]
requires: ["19-04", "19-13"]
provides:
  - "tests/consumer/float.c: literal-only public-API oracle (db_read_memory results, 320 x 240 frame) with wrong-ulp and wrong-rounding modes"
  - "tests/test_package.py: fourth guest manifest (13 arguments, --float-manifest); 5, 7, 9 and 11 argument shapes unchanged"
  - "DREAMBLAST_FLOAT_MANIFEST cache variable, full tier only"
  - "float guest fixture source hash list includes the consumer; guest rebuilt and re-admitted, image unchanged"
affects: [19-15, 19-16]
key-files:
  created: [tests/consumer/float.c]
  modified: [tests/consumer/CMakeLists.txt, tests/test_package.py, CMakeLists.txt, tests/fixtures/sh4/compiled_float.json, tools/float_guest.py]
key-decisions:
  - "The consumer reads the image through freopen on stdin so the no-file-read grep (no fopen) stays meaningful; it opens no literals file or fixture"
  - "Two-phase guest only (rounding_phases 2); the one-phase fallback is not implemented because it was not reported"
  - "wrong-ulp flips the last bit of nearest subtract; wrong-rounding makes the nearest add expect the toward-zero value"
requirements-completed: [GUEST-01]
actuals:
  tokens: 9000
  tasks: 2
  commits: 2
plan_head_before: 63525e0e940549b3af1d54247ccacb369c0bd4af
plan_head_after: c20733d53de64c2ad5fc77b393188c0a07247ccc
status: complete
completed: 2026-12-05
---

# Phase 19 Plan 14: Float guest consumer Summary

An independent public-SDK consumer with hand-written literals runs the admitted float guest through the installed and the relocated SDK and matches six result bit patterns (nearest and toward-zero, including the two values where the modes differ) and every pixel of the four-tile frame.

## Verdict lines (verbatim)

```
JOURNEY float installed: float guest results and four tiles equal the literals pixel by pixel; wrong-ulp and wrong-rounding each failed with semantic_mismatch
JOURNEY float relocated: float guest results and four tiles equal the literals pixel by pixel; wrong-ulp and wrong-rounding each failed with semantic_mismatch
PASS: installed_consumer fresh/relocated lifecycle and both identity controls executed
```

## Tasks

1. Consumer (commit 1bc599e): float.c and the float-consumer target in the consumer recipe. The target exists only in the consumer build (not the main build), so the plan's `cmake --build build --target float-consumer` verify has no target there; it was checked by a strict-warning syntax compile and by the real installed and relocated builds.
2. Package plumbing (commit c20733d): 13-argument shape, CMake cache variable, fixture source list, float report validator.

## Fixture refresh

Fixture source list gained tests/consumer/float.c (sha 13dbc405...). Guest rebuilt and re-admitted; image 368 bytes, sha256 79e9f4b5...cf18 unchanged. The manifest recipe hash moved because tools/float_guest.py changed.

## Results

- installed_consumer: passed with four guests (installed and relocated).
- test_float_guest provenance (8 controls) and admission: passed.
- ctest float, provenance and guest groups: 17 of 17 passed.
- test_evidence_contract public group: passed.
- No change to src, include or tools/sh4-toolchain.json.

## Deviations from Plan

**1. [Rule 3 - Blocking] tools/float_guest.py edited (not in the plan's file list)**
- Its SOURCES tuple must list the consumer for the fixture hash list to be admitted, and the package test needs a report validator like the paced one (validate_report, OBSERVATIONS).
- Commit c20733d.

**2. Verify command for the consumer target** cannot run against the main build tree (see Tasks); covered as stated above.

## Known Stubs

None.

## Self-Check: PASSED

Files tests/consumer/float.c, the summary and commits 1bc599e and c20733d exist.
