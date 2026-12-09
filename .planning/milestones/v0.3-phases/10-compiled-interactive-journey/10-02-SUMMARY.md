---
phase: 10-compiled-interactive-journey
plan: "02"
subsystem: native-host
tags: [appkit, compiled-c, native-controls, lifecycle]
requires:
  - phase: 10-compiled-interactive-journey
    provides: Admitted continuing original guest and SDK lifecycle oracle
provides:
  - Separate descriptor-bound production and selftest native bundles
  - Actual queued input, raw/provider/production drawing and exact reset evidence
  - Background non-key automation and attributable bounded native launches
  - Preserved original native/audio/UI regression
affects: [qualification-and-local-closeout]
tech-stack:
  added: []
  patterns: [same-image native lane, early PID handshake, exact executable cleanup]
key-files:
  created: [tools/macos/interactive_selftest.m, tools/check_interactive_host.py, tests/test_interactive_host.py]
  modified: [tools/macos/SceneHost.m, tools/macos/SceneHost.h, tools/macos/CMakeLists.txt, tools/check_host.py, tests/test_host_check.py, docs/compiled-guest.md]
requirements-completed: [HOME-04]
requirements-implemented: [HOME-04]
coverage:
  - id: native-compiled
    description: Same admitted guest through actual own-window events, Maple, raw/provider and production drawing, reset replay
    requirement: HOME-04
    verification:
      - kind: automated_ui
        ref: build-phase10/native/runs/c90f0503ef784609b30088214bda5a44/report.json
        status: pass
    human_judgment: false
  - id: old-native-regression
    description: Separate original guest native/UI/audio callback and reset regression
    requirement: HOME-04
    verification:
      - kind: integration
        ref: build-phase9-core/host-check/runs/075de7dbfb484ed4855eb611fdf9e29d/report.json
        status: pass
    human_judgment: false
completed: 2026-11-11
one-liner: "The same compiled guest passes actual AppKit input, production drawing, reset and strict native controls."
status: complete
---

**Tasks:** 3

# Phase 10 Plan 02 — Same compiled image in the native host

Separate compiled production/selftest targets load the admitted 216-byte image;
CMake checks actual size/digest and both bundled copies, and production loading
checks them again. The 484-byte original lane remains distinct. Each compiled
host update executes bounded individual instructions until the guest publishes
a newer completed poll matching submitted input, then copies output.

## Current executed evidence

Final compiled-native `verify-controls` passed in 9.867 seconds, binding one
current selftest executable, exact image, source/recipe/tools/Core and raw child
reports. Ordinary queued Space down/up and R pass own-visible-active-key/canvas
preflights. Neutral/A/release advance polls 1/2/3; all seven literal tile and
black-boundary samples agree through raw RGB565, provider and actual production
AppKit cache drawing. Reset returns to poll 1 and exactly 1173 retired work.

The suppressed-input control retains a fresh neutral guest response and rejects
the independently demanded red pressed state. Wrong expected pixel changes no
output and fails its exact reason; missing output makes stale raw pixels
unreadable. App-declared exit results are validated separately from the observed
LaunchServices launcher status; no OS child-exit observation is invented.

Production default-bundle smoke passes visibly without being active/key. Only
positive/suppressed keyboard cases activate; wrong-pixel/missing-output cases
stay background with no injected events. Each child is bounded to 60 seconds.
No CUA retry, privacy change, capture permission or routine human UAT occurred.

The existing old native/UI/audio driver passes in 61.456 seconds including the
37.574-second current Release canonical run. It exercises actual focus/reset,
resize/layout/accessibility/status/error recovery, guest PCM/callback consumption
and synchronous close. Distinct current sanitizer evidence passes all 21 suites
in 43.043 seconds. Native cached drawing is not physical display pixels; callback
consumption is not audible playback.

## Diagnosis, review and fixes

Direct executable startup aborted at AppKit registration. LaunchServices inside
the command sandbox then reported a missing executable despite a valid bundle;
the same nonactivating bundle passed elevated, establishing an environment access
boundary. Real launches now reuse the qualified LaunchServices helper with early
run/PID/executable handshake and exact owned-executable fallback cleanup, including
launcher-exits-first/pre-handshake controls. No unrelated process is targeted.

An old-lane failure exposed a source bug: the BOOL returned by a policy setter
was treated as actual activation policy. The foreground path now checks the
actual regular policy, preserving the earlier background return. Old native
regression passed after the narrow fix. A control report's integer-versus-boolean
encoding was corrected and all current controls reran on one current bundle.

`10-NATIVE-REVIEW.md` is independently clean after marker parent/leaf/hardlink
and atomic publication guards, exact reset poll/work comparisons and startup
cleanup fixes. Actual synthetic process/heartbeat controls pass before and after
launcher exit. `10-UI-REVIEW.md` is 21/24 with full-window/capture/audibility limits
explicit; no source design bug remains. Source commit: `6a86f02`; durable owner
background preference: `6f053c3`.

## Artifact identity detail

The native SDK archive and canonical bare archive have distinct exact hashes:
current macOS install runs ranlib, changing only the BSD symbol-index timestamp.
`build-phase10/archive-link.json` retains both hashes and independently checked
that bytes outside the 12-byte date field match in both 12416-byte archives. This is a packaging metadata relation, not a
claim of literal archive hash equality; Phase 11 must validate it strictly and
reject every other mutation. Neither archive was normalized or rewritten.

## Next gate and self-check

All implementation gates pass with source frozen. Independent Phase 10 verification
passed4/4 and the affected Phase 9 regression/fingerprint refresh passed. Requirement
checkboxes are complete; their summary metadata is included in the final fingerprint refresh. Publication, protected content, hosted CI,
license and the unselected next milestone retain their existing boundaries.

## Self-Check: PASSED

Both bundles, exact linked raw native reports, both current canonical/JUnit/raw
control records, clean independent source review and the inherited UI audit are
retained locally. Missing or unavailable required evidence never counts as pass.
