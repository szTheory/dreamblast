# Architecture Research: v0.9 Visible Result — PVR Test Card

**Domain:** Integration of a new visible-result fixture and a strict-descriptor native host target into an existing portable-C17 Sega Dreamcast emulator.
**Researched:** 2026-12-10
**Confidence:** HIGH for current-tree facts; MEDIUM for the recommended wiring and phase order (not yet executed).

Tags: `[S]` external/source fact · `[O]` repository observation · `[I]` inference/recommendation · `[U]` unknown · `[D]` owner decision.

This file is read-only research upstream of GSD. It does not replace
[ARCHITECTURE.md](ARCHITECTURE.md) (the v0.1 system-boundary research) and makes no
source, test or planning change beyond this file.

---

## Decision Summary

| # | Decision | Recommendation | Why it changes the milestone |
|---|----------|----------------|------------------------------|
| A | Host approach | New `dreamblast-testcard-host` target compiled from the same `SceneHost.m`, gated by a new `DB_TESTCARD_HOST` descriptor branch | Keeps the 484-byte guest, its self-test oracles and the existing target wiring unchanged; avoids a second host implementation |
| B | Fixture identity | New source + encoder + manifest + frozen pattern spec + independent oracle; never edit the scene fixture | Preserves the pinned scene source/manifest digests and keeps the new fixture in the portable tier |
| C | Proof split | Portable headless contract (C harness + Python oracle) is canonical; the native lane is a separate, background-only qualification | The canonical check never launches AppKit; the native lane proves the production draw path |
| D | Build order | Freeze spec/oracle → guest/encoder/manifest → portable contract → host target → native lane → inventory/claim/closeout | The oracle must predate the guest; the host descriptor needs the final binary digest |
| E | Evidence identity | Existing guest bytes, oracle constants and artifacts stay byte-identical; the shared host-source edit changes source/executable hashes, so the native record is refreshed at FINAL REF | Prevents claiming an old evidence record is current; add a portable guard for the 484-byte identity |

---

## Standard Architecture

### System Overview

```
┌──────────────────────────────────────────────────────────────────────────────┐
│ Host / presentation layer                                                     │
│  ┌──────────────────────────┐   ┌──────────────────────────┐                 │
│  │ dreamblast-scene-host    │   │ dreamblast-testcard-host │  NEW target     │
│  │  (484-byte guest)        │   │  (test-card descriptor)  │                 │
│  │  + host-selftest         │   │  + testcard-selftest     │  NEW lane       │
│  └────────────┬─────────────┘   └────────────┬─────────────┘                 │
│               │ SceneHost.m (shared)          │                              │
└───────────────┼───────────────────────────────┼──────────────────────────────┘
                │ public API revision 8         │
┌───────────────┴───────────────────────────────┴──────────────────────────────┐
│ Portable Core (unchanged)                                                     │
│  db_create / db_load / db_run / db_copy_framebuffer / db_read_memory          │
│  scene profile: 8 MiB VRAM @ 0xA5000000, four FB registers, 320x240 RGB565    │
└──────────────────────────────────────────────────────────────────────────────┘
                ▲                                              ▲
                │                                              │
┌───────────────┴────────────────┐            ┌────────────────┴───────────────┐
│ Portable verification          │            │ Native qualification (optional│
│  pvr_test_card_contract        │            │ canonical gate, background)    │
│  pvr_test_card_provenance      │            │  check_test_card_host.py       │
│  C harness + Python oracle     │            │  testcard_selftest.m           │
└───────────────▲────────────────┘            └────────────────▲───────────────┘
                │                                              │
┌───────────────┴────────────────┐            ┌────────────────┴───────────────┐
│ Fixture / oracle (new)         │            │ Evidence / inventory           │
│  test_pvr_test_card.c          │            │  required-suites.json          │
│  encode_pvr_test_card.py       │            │  required-controls.json        │
│  pvr_test_card.json            │            │  LEDGER_PINS                   │
│  test_card_pattern.json        │            │  docs/verification.md          │
│  test_card_oracle.py           │            │  README.md                     │
└────────────────────────────────┘            └────────────────────────────────┘
```

`[O]` The Core, loader, scene profile, four PVR registers and the framebuffer copy
are existing and unchanged: `include/dreamblast/dreamblast.h:8-53`,
`src/dreamblast.c:139-141,195-202,469-500`, `DB_API_REVISION` 8.
`[O]` The existing non-interactive host is pinned to the 484-byte interactive guest:
`tools/macos/SceneHost.m:24,174-177,310-346,1647`. `[O]` The scene fixture pin is
`tests/test_scene_fixture.py:21` and `tools/encode_scene_fixture.py:8-9`.
`[O]` The canonical inventory is 78 = 56 portable + 22 local-toolchain
(`tests/required-suites.json`, `docs/verification.md:574`).

### Component Responsibilities

| Component | Responsibility | Typical implementation |
|-----------|----------------|------------------------|
| Core | Deterministic machine, scene profile, framebuffer snapshot | Portable C17, unchanged |
| `SceneHost.m` | AppKit window, 1101-instruction tick, frame copy/draw, audio queue, reset/close | Shared Objective-C host implementation |
| Scene target | Existing 484-byte interactive journey | Existing `dreamblast-scene-host` / `dreamblast-host-selftest` |
| Test-card target | New strict-descriptor host for the test-card guest | New `dreamblast-testcard-host` (same `SceneHost.m`) |
| Fixture encoder | Bounded explicit-word extraction from one original C source | New `tools/encode_pvr_test_card.py` |
| Pattern oracle | Independent frame bytes from a frozen declarative spec | New `tools/test_card_oracle.py` (stdlib only) |
| Portable contract | Run the guest headless, compare every frame byte | New C harness + Python comparator |
| Provenance suite | Admit source/encoder/manifest/spec/oracle, refuse mutations | New Python suite |
| Native lane | Prove the production draw path and provider pixels | New `testcard_selftest.m` + driver |
| Evidence contract | Inventory, ledger pin, public claim table | Modified existing pins/docs |

---

## v0.9 Component Map

