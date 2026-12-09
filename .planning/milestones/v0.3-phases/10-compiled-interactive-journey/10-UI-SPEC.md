---
phase: "10"
slug: "compiled-interactive-journey"
status: approved
reviewed: "2026-11-10"
reviewed_at: "2026-11-10"
shadcn_initialized: false
preset: none
created: "2026-11-10"
---

# Phase 10 — Compiled Guest Native Host UI Contract

> Visual and interaction contract for the local macOS AppKit scene host. The compiled guest supplies its scene pixels; existing audio is regression scope. The host presents copied output.

Registry safety: no component registry, downloaded component package or third-party UI dependency is used.

## Platform and visual system

| Property | Contract |
|----------|----------|
| UI framework | Native AppKit with CoreGraphics drawing; Audio Queue status is presented as text. Use only system frameworks. |
| Component/design package | None. No shadcn, CSS, web fonts, downloaded assets, or third-party UI/framework dependencies. |
| Appearance | Follow the user's current macOS light/dark appearance and system accent color. Use standard window chrome and controls. |
| Typography | System font only; use 13 pt regular for body/map/status, 15 pt regular for secondary headings, and 17 pt semibold for the scene title if a content title is shown. Maximum weights: regular (400) and semibold (600). Use native control text metrics and user text-size settings where supported. |
| Color | 60% dominant surface: `NSColor.windowBackgroundColor`. 30% secondary: native control surfaces and `NSColor.secondaryLabelColor`. 10% accent: system accent only for the standard keyboard focus indication and native control focus state. Guest RGB565 pixels are content, not UI accent. No destructive color is needed. |

The 60/30/10 split is a hierarchy of visual roles, not fixed hex values: native semantic colors adapt to macOS appearance and contrast settings. Never communicate running, focus, no-frame, or error state by color alone.

## Spacing and layout

Use point dimensions in AppKit's logical coordinate space. Keep the canvas at a 4:3 aspect ratio at every window size.

| Token | Value | Use |
|-------|-------|-----|
| xs | 4 pt | Tight text/control grouping |
| sm | 8 pt | Gap between status and control rows |
| md | 16 pt | Window content insets and canvas-to-controls gap |
| lg | 24 pt | Optional separation between title and scene when a title is shown |
| xl | 32 pt | No default use; reserve for future content additions |
| 2xl | 48 pt | No default use |
| 3xl | 64 pt | No default use |

Exceptions: none. The scene canvas itself has no interior padding; its letterbox area uses the native window surface.

| Layout property | Required value |
|-----------------|----------------|
| Window | One centered, titled, closable, freely resizable `NSWindow`; standard native title/close controls. Content size on first open: 672 × 592 pt, excluding title bar. |
| Initial guest canvas | 640 × 480 pt visible image area inside the 672 pt-wide content area. Fit the 320 × 240 guest image to this area. |
| Minimum content size | 512 × 472 pt. With 16 pt insets, 16 pt canvas/control gap, and 64 pt controls, this leaves a 480 × 360 pt minimum 4:3 canvas viewport. |
| Control strip | 64 pt tall: one 28 pt status row, 8 pt row gap, then one 28 pt row for the key map and Reset button. Keep Reset right-aligned and the map visible on the left. |
| Resize behavior | Canvas expands into remaining space. Center and aspect-fit the image with letterboxing; never stretch or crop guest pixels. Keep status, map, and Reset visible at minimum size. |
| HiDPI | Keep geometry in points and the source image at 320 × 240 pixels. Support backing-scale changes without mutating the guest image or changing its aspect ratio. |

## Native elements and interactions

| Element | Contract |
|---------|----------|
| Window | Title `Dreamblast — Interactive Scene`; standard AppKit titlebar and close behavior. No custom titlebar, app menu, decorative artwork, or extra navigation. |
| Scene canvas | Custom `NSView` backed by the latest immutable copied guest snapshot. Expose it as an image-like accessibility element labeled `Dreamblast guest image, 320 by 240 pixels`. `drawRect:` only draws the stored image; expose, resize, and redraw never run the guest or read mutable machine state. |
| Key map | Visible exact copy: `Hold Space: A · R: Reset`. It describes input while the canvas has keyboard focus. |
| Input | The canvas accepts first responder. Space key-down/up in the ordinary AppKit responder path sets/releases controller A. Ignore repeat events for held-state bookkeeping; unknown keys leave input unchanged. R and the Reset button invoke the same reset. Do not install local/global event monitors. |
| Focus | Start with the canvas as first responder. Use native focus rings and standard keyboard traversal to Reset. When the window resigns key status, clear all held keys and submit neutral input before the next guest work; regain focus neutral. A lost key-up must never leave A held. Standard Space activation remains available when Reset owns focus. |
| Reset | Standard accessible `NSButton` titled `Reset`. Reset clears held input, guest/device/sample state, stale image, host audio ring, and pacing anchors; then recreates/restarts audio as required by the selected lifecycle. It displays the no-frame waiting state until a fresh valid guest snapshot arrives. No confirmation dialog: reset affects only the in-memory scene and presentation buffers. |
| Status | Standard, selectable/readable text field, visible beside the scene controls and exposed to assistive technology. Announce meaningful state transitions, not every frame. Status wording must distinguish guest output from host/audio failures. |

