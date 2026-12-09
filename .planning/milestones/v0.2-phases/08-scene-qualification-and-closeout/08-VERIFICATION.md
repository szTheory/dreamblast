---
phase: 08-scene-qualification-and-closeout
verified: 2026-11-10T20:46:23Z
status: passed
score: 6/6 must-haves verified
covered_files:
  - .github/workflows/check.yml
  - .planning/milestones/v0.2-phases/08-scene-qualification-and-closeout/08-01-PLAN.md
  - .planning/milestones/v0.2-phases/08-scene-qualification-and-closeout/08-01-SUMMARY.md
  - .planning/milestones/v0.2-phases/08-scene-qualification-and-closeout/08-02-PLAN.md
  - .planning/milestones/v0.2-phases/08-scene-qualification-and-closeout/08-02-SUMMARY.md
  - .planning/milestones/v0.2-phases/08-scene-qualification-and-closeout/08-EVIDENCE.md
  - .planning/milestones/v0.2-phases/08-scene-qualification-and-closeout/08-REVIEW.md
  - .planning/milestones/v0.2-phases/08-scene-qualification-and-closeout/08-UI-REVIEW.md
  - .planning/milestones/v0.2-phases/08-scene-qualification-and-closeout/08-VALIDATION.md
  - CMakeLists.txt
  - README.md
  - docs/verification.md
  - tests/host-consumer/scene_contract.c
  - tests/required-suites.json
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
covered_digest: "v4:sha256:37bdcb155ec207ea007283f23f8a97db07a2ee6664a9af1bb73d68c180fecf63"
behavior_unverified: 0
overrides_applied: 0
decision_coverage:
  honored: 12
  total: 12
  not_honored: []
---

# Phase 8: Scene Qualification and Closeout Verification Report

**Phase Goal:** As a project owner, I want to run automated scene qualification and inspect artifact-bound measurements, so that I can judge the delivered interaction and its remaining hardware and adopter limits.
**Verified:** 2026-11-10T20:46:23Z
**Status:** passed
**Re-verification:** No — initial Phase 8 verification

## User Flow Coverage

User story: “As a project owner, I want to run automated scene qualification and inspect artifact-bound measurements, so that I can judge the delivered interaction and its remaining hardware and adopter limits.” The canonical user-story validator accepts the goal.

| Step | Expected | Evidence | Status |
|---|---|---|---|
| Run scene qualification | One bounded command produces a fresh guest replay and real native host observations. | Release `--stage all` and Debug `--stage package` reports bind passing canonical checks and scene records to fresh run IDs. | ✓ |
| Inspect measurements | Guest work, raw A/V, host callback, time, memory, and check costs remain distinguishable. | The two records separate retired work, sample frames/bytes, snapshots, callback totals, native monotonic time, self-test RSS, and stage timing. | ✓ |
| Judge interaction and limits | Required host and guest paths are observable, while unavailable and unqualified areas remain explicit. | Native responder, drawing and callback checks pass; capture is unavailable without a prompt, loopback was not attempted, and docs name remaining hardware/playable limits and current LibFuturo fit. | ✓ |

## Goal Achievement

### Observable Truths

| # | Truth | Status | Evidence |
|---:|---|---|---|
| 1 | A fresh fixed public-API replay and real host input, drawing, and audio callback observations qualify the delivered scene; optional capture is reported separately. | ✓ VERIFIED | Release run `255c6447a60f43b48eda542ac37c5626` and Debug run `c4f8cf36866340e2afdaa5e6494df577` each have a passing scene record. Each native report has successful AppKit event, production draw, guest pixel, Audio Queue callback, and PCM-consumption observations. Both capture checkpoints are `unavailable/screen_capture_access_denied`, not passes. |
| 2 | Wrong pixel/sample, absent input response, blank/missing output, timeout, identity, missing-artifact, and harness-failure controls cannot qualify a broken scene or harness. | ✓ VERIFIED | Both profiles pass the 14 required portable suites, including the host-driver and scene-qualification contracts. Their run records have 18/18 package/native observations and exact named semantic failures for wrong pixel/sample, absent input, blank output, and missing output; stale/foreign identity and fixture controls retain distinct reasons. The bounded-driver guard suite covers timeout, artifact, and harness failure refusals. |
| 3 | Canonical checks retain recurring coverage; native CI is focused, opt-in, distinguishable from local results, and informed by measured cost. | ✓ VERIFIED | `tests/required-suites.json` exactly matches all 14 executed JUnit cases in both profiles, with 0 failures/errors/skips. The workflow requires both the default-false `run_native_host` input and `DREAMBLAST_NATIVE_CI_ENABLED`, uses pinned checkout/read-only permissions, and invokes the aggregate once. No hosted run is claimed. Local critical-path measurements are documented; proven Core identity is reused instead of rebuilding it. |
| 4 | The qualification record binds exact artifacts and separate units, and documents remaining hardware/playable gaps and delivered-interface LibFuturo fit without adoption or release claims. | ✓ VERIFIED | Each report has a stable 46-file source manifest with 0 current-tree hash mismatches and matching guest/Core/package/host identities. Work, samples, snapshots, callback totals, host time, actual-process RSS, and check stages are separate fields. `docs/verification.md` states the non-fit and the remaining retail-boot, hardware-accuracy, audio, and media gaps. |
| 5 | The approved native window and inherited interface remain unchanged; no new capture UI or status was added. | ✓ VERIFIED | Independent UI review reports the Phase 8 source change is instrumentation only and preserves all 16 inherited UI considerations; the review scores 24/24. |
| 6 | Independent review and retained Phase 5–7 regression evidence are complete, with milestone archive/tag ownership kept at the parent gate. | ✓ VERIFIED | Phase 8 code review is clean. Dated retained-regression notes and refreshed GSD fingerprints now cover Phases 5, 6, and 7. Local v0.2 audit/archive/tag remain explicitly parent-owned after this verification. |

