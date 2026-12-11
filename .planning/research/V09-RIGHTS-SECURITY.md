# v0.9 Visible Result (PVR Test Card): rights, provenance and security lens

Researched 2026-12-10 against the v0.8 tree. Read-only; no source, test or planning file was changed.
Tags: **[S]** external source fact · **[O]** project observation · **[I]** inference/recommendation ·
**[U]** unknown/needs confirmation · **[D]** owner decision (none taken here).

Scope assumption: the milestone (a) runs the existing native scene host for the owner, then (b) admits a
new original PVR/VRAM test-card guest on the existing scene profile that writes VRAM and sets the four
modeled FB registers, with no Core change. That assumption is itself a discuss-phase item (§7).

## Fixture admission

**Recommendation: a new hand-written SH-4 word listing, admitted with the existing scene-fixture pattern,
not a new compiled-C guest.** [I]

Why hand-written wins for this milestone:

- It stays in the portable tier. `tests/test_scene_framebuffer.c` and the 484-byte interactive guest are
  word listings encoded by a standard-library Python encoder; no SH-4 toolchain is needed to run them.
  A compiled-C guest moves the new fixture into the local-toolchain tier (`build-phase9`, GCC 16.2.0 /
  Binutils 2.47) and adds toolchain attestation, `guest.elf/bin/map/dis/sections/symbols` and a
  `manifest.json` to every check. [O: `tools/compiled_artifact.py:24-35`, `docs/compiled-guest.md`]
- The guest's whole job is a few hundred stores and four register writes. The existing two-page scene
  guest already proves the identical guest path with a nested 320x240 fill loop in ~46 words. [O:
  `tests/test_scene_framebuffer.c`]
- A word listing is reviewable line by line and its retired/source-revision counts are manually derivable,
  which is what the independent-expectation rule wants. Compiled output needs a disassembly record to get
  the same confidence. [O: scene manifest `derivation`; `docs/compiled-guest.md`]
- It creates the smallest new rights surface: original C word data, one encoder, one manifest. A compiled
  guest adds a consumer source and a toolchain-identity row that must be re-attested. [I]

Choose compiled C only if the card needs nontrivial pattern math or reusable drawing code, and accept that
the new fixture then cannot run in portable CI. Do not add a compiled twin "for symmetry"; the milestone
already has three admitted compiled guests. [I]

**Do not extend the existing scene fixture.** `tests/test_scene_fixture.py` pins a reviewed canonical
manifest digest (`REVIEWED_MANIFEST_SHA256`), and `tools/encode_scene_fixture.py` hard-codes its source path
and `KNOWN_CASES`. Adding a case there forces a re-review of an already-settled fixture and weakens the
"one fixture, one identity" record. Add a parallel set instead: [O]

- `tests/test_pvr_test_card.c` — original word listing, commented with the instruction/register derivation.
- `tools/encode_pvr_test_card.py` — bounded explicit-word encoder, same shape as `encode_scene_fixture.py`
  (1 MiB source bound, 32,768-word bound, exact `UINT16_C(0xNNNN)` tokens, fixed case names).
- `tests/fixtures/sh4/pvr_test_card.json` — reviewed manifest.
- `tests/test_pvr_test_card_fixture.py` — admission + generated-binary + semantic controls, with its own
  reviewed manifest digest.

**Required admission fields** (mirror the scene record exactly): [O: `tests/fixtures/sh4/scene_framebuffer.json`,
`tests/test_scene_fixture.py:46-130`]

