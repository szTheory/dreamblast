---
phase: 07-native-scene-host
verified: 2026-11-10T20:44:25Z
status: passed
score: 8/8 must-haves verified
covered_files:
  - .planning/milestones/v0.2-phases/07-native-scene-host/07-01-PLAN.md
  - .planning/milestones/v0.2-phases/07-native-scene-host/07-01-SUMMARY.md
  - .planning/milestones/v0.2-phases/07-native-scene-host/07-02-PLAN.md
  - .planning/milestones/v0.2-phases/07-native-scene-host/07-02-SUMMARY.md
  - .planning/milestones/v0.2-phases/07-native-scene-host/07-EVIDENCE.md
  - .planning/milestones/v0.2-phases/07-native-scene-host/07-REVIEW-FIXES.md
  - .planning/milestones/v0.2-phases/07-native-scene-host/07-REVIEW.md
  - .planning/milestones/v0.2-phases/07-native-scene-host/07-SECURITY.md
  - .planning/milestones/v0.2-phases/07-native-scene-host/07-PHASE8-REGRESSION-2026-11-10.md
  - .planning/milestones/v0.2-phases/07-native-scene-host/07-UI-REVIEW.md
  - .planning/milestones/v0.2-phases/07-native-scene-host/07-VALIDATION.md
  - README.md
  - docs/verification.md
  - tests/host-consumer/CMakeLists.txt
  - tests/host-consumer/scene_contract.c
  - tests/test_host_check.py
  - tests/test_scene_qualification.py
  - tools/check.py
  - tools/check_host.py
  - tools/macos/CMakeLists.txt
  - tools/macos/SceneHost.h
  - tools/macos/SceneHost.m
  - tools/macos/host_selftest.m
  - tools/measure.py
  - tools/verification.py
covered_digest: "v4:sha256:c53853aa745901ae1b60577d9b8e2b1c4b9f5822c4a0dbd21ced438659e3b7ef"
behavior_unverified: 0
overrides_applied: 0
decision_coverage:
  honored: 12
  total: 12
  not_honored: []
gaps:
re_verification:
  previous_status: gaps_found
  previous_score: 7/8
  gaps_closed:
    - "Release and Debug retained checks pass, and affected earlier verification fingerprints are refreshed from current evidence."
  gaps_remaining: []
  regressions: []
---

# Phase 7: Native Scene Host Verification Report

**Phase Goal:** As a local user, I want to control the original scene in a native macOS window with queued audio, so that I can experience guest output through a usable host.
**Verified:** 2026-11-10T20:44:25Z
**Status:** passed
**Re-verification:** Yes — after retained-regression fingerprint closure

## User Flow Coverage

User story: “As a local user, I want to control the original scene in a native macOS window with queued audio, so that I can experience guest output through a usable host.” The canonical user-story validator accepts the goal.

| Step | Expected | Evidence | Status |
|---|---|---|---|
| Open the app | The admitted local guest opens in a native AppKit window. | Final Release run includes default-bundle launch; the native self-test reported a visible, active, key window. | ✓ |
| Press and release Space | Ordinary window events change guest controller state and guest-produced output. | AppKit queue, guest RGB565, and production draw observations passed; independent neutral/pressed expectations are 1597/2698 instructions and green/red tiles. | ✓ |
| Observe queued audio | The real Audio Queue callback consumes guest PCM from bounded storage. | Callback entered/exited and the independent ±2048 periodic PCM oracle passed. This establishes callback consumption, not audibility. | ✓ |
| Reset and close | R and Reset recover the scene; close disposes the queue before releasing machine/storage. | Both reset paths passed (four transactions); synchronous disposal passed with balanced callback lifetime. | ✓ |

## Goal Achievement

### Observable Truths