All paths are repository-relative. "Owner" is the phase/task role, not a person.

| Component | New / Modified | Owner | Interface / contract | Notes |
|-----------|----------------|-------|----------------------|-------|
| `tests/test_pvr_test_card.c` | New | Fixture | Original SH-4 word listing + a small C harness; links `Dreamblast::Core`; CLI `--fixture PATH --frame-out PATH` | Guest writes 8 horizontal bars + last-pixel sentinel; harness runs to the declared workpoint and dumps the 153,600-byte snapshot. No AppKit. |
| `tools/encode_pvr_test_card.py` | New | Fixture/tooling | `--source tests/test_pvr_test_card.c --case case_pvr_test_card_words --output PATH`; 1 MiB source bound, 32,768-word bound, exact `UINT16_C(0xNNNN)` tokens, fixed case name | Mirrors `tools/encode_scene_fixture.py`; does not touch the scene encoder. |
| `tests/fixtures/sh4/pvr_test_card.json` | New | Fixture | Admission manifest with the same fields as `scene_framebuffer.json`: `source`, `encoder`, `recipe`, `profile`, `rights`, `cases`, `binary`, `expectation` | Pins source/encoder/binary digests, the four register values, the pattern spec digest, the oracle digest, the workpoint and the full-frame SHA-256. |
| `tests/fixtures/sh4/test_card_pattern.json` | New | Oracle | Frozen declarative pattern spec: geometry, palette, bar layout, sentinel coordinates/values, hand-written literal probes | Authored before the guest; its digest is pinned in the manifest. |
| `tools/test_card_oracle.py` | New | Oracle | Stdlib-only `pattern(x, y) -> RGB565` and `frame_bytes()`; emits exactly 153,600 bytes + descriptor | Must not import the guest source, the Core, the host or any emulator output; a static scan asserts this. |
| `tests/test_pvr_test_card_fixture.py` | New | Verification | Provenance suite; pins `REVIEWED_MANIFEST_SHA256`; validates source/encoder/spec/oracle/binary digests and refuses mutations | Mirrors `tests/test_scene_fixture.py`; includes the independence scan and literal-probe cross-check. |
| `tests/test_pvr_test_card_contract.py` | New | Verification | Portable contract: encode guest, run the C harness, compare every byte against the oracle, report first mismatch; negative controls | Owns the comparator; the C harness only runs and dumps. |
| Root `CMakeLists.txt` | Modified | Build | Adds `db-pvr-testcard` executable and registers `pvr_test_card_contract` + `pvr_test_card_provenance` under `BUILD_TESTING` | Portable tier; no `DREAMBLAST_TIER` gate, because no cross toolchain or retained guest is needed. |
| `tests/required-suites.json` | Modified | Verification | Adds both suite names to `required` and `portable`; inventory becomes 80 = 58 + 22 | Must land with the ledger pin and the docs inventory sentence. |
| `tests/required-controls.json` | Modified | Verification | Appends named control lines for the new suites | Existing 636 entries stay untouched. |
| `tools/verification.py` | Modified | Verification | Appends one `LEDGER_PINS` element (digest, new count, reason) | Same commit as the ledger change; never edit/reorder old pins (`tools/verification.py:586-731`). |
| `tools/macos/SceneHost.m` | Modified | Host | New `DB_TESTCARD_HOST` descriptor branch: guest bytes, SHA-256, resource name | The legacy 484 path and the `DB_INTERACTIVE_HOST` path stay unchanged. |
| `tools/macos/CMakeLists.txt` | Modified | Host/build | New `Dreamblast_TESTCARD_GUEST_FILE/BYTES/SHA256` trio + `dreamblast-testcard-host` target + post-build verify script | Mirrors the interactive descriptor block (`tools/macos/CMakeLists.txt:54-129`); optional when the trio is absent. |
| `tools/macos/testcard_selftest.m` | New (native lane) | Host/verification | Scripted journey: wait for workpoint, read raw + provider pixels, hash the full provider image, write `native-result.json` | Does not modify `host_selftest.m`; uses `DBSceneHostUpdate`, `DBSceneHostReadRawPixel`, `DBSceneHostCopyCanvasImage`. |
| `tools/check_test_card_host.py` | New (native lane) | Verification | Background-only driver: install Core, encode guest, configure/build target, launch directly, validate report, record evidence | Reuses helpers from `tools/check_host.py` only by import/copy where safe; the existing scene lane is not extended. |
| `docs/verification.md` | Modified | Docs | One-page claim/over-claim table; inventory sentence 78→80; native-lane status | Public text style: no requirement IDs, no `.planning` paths, no frame-rate figures. |
| `README.md` | Modified | Docs | Short visible-result runbook; fix the stale "API revision is 6" line | Keep the existing host section; add the test-card target command. |
| `.planning/ROADMAP.md`, `REQUIREMENTS.md`, `state.json`, phase dirs | Modified | GSD | Phases 28–29, VIS/VER/QUAL/DOC requirements | Not source; created by the normal workflow. |
| `tests/test_scene_framebuffer.c`, `tests/test_scene_fixture.py`, `tests/fixtures/sh4/scene_framebuffer.json`, `tools/encode_scene_fixture.py` | Unchanged | Fixture | Existing scene fixture identity | Do not edit; a new fixture is the safe path. |
| `tests/test_interactive_devices.c`, `tests/fixtures/sh4/interactive.json`, `tools/encode_interactive_fixture.py` | Unchanged | Fixture | Existing 484-byte interactive guest identity | The host default guest and its selftest oracles depend on these. |
| `tools/macos/host_selftest.m` | Unchanged | Host/verification | Existing interactive self-test | New test-card pixel proof belongs in `testcard_selftest.m`. |
| `tools/check_host.py` | Unchanged | Verification | Existing scene/interactive native lane | A new driver avoids perturbing `EXPECTED_GUEST_SIZE/SHA256` and the interactive workpoints. |
| `tests/test_tier_contract.py` | Unchanged | Verification | Derives counts from `required-suites.json` | No hardcoded 56/22; it reads the policy. |
| `tests/test_evidence_contract.py` | Modified only if new public phrases are required | Verification | Inventory regex + public-text scan | The inventory sentence is derived from the policy; add a test-card claim phrase only if the docs need it. |

