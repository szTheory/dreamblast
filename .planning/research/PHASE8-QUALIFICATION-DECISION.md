# Phase 8 Qualification Decision

## Options

| Approach | Pros | Cons | Footguns |
|---|---|---|---|
| Layer evidence by boundary; add optional, permission-aware actual-window capture | Reuses the admitted guest, independent semantic oracles, relocated consumer, real AppKit event queue/drawing and real Audio Queue callback; denied capture does not block useful qualification | Actual capture needs a macOS host and Screen Recording permission; adds a small host-only seam | Keep `unavailable` distinct from `passed`; cache rendering is not window capture; callback consumption is not audibility |
| Make window capture and loopback mandatory | Stronger observations of rendered pixels and system audio | Permission/device/runner dependent; audio loopback is unnecessary for the quiet queue configuration and increases platform/privacy surface | Permission denial or no device must not turn into a false pass or a flaky core gate |
| Use only raw/core and in-process host tests | Portable, deterministic and already well covered | Cannot observe composited window output or loopback | Do not describe the drawing cache as a screenshot or infer user-visible/device output |

**Recommendation:** Use layered evidence. Keep portable guest/API semantics and real native host seams as required passes; add an optional, bounded screenshot of Dreamblast’s own visible window. Report capture and loopback independently with `executed_pass`, `executed_fail`, or `unavailable`; only `executed_pass` counts as passed. Do not request Screen Recording permission or infer permission from window-list metadata. Loopback stays `not_attempted`/`unavailable` for this quiet-queue phase.

## Evidence boundaries and minimum matrix

| Layer | Evidence to retain | Claim limit |
|---|---|---|
| Core/guest | Exact admitted guest identity; bounded instruction progress; neutral/pressed logical input; literal raw RGB565 pixels and PCM sample values/ranges | Proves this guest/API path and its semantic outputs, not Dreamcast hardware timing or playable retail software |
| Real OS/native host | Ordinary queued AppKit input reaches the first responder; guest output changes; production `drawRect` cache has expected geometry/colors; actual system Audio Queue callback consumes independently expected guest PCM; reset/close postconditions | Proves those OS seams and callback consumption. The AppKit bitmap cache is not a screenshot; a callback is not audible/device output |
| Actual window | When permitted, capture only the visible Dreamblast window and check bounded dimensions plus stable canvas pixels; record availability, method, and result | A capture pass proves the captured window pixels for that run. Denied/unsupported/absent capture is unavailable, never a pass |
| Audio loopback | Record separately as unavailable/not attempted unless a separately authorized capture route is supplied | Guest PCM and callback consumption do not prove loopback, audibility, or device output; current smoke is intentionally quiet |

The focused native run should retain the existing package journey and add only Phase 8 qualification observations. Continue the twelve-suite canonical `scripts/check.sh`; retain `python3 -I tests/test_host_check.py` for driver controls and `python3 -I tools/check_host.py --stage package --build-dir build` as the local macOS host route. A separate opt-in macOS CI job can run that host route; report hosted results separately from local runs. Keep the existing portable CI matrix unchanged unless measured evidence justifies changing it.

## Negative controls

| Control | Reuse / seam | Must fail for this reason |
|---|---|---|
| Wrong pixel / wrong sample | Existing copied scene consumer built with an intentionally wrong independent literal expectation | Named framebuffer or PCM oracle; configure and link still succeed |
| Blank or missing output | Existing `DBSceneHostTestFailureMissingFrame` / `InvalidFrame` behavior plus a driver control that injects it at the positive frame checkpoint | Expected fresh frame/raw pixel is absent or blank; stale prior image cannot satisfy the checkpoint |
| Absent input response | Add a self-test-only input-suppression failpoint after the real queued Space event; run the guest and keep the pressed literal oracle | Responder may receive the event, but the guest remains neutral and the pressed pixel/sample expectation fails |
| Timeout | Preserve the bounded child deadline/process-group cleanup checks in `tests/test_host_check.py` | `TIMEOUT`, nonzero driver result, and no success report |
| Stale identity | Existing stale package metadata and foreign but linkable archive controls | Exact configure-time package mismatch and runtime identity mismatch respectively |
| Missing artifact | Existing native child report absence/PID/digest checks; also remove a required observation/report fixture in validator tests | Named missing/malformed artifact or incomplete inventory; no successful qualification record |
| Harness failure | Exercise malformed/duplicate/oversized JSON, wrong PID/run ID, wrong reason, missing/duplicate/skipped observations and output/deadline limits | Driver/evidence validation failure, not a guest-oracle pass; no `success: true` |

