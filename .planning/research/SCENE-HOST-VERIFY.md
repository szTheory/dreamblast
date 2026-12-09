# Scene Host and Verification Recommendation

**Scope:** Original controller-driven scene, portable C17 machine, raw guest
audio/video and a real local macOS developer window.
**Researched:** 2026-11-09
**Confidence:** Medium. The platform APIs are documented and installed locally;
Dreamblast has not built this host or selected the scene's machine profile.

## Recommendation

Keep Dreamblast's portable C core and add a macOS-only Objective-C host target
using AppKit for the window and key events, CoreGraphics for drawing the core's
raw frame, and Audio Queue Services from AudioToolbox for PCM playback. These are
system SDK frameworks, so a local host can exercise real OS presentation without
adding a third-party dependency to the core or its installed package. CMake
supports Objective-C and framework linking; enable Objective-C only when this
optional host target is selected. Build the host as a CMake macOS application
bundle so it has the expected GUI launch path; keep it as a local developer
artifact until publication is authorized. Do not make AppKit or Objective-C
usage requirements of Dreamblast::Core.

This is a developer window for the selected local macOS route, not a product
frontend or a cross-platform UI commitment. SDL3 is the right fallback if the
accepted milestone expands to Windows/Linux presentation: it already combines
window, keyboard and audio APIs, but adds a versioned package/runtime dependency
and setup requirements to each consumer and any CI job. SDL3 3.4.10 and its CMake
package are installed locally; local presence is not a reproducible dependency
policy. A browser/WebAssembly host would add a separate build, input, audio and
deployment surface without serving the current native-consumer goal.

The local environment check found Apple Clang 21, CMake 4.4.3, macOS SDK 26.5,
AppKit and AudioToolbox frameworks, on arm64 macOS 26.6.2. These are availability
observations only; no AppKit window, audio queue, SDL host, or GUI test was built.

## Contract to implement

Keep ownership and time explicit in the public C API. The current API is an
experimental direct-load diagnostic: its budget counts retired SH-4 instructions
and it has no logical input or A/V surface. Do not reuse that instruction count
as a Dreamcast clock.

- Add a named machine/boot/input profile and logical controller state. Model the
  first selected controller with defined digital button bits, signed axes, and
  unsigned triggers; do not expose keyboard keys in the core API. Keep port/unit
  topology profile-owned so later Maple devices do not get flattened into one
  pad.
- Define the input sampling point in guest terms. The host submits a complete
  logical state before a bounded advance; the core holds that state until
  replaced and exposes it to guest software only at emulated controller polls.
  A replay records the ordered input states at the corresponding guest-time
  boundaries. Do not sample the host clock or physical input inside device code.
- Advance by a bounded, integer, profile-declared guest time unit driven by the
  core scheduler. Return requested and actual guest time and an explicit stop
  reason, with no hidden overshoot. The selected console profile must establish
  the clock relationships before choosing a tick rate or frame quantum; retired
  instructions, host elapsed time and display refresh are not substitutes.
- Expose raw video and audio with caller-owned bounded buffers. Every video
  result needs width, height, row stride, pixel format, frame/field identity and
  valid byte count. Every audio result needs sample format, rate, channel layout,
  frame count and valid byte count. Set byte order, row origin, alpha behavior
  and interleaving explicitly. Keep exact A/V format/cadence profile-specific.
- Provide profile maximum-output bounds and refuse insufficient capacities
  before guest advancement, or define an equally explicit bounded queue and
  backpressure contract. Never allocate from guest-provided dimensions or grow
  without a cap. Success alone makes output counts valid; refused calls preserve
  machine and caller output state. Guest faults remain explicit run results.
- Reset/replacement must clear pending input, scheduler/device state and queued
  output according to the named profile. Invalidate borrowed output pointers
  explicitly if any are used; caller-owned copies fit the existing API's
  ownership style. Host shutdown stops and disposes audio before destroying the
  machine.

The host maps ordinary window key events to the logical state and presents
frames on AppKit's main thread. A preallocated bounded ring separates the
emulation thread from the Audio Queue callback; the callback must not allocate,
block, log, or call back into the machine. Document host-side underrun/overflow
behavior (silence or dropped host output) without changing guest device time.
Wall-clock pacing belongs to the host and may request bounded guest work; it
must not drive device semantics.

Use a simple resizable window with stable aspect handling, visible scene/profile
status and a short key map. Keep keyboard controls discoverable and window-scoped;
do not install global key hooks. AppKit supplies accessibility support for
standard controls; give the custom canvas an appropriate accessible description
and expose status text through standard accessible elements. Closing the window
must stop guest execution and drain/stop audio cleanly.

## Verification and acceptance

Use an original, rights-admitted guest scene with a separately authored expected
result. Pin source revision, toolchain, build recipe, generated binary and asset
digests, and permission for each included item. A KallistiOS scene is only a
fixture lead until its exact revision and each code/asset/binary right are
admitted. No firmware, commercial game, user save or protected SDK content is
needed for this first host path.

