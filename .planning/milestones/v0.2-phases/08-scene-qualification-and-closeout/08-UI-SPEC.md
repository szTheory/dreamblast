---
phase: "8"
slug: "scene-qualification-and-closeout"
status: approved
shadcn_initialized: false
preset: none
created: "2026-11-10"
---

# Phase 8 — UI Design Contract

> Phase 8 qualifies the existing native scene host. It adds no user-facing workflow, control, screen, or redesign.

## Design System

| Property | Value |
|----------|-------|
| Tool | none |
| Preset | not applicable |
| UI framework | Native AppKit with CoreGraphics drawing; system frameworks only |
| Component library | none |
| Icon library | none added; standard native window and control chrome |
| Font | macOS system font; use native control metrics and system text-size behavior |

No component registry, web styling, downloaded asset, or third-party UI package is used. The component inventory is omitted because this project has no design-system package.

## Normative Phase 7 Baseline

The approved [Phase 7 UI contract](../07-native-scene-host/07-UI-SPEC.md) remains the canonical specification for the host's geometry, typography, semantic colors, key map, native focus behavior, Reset lifecycle, accessibility, guest-frame presentation, audio wording, and error copy. It was approved after a 24/24 UI review ([07-UI-REVIEW.md](../07-native-scene-host/07-UI-REVIEW.md)); its machine-readable state coverage has 16/16 explicit considerations resolved ([07-UI-CONSIDERATIONS.json](../07-native-scene-host/07-UI-CONSIDERATIONS.json)). Phase 8 preserves that contract without changing the application surface.

The following values are restated to make the inherited implementation boundary concrete:

| Area | Inherited contract |
|------|--------------------|
| Window and canvas | One standard centered, titled, closable, resizable AppKit window. Content starts at 672 × 592 pt and has a 512 × 472 pt minimum. The 320 × 240 guest image is 4:3, initially shown in a 640 × 480 pt viewport, and has a 480 × 360 pt minimum viewport. Preserve image pixels with centered aspect-fit and nearest sampling. |
| Layout | 16 pt content insets, 16 pt canvas-to-status gap, 8 pt row gap, and a 64 pt control strip with two 28 pt rows. Keep the complete map and Reset visible at minimum size. |
| Spacing scale | 4, 8, 16, 24, 32, 48, and 64 pt. Exceptions: none. |
| Typography | System font: 13 pt regular for body, map, and status; 15 pt regular for a secondary heading; 17 pt semibold for an optional scene title. Weights are regular (400) and semibold (600); use native text metrics. |
| Color | 60% dominant `NSColor.windowBackgroundColor`; 30% native control surfaces and `NSColor.secondaryLabelColor`; 10% system accent reserved only for native keyboard focus indication. Guest RGB565 pixels are content, not UI accent. No destructive color. |
| Key map and focus | Exact visible map: `Hold Space: A · R: Reset`. The canvas starts as first responder; ordinary AppKit Space key-down/up controls A, and R shares Reset behavior. Use native focus indication and Tab traversal. On key-window resignation, clear held keys and submit neutral input; regain focus neutral. Do not use event monitors. |
| Reset | Standard accessible `Reset` button and R key invoke the same reset. Reset clears held input and stale guest/audio presentation, then shows the inherited no-frame waiting state until fresh output. It is an in-memory restart; no confirmation is shown. |
| Error and status | Keep the approved bounded Phase 7 copy and recovery behavior. Never show stale guest imagery as current. Audio Queue status describes queue/callback state only and does not claim audibility or device output. |

## Phase 8 Capture and Diagnostic Boundary

- Capture is an optional qualification observation, not a product feature. Before attempting capture, use nonprompting `CGPreflightScreenCaptureAccess`. Never request permission or show a permission dialog, change OS settings, or add an app control, overlay, label, accessibility announcement, or status message for capture.
- Only when access is already authorized and the platform supports it, use system ScreenCaptureKit to capture Dreamblast's own eligible window and independently inspect stable guest-canvas pixels. Do not capture another window, the desktop, or unrelated display content. A cached AppKit view image is not actual-window capture evidence.
- Record capture outcome only in the local machine-readable qualification diagnostics. Denied access, unsupported capture, or no eligible Dreamblast window is `unavailable` with its reason; it is not a pass. If capture runs but the independent pixels are wrong or the bounded capture times out, record `executed_fail`.
- Capture and its diagnostic status must not change the visible window, key map, focus, Reset behavior, scene, or audio presentation. No CUA retry or screenshot upload is part of this contract.
- Optional capture being unavailable does not turn it into a passing observation or replace any required guest, responder, drawing, or audio seam. Required native seams still have to execute and pass.

## Copywriting Contract