---

## Recommended Project Structure

```
tests/
├── test_pvr_test_card.c              # NEW: word listing + headless harness
├── test_pvr_test_card_fixture.py     # NEW: provenance/admission suite
├── test_pvr_test_card_contract.py    # NEW: portable byte-comparison suite
├── fixtures/sh4/
│   ├── pvr_test_card.json            # NEW: reviewed manifest
│   ├── test_card_pattern.json        # NEW: frozen pattern spec
│   ├── scene_framebuffer.json        # unchanged
│   └── interactive.json              # unchanged
├── test_scene_framebuffer.c          # unchanged
└── test_scene_fixture.py             # unchanged

tools/
├── encode_pvr_test_card.py           # NEW: bounded encoder
├── test_card_oracle.py               # NEW: independent generator
├── check_test_card_host.py           # NEW: native qualification driver
├── check_host.py                     # unchanged
├── verification.py                   # MOD: append LEDGER_PINS
└── macos/
    ├── SceneHost.m                   # MOD: DB_TESTCARD_HOST branch
    ├── SceneHost.h                   # unchanged (no new public host API needed)
    ├── CMakeLists.txt                # MOD: testcard descriptor + target
    ├── testcard_selftest.m           # NEW: pixel/oracle selftest
    └── host_selftest.m               # unchanged

docs/
├── verification.md                   # MOD: claim table + inventory sentence
└── ...

README.md                             # MOD: runbook + revision correction
CMakeLists.txt                        # MOD: db-pvr-testcard + suites
tests/required-suites.json            # MOD: +2 portable
tests/required-controls.json          # MOD: + control lines
```

### Structure Rationale

- **New fixture files, not edits.** `[O]` `tests/test_scene_fixture.py:21` pins the whole
  reviewed scene manifest digest, and `tools/encode_scene_fixture.py:8-9` pins the
  source path and case names. Editing the scene source or encoder forces a re-review
  of settled evidence for no milestone gain. `[I]` A parallel fixture set keeps both
  identities independently pinned and lets the new fixture stay portable.
- **New host target, not a replaced default.** `[O]` `SceneHost.m:24,174-177,310-346`
  hard-pins the 484-byte guest and digest, and `host_selftest.m:982,1033,1066`
  hardcodes its workpoints and pixels. `[I]` A new target with its own descriptor is
  the only way to add a second guest without changing those oracles.
- **Portable contract, not a native-only proof.** `[O]` The canonical check is
  portable C17 + Python stdlib (`tools/check.py`, `scripts/check.sh`) and must not
  launch AppKit. `[I]` The frame bytes are proved headlessly; the native lane is
  additional evidence for the draw path.
- **No Core change.** `[O]` `db_copy_framebuffer` already honours `FB_ADDR` as a VRAM
  byte offset and accepts the exact 320x240 RGB565 tuple (`src/dreamblast.c:469-500`).
  `[I]` The test card is a fixture/host/tooling change only; keep `src/`, `include/`
  and `loader/` at 3,047 / 3,047+ / 333 lines and `DB_API_REVISION` 8.

---

## Architectural Patterns

### Pattern 1: Strict descriptor admission

**What:** A host target receives exactly one guest file, one exact byte count and one
lowercase SHA-256; CMake rejects a symlink, a wrong size, a wrong digest or a missing
input before the build, and a post-build script rechecks the bundled copy.
**When to use:** Every native target that loads a guest image.
**Trade-offs:** Slightly verbose CMake; in exchange the host cannot silently load an
unreviewed image and the evidence can name one identity.

`[O]` The interactive block is the working model: `tools/macos/CMakeLists.txt:54-129`
validates the trio, creates the target, and rechecks the source and bundled copy after
every link. `[I]` Mirror it exactly for the test card:

```cmake
# tools/macos/CMakeLists.txt, new block after the interactive block
set(_testcard_inputs
  Dreamblast_TESTCARD_GUEST_FILE
  Dreamblast_TESTCARD_GUEST_BYTES
  Dreamblast_TESTCARD_GUEST_SHA256)
# ... same 0-or-3 supplied check, regular-file/symlink rejection,
#     2..65536 even byte check, lowercase SHA-256 check, file(SIZE)/file(SHA256) match ...
add_executable(dreamblast-testcard-host MACOSX_BUNDLE SceneHost.m
  "${Dreamblast_TESTCARD_GUEST_FILE}")
target_compile_definitions(dreamblast-testcard-host PRIVATE
  EXPECTED_BUILD_ID="${Dreamblast_EXPECTED_BUILD_ID}"
  DB_TESTCARD_HOST=1
  DB_TESTCARD_GUEST_BYTES=${Dreamblast_TESTCARD_GUEST_BYTES}
  DB_TESTCARD_GUEST_SHA256="${Dreamblast_TESTCARD_GUEST_SHA256}")
set_target_properties(dreamblast-testcard-host PROPERTIES
  MACOSX_BUNDLE_GUI_IDENTIFIER "org.dreamblast.local.testcard")
# post-build verify script: same shape as the interactive one
```

**Descriptor variables:** `Dreamblast_TESTCARD_GUEST_FILE`,
`Dreamblast_TESTCARD_GUEST_BYTES`, `Dreamblast_TESTCARD_GUEST_SHA256`.
**Compile definitions:** `DB_TESTCARD_HOST=1`, `DB_TESTCARD_GUEST_BYTES`,
`DB_TESTCARD_GUEST_SHA256`.
**Resource name:** the driver writes the encoded guest as `testcard.bin`; the CMake
source-file property puts it in `Contents/Resources/testcard.bin`; the host looks up
`testcard`.

### Pattern 2: Frozen spec + independent oracle + full-byte compare

**What:** A declarative pattern spec is authored and frozen before the guest. A
stdlib-only Python generator derives the expected 153,600 bytes. The portable test
compares every byte and reports the first mismatch coordinate, expected value and
actual value; the full-frame SHA-256 is a secondary identity only.
**When to use:** Every visible fixture where "the frame looks right" must be falsifiable.
**Trade-offs:** The spec and generator are project-authored, so they are independent of
the C implementation but not of the project. Hand-written literal probes are the
cross-check.

