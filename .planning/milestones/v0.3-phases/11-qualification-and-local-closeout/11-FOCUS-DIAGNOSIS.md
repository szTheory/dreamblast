# Phase 11 Native Focus Diagnosis

**Reviewed:** 2026-11-11T03:16:22Z
**Status:** Intermittent foreground availability remains unresolved; no product activation change recommended from current evidence.

## Findings

The focus transition itself is eligible and can complete. The bounded host-only diagnostic at `build-phase9-core/host-check/runs/6f893ac9e170/native-result.json` passed: the app was active, its visible key-capable window had the canvas as first responder, the temporary sink became key, and the original window regained key status and canvas focus. Its snapshots show counts progressing from `became=1, resigned=0` before the transition, to `resigned=1` with the sink key, then `became=2` after regain. The report records no failures.

The latest all-stage failure at `build-phase9-core/host-check/runs/fe1b790e9da8450e86a31e68371a539c/installed-native-result.json` is a different failure point: the initial two-second preflight expired before any native key events or sink window. At exit, the app was running and the window was visible and key-capable, but the app was inactive, the window was not key, and both key-notification counts were zero. `application_activation_requested=1` means the code issued its request; it does not show that macOS granted activation. `ui_diagnostics` is empty because the self-test exits at step 0 before `checkWindowUIContract`.

The earlier failure at `build-phase9-core/host-check/runs/a2d86282c783467b8d55fef40f72cd12/installed-native-result.json` reached the focus checks and reported failures for loss, neutral input, regain, and regained input. It ended with the window visible and key-capable but non-key, the app inactive, and one become/resign notification each. That report predates the new checkpoint snapshots, so it cannot identify whether foreground state was already lost when the step 5 baseline was captured or changed later.

Together, these runs point to **intermittent macOS foreground activation availability**, not a reproducible defect in `focusSinkWindow` eligibility or the same-app resign/regain sequence. Apple's cooperative activation documentation states that `NSApp.activate()` requests activation and the system may decline based on context; it is not a guarantee ([Apple AppKit: Passing control between apps with cooperative activation](https://developer.apple.com/documentation/appkit/passing-control-from-one-app-to-another-with-cooperative-activation)). The exact trigger here remains unknown. The host-only and all-stage runs also differ in bundle path and in the work preceding launch, so the current evidence cannot isolate either difference as the cause.

## Source review and diagnostic change

`tools/macos/SceneHost.m:938-959` creates and shows the main window, makes the canvas first responder, and then issues one cooperative activation request for a regular app with a key-capable window. That activation order and behavior are unchanged. `setActivationPolicy` returning false records that the requested policy did not change; it does not prove the app is non-regular.

`tools/macos/host_selftest.m:926-939` performs the initial foreground gate before the UI contract. The UI contract at lines 521-559 reads layout and temporarily changes/restores content size; it does not request activation or create another window. It did not run in the latest initial-preflight failure. Steps 5-7 at lines 1165-1221 capture the baseline and perform the same-app sink/regain checks.

The current test-only diagnostic records own-app/window state at the initial preflight, before the injected focus keydown, before creating the sink, at sink result, and at regain result. It stops with `NATIVE_FOREGROUND_UNAVAILABLE` if active/key/visible/canvas state is missing before the focus sequence. The host-stage initial availability window was extended from two to five seconds, matching the qualifier's recorded preflight limit and allowing the already-authorized user activation interval. This is a finite test-only wait: it does not reactivate or force the app, change product activation, or alter the later focus-transition timing. The bounded host-only pass confirms the instrumented sink/regain checks still execute successfully when the app is active.

The four errors in the earlier failed transition are downstream consequences of not observing the expected focus sequence: without the expected resign notification, the held-input neutral check fails; without a real regain, the regain-input check also cannot establish the intended neutral boundary. They do not independently establish a guest-input or rendering defect; the report's pixel and audio checks passed.

## Next action and limits

The user has authorized the brief action of activating Dreamblast's own window during the bounded preflight. The next actor is the root agent: finish the current guest measurements and freeze the sources, then run the final canonical/native gates with that user-owned activation opportunity. Keep the latest all-stage run classified as foreground-unavailable unless the new run produces complete valid evidence. Do not add activation escalation or interpret a five-second wait by itself as proof that the operating-system cause is fixed.

The host-only run is diagnostic evidence, not final Phase 11 qualification. The latest all-stage native gate remains foreground-unavailable; final canonical, native, and closeout gates remain pending until the post-freeze run completes.
