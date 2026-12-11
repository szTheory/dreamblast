# V09 Host Demo — native scene host runbook and visible-result contract

**Lens:** native host / product-adopter. Read-only research for the v0.9
"Visible Result — PVR Test Card" milestone. No source, test, planning or commit
changes were made. Tags: `[S]` source fact in this repo · `[O]` project
observation/measured here · `[I]` inference/recommendation · `[U]` unknown ·
`[D]` owner decision.

**Bottom line:** the demo is buildable today from a fresh Release core with no
SH-4 toolchain, no network, no admin and no signing. The production scene host
opens a 672x592 window, draws the 320x240 RGB565 guest frame (a 16x16 green tile
on black) scaled 2x with nearest-neighbour, turns the tile red and plays a quiet
441 Hz square while Space is held, and resets on R. The native evidence at HEAD
is deliberately stale (`docs/verification.md:375`), so this milestone's first
deliverable should both show the owner and refresh that record.

## Demo contract

What "done" means for the first deliverable, stated so it cannot be overclaimed:

- **D1 — Owner-observed run.** At the current artifact the owner sees the window,
  the green tile, the red pressed state, a reset, and a clean close. This is an
  owner observation recorded in the milestone, not a test. `[I]`
- **D2 — Repeatable automated record at the same artifact.** The existing
  installed/relocated native journey passes and reports `window_visible=1`,
  exact raw RGB565 pixels, real Audio Queue callback consumption of the literal
  waveform, reset, and balanced synchronous close. `[S]` `[O]`
- **D3 — Reproducible runbook.** The next person can rebuild and launch from a
  clean tree in a handful of commands, with the stop and fallback written down.
  `[I]`
- **Explicit non-claims.** Audibility/device output, physical or Retina pixels,
  Dreamcast hardware timing, own-window OS key delivery on the final artifact,
  LaunchServices delivery, and general game compatibility stay unqualified. `[S]`

Adversarial check: a fixture demo proves the host path and the guest's own
pixels, not hardware or game support. Keep the wording "evidence, not a support
claim". `[I]`

## Exact build/launch commands

There are four native hosts under `tools/macos`; the owner demo wants the
**production scene host**, not the others. `[S]`

| Target | Source | Guest | Use |
|---|---|---|---|
| `dreamblast-scene-host.app` | `tools/macos` | pinned 484-byte scene guest | **the demo** |
| `dreamblast-host-selftest.app` | `tools/macos` + `host_selftest.m` | same 484-byte guest | scripted journey + optional ScreenCaptureKit capture |
| `dreamblast-interactive-host.app` | descriptor trio | 216-byte compiled guest | compiled-guest lane; reads a fixed 0x8c0300xx poll mailbox |
| `dreamblast-paced-host.app` | `tools/macos/paced` | 1,552-byte timer-paced guest | paced lane; direct-executable launch only |

Prerequisites `[S]`: macOS with the Apple SDK (AppKit, CoreGraphics,
AudioToolbox; ScreenCaptureKit only for the self-test target), CMake 3.26+,
Python 3.9+ standard library, arm64. The guest encoder is pure Python, so the
demo does **not** need the pinned GNU SH-4 toolchain. No network, no admin, no
signing/notarization, no quarantine (built locally). Measured here: macOS
26.6.2 arm64, CMake 4.4.3, Python 3.15.2, AppleClang. `[O]`

Commands, from the repo root (the README block, `README.md:498-510`):

