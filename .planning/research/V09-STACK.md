# Stack Research — v0.9 Visible Result (PVR Test Card)

**Domain:** Portable-C17 Sega Dreamcast emulator; new visible-result fixture and native host target
**Researched:** 2026-12-10
**Confidence:** HIGH for repository and host facts; MEDIUM for the recommended new-target/file shapes
**Scope:** Only what is **new or changed** for v0.9. The validated stack (portable C17 Core, Python 3
stdlib tools, CMake/CTest, Apple AppKit/CoreGraphics/AudioToolbox, optional GNU SH-4 toolchain) is
established and was not re-researched.

**Tag legend:** `[S]` external source fact · `[O]` repository observation · `[I]` inference/recommendation ·
`[U]` unknown · `[D]` owner decision.

---

## Direct Answers

### 1. Does the word-listing test card need the SH-4 cross toolchain?

**No.** `[O]` The existing scene guest is a hand-written SH-4 word listing encoded by a standard-library
Python script (`tests/test_scene_framebuffer.c:28-59`, `tools/encode_scene_fixture.py:1-9`). Its manifest
records `cross_toolchain: "not used"` and the runtime as Python 3.9+ stdlib plus a strict C17
compiler/CMake/CTest (`[O]` `tests/fixtures/sh4/scene_framebuffer.json`). The test card can follow the same
path: a new `tests/test_pvr_test_card.c` word array, a new `tools/encode_pvr_test_card.py` (stdlib only,
explicit `UINT16_C(0xNNNN)` tokens, fixed case name), and a new manifest. The C test executable links the
already-built `Dreamblast::Core`; no cross compiler, assembler, linker or retained guest build is involved.

**Portable-tier consequence:** the test-card suite is **portable**. `[O]` The portable tier requires only
CMake 3.26+, Python 3.9+ with assertions, a C17 compiler and POSIX process groups (`README.md:326-330`;
`docs/verification.md:861-871`). It therefore runs in the canonical check, the hosted `ubuntu-24.04` lane
and the Clang ASan/UBSan lane. A compiled-C test card would move to the **local-toolchain** tier (pinned GCC
16.2.0 / Binutils 2.47) and would not run in hosted CI (`[O]` `docs/compiled-guest.md:13`;
`tests/required-suites.json`). Choose compiled C only if the card needs nontrivial pattern math.

### 2. Does the independent oracle need a non-stdlib Python package or a new test framework?

**No.** `[O]` Every existing fixture/oracle tool imports only the standard library (`argparse`, `json`,
`hashlib`, `pathlib`, `re`, `subprocess`, `unittest`, `xml.etree.ElementTree`, etc.;
`tools/encode_scene_fixture.py`, `tests/test_scene_fixture.py`, `tools/check_host.py`). A pattern oracle
needs only `json` (spec), `int.to_bytes`/`struct` (RGB565 LE), `hashlib` (secondary identity) and
`argparse` (CLI). No pytest, numpy, Pillow or other package is needed, and none is installed or pinned.

**Exact command shape** `[I]` (names are phase decisions; the shape follows the existing tools):

```sh
# Generate the expected frame from the frozen spec (no guest/Core/output input)
python3 -I tools/test_card_oracle.py \
  --spec tests/fixtures/sh4/test_card_pattern.json \
  --output build/test-card-expected.rgb565

# Encode the original word listing (stdlib only; no SH-4 toolchain)
python3 -I tools/encode_pvr_test_card.py \
  --source tests/test_pvr_test_card.c \
  --case case_test_card_words \
  --output build/pvr-test-card.bin

# Run the C17 test executable and compare every byte in the Python admission suite
python3 -I tests/test_pvr_test_card.py \
  --runner build/db-pvr-test-card \
  --fixture build/pvr-test-card.bin \
  --expected build/test-card-expected.rgb565
```

Run Python with `-I` (isolated mode) exactly as `scripts/check.sh:4` and every existing test does. The
expected `.rgb565` file is a **build artifact**, never committed; the spec and generator digests are pinned
instead.

### 3. Does the new host target need a new Apple framework, build flag, signing step or dependency?