`[O]` The existing scene suite compares a background plus two sentinel pixels, not a
full independent pattern (`tests/test_scene_framebuffer.c:72-93`). `[I]` The new suite
must compare the full frame and must not accept a stored capture or a hash of emulator
output as the oracle.

### Pattern 3: Compile-time descriptor branch in a shared host source

**What:** `SceneHost.m` selects the guest descriptor at compile time. The legacy
`#else` branch keeps `DB_HOST_GUEST_BYTES 484U` and `DB_GUEST_SHA256`; the
`DB_INTERACTIVE_HOST` branch keeps its descriptor; a new `DB_TESTCARD_HOST` branch
uses the test-card trio.
**When to use:** Two or more guests need the same host behaviour but different
admission identities.
**Trade-offs:** The shared source hash changes for every target, so evidence that
hashes the host source is refreshed. A separate host source would preserve the old
source hash but duplicate the run loop, drawing and identity checks.

`[O]` Current selection block: `SceneHost.m:16-25`; loader: `310-346`; resource
lookup: `1644-1648`. `[I]` The minimal edit is:

```objc
/* SceneHost.m, lines 16-25 */
#if defined(DB_INTERACTIVE_HOST)
#  if !defined(DB_INTERACTIVE_GUEST_BYTES) || ...
#    error "The compiled interactive host requires an admitted bounded guest size"
#  endif
#  define DB_HOST_GUEST_BYTES DB_INTERACTIVE_GUEST_BYTES
#elif defined(DB_TESTCARD_HOST)
#  if !defined(DB_TESTCARD_GUEST_BYTES) || DB_TESTCARD_GUEST_BYTES < 2 || DB_TESTCARD_GUEST_BYTES > 65536
#    error "The compiled test-card host requires an admitted bounded guest size"
#  endif
#  define DB_HOST_GUEST_BYTES DB_TESTCARD_GUEST_BYTES
#else
#  define DB_HOST_GUEST_BYTES 484U
#endif
```

`db_load_guest` gets a matching `#elif defined(DB_TESTCARD_HOST)` for `expectedLength`
and the hex digest compare; `main` gets a matching resource lookup
(`@"testcard"`). The legacy 484 branch and the interactive branch are textually
unchanged.

### Pattern 4: Portable lane + separate native lane

**What:** The canonical check proves the Core frame bytes and the independent oracle.
A separate, background-only native lane proves the AppKit draw path, provider pixels
and clean close.
**When to use:** Any host-visible result on a macOS-only presentation layer.
**Trade-offs:** Two evidence sets to maintain; in exchange the canonical check stays
fast and Linux-portable, and a broken host cannot hide behind a passing headless test
(or vice versa).

`[O]` The existing split is the model: `tools/check.py` runs the portable suites;
`tools/check_host.py` runs the native journey separately and is not part of the
78-suite inventory. `[O]` `docs/verification.md:375` already records that native-host
evidence is stale after revision 8; this milestone refreshes it.

### Pattern 5: Additive inventory and ledger pins in one commit

**What:** Adding a suite changes `required-suites.json`, the docs inventory sentence,
the control ledger and `LEDGER_PINS` together.
**When to use:** Every suite-count change.
**Trade-offs:** One larger commit; in exchange the evidence cannot pass with a stale
count or an unpinned ledger.

`[O]` `tools/verification.py:586-731` is an append-only history; the last element is
the enforced digest/count. `[O]` `tests/test_evidence_contract.py:39` parses the
inventory sentence from `docs/verification.md`. `[I]` Land both new suites, the ledger
lines, the new pin, the docs sentence and the tier counts in the same commit.

---

## Data Flow

### Frame generation and verification flow

```
test_card_pattern.json (frozen)
        │
        ▼
tools/test_card_oracle.py ──► expected 153,600 bytes + descriptor
        │
        │                     tests/test_pvr_test_card.c (word listing)
        │                              │
        │                     tools/encode_pvr_test_card.py
        │                              │
        │                              ▼
        │                     encoded guest (even bytes, <=65536)
        │                              │
        │                     db_create(scene) → db_load → db_run(workpoint)
        │                              │
        │                     db_copy_framebuffer → 153,600 bytes
        │                              │
        └──────────────► byte-for-byte compare ◄──────────────┘
                              │
                     first mismatch: offset/x/y/expected/actual
                     secondary: full-frame SHA-256
```

`[O]` `db_copy_framebuffer` requires `FB_CFG_1 & 1` and the exact
`{5, 9, 0x0013bc9f}` tuple, uses `FB_ADDR` as a VRAM byte offset, and copies exactly
153,600 bytes (`src/dreamblast.c:469-500`). `[I]` The guest writes the four registers
in the order `FB_ADDR`, `FB_SIZE`, `FB_CFG_2`, `FB_CFG_1` (enable last), so the host
shows "No guest frame" until the card is complete.

### Native display flow

```
dreamblast-testcard-host (SceneHost.m)
        │ DBSceneHostCreate(fixturePath)
        │   db_load_guest: exact size + SHA-256
        │   db_create(scene) → db_load → db_run(496)
        ▼
NSTimer 60 Hz → DBSceneHostUpdate
        │ db_submit_input(neutral)
        │ db_run(1101) → require DB_STOP_BUDGET, retired == 1101
        │ db_copy_framebuffer → validate 320x240 RGB565, 153,600 bytes
        │ replaceFrame → CGImage RGB565 → drawRect
        ▼
Owner sees the card (scaled 2x, nearest-neighbour)
```

`[O]` The host requires every tick to retire exactly 1101 and stop on budget
(`SceneHost.m:777-800`); the initial run must retire exactly 496
(`SceneHost.m:1037-1050`). `[I]` The guest must end in an infinite `BRA .` + `NOP`
self-loop, never a stop or fault. `[O]` The 60 Hz timer is presentation pacing, not
Dreamcast timing.

### Evidence and inventory flow

