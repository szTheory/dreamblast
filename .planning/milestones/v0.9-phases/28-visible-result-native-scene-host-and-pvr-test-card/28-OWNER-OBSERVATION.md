# Phase 28 Owner Observation — Existing Native Scene Host

**Recorded:** 2026-12-10
**Scope:** VIS-01 evidence for the existing native scene-host journey at a freshly recorded artifact.
**Status:** Phase-local planning observation record. It is not a qualification, not a suite result and not a
public artifact. The automated journey below is the measured record; the owner observation is separate and
appears at the end of this file.

## Automated journey at the fresh artifact

### Command and run identity

- Command: `python3 -I tools/check_host.py --stage all --build-dir build-p28-journey`
- Run id: `4191b6a1d4794d519b5610b0f13900c2`
- Run directory: `build-p28-journey/host-check/runs/4191b6a1d4794d519b5610b0f13900c2`
- Host report: `build-p28-journey/host-check/runs/4191b6a1d4794d519b5610b0f13900c2/report.json`
- Core build id: `dreamblast-c03b011fdcc68194854ecb867caef467940a58e301c395bc309f324261325ff3`
- Configuration: `Release`; API revision 8; admitted guest SHA-256
  `0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007` (484 bytes)
- The stale `build-phase9-core` directory was not used and is not presented as the current artifact.

### Canonical full check

- Canonical check run id: `af434329a2a7467ea8e8d7f51ed53d9e`
- Outcome: `passed`; configuration `Release`; 78 executed suites; total 95.93820408300962 s
- Evidence: `build-p28-journey/evidence/check.json`
  SHA-256 `22848056c90fa284be690147599f94bf77c295d5dbb3f3940b340cc65e54536b`
- JUnit: `build-p28-journey/evidence/ctest.xml`
  SHA-256 `7c2822e729c8e4133a76ae43e85f6a80519b2fac48408099c324c45f443742c6`
- The canonical driver's final PASS line, verbatim:
  `PASS: fresh executed evidence validated; timings in build-local evidence/check.json`
  (the retained `canonical_check` stage records category `PASS`, exit code 0)

### Installed and relocated SDK consumers

- `installed_scene_consumer`: `executed_pass` —
  `PASS: independent scene consumer; revision=8 neutral=1597 pressed=2698 pcm=4..207 reset=no-output`
- `relocated_scene_consumer`: `executed_pass` — `relocated consumer configured, linked and passed`
  (original installed prefix hidden while the relocated consumer configured and ran)
- `stale_metadata_control`, `foreign_archive_control`, `wrong_expected_pixel_control` and
  `wrong_expected_pcm_control`: `executed_pass` with their named rejection reasons.

### Native report observations

Native report: `build-p28-journey/host-check/runs/4191b6a1d4794d519b5610b0f13900c2/installed-native-result.json`
(recorded in `scene-qualification.json` as `native.report_path`).

- `window_visible`: `1`
- Raw RGB565 pixels (the exact raw values from the 153,600-byte 320×240, 640-byte-stride frame):
  - neutral: `frame_data_pixel=2016` and `provider_data_pixel=2016` (`0x07E0`, green)
  - pressed: `frame_data_pixel=63488` and `provider_data_pixel=63488` (`0xF800`, red)
  - both checkpoints: `bytes_per_row=640`, `bits_per_pixel=16`, `width=320`, `height=240`
  - independent AppKit bitmap tiles: neutral `[0.5133143663406372, 0.9685172438621521,
    0.36825093626976013, 1]`, pressed `[0.9437933564186096, 0.2930677831172943,
    0.17751452326774597, 1]`
- Real PCM callback consumption: `callback_entries=75`, `callback_exits=75`,
  `callback_consumed_frames=15852`, `callback_zero_fill_frames=5140`,
  `produced_sample_frames=24065`, `produced_sample_bytes=96260`
  (`pcm_diagnostics`: `guest_frames_checked=224`, `captured_frames=512`,
  `ring_copied_frames=512`, `silent_frames_checked=288`)
- Reset: `reset_count=4`; observation `reset_postconditions` `executed_pass` —
  `R and Reset button completed; resets=4`
- Clean synchronous close: `callbacks_balanced_at_dispose=1`,
  `synchronous_dispose_succeeded=1`; observation `synchronous_close` `executed_pass`
- Native negative controls `input_response_control`, `blank_output_control` and
  `missing_output_control`: `executed_pass` with their distinct named failure reasons.

### Own-window capture outcome