**No new framework, no new build flag, no signing, no dependency.** `[O]` The existing host links exactly
`Dreamblast::Core`, `-framework AppKit`, `-framework CoreGraphics` and `-framework AudioToolbox`
(`tools/macos/CMakeLists.txt:45-49,103`). `ScreenCaptureKit` is linked only by the self-test target
(`:49`), and a visible-result test-card host does not need capture. `[O]` `SceneHost.m` already imports
AppKit, AudioToolbox, CoreGraphics, CommonCrypto (libSystem, no explicit framework), `dispatch`, `fcntl`,
`stdatomic`, `sys/stat` and `unistd` (`tools/macos/SceneHost.m:1-12`). A full-frame provider read, if added,
uses CoreGraphics (`CGImageGetDataProvider`/`CGDataProviderCopyData`), already linked.

**Exact CMake changes** `[I]` (mirror the existing interactive descriptor, `tools/macos/CMakeLists.txt:54-129`):

1. Add an optional strict descriptor trio, all-or-none:
   `Dreamblast_TESTCARD_GUEST_FILE`, `Dreamblast_TESTCARD_GUEST_BYTES`,
   `Dreamblast_TESTCARD_GUEST_SHA256`.
2. Validate: regular non-symlink file; exact byte count `2..65536` and even; lowercase 64-hex SHA-256;
   `file(SIZE)`/`file(SHA256)` must match; fail on any partial or mismatched descriptor.
3. `set_source_files_properties(... PROPERTIES MACOSX_PACKAGE_LOCATION Resources)`.
4. `add_executable(dreamblast-testcard-host MACOSX_BUNDLE SceneHost.m "${Dreamblast_TESTCARD_GUEST_FILE}")`.
5. `target_compile_definitions(... PRIVATE EXPECTED_BUILD_ID="..." DB_TESTCARD_HOST=1
   DB_TESTCARD_GUEST_BYTES=... DB_TESTCARD_GUEST_SHA256="...")`.
6. `target_link_libraries(... PRIVATE Dreamblast::Core "-framework AppKit" "-framework CoreGraphics"
   "-framework AudioToolbox")`.
7. `set_target_properties(... PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED YES C_EXTENSIONS NO
   OBJC_STANDARD 17 OBJC_STANDARD_REQUIRED YES OBJC_EXTENSIONS NO MACOSX_BUNDLE_GUI_IDENTIFIER
   "org.dreamblast.local.testcard")`.
8. Optional post-build `verify-testcard-guest.cmake` recheck of source and bundled copy, exactly like the
   interactive target (`tools/macos/CMakeLists.txt:108-128`).

In `SceneHost.m`, add a third descriptor branch beside `DB_INTERACTIVE_HOST` and the 484-byte default
(`tools/macos/SceneHost.m:16-24,310-346`): map `DB_TESTCARD_GUEST_BYTES`/`DB_TESTCARD_GUEST_SHA256` into the
size and digest checks. Keep the scene (non-interactive) update loop: the test card must retire exactly
1,101 instructions per `db_run` and loop forever (`[O]` `tools/macos/SceneHost.m:777-800`). Do **not** use
the interactive host's Maple poll mailbox.

**Signing:** none. `[O]` The current targets are ordinary `MACOSX_BUNDLE` builds with no signing,
notarization, entitlements or hardened-runtime flags; the owner's direction is to keep development and
qualification builds unsigned until a distribution milestone (`AGENTS.md:36-38`).

### 4. What versions/tooling are current on this host and pinned in the repo?

**Host (measured 2026-12-10):** `[O]`

| Item | Value |
|---|---|
| macOS | 26.6.2 (build 25G83), arm64 |
| Apple Clang | 21.0.0.21000101 |
| macOS SDK | 26.5 |
| CMake | 4.4.3 |
| Python | 3.15.2 |
| Shell | zsh |

**Repo minimums / pins:** `[O]`

| Item | Pin | Source |
|---|---|---|
| CMake | 3.26 minimum | `CMakeLists.txt:1`; `tools/macos/CMakeLists.txt:1` |
| Python | 3.9 minimum, stdlib only, run with `-I` | `CMakeLists.txt:9`; `README.md:16` |
| C | C17, extensions off, `-Wall -Wextra -Wpedantic -Werror` | `CMakeLists.txt:16-24` |
| Objective-C | ObjC17, extensions off, `-fobjc-arc` for `SceneHost.m` | `tools/macos/CMakeLists.txt:42-47` |
| Apple frameworks | AppKit, CoreGraphics, AudioToolbox; ScreenCaptureKit only for self-test | `tools/macos/CMakeLists.txt:46-49` |
| SH-4 toolchain (optional) | GNU Binutils 2.47, GCC 16.2.0 targeting `sh-elf` | `docs/compiled-guest.md:13` |
| Hosted CI | `ubuntu-24.04`; runner-provided gcc/clang/cmake/python (no versions pinned in the workflow) | `.github/workflows/check.yml` |
| Linux container record | GCC 13.3.0, CMake 3.28.3, Python 3.12.3 (historical, translated x86-64) | `docs/verification.md:20-21` |
| Public API revision | 8 | `include/dreamblast/dreamblast.h`; `docs/verification.md:195` |
| Suite inventory | 78 = 56 portable + 22 local-toolchain | `tests/required-suites.json`; `docs/verification.md:574` |