```
pvr_test_card_contract (portable) ──┐
pvr_test_card_provenance (portable) ─┴─► tools/check.py ──► build/evidence/check.json
                                                   │
                                                   ▼
                              tests/required-suites.json + required-controls.json
                              + LEDGER_PINS + docs inventory sentence

check_test_card_host.py (native, background) ──► build/host-check/runs/<id>/native-result.json
                                                   │
                                                   ▼
                              docs/verification.md claim table (one-off qualification)
```

`[O]` `tools/check.py` validates tier inventory, exact JUnit names/counts, no skips,
control-ledger lines, stage order and cost, and source/artifact identity
(`tools/check.py:100-322`). `[O]` `tools/verification.py` rejects a missing suite, a
skipped case or a stale ledger pin. `[I]` The new suites must be ordinary portable
suites; the native lane stays outside the 80-suite inventory.

---

## v0.9 Integration Decisions

### 1. Exact component map

The table above is the complete map. The short version:

- **New fixture/oracle:** `tests/test_pvr_test_card.c`, `tools/encode_pvr_test_card.py`,
  `tests/fixtures/sh4/pvr_test_card.json`, `tests/fixtures/sh4/test_card_pattern.json`,
  `tools/test_card_oracle.py`.
- **New portable suites:** `tests/test_pvr_test_card_contract.py`,
  `tests/test_pvr_test_card_fixture.py`, plus the `db-pvr-testcard` C executable.
- **New host target:** `dreamblast-testcard-host` (and optional
  `dreamblast-testcard-selftest`) in `tools/macos/CMakeLists.txt`, sharing
  `SceneHost.m` through the `DB_TESTCARD_HOST` branch.
- **New optional native lane:** `tools/macos/testcard_selftest.m` +
  `tools/check_test_card_host.py`.
- **Modified evidence/docs:** root `CMakeLists.txt`, `tests/required-suites.json`,
  `tests/required-controls.json`, `tools/verification.py`, `docs/verification.md`,
  `README.md`.
- **Untouched:** Core (`src/`, `include/`), loader, scene fixture/encoder/tests,
  interactive fixture, `host_selftest.m`, `check_host.py`, `test_tier_contract.py`.

### 2. Host target wiring and the byte-identical invariant

**Exact CMake seam:** `tools/macos/CMakeLists.txt`, a new block after the interactive
block (after line 129). The existing required inputs and the scene/selftest targets
(lines 4-52) are not changed. The new block is optional: it activates only when all
three `Dreamblast_TESTCARD_GUEST_*` variables are supplied, so the existing configure
commands in `tools/check_host.py:641-650` and the README keep working.

**Exact `SceneHost.m` seams:**

| Seam | Current lines | Change |
|------|---------------|--------|
| Descriptor selection | 16-25 | Add `#elif defined(DB_TESTCARD_HOST)` with `DB_HOST_GUEST_BYTES DB_TESTCARD_GUEST_BYTES`; keep the `#else` 484 path |
| Guest digest table | 174-177 | Keep `DB_GUEST_SHA256` for the legacy path; the test-card path compares the hex macro |
| `db_load_guest` | 310-346 | Add `#elif defined(DB_TESTCARD_HOST)` for `expectedLength` and the hex digest compare |
| `DBSceneHostCreate` | 1001-1119 | No change; the initial 496 run and scene profile are shared |
| `hostUpdate` | 716-807 | No change; the 1101-budget path is shared |
| `copyCurrentFrame` | 619-669 | No change; the 320x240 RGB565 validation is shared |
| `main` resource lookup | 1644-1648 | Add `#elif defined(DB_TESTCARD_HOST)` → `@"testcard"` |

**Descriptor variables:** `Dreamblast_TESTCARD_GUEST_FILE`,
`Dreamblast_TESTCARD_GUEST_BYTES`, `Dreamblast_TESTCARD_GUEST_SHA256`.
**Compile definitions:** `DB_TESTCARD_HOST=1`, `DB_TESTCARD_GUEST_BYTES`,
`DB_TESTCARD_GUEST_SHA256`.

**What stays byte-identical:** `[O]` The 484-byte interactive guest source
(`tests/test_interactive_devices.c`), its encoded binary, `DB_GUEST_SHA256`, the
selftest workpoints 1597/2698 and pixels `0x07e0`/`0xf800`, and the existing
`dreamblast-scene-host` / `dreamblast-host-selftest` target definitions and compile
definitions. `[I]` Add a portable guard in the new provenance suite that pins the
484-byte guest digest and those four selftest constants, so a future edit cannot
silently change them.

**What cannot stay byte-identical:** `[O]` The native evidence record binds the host
source manifest and the executable SHA-256 (`tools/check_host.py:674-690`,
`SceneHost.m:1501-1556`). Editing `SceneHost.m` changes both. `[I]` The achievable
invariant is: the old evidence *file* is not overwritten; the new record is written to
a new run directory; the semantic observations (guest bytes, workpoints, pixels) are
identical; and the new record is the current one. Do not claim the old record is
current. If the owner requires the old record's hashes to remain valid, the only clean
alternative is a separate host source file (see decision 6, option D), which trades a
duplicated host for byte-identical source hashes.

### 3. Portable proof without the host, and the native lane

**Portable proof (canonical):**

- `tests/test_pvr_test_card.c` embeds the original word listing and provides a
  `--fixture PATH --frame-out PATH` harness. It creates the scene machine, loads the
  encoded guest, runs to the declared workpoint, asserts `DB_STOP_BUDGET` with
  `retired == workpoint`, calls `db_copy_framebuffer`, validates the descriptor and
  writes exactly 153,600 bytes. It does not link AppKit.
- `tests/test_pvr_test_card_contract.py` regenerates the expected frame from
  `test_card_pattern.json` via `tools/test_card_oracle.py`, runs the harness, compares
  every byte, and reports the first mismatch as `offset/x/y/expected/actual`. It owns
  the negative controls: wrong pixel, wrong stride, wrong byte order, truncated
  expected frame, blank expected frame, guest mutant, wrong `FB_ADDR`, wrong register
  tuple, guest fault, missing output.
