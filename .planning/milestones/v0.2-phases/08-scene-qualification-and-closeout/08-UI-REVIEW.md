# Phase 8 — UI Review

**Audited:** 2026-11-10
**Baseline:** Approved Phase 8 UI contract, inheriting the approved Phase 7 contract and its 24/24 review
**Screenshots:** No full-window screenshot was captured. Final current-source Release and Debug capture checkpoints were `unavailable` (`screen_capture_access_denied`) without a prompt; this remains optional capture unavailability, not pixel evidence.
**Interaction captures:** No separate CUA/screenshot capture. Current-source native Release and Debug reports verify window focus, queued Tab/Space reset, production drawing, and Audio Queue callback behavior.

Phase 8 carries forward all 16 resolved UI considerations. The reviewed source diff adds host telemetry and self-test/qualification instrumentation; it does not change the product window, controls, copy, or presentation.

## Pillar Scores

| Pillar | Score | Finding |
|--------|-------|---------|
| 1. Copywriting | 4/4 | No user-facing copy changed; the Phase 7 strings remain in the AppKit host. |
| 2. Visuals | 4/4 | No product layout or drawing change found; current-source geometry and production drawing checks pass in Release and Debug. |
| 3. Color | 4/4 | Semantic window and secondary-label colors remain unchanged. |
| 4. Typography | 4/4 | System 13 pt regular status and key-map text remain unchanged. |
| 5. Spacing | 4/4 | Initial/minimum window and canvas geometry remain unchanged. |
| 6. Experience Design | 4/4 | Current-source native focus, keyboard/reset, production drawing, and callback checks pass in both profiles; capture remains optional and unavailable. |

**Overall: 24/24**

## Priority Actions

No product UI fixes remain. Current-source Release and Debug native qualification supersede the earlier foreground-guard failure. Keep capture availability documented as optional and unavailable; do not describe it as captured-pixel evidence.

## Findings

### Pillar 1: Copywriting — 4/4

No user-facing strings or controls were added in the Phase 8 `SceneHost` diff. The exact `Reset` label, `Hold Space: A · R: Reset` key map, and bounded status templates remain in the current source (`tools/macos/SceneHost.m:609-635`, `980-1005`) and match the approved contract. The 16 inherited considerations remain resolved (`08-UI-SPEC.md`, `08-UI-CONSIDERATIONS.json`).

### Pillar 2: Visuals — 4/4

The source diff does not alter the AppKit window hierarchy, canvas drawing, controls, or geometry (`tools/macos/SceneHost.m:971-1017`). Current-source Release and Debug qualification both passed with the window visible, active, and key, and production drawing checks passed (`08-EVIDENCE.md:112-150`). No full-window capture was produced because screen-capture access was denied without a prompt. Since capture is optional under the approved contract, this remains an explicit evidence limit rather than a UI defect or captured-pixel claim.

### Pillar 3: Color — 4/4

The host still uses `NSColor.windowBackgroundColor` for the canvas surface and `NSColor.secondaryLabelColor` for status and key-map text (`tools/macos/SceneHost.m:337`, `997-1002`). The Phase 8 diff adds no accent or state color.

### Pillar 4: Typography — 4/4

Status and key-map labels continue to use the 13 pt regular system font; Reset retains native control typography (`tools/macos/SceneHost.m:998-1005`). No typography changes appear in the reviewed diff.

### Pillar 5: Spacing — 4/4

The host retains the 672 × 592 pt initial content, 512 × 472 pt minimum, and 640 × 480 pt canvas (`tools/macos/SceneHost.m:971-985`). The Phase 8 source diff adds no layout or spacing changes; the inherited 4/8/16/24/32/48/64 pt contract remains applicable.

### Pillar 6: Experience Design — 4/4

Capture runs only in the host qualification path. It calls `CGPreflightScreenCaptureAccess()` without requesting permission, requires the visible Dreamblast window, matches its window ID and owner PID, and filters capture to that single window (`tools/macos/host_selftest.m:300-368`). Denial and unsupported/no-window cases are recorded as `unavailable`; actual capture failures are distinct. Capture results are written only into the native JSON report (`host_selftest.m:892-900`), and the full-window image is sampled and hashed rather than saved as a screenshot (`host_selftest.m:207-285`). Existing canvas-only AppKit PNG caches are local test artifacts, not whole-window capture evidence (`host_selftest.m:415-440`, `docs/verification.md:207-208`). The contract and docs state that capture diagnostics are not shown in the UI and remain local (`08-UI-SPEC.md`, `docs/verification.md:250-263`).

The current-source Release and Debug reports both passed required native qualification; each recorded `application_active=true`, `window_key=true`, two key-window transitions, and one resignation. Native checks also passed queued Tab traversal, Space-to-Reset, production AppKit drawing, and real Audio Queue callback behavior (`08-EVIDENCE.md:112-150`). Both optional capture checkpoints remain `unavailable` with `screen_capture_access_denied`; no prompt was requested and no captured-pixel claim is made. The earlier foreground-guard failure is superseded by these final reports.

## Files Audited

- `tools/macos/SceneHost.h`, `tools/macos/SceneHost.m`, `tools/macos/host_selftest.m` (diff `9f8464b..4b2d94c`)
- `.planning/phases/08-scene-qualification-and-closeout/08-UI-SPEC.md`, `08-UI-CONSIDERATIONS.json`, `08-EVIDENCE.md`
- `.planning/phases/07-native-scene-host/07-UI-SPEC.md`, `07-UI-REVIEW.md`
- `README.md`, `docs/verification.md`

**Registry audit:** Not applicable; no component registry or third-party UI blocks are used.
