# Phase 10 — UI Review

**Audited:** 2026-11-10  
**Baseline:** Approved `10-UI-SPEC.md` (native AppKit contract)  
**Screenshots:** Not captured; native-window/physical-pixel capture remains stopped.  
**Interaction captures:** Not captured (same privacy/capture stop; native self-test evidence is reported separately).

## Pillar Scores

| Pillar | Score | Key finding |
|---|---:|---|
| 1. Copywriting | 4/4 | Required action and state copy is present and bounded. |
| 2. Visuals | 3/4 | Multi-size canvas rendering is pixel-checked; full-window composition lacks actual-display evidence. |
| 3. Color | 3/4 | Semantic macOS colors and guest-only RGB565 accents are used; appearance distribution is unmeasured. |
| 4. Typography | 3/4 | System type and status widths match; full composed-window text appearance remains unmeasured. |
| 5. Spacing | 4/4 | Initial/minimum window geometry and multi-size 4:3 rendering are verified. |
| 6. Experience Design | 4/4 | AppKit input, focus, accessible controls, state recovery, reset and audio callback checks pass. |

**Overall: 21/24**

## Updated evidence and priority items

The current-source old native/full UI/audio regression passed: `build-phase9-core/host-check/runs/075de7dbfb484ed4855eb611fdf9e29d/report.json` and linked `scene-qualification.json`. Its installed native child reports success with no failures; `ui_diagnostics` confirms initial/minimum window geometry, accessible canvas/map/Reset labels, selectable 13 pt status, and fitting status templates. The self-test checks minimum-window layout and centered 4:3 rendering at minimum, wide, tall, fractional, and 2× backing scale. It also checks empty/error recovery, `R` and button reset, keyboard focus/traversal, production drawing, and Audio Queue PCM consumption. The default production smoke is visible but inactive/non-key. Audio callback/PCM evidence does not establish audible device output.

The Phase 10 `verify-controls` run at `build-phase10/native/runs/262216dd15ca4059a640cf5797997e7b/report.json` passed before the activation-policy correction. The final current-source compiled-native retest passed in `build-phase10/native/runs/c90f0503ef784609b30088214bda5a44/report.json`; its positive child and background smoke passed, three negative controls failed as expected, and all used the same executable. ScreenCaptureKit reported access denied; AppKit view-cache checks are not full-window or physical-display captures, so those pixels remain unmeasured.

1. **RESOLVED — Resize/layout coverage.** `UI_INITIAL_GEOMETRY`, `UI_MINIMUM_LAYOUT`, and the multi-size draw checks pass in the linked native regression (`tools/macos/host_selftest.m:525`, `:549`, `:587`).
2. **RESOLVED — Empty/error state and copy coverage.** Runtime checks confirm missing/invalid output clears the image, shows bounded recovery text, retains Reset, and recovers on a valid frame; host/audio failure text fits the minimum row (`host_selftest.m:700`, `:718`, `:730`, `:754`; `installed-native-result.json`).
3. **RESOLVED — Phase 10 final compiled-native retest.** The post-activation-fix `verify-controls` run passed in `build-phase10/native/runs/c90f0503ef784609b30088214bda5a44/report.json` (9.867 seconds), including the positive path, expected negative controls, and background smoke. No UI source fix is indicated by the current evidence.

## Detailed Findings

### Pillar 1: Copywriting (4/4)

**PASS.** `Reset`, `No guest frame`, running/audio, guest-stop, and bounded host/audio recovery templates match the contract (`tools/macos/SceneHost.m:642`, `:645`, `:667`, `:766`, `:1085`, `:1096`).

### Pillar 2: Visuals (3/4)

**WARNING.** The 640×480 canvas is the dominant focal point with a separate status row and key map/Reset row (`tools/macos/SceneHost.m:489`, `:490`, `:493`, `:1078`). Production AppKit cache tests confirm neutral/pressed colors and 4:3 rendering across five sizes. The native-window capture was unavailable, so full-window composition and actual-display pixels remain unmeasured.

### Pillar 3: Color (3/4)

**WARNING.** Canvas letterboxing uses `windowBackgroundColor`; status/map use `secondaryLabelColor`; focus uses AppKit's native ring; guest RGB565 is drawn as content (`tools/macos/SceneHost.m:366`, `:392`, `:402`, `:1090`). The raw/provider/draw oracle checks guest black/green/red, but no native appearance or contrast capture verifies the remaining UI color-role balance.

### Pillar 4: Typography (3/4)

**WARNING.** Status and key-map labels use 13 pt regular system font; the self-test measures the status at 13 pt and confirms every bounded template fits the minimum row. There is no content heading/title requiring the optional 15/17 pt styles; Reset stays native (`tools/macos/SceneHost.m:1091`, `:1093`, `:1096`; `host_selftest.m:560`, `:571`). Full-window rendering and user text-size behavior remain unobserved.

### Pillar 5: Spacing (4/4)

**PASS.** The native self-test verifies exact initial and minimum geometry, control strip spacing/visibility at minimum, and 4:3 output at minimum, wide, tall, fractional, and 2× backing scale; all checks passed in the linked current-source report (`host_selftest.m:525`, `:540`, `:549`, `:587`; `installed-native-result.json`).

### Pillar 6: Experience Design (4/4)

**PASS.** Current-source native checks cover queued AppKit input, focus transitions/traversal, accessible labels, runtime status/error recovery, both reset paths, production drawing, and real Audio Queue callback PCM consumption (`host_selftest.m:500`, `:587`, `:700`; `installed-native-result.json`; `scene-qualification.json`). The final Phase 10 compiled-native retest also passes (`build-phase10/native/runs/c90f0503ef784609b30088214bda5a44/report.json`). No claim is made about audible device output.

## Files Audited

- `.planning/phases/10-compiled-interactive-journey/10-UI-SPEC.md`, `10-UI-CHECK.md`
- `tools/macos/SceneHost.m`, `tools/macos/SceneHost.h`, `tools/macos/interactive_selftest.m`, `tools/macos/host_selftest.m`
- Current-source run `build-phase9-core/host-check/runs/075de7dbfb484ed4855eb611fdf9e29d/report.json`, `scene-qualification.json`, and linked native result
- Earlier Phase 10 controls `build-phase10/native/runs/262216dd15ca4059a640cf5797997e7b/report.json` and linked production/positive/negative child reports