- `tests/test_pvr_test_card_fixture.py` admits the source/encoder/manifest/spec/oracle,
  pins the reviewed manifest digest, checks the generated binary equals the case, runs
  the independence scan and the literal probes, and refuses altered rights/recipe/
  digests.
- **Where they live:** root `CMakeLists.txt` under `BUILD_TESTING`, as
  `pvr_test_card_contract` and `pvr_test_card_provenance`, both portable. Add
  `db-pvr-testcard` next to `db-scene-framebuffer` (`CMakeLists.txt:113-116`).
- **Why this proves the frame:** the expected bytes never come from the guest, the
  Core, the host or a capture; they come from the frozen spec and the independent
  generator. The C harness only exposes the Core's copied bytes.

**Native lane (optional canonical gate, required for the visible acceptance):**

- `tools/macos/testcard_selftest.m` is a new scripted journey. It waits for the
  declared workpoint, calls `DBSceneHostUpdate`, reads raw pixels via
  `DBSceneHostReadRawPixel`, gets the retained `CGImage` via
  `DBSceneHostCopyCanvasImage`, copies the provider bytes with CoreGraphics directly
  (no new `SceneHost.h` API), and compares probe pixels plus the full-frame SHA-256 to
  the oracle. It writes `native-result.json` with PID, executable digest, workpoint,
  `window_visible`, provider digest and probe values.
- `tools/check_test_card_host.py` builds/installs the Core, encodes the guest,
  configures/builds `dreamblast-testcard-host` and `dreamblast-testcard-selftest` with
  the strict descriptor, launches the selftest directly (background-only), validates
  the report, and records the run. It never uses `open` for the automated lane; the
  owner-visible demo uses `open` or the direct executable with a bounded PID.
- **Where it lives:** outside the 80-suite inventory, macOS-only, background-only.
  `[O]` The existing native lane is manual and gated
  (`.github/workflows/check.yml:14,57`); follow that pattern.

**Build order:**

1. Freeze `test_card_pattern.json` + `tools/test_card_oracle.py` + literal probes.
2. Write `tests/test_pvr_test_card.c` + `tools/encode_pvr_test_card.py`; derive the
   workpoint and `source_revision`; encode the binary.
3. Write `tests/fixtures/sh4/pvr_test_card.json` + `tests/test_pvr_test_card_fixture.py`;
   pin the manifest digest.
4. Write `tests/test_pvr_test_card_contract.py` + the `db-pvr-testcard` target;
   register both suites; run the portable check.
5. Add the `DB_TESTCARD_HOST` branch + the CMake testcard block; build
   `dreamblast-testcard-host`; run a background smoke to prove it loads and draws.
6. Add `testcard_selftest.m` + `tools/check_test_card_host.py`; run the native lane
   background-only; record provider pixels and the full-frame digest.
7. Phase 29: inventory/ledger pins, claim table, debt triage, exact-artifact
   qualification, review/verification/archive/tag.

### 4. Phase 28 / Phase 29 dependency order and safe parallelization

```
Phase 28
  [28.1 spec + oracle] ──► [28.2 guest + encoder + manifest] ──► [28.3 portable contract]
          │                              │                                  │
          │                              └──────────► [28.4 host target] ◄──┘
          │                                                   │
          └──────────► [28.5 claim-table draft]               ▼
                                                       [28.6 native lane]
                                                              │
Phase 29                                                      ▼
  [29.1 inventory + ledger pins] ──► [29.2 claim table] ──► [29.3 debt + public text]
                                                              │
                                                              ▼
                                                    [29.4 exact-artifact qualification]
                                                              │
                                                              ▼
                                                    [29.5 review/verify/archive/tag]
```

**Must precede:**

- The spec/oracle precedes the guest, the encoder and the contract.
- The guest/encoder precedes the manifest, the portable contract and the host
  descriptor values (the descriptor needs the final byte count and SHA-256).
- The portable contract precedes the native lane (the native lane reuses the same
  oracle and expected workpoint).
- The host target precedes the native lane.
- All Phase 28 code and evidence precede Phase 29's exact-artifact qualification.
- The inventory/ledger pins land with the suite registration (same commit), not after.

**Safe parallelization:**

