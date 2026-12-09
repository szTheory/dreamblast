---
phase: "07-native-scene-host"
plan: "01"
subsystem: native-host
tags: [macOS, AppKit, CoreGraphics, AudioQueue, Objective-C, SPSC]
requires: []
provides:
  - Installed-SDK-only optional native scene host and bounded local driver
  - Real AppKit event, guest framebuffer, production draw helper, and Audio Queue callback evidence
  - Focused native control, geometry, ring, failure, and disposal assertions
affects: [07-02, HOST-01, HOST-02, PKG-02]
actuals:
  tokens: 32273
  tasks: 3
  commits: 1
  plan_head_before: 154ce4f1956c5bb4a748f33bbbc90ca636cc3f36
  plan_head_after: 219cdd8b070532fb0b6bdab82805dde81f1348bf
tech-stack:
  added: [Objective-C AppKit host, CoreGraphics, AudioToolbox Audio Queue]
  patterns: [installed-prefix-only consumer, immutable RGB565 snapshot, preallocated lock-free SPSC audio ring]
key-files:
  created:
    - tools/macos/CMakeLists.txt
    - tools/macos/SceneHost.h
    - tools/macos/SceneHost.m
    - tools/macos/host_selftest.m
    - tools/check_host.py
  modified: []
key-decisions:
  - "Keep the host optional and outside the portable C core; require an explicitly selected installed package."
  - "Compile narrow failure injection and callback-enqueue counters only into the self-test target."
  - "Anchor PCM expectations to sample indices stored with producer ring frames, and distinguish copied frames from callback zero-fill."
patterns-established:
  - "Main-thread coordinator owns machine calls, while a serial Audio Queue callback only copies preallocated ring data and updates atomics."
  - "The canvas drawRect and bitmap oracle share the same immutable-image draw helper; independent geometry expectations stay in the self-test."
requirements-completed: []
requirements-progress: [HOST-01, HOST-02, PKG-02]
coverage:
  - id: D1
    description: "Installed revision-5 host handles ordinary queued Space input through guest framebuffer output."
    requirement: HOST-01
    verification:
      - kind: e2e
        ref: "python3 -I tools/check_host.py --stage host --build-dir build; run 64e68b885584"
        status: pass
    human_judgment: false
  - id: D2
    description: "Native controls, focus loss/recovery, geometry, accessibility and failure recovery are checked in the running app."
    requirement: HOST-01
    verification:
      - kind: automated_ui
        ref: "build/host-check/runs/64e68b885584/native-result.json"
        status: pass
    human_judgment: false
    rationale: "At this handoff the shared-helper bitmap oracle lacked the AppKit view-transform check. A subsequent automated review fix is recorded in 07-REVIEW-FIXES.md; no owner judgment is required."
  - id: D3
    description: "A real muted system Audio Queue callback consumes independently checked guest PCM and is synchronously disposed."
    requirement: HOST-02
    verification:
      - kind: integration
        ref: "build/host-check/runs/64e68b885584/native-result.json"
        status: pass
    human_judgment: false
  - id: D4
    description: "Installed-only configuration, exact local guest admission, and the bounded driver execute without changing core/API/fixture pins."
    requirement: PKG-02
    verification:
      - kind: integration
        ref: "python3 -I tools/check_host.py --stage host --build-dir build; run 64e68b885584"
        status: pass
    human_judgment: false
  - id: D5
    description: "Normal no-override launch of the user-facing app bundle and actual on-screen capture."
    verification: []
    human_judgment: false
    rationale: "Default-fixture production launch is an automated Plan 02 follow-up. Actual-window capture availability is a separate Phase 8 observation, not a routine owner UAT gate."
duration: unmeasured-continuation
completed: 2026-11-10
status: complete
---

# Phase 7 Plan 07-01: Native Scene Host Summary