```sh
# 0) only if the core evidence is stale (see preflight)
sh scripts/check.sh

# 1) encode the admitted 484-byte guest (pure Python; no toolchain)
python3 -I tools/encode_interactive_fixture.py \
  --source tests/test_interactive_devices.c \
  --case case_interactive_guest_words \
  --output build/interactive.bin

# 2) install the current Release package
cmake --install build --prefix "$PWD/build/dreamblast-sdk" --config Release

# 3) configure + build the native host (builds production and self-test apps)
cmake -S tools/macos -B build/macos-host \
  -DDreamblast_DIR="$PWD/build/dreamblast-sdk/lib/cmake/Dreamblast" \
  -DDreamblast_EXPECTED_PREFIX="$PWD/build/dreamblast-sdk" \
  -DDreamblast_EXPECTED_BUILD_ID="$(cat build/identity-Release.txt)" \
  -DDreamblast_GUEST_FILE="$PWD/build/interactive.bin" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build/macos-host --config Release

# 4) launch (owner-run, normal login session)
open "$PWD/build/macos-host/dreamblast-scene-host.app"
```

Expected artifacts `[S]`:

- `build/interactive.bin` — exactly 484 bytes,
  SHA-256 `0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007`.
- `build/dreamblast-sdk/` — installed static lib, public header, relocatable
  CMake package.
- `build/macos-host/dreamblast-scene-host.app` — production bundle; default guest
  at `Contents/Resources/interactive.bin`.
- `build/macos-host/dreamblast-host-selftest.app` — scripted bundle (links
  ScreenCaptureKit).
- `build/macos-host/CMakeCache.txt` — proves the prefix, build ID and guest path
  actually used.

Current state `[O]`: no app bundle and no installed SDK exist yet; `build/`
holds a fresh, passing full-tier Release check at
`dreamblast-c03b011f…325ff3` (156.05 s), and the tree is source-clean apart from
planning edits. So step 0 can be skipped if that evidence is still current.

## What the owner sees

Proven host/guest behavior at the code level `[S]`:

- **Window.** Title `Dreamblast — Interactive Scene`; content 672x592, resizable,
  minimum 512x472. `[S]` `SceneHost.m:1068-1078`.
- **Canvas.** 640x480 view (exactly 2x the 320x240 guest image) at window offset
  (16,96), drawn with `kCGInterpolationNone`, centred and letterboxed with the
  window background colour on resize. `[S]` `SceneHost.m:348-372,1082`.
- **Frame.** The guest configures only the four modelled PVR registers
  (`FB_CFG_1=0x5`, `FB_CFG_2=0x9`, `FB_SIZE=0x0013bc9f`, `FB_ADDR` 0 or
  `0x40000`) and writes one 16x16 RGB565 tile at (64,64). Everything else in
  VRAM is zero, so the owner sees a **black 320x240 field with one small green
  square** (0x07E0) at guest (64,64) → roughly 32x32 points at (128,128) in the
  canvas, i.e. left of centre and above the middle. `[S]` `README.md:136-144,274-276`.
- **Pressed state.** Holding Space sets the active-low A bit; on the next
  completed Maple GETCOND poll the tile becomes red (0xF800). Releasing returns
  it to green. Latency is a few 60 Hz ticks at most. `[S]` `SceneHost.m:423-465`.
- **PCM.** While A is held the guest enables the slot-0 direct-send level and the
  core loops a 100-sample PCM16 waveform of ±2048 per channel
  (`sample % 100 < 50 ? +2048 : -2048`), i.e. a **quiet ~441 Hz square wave**
  (2048/32768 ≈ 6% full scale, about -24 dBFS). Released → silence. `[S]`
  `src/dreamblast.c:512-570`, `tools/check_host.py:1175-1195`.
- **Audio path.** The host samples guest PCM at 44100 Hz stereo from wall-clock
  elapsed time (capped 100 ms/update, 2048 frames/update), copies in ≤512-frame
  chunks into a 2048-frame lock-free SPSC ring, and feeds three real Audio Queue
  buffers of 512 frames each. `[S]` `SceneHost.m:671-714,525-566`.
- **Status line.** `Starting scene…` → `Scene running · Audio Queue running`, or
  `Audio unavailable · queue error N; press Reset to retry.`, or
  `No guest frame · Waiting for the first guest frame.`, or a host/guest error
  with Reset still available. `[S]` `SceneHost.m:498-505,641-668`.