No new version requirement is introduced by v0.9. The new suite and oracle stay inside these minimums.

### 5. What must NOT be added?

| Do not add | Why | Use instead |
|---|---|---|
| SH-4 cross toolchain for the test card | The guest is a word listing; the toolchain moves the suite to local-toolchain and out of hosted CI | Stdlib encoder + C17 test executable |
| Any non-stdlib Python package (pytest, numpy, Pillow, jsonschema) | Violates the stdlib-only, no-package-manager posture; adds install and CI surface | `json`, `struct`/`to_bytes`, `hashlib`, `argparse`, `unittest` |
| A second test harness or driver | The canonical check, `tools/check_host.py` and the existing CTest/JUnit contract already cover this | Extend the existing driver/lane; add a suite, not a harness |
| A new parser/loader (ELF, disc, container) | The card is a flat word listing; the v0.8 ELF loader is not used | `db_load` with a flat image on `dreamcast-direct-load-scene` |
| Network access, fetch-at-check-time, package manager (Homebrew, vcpkg, Conan, pip) | Checks must never download or bootstrap implicitly (`README.md:16-21`) | Local, project-original source and generated artifacts |
| New Apple framework (Metal, OpenGL, ImageIO, CoreImage, QuartzCore) or a GPU renderer | The host already draws RGB565 through CoreGraphics; no 3D/scan-out is in scope | AppKit/CoreGraphics/AudioToolbox only |
| Signing, notarization, entitlements | Deferred to a distribution milestone (`AGENTS.md:36-38`) | Unsigned local bundles |
| Core/API change or `DB_API_REVISION` bump | The scene profile, four FB registers and `db_copy_framebuffer` already suffice | No `src/`, `include/` or `loader/` change |
| Committed generated binaries, `.rgb565` captures, screenshots or PNGs | Generated/captured data is not an independent expectation and may contain private content | Commit source + encoder + spec + manifest + tests only |
| Relaxed host admission ("any size / any hash") | Exact size + SHA-256 is the host's main guest-identity control | New strict descriptor trio |
| A new host lane in the canonical check | The native lane is slow, macOS-only and gated | Keep it manual, default-false, background-only |

### 6. Stack-level conflicts with the 78-suite check, sanitizer lane, hosted CI or local-toolchain tier?

**No blocking conflict, but four couplings must be handled in one commit.** `[O]` `[I]`

1. **Inventory count.** The current inventory is 78 = 56 portable + 22 local-toolchain
   (`tests/required-suites.json`; `docs/verification.md:574`). Adding one portable suite makes it
   **79 = 57 + 22**; adding a provenance+contract pair makes it **80 = 58 + 22**. `[I]` The inventory
   sentence is regex-checked against `tests/required-suites.json` by `tests/test_evidence_contract.py:39,
   294-297`. Update `tests/required-suites.json`, the public inventory sentence, `README.md`, the tier
   contract counts, the `LEDGER_PINS` entry in `tools/verification.py` and the required control lines in
   `tests/required-controls.json` **together**.
2. **Sanitizer tests-stage bound.** The default test-stage bound is 180 s, configurable 180–900 s via
   `DREAMBLAST_TESTS_TIMEOUT_SECONDS`; the Linux route uses 600 s (`tools/verification.py:464-488`;
   `docs/verification.md:51-55`). The v0.8 sanitizer portable stage ran 178.5 s of 180 s
   (`[O]` `.planning/research/V09-SCOPE-DELIVERY.md`). Measure the new suite at the phase gate; keep 180 s
   only if it fits. Never widen the bound after a timeout.