- Method: `ScreenCaptureKit.SCScreenshotManager.captureImageWithFilter`, bound to the launched PID.
- Neutral checkpoint: `status=unavailable`, `reason=screen_capture_access_denied`
- Pressed checkpoint: `status=unavailable`, `reason=screen_capture_access_denied`
- `unavailable` is **not** a pass. No screen-capture image, geometry or pixel sample was produced, and no
  screenshot is presented as pixel proof. The raw RGB565 pixels above come from the frame and provider data,
  not from a window capture. Screen Recording permission was neither requested nor granted.

### Record validation

The newest `scene-qualification.json` was re-read and validated with
`validate_scene_qualification(record, artifact_root=run_dir)`: no errors; schema 1; outcome `passed`;
`window_visible` 1. The record's canonical check identity, native identity, capture outcomes and observation
inventory all agree with this document.

## Owner observation (separate from the automated journey)

**Observation date:** 2026-12-10
**Status:** pending owner observation
**Next actor:** the project owner.

### Exact owner command

```sh
open -n -a /Users/<user>/projects/dreamblast/build-p28-journey/host-check/runs/4191b6a1d4794d519b5610b0f13900c2/host-relocated-build/dreamblast-scene-host.app
```

### Artifact identity

- Production scene-host bundle:
  `build-p28-journey/host-check/runs/4191b6a1d4794d519b5610b0f13900c2/host-relocated-build/dreamblast-scene-host.app`
- Bundle SHA-256: `3ecd6b1c8e5ff47368fadeb54272aa3c72a9bbbb577c59a89db0e771f0ff00d3`
- Executable SHA-256: `e99bab6b2da82e00b52facb7757c29965ff649627cec9b2bb3460855aa0d1f20`
  (`Contents/MacOS/dreamblast-scene-host`)
- Core build id: `dreamblast-c03b011fdcc68194854ecb867caef467940a58e301c395bc309f324261325ff3`
- Bundled guest: `Contents/Resources/interactive.bin`, 484 bytes,
  SHA-256 `0c5b37780d23a3facda1e374508569818337db3ae19244419d47f57a73b48007`
- Source run: `4191b6a1d4794d519b5610b0f13900c2`, the same run recorded above.

### What the owner initiates

The owner runs the `open` command above and observes the window. The agent does not run `open`, does not take
focus and does not request Screen Recording permission. The build and the automated evidence above stayed
background-only. The launch is one announced, bounded event started by the owner.

This entry is an observation only. It is separate from the automated journey and is never a qualification, a
suite result or a pixel proof. If the owner reports an outcome, record their words here and set the status to
`seen` or `not seen` with the date; until then the status stays `pending owner observation`.

## Test-card host owner observation

**Observation date:** 2026-12-10
**Status:** pending owner observation
**Next actor:** the project owner.

### Exact owner command

```sh
open -n -a /Users/<user>/projects/dreamblast/build-p28-testcard/host-build/dreamblast-testcard-host.app
```

### Artifact identity

- Production test-card host bundle:
  `build-p28-testcard/host-build/dreamblast-testcard-host.app`
- Bundle tree SHA-256: `7ec00222b4505b16843b632e57856c7ce6316c6f187c5bb1eded354948a5cf90`
- Executable SHA-256: `a7be22bfc191268c910ec381ccf708c236eba041daf9d03f045dbac657f0a288`
  (`Contents/MacOS/dreamblast-testcard-host`)
- Bundled guest: `Contents/Resources/guest.bin`, 284 bytes,
  SHA-256 `50580e9066287ee5f337f7392f0bb1ebd2a8b333280030c7a221590161d07fc1`
  (the admitted test card)
- Core build id: `dreamblast-572d530009b3e736238bb7d9a1ca1e0cf32e0c83b14ba8443966430baf76636d`
- Native run: `2ab9ac1dfb914b838361eed40b0eb608`; report
  `build-p28-testcard/testcard-host-check/runs/2ab9ac1dfb914b838361eed40b0eb608/report.json`
- Native status: `passed`; the positive provider-frame digest equals the oracle
  `2b74b7d8c318ca7fef8a4692e9df1e56de7086ea8db0cff2f06fab55a4433c7e`; capture is
  `unavailable` with `screen_capture_access_denied`.

### What the owner initiates

The owner runs the `open` command above and observes the eight bars and the sentinel. The agent does not run
`open`, does not take focus and does not request Screen Recording permission. The launch is one announced,
bounded event started by the owner.

This entry is an observation only. It is separate from the automated native lane and is never a qualification,
a suite result or a pixel proof. If the owner reports an outcome, record their words here and set the status to
`seen` or `not seen` with the date; until then the status stays `pending owner observation`.