- Spec/oracle authoring with the host CMake scaffolding (independent files; the host
  target's descriptor values are supplied by the driver, not hardcoded).
- Claim-table drafting with debt triage (both are docs/analysis; the final wording
  waits for the native evidence).
- Runbook drafting with the portable contract (the runbook's commands are stable once
  the target name is fixed).
- Independent read-only review of the spec/oracle against the guest source.

**Unsafe parallelization (serialize these files):**

- `tools/macos/SceneHost.m` and `tools/macos/CMakeLists.txt` (shared host code).
- Root `CMakeLists.txt`, `tests/required-suites.json`, `tests/required-controls.json`,
  `tools/verification.py`, `docs/verification.md` (inventory/ledger/docs pins).
- `tests/fixtures/sh4/pvr_test_card.json` and the guest/encoder (digest coupling).
- Any two agents editing the same new fixture or the same evidence file.

### 5. Existing seams and invariants at risk

| # | Invariant | Risk | Mitigation |
|---|-----------|------|------------|
| I-1 | Scene fixture source/encoder/manifest digest | Editing `tests/test_scene_framebuffer.c`, `scene_framebuffer.json` or `encode_scene_fixture.py` breaks the pinned digest (`tests/test_scene_fixture.py:21`, `tools/encode_scene_fixture.py:8-9`) | New parallel files; do not touch the scene set; add a guard that the scene files are unchanged |
| I-2 | Host default guest identity | `SceneHost.m:24,174-177,310-346,1647` pins 484 bytes and the digest | New `DB_TESTCARD_HOST` branch; keep the `#else` path textually unchanged; add a portable guard pinning 484 and the digest |
| I-3 | Interactive self-test oracles | `host_selftest.m:982,1033,1066` hardcodes work 1597/2698 and pixels 0x07e0/0xf800 | Do not edit `host_selftest.m`; put test-card pixel proof in `testcard_selftest.m` |
| I-4 | Native evidence identity | `check_host.py` hashes the host source manifest and executable; `SceneHost.m` edits change both | Refresh at FINAL REF; write to a new run directory; never present the old record as current; record the new source/executable hashes |
| I-5 | Inventory pin | 78 = 56 + 22 in `required-suites.json`, `docs/verification.md:574`, `test_evidence_contract.py:39` | Add 2 portable suites → 80 = 58 + 22 in one commit; derive counts mechanically |
| I-6 | Control ledger pin | 636 entries and the last `LEDGER_PINS` element (`tools/verification.py:586-731`) | Append control lines and one new pin in the same commit; never edit/reorder history |
| I-7 | Sanitizer tests-stage bound | 180 s bound; v0.8 measured 178.5 s (`V09-SCOPE-DELIVERY.md`) | Keep the new suites sub-second; measure at the phase gate; do not widen the bound after a timeout |
| I-8 | Linux portable run | The new suites must run on Ubuntu 24.04 without AppKit | Keep the C harness and Python oracle platform-neutral; no macOS headers in portable code; record the Linux result separately |
| I-9 | Core/loader bounds and API revision | Any `src/`, `include/` or `loader/` edit breaks "no Core change" | Host-only descriptor branch; no public header change; `DB_API_REVISION` stays 8; `core_bound` suite stays green |
| I-10 | Public-text scan | `docs/verification.md`/`README.md` are scanned for inventory numbers, requirement IDs, `.planning` paths and frame-rate figures | Follow the existing style; run `tests/test_evidence_contract.py --group public` before committing docs |
| I-11 | Existing scene target configure contract | `tools/macos/CMakeLists.txt:4-11` requires `Dreamblast_GUEST_FILE`; `check_host.py:641-650` passes only that | Make the test-card block optional (0-or-3 supplied); do not make `Dreamblast_GUEST_FILE` optional |
| I-12 | Native smoke audio assumption | `SceneHost.m:1554` requires `callback_entries != 0`; a silent test card still starts an Audio Queue, but audio failure would fail the smoke | Keep the audio queue for parity, or add a `DB_TESTCARD_HOST` smoke path that does not require audio; do not change the scene path |
| I-13 | Source manifest identity | `verification_source_paths` includes all of `tools/`, `tests/`, `src/`, `include/`, `loader/`, `CMakeLists.txt`, `.github/workflows`, `cmake`, `scripts`; new files change every evidence identity | Expected; refresh at FINAL REF; do not treat old evidence as current |
| I-14 | Host source line-number drift | Adding the descriptor branch shifts `__LINE__`; Release `NSAssert` is compiled out, but source hashes change | Prefer a small branch at the top; compare the Release `dreamblast-scene-host` binary before/after; if it differs, record it and refresh |

### 6. Host approach tradeoffs and recommendation

| Option | What it is | Pros | Cons | Verdict |
|--------|------------|------|------|---------|
| **A. New target + shared `SceneHost.m` + new descriptor** | `dreamblast-testcard-host` from the same source, `DB_TESTCARD_HOST` branch | Smallest new code; reuses the proven run loop, drawing, reset and close; exact size+SHA admission; existing target/guest/oracles untouched; no Core change | Shared source edit; existing native evidence hashes refresh; a third compile-time branch | **Recommended** |
| B. Descriptor on the existing scene target | Make `Dreamblast_GUEST_FILE` a full descriptor trio and add a second target or a runtime descriptor | One target family; no third branch | Touches the existing configure contract and default-guest semantics; higher risk to the existing evidence and runbook; still needs a second bundle for two guests | Not recommended |
| C. Headless-only | No new host target; prove the frame via `db_copy_framebuffer` and an optional PNG | Smallest change; no AppKit | Does not satisfy "owner sees the test card" or "new strict-descriptor host target"; the visible result is only a headless frame | Insufficient |
| D. New standalone host source | New minimal AppKit host, no `SceneHost.m` edit | Existing host source/evidence hashes stay byte-identical | Duplicates the run loop, drawing, identity checks and reset/close; two host implementations to maintain; higher long-term risk | Fallback only if byte-identical source hashes are a hard requirement |

**Recommendation:** Option A. It is the smallest change that keeps the existing
484-byte guest and its oracles intact, adds a genuinely new strict-descriptor target,
and leaves the Core untouched. The shared source edit is honest and bounded; the
existing native evidence is refreshed at FINAL REF rather than silently reused.

**Why not a descriptor on the existing target:** the existing target's
`Dreamblast_GUEST_FILE` is a single file, not a descriptor trio
(`tools/macos/CMakeLists.txt:4-11,39-52`). Turning it into a descriptor changes the
meaning of an already-qualified input and the README/`check_host.py` commands. A new
optional trio is additive and does not disturb the existing lane.

**Why not headless-only:** the milestone's core value is a visible result for the
owner. A headless frame proves the Core bytes but not the production draw path, the
window, or the host's exact-image admission. The native lane is what turns "the frame
bytes are right" into "the owner saw the card".

---

## Scaling Considerations

This is a bounded diagnostic, not a service; the relevant "scale" is the number of
admitted guests, host targets and evidence lanes.

| Growth | Architecture adjustment |
|--------|-------------------------|
| One more guest (v0.9) | One new descriptor trio + one target + one portable suite pair; no Core change |
| Several guests | Factor the descriptor selection into a small header or a shared CMake function; keep each target's exact size/SHA admission |
| Several host lanes | Keep one driver per lane or a shared driver library; never let a lane relax the exact-image admission |
| More portable suites | Keep the canonical check fast; move slow/native work to a separate lane; append ledger pins |
| More display modes | The scene profile's exact-tuple match is the current boundary; a new mode is a Core/profile milestone, not a host milestone |

### Scaling priorities

1. **First bottleneck:** the canonical check's tests-stage 180 s bound. Keep new
   portable suites sub-second; measure the addition before raising any bound.
2. **Second bottleneck:** the native lane's wall-clock fill (1101 instructions per
   60 Hz tick). Keep the native lane out of the canonical check and bound it.
