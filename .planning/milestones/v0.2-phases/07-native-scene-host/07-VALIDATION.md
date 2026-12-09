---
phase: "07"
slug: native-scene-host
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-11-10"
---

# Phase 7 validation contract

This is the executable sampling and source-coverage contract for HOST-01, HOST-02 and PKG-02. Assertions and current executed reports are recorded in 07-EVIDENCE.md and 07-REVIEW-FIXES.md. The real tracer and later independent controls retain useful RED/GREEN evidence.

## Infrastructure and feedback

| Property | Contract |
|---|---|
| Existing infrastructure | CMake 3.26+, CTest, strict C17, Python 3.9+ standard library; twelve canonical suites |
| Native infrastructure | Separate tools/macos C/Objective-C CMake project; AppKit, CoreGraphics, AudioToolbox system frameworks only |
| First tracer | `python3 -I tools/check_host.py --stage tracer --build-dir build` |
| Focused native check | `python3 -I tools/check_host.py --stage host --build-dir build` |
| Focused package check | `python3 -I tools/check_host.py --stage package --build-dir build` |
| Driver checks | `python3 -I tests/test_host_check.py` |
| Final native check | `python3 -I tools/check_host.py --stage all --build-dir build` |
| Canonical check | `sh scripts/check.sh` |
| Isolated sanitizer check | `DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` |
| Feedback budget | Target <60 seconds for warm tracer/host/package command; native process ≤12 seconds, queue callback wait ≤5 seconds, configure/build/consumer child ≤25 seconds each |
| Cold runs | Record cold configure/build separately; bounds remain enforced, and slow/missing evidence never becomes success |
| Platform prerequisite | Local macOS desktop and usable Audio Queue service; failed/unavailable initialization is recorded and cannot qualify a required seam |

After each task run its focused command. After Wave 1 run the focused native check; after Wave 2 run final native and both retained profiles. Run Release and Debug sequentially. Do not repeat unchanged build/install work per assertion. A measured failure, source change or independent review finding justifies a bounded targeted retest; waiting alone is not progress.

## Task verification map

| Task | Wave | Requirements | Threat refs | Automated command | Evidence / failure condition | Status |
|---|---|---|---|---|---|---|
| 07-01-01 | 1 | HOST-01, HOST-02, PKG-02 | T-07-01–06 | `python3 -I tools/check_host.py --stage tracer --build-dir build` | Installed API → actual queued events → literal guest output → production draw / real queue → synchronized close; wrong pixels/PCM, absent events/callbacks or timeout fail | Executed — see final evidence |
| 07-01-02 | 1 | HOST-01, HOST-02 | T-07-02–05 | `python3 -I tools/check_host.py --stage host --build-dir build` | Focus/reset/status/pacing/UI assertions; stale image, held A after resignation, overlapping restart or unbounded debt fails | Executed — see final evidence |
| 07-01-03 | 1 | HOST-01, HOST-02 | T-07-02–05 | `python3 -I tools/check_host.py --stage host --build-dir build` | Independent geometry, ring loss, error/lifetime and real callback observations; freed-state access or mirrored/smoothed output fails | Executed — see final evidence |
| 07-02-01 | 2 | PKG-02, HOST-01, HOST-02 | T-07-07, T-07-12 | `python3 -I tools/check_host.py --stage package --build-dir build` | Independent scene consumer and copied app work before/after relocation; source/foreign-prefix fallback or missing native observation fails | Executed — see final evidence |
| 07-02-02 | 2 | PKG-02, HOST-01, HOST-02 | T-07-08–10 | `python3 -I tests/test_host_check.py && python3 -I tools/check_host.py --stage package --build-dir build` | Exact identity controls and before/after source/artifact/run binding; generic failure, zero-only/stale/incomplete report fails | Executed — see final evidence |
| 07-02-03 | 2 | PKG-02, HOST-01, HOST-02 | T-07-09, T-07-11 | `sh scripts/check.sh && DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON && python3 -I tests/test_host_check.py && python3 -I tools/check_host.py --stage all --build-dir build` | Current twelve-suite Release/Debug results, final native report and documented limitations; missing retained criterion or identity drift fails | Executed — see final evidence |

The final command is an intentionally sequential aggregate; fast per-task commands supply early feedback. No task depends on an uncreated unmentioned test scaffold.

## Wave 0 test obligations inside the first tracer