## Image and audio presentation contract

- Accept only a current complete 320 × 240 snapshot with 640-byte rows in RGB565 little-endian. Preserve source row orientation and use explicit CoreGraphics RGB565/no-alpha/little-endian metadata. Use `shouldInterpolate = false` / nearest sampling.
- Retain the copied frame and provider for the image lifetime. A later snapshot replaces the image atomically; drawing never observes a partially updated frame.
- The production drawing path must preserve independent guest-pixel expectations: black guest background, neutral green 16 × 16 tile at guest coordinate (64,64), and red tile after the guest observes A. A valid all-black guest image is still a valid frame.
- A missing/invalid frame clears the prior image and shows an explicit no-frame or error status. Never leave a stale image visible as current. Black canvas pixels by themselves are not evidence that output is absent.
- Canvas letterboxing is host surface color, not synthesized guest content. Do not draw replacement tiles, backgrounds, or audio.
- The audio status may report Audio Queue setup/running/error and automated callback consumption. Queue creation, enqueue, start, or callback errors must become visible. Callback consumption is evidence that the callback used queued PCM; it does not claim audible playback or actual device output. Do not require owner listening or loopback capture.

## Accessibility and focus

- Use standard AppKit controls, labels, button semantics, native focus indication, VoiceOver names, and keyboard traversal. Keep the key map and changing status as separate readable text elements.
- Give the canvas an image role and a concise description; do not make individual pixels focusable. Provide the canvas label and keyboard map to accessibility APIs.
- Do not rely on hue alone for state. Keep text legible in both native appearances and respect system contrast/text-size behavior.
- No custom motion is required. Scene updates may replace the image, but controls and window geometry remain stable.

## Copywriting contract

| Element | Required copy |
|---------|---------------|
| Primary action | `Reset` |
| Empty-state heading | `No guest frame` |
| Empty-state body | `Waiting for the first guest frame.` |
| Guest stop | `Guest stopped · {guest status}. Press Reset to restart.` |
| Host/API failure | `Host error · {operation} failed ({code}); press Reset.` |
| No-output/snapshot failure | `No guest frame · {short reason}; press Reset to retry.` |
| Audio failure | `Audio unavailable · queue error {OSStatus}; press Reset to retry.` |
| Running state | `Scene running · Audio Queue running` (queue state only; never imply audibility). |
| Destructive confirmation | None. Reset is an in-memory restart with no persistent data deletion. |

Use bounded, concise operation names and status codes so status remains readable without truncation. Do not display untrusted paths or raw fixture contents in the status field.

## UI state coverage

Applicable UI state considerations resolved: 6 covered, 0 backstop, 0 unresolved.

| Category | Element(s) | Resolution |
|----------|------------|------------|
| Empty | Scene canvas | Before the first valid snapshot and after reset, draw no guest image and show `No guest frame` plus the waiting/reason copy. The canvas background alone never identifies absence. |
| Loading | Scene canvas, status | Show `Starting scene…` during initialization, then the explicit first-frame waiting state until valid guest output arrives. |
| Error | Scene canvas, status, audio status | Clear stale pixels for guest/API/frame errors and show the relevant failure template. Audio-only failure stays visible while valid guest video/input may continue. |
| Populated | Scene canvas | Draw the complete valid guest RGB565 frame, centered and 4:3 aspect-fit with nearest sampling. The guest black background is valid content. |
| Overflow | Status and key-map text | Keep the map untruncated at the 512 pt minimum window width. Restrict dynamic error text to concise bounded operation/code summaries that fit one row; no ellipsis may hide the failure category or recovery action. |
| Long text | Status text | Do not pass raw paths, fixture data, or unbounded errors through the UI. Render bounded summaries in full; preserve the component and error code and keep Reset recovery visible. |

Partial-frame display is not a supported state: snapshots are treated atomically, and invalid/incomplete copies are suppressed in favor of explicit status. There are no lists, forms, or collections, so zero/one/many state is not applicable.