**The optional macOS host now sends queued input through the installed revision-5 guest, draws immutable RGB565 output, and consumes guest PCM through real Audio Queue callbacks.**

## Performance

- **Duration:** Not measured across the preserved execution continuation.
- **Completed:** 2026-11-10
- **Tasks:** 3/3
- **Files created:** 5

## Accomplishments

- Added an installed-prefix-only AppKit app and a bounded Python driver that validates and locally bundles the exact admitted 484-byte guest. No binary or new dependency was added to Git.
- Exercised normal `NSApplication` event dispatch, key/reset controls, focus loss and return, independent guest pixels, bitmap geometry at five sizes/scales, ring edge cases, and synchronous queue cleanup.
- Added self-test-only failure points for queue creation, partial buffer allocation/enqueue/start, missing and invalid frames, guest stop, API run error, and callback enqueue failure. Each exercised status/recovery assertion passed.

## Execution Evidence

The first production-draw RED is `build/host-check/runs/80866b586059/native-result.json`: guest neutral/pressed raw pixels and actual nonzero queue callbacks were present, but the rendered 16×16 tile landed at bitmap position `x=159,y=351` instead of the independent expected position. Removing the renderer's extra vertical flip fixed both colors. The first end-to-end tracer GREEN is `build/host-check/runs/a7a73de08a87/native-result.json`.

The final focused host run `64e68b885584` passed with no native failures (6.0 seconds for the bounded driver stages; 0.49 seconds in the native app). Ordinary queued input reached the canvas; the visible window was key with the canvas first responder, and the same-app focus test observed one resign-key and two become-key notifications. The reset count was 2.

Its real callback captured 512 ring-copied frames starting at guest sample 516. The first nonzero frame was offset 232 (sample 748); all 280 active frames matched the independent ±2048, 100-sample loop phase using the producer's stored sample indices. The other 232 frames were silent guest output. There was no callback zero-fill in this captured block. Callback entries/exits balanced at 54/54 across 11 synchronous queue disposals. The injected callback enqueue error stopped later enqueues and was cleaned up on the main thread while retaining valid video.

`DBSceneCanvas.drawRect` obtains AppKit's current CGContext and calls `db_draw_scene_canvas` with the view bounds and retained CGImage. The bitmap assertions call `DBSceneHostDrawCanvasForSelfTest`, which invokes that same helper using an 8-bit premultiplied RGBA bitmap context, scales the CTM by the selected backing scale, and supplies explicit point bounds. The test checks tile, black guest background, edges and opaque letterbox pixels against independently calculated geometry. It does not invoke `drawRect` through AppKit's live view/context transform or capture actual window pixels; live draw count is observed separately.

The bundled default resource is named `interactive.bin`, matching the normal app's bundle lookup. The driver always passes the fixture explicitly to the self-test app, so a no-override user-facing app launch was not exercised. Callback evidence establishes queue consumption, not device audibility. No owner UAT or CUA screenshot was obtained; the CUA call timed out without state.

## Task Commit

The preserved five-file implementation was committed together because the tracer, production coordinator, and lifecycle checks share the same new source files:

- `219cdd8` — `feat(07-01): add native scene host and bounded self-test`

## Deviations from Plan

- Corrected invalid framebuffer descriptors to show a host framebuffer error distinct from missing output, and API run errors to show a host run error distinct from a guest stop. These fixes clear stale imagery and preserve reset recovery.
- Failure hooks and their enqueue counters are compiled only into the self-test target. Positive native evidence continues to use real AppKit events and real Audio Queue callbacks.

## Next Phase Readiness

Plan 02 owns independent relocation, package identity controls, retained driver regressions, and the broader portable gate. It can use the local installed-only host and bounded evidence from this plan.

## Self-Check: PASSED

- All five assigned source files exist and are committed in `219cdd8`.
- The final focused native host run passed with all selected assertions exercised.
- The summary records the unverified no-override launch and actual-window capture as limitations.