- [x] Create tools/macos/host_selftest.m and tools/check_host.py before production expansion, run the real tracer command RED, and retain its actual failure cause.
- [x] First GREEN requires installed public API, ordinary NSApplication events, production canvas bitmap, real Audio Queue callback consuming independently checked nonzero guest PCM, ring boundary/copy assertions and synchronous disposal.
- [x] Do not substitute direct key/helper calls, directly invoked queue callbacks, host-generated pixels/oscillator or raw API tests for OS integration evidence.
- [x] Plan 02 begins RED for independent relocation, then adds tests/test_host_check.py false-green tests before evidence acceptance logic.
- [x] No dependency installation, mocked-positive native seam, generic foundation task or routine manual UAT is needed.

## Native semantic and lifetime checks

The exact guest stays 484 bytes, digest 0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007. Existing source, encoder, manifest, admission pins and revision 5 remain unchanged. Tests use independent literal expectations: work 1597/2698, source revision 260/516, black background, 16×16 tile at (64,64), neutral RGB565 0x07e0 and pressed 0xf800, silent initial four frames, then ±2048 stereo at the admitted 100-sample period. The app supplies no scene pixel or waveform data.

| Seam | Required observation | Negative or ownership assertion |
|---|---|---|
| Public scene API | Standalone C consumer checks complete frame, sample bytes and reset | Copied input/output mutation does not alter prior state; reset has no current frame and sample origin restored |
| Responder | Post key-down/up to NSApplication ordinary queue and pump its ordinary loop | Repeat/unknown key, lost key-up on focus loss, regain neutral, reset held, standard Reset Space activation |
| Production drawing | Same drawRect used by app draws guest snapshot into bounded bitmap | Independent expected rectangle/pixels at wide/tall/minimum/fractional/backing-scale geometries; row/channel/stride/orientation, black frame valid, no guest work on redraw |
| SPSC ring | 2048 stereo frames; 512 scratch; three 512 queue buffers; actual atomics lock-free | Empty/full/wrap/partial, ordered copied ownership, drop only new tail, underrun zero-fill, bounded counters |
| Actual Audio Queue | Queue-local volume 0, nonzero guest PCM, real callbacks with preallocated observed PCM bytes | No substitute callback; first error stops enqueue, explicit setup/start/allocation/enqueue failure handling; no machine/allocation/locking/logging/UI in callback |
| Reset/close | Stop producer, mark stopping, synchronous stop and disposal, retain state through return | Ring reset/free only after disposal; repeated real queue reset/close, callback while stopping, late update and partial setup cleanup |
| Host policy | 60 Hz cadence, bounded CPU slice, fractional 44100-Hz pacing, ≤100 ms admitted debt and ≤2048 audio frames/update | Stalls discard counted excess debt; loss/callback activity never invokes extra machine work or changes guest sample position |

Narrow failpoints exercise failures only. They never qualify the corresponding positive OS path. Record callback ordering with bounded preallocated observations, never a blocking callback test. Queue reuse proves buffer consumption, not audible output/device delivery. Bitmap drawing proves the production draw path, not actual-window capture.

## Explicit UI truths

All sixteen applicable considerations from the approved UI contract are measurable below. Each row is owned by 07-01-02/03 and executed by `--stage host`; the tests use the production controls/view, native text measurement and accessibility values. No subjective owner pass is required.