3. **Hosted CI.** The fast lane runs the portable tier on `ubuntu-24.04` with GCC Release and Clang
   ASan+UBSan, excluding only `vector_contract` (`.github/workflows/check.yml:28-56`). A pure C17 +
   stdlib test-card suite runs there. The native test-card host lane must stay manual/default-false and
   outside the canonical check (`.github/workflows/check.yml:57-70`).
4. **Local-toolchain tier.** Unaffected by a word-listing guest. If the team chooses compiled C instead,
   the test-card suite becomes local-toolchain (needs GCC 16.2.0 / Binutils 2.47 and a retained manifest)
   and hosted CI cannot run it; the Linux story is then "portable tier only, no test-card frame."

Two smaller couplings: `tools/encode_scene_fixture.py:8-9` pins `SOURCE_PATH = 'tests/test_scene_framebuffer.c'`
and `KNOWN_CASES`, and `tests/test_scene_fixture.py` pins the reviewed manifest digest — a **new** source +
encoder + manifest keeps the existing scene evidence byte-identical. `[O]` `tools/check_host.py` pins the
484-byte scene guest's size and digest; a new host lane must add its own descriptor and must not alter the
existing `EXPECTED_GUEST_SIZE`/`EXPECTED_GUEST_SHA256` or its negative controls.

---

## Recommended Stack

### Core Technologies

| Technology | Version | Purpose | Why Recommended |
|---|---|---|---|
| Portable C17 Core | unchanged; API revision 8 | Runs the word-listing guest and copies the frame | `[O]` The scene profile already maps VRAM, the four FB registers and `db_copy_framebuffer`; no Core change is needed |
| Python 3 stdlib | 3.9+ minimum; host has 3.15.2 | Encoder, pattern oracle, admission/comparison test | `[O]` Every existing fixture tool is stdlib-only and run with `-I`; no package install |
| CMake + CTest | 3.26+ minimum; host has 4.4.3 | Builds the C test executable and registers the suite | `[O]` Existing strict-target and JUnit/tier machinery already fits |
| Apple AppKit / CoreGraphics / AudioToolbox | system SDK (26.5 here) | New strict-descriptor native host target | `[O]` `SceneHost.m` and the existing targets already link exactly these three; no new framework |

### Supporting Libraries

| Library | Version | Purpose | When to Use |
|---|---|---|---|
| None new | — | — | `[I]` The test card, oracle and host target need no third-party library |

### Development Tools

| Tool | Purpose | Notes |
|---|---|---|
| `tools/encode_pvr_test_card.py` (new) | Extract bounded explicit words from the new C source | Stdlib only; mirror `tools/encode_scene_fixture.py` (1 MiB source bound, 32,768-word bound, fixed case name) |
| `tools/test_card_oracle.py` (new) | Generate the expected 153,600-byte RGB565 frame from a frozen JSON spec | Stdlib only; must not read the guest source, Core or emulator output |
| `tests/test_pvr_test_card.py` (new) | Admission, provenance, full-frame byte comparison and named negative controls | `unittest`; runs the C executable and compares every byte |
| `db-pvr-test-card` (new CTest executable) | Loads the encoded guest, runs to the declared workpoint, calls `db_copy_framebuffer` | Links `Dreamblast::Core`; same shape as `db-scene-framebuffer` |
| `dreamblast-testcard-host` (new CMake target) | Displays the admitted test card through the production AppKit draw path | Reuses `SceneHost.m`; strict descriptor; no new framework |

---

## Installation

No installation, package manager or network step is required. `[I]`

```sh
# Existing prerequisites only
#   macOS + Apple SDK, CMake 3.26+, Python 3.9+ (stdlib), C17 compiler
#   No SH-4 toolchain, no pip install, no Homebrew, no vcpkg/Conan

sh scripts/check.sh                      # canonical check
python3 -I tools/check_host.py --stage all --build-dir build   # native lane (macOS, background)
```

The new host target is built through the existing `tools/macos` configure, e.g.:

```sh
cmake -S tools/macos -B build/macos-host \
  -DDreamblast_DIR="$PWD/build/dreamblast-sdk/lib/cmake/Dreamblast" \
  -DDreamblast_EXPECTED_PREFIX="$PWD/build/dreamblast-sdk" \
  -DDreamblast_EXPECTED_BUILD_ID="$(cat build/identity-Release.txt)" \
  -DDreamblast_GUEST_FILE="$PWD/build/interactive.bin" \
  -DDreamblast_TESTCARD_GUEST_FILE="$PWD/build/pvr-test-card.bin" \
  -DDreamblast_TESTCARD_GUEST_BYTES=<exact> \
  -DDreamblast_TESTCARD_GUEST_SHA256=<lowercase-64-hex> \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build/macos-host --config Release
```