| Field | Required content |
|---|---|
| `fixture_id` | Stable id, e.g. `dreamblast-pvr-test-card-v1`. |
| `source.path` / `source.sha256` / `source.revision` | Exact path, SHA-256 of the source bytes, a named revision string. |
| `encoder.path` / `encoder.sha256` / `encoder.revision` | Exact encoder path and digest; the encoder is part of the fixture identity. |
| `recipe` | `encoding`, `runtime`, exact `command`, `cross_toolchain` (`not used` for a word listing). |
| `profile` | `dreamcast-direct-load-scene`: RAM base `0x8c000000` / 16 MiB, VRAM base `0xa5000000` / 8 MiB, `image_max` 65536, load/entry `0x8c010000`, stack `0x8cfffffc`, prerequisites `direct load; no firmware or boot sequence` and `initial PVR registers are zero`. |
| `cases` | Each named word array: id, size, SHA-256, role. |
| `binary` | Case id, exact size, SHA-256; must equal the corresponding case. |
| `expectation.provenance` | States that the expected pixels/counts come from the word listing plus the pinned register recipe, **not** from emulator output or a capture. |
| `expectation.references` | Pinned Renesas SH-4 manual and pinned KOS `pvr_regs.h` / `video.c` URLs (values only; no copied code). |
| `expectation.mode` | 320x240, stride 640, RGB565 little-endian, 153600 bytes. |
| `expectation.pvr_registers` | `FB_CFG_1=0x5`, `FB_CFG_2=0x9`, `FB_SIZE=0x0013bc9f`, `FB_ADDR` page values (`0`, `0x40000`). |
| `expectation.derivation` | Retired-instruction waypoints and `source_revision` counts derived from the word listing and write sequence. |
| `expectation.pattern` | Declarative bar/border/cross/ramp definition and the independent per-pixel model used to build the full-frame oracle. |
| `expectation.frames` | Named sentinel pixels (x, y, offset, value, little-endian bytes) and the full-frame SHA-256. |
| `rights` | Item-level local-use and redistribution rows (§5). |
| `external_assets` | `none` unless an original font is reused; then name it. |

**Boot/profile prerequisites are admission data, not prose.** The guest must set exactly the four FB
register values; any other value makes `db_copy_framebuffer` return `DB_UNSUPPORTED` with caller output
and machine state unchanged. [O: `src/dreamblast.c:471-500`] That is a feature: a refused-value case is a
free negative control.

**Expected-result source.** Build the full-frame oracle from an independent declarative pattern model
(e.g. `pattern(x,y) -> RGB565` in Python) written before the guest is run, then compare it with
`db_copy_framebuffer`. Never capture expected pixels from the emulator, the host canvas or a screenshot.
Keep the existing negative controls: wrong expectation, one-word mutant, malformed/oversized source,
missing case, refused FB value, and a load-refusal control. [O: `tests/test_scene_fixture.py:196-322`]

**Host/consumer implication (security-relevant).** The native host currently admits exactly one image:
`SceneHost.m` hard-codes the 484-byte interactive length and compares a compile-time SHA-256, and
`tools/macos/CMakeLists.txt` enforces a file + exact byte count + exact SHA-256 descriptor with symlink
rejection and a post-build recheck. [O: `tools/macos/SceneHost.m:310-346`,
`tools/macos/CMakeLists.txt:54-129`] A new test card therefore needs either a new build target with its
own `*_GUEST_BYTES` / `*_GUEST_SHA256` descriptor or a third compile-time branch — **not** a relaxed
"any size / any hash" loader. Keep the exact-image admission; it is the host's main guest-identity control.
A new consumer (`tests/host-consumer/...`) should check the card's literal pixels, not reuse the
interactive guest's expectations. [I]

## Third-party material

**No third-party asset, document, SDK, firmware, game or disc content is needed.** [O/I]

- The test card is original geometric content drawn from original words. The scene profile is direct-load:
  no BIOS, no boot sequence, no GD-ROM, no disc container, no KOS runtime, no SDK headers beyond the
  project's own `include/dreamblast/dreamblast.h`. [O: `README.md` "Scene framebuffer profile";
  `docs/compiled-guest.md`]
- The native host uses Apple system frameworks (AppKit, CoreGraphics, AudioToolbox, ScreenCaptureKit).
  Those are OS APIs, not Dreamcast SDK material, and nothing is redistributed. [O: `tools/macos/CMakeLists.txt`]