| Boundary | Automated evidence |
|---|---|
| Guest/device | Fresh instance, fixed logical input, bounded execution, semantic continuation and exact raw frame/audio predicates; retain raw output and separate hashes. |
| Public API | Two-instance isolation; copied guest/input/output ownership; valid and invalid input; boundary sampling; fixed time continuation; reset and replacement; exact output-capacity and malformed-image postconditions. |
| Installed host consumer | Build outside the source/build trees using only the installed, then relocated, Dreamblast::Core package and system frameworks. Fail on stale identity, source/build fallback, missing dependency declaration, wrong framework link, or a host compiled against private core headers. Keep the exported core package free of AppKit/SDL requirements. |
| Host integration | Deliver key events through the window responder path, verify logical mapping, draw a known independently specified frame, enqueue a known non-silent PCM pattern, and exercise close/reset/underrun paths. |
| Actual presentation smoke | Launch the host with the admitted scene, capture the actual window, and check semantic screen regions against an independent oracle. Where macOS capture is unavailable or denied, report that evidence as unavailable; a draw callback or off-screen image is not proof that a window appeared. Record Audio Queue status and callback consumption. If a supported system loopback capture is available, check for the expected signal; otherwise report only that host APIs accepted and consumed PCM buffers. |

Negative controls should include wrong expected pixels/samples, blank frame,
missing video/audio, silence, no controller response, malformed guest, invalid
profile/input, insufficient output capacity, timeout, failed host initialization,
stale/foreign identity, missing test output and a harness crash. These must fail
through explicit semantic or host-error outcomes. Expectations must be independent
of the renderer/audio implementation; hashing an implementation's own output
only proves repeatability.

Keep evidence claims separate:

1. Deterministic guest execution and raw output passed.
2. AppKit accepted and drew the frame.
3. A capture of the actual app window contains the expected scene.
4. Core Audio accepted PCM and its callbacks consumed buffers.
5. A loopback captured signal reached the system output mix.
6. A person heard the intended sound or judged its quality.

Items 1–5 can be automated when their respective OS capture surface is available;
none alone proves item 6. Avoid routine manual UAT. Human listening is needed only
if the milestone makes an audibility or subjective-quality claim; do not make that
claim a pass condition for the first scene. A screenshot of the actual window is
sufficient evidence for visible local presentation, without asking a person to
judge pixel quality.

Add a focused macOS host check when implementation starts, because the current
Linux GCC/Clang CI cannot compile or execute AppKit/AudioToolbox code. Measure its
wall time and retain it only for distinct AppleClang/framework/host failures.
Keep it focused on the host, its API consumer and unique platform seams; do not
duplicate broader tests without a failure-class reason. Hosted CI remains behind
the existing separate authorization gate. Do not add caches, package installs or
an expanded platform matrix before measured need.

## Identity, security and open decisions

The existing core build identity binds the public header, machine source,
CMake/package recipe and toolchain configuration. The verification-source
inventory already hashes the tests, tools and build recipes. When adding the
scene, include host sources and host CMake configuration in verification
identity, and bind the guest source, scene assets, encoder/build tools and rights
manifest by exact digest in the host/fixture evidence. Keep the core identity
separate from the host executable identity so a UI-only change does not imply a
different guest machine. Extend exact-artifact measurements to the host only if
host performance becomes a decision; keep emulator throughput, display timing,
audio callback timing and CI critical path as distinct measurements.

Treat selected guest binaries, image metadata and future disc/container files as
untrusted. Read only explicit paths, enforce file/image/output limits before
allocation, check integer arithmetic and fail without replacing the active
session. The API is not a sandbox. Keep dependencies and copied code tracked;
if SDL is later selected, pin its source/package version, license/provenance and
runtime packaging, then include it in consumer and supply-chain checks.

The scene profile, timing unit/clock ratio, output geometry/formats, guest
toolchain and fixture rights remain phase decisions. The local LibFuturo fit
record describes an experimental contract without a Dreamcast profile, analog
input, general disc source or qualified Dreamcast A/V route; it does not remove
the need for a truthful native API.

## Public sources

- Apple [NSWindow](https://developer.apple.com/documentation/appkit/nswindow),
  [NSEvent](https://developer.apple.com/documentation/appkit/nsevent), and
  [AppKit accessibility](https://developer.apple.com/documentation/appkit/accessibility-for-appkit)
  document native windows, responder-delivered keyboard events and accessibility
  support.
- Apple [Audio Queue Services](https://developer.apple.com/documentation/audiotoolbox/audio-queue-services),
  [AudioQueueNewOutput](https://developer.apple.com/documentation/audiotoolbox/audioqueuenewoutput%28_%3A_%3A_%3A_%3A_%3A_%3A_%3A%29),
  and [AudioQueueOutputCallback](https://developer.apple.com/documentation/audiotoolbox/audioqueueoutputcallback)
  document C playback queues and reusable output buffers.
- CMake [enable_language](https://cmake.org/cmake/help/latest/command/enable_language.html)
  lists Objective-C support (added in CMake 3.16), and
  [target_link_libraries](https://cmake.org/cmake/help/latest/command/target_link_libraries.html)
  documents linking system frameworks. Its
  [MACOSX_BUNDLE property](https://cmake.org/cmake/help/latest/prop_tgt/MACOSX_BUNDLE.html)
  builds a GUI application bundle.
- SDL [overview](https://wiki.libsdl.org/SDL3/FAQGeneral),
  [window creation](https://wiki.libsdl.org/SDL3/SDL_CreateWindow), and
  [CMake integration](https://wiki.libsdl.org/SDL3/README-cmake) document the
  cross-platform alternative and its explicit package/target setup.
- [Dreamcast controller fields](https://kos-docs.dreamcast.wiki/structcont__state__t.html)
  support modeling digital buttons, axes and triggers as separate logical values.
  KOS interface evidence does not specify full Maple wire behavior or qualify a
  Dreamblast implementation.