- **Controls.** Hold Space = A; R (key code 15) or the Reset button = restart
  (disposes the audio queue, resets the machine, replays 496 instructions,
  recreates audio). Losing key focus clears held input and submits neutral;
  regaining focus stays neutral until a new key-down. `[S]`
  `SceneHost.m:423-465,824-913`.
- **Close.** Closing the window runs `closeScene` (stop + synchronous dispose of
  the Audio Queue, destroy machine, free buffers); the app terminates after the
  last window closes. `[S]` `SceneHost.m:915-936,974-998`.

What is **not** proven by this run, and must be said plainly:

- **Audibility / device output.** The callback copies real waveform bytes into
  queue buffers; that does not prove speakers, volume, routing or that the owner
  hears anything. The current default output here is the built-in MacBook Pro
  speakers at 48 kHz; Audio Queue is configured at 44.1 kHz and converts `[O]`
  `[I]`. Treat "heard a tone" as a separate owner observation. `[S]`
- **Physical / Retina pixels.** Drawing is proven through the production
  `drawRect` path in an AppKit bitmap cache; the only real-window capture is the
  optional self-test path, and it may be unavailable. No capture exists in the
  production app. `[S]`
- **Hardware timing.** 60 Hz NSTimer + 1101 retired instructions/update is a
  declared host presentation policy, not Dreamcast cycles, vblank or frame rate.
  `[S]`
- **Fresh-artifact status.** `docs/verification.md:375` states the native-host
  evidence that hashes host source or host tools is stale after the revision-8
  change and was deliberately not refreshed. The demo is the first current-artifact
  visual run; D2 refreshes the record. `[S]`

## Foreground/bounded procedure

Standing owner preference is background-by-default on a shared Mac. A visible
demo is the genuine exception, so it must be announced and bounded. `[S]`
`AGENTS.md:56-60`, `.planning/AUTONOMY.md:151-157`.

**Preferred: owner-initiated (most reliable, no sandbox).**

1. Agent does preflight and the whole build in the background; it opens no
   window and takes no focus. (The build is pure CMake/Python.)
2. Agent announces: "Ready. This opens one window and takes focus for about 60
   seconds. Hold Space for red + tone; press R to reset; close the window to
   stop." Then hands over the single `open` command above.
3. Owner runs it from their own Terminal (a normal login session), observes,
   closes the window. Nothing is left running.
4. Agent records the owner's report (seen / not seen, heard / not heard) as an
   owner observation, separate from the automated evidence.

**Fallback: agent-launched, bounded, announced.** Only if the owner asks the
agent to do it: announce first, then start the executable **directly** with a
captured PID so the bound is exact and only that process is stopped:

```sh
"$PWD/build/macos-host/dreamblast-scene-host.app/Contents/MacOS/dreamblast-scene-host" &
PID=$!
# ... owner observes for <= 60 s; agent or owner closes the window, or:
kill "$PID"
```

Direct-executable launch is the route the paced lane uses and qualifies; it
avoids LaunchServices entirely (`docs/compiled-guest.md:273-281`). Bound to
60 s, hard cap 120 s. Stop by closing the window (clean path) or `kill "$PID"`
(process exit tears down the queue via the OS; acceptable for a demo, not the
clean path). Never pattern-kill.

**v0.4 LaunchServices history.** Direct executable startup aborted during AppKit
registration under an earlier harness launch context; from a normal login
session it starts. A command sandbox may deny LaunchServices even for a valid
bundle. That is why the owner's own Terminal is the preferred launch and the
direct executable is the fallback. `[S]` `docs/compiled-guest.md:273-281`.