No Phase 8 copy or user-facing status is added. Existing copy remains exactly as in the Phase 7 contract:

| Element | Required copy |
|---------|---------------|
| Primary action | `Reset` |
| Empty-state heading | `No guest frame` |
| Empty-state body | `Waiting for the first guest frame.` |
| Guest stop | `Guest stopped · {guest status}. Press Reset to restart.` |
| Host/API failure | `Host error · {operation} failed ({code}); press Reset.` |
| No-output/snapshot failure | `No guest frame · {short reason}; press Reset to retry.` |
| Audio failure | `Audio unavailable · queue error {OSStatus}; press Reset to retry.` |
| Running state | `Scene running · Audio Queue running` (queue state only; never imply audibility) |
| Destructive confirmation | None; Reset only restarts in-memory state and presentation buffers. |

Capture availability, permission, timeout, and pixel-check diagnostics are not user-facing copy and must not be shown in the AppKit status field or dialogs.

## UI Considerations

Phase 8 adds no UI elements, so the same five user-visible native surfaces and 16 explicit state truths from Phase 7 are carried forward unchanged. The capture process is test instrumentation, not a surface. See [08-UI-CONSIDERATIONS.json](08-UI-CONSIDERATIONS.json) for the machine-readable coverage report.

Applicable state considerations resolved: 16 covered, 0 backstop, 0 unresolved — inherited unchanged from the approved Phase 7 contract.

| Category | Element(s) | Status | Resolution / Reason |
|----------|------------|--------|---------------------|
| Empty | Scene canvas | ✅ covered | Before a valid snapshot and after reset, draw no guest image and show `No guest frame` with waiting or failure reason. |
| Loading | Scene canvas, status | ✅ covered | During initialization/reset, show `Starting scene…` and no stale guest image. |
| Error | Scene canvas, status, audio status | ✅ covered | Guest/API/frame failure clears the stored image and shows bounded recovery copy; audio-only failure preserves valid video with explicit audio status. |
| Populated | Scene canvas | ✅ covered | Draw the complete guest RGB565 frame centered at 4:3 with nearest sampling; independent checks cover expected scene pixels. |
| Long text | Scene canvas accessibility label | ✅ covered | Keep the canvas label fixed as `Dreamblast guest image, 320 by 240 pixels`; render no unbounded content in the canvas. |
| Loading | Reset button | ✅ covered | Disable Reset during the synchronous restart transaction and re-enable it when another restart can be attempted. |
| Error | Reset button | ✅ covered | Keep Reset available for recovery after an error; failure is visible and never leaves an old image labeled current. |
| Long text | Reset button | ✅ covered | Keep the complete fixed `Reset` label visible at minimum window size and native focus size. |
| Overflow | Scene/audio status | ✅ covered | Fit each bounded status template, including the longest selected operation and signed code, within the 480 pt status row without hiding category or recovery. |
| Long text | Scene/audio status | ✅ covered | Exclude raw paths, fixture contents, and arbitrary errors; use finite templates and bounded operation/code values. |
| Overflow | Keyboard map and Reset | ✅ covered | Keep `Hold Space: A · R: Reset` and the button visible without truncation at the 512 pt minimum content width. |
| Long text | Keyboard map | ✅ covered | Keep the key map fixed and separately accessible; append no user-controlled text. |
| Loading | Native window | ✅ covered | Preserve standard title, close, and resize controls during startup; keep initialization/pumping bounded and return to the application event loop. |
| Error | Native window | ✅ covered | Preserve standard close behavior and visible recovery status after host failures; close follows the established audio/storage shutdown order. |
| Overflow | Native window | ✅ covered | Let standard titlebar behavior handle title width; keep all important status and recovery in the content strip at minimum size. |
| Long text | Native window title | ✅ covered | Keep the title fixed as `Dreamblast — Interactive Scene`, with no fixture path or arbitrary content. |

Partial frames are not displayed: snapshots are atomic and invalid/incomplete copies are suppressed. There are no lists, forms, or collections, so zero/one/many is not applicable. Capture's `unavailable` and `executed_fail` outcomes exist only in qualification diagnostics and do not introduce UI states.

## Registry Safety

Not applicable. There is no component registry or third-party block in this native AppKit phase.

## Checker Sign-Off

- [x] Dimension 1 Copywriting: PASS
- [x] Dimension 2 Visuals: PASS
- [x] Dimension 3 Color: PASS
- [x] Dimension 4 Typography: PASS
- [x] Dimension 5 Spacing: PASS
- [x] Dimension 6 Registry Safety: PASS
- [x] Dimension 7 Inventory Provenance: PASS (no design-system package; inventory omitted)

**Approval:** APPROVED
