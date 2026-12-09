# Phase 10 Native Host Decision

**Recommendation:** Reuse the AppKit scene host and its existing automated host self-test, with a separate compiled-guest lane bound to the Phase 10 admitted artifact. Do not replace the v0.2 fixture or its assertions.

## Code-grounded finding

- Current host does **not** accept arbitrary bounded scene images. `SceneHost.m::db_load_guest` requires a regular file of exactly 484 bytes and the v0.2 SHA-256. `DBSceneHostCreate` allocates `uint8_t guest[484]` and passes that exact size to `db_load`.
- CLI `--fixture` only selects another path; the same 484-byte identity check still applies. `tools/macos/CMakeLists.txt` embeds its guest in both app bundles.
- Phase 9's admitted compiled image is 172 bytes (`tests/fixtures/sh4/compiled.json`); Phase 10's interactive C image will have its own exact manifest identity. The Core API already bounds loads at `DB_SCENE_IMAGE_MAX` (64 KiB), enforces even size and validates load/entry; host-side size/digest admission still needs a change.
- Host scheduling currently runs 496 instructions during create/reset and 1101 per `hostUpdate`. `host_selftest.m` hard-codes v0.2 workpoints 1597/2698, RGB565 colors and PCM checks. Keep these exact assertions tied to the old 484-byte lane.

## Smallest safe seam

1. Generalize the host loader to read one bounded regular image (nonzero, even, at most `DB_SCENE_IMAGE_MAX`) into owned storage, then verify its exact SHA-256 before `db_load`. The compiled lane must obtain size/hash from the strict, successful Phase 10 admission record; pass them explicitly to the host runner or use a separately verified descriptor. Do not trust a self-declared digest without the admission check. Preserve the current bundled-v0.2 fixture identity path unchanged.
2. Add a compiled-guest mode to `host_selftest.m` and `tools/check_host.py` that passes the admitted image through the installed host bundle. Drive ordinary queued Space down/up and existing `R`/Reset controls; call bounded updates until the compiled guest's independently specified 16×16 tile state is observed. Check input-dependent guest RGB565 via raw canvas/provider data and production `drawRect`; reset must return the guest to its defined initial state. Bind the native report to source/toolchain/manifest/image hashes.
3. Keep host execution bounded per call. Reuse the current 1101-instruction tick budget if the compiled guest demonstrates its state changes within a bounded number of such calls; record those observed workpoints from compiled disassembly/oracles. If evidence shows that budget cannot exercise the guest, adjust only the guest-specific bounded schedule. No broad ABI/CPU/runtime expansion follows implicitly.
4. Run existing v0.2 host/audio diagnostics as regression in their old fixture lane. Do not apply its 1597/2698 checkpoints or PCM waveform expectations to the compiled guest; make no new PCM, callback-audibility, physical-pixel or window-capture claim.

## UI contract and foreground boundary

Reuse the current window, canvas, Space=A, R=Reset mapping and Reset button; the original guest's input-selected 16×16 state is sufficient. No new framework or design system. **Yes, produce a short Phase 10 UI-SPEC as a derivative contract** because the roadmap marks UI in scope; carry forward the existing host controls and production-draw oracle without a redesign or screenshot requirement.

For the native event check, require the host window visible, app active and window key before injecting events (the existing `hostStage` guard). If that bounded preflight fails, stop that native event run before input and report the prerequisite unavailable; do not retry CUA or change OS privacy/settings. Existing v0.2 evidence records a successful foreground run; a separate actual-window capture was denied by Screen Recording privacy and remains unavailable. Canvas/draw tests can still run and do not need capture permission. No fresh foreground check was launched for this read-only decision.

**Alternatives:** Replace the embedded fixture directly (rejected: breaks the v0.2 baseline); accept any file selected by `--fixture` without expected identity (rejected: weakens admission); create a new UI (unneeded). Confidence: HIGH for current code constraints; MEDIUM for reuse pending compiled guest's measured per-tick behavior.

**Source anchors:** `tools/macos/SceneHost.m` (`db_load_guest`, `DBSceneHostCreate`, `hostUpdate`, `resetScene`, `--fixture`); `tools/macos/host_selftest.m` (native event/pixel/reset/audio oracles); `tools/macos/CMakeLists.txt`; `tools/check_host.py` (fixture admission and native bundle run); `tests/fixtures/sh4/compiled.json`; `.planning/ROADMAP.md` HOME-04; `.planning/milestones/v0.2-phases/07-native-scene-host/07-EVIDENCE.md`; `.planning/milestones/v0.2-phases/08-scene-qualification-and-closeout/08-EVIDENCE.md`.