3. **Third bottleneck:** host source/manifest churn. Each shared-source edit refreshes
   native evidence; batch host edits into one phase and refresh once at FINAL REF.

---

## Anti-Patterns

| Anti-pattern | Why it is wrong | Do instead |
|--------------|-----------------|------------|
| Editing the scene fixture or encoder to add a case | Breaks the pinned scene manifest/source digest and re-opens settled evidence | New parallel fixture set |
| Replacing the host's default guest | Breaks the 484-byte selftest oracles and stales the interactive evidence | New target with its own descriptor |
| Relaxing the host to "any size / any hash" | Removes the host's main guest-identity control | Exact size + SHA-256 trio, regular non-symlink file, post-build recheck |
| Using the host or a capture as the expected frame | Proves only self-consistency | Frozen spec + independent oracle + hand-written probes |
| Hash-only comparison | A hash can match a wrong or self-generated frame and explains nothing on failure | Compare every byte; report first mismatch; hash is secondary |
| Putting the native lane in the canonical check | Slow, macOS-only, and hides a broken headless path | Separate background-only lane |
| Forcing the test card to 484 bytes to reuse the scene host | Length alone is not admission; the digest still differs | New descriptor with its own size/digest |
| Adding Core changes for host wiring | Violates "no Core change" and the line bounds | Host/fixture/tooling only |
| A compiled-C twin "for symmetry" | Moves the fixture to the local-toolchain tier and adds toolchain attestation for no milestone gain | Hand-written word listing |
| A second native harness that duplicates `check_host.py` | Two drivers to maintain and two evidence formats | New driver only if it reuses the proven validation helpers; otherwise extend deliberately |
| Treating a denied capture as a pass | Hides missing evidence | `unavailable` with a reason; never a pass |
| Claiming PVR/TA rendering from a VRAM test card | The card writes raw VRAM and four registers only | Claim table: framebuffer registers and raw VRAM only; no PVR/TA, textures, scan-out, timing or game compatibility |

---

## Integration Points

### Internal Boundaries

| Boundary | Communication | Notes |
|----------|---------------|-------|
| Core ↔ portable harness | Public API (`db_create`, `db_load`, `db_run`, `db_copy_framebuffer`) | No private headers; the harness is a normal C consumer |
| Core ↔ native host | Public API + `SceneHost.h` | Host-only observation helpers; no public API revision bump |
| Fixture encoder ↔ manifest | Exact source path/case name + SHA-256 | The encoder is part of the fixture identity |
| Oracle ↔ contract | Frozen spec + generated bytes | The oracle must not read the guest/Core/host/output |
| Contract ↔ inventory | `required-suites.json` + `required-controls.json` + `LEDGER_PINS` | One commit; append-only pins |
| Native driver ↔ selftest | `native-result.json` + PID/executable digest | Validate fresh run ID and identity; never accept a stale report |
| Docs ↔ inventory | `docs/verification.md` inventory sentence | Derived from `required-suites.json`; scanned by the evidence contract |

### External Services

| Service | Integration pattern | Notes |
|---------|---------------------|-------|
| Apple AppKit / CoreGraphics / AudioToolbox | System frameworks in the native target | No new dependency; no signing/notarization |
| ScreenCaptureKit | Optional own-window capture in the existing selftest pattern | Not required for the test-card lane; denial is `unavailable` |
| No network, no disc, no firmware, no KOS, no SDK content | — | The test card is project-original; no external asset |

---

## Sources

Repository observations (read directly, 2026-12-10):

- `include/dreamblast/dreamblast.h:8-53` — profiles, VRAM, four PVR registers, frame constants, API revision 8.
- `src/dreamblast.c:139-141,195-202,469-500` — scene VRAM mapping, aligned 32-bit PVR access, framebuffer copy tuple and `FB_ADDR` offset.
- `tools/macos/SceneHost.m:16-25,174-177,310-346,619-669,716-807,1001-1119,1644-1648` — descriptor pin, guest loader, frame copy, 1101-budget loop, create/reset, resource lookup.
- `tools/macos/CMakeLists.txt:4-52,54-129` — scene targets and the interactive strict-descriptor block.
- `tools/macos/host_selftest.m:982,1033,1066,1455-1456` — interactive workpoints, pixels, fixture default.
- `tests/test_scene_framebuffer.c:28-44,72-93` — the two-page guest and the existing partial-pixel comparison.
- `tests/test_scene_fixture.py:21` — reviewed scene manifest digest.
- `tools/encode_scene_fixture.py:8-9` — fixed scene source path and case names.
- `tests/required-suites.json` — 78 = 56 portable + 22 local-toolchain.
- `tests/required-controls.json` — 636 control entries.
- `tools/verification.py:586-731,733-752` — append-only `LEDGER_PINS` and the pin validator.
- `tools/check.py:100-322` — canonical configure/build/inventory/tests/evidence flow.
- `tools/check_host.py:28-29,623-690` — existing native lane's guest identity and host build.
- `docs/verification.md:375,574` — stale native evidence note and inventory sentence.
- `tests/test_evidence_contract.py:25-45,294-312` — public-text and inventory-sentence checks.
- `.planning/research/V09-PVR-TESTCARD.md` — test-card contract, register recipe, risks.
- `.planning/research/V09-HOST-DEMO.md` — host runbook, proven/unqualified split.
- `.planning/research/V09-VISIBLE-VERIFICATION.md` — oracle, controls, lanes.
- `.planning/research/V09-RIGHTS-SECURITY.md` — admission, rights, threat model.
- `.planning/research/V09-SCOPE-DELIVERY.md` — two-phase scope, process brakes, effort shape.

External sources cited by the sibling research (not re-fetched here): Renesas SH-4
Software Manual (HIGH, manufacturer); KallistiOS `pvr_regs.h` / `video.c` at
`38aeee7` (MEDIUM, software evidence); Sega DreamHAL startup support (MEDIUM-HIGH for
the framebuffer-offset comment). No manufacturer PVR register manual was found; the
four-register surface remains a project declaration and a software recipe, not a PVR
hardware model.

---

*Architecture research for: v0.9 Visible Result — PVR Test Card*
*Researched: 2026-12-10*