| Truth | Required observable state | Automated assertion |
|---|---|---|
| U01 | Before valid snapshot and after reset, no guest image; No guest frame plus waiting/reason | Image presence false and exact finite status transition |
| U02 | Initialization/reset shows Starting scene… with no stale image | Observe transaction states before first valid replacement |
| U03 | Guest/API/frame failure clears image with bounded recovery; audio-only failure retains current valid video with audio status | Narrow error failpoints and exact image/status state |
| U04 | Complete centered 4:3 nearest-sampled guest image, correct tile/background/orientation | Production bitmap independent RGB/position/edge checks |
| U05 | Fixed complete canvas accessibility label Dreamblast guest image, 320 by 240 pixels | Accessibility role/value equality; no path/data appended |
| U06 | Reset disabled during synchronous restart, re-enabled for another attempt | Observe disabled/re-enabled button and non-overlapping ownership |
| U07 | Reset remains available after recoverable error; old image is never current | Failure→retry lifecycle state and image validity checks |
| U08 | Complete Reset label visible at minimum/native focus size | Native button text metrics and accessibility title/frame |
| U09 | Every finite status with longest operation/signed code fits 480-point row in full | Measure strings with production native font in light/dark/minimum geometry; no truncation/ellipsis |
| U10 | No raw paths, fixture contents or arbitrary error strings in status | Finite-template membership with bounded operation/code fields |
| U11 | Hold Space: A · R: Reset and Reset fit at 512-point minimum width | Native layout/frame/text measurement, no overlap or clipping |
| U12 | Complete fixed key map is separately accessible with no user text | Exact accessibility/text values and separate element identity |
| U13 | Native title/close/resize present during startup; bounded pumping returns to event loop | Window style mask/controls plus queued event handled before deadline |
| U14 | Failure preserves close and recovery; close follows disposal-before-release | Error state plus real window close lifecycle observations |
| U15 | Native titlebar manages title width; important status/recovery visible in minimum content strip | Minimum layout and native chrome checks; all status templates fit |
| U16 | Fixed title Dreamblast — Interactive Scene, no fixture path/arbitrary content | Exact window title before/after fixture/error/reset states |

Also assert initial content 672×592 pt, minimum 512×472 pt, 640×480 pt initial image area, 16 pt insets, 64 pt control strip, standard fonts/colors, native focus traversal and immutable provider lifetime. These extend the explicit truths rather than substituting raw-frame tests for host layout.

## Independent package/evidence controls

Fresh temporary standalone consumer and host copies must use only explicit installed/relocated paths. Hide the original prefix, disable registries/environment/package-root fallback and validate imported real paths/dependency surfaces. Otherwise-valid stale metadata must fail at configure identity validation; otherwise-valid foreign archive must configure and link before exact runtime return 73 and stderr Dreamblast runtime identity mismatch. A generic compiler/link/loader error is not a passing control.

Reports use a fresh run ID, complete unique executed observation inventory and before/after binding. Separate core source/configuration ID, installed/relocated archive SHA256, host source/CMake/configuration/compiler, app/executable content SHA256, recursive verification sources and unchanged source/encoder/manifest/guest digests. Missing, skipped, unavailable, stale, duplicate, wrong-run or changed-artifact evidence cannot pass. Record named failure stage/category and process duration even on failure. Reports/docs use portable relative labels; keep workspace paths/private inventories out of shareable artifacts.

## Multi-source coverage audit

| Source | Item | Plan/task coverage | Status |
|---|---|---|---|
| GOAL | Usable native control of original scene with queued audio | 07-01-01 through 03; final 07-02-03 | COVERED |
| GOAL | Real responder/drawing and clean close | 07-01-01/02/03 | COVERED |
| GOAL | Bounded PCM queue, callback constraints and non-mutating presentation loss | 07-01-01/02/03 | COVERED |
| GOAL | Relocated public consumer, exact identity controls and C-only Core export | 07-02-01/02 | COVERED |
| REQ | HOST-01 | 07-01-01/02/03; 07-02-01/03 | COVERED |
| REQ | HOST-02 | 07-01-01/02/03; 07-02-01/03 | COVERED |
| REQ | PKG-02 | 07-01-01 installed tracer; 07-02-01/02/03 | COVERED |
| RESEARCH | Separate optional AppKit/CoreGraphics/AudioToolbox installed consumer | 07-01-01; 07-02-01 | COVERED |
| RESEARCH | Ordinary AppKit event dispatch and independent production RGB565 drawing | 07-01-01/02/03 | COVERED |
| RESEARCH | SPSC storage, private serial queue, lock-free atomics, bounded sample pacing | 07-01-01/02/03 | COVERED |
| RESEARCH | Dispose(true) ends old consumer before ring reset/storage release; stop alone insufficient | 07-01-01/02/03 | COVERED |
| RESEARCH | Queue callback consumption is not audibility; bitmap is not window capture | Both plans verification/docs; 07-02-03 | COVERED |
| RESEARCH | Exact fixture/pins/rights, revision 5 and Core sources unchanged | Both plans constraints; 07-02-03 regression | COVERED |
| RESEARCH | Relocated copied consumer, fallback/identity controls and separate host/core/artifact bindings | 07-02-01/02 | COVERED |
| RESEARCH | Fresh bounded failures, preserve twelve-suite portable gate, opt-in local host check | 07-01-01; 07-02-02/03 | COVERED |
| CONTEXT | D-01 optional installed-only host, unchanged core/revision/fixtures | 07-01-01; 07-02-01/03 | COVERED |
| CONTEXT | D-02 exact local bundled guest, bounded override, guest-only A/V | 07-01-01; 07-02-01/03 | COVERED |
| CONTEXT | D-03 native geometry/appearance/text/Reset | 07-01-02/03, U08/U11/U13/U15/U16 | COVERED |
| CONTEXT | D-04 ordinary keys, repeats/focus/neutral/reset/accessibility | 07-01-01/02/03, U05/U06/U12/U14 | COVERED |
| CONTEXT | D-05 serialized machine, immutable frame, independent RGB565, no stale image/work in draw | 07-01-01/02/03, U01–05 | COVERED |
| CONTEXT | D-06 bounded cadence/sample policy and discarded debt | 07-01-02/03; 07-02-03 docs | COVERED |
| CONTEXT | D-07 fixed SPSC/scratch/buffers, atomics/callback/counters | 07-01-01/03 | COVERED |
| CONTEXT | D-08 new-tail drop, underrun silence, errors, quiet real callback | 07-01-01/02/03 | COVERED |
| CONTEXT | D-09 full synchronous disposal before reset/free, all reset anchors/input/image | 07-01-01/02/03 | COVERED |
| CONTEXT | D-10 diagnostic retained, relocated scene host and exact identities | 07-02-01/02/03 | COVERED |
| CONTEXT | D-11 early real seams, bounded failure categories, separate identities, no manual UAT | Both leading tracers; 07-01-03; 07-02-02 | COVERED |
| CONTEXT | D-12 twelve portable suites unchanged, focused opt-in check and honest Phase 8 boundaries | 07-01-01/03; 07-02-02/03 | COVERED |

