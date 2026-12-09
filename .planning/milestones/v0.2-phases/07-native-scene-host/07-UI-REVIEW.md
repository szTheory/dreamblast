# Phase 7 — UI Review

**Audited:** 2026-11-10
**Baseline:** Approved `07-UI-SPEC.md`
**Screenshots:** Not captured; the actual AppKit window is a separate Phase 8 observation. Existing compatible-bitmap view caches were inspected and are not whole-window screenshots.
**Interaction captures:** off (workflow.ui_interaction_capture is false)

---

## Pillar Scores

| Pillar | Score | Key Finding |
|--------|-------|-------------|
| 1. Copywriting | 4/4 | Native Reset label and bounded running, waiting, error, and recovery copy match the contract. |
| 2. Visuals | 4/4 | Layout, image placement, and native canvas focus ring match the contract. |
| 3. Color | 4/4 | Semantic AppKit surface and secondary-label colors follow the system appearance. |
| 4. Typography | 4/4 | Status and key map use the specified 13 pt system regular font; controls remain native. |
| 5. Spacing | 4/4 | Initial/minimum geometry and the 16/8/28 pt layout values match the contract. |
| 6. Experience Design | 4/4 | Queued Tab focuses Reset, Space activates it, and leaving the canvas clears held input. |

**Overall: 24/24**

---

## Top 3 Priority Fixes

No priority fixes remain. The canvas focus ring and keyboard traversal findings are resolved and pass in the final Release and instrumented Debug native reports. Actual-window capture remains the separately scoped Phase 8 observation.

---

## Detailed Findings

### Pillar 1: Copywriting (4/4)

- **PASS:** The standard button is titled and accessible as `Reset`; the exact key map is `Hold Space: A · R: Reset` ([SceneHost.m:961](../../../tools/macos/SceneHost.m:961), [SceneHost.m:965](../../../tools/macos/SceneHost.m:965)). This is the expected native control label, not a generic web CTA.
- **PASS:** Empty, running, guest-stop, host-error, and audio-failure states use concise contract copy and preserve recovery instructions ([SceneHost.m:577](../../../tools/macos/SceneHost.m:577), [SceneHost.m:656](../../../tools/macos/SceneHost.m:656), [SceneHost.m:723](../../../tools/macos/SceneHost.m:723)). The self-test checks that the longest bounded status examples fit the 480 pt minimum row ([host_selftest.m:277](../../../tools/macos/host_selftest.m:277)).

### Pillar 2: Visuals (4/4)

- **PASS:** The guest image is centered and aspect-fit with nearest sampling; the root layout reserves the specified canvas, status row, and lower control row ([SceneHost.m:312](../../../tools/macos/SceneHost.m:312), [SceneHost.m:441](../../../tools/macos/SceneHost.m:441)). Live geometry assertions cover the initial and minimum window layouts ([host_selftest.m:238](../../../tools/macos/host_selftest.m:238), [host_selftest.m:267](../../../tools/macos/host_selftest.m:267)).
- **PASS:** The canvas declares an exterior system focus ring, a bounds-sized focus mask, and invalidates the mask as focus changes ([SceneHost.m:341](../../../tools/macos/SceneHost.m:341), [SceneHost.m:356](../../../tools/macos/SceneHost.m:356), [SceneHost.m:949](../../../tools/macos/SceneHost.m:949)). The native self-test asserts the ring type and mask geometry ([host_selftest.m:906](../../../tools/macos/host_selftest.m:906)).
- The inspected `appkit-neutral.png` and `appkit-pressed.png` are compatible-bitmap caches of the canvas only. They show the expected black scene and green/red tile placement; they provide no evidence about the full window chrome or its appearance. No issue is scored for the explicitly deferred actual-window capture.

### Pillar 3: Color (4/4)

- **PASS:** The canvas letterbox uses `NSColor.windowBackgroundColor`; status and map use `NSColor.secondaryLabelColor`; the button is a standard AppKit control ([SceneHost.m:330](../../../tools/macos/SceneHost.m:330), [SceneHost.m:959](../../../tools/macos/SceneHost.m:959), [SceneHost.m:963](../../../tools/macos/SceneHost.m:963)). No custom UI accent or hard-coded status-state color was found. Green/red pixels belong to guest content.