The existing `Dreamblast_GUEST_FILE` remains required for the current scene host; the test-card trio is
optional and all-or-none. `[I]`

---

## Alternatives Considered

| Recommended | Alternative | When to Use Alternative |
|---|---|---|
| Word-listing guest + stdlib encoder (portable) | Compiled-C guest via GCC 16.2.0/Binutils 2.47 | Only if the card needs nontrivial pattern math or reusable drawing code; accept local-toolchain tier and no hosted-CI coverage |
| New `dreamblast-testcard-host` target with its own descriptor | Replace the existing 484-byte scene guest, or relax the host to any size/hash | Never for this milestone; replacing stales existing self-test oracles and native evidence, and relaxing removes the identity control |
| Extend `tools/check_host.py` with a test-card lane | A separate `tools/check_test_card_host.py` | Only if the existing driver cannot express the lane without obscuring it; prefer reuse to avoid a second harness |
| New source + encoder + manifest | Add a case to `tests/test_scene_framebuffer.c` / `encode_scene_fixture.py` | Only if the team deliberately re-reviews and re-pins the existing scene manifest digest in one commit |
| Python stdlib oracle | numpy/Pillow/pytest | Never; the frame is 153,600 bytes and byte comparison is trivial with stdlib |
| CoreGraphics RGB565 provider | Metal/OpenGL/GPU renderer | Not in scope; PVR/TA rendering is a later milestone |

---

## What NOT to Use

| Avoid | Why | Use Instead |
|---|---|---|
| Cross toolchain for a word listing | Adds a local-toolchain dependency for a fixture that needs none | Stdlib encoder + C17 executable |
| New package manager / virtualenv / `requirements.txt` | The project has no package install step and checks never download | Python 3 stdlib, `python3 -I` |
| New test framework | The canonical check, CTest/JUnit, `unittest` and the tier/ledger validators already enforce semantics | Existing CTest suite + Python `unittest` |
| New parser/loader (ELF/disc/container) | The card is a flat image on the existing scene profile | `db_load` with a flat word array |
| New Apple framework or GPU path | The host already draws the frame through AppKit/CoreGraphics | Same three frameworks |
| Signing/notarization now | Deferred to a distribution milestone | Unsigned local bundle |
| Core/API revision change | The existing scene profile and four registers suffice | No `src/`, `include/` or `loader/` change |
| Committed `.bin`, `.rgb565`, PNG or screenshot | Generated/captured data is not an independent oracle and may contain private content | Source + encoder + spec + manifest + tests |
| A second native harness | Duplicates validation and invites drift | Extend the existing driver/lane |
| Native lane in the canonical check | Slow, macOS-only, gated | Manual, default-false, background-only |

---

## Stack Patterns by Variant

**If the guest is a hand-written word listing (recommended):**
- Use the portable tier; add the suite(s) to `tests/required-suites.json` `portable`.
- Because there is no cross toolchain and no retained guest build; hosted CI and the sanitizer lane run it.

**If the guest is compiled C:**
- Use the local-toolchain tier; require GCC 16.2.0/Binutils 2.47 and a retained manifest.
- Because compiled output needs toolchain attestation and disassembly evidence; hosted CI cannot run it.

**If the host target is silent:**
- Still link AudioToolbox unless a `DB_NO_AUDIO` compile branch is added, because `SceneHost.m` imports and
  uses AudioToolbox unconditionally.
- Because removing the framework is a source change with no milestone benefit; the existing path is already
  bounded and silent when the guest programs no PCM.

**If a full-frame host read is added:**
- Use CoreGraphics provider bytes (`CGImageGetDataProvider`/`CGDataProviderCopyData`) in the host only.
- Because it is a host observation, not a public-API change, and needs no new framework.

---

## Version Compatibility