**Score:** 6/6 must-haves verified (0 present, behavior-unverified)

### Required Artifacts

| Artifact | Expected | Status | Details |
|---|---|---|---|
| `tools/check_host.py` | Bounded native/package/qualification pipeline | ✓ VERIFIED | Substantive driver validates fresh canonical evidence, package identity, replay outputs, native observations, negative controls, artifact freshness, and record output. |
| `tests/host-consumer/scene_contract.c` | Independent fixed public-API replay | ✓ VERIFIED | Produces bounded raw framebuffer/PCM evidence and checks literal neutral/pressed semantics, work, ownership, and reset. |
| `tests/test_scene_qualification.py` | GUI-free record/workflow guards | ✓ VERIFIED | Required portable suite verifies record refusal cases, capture outcomes, workflow gates, and inventory wiring. |
| `tests/required-suites.json` and `CMakeLists.txt` | Exact recurring 14-suite inventory | ✓ VERIFIED | Both current JUnit files contain exactly the unique required names, with no skipped or failed cases. |
| `tools/macos/host_selftest.m` and `tools/macos/CMakeLists.txt` | Real native seams and private optional capture | ✓ VERIFIED | Native report records responder, production drawing, and actual Audio Queue callback; ScreenCaptureKit is linked only to the self-test target. |
| `.github/workflows/check.yml` | Focused manual native CI definition | ✓ VERIFIED | Separate default-false manual input and repository-variable gate; pinned checkout, read-only token, no upload route, one aggregate invocation. |
| `README.md`, `docs/verification.md`, `08-EVIDENCE.md` | Reproducible scope and artifact-bound evidence | ✓ VERIFIED | Current local reports, measurements, capture/loopback limits, hardware gaps, and LibFuturo assessment are documented. |

## Key Link Verification

| From | To | Via | Status | Details |
|---|---|---|---|---|
| `tools/check_host.py` | `tools/check.py` | Driver invokes `scripts/check.sh`, which execs `tools/check.py`; current child report/JUnit identities are captured. | ✓ WIRED | Current Release and Debug child report/JUnit hashes match both the outer driver and the files on disk. |
| `tests/host-consumer/scene_contract.c` | `tools/check_host.py` | Driver builds and runs installed/relocated consumers, then reads fresh replay metadata and raw outputs. | ✓ WIRED | Both current report records contain matching replay consumer, output digests, and scene identity. |
| `tools/macos/host_selftest.m` | `tools/macos/SceneHost.m` | Same self-test target compiles production host plus self-test seams. | ✓ WIRED | CMake target and native reports confirm queued input, production drawing, and real audio callback execution. |
| `CMakeLists.txt` | `tests/required-suites.json` | Canonical checker compares the enabled CTest inventory to the required manifest. | ✓ WIRED | Both current profile inventories exactly match the manifest and executed JUnit cases. |
| `.github/workflows/check.yml` | `tools/check_host.py` | Gated native job runs one aggregate command. | ✓ WIRED | The workflow contains one `--stage all` call behind both manual gates. |
| `tools/macos/host_selftest.m` | `tools/check_host.py` | Driver launches the app and validates its PID/executable-bound report. | ✓ WIRED | Both scene records bind successful native reports to their run IDs, PIDs, executable hashes, and bundle hashes. |
| `08-EVIDENCE.md` | `08-VALIDATION.md` | Final run evidence maps to criteria, requirements, and inherited UI truths. | ✓ WIRED | Validation matrix covers the evidence and all four roadmap criteria. |