**If the visible check cannot happen.** If `open` is denied and the direct
executable also aborts, do not fake it: run the background smoke (below), record
"owner visual confirmation unavailable", and leave D2 as the evidence. If Screen
Recording is denied, the demo is unaffected; capture is recorded unavailable and
no privacy setting is changed automatically. `[I]` `[S]`

## Automated evidence today

Two distinct mechanisms, easy to conflate:

**1. `window_visible` is the app's own AppKit observation, not eyes.** The host
writes `DBSceneHostFocusObservation` from `window.isVisible`, `isKeyWindow`,
`NSApp.isActive`, activation policy and key become/resign counts
(`SceneHost.m:1366-1379`). `tools/check_host.py` requires `window_visible == 1`
for the two production smoke launches (`bundle_default` and `--fixture`
override) and records focus availability separately for the installed self-test
(`check_host.py:1226-1238,1307-1309,1715-1729`). A visible window can still be on
another Space, behind another window, or on another display, so this is not a
claim about what the owner saw. `[S]`

**2. Capture pixels exist only in `dreamblast-host-selftest.app`.** The self-test
(`tools/macos/host_selftest.m`) calls nonprompting
`CGPreflightScreenCaptureAccess()`; if already authorised on macOS 14+, it finds
the exact visible window by window ID **and** owner PID, captures it with
`SCScreenshotManager captureImageWithFilter` as 32BGRA (bounded to 2048x2048 and
4M pixels), samples `tile_rgba` and `background_rgba`, hashes the image, then
discards the bitmap (`host_selftest.m:302-397`). `check_host.py` validates:

- method string `ScreenCaptureKit.SCScreenshotManager.captureImageWithFilter`,
  capture PID == launched app PID;
- window ID, geometry (canvas 640x480 points, scale 0.5–4.0, x≈y within 2%),
  image digest format;
- tile colour: green for neutral, red for pressed, alpha ≥240 with channel
  dominance; background near-black (≤32 RGB, alpha ≥240);
- a pass must not carry a failure reason (`check_host.py:726-791`).

**What can be unavailable, and how it must be reported.** Allowed reasons are
`screen_capture_access_denied`, `screencapturekit_unsupported`,
`own_window_not_found`; an unavailable result must carry one of those and must
**not** carry window ID, geometry, samples or digest
(`check_host.py:732-744`). It is recorded as observation outcome `unavailable`
with the exact reason, never as `executed_pass`
(`check_host.py:1030-1040,1884-1890`). Unavailability does not fail the journey,
but it can never count as pixel proof. A capture that was attempted and failed
(`executed_fail`, including the 2 s deadline) does fail. `[S]`

**Where the capture record lives.** Only `--stage all` writes the strict
`scene-qualification.json`, and only that record validates the capture
(`check_host.py:1821-1896`). `--stage package` still runs the installed
self-test and writes `report.json`, but does not assert capture. So:

- refresh native evidence (incl. capture): `python3 -I tools/check_host.py --stage all --build-dir build` — runs `scripts/check.sh` first (measured 156 s) then the package/native journey; run in the background.
- lighter package-only run: `--stage package` (requires a fresh-enough Release cache; may rebuild the core within its 25 s bound).

Both must be run before rebuilding the demo app if they rebuild the core, so the
installed SDK and the app pin the same final identity. `[I]`

**Important gap:** the production app has no capture and no auto-exit; the
self-test has capture but is a scripted journey. A demo screenshot is therefore
not produced by the current production path. `[S]`

## Milestone deliverables

Minimum that is genuinely useful, not ceremony `[I]`:

1. **Runbook section (required).** Extend the existing "Local macOS scene host"
   section (`README.md:492-548`) or add `docs/scene-demo.md` with: exact
   commands, expected sight/sound, controls, stop, LaunchServices fallback,
   capture-unavailable behaviour, and one plain sentence of proven vs unqualified.
   Also fix the stale "experimental API revision is 6" line (`README.md:345`;
   the header is 8). This is the highest-value artifact.