- If the card draws text, reuse the project's original 12x24 glyph bitmaps
  (`tests/fixtures/sh4/outside_video_glyphs.json`, rights: "Original 12 by 24 bitmaps drawn for this
  project; not traced, copied or reconstructed from any console ROM font"). Do **not** use the Sega ROM
  font or any console font. [O]
- Do not put Sega, Dreamcast, PowerVR or game logos/art in the card. The project name is not trademark
  cleared; visible content should be project-original labels and patterns. [O: `AGENTS.md:3-4`]

**If a public PVR document is cited:** the four-register recipe already rests on the pinned KallistiOS
`pvr_regs.h` / `video.c` sources (community/software grade, lower than a manufacturer PVR document) and the
Renesas SH-4 manual for instruction behavior. [O: scene manifest `references`; `docs/verification.md:188-191`]
A public PVR document would be community-grade unless it is a manufacturer document; either way: [I]

- Cite the URL and pinned revision/date only; copy no register tables, diagrams, mode tables, prose or
  screenshots.
- Do not reintroduce a Sega developer-document link into tracked non-planning files; the project already
  audited and removed those, and a value must not rest on such a link alone. [O: `PROJECT.md` Key Decisions;
  `docs/verification.md`]
- Keep the existing declaration: the four-register surface is a project declaration and a software recipe,
  not a PVR hardware model or timing qualification. [O: `README.md` "Scene framebuffer profile"]

**Rights basis for the fixture.** Original project-authored code/words/binary/expectation data, admitted
for local use. Do **not** infer redistribution from the repository's Apache-2.0 `LICENSE`; every existing
fixture manifest deliberately records `not-authorized-pending-owner-decision`, and AUTONOMY.md says not to
infer all rights from a top-level license. [O: `AGENTS.md:33-35`; `.planning/AUTONOMY.md:100-104`;
`tests/fixtures/sh4/scene_framebuffer.json` `rights`] Whether to change that posture is an owner decision
for a publication milestone, not this one. [D]

## Threat model

Assets: the owner's Mac and session, the project tree, the admitted fixture identity, the copied frame and
any captured pixels, and the truthfulness of the evidence. The guest is original and trusted-ish, but the
loader/host seam is treated as bounded untrusted input. [O: `AGENTS.md:33-35`]

| Risk | Concrete failure | Mitigation already in code | Residual / gap |
|---|---|---|---|
| Guest writes outside VRAM | A store past `0xa57fffff` or a misaligned/wrapping address | `resolve_memory` uses `span_contains` with 64-bit offset and subtraction (`requested <= span_size - offset`); invalid spans fault before mutation; unknown opcodes stop. [O: `src/db_internal.h:142-149`, `src/dreamblast.c:133-204`, `src/db_cpu.c:644-668`] | None found for the modeled span; still run the sanitizer lane. |
| Hostile/odd FB register values | `FB_ADDR` near the end, odd offset, wrong mode word, display disabled | `db_copy_framebuffer` matches exact `(control, write, size)` rows, rejects odd/oversized `FB_ADDR` with the subtraction form, checks capacity before `memcpy`, and returns `DB_UNSUPPORTED`/`DB_NO_OUTPUT` with output untouched. [O: `src/dreamblast.c:476-500`] | None found; add a refused-value negative control. |
| Frame-extraction overflow | Caller buffer smaller than the frame, or a wrapped offset | Fixed `frame_rows[].bytes`; `capacity < bytes` returns `DB_RESOURCE_EXHAUSTED`; offset bound proven before copy. [O: same] | None found. |
| Guest runs forever | Infinite loop with no output | `db_run` caps budget at `DB_MAX_BUDGET` (1,000,000) and host advances 1101 per 60 Hz tick; no wall-clock dependency in the Core. [O: `src/db_cpu.c:644-648`, `README.md`] | Host-level deadline still needed for the demo; keep it bounded. |
| Fixture file path abuse | Symlink swap, wrong file, extra bytes, huge path | Host bounds the path to 4096 bytes, opens `O_RDONLY|O_NONBLOCK|O_CLOEXEC`, requires a regular file of the exact size, rejects an extra byte, and compares SHA-256; CMake rejects symlinks and rechecks after link. [O: `tools/macos/SceneHost.m:310-346`, `tools/macos/CMakeLists.txt:54-129`] | Host open lacks `O_NOFOLLOW` (the Python admission tools use it). Low risk on a single-user Mac; add it for parity. [I] |
| Capture overreach | Capturing the desktop or another app | Nonprompting `CGPreflightScreenCaptureAccess`; ScreenCaptureKit filter requires the exact window ID **and** owning PID == `getpid()`; bitmap is discarded; only method, geometry, sampled pixels and digest are recorded; denial is `unavailable`, never a pass; 2 s deadline. [O: `tools/macos/host_selftest.m:303-345`, `docs/verification.md:401-414`] | Screen Recording is a broad OS grant even though the app filters to itself. The app must never *request* it; the grant is the owner's privacy decision. [D] |
| Process-identity spoof/stale report | A foreign or stale native report counted as pass | Reports carry PID + executable digest; `check_host.py` validates fresh run ID, PID, digest and capture PID. [O: `tools/check_host.py:726-790`, `docs/verification.md:387-399`] | Keep the same validation for the new target; do not accept a bare "window visible". |
| Audio device misuse | Unexpected/loud output on the shared Mac | Existing Audio Queue path is bounded; guest PCM is caller-owned and sample-count limited; callback does no allocation/lock/log. [O: `README.md` "Interactive guest input and PCM"] | The test card needs no audio. Prefer a silent card and skip audio setup in its target; if audio is used, announce it. [I] |
| New attack surface | A new dependency, loader, network or guest syscall | None required. The v0.8 ELF loader is not used unless the card is ELF; if it is, `dbelf_flatten` bounds the span and refuses the reserved region. [O: `loader/dreamblast_elf.c`] | Keep the hand-written flat path; do not add a parser or runtime. |

**Honest boundary:** this is a local, single-user diagnostic, not a process sandbox. The Core and host
bound guest memory, time and file identity; they do not defend against a local attacker who already has
the owner's account. State that in the milestone text rather than implying sandboxing. [I]

## Authority boundaries

**Routine within the selected milestone** (no repeated permission): writing original source/encoder/manifest/
tests, running the portable and local checks in the background, sanitizer runs, own-window automated capture
when the OS already permits it, and local commits on the working branch. [O: `.planning/AUTONOMY.md:8-31,
65-89`]

**Needs owner authorization or is otherwise a boundary:**

| Action | Why it is a boundary | Recommendation |
|---|---|---|
| Foreground app launch for the owner to *see* the card | Shared-computer rule: background by default; focus-taking needs a bounded, announced exception. [O: `AGENTS.md:56-60`; `.planning/AUTONOMY.md:151-158`] | Automated evidence runs in the background; ask for one bounded foreground observation (e.g. 60-120 s), announced, then return focus. |
| Screen Recording permission | A system privacy grant; the app must not prompt for it. [O: `docs/verification.md:401-414`] | Preflight only; if denied, record `unavailable`. Do not request the permission on the owner's behalf. |
| Retaining/publishing a captured image | A screenshot can contain window titles, paths or desktop content; publication is a separate decision. [O: `AGENTS.md:62-64`] | Keep the current behavior: digest + sampled pixels, discard the bitmap. If the owner wants a screenshot, review it for personal data before any commit/push. |
| Audio playback on the shared Mac | Audible device use is observable to others. | Prefer a silent test card; if audio is included, announce the run. |
| New dependency or framework | AUTONOMY.md requires provenance/license/tree/build review. [O: `.planning/AUTONOMY.md:61-63`] | None needed. AppKit/CoreGraphics/AudioToolbox/ScreenCaptureKit are already used. A compiled guest reuses the already-qualified toolchain; never bootstrap implicitly. |
| Committing the generated binary or a downloaded file | The project commits source + manifest, not generated or downloaded binaries. [O: `README.md`; `tests/fixtures/sh4/*.json`] | Commit source/encoder/manifest/tests only; the binary is regenerated and hash-checked. |
| Pushing/merging/publishing | The public repo is a scrubbed snapshot; publication, license and release channel are open owner decisions. [O: `PROJECT.md`; `.planning/wiki/owner-cross-project-advice-2026-12-09.md`] | Local commits only. No push, tag or release without an explicit owner decision. |
| Changing fixture redistribution posture | Would affect every prior fixture. [D] | Keep `not-authorized-pending-owner-decision`; raise the Apache-2.0 question separately. |

## Provenance ledger rows

**Manifest rows** (recommended hand-written variant; compiled variant adds the deltas noted below):

| Row | Value to record |
|---|---|
| `fixture_id` | `dreamblast-pvr-test-card-v1` |
| `source` | `tests/test_pvr_test_card.c`, SHA-256, revision `v1 original PVR/VRAM test-card word listing` |
| `encoder` | `tools/encode_pvr_test_card.py`, SHA-256, revision `v1 bounded explicit-word encoder` |
| `recipe` | encoding: extract explicit `UINT16_C(0xNNNN)` words from named static arrays, little-endian; runtime: Python 3.9+ stdlib + strict C17/CMake/CTest; command: exact one-line encode command; cross_toolchain: `not used` |
| `profile` | `dreamcast-direct-load-scene` + the numeric window + the two prerequisites (above) |
| `cases` | one row per named array: id, size, SHA-256, role |
| `binary` | case id, size, SHA-256 (must equal the case) |
| `expectation` | provenance sentence, pinned references, mode, four register values, derivation, pattern model, sentinels + full-frame SHA-256 |
| `rights` | item matrix below |
| `external_assets` | `none` (or the original font id) |
| admission test | `tests/test_pvr_test_card_fixture.py` with a reviewed `REVIEWED_MANIFEST_SHA256` |

Compiled variant deltas: `source_sha256` for C + linker script + consumer; `image` `{bytes, sha256, load,
entry, bss_start, bss_end}`; `oracle`; `rights` `{code, assets, runtime, generated_binary, redistribution}`;
`reference`; `instruction_evidence`; plus `guest.elf/bin/map/dis/sections/symbols`, `manifest.json`, tool id,
flags and `runtime_objects: []`. [O: `tests/fixtures/sh4/compiled.json`,
`tools/compiled_artifact.py:24-35`]

**Rights matrix** (same posture as every existing fixture):

| Item | Local use | Redistribution |
|---|---|---|
| Original guest source code | `original-local-authorized` | `not-authorized-pending-owner-decision` |
| Original guest word data | `original-local-authorized` | `not-authorized-pending-owner-decision` |
| Generated test-card binary | `original-local-authorized` | `not-authorized-pending-owner-decision` |
| Independent expectation data | `original-local-authorized` | `not-authorized-pending-owner-decision` |
| Original font glyphs (only if text) | `original-local-authorized` | `not-authorized-pending-owner-decision` |
| External assets | `none` | n/a |

**Claim-table row** (the advice's adopted item 3; add to `docs/verification.md`):

| Proved | Not proved | Evidence |
|---|---|---|
| The existing native host opens a window and displays a guest-written 320x240 RGB565 frame; the guest writes VRAM and sets the four modeled FB registers; the copied frame equals an independent declarative pattern oracle; the host admits exactly the reviewed image by size + SHA-256; optional own-window capture matches sampled pixels or records `unavailable`. | PVR/TA rendering, 3D, textures, translucency, scanout, vblank/timing, hardware accuracy, game compatibility, BIOS/disc, KOS, general compiler ABI, physical display output, audibility, redistribution permission. | `pvr_test_card` admission + semantic suite; `scene`/`host` lane; capture observation. |

**What the demo must say in prose:** it is a host-path and VRAM/FB-register demonstration, not a PVR
implementation. The four-register recipe is a project declaration resting on community/software sources;
the window is the host's own AppKit view, not a hardware display pipeline; captured pixels are the app's
own window, not the physical screen. [O/I]

## Security review items

Proportionate checklist for this milestone:

1. **Capture scope** — keep own-window-only, window-ID + PID match, discard the bitmap, no permission
   prompt, denial = `unavailable`. Reject any "capture the screen" shortcut. [O]
2. **Window/report content** — no absolute owner paths, usernames, desktop content, clipboard or file
   listings in window text or committed reports. Build-local reports are not committed; a screenshot is
   not committed without a privacy review. [O: `AGENTS.md:62-64`]
3. **Process identity** — keep PID + executable digest + fresh run ID; validate capture PID; never accept
   a stale or foreign report. [O]
4. **File admission** — add `O_NOFOLLOW` to the host's guest open for parity with the Python tools; keep
   the exact size + SHA-256 + regular-file + extra-byte rejection; keep CMake's symlink and post-build
   recheck. [I]
5. **Frame extraction** — keep the capacity and offset checks; add a refused-value case (wrong `FB_CFG_1`,
   `FB_CFG_2`, `FB_SIZE`, odd/oversized `FB_ADDR`, display disabled) and a short-buffer case. [O]
6. **Bounds and determinism** — run the new suite under the ASan+UBSan lane; keep `db_run` budgeted and
   the demo deadline bounded; no wall-clock in the Core. [O]
7. **No new surface** — no network, no guest syscalls, no dynamic loading, no new dependency; do not use
   the ELF loader for a flat word-listing card. [O]
8. **Negative controls** — wrong expectation, one-word mutant, malformed/oversized source, missing case,
   refused FB value, refused load, capture-denied → unavailable. Wire each into
   `tests/required-controls.json` and the new suite into `tests/required-suites.json`. [O]

## Open questions for discuss-phase

1. **Fixture form** [D]: hand-written word listing (recommended, portable) or compiled C (local-toolchain)?
   This changes the tier, the admission artifacts and CI coverage.
2. **Host target** [D]: add a new strict-descriptor build target/consumer for the card, or replace the
   existing 484-byte image? Recommend a new target; do not relax exact size/hash admission.
3. **Rights posture** [D]: keep `not-authorized-pending-owner-decision` for the new fixture (recommended,
   consistent), or record the Apache-2.0 basis for original project code? The latter is a project-wide
   change and belongs in a publication milestone.
4. **Observation authority** [D]: is one bounded foreground run authorized for the owner to see the card,
   or is background own-window capture plus owner observation of the report enough? Is Screen Recording
   already granted, denied, or unknown? [U]
5. **Capture artifact** [D]: keep digest + sampled pixels only (recommended), or retain a screenshot for
   the owner? If retained, review it for personal data before any commit/push.
6. **Card content** [D]: static pattern, or input-driven (A button / page flip) to prove the copied input
   path as well? Input adds Maple rows already admitted by the interactive fixture; it also adds a
   foreground-key question.
7. **Audio** [D]: silent card (recommended) or reuse the existing PCM path? Silent avoids a device-use
   announcement and an audibility overclaim.
8. **PVR citation** [D]: cite no new document (recommended; reuse the pinned KOS recipe) or cite one public
   PVR document at community grade? If cited, confirm no Sega vendor link returns to tracked non-planning
   files and no table/text is copied.
9. **Core boundary** [D]: confirm the milestone really needs no Core change. If the card needs a register
   or mode outside the four modeled FB registers, that is a different milestone with its own Core-bound
   and source-citation work.
10. **Claim table** [D]: add the single row above to `docs/verification.md`, and state the "not proved"
    column in the milestone closeout so the visible result cannot be read as PVR or game support.

## Sources

Repo: `AGENTS.md`; `.planning/AUTONOMY.md`; `.planning/PROJECT.md`;
`.planning/wiki/owner-cross-project-advice-2026-12-09.md`; `docs/verification.md`; `docs/compiled-guest.md`;
`README.md`; `LICENSE`; `src/dreamblast.c`; `src/db_cpu.c`; `src/db_internal.h`; `loader/dreamblast_elf.c`;
`tools/macos/CMakeLists.txt`; `tools/macos/SceneHost.m`; `tools/macos/host_selftest.m`;
`tools/check_host.py`; `tools/encode_scene_fixture.py`; `tools/compiled_artifact.py`;
`tests/test_scene_fixture.py`; `tests/fixtures/sh4/scene_framebuffer.json`;
`tests/fixtures/sh4/compiled.json`; `tests/fixtures/sh4/outside_video_glyphs.json`.

External: Renesas SH-4 Software Manual (instruction behavior); KallistiOS `pvr_regs.h` and `video.c` at
commit `38aeee7e9b4e9ad764c4f82a287edee8d228b355` (register offsets and selected mode values);
Apple `CGPreflightScreenCaptureAccess` and ScreenCaptureKit documentation (capture preflight/filter);
Apache License 2.0. No external source was fetched or copied for this note; repo facts were read directly.