## Data-Flow Trace (Level 4)

| Artifact | Data variable | Source | Produces real data | Status |
|---|---|---|---|---|
| `scene_contract.c` | Raw RGB565 snapshots and PCM spans | Guest-written VRAM/AICA state through public API calls | Yes; literal expected semantics and output digests pass in both profiles. | ✓ FLOWING |
| `SceneHost.m` / `host_selftest.m` | Presented guest pixels and callback-copied PCM | Immutable copied guest frame and bounded producer queue | Yes; production draw and callback observations pass. Capture bytes remain unavailable and are not substituted with the AppKit cache. | ✓ FLOWING |

## Behavioral Spot-Checks

| Behavior | Retained command | Result | Status |
|---|---|---|---|
| Release canonical + native qualification | `python3 -I tools/check_host.py --stage all --build-dir build` | Current report and scene record pass; exact source manifest, check/JUnit, and host artifacts match. | ✓ PASS |
| Debug ASan/UBSan canonical + native package | `python3 -I tools/check_host.py --stage package --build-dir build-sanitize --config Debug` | Current package record passes and binds the fresh sanitizer canonical report/JUnit. | ✓ PASS |
| Focused qualification guards | `python3 -I tests/test_scene_qualification.py` | Post-correction retained evidence records 21 focused guards passing; both final 14-suite profiles reran the required guard suites. | ✓ PASS |

These are existing recorded results. Verification did not launch native apps, request permissions, or rerun suites.

## Probe Execution

No phase-declared or conventional `probe-*.sh` file was found; not applicable.

## Test Quality Audit

| Test file | Linked requirements | Disabled | Expected values | Verdict |
|---|---|---:|---|---|
| `tests/host-consumer/scene_contract.c` | VERIFY-03, MEASURE-02 | 0 | Literal guest pixels, PCM, work, and snapshot expectations | PASS |
| `tests/test_host_check.py` | VERIFY-03, CI-02, MEASURE-02 | 0 | Driver refuses stale, missing, wrong-reason, timeout, and harness evidence | PASS |
| `tests/test_scene_qualification.py` | VERIFY-03, CI-02, MEASURE-02 | 0 | Record and policy negative controls; not generated from runtime output | PASS |
| `tools/macos/host_selftest.m` | VERIFY-03, MEASURE-02 | 0 | Real host seams and independent semantic checks | PASS |

No disabled requirement test or circular expected-output generation was found. The final two JUnit reports execute every required portable suite with no failures or skips.

## Requirements Coverage

| Requirement | Source plans | Status | Evidence |
|---|---|---|---|
| VERIFY-03 | 08-01, 08-02 | ✓ SATISFIED | Fresh public-API replay, native responder/drawing/callback observations, named negative controls, and separately unavailable capture. |
| CI-02 | 08-01, 08-02 | ✓ SATISFIED | Exact 14-suite canonical inventory plus a separate two-gate manual native job; no hosted result is claimed. |
| MEASURE-02 | 08-01, 08-02 | ✓ SATISFIED | Exact guest/core/host bindings and independent work, audio, snapshot, callback, time, RSS, and check-cost fields; hardware and adopter limits are explicit. |

All three Phase 8 requirement IDs are mapped to plans; no orphaned Phase 8 requirement is listed in `REQUIREMENTS.md`.

## Decision Coverage

The GSD gate found all 12 trackable CONTEXT decisions honored. This gate is non-blocking.

## Anti-Patterns Found

None in the Phase 8 changed implementation and documentation files. No unreferenced debt markers, placeholder outputs, empty implementations, or disabled requirement tests were found.

## Human Verification Required

None. Required guest and host observations are automated. Actual-window capture is explicitly unavailable because access was denied without prompting; optional audio loopback was not attempted. Neither is claimed as a pass or as an audible/hardware result.

## Gaps Summary

No Phase 8 goal gap remains. The native scene qualification is local evidence only; hosted CI, own-window capture pixels, audio audibility, retail Dreamcast playability, hardware accuracy, publication, and LibFuturo adoption are not claimed. The independent security ledger currently has its final evidence-mapping item pending parent closure; the final reports and retained-regression fingerprints required for that closure are now recorded. The parent owns the separate local audit/archive/tag gate.

---

_Verified: 2026-11-10T20:46:23Z_  
_Verifier: the agent (gsd-verifier)_