2. **Fresh automated evidence at the final reference (required).** Run
   `tools/check_host.py --stage all` once at the milestone's final artifact and
   record the outcome; this closes the explicit stale-evidence note at
   `docs/verification.md:375`. Prefer reusing the existing driver over a new one.
3. **Descriptor-based guest admission for the production scene host (required
   for the PVR test card).** `SceneHost.m` hard-pins `DB_HOST_GUEST_BYTES 484`
   and the old guest digest (`SceneHost.m:24,174-177,310-346`), so a new
   test-card image cannot load without a code change. Mirror the existing
   interactive descriptor (`Dreamblast_INTERACTIVE_GUEST_FILE/_BYTES/_SHA256`,
   `tools/macos/CMakeLists.txt:54-105`) onto the scene target, keeping the
   current values as the default. This is host-only, no Core change, and is the
   smallest change that makes the test card runnable in the demo host.
4. **Optional demo wrapper (only if it removes real friction).** A ≤100-line
   `tools/demo_scene_host.py` that checks the identity, builds if needed, runs
   the background smoke, prints the app path and the foreground command, and
   stops at that. Do not build a second harness; the existing driver already
   proves the semantics.
5. **Do not make screenshots a deliverable.** The capture bitmap is discarded and
   is local-only/rights-pending. Record the capture status (or reason) in the
   evidence; do not commit a PNG.
6. **Optional small host mode.** A `--run-ms N` auto-exit (or reusing the
   `--quiet-smoke --smoke-ms` machinery without muting) would make bounded
   demos exact without PID hunting. Recommend only if it stays a few lines.

PVR test-card constraints the host imposes, for discuss-phase `[S]`:

- Guest must stay in `DB_SCENE_PROFILE_ID`, loop forever consuming exactly the
  host's 1101-instruction budget (otherwise the status shows "Guest stopped"),
  and configure the four PVR registers so `db_copy_framebuffer` returns a valid
  320x240 RGB565, 640-byte-stride image (`SceneHost.m:769-800,619-669`).
- The interactive compiled host is **not** suitable: its update loop reads a
  fixed 0x8c030000..08 poll mailbox and fails with "no completed matching input
  poll" for a guest that does not implement that protocol (`SceneHost.m:736-768`).
- The paced host is **not** suitable: different guest, different target, direct
  launch only.

## Failure modes and preflight

Run this preflight before the demo; all of it is read-only or background. `[I]`

| Risk | Symptom | Preflight / mitigation |
|---|---|---|
| Stale build / identity drift | Startup alert "Dreamblast could not start"; or `db_build_identity` mismatch (`SceneHost.m:1005-1009`) | Confirm `build/evidence/check.json` is `passed` at `build/identity-Release.txt`; `git status --porcelain` shows no source edits. Rebuild + reinstall + rebuild host if either changed. |
| Wrong host target | "Guest stopped · no completed matching input poll" or wrong guest digest | Use `dreamblast-scene-host.app` with the 484-byte image; never the interactive or paced host. |
| Wrong guest image | Initialization error alert; no window | Use the bundled default, or `--fixture` only with the exact 484-byte admitted file. |
| LaunchServices denied | `open` exits non-zero, no window | Fall back to the direct executable path; if that aborts, use the background smoke and record visual unavailable. Prefer owner-run from a normal login session. |
| Focus stealing | The app activates on launch (`[NSApp activate]`, `SceneHost.m:938-960`) | Announce; bound to 60 s; prefer owner-initiated; do not launch while the owner is typing elsewhere. |
| Audio device / volume | Status "Audio unavailable · queue error N"; or silence despite callback | Confirm an output device (`system_profiler SPAudioDataType`), unmute, raise volume. Callback success ≠ audibility; record the owner's hearing separately. |
| Backgrounded app | Audio glitches or silence; updates may be coalesced | Keep the window frontmost during the demo; the 100 ms elapsed cap drops excess scheduling frames (`SceneHost.m:671-690`). |
| Screen Recording denied | Capture `unavailable: screen_capture_access_denied` | Demo unaffected; do not change privacy settings automatically; ask the owner only if they want a capture. |
| Window minimised/offscreen | Capture `own_window_not_found` | Keep the window visible and on-screen. |
| Multiple instances | Confusing windows; wrong PID stopped | Check `pgrep -fl dreamblast-scene-host` first; stop only the exact PID you started. |
| Wrong build cache config | `check_host.py` refuses to rewrite a non-matching cache | Use a dedicated `--build-dir`; do not reuse a Debug/sanitizer cache for Release. |
| Retina/scale assumptions | Pixels look 2x/4x larger than the guest grid | Expected: 320x240 image at 2x canvas, backing scale on top; physical pixels are unqualified. |