### Pillar 4: Typography (4/4)

- **PASS:** Status and map use the system 13 pt regular font; Reset retains native control typography ([SceneHost.m:960](../../../tools/macos/SceneHost.m:960), [SceneHost.m:962](../../../tools/macos/SceneHost.m:962), [SceneHost.m:965](../../../tools/macos/SceneHost.m:965)). There is no optional content title or secondary heading that would require the 15/17 pt styles. The self-test records the status font size and checks bounded copy width ([host_selftest.m:277](../../../tools/macos/host_selftest.m:277)).

### Pillar 5: Spacing (4/4)

- **PASS:** Source uses 16 pt horizontal insets, an 8 pt status/control-row gap, 28 pt controls, and a 16 pt canvas-to-status gap ([SceneHost.m:445](../../../tools/macos/SceneHost.m:445)). Recorded assertions check the 672×592 pt initial content, 512×472 pt minimum, 640×480 pt initial canvas, 480×360 pt minimum canvas, and control separation ([host_selftest.m:242](../../../tools/macos/host_selftest.m:242), [host_selftest.m:258](../../../tools/macos/host_selftest.m:258), [host_selftest.m:267](../../../tools/macos/host_selftest.m:267)). Five canvas geometries/scales are checked for centered 4:3 rendering without extra guest work ([host_selftest.m:305](../../../tools/macos/host_selftest.m:305)).

### Pillar 6: Experience Design (4/4)

- **PASS:** Ordinary AppKit Space key-down/up updates held input; R and Reset share the reset path; resigning canvas focus clears held input; reset clears the stale image and restarts the guest/audio lifecycle ([SceneHost.m:347](../../../tools/macos/SceneHost.m:347), [SceneHost.m:387](../../../tools/macos/SceneHost.m:387), [SceneHost.m:723](../../../tools/macos/SceneHost.m:723)). The explicit canvas-to-Reset key loop is set in source ([SceneHost.m:977](../../../tools/macos/SceneHost.m:977)); the self-test sends queued Tab, confirms Reset focus, checks neutral input after the lost key-up, and verifies Space activates Reset ([host_selftest.m:923](../../../tools/macos/host_selftest.m:923), [host_selftest.m:938](../../../tools/macos/host_selftest.m:938), [host_selftest.m:953](../../../tools/macos/host_selftest.m:953)). Release and Debug reports both record `tab_focus` and `space_reset` as true (`07-EVIDENCE.md:122`, `07-EVIDENCE.md:137`).
- **PASS:** Missing/invalid frames and guest/API/audio failures clear stale imagery or preserve valid video as appropriate and expose retry text. Reset is disabled during its synchronous transaction and remains available after recoverable failures ([SceneHost.m:577](../../../tools/macos/SceneHost.m:577), [SceneHost.m:723](../../../tools/macos/SceneHost.m:723)); self-tests exercise no-frame, failure, and recovery states ([host_selftest.m:418](../../../tools/macos/host_selftest.m:418)). Canvas role/label, selectable status, key-map label, and Reset accessibility label are checked ([host_selftest.m:248](../../../tools/macos/host_selftest.m:248)).
- The final Release and sanitizer native reports pass all 18 observations. The bitmap cache is not a screenshot of the actual window, and callback consumption does not establish audible/device output; these remain explicit evidence limits.

## Files Audited

- `tools/macos/SceneHost.m`, `tools/macos/SceneHost.h`, `tools/macos/host_selftest.m`, `tools/macos/CMakeLists.txt`
- `.planning/phases/07-native-scene-host/07-UI-SPEC.md`, `07-UI-CONSIDERATIONS.json`, `07-VALIDATION.md`, `07-01-PLAN.md`, `07-02-PLAN.md`, `07-01-SUMMARY.md`, `07-02-SUMMARY.md`, `07-EVIDENCE.md`, `07-REVIEW-FIXES.md`

**Recommendation count:** 0 priority fixes; 0 minor recommendations.

**Registry audit:** Not applicable; the phase contract uses no component registry or third-party UI package.