| # | Truth | Status | Evidence |
|---:|---|---|---|
| 1 | A local AppKit host presents guest pixels and supports ordinary Space input, reset, and clean close. | ✓ VERIFIED | Real NSApplication event queue, guest RGB565 oracle, production drawRect cache, reset, and close observations passed in both final native reports. |
| 2 | The approved window layout, key map, status, focus, accessibility, and recovery states are usable. | ✓ VERIFIED | Native assertions cover geometry, labels, focus loss/recovery, queued Tab/Space Reset, and bounded statuses; independent UI review scored 24/24. |
| 3 | Drawing uses an immutable guest snapshot, clears stale output, and does not run the machine on redraw. | ✓ VERIFIED | Production view-cache pixel checks and host self-tests cover replacement, missing/error output, redraw, and unchanged guest work. |
| 4 | Audio Queue consumes bounded core PCM; underrun/overflow and disposal rules avoid machine calls from the callback. | ✓ VERIFIED | Real system callback consumed oracle-matched guest PCM; ring loss, callback error, lock-free storage, and synchronous disposal checks passed. No audibility/device-output claim is made. |
| 5 | Host pacing and audio advancement stay bounded and separate from Dreamcast timing. | ✓ VERIFIED | Host code caps CPU/audio catch-up and discards excess scheduling debt; the focused native checks cover loss and reset without extra machine advancement. |
| 6 | A fresh installed/relocated public SDK consumer exercises scene APIs and rejects stale/foreign identity; Core exports remain C-only. | ✓ VERIFIED | Installed and relocated consumers passed with original prefix hidden; stale metadata failed at identity validation, foreign archive linked then failed with exact runtime identity; imported Core dependencies were empty. |
| 7 | Native evidence is fresh and bound to source, core/archive, host, app, and guest. | ✓ VERIFIED | Release run 59f742c7fed4423597e0748c1c1cd3a4 and Debug run 9fcbe113554046ddb948ecfcebede736 each have 18 unique executed-pass observations. All 42 bound source hashes per report match the current tree; source, host, and guest before/after identities are stable. |
| 8 | Both retained 12-suite profiles pass and earlier Phase 5/6 verification fingerprints are refreshed. | ✓ VERIFIED | Release and Debug reports pass all 12 suites; dated regression notes and current GSD fingerprints are recorded in the Phase 5/6 verification reports. |

**Score:** 8/8 truths verified (0 present, behavior-unverified)

### Required Artifacts

| Artifact | Expected | Status | Details |
|---|---|---|---|
| tools/macos/CMakeLists.txt | Optional installed-SDK-only native app | ✓ VERIFIED | Separate C/Objective-C project; requires explicit package identity and checks empty Core link dependencies. |
| tools/macos/SceneHost.m | Production responder, drawing, producer, and queue lifecycle | ✓ VERIFIED | Substantive host implementation uses public scene calls, copied snapshots, bounded PCM ring, and synchronous queue disposal. |
| tools/macos/host_selftest.m | Independent native seam assertions | ✓ VERIFIED | Exercises queued AppKit input, production drawing, ring behavior, real Audio Queue callbacks, recovery, and close. |
| tools/check_host.py | Bounded installed/relocated evidence driver | ✓ VERIFIED | Fresh run IDs, exact identity controls, complete observation inventory, and before/after artifact binding. |
| tests/host-consumer/scene_contract.c | Independent revision-5 scene consumer | ✓ VERIFIED | Checks literal neutral/pressed pixels, PCM, copied ownership, reset, and identity. |
| tests/host-consumer/CMakeLists.txt | Relocated-only SDK import validation | ✓ VERIFIED | Enforces explicit prefix, imported paths/configuration, and no Core link dependencies. |
| tests/test_host_check.py | False-green driver controls | ✓ VERIFIED | The final focused run reports 12 passing driver tests; current source is bound by the final reports. |
| .planning/phases/07-native-scene-host/07-EVIDENCE.md | Portable retained evidence and limitations | ✓ VERIFIED | Contains final Release/Debug reports, exact identities, commands, and capture/audibility/rights limits. |

### Key Link Verification

| From | To | Via | Status | Details |
|---|---|---|---|---|
| tools/macos/CMakeLists.txt | Dreamblast::Core | Required installed package | WIRED | `find_package`, identity/prefix checks, and empty imported dependency property are enforced. |
| tools/macos/SceneHost.m | db_submit_input, db_run, db_copy_framebuffer, db_advance_audio | Main-thread host coordinator | WIRED | Host methods call the public API; the native semantic report confirms the resulting guest pixel and PCM paths. |
| tools/macos/host_selftest.m | tools/macos/SceneHost.m | Same executable and production seams | WIRED | CMake compiles the production host with the self-test; events, drawRect cache, and actual queue callbacks pass. |
| tools/check_host.py | tests/host-consumer/CMakeLists.txt | Copied consumer and relocated package | WIRED | Fresh consumer/host copies configure and run against installed and relocated prefixes with fallbacks disabled. |
| tests/host-consumer/scene_contract.c | Dreamblast::Core | Public revision-5 API and identity | WIRED | Independent C17 consumer links the imported target and executes the guest API contract. |
| tools/check_host.py | Run-scoped report.json | Fresh observation and artifact binding | WIRED | Reports are emitted under build/host-check/runs/<id>/report.json. The plan names a fixed build/evidence/host-check.json path; the implementation writes the stronger run-scoped report instead. |

### Data-Flow Trace