## Sources/evidence grade

- **`[S]` Source facts:** `tools/macos/SceneHost.h`, `tools/macos/SceneHost.m`,
  `tools/macos/CMakeLists.txt`, `tools/macos/host_selftest.m:302-397`,
  `tools/check_host.py` (validation and stage rules),
  `tools/check_interactive_host.py`, `tools/check_paced_host.py`,
  `src/dreamblast.c:512-570`, `include/dreamblast/dreamblast.h:28-43,120`,
  `tests/test_interactive_devices.c`, `README.md:47-64,492-548`,
  `docs/verification.md:287-414,860-880`, `docs/compiled-guest.md:262-299`.
- **`[O]` Measured/observed here (2026-12-10):** macOS 26.6.2 arm64, CMake
  4.4.3, Python 3.15.2; default output device built-in speakers (48 kHz);
  `build/evidence/check.json` passed full tier at identity `dreamblast-c03b011f…`,
  156.05 s; no app bundle or installed SDK present; source tree clean apart from
  planning edits.
- **`[I]` Inferences/recommendations:** the 441 Hz/quiet-tone perceptual
  description; the ordering "run automated check before installing the demo
  build"; the descriptor-admission change for the test card; the runbook shape.
- **`[U]` Unknown:** whether the owner hears the tone on their current output
  routing; whether Screen Recording is already authorised; exact AppKit behaviour
  of an unsigned direct-launched bundle on this macOS build; how long the
  self-test package journey takes on this host beyond the canonical 156 s.
- **`[D]` Owner decisions still needed:** see below.

Confidence: **HIGH** for the build/launch facts and the proven/unqualified
split (all read directly from code and docs); **MEDIUM** for the demo procedure
and deliverables (recommendations, not yet owner-selected).

## Open questions for discuss-phase

1. **Who launches the visible run — owner or agent?** Owner-initiated is more
   reliable and respects the shared-Mac preference; agent-launched needs an
   explicit announcement and PID bound. `[D]`
2. **Is the demo a one-off or a repeatable artifact?** If future milestones must
   re-run it, a small wrapper earns its keep; if not, the runbook alone is
   enough. `[D]`
3. **Refresh scope for native evidence:** `--stage all` (strict scene record +
   capture) vs `--stage package` (lighter, no capture assertion) at the final
   reference. Recommend `--stage all` once at closeout. `[D]`
4. **PVR test-card host admission:** descriptor defines on the scene target
   (recommended) vs a new target vs a 484-byte-compatible image. `[D]`
5. **Is "heard a tone" required for acceptance, or best-effort?** Recommend
   best-effort, recorded separately from D2. `[D]`
6. **Screenshot policy:** confirm no committed PNG; capture status/reason only.
   `[D]`
7. **Small host affordance:** add `--run-ms` auto-exit (bounded demos) now or
   defer? `[D]`
8. **Own-window OS key delivery:** is one authorised foreground event-injection
   run in scope, or does the demo stay visual-only? The existing own-window
   evidence is unqualified on the final artifact. `[D]`
