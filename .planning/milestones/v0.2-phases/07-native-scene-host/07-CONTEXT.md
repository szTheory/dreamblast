# Phase 7: Native Scene Host — Context

**Gathered:** 2026-11-10
**Status:** Ready for UI contract and planning

<domain>
## Phase Boundary

Deliver the selected original scene through one usable local macOS AppKit window
and bounded Audio Queue bridge, using a fresh installed/relocated public SDK.
Requirements HOST-01, HOST-02 and PKG-02 are fixed by ROADMAP.md. Keep the portable
C17 core and existing diagnostic/scene qualification intact. No new dependency,
general console feature, publication or physical test is selected.
</domain>

<decisions>
## Implementation Decisions

### Host boundary and scene ownership

- **D-01:** Use a separate optional host CMake project under tools/macos with
  private Objective-C/AppKit/CoreGraphics/AudioToolbox system frameworks. It finds
  the installed Dreamblast::Core package; no source-tree core fallback or exported
  framework/Objective-C dependency. Keep core API revision 5 and all existing
  admitted fixture sources, recipes, bytes and pins unchanged.
- **D-02:** Use the admitted 484-byte original interactive guest, staged by the
  bounded existing encoder/admission path for local use. Bundle that exact local
  artifact for a useful double-clickable development app; do not add binary data
  to Git or infer redistribution rights. An optional explicit fixture argument
  must be bounded and fail visibly when absent/invalid. Guest VRAM and guest
  sound RAM/registers alone supply scene pixels and PCM.

### Window, controls and presentation

- **D-03:** Standard resizable single NSWindow with native title/close controls,
  centered aspect-fit 4:3 canvas, interpolation disabled, system text and Reset
  button. Initial guest image is about 640×480 logical points plus controls;
  minimum size keeps key map/status/reset readable. Use native appearance and
  system typography; no artwork, custom font, menu system or dependency.
- **D-04:** Show “Hold Space: A · R: Reset” and a concise visible scene/audio
  status. Space key-down/up maps to copied controller A through the ordinary
  application/window responder path, with no global/local event monitor. Ignore
  repeat bookkeeping; unknown keys leave input unchanged. Clear held keys and
  submit neutral input on focus loss, reset and close. Regain focus neutral.
  Reset button and R perform the same reset; standard controls remain accessible.
- **D-05:** Main-thread coordinator serializes all machine calls. The canvas
  owns an immutable copied snapshot/provider; drawRect only draws it and never
  executes guest work. Use explicit RGB565 LE CoreGraphics metadata, no smoothing,
  correct row orientation and independent green/red/background pixel checks.
  Invalid/missing output clears the guest image and gives explicit status;
  never advertise a stale last frame as current. Expose/resize does no guest work.
- **D-06:** Host presentation cadence and monotonic sample pacing are explicit
  bounded host policy, separate from CPU retired instructions and snapshots.
  Coordinate copied input, bounded guest execution, copied frame and bounded
  sample production; no cycles, VBlank, hardware A/V synchronization or game-speed
  claim. Bound catch-up after stalls and record discarded host scheduling debt;
  do not let elapsed time trigger unbounded CPU/audio work.

### Audio and lifetime

- **D-07:** Preallocated 2048-frame stereo PCM16LE SPSC ring, 512-frame producer
  scratch block and three 512-frame Audio Queue buffers. One serialized machine
  producer and a private serial dispatch callback queue. Use acquire/release
  C11 atomics and require the used atomics to be lock-free before starting.
  Callback copies existing PCM, zero-fills underrun and re-enqueues; it performs
  no allocation, waiting/locking, logging, UI access or machine call. Record
  underrun/drop/enqueue-error/consumption counters with bounded atomic storage.
- **D-08:** Overflow drops the new presentation tail and counts it; underrun
  emits silence rather than stale samples. Neither loss policy changes guest
  state or invokes extra machine work. Check all setup/enqueue/start statuses;
  callback only records the first error and stops re-enqueueing, then the
  coordinator handles visible error and cleanup. Automated queue smoke uses
  this queue's volume=0, requiring real nonzero guest PCM and actual system
  callbacks. Do not change global volume or require owner listening.
- **D-09:** Stop producer first. For reset/close mark callback state stopping,
  synchronously stop and dispose from the control thread outside callbacks,
  retaining all callback state through disposal return. Reset may recreate the
  queue; clear ring indices only after the old consumer is quiescent. Reset also
  clears held input, machine/device/sample state, stale image and pacing anchors.
  Close invalidates updates, disposes audio, then destroys machine/storage and
  exits. Explicit failure paths use the same ownership order. A mere stop-begun
  flag is not permission to free callback storage.