| Output | Source and flow | Real data | Status |
|---|---|---|---|
| Presented pixels | Guest stores/PVR state → db_copy_framebuffer → immutable CGImage → production drawRect | Exact guest RGB565 frame; neutral/pressed tile mutations are independently checked. | ✓ FLOWING |
| Audio callback | Guest AICA RAM/registers → db_advance_audio → preallocated scratch/SPSC ring → Audio Queue buffer | Literal periodic PCM is matched with its sample indices in the actual callback. | ✓ FLOWING |
| Controller state | Window responder → copied logical input → db_submit_input → guest Maple response | Ordinary queued Space down/up changes the guest-produced tile and audio path. | ✓ FLOWING |

### Behavioral Spot-Checks

| Behavior | Recorded command/evidence | Result | Status |
|---|---|---|---|
| Release portable profile | sh scripts/check.sh; build/evidence/check.json and ctest.xml | All 12 required suites executed, zero failures/skips. | ✓ PASS |
| Debug ASan/UBSan profile | DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON; sanitizer evidence reports | All 12 required suites executed, zero failures/skips. | ✓ PASS |
| Final Release native package journey | python3 -I tools/check_host.py --stage all --build-dir build; report 59f742c7fed4423597e0748c1c1cd3a4 | 18/18 unique observations passed, including relocation, identity negatives, AppKit, drawing, PCM callback, reset, and close. | ✓ PASS |
| Final Debug native package journey | python3 -I tools/check_host.py --stage package --build-dir build-sanitize --config Debug; report 9fcbe113554046ddb948ecfcebede736 | 18/18 unique observations passed with instrumented core/host; source and artifact identity remained stable. | ✓ PASS |
| Focused driver controls | python3 -I tests/test_host_check.py | 12 tests passed in the after-source run; no suite rerun was needed for this verification. | ✓ PASS |

### Test Quality Audit

| Test File | Linked requirements | Active | Skipped | Circular | Assertion strength | Verdict |
|---|---|---:|---:|---|---|---|
| tools/macos/host_selftest.m | HOST-01, HOST-02 | Yes | 0 | No | Behavioral/value; real OS seams plus independent pixel/PCM oracles | PASS |
| tests/host-consumer/scene_contract.c | PKG-02, HOST-01, HOST-02 | Yes | 0 | No | Behavioral/value; literal expectations and reset/ownership checks | PASS |
| tests/test_host_check.py | PKG-02, HOST-01, HOST-02 | Yes | 0 | No | Behavioral/value; rejects false-green, stale, missing, duplicate, and wrong-reason evidence | PASS |

The linked tests use independent expected pixels and PCM; no disabled requirement test or circular expected-output generator was identified.

### Decision Coverage

The GSD decision-coverage gate found 12/12 trackable CONTEXT decisions honored. This is non-blocking.

### Probe Execution

No phase-declared or conventional probe script was found; probe execution is not applicable.

### Requirements Coverage

| Requirement | Source plan | Description | Status | Evidence |
|---|---|---|---|---|
| HOST-01 | 07-01, 07-02 | Native guest pixels, window-scoped controls, key map/status/reset, clean close | ✓ SATISFIED | AppKit responder and production drawing observations; native control and close checks. |
| HOST-02 | 07-01, 07-02 | Bounded core PCM queue with explicit loss/shutdown rules and callback isolation | ✓ SATISFIED | Actual queue callback PCM oracle, ring/lifecycle assertions, no machine call in callback. |
| PKG-02 | 07-01, 07-02 | Fresh relocated public SDK consumer and C-only Core export | ✓ SATISFIED | Independent C17 consumers, stale/foreign controls, relocated build with hidden original prefix and empty Core dependencies. |

All Phase 7 requirement IDs map to a plan; no orphaned requirement was found.

### Anti-Patterns Found

None in the changed implementation and documentation files. No unresolved debt markers, placeholder stubs, empty implementations, or console-only implementations were found.

### Human Verification Required

None for the Phase 7 acceptance contract. The native test proves the AppKit window/event/drawing paths; a full-window screenshot, audible/device output, and hardware accuracy remain unqualified. Phase 8 separately reports actual-window capture availability and optional loopback.

### Gaps Summary

The native host, bounded audio path, relocated SDK consumer, and all three Phase 7 requirements are verified. The retained Release and Debug evidence also confirms the Phase 5 and Phase 6 criteria after the shared documentation changes; both prior verification reports now contain dated regression notes and refreshed fingerprints.

---

_Verified: 2026-11-10T18:11:46Z_
_Verifier: the agent (gsd-verifier)_