No source item is missing. Deferred Phase 8 actual-window capture, optional loopback, broader qualification negatives, recurring host CI and artifact-bound measurement program are excluded intentionally. Future playable/general hardware/device/host/publication work is not admitted into this phase.

## Dependency and ownership audit

| Plan | Needs | Creates | Wave / coupling |
|---|---|---|---|
| 07-01 | Verified Phase 6 public SDK/guest, approved native contract, local system frameworks | Production native app, real-seam assertions and opt-in driver | Wave 1; no checkpoint |
| 07-02 | 07-01 production app/driver contract and actual native observations | Independent scene consumer, relocated journey, exact evidence controls and docs | Wave 2; depends on 07-01 and shares tools/check_host.py |

Each task modifies at most five explicit files. Plan 01 owns five files; Plan 02 has three focused slices touching at most four each. Estimates use measured calibration factor 1, sample count 0, confidence low; no claimed historical accuracy. There is no same-wave file conflict or parallel mutation of core/fixtures. Plans require no third-party package install or owner action. Independent verifier owns earlier Phase 5/6 dated regression notes/fingerprint refresh using the retained final reports; an actual failed criterion remains a fixable gap, not a stale-hash exemption.

## Sign-off and remaining observations

- [x] First tracer RED and actual OS-seam GREEN recorded.
- [x] Every task automated verification executed with fresh run/artifact binding.
- [x] U01–U16 and native ownership/geometry/error assertions executed.
- [x] Installed/relocated scene and app plus exact identity controls executed.
- [x] All twelve retained suites pass sequential Release and isolated Debug sanitizer checks.
- [x] Independent source review/verification completed; affected earlier verifier fingerprints refreshed from current evidence.
- [x] No missing/skipped/unavailable required evidence is labeled passing.
- [x] Validation completion fields updated from actual results.

Routine manual-only verifications: none. Actual-window capture and optional loopback belong to Phase 8 and are not Phase 7 pass criteria. Publication, redistribution, physical hardware and protected content remain outside current authority. The orchestrator proceeds to independent plan checks and authorized execution; no owner action is needed.


## Closeout coverage reconciliation — 2026-11-10

The independent verification and retained-regression records confirm every selected
requirement has an executable behavioral test in the fresh fourteen-suite profiles
and applicable real-native journey. No missing, partial or manual-only requirement
was found. The validation lifecycle label is reconciled to validated for the
milestone scanner; test/implementation content and prior evidence are unchanged.

## Validation Audit 2026-11-10

| Metric | Count |
|---|---|
| Gaps found | 0 |
| Resolved | 0 |
| Escalated | 0 |