### SDK and automated evidence

- **D-10:** Retain the existing diagnostic package journey. Add a copied fresh
  standalone scene host consumer built against only an installed, relocated
  package with original prefix hidden and registries/environment fallbacks
  disabled. Validate imported paths, expected API/build identity and no exported
  host-framework dependence. Exercise the public scene API through the exact
  guest, then actual host seams; otherwise-valid stale metadata and a foreign
  archive must fail for their expected configure/runtime identity reason.
- **D-11:** Establish automated ring, responder, production drawing, real queue
  callback and reset/close checks early. Post synthetic events to NSApplication's
  ordinary queue rather than directly calling a key helper. Render the same
  production canvas into a bitmap and compare independent position/colors.
  Bound every wait and distinguish initialization, guest, oracle, timeout and
  harness failure. Retain source/core/archive/host/fixture identities separately.
  Reuse current meaningful evidence rather than duplicate builds. No manual UAT.
- **D-12:** Portable canonical checks retain all twelve suites. Add a focused
  opt-in local native-host check in this phase; Phase 8 incorporates recurring
  qualification/CI/measurements. Drawing-path evidence is not actual-window
  capture, queue reuse is not audible playback, and an unavailable platform
  observation never counts as passed. Phase 8 handles available actual capture
  and optional loopback. Preserve explicit hardware, rights and publication gaps.

### Agent's Discretion

Automatically apply these coherent recommendations within selected scope.
Choose small concrete file seams, exact bounded host budgets/timeouts and
native layout constants in the UI contract/plans. Prefer plain local code to
another dependency. No material owner decision remains for this phase.
</decisions>

<canonical_refs>
## Canonical References

- AGENTS.md and .planning/AUTONOMY.md — owner direction and automation boundaries.
- .planning/PROJECT.md, .planning/ROADMAP.md, .planning/REQUIREMENTS.md — selected
  milestone, fixed phase outcome and full Dreamcast goal.
- .planning/LESSONS.md — bounded research, real semantic mutations and regression.
- .planning/research/PHASE7-WINDOW-DECISION.md — native UI/drawing/input choices.
- .planning/research/PHASE7-AUDIO-DECISION.md — queue/ring and Apple lifecycle.
- .planning/research/PHASE7-SDK-VERIFY.md — relocated consumer and evidence seams.
- .planning/research/SCENE-HOST-VERIFY.md — prior selected host scope.
- .planning/phases/06-interactive-guest-journey/06-01-SUMMARY.md and
  .planning/phases/06-interactive-guest-journey/06-02-SUMMARY.md — delivered guest.
- .planning/phases/06-interactive-guest-journey/06-VERIFICATION.md — verified API.
- include/dreamblast/dreamblast.h and docs/verification.md — public contract.
- tests/fixtures/sh4/interactive.json, tools/encode_interactive_fixture.py and
  tests/test_interactive_fixture.py — immutable admission and actual guest recipe.
- tests/test_package.py, tests/consumer/CMakeLists.txt and tests/consumer/main.c
  — isolated package/identity controls to preserve.
</canonical_refs>

<code_context>
## Existing Code Insights

tools/measure.py recursively binds tools/tests/include/src/cmake/scripts inputs;
tools/macos is covered without folding UI sources into Core's build ID. The
existing core export is C-only. Check helpers already require fresh exact JUnit,
inventory and artifacts. The original guest reaches setup at 496 retired and
poll/draw waypoints at 1597 then 2698; its loop is 1101 instructions. It draws a
16×16 green/red tile at (64,64) and a 100-sample ±2048 cue. Reuse independent
literal expectations and explain any host coordination separately from hardware.
</code_context>

<specifics>
## Specific Ideas

Three focused independent role passes considered native usability/accessibility,
graphics, real-time audio, ownership/security, packaging and meaningful testing.
Parent adversarial synthesis chose disposal before ring reset to remove callback
lifetime ambiguity, explicit no-frame state, native responder dispatch and
separate actual-capture claims. A throwaway CoreGraphics probe successfully drew
literal RGB565 green/red to RGBA (00ff00ff / ff0000ff) on this machine; enum/header
availability alone was not treated as rendering success. Further fan-out would
not change a selected choice or required check, so discussion stops here.
</specifics>

<deferred>
## Deferred Ideas

Phase 8 actual-window availability, optional loopback, qualification negatives,
opt-in CI and artifact-bound measurements. Later playable software, broad CPU/
device accuracy, boot/media/VMU, other hosts, LibFuturo adoption and publication
remain outside this phase. No todos folded into extra scope.
</deferred>