## Acceptance truths and evidence boundaries

- At first open the content geometry and minimum size match the values above; controls remain visible and focusable when resized to minimum.
- The canvas stays centered at 4:3 across wider, taller, fractional, and HiDPI sizes. Independent pixel checks verify RGB565 channel/byte interpretation, row stride/orientation, black background, green neutral tile, and red A-driven tile.
- AppKit key-down and key-up events traverse the ordinary application/window responder route. Checks cover repeat-down, unknown key, reset while held, key release, lost key-up on focus loss, regain neutral, and window close; no direct helper call counts as responder evidence.
- Invalid/missing snapshots and guest/host failures clear stale imagery and expose the corresponding text state. A valid black frame remains distinguishable through the explicit current-frame/status state.
- Reset from button and R produces the same neutral reset state and clears stale frame/audio presentation before fresh output.
- Drawing-path tests call the production canvas draw implementation and compare independent pixel positions/colors. This is not actual-window capture; capture availability and results remain a separate Phase 8 observation.
- Audio Queue tests require nonzero guest PCM and real system callback consumption with bounded waits. Callback consumption does not establish audible playback, device delivery, or subjective sound quality. No routine human UAT is required.
- Close stops presentation and audio, disposes the queue while callback state is still alive, then releases machine and host storage. No callback or delayed update may touch freed state.

Decisions and evidence source: `.planning/phases/07-native-scene-host/07-CONTEXT.md`, `.planning/phases/07-native-scene-host/07-RESEARCH.md`, `.planning/research/PHASE7-WINDOW-DECISION.md`, and `.planning/research/PHASE7-AUDIO-DECISION.md`.

## UI Considerations

The compiled UI probe checked five native surfaces with authored kind overrides
covering media, interactive controls and static content. All sixteen applicable
considerations have explicit acceptance truths; none is unresolved or delegated
to human judgment. The machine-readable report is 07-UI-CONSIDERATIONS.json.

- Before a valid snapshot and after reset, the canvas has no guest image and status says No guest frame with a waiting or failure reason.
- During initialization/reset, status says Starting scene… and no stale guest image is drawn.
- Guest/API/frame failure clears the stored image and shows its bounded error/recovery message; audio-only failure preserves valid video with explicit audio status.
- The production canvas draws the complete guest frame centered at 4:3 with nearest sampling; independent checks verify black background and the green/red tile position and orientation.
- The canvas accessibility label is the fixed complete text Dreamblast guest image, 320 by 240 pixels; no unbounded content is rendered in the canvas.
- Reset is disabled during the synchronous restart transaction and re-enabled once another restart can be attempted; repeated activation cannot overlap restart ownership.
- Reset remains available to attempt recovery after an error; failure is visible and never leaves an old image labeled current.
- The standard button displays the complete fixed Reset label at minimum window size and native focus size.
- Every bounded status template with its longest selected operation name and signed numeric code fits the 480-point status row in full; resize/appearance checks do not hide category or recovery.
- Raw paths, fixture contents and arbitrary error strings are excluded; status uses the finite copy templates and bounded operation names/numeric codes.
- Hold Space: A · R: Reset and the Reset button fit without truncation at the minimum 512-point content width.
- The key map is fixed complete text, separately exposed to accessibility; no user-controlled text is appended.
- The ordinary native title/close/resize controls remain present during startup; initialization/pumping is bounded and returns to the application event loop.
- Host failures preserve the standard close action and visible recovery status; close always follows the selected queue/storage shutdown order.
- Standard native titlebar behavior handles title width; all important status and recovery remain in the content strip at minimum size.
- The title is the fixed Dreamblast — Interactive Scene string, with no fixture path or arbitrary content.

The checker approved all required properties. Its nonblocking suggestion to
expand Reset was declined: the standard native label is clear for this single
scene and matches the selected contract. Registry non-use is explicit above.

## Phase 10 derivative boundary

Carry forward the existing window/control/focus/drawing/copy contract unchanged. The new compiled guest owns its 16×16 tile at (64,64), with neutral green, A-pressed red, and released green; no new UI framework, motion, content art or audio feature. Keep the 484-byte fixture and its audio tests in their original lane. Bind the compiled host lane to its exact admitted size/digest, not the old image/workpoints. SDK/native observations use the same compiled binary.

The owner affirmatively confirmed Mac availability for the bounded native test in this session. Own-window visible/active/key preflight is still required; failed preflight stops before injection. Do not retry CUA, request capture permission, change OS privacy or infer physical pixels/audibility. Headless work continues independently.
