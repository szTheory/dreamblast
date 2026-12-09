---
phase: 05-guest-framebuffer-journey
plan: "02"
subsystem: scene-framebuffer
tags: [C17, SH-4, PVR, RGB565, framebuffer, fixture-provenance, API-revision-4]
dependency-graph:
  requires: [05-01 scene profile, public snapshot API, finalized original guest]
  provides: [bounded fixture encoder, reviewed scene admission record, required provenance suite, revision-4 public documentation]
  affects: [future scene fixtures, local qualification, installed API consumers]
tech-stack:
  added: []
  patterns: [standard-library bounded word-array encoder, canonical source/rights/oracle admission, generated binary through public scene API]
key-files:
  created: [tools/encode_scene_fixture.py, tests/test_scene_fixture.py, tests/fixtures/sh4/scene_framebuffer.json]
  modified: [CMakeLists.txt, tests/required-suites.json, tests/test_scene_framebuffer.c, README.md, docs/verification.md]
decisions:
  - Only the two reviewed original scene word arrays are encodable; no compiler or cross-toolchain is used.
  - Source, word data and generated binary have local-use authorization; redistribution stays not authorized pending an owner decision.
  - Pixel colors, positions, work waypoints and source revisions are pinned from independent listing arithmetic and public source references, not emulator output.
  - Scene output remains a bounded raw snapshot with no hardware timing or VBlank qualification.
  - Commits were made on the existing local agent branch to satisfy runtime branch safety; project branching strategy was not changed.
metrics:
  duration: 21min
  completed: 2026-11-10
status: complete
actuals:
  tokens: 9622
  tasks: 2
  commits: 2
commits: 2
plan_head_before: ed356c41d4b6a78d00b78ac41d40e7a803c2ab80
plan_head_after: 64d9022dee05a9a3b2987f3ce3e5063a49a7a092
requirements-completed: [RIGHTS-02, API-03, PROFILE-02, VIDEO-01, CPU-04]
---

# Phase 5 Plan 2: Scene Fixture Admission and Documentation

**The exact original two-page scene guest is reproducible, rights-pinned and required to pass the public framebuffer snapshot oracle.**

## Accomplishments

- Added a Python 3.9+ standard-library encoder bounded to the two named original arrays, strict four-digit words, 32,768 words and 65,536 bytes.
- Added a pinned manifest for source/encoder/recipe/cases, scene profile, PVR values, independently derived pixels/work/revisions and separate item-level local-use and redistribution status.
- Registered scene_provenance while retaining all eight previous required suites. It runs the generated binary through the real scene executable and checks source, recipe, encoding, expectation, rights and argument tampering.
- Extended the tracer’s mutation control so a generated guest fails specifically at the original pixel expectation, passes a separate literal 0x7e57 expectation, and the native comparison confirms exactly one changed pixel.
- Updated README and verification docs for API revision 4, the unchanged 256-byte diagnostic profile, scene map and image cap, snapshot ownership/refusals, reset/replacement behavior, suite commands and local limits. The v0.1 measurement is identified as a historical diagnostic baseline.

## Execution Evidence

- **RED:** The first provenance run failed because the scene manifest did not exist. While wiring the mutant path, the generated binary initially stopped at an earlier hardcoded VRAM assertion; the tracer was adjusted to reach the independent pixel oracle.
- **Focused GREEN:** Release build and guest_semantics, scene_framebuffer, cpu_provenance and scene_provenance passed. The original generated guest passed both page snapshots. Wrong expectation and mutated sentinel controls failed with the exact pixel mismatch; the separately literal mutated expectation passed.
- **Release:** sh scripts/check.sh passed all nine required suites with fresh executed JUnit evidence. The check took 7.75 seconds; installed_consumer was the slowest suite at 4.33 seconds.
- **Clang Debug ASan/UBSan:** DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON passed all nine required suites with fresh evidence. The check took 10.72 seconds. CMake recorded Debug, AppleClang 21.0.0.21000101 and sanitizers ON; compile/link and exported installed-target sanitizer flags were present. installed_consumer passed.
- The original scene data and generated binary are local-use authorized only. KallistiOS supplies software-path evidence for the selected register tuple; no manufacturer PVR specification, hardware run, timing, VBlank or redistribution permission is claimed.
- Both canonical checks ran sequentially. Installed-consumer setup remained the longest Release stage; no cache, dependency or parallel test work was added.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 2 - Missing critical test functionality] Route generated sentinel mutations through the pixel oracle**
- **Found during:** Task 1
- **Issue:** The existing scene test asserted the original sentinel byte before copying the framebuffer, so a mutated generated guest failed before the required semantic oracle.
- **Fix:** Added a literal mutated-expectation option and checked the original/mutated snapshots differ at exactly one pixel.
- **Files modified:** tests/test_scene_framebuffer.c, tests/test_scene_fixture.py
- **Commit:** 30a64dc

## Deferred Issues

None. This slice does not qualify hardware timing, a complete PVR, firmware, input, audio, host presentation or redistribution.

## Self-Check: PASSED

The summary exists, both task commits are ancestors of HEAD, and the persisted plan ledger measures two commits from the recorded baseline.
