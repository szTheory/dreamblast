---
phase: 08-scene-qualification-and-closeout
plan: "02"
subsystem: testing
tags: [AppKit, ScreenCaptureKit, CI, artifact-evidence]
requires:
  - phase: 08-01
    provides: Fixed replay, artifact-bound scene record, native telemetry and required portable guards.
provides:
  - Nonprompting own-window capture observations with honest unavailable outcomes.
  - Separately gated native CI definition without hosted execution or uploads.
  - Current Release and sanitizer scene qualification with distinct measurement units.
affects: [milestone-closeout, verification]
plan_head_before: ba19bf9
plan_head_after: 29f340f
actuals:
  tasks: 3
  duration: unmeasured
tech-stack:
  added: [system ScreenCaptureKit, private self-test target only]
  patterns:
    - Own-window capture has bounded asynchronous completion and late-generation cleanup.
    - Process entry and scene measurement boundaries are distinct.
key-files:
  created:
    - .planning/phases/08-scene-qualification-and-closeout/08-02-T1-RED.json
    - .planning/phases/08-scene-qualification-and-closeout/08-02-T2-RED.json
  modified:
    - tools/macos/host_selftest.m
    - tools/macos/CMakeLists.txt
    - tools/check_host.py
    - tests/test_scene_qualification.py
    - .github/workflows/check.yml
    - README.md
    - docs/verification.md
    - .planning/phases/08-scene-qualification-and-closeout/08-EVIDENCE.md
requirements-completed: [VERIFY-03, CI-02, MEASURE-02]
---

# Phase 8 Plan 2: Capture, CI and current qualification

The existing native scene now reports optional own-window capture independently,
retains useful portable qualification guards, and has an explicitly gated native
CI definition. Current Release and isolated sanitizer journeys qualify the exact
scene artifacts; hardware timing, audibility and publication remain unqualified.

## Delivered behavior

Capture uses existing authorization only, selects the exact own PID/window, checks
independent stable canvas pixels if capture executes, and bounds asynchronous work
with safe late-completion cleanup. Both actual final runs recorded permission
denial as unavailable without prompting; no screenshot pass is claimed. No product
UI or portable Core dependency changed.

The workflow preserves portable coverage and adds a separate default-false native
input plus repository-variable gate. Checkout is pinned, permissions are read-only,
credentials are not persisted and no artifact upload or automatic trigger was added.
No hosted run was dispatched.

The scene record binds the exact check/JUnit, guest, raw output, Core, installed and
relocated package, host executable/bundle and verification source. Retired work,
sample frames, snapshots, callback-copied PCM, zero-fill, native time, process RSS
and check stages retain separate units and scopes. RSS describes the actual native
self-test lifecycle including preflight; it is not a Core or production memory budget.

## Execution evidence

All fourteen required portable suites pass in Release and Debug ASan/UBSan. Both
current native journeys validate twenty-one required passing observations and two
explicitly unavailable capture checkpoints. The focused guard suite passes after
the final chronology regression. Exact reports, hashes, commands, measurements,
negative-control reasons and historical corrections are in [08-EVIDENCE.md](08-EVIDENCE.md).
The v0.1 diagnostic measurement was preserved. Current read-only LibFuturo fit
remains unselected; no sibling modification or adapter was made.

## Corrections and deviations

The first Debug package record exposed a dictionary attached to itself in canonical
reuse metadata. Copy-on-attach and a regression now keep that record serializable.
Independent review identified that a scene checkpoint was labeled process launch;
main now records entry separately and the validator checks both chronology boundaries.
The timestamp correction and meaningful RED/GREEN evidence are in
[08-REVIEW-FIXES.md](08-REVIEW-FIXES.md).

A foreground availability failure stopped one final attempt without qualifying it.
After the owner confirmed the Mac was available, both current final runs passed.
No blind retry, CUA service call, OS setting change or human visual/listening judgment
was needed.

## Threat Flags

No unregistered threat flag. The security audit has one registered pending closeout
item: verifier-owned prior-phase regression fingerprints and final evidence mapping.
All implementation mitigations have independent source review; the parent owns the
remaining verdict, audit and local archive gates.

## Parent handoff

Implementation and final two-profile evidence are complete. The parent closes the
bounded correction re-review, verifier-owned Phase5–7 retained-regression records,
Phase8 verification and milestone audit/archive/tag. This summary does not claim
those independent gates or later milestone scope are complete.

## Self-Check: PASSED

- Summary and linked evidence artifacts exist.
- Current final Release and sanitizer reports validate.
- Implementation and review-correction commits exist.