Existing Phase 7 evidence already supplies the normal semantic and native positives and much of this negative-control surface. Phase 8 should close the listed gaps without rebuilding a parallel harness or replacing the actual callback with a fake callback.

## Artifact and measurement seams

- Extend `tools/check_host.py`’s run-scoped report rather than creating a second runner. Bind guest source/encoder/manifest and guest digest, Core identity/archive, host source/bundle, run ID, and before/after identities. Preserve strict report validation and sanitized relative paths.
- Add work-unit, snapshot, sample-position, callback-consumption, host elapsed-time, memory, and per-stage/check critical-path fields to that same report. Measure host-process peak RSS only when available; otherwise record unavailable with its reason. Keep host seconds separate from retired instructions, audio frames/samples, and snapshots.
- Add the input-suppression negative seam in `tools/macos/SceneHost.m` and exercise it from `tools/macos/host_selftest.m`; add report/timeout/artifact assertions in `tests/test_host_check.py`. Reuse existing missing/invalid frame failpoints and strict identity controls.
- Put optional own-window capture behind a small native helper invoked by the self-test after the real window is visible. First call nonprompting `CGPreflightScreenCaptureAccess()`. If false, unsupported, or no matching window exists, report unavailable and continue required semantic checks. If available, use ScreenCaptureKit’s window filter and single-frame `SCScreenshotManager` path with a short deadline; sample the actual captured canvas, discard the bitmap after checks, and retain only bounded diagnostics/hash. Timeout or wrong pixels is a failure. Do not call `CGRequestScreenCaptureAccess()`, alter privacy settings, capture other windows, or use deprecated `CGWindowListCreateImage` as a permission workaround.
- Record local/hosted provenance, exact artifact digests, positive and negative outcomes, the screen-capture/loopback availability, and remaining limits in `.planning/phases/08-*/08-EVIDENCE.md`. Revisit LibFuturo against the delivered interface; do not turn this qualification into adoption, hardware-accuracy, publication, or release claims.

## Apple API references

- Apple documents [`CGPreflightScreenCaptureAccess`](https://developer.apple.com/documentation/coregraphics/cgpreflightscreencaptureaccess%28%29) for checking screen-capture authorization and [`CGRequestScreenCaptureAccess`](https://developer.apple.com/documentation/coregraphics/cgrequestscreencaptureaccess%28%29) as the prompting request API.
- [`SCScreenshotManager`](https://developer.apple.com/documentation/screencapturekit/scscreenshotmanager) captures individual frames; [`captureImage(contentFilter:configuration:completionHandler:)`](https://developer.apple.com/documentation/screencapturekit/scscreenshotmanager/captureimage%28contentfilter%3Aconfiguration%3Acompletionhandler%3A%29) accepts a content filter, and [`SCContentFilter(desktopIndependentWindow:)`](https://developer.apple.com/documentation/screencapturekit/sccontentfilter/init%28desktopindependentwindow%3A%29) limits capture to one window. Apple’s [ScreenCaptureKit overview](https://developer.apple.com/documentation/screencapturekit) says to request screen recording permission before capture; for this opt-in check, preflight only and treat denial as unavailable.
- Apple marks [`CGWindowListCreateImage`](https://developer.apple.com/documentation/coregraphics/cgwindowlistcreateimage) deprecated; its Core Graphics reference points toward ScreenCaptureKit. The installed macOS 26.5 SDK headers were also checked read-only: the preflight/request functions are available from macOS 10.15 and `SCScreenshotManager.captureImageWithFilter` from macOS 14. Guard the optional capture path for OS availability.