| Package A | Compatible With | Notes |
|---|---|---|
| CMake 3.26+ | Python 3.9+, C17/ObjC17 | `[O]` The repo's minimums; host CMake 4.4.3 and Python 3.15.2 satisfy them |
| Python 3.9+ stdlib | `-I` isolated mode | `[O]` Existing tools rely on `argparse`, `json`, `hashlib`, `pathlib`, `re`, `unittest` |
| AppleClang 21 / macOS 26.6.2 / SDK 26.5 | AppKit, CoreGraphics, AudioToolbox | `[O]` Host measurement; the existing targets build and the native lane is macOS-only |
| GCC 16.2.0 / Binutils 2.47 | `sh-elf`, local-toolchain tier | `[O]` Optional; **not** required by the word-listing test card |
| Hosted `ubuntu-24.04` | Portable tier | `[O]` Runner-provided tool versions are not pinned; the suite must stay stdlib-only and fast |

---

## Confidence Assessment

| Area | Confidence | Reason |
|---|---|---|
| No cross toolchain for word listing | HIGH | Existing scene fixture and manifest prove the stdlib-only recipe; `cross_toolchain: not used` |
| Stdlib-only oracle | HIGH | Every existing fixture/oracle tool imports only stdlib; the frame is a simple byte array |
| New host target / CMake changes | HIGH for the mechanism; MEDIUM for the exact descriptor names | The interactive descriptor is a direct template; the test-card trio is a recommendation |
| No new framework/signing | HIGH | Current `tools/macos/CMakeLists.txt` links exactly three frameworks and no signing |
| Versions/pins | HIGH for host and repo; MEDIUM for hosted-runner defaults | Host commands and repo files were read directly; the workflow does not pin tool versions |
| Inventory/CI coupling | HIGH | Counts, regex and ledger checks are in the tree; the exact new count is a phase decision |

---

## Open Stack Questions for Discuss-Phase

1. `[D]` One combined `test_card_contract` suite (79 = 57 + 22) or a provenance+contract pair
   (80 = 58 + 22)? Recommendation: follow the scene pattern (pair) if provenance checks are substantial.
2. `[D]` New source + encoder + manifest, or extend the existing scene source/encoder with a new case and a
   new reviewed digest? Recommendation: new files; keep the existing scene evidence byte-identical.
3. `[D]` New `dreamblast-testcard-host` target vs an extended descriptor on the existing scene target?
   Recommendation: new target with its own strict descriptor trio; do not touch the existing default.
4. `[D]` Silent card (no audio) vs reuse the existing PCM path? Recommendation: silent; no device-use
   announcement and no audibility overclaim.
5. `[U]` Whether a full-frame host read is required for the native lane, or sampled probe pixels plus a
   provider digest suffice. Either is host-only; neither changes the Core.
6. `[D]` Does the test-card suite join the sanitizer and Linux portable runs? Recommendation: yes for the
   portable tier; measure the 180 s bound at the phase gate before accepting it.

---

## Sources

**Repository (read directly, 2026-12-10):**
- `CMakeLists.txt` (CMake 3.26, Python 3.9, strict C17, target/test registration)
- `tools/macos/CMakeLists.txt` (framework links, interactive descriptor, strict validation)
- `tools/macos/SceneHost.m` (guest descriptor macros, 484-byte digest, update loop, fixture path)
- `tools/encode_scene_fixture.py`, `tests/test_scene_framebuffer.c`, `tests/fixtures/sh4/scene_framebuffer.json`
- `tests/required-suites.json` (78 = 56 + 22), `tests/required-controls.json`, `tests/test_tier_contract.py`
- `tools/verification.py:464-488` (test-stage bound), `tests/test_evidence_contract.py:39,294-297` (inventory regex)
- `.github/workflows/check.yml` (ubuntu-24.04, portable tier, manual native lane)
- `docs/verification.md:195,574,861-871` (API revision, inventory, tiers), `docs/compiled-guest.md:13` (toolchain)
- `README.md:16-21,326-330,492-548` (prerequisites, tiers, host runbook)
- `AGENTS.md:36-38` (unsigned builds), `.planning/research/V09-*.md` (sibling lens facts)

**Host commands (measured 2026-12-10):**
- `cmake --version` → 4.4.3; `python3 --version` → 3.15.2; `clang --version` → Apple clang 21.0.0.21000101;
  `sw_vers` → macOS 26.6.2 (25G83); `uname -m` → arm64; `xcrun --show-sdk-version` → 26.5.

**External sources:** none fetched for this stack note. No new upstream dependency was evaluated, so no
external version claim is made. The Apple frameworks are OS APIs already in use; the SH-4 toolchain is the
already-qualified optional local pin.

---

*Stack research for: v0.9 Visible Result — PVR Test Card*
*Researched: 2026-12-10*
