# Phase 28: Visible Result: Native Scene Host and PVR Test Card - Research

**Researched:** 2026-12-10
**Domain:** Dreamcast SH-4 direct-load scene profile; native AppKit host; portable byte-exact evidence
**Confidence:** HIGH for repository facts and phase shape; MEDIUM for the unbuilt card/host details
**Scope note:** No new external literature search. The milestone synthesis (`.planning/research/V09-RESEARCH-SUMMARY.md`) already covers external evidence; this document grounds the phase in the repository as it exists today.

<user_constraints>
## User Constraints (from CONTEXT.md)

### Locked Decisions

#### Evidence structure (VER-08)
- Land the test card as a provenance + contract suite pair: an admission suite (source, encoder, digest, rights, manifest pin) and a behavior suite (frame, registers, descriptor, named negative controls). Inventory moves from 78 = 56 + 22 to 80 = 58 + 22. — **Reversibility:** costly — the suite count is pinned across `tests/required-suites.json`, `tests/required-controls.json`, `tools/verification.py` `LEDGER_PINS`, `docs/verification.md`, `README.md`, the tier contract and `tests/test_scene_qualification.py`; changing it later is a coordinated multi-file edit.

#### Owner-visible run
- The owner-observed run shows the existing 484-byte interactive guest's frame in the existing scene host, then the new test card in `dreamblast-testcard-host`. The automated journey and the owner observation are recorded separately; the owner observation is an observation, never a qualification.
- Launch is owner-initiated: the agent builds and prepares the exact command, the owner runs `open` and observes. Build and automated evidence stay background-only. The run is announced and bounded; nothing takes focus without the owner starting it.

#### Card appearance
- The pattern is eight horizontal colour bars, 30 rows each, full width, in SMPTE-style order: white, yellow, cyan, green, magenta, red, blue, black. The last pixel `(319,239)` is the nonzero sentinel `0x7E57`, written last, replacing the bottom bar's final pixel.

#### Decided autonomously
- [Fixture] Q: "New original guest or modify an existing one?" → Selected: "New word-listing test card; the 484-byte interactive and 172-byte scene guests stay untouched" — new files; deleting them reverts.
- [Fixture] Q: "Word listing or compiled C?" → Selected: "Word listing with a stdlib encoder, staying in the portable tier" — one source and one encoder script.
- [Fixture] Q: "Pad the guest to 484 bytes?" → Selected: "No; the descriptor trio carries the exact even byte count" — a manifest field, not a design constraint.
- [Pattern] Q: "Fill width and instruction?" → Selected: "MOV.L 32-bit stores, full-width rows, 30 rows per bar" — instruction choice is internal; the oracle reads the frozen frame.
- [Pattern] Q: "Sentinel?" → Selected: "Nonzero 0x7E57 at (319,239), written last" — one value in the frozen spec.
- [Registers] Q: "Register tuple?" → Selected: "FB_CFG_1=5, FB_CFG_2=9, FB_SIZE=0x0013BC9F, aligned in-VRAM FB_ADDR, enable last" — matches the existing scene evidence; one manifest block.
- [Oracle] Q: "Proof shape?" → Selected: "Full-frame byte compare against a frozen-spec Python oracle; descriptor including vram_offset asserted; SHA-256 secondary" — one script and one test.
- [Oracle] Q: "Independence guards?" → Selected: "Guest source must not contain the expected digest; generator reads only the spec; literal probes asserted" — test-only, cheap to revise.
- [Rights] Q: "Fixture rights posture?" → Selected: "original-local-authorized / not-authorized-pending-owner-decision" — one JSON field each.
- [Host] Q: "Which host target?" → Selected: "New optional dreamblast-testcard-host with its own descriptor trio; shared SceneHost.m gains one compile-time branch" — new target; remove the CMake block to revert.
- [Host] Q: "Native driver shape?" → Selected: "New check_test_card_host.py importing the proven capture/report validators; leave check_host.py's admitted identity alone" — new file.
- [Host] Q: "Audio smoke?" → Selected: "Keep the Audio Queue silent for parity; the test-card smoke does not require callback consumption" — one compile-time branch.
- [Host] Q: "Capture policy?" → Selected: "Bounded full-frame provider read when available, probe pixels plus provider digest fallback; unavailable with a reason is never a pass; no committed screenshot" — host-driver policy.
- [Evidence] Q: "Refresh timing?" → Selected: "Refresh the native evidence record once at FINAL REF after the host tree freezes; never present the old record as current" — evidence file only.
- [Core] Q: "Any Core, loader or API change?" → Selected: "None; Core 3,047/3,500, loader 333/350, DB_API_REVISION 8" — the existing core_bound and api_contract suites enforce it.

### Claude's Discretion
- The exact frozen palette words, probe coordinates beyond the sentinel, first-mismatch diagnostic wording, and which negative-control mutants are cheapest to express.
- Plan decomposition and the ordering of host-target versus native-lane work within the phase.

### Deferred Ideas (OUT OF SCOPE)
- A second `FB_ADDR` control run, a 1-pixel border, and an auto-exit `--run-ms` — omitted unless free.
- Any PVR/TA rendering, scan-out, frame-rate or hardware-accuracy claim — out of scope for v0.9.
- Publishing, pushing, merging or releasing — the local tag is the milestone marker.
</user_constraints>

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|------------------|
| VIS-01 | Installed/relocated SDK consumers and the existing native scene host build and launch at the recorded artifact; window visible; 484-byte interactive frame; automated journey records `window_visible`, exact raw RGB565 pixels, real PCM callback consumption, reset, clean close; capture `unavailable` with a reason when not authorized; owner observation recorded separately. | The existing `tools/check_host.py --stage all` lane already produces every one of these observations; the phase is a run-and-record task plus the separate owner-observed `open`. See "VIS-01 is an existing lane, not new code" and Validation Architecture. |
| VIS-02 | Original hand-written SH-4 word-listing test card admitted with exact source revision, encoder, digest and rights; writes the declared 320×240 RGB565 pattern into scene VRAM and sets `FB_CFG_1=5`, `FB_CFG_2=9`, `FB_SIZE=0x0013BC9F`, aligned in-VRAM `FB_ADDR`; no Core change. | Scene decode rows already include `MOV.L` store, `ADD #imm`, `DT`, `BF`, `MOV.L @(disp,PC)`, `MOV #imm`, `NOP`, `BRA`; `db_copy_framebuffer` matches exactly the `{5,9,0x0013bc9f}` row. See "Card design" and "Architecture Patterns". |
| VIS-03 | `db_copy_framebuffer` returns the declared 320×240 RGB565 LE snapshot (640 stride, 153,600 bytes); every byte matches an independent Python oracle generated from a spec frozen before the guest; descriptor including `vram_offset` asserted; wrong pixel, wrong stride, wrong `FB_ADDR`, truncated fill, refused register tuple, missing output and guest fault each fail with a distinct named reason. | The Core copy path and snapshot struct are fixed and source-read; the negative-control matrix below maps each required failure to a concrete producer and a distinct reason string. |
| VIS-04 | New strict-descriptor `dreamblast-testcard-host` displays the card at the admitted exact identity; the 484-byte interactive guest's source, digest and semantic observations stay byte-identical; the shared `tools/macos` host-source hash change is recorded so the native evidence record is refreshed at FINAL REF. | The interactive descriptor trio is the exact pattern to mirror; every site in `SceneHost.m` that hard-codes 484/496/1101 is enumerated below; the host-source hash is recorded by the existing drivers. |
| VIS-05 | No Core change: `src/`, `include/` and `loader/` stay at 3,047/3,500 and 333/350; `DB_API_REVISION` stays 8. | Measured this session: `tracked_core_lines()` returns 3,047; `loader/*.c|h` is 333 lines; header line 40 defines revision 8. `core_bound`, `elf_loader_bound` and `api_contract` enforce it. |
</phase_requirements>

## Summary

Phase 28 is an evidence phase wearing a visible-result coat. The visible part is the *existing* native scene host, which already draws the admitted 484-byte interactive guest's 320×240 RGB565 frame through `db_copy_framebuffer`; the automated journey that records `window_visible`, raw pixels, PCM callback consumption, reset and clean close already exists as `tools/check_host.py --stage all` (it builds both the production `dreamblast-scene-host` and the `dreamblast-host-selftest`, then runs the selftest for the automated observations; the owner launches the production app). The only genuinely new product artifact is an original hand-written SH-4 word-listing test card plus a strict-descriptor host target that displays it.

The hard constraints are already decided and source-verified: the scene profile decodes every instruction the card needs (`MOV.L Rm,@Rn`, `ADD #imm`, `DT`, `BF`, `MOV.L @(disp,PC)`, `NOP`, `BRA`), `db_copy_framebuffer` matches exactly the `{5, 9, 0x0013bc9f}` register row and returns a 153,600-byte 640-stride RGB565 snapshot, and no Core/loader/API change is required. The real risks are evidence identity and test design: an oracle that mirrors the guest, a truncated fill that hides inside the black bottom bar, a wrong `FB_ADDR` hidden by a shifted expectation, a host-source edit that silently invalidates the committed native record, and inventory/ledger drift across pinned files.

**Primary recommendation:** Land these workstreams in this order — (1) run and record the existing native journey at a freshly recorded artifact, with the owner-observed `open` recorded separately; (2) freeze `test_card_pattern.json` + `tools/test_card_oracle.py` *before* writing the guest, then admit the guest through a provenance suite; (3) prove the card in a portable contract suite with a full-frame Python-oracle byte compare, an exact `source_revision` guard, descriptor assertions including `vram_offset`, and seven named negative controls; (4) add a fully `#ifdef DB_TESTCARD_HOST`-gated branch to `SceneHost.m`, a new CMake descriptor trio and a background-only `check_test_card_host.py` driver — then record the host-source hash change and leave the native record refresh to FINAL REF in Phase 29.

## Architectural Responsibility Map

| Capability | Primary Tier | Secondary Tier | Rationale |
|------------|--------------|----------------|-----------|
| Frame copy + four PVR registers + `vram_offset` | API / Backend (Core) | — | `db_copy_framebuffer` already owns the only copy path; the phase must not change it. |
| Card word listing + literal pool | Guest / Fixture | — | Original SH-4 words executed by the unchanged interpreter under the scene profile. |
| Pattern spec + Python oracle | Verification / Test tooling | — | Independent expected-frame producer, frozen before the guest; never reads the guest. |
| Portable full-frame proof + named negatives | Verification / Test tooling | — | CTest suite on the portable tier; no retained toolchain. |
| Provenance admission (source/encoder/digest/rights) | Verification / Test tooling | — | Mirrors `tests/test_scene_fixture.py`; pins the reviewed manifest digest. |
| Native display of the card | Browser / Client (AppKit host) | — | `dreamblast-testcard-host` is the presentation tier; the guest writes pixels, the host copies and presents. |
| Native journey evidence (existing lane) | Verification / Test tooling | Browser / Client | `tools/check_host.py` drives the real app and validates its own report. |
| Owner observation | Host / Process (manual) | — | A dated observation, never a qualification. |
| Inventory / ledger / docs pins | Verification / Test tooling | — | Coordinated multi-file edit; the ledger's `tier_contract` line embeds the counts. |

## Standard Stack

### Core (all pre-existing; no new dependency)

| Library / Tool | Version | Purpose | Why Standard |
|----------------|---------|---------|--------------|
| C17 (strict, extensions off) | Apple clang 21.0.0 (clang-2100.1.1.101) | Core + C harness | Project standard; `db_strict()` applies `C_STANDARD 17`, `C_EXTENSIONS OFF`. `[VERIFIED: CMakeLists.txt:16-17,45-55]` |
| CMake / CTest | 4.4.3 | Build, suite registration, JUnit | Existing canonical driver. `[VERIFIED: environment probe]` |
| Python standard library | 3.15.2 (manifests declare a 3.9 minimum) | Admission, oracle, drivers | No third-party packages; `-I` isolated mode in CTest commands. `[VERIFIED: tests/fixtures/sh4/interactive.json:19-24; tools/encode_scene_fixture.py:1-3]` |
| AppKit + CoreGraphics + AudioToolbox | macOS 26.6.2 SDK | Native host | Already linked by every host target. `[VERIFIED: tools/macos/CMakeLists.txt:46]` |
| ScreenCaptureKit | macOS 26.6.2 SDK | Optional own-window capture only | Self-test-only; unavailable is never a pass. `[VERIFIED: tools/macos/CMakeLists.txt:49]` |
| CommonCrypto (`CC_SHA256`) | system | Guest/executable identity | Already used by `SceneHost.m`; never hand-rolled. `[VERIFIED: tools/macos/SceneHost.m:332-333]` |

### Supporting

| Library | Version | Purpose | When to Use |
|---------|---------|---------|-------------|
| `tools/check.py` + `scripts/check.sh` | in-tree | Canonical configure/build/discover/execute/evidence | Every phase gate. `[VERIFIED: scripts/check.sh:1-5]` |
| `tools/verification.py` | in-tree | Policy, tier, ledger-pin validators | Inventory and ledger edits. `[VERIFIED: tools/verification.py:236-300,586-750]` |
| `tools/compiled_artifact.py` | in-tree | Bounded reads, strict JSON, hashing | The new native driver should import it rather than re-implement. `[VERIFIED: tools/compiled_artifact.py:35-80]` |

### Alternatives Considered

| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| Word listing + stdlib encoder | Compiled-C guest | Moves the suite to the local-toolchain tier and out of hosted CI for no milestone gain. Locked out by CONTEXT.md. |
| New `dreamblast-testcard-host` | Descriptor on the existing scene target | Touches a qualified configure contract; rejected in research and locked out by CONTEXT.md. |
| Full-frame Python oracle | C harness self-oracle | Would mirror the guest and weaken independence; rejected. |
| Byte compare | SHA-256 only | A hash-only proof cannot report the first mismatch and is a named pitfall; rejected. |

**Installation:** none. No `npm`, `pip`, `cargo` or new framework is added. `[VERIFIED: CMakeLists.txt:1-90; tools/macos/CMakeLists.txt:1-52]`

## Package Legitimacy Audit

**No external package is installed in this phase.** The work uses the existing C17/CMake/Python-stdlib/Apple-framework stack. No package-legitimacy check is applicable.

## Architecture Patterns

### System Architecture Diagram

```
frozen spec (JSON)                      original word listing
tests/fixtures/sh4/                     tests/test_pvr_test_card.c
test_card_pattern.json                  (case_pvr_test_card_words[])
        |                                        |
        | tools/test_card_oracle.py              | tools/encode_pvr_test_card.py
        v                                        v
153,600-byte oracle frame  <---- compare ----> C harness (db-pvr-testcard)
        ^                                        |
        |                                        | db_create(DB_SCENE_PROFILE_ID)
        |                                        | db_load(encoded guest)
        |                                        | db_run(work)  [guest writes VRAM + 4 registers]
        |                                        | db_copy_framebuffer(153,600)
        |                                        v
        |                                 descriptor {width,height,stride,format,valid,
        |                                             length,vram_offset,source_revision,retired}
        |                                        |
   test_card_contract (Python/CTest) -----------+
        |
        +--> test_card_provenance (Python/CTest): source/encoder/manifest/rights/pin

native lane (background only):
  CMake descriptor trio -> dreamblast-testcard-host / -selftest
        -> SceneHost.m (#ifdef DB_TESTCARD_HOST) -> db_copy_framebuffer -> CGImage
        -> testcard_selftest.m: window_visible, raw/provider frame digest,
           probe pixels, reset, clean close, capture unavailable+reason
        -> tools/check_test_card_host.py validates the report

owner lane (separate observation):
  owner runs `open .../dreamblast-scene-host.app` then `open .../dreamblast-testcard-host.app`
```

### Recommended Project Structure

```
tests/
├── test_pvr_test_card.c              # word listing + C harness + named controls
├── test_pvr_test_card_contract.py    # portable behavior suite (oracle + negatives)
├── test_pvr_test_card_fixture.py     # portable admission/provenance suite
└── fixtures/sh4/
    ├── test_card_pattern.json        # frozen pattern spec (before the guest)
    └── pvr_test_card.json            # admission manifest (mirrors scene_framebuffer.json)
tools/
├── encode_pvr_test_card.py           # stdlib, bounded, exact UINT16_C tokens
├── test_card_oracle.py               # stdlib, reads only the spec
└── check_test_card_host.py           # native driver, imports check_host validators
tools/macos/
├── SceneHost.m                       # + #ifdef DB_TESTCARD_HOST branch
├── SceneHost.h                       # + full provider-frame copy for the selftest
├── testcard_selftest.m               # new selftest
└── CMakeLists.txt                    # + testcard descriptor trio + targets
```

### VIS-01 is an existing lane, not new code

`tools/check_host.py --stage all` already does the whole VIS-01 journey:

- runs `sh scripts/check.sh` once and binds that fresh report/JUnit to the exact Core build identity (`run_canonical_check`); `[VERIFIED: tools/check_host.py:554-601]`
- builds the installed and relocated SDK consumers and asserts their named oracles (`installed_scene_consumer`, `relocated_scene_consumer`, `stale_metadata_control`, `foreign_archive_control`); `[VERIFIED: tools/check_host.py:1480-1588]`
- builds the host targets, launches the real app, and records `window_visible`, raw RGB565 pixels, production draw, real Audio Queue callbacks, guest PCM consumption, reset and synchronous close; `[VERIFIED: tools/check_host.py:1604-1640]`
- runs the three named native negative controls and records the optional own-window capture as `unavailable` with a reason when not authorized. `[VERIFIED: tools/check_host.py:1642-1680; tools/check_host.py:726-791]`

The phase does **not** re-implement this. It runs the lane at a freshly recorded artifact, records the resulting identity and observations, prepares the exact owner `open` command, and records the owner observation separately. The local `build-phase9-core` directory predates the current Core-input contract (`core-inputs.txt` is absent) and must not be presented as the current artifact; the fresh canonical check records the identity this phase uses. `[VERIFIED: local build directory inspection]`

### Card design (recommended; freeze before the guest)

- **Geometry:** 320×240 RGB565 LE, 640-byte stride, 153,600 bytes; eight horizontal bars, 30 rows each, full width, in the locked order white, yellow, cyan, green, magenta, red, blue, black. `[ASSUMED: palette words]`
- **Recommended palette words:** white `0xFFFF`, yellow `0xFFE0`, cyan `0x07FF`, green `0x07E0`, magenta `0xF81F`, red `0xF800`, blue `0x001F`, black `0x0000`. `[ASSUMED: design]`
- **Fill:** `MOV.L Rm,@Rn` (0x2002) writes two identical pixels per store. Each bar is 30 × 640 / 4 = 4,800 long stores; eight loops = 38,400 stores = 153,600 bytes. Each loop body is `MOV.L R1,@R0; ADD #4,R0; DT R2; BF loop` (4 retired instructions per store). `[ASSUMED: design; instruction rows verified in src/db_cpu.c:427-453]`
- **Sentinel:** after the fill, load the derived address `0xa50257fe` (VRAM base + 153,598) and store `0x7E57` with `MOV.W`, written last. `[ASSUMED: derived]`
- **Registers:** set `FB_CFG_2=9`, `FB_SIZE=0x0013BC9F`, `FB_ADDR=0` (4-aligned, in-VRAM), then `FB_CFG_1=5` last (the enable bit). The Core's `frame_rows[0]` matches exactly `{5, 9, 0x0013bc9f}`. `[VERIFIED: src/dreamblast.c:471-474]`
- **Park:** end in `BRA .` + `NOP` so any host overrun is harmless; the portable suite runs the exact workpoint and asserts the exact `source_revision`. `[ASSUMED: design]`
- **Derived counts:** `source_revision` = 38,400 VRAM long stores + 1 VRAM word sentinel + 4 PVR register stores = 38,405, plus any setup stores; the exact value must be derived from the final listing and frozen. `[ASSUMED: estimate; increment rule verified in src/dreamblast.c:934]`
- **Harness check order (makes the reasons distinct):** copy status → descriptor shape → stride → `vram_offset` → `source_revision` (`fill-truncated`) → every byte (`pixel-mismatch`) → `retired`. `[ASSUMED: design]`

### Pattern 1: Strict descriptor trio (mirror the interactive block exactly)

**What:** Three CMake inputs that must be supplied together: file, exact byte count, SHA-256.
**When to use:** The new `dreamblast-testcard-host` target.

The interactive block is the template: it counts supplied inputs, refuses a partial trio, refuses a symlink or non-regular file, checks the byte count is an even integer in `[2, 65536]`, checks the SHA-256 is 64 lowercase hex, re-hashes the file, and writes a post-build re-verification script for the bundled copy. `[VERIFIED: tools/macos/CMakeLists.txt:54-129]`

```cmake
set(_interactive_inputs
  Dreamblast_INTERACTIVE_GUEST_FILE
  Dreamblast_INTERACTIVE_GUEST_BYTES
  Dreamblast_INTERACTIVE_GUEST_SHA256)
...
if(NOT _interactive_supplied EQUAL 0 AND NOT _interactive_supplied EQUAL 3)
  message(FATAL_ERROR "The interactive guest file, exact byte count and SHA-256 are one descriptor")
endif()
```
`[VERIFIED: tools/macos/CMakeLists.txt:54-66]`

### Pattern 2: Compile-time guest identity in the shared host source

**What:** `DB_HOST_GUEST_BYTES` and a compile-time digest decide which image the host accepts.
**When to use:** The testcard branch must not touch the interactive or scene branch text.

```c
#ifdef DB_INTERACTIVE_HOST
#define DB_HOST_GUEST_BYTES DB_INTERACTIVE_GUEST_BYTES
...
#else
#define DB_HOST_GUEST_BYTES 484U
#endif
```
`[VERIFIED: tools/macos/SceneHost.m:16-25]`

The load path branches again on the expected length and digest: `[VERIFIED: tools/macos/SceneHost.m:310-346]`. The interactive branch compares a lowercase hex string; the scene branch compares a static byte array. A testcard branch should use the hex-string compare.

### Pattern 3: Portable semantic harness with independent checks

**What:** A C harness that runs the guest and checks guest memory *before* consulting snapshots, then checks the snapshot descriptor and every pixel.
**When to use:** `tests/test_pvr_test_card.c`.

```c
CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE, samples, sizeof(samples)) == DB_OK && ...);
CHECK(db_copy_framebuffer(a, frame_before, sizeof(frame_before), &first_metadata) == DB_OK);
CHECK(check_descriptor(&first_metadata, 0U, CASE_SOURCE_REVISION0, CASE_PAGE0_WORK));
```
`[VERIFIED: tests/test_scene_framebuffer.c:572-573,678-681]`

The pixel checker reports `pixel-mismatch offset=0x%08x row=%u column=%u expected=0x%04x actual=0x%04x`. `[VERIFIED: tests/test_scene_framebuffer.c:84-87]`

### Pattern 4: Provenance suite with a reviewed manifest digest pin

**What:** Parse the manifest strictly, recompute every digest, compare against a pinned canonical digest, then run negative mutations.
**When to use:** `tests/test_pvr_test_card_fixture.py`.

`REVIEWED_MANIFEST_SHA256 = '334d0fac...'` is the scene example; `admit()` asserts every field and `canonical_digest(record)` must equal the pin. `[VERIFIED: tests/test_scene_fixture.py:21,46-130]`

### Pattern 5: Native report validation with unavailable-is-not-a-pass

**What:** The driver validates a bounded, strict JSON report and treats capture `unavailable` as an explicit non-pass outcome with a reason.
**When to use:** `tools/check_test_card_host.py`.

```python
unavailable_reasons = {"screen_capture_access_denied", "screencapturekit_unsupported", "own_window_not_found"}
```
`[VERIFIED: tools/check_host.py:732]`

### Anti-Patterns to Avoid

- **Editing the scene fixture to add the card:** `tests/test_scene_fixture.py:21` pins the whole reviewed manifest digest; the scene source/encoder/manifest must stay untouched.
- **Padding the card to 484 bytes:** 484 is the interactive guest's size, not a design anchor. The descriptor trio carries the exact even byte count.
- **A second harness or demo wrapper:** the existing driver/runbook is enough; a wrapper duplicates validation.
- **Re-implementing capture/report validators:** import the proven `check_host.py` helpers; never reimplement `unavailable`/PID/digest rules.
- **Running the card guest every tick:** the card is one-shot; run it to its workpoint once, then `db_run(machine, 0U)` and re-copy.

## Don't Hand-Roll

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| Bounded untrusted JSON | New parser | `check_host.read_json_object` / `compiled_artifact.strict` | Duplicate-key, non-finite, FIFO and size-bound handling already proven. `[VERIFIED: tools/check_host.py:71-109]` |
| SHA-256 / tree manifests | New hashing | `check_host.sha256`, `tree_files_manifest`, `manifest_digest` | Exact identity semantics used by the existing evidence record. `[VERIFIED: tools/check_host.py:112-124,683-695]` |
| Window capture validation | New capture rules | `check_host._validate_window_capture` and the `_capture_*` helpers | `unavailable`-with-reason, PID/window/geometry/pixel rules already enforced. `[VERIFIED: tools/check_host.py:706-791]` |
| LaunchServices attribution | New launcher | `check_host.run_launch_services` | Handshake/PID/executable attribution, `-g` background, bounded output, owned-group cleanup. `[VERIFIED: tools/check_host.py:279-369]` |
| Word-list encoding | New encoder | Mirror `tools/encode_scene_fixture.py` / `encode_interactive_fixture.py` | Exact `UINT16_C` token grammar, 1 MiB/32,768-word bounds, reviewed case names. `[VERIFIED: tools/encode_scene_fixture.py:6-53]` |
| Core line/loader/API bound | New counter | `core_bound`, `elf_loader_bound`, `api_contract` | Existing gates; `tracked_core_lines()` measured 3,047 this session. `[VERIFIED: tests/test_core_bound.py:88-99]` |

**Key insight:** Every hard problem in this phase already has a proven in-tree solution. The new code is glue: a word listing, a spec-driven oracle, a strict manifest, a C harness, a host branch and a driver.

## Evidence Identity and Refresh

This is not a rename/refactor phase, so a runtime-state inventory is not applicable. The evidence-identity analogue is material because the phase edits a shared host source and re-pins an inventory.

| Identity | Current state | Phase 28 action |
|----------|---------------|-----------------|
| Core source manifest | `src/`, `include/`, `loader/`, `CMakeLists.txt`, `cmake/DreamblastConfig.cmake.in` | Unchanged in `src/`/`include/`/`loader/`; root `CMakeLists.txt` gains test registrations (normal, recorded in the source manifest). `[VERIFIED: tools/verification.py:60-69]` |
| Core total | 3,047 lines | Must remain 3,047; measured this session via `tracked_core_lines()`. |
| Loader total | 333 lines | Must remain 333; `loader/dreamblast_elf.c` 266 + `loader/dreamblast_elf.h` 67. |
| API revision | 8 | Must remain 8; `include/dreamblast/dreamblast.h:40`. |
| Interactive guest | source `tests/test_interactive_devices.c`, digest `0c5b3778…`, 484 bytes | Must stay byte-identical; `check_interactive_host.py` re-encodes it from source and asserts `OLD_GUEST_SHA256`. `[VERIFIED: tools/check_interactive_host.py:24,389-397]` |
| Host source | `tools/macos/SceneHost.h`, `SceneHost.m`, `CMakeLists.txt`, `interactive_selftest.m`, `check_host.py`, `check_interactive_host.py`, … | Changes; the new digests are recorded, not presented as the old record. `[VERIFIED: tools/check_interactive_host.py:29-32]` |
| Committed native record | `docs/verification.md:375` already says native evidence is stale after revision 8 and "deliberately not refreshed" | Update the paragraph to name the test-card host-source change; the refresh happens at FINAL REF (Phase 29). |
| Inventory | 78 = 56 + 22 | 80 = 58 + 22, in one commit with the ledger pin. |

**The canonical question:** *After the card and host target land, what evidence still claims to describe the current host?* The answer must be "only the FINAL REF refresh"; until then, the record is dated and explicitly stale.

## Common Pitfalls

### Pitfall 1: A truncated fill hides in the black bottom bar
**What goes wrong:** The last bar is black (`0x0000`) and VRAM starts zeroed, so a fill that stops inside the black bar produces the same bytes as a complete fill. The `(319,239)=0x7E57` sentinel does not help when the truncation is the *last long store* (pixel 318 stays black, which is correct).
**Why it happens:** Byte comparison alone is blind where expected == zero.
**How to avoid:** Assert the exact `source_revision` in the descriptor **before** the byte compare, and name the shortfall `fill-truncated source_revision=N expected=M`. Every VRAM/PVR store increments `source_revision`, so a shortened fill is visible even when bytes are not. `[VERIFIED: src/dreamblast.c:934]`
**Warning signs:** A mutant that removes one loop iteration still "passes" a bytes-only check.

### Pitfall 2: The oracle mirrors the guest
**What goes wrong:** The generator reads the guest source, or the expected digest appears in the guest, so the comparison is self-consistency.
**How to avoid:** Freeze the spec and oracle first (commit before the guest); scan the oracle source for any reference to the guest source/binary/manifest; assert the guest source contains no 64-hex expected digest; assert literal palette/sentinel probes in both directions; pin the spec's freeze commit as an ancestor of the guest's first commit (`git merge-base --is-ancestor`, the pattern in `tools/vectors.py:1398-1406`).

### Pitfall 3: Wrong `FB_ADDR` hidden by a shifted oracle
**What goes wrong:** The guest fills at offset 0 but sets `FB_ADDR` elsewhere; a hand-built expectation from "the same place" would agree.
**How to avoid:** The oracle spec declares `vram_offset: 0`; the harness asserts `snapshot.vram_offset == declared` and reports `descriptor-offset-mismatch expected=0x00000000 actual=0x…`; the wrong-address control sets `FB_ADDR=4` (aligned, in-VRAM) so only the descriptor check fires first.

### Pitfall 4: Hash-only proof
**What goes wrong:** A digest match is treated as pixel proof; the first mismatch cannot be located.
**How to avoid:** Compare every byte and report `offset/x/y/expected/actual`; keep SHA-256 as a secondary identity; add a one-byte mutant that the byte compare catches even though a hash would too.

### Pitfall 5: The host-source edit silently invalidates the native record
**What goes wrong:** Editing `tools/macos/SceneHost.m`/`CMakeLists.txt` changes the host-source and bundle hashes; the old record is presented as current.
**How to avoid:** Record the new host-source digest; update `docs/verification.md:375`; refresh once at FINAL REF. `[VERIFIED: tools/check_host.py:1494-1500,1777-1781]`

### Pitfall 6: Inventory and ledger drift
**What goes wrong:** Adding suites without updating every pin, or updating the ledger without re-pinning its bytes.
**How to avoid:** One commit updates `tests/required-suites.json` (80/58/22), `tests/test_scene_qualification.py` hard-coded sets/counts (lines 280-331), `CMakeLists.txt` `add_test` lines, `docs/verification.md:574` inventory sentence, the `tier_contract` ledger line, and `LEDGER_PINS` (append a new element). The current last pin is `('8db5dfb7…', 636, 'registered the elf_consumer_contract local suite and moved the tier contract counts to 56 portable and 78 total')`. `[VERIFIED: tools/verification.py:729-730]` The ledger line that embeds the counts is `PASS: tier_contract portable=56 local_toolchain=22 controls=31/31 rejected configure=portable:56 full=78`. `[VERIFIED: tests/required-controls.json:626]`

### Pitfall 7: The testcard branch changes the interactive target
**What goes wrong:** New code compiled into the interactive target alters its behavior.
**How to avoid:** Put every new block under `#ifdef DB_TESTCARD_HOST`; build `dreamblast-interactive-selftest` before and after and compare SHA-256; keep the guest source/digest untouched. If the executable differs for a benign reason, record the hash change and verify the `interactive_guest_contract` semantics are unchanged.

### Pitfall 8: The host hard-codes the interactive guest's timing
**What goes wrong:** `DBSceneHostCreate` runs 496 setup instructions and `hostUpdate` runs 1101 per tick, requiring exact counts. `[VERIFIED: tools/macos/SceneHost.m:1037-1050,777-793]`
**How to avoid:** A `DB_TESTCARD_HOST` branch must skip the 496 setup run, run its own declared work once, and then use `db_run(machine, 0U)` for idle ticks. `db_run(machine, 0U)` returning `retired == 0` is already proven. `[VERIFIED: tests/test_scene_framebuffer.c:738-739]`

### Pitfall 9: Silent audio vs the smoke's callback requirement
**What goes wrong:** The shared smoke validity requires `life.callback_entries != 0U`; a silent test-card queue may legitimately never enter the callback.
**How to avoid:** In the test-card branch, do not require callback entries; record them as an observation. `[VERIFIED: tools/macos/SceneHost.m:1554-1556]`

### Pitfall 10: Sanitizer tests-stage headroom is thin
**What goes wrong:** The sanitizer `tests-portable` stage measured 169.795 s against the unchanged 180 s bound (STATE Phase 27), leaving ~10 s.
**How to avoid:** Keep both new suites cheap (one C harness run plus a handful of mutant runs, no retained toolchain); measure the addition at the Phase 29 gate and keep the bound only if it fits. `[VERIFIED: .planning/STATE.md:481]`

### Pitfall 11: Public-text scan trips
**What goes wrong:** Public prose names requirement IDs, planning paths or home paths; the evidence contract refuses.
**How to avoid:** Keep `VIS-0x`, `.planning` and `/Users/` out of `docs/`, `README.md`, `tests/`, `tools/`, `src/`, `include/`, `loader/`, `cmake/`, `scripts/`, `.github/workflows`. `[VERIFIED: tests/test_evidence_contract.py:41-48,300-312]`

### Pitfall 12: Instruction alignment and literal-pool rules
**What goes wrong:** A 32-bit store to an unaligned VRAM/PVR address faults; a `MOV.L @(disp,PC)` literal must be 4-byte aligned.
**How to avoid:** VRAM base `0xa5000000` and 640-byte rows are 4-aligned; the derived sentinel address `0xa50257fe` (base + 153,598) is 2-aligned for `MOV.W` `[ASSUMED: derived]`; keep the literal pool 4-byte aligned. `[VERIFIED: src/db_cpu.c:1111-1117,1160-1174]`

## Code Examples

### The public frame contract the card must satisfy

```c
#define DB_FRAME_WIDTH UINT32_C(320)
#define DB_FRAME_HEIGHT UINT32_C(240)
#define DB_FRAME_STRIDE_BYTES UINT32_C(640)
#define DB_FRAME_BYTES UINT32_C(153600)
...
#define DB_API_REVISION UINT32_C(8)
```
`[VERIFIED: include/dreamblast/dreamblast.h:33-40]`

```c
typedef struct db_framebuffer_snapshot {
    uint32_t width, height, stride_bytes, format, valid, length_bytes;
    uint32_t vram_offset;
    uint64_t source_revision, retired;
} db_framebuffer_snapshot;
```
`[VERIFIED: include/dreamblast/dreamblast.h:94-98]`

### The frame row the card must select

```c
static const struct { uint32_t control, write, size, width, height, bytes, format; } frame_rows[] = {
    {5U, 9U, UINT32_C(0x0013bc9f), DB_FRAME_WIDTH, DB_FRAME_HEIGHT, DB_FRAME_BYTES, DB_PIXEL_FORMAT_RGB565_LE},
    {1U, 8U, UINT32_C(0x00177d3f), 640U, 480U, DB_FRAME_MAX_BYTES, DB_PIXEL_FORMAT_RGB555_LE}
};
```
`[VERIFIED: src/dreamblast.c:471-474]`

### The copy contract (unchanged)

```c
if ((machine->pvr_fb_cfg_1 & 1U) == 0U) return DB_NO_OUTPUT;
...
if (row == rows || (machine->pvr_fb_addr & UINT32_C(3)) != 0U ||
    machine->pvr_fb_addr > DB_SCENE_VRAM_SIZE ||
    frame_rows[row].bytes > DB_SCENE_VRAM_SIZE - machine->pvr_fb_addr)
    return DB_UNSUPPORTED;
if (capacity < frame_rows[row].bytes) return DB_RESOURCE_EXHAUSTED;
memcpy(destination, machine->scene_vram + machine->pvr_fb_addr, frame_rows[row].bytes);
```
`[VERIFIED: src/dreamblast.c:480-492]`

The snapshot sets `stride = 2 * width` (640), `format`, `valid = 1`, `length = 153600`, `vram_offset = pvr_fb_addr`, `source_revision`, `retired`. `[VERIFIED: src/dreamblast.c:493-497]`

### Scene-decoded instructions the card can use

The trailing comments are annotations mapping each encoding to its mnemonic; the mask/match/profile/op values are verbatim.

```c
{UINT16_C(0xf00f), UINT16_C(0x2002), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_STORE},      /* MOV.L Rm,@Rn */
{UINT16_C(0xf000), UINT16_C(0x1000), DB_ROW_SCENE, 0U, DB_OP_DISP_STORE},                    /* MOV.L Rm,@(disp,Rn) */
{UINT16_C(0xf00f), UINT16_C(0x2006), DB_ROW_SCENE, 0U, DB_OP_PREDEC_STORE},                  /* MOV.L Rm,@-Rn */
{UINT16_C(0xf000), UINT16_C(0x7000), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_ADD_IMM},   /* ADD #imm,Rn */
{UINT16_C(0xf0ff), UINT16_C(0x4010), DB_ROW_SCENE, 0U, DB_OP_DT},                            /* DT Rn */
{UINT16_C(0xff00), UINT16_C(0x8b00), DB_ROW_SCENE, 1U, DB_OP_BF},                            /* BF label */
{UINT16_C(0xf000), UINT16_C(0xd000), DB_ROW_SCENE, 1U, DB_OP_LITERAL_L},                     /* MOV.L @(disp,PC),Rn */
```
`[VERIFIED: src/db_cpu.c:427-453]`

### Store width and alignment

```c
const unsigned width = is_disp_store || is_predec_store ? 4U : 1U << (opcode & 3U);
const uint32_t address = machine->state.gpr[n] + ...;
if ((address & (width - 1U)) != 0U || kind == DB_MEMORY_INVALID) { ... DB_STOP_STORE_FAULT ... }
```
`[VERIFIED: src/db_cpu.c:1111-1124]`

### `source_revision` increments on every VRAM/PVR store

```c
if (kind == DB_MEMORY_PVR || kind == DB_MEMORY_VRAM) ++machine->source_revision;
```
`[VERIFIED: src/dreamblast.c:934]`

### The smoke validity that must be relaxed for a silent card

```objc
BOOL valid = wrote && focus.window_visible != 0U && life.callback_entries != 0U &&
    [record[@"fixture_sha256"] length] == 64U && [record[@"executable_sha256"] length] == 64U &&
    afterClose.synchronous_dispose_succeeded != 0U && afterClose.callbacks_balanced_at_dispose != 0U;
```
`[VERIFIED: tools/macos/SceneHost.m:1554-1556]`

## State of the Art

| Old Approach | Current Approach | When Changed | Impact |
|--------------|------------------|--------------|--------|
| 172-byte scene guest proves two RGB565 pages through waypoints | 484-byte interactive guest proves input/pixel/PCM through the native host | Phase 10/14 | The visible lane already exists; Phase 28 reuses it. |
| Scene host hard-codes 484/496/1101 | Interactive descriptor trio supplies exact identity | Phase 10 | The test-card target mirrors this; no Core change. |
| Native evidence is a committed record | Record is dated and refreshed at FINAL REF | Phase 27/28 | Never present the old record as current. |

**Deprecated/outdated:** the milestone synthesis's "one combined suite (79 = 57 + 22)" option — CONTEXT.md locked the provenance + contract pair (80 = 58 + 22).

## Recommended Plan Decomposition

DOC-01 allows at most two commits per plan (one implementation/test, one docs/SUMMARY) and forbids a separate prerequisite plan for inventory, ledger, validation, security or STATE bookkeeping. A shape that honors that:

1. **Plan 28-01 — Existing host journey at the recorded artifact (VIS-01).** Run `python3 -I tools/check_host.py --stage all --build-dir build` in the background; record the fresh build identity, `window_visible`, raw RGB565 pixels, PCM callback consumption, reset, clean close and capture `unavailable`+reason. Prepare the exact owner `open` commands; record the owner observation separately. No product code.
2. **Plan 28-02 — Frozen spec, oracle, guest, encoder, manifest, provenance suite (VIS-02).** Commit the spec + oracle first, then the guest + encoder + manifest + `pvr_test_card_provenance`; pin the reviewed manifest digest. This is where the "spec predates the guest" ancestry is established.
3. **Plan 28-03 — Portable contract suite, named negatives, inventory/ledger pins (VIS-03, VER-08 inventory half).** Add `tests/test_pvr_test_card.c`, `tests/test_pvr_test_card_contract.py`, the `CMakeLists.txt` registrations, the 80 = 58 + 22 pins and the `tier_contract` ledger line + `LEDGER_PINS` append in the same implementation commit.
4. **Plan 28-04 — Test-card host target and native lane (VIS-04).** Add the `DB_TESTCARD_HOST` branch, the CMake descriptor trio, `testcard_selftest.m`, the full provider-frame copy and `check_test_card_host.py`; run background-only; record the host-source hash change and the stale-record note.
5. **Plan 28-05 — Phase evidence and Core-bound record (VIS-05).** Record the Core/loader totals, the suite count, the owner observation and the docs paragraph update; run the full portable and full checks. Phase 29 owns FINAL REF, the sanitizer measurement, the claim table and the tag.

If the planner prefers four plans, fold Plan 28-05's docs commit into Plan 28-04 and keep the evidence record in the phase SUMMARY.

## Assumptions Log

| # | Claim | Section | Risk if Wrong |
|---|-------|---------|---------------|
| A1 | The exact card word listing, its workpoint and its `source_revision` are not yet written; the values in this research are derived estimates. | Card design, VIS-02/03 | The manifest pin and descriptor assertions must be re-derived from the final listing; a wrong workpoint truncates or overruns the fill. |
| A2 | A `MOV.L` fill of eight 4,800-store loops plus a `MOV.W` sentinel fits the scene decoder with no Core change. | Card design | A needed instruction form outside the scene rows would force a Core change and fail VIS-05. |
| A3 | The interactive target's executable stays byte-identical after adding a fully `#ifdef DB_TESTCARD_HOST`-gated branch. | Pitfall 7 | If it differs, record the hash change and rely on the semantic suite; the requirement only mandates guest source/digest/semantics. |
| A4 | The two new suites fit the ~10 s sanitizer `tests-portable` headroom. | Pitfall 10 | If not, Phase 29 must raise the bound or cut work; VER-08 makes this a measured gate. |
| A5 | `open` reliably delivers a visible window on macOS 26.6.2 for the owner-observed run. | VIS-01 | If not, record the observation as "not seen" with the reason; never a qualification. |
| A6 | Screen Recording is not authorized, so own-window capture records `unavailable` with a reason. | VIS-01/04 | If authorized, the capture path runs and must pass its own independent pixel/geometry oracle; still not a substitute for the portable proof. |
| A7 | The full provider frame read returns exactly 153,600 bytes for the RGB565 `CGImage`. | Host design | If not, fall back to probe pixels plus a provider digest, recorded with a reason. |
| A8 | The test-card selftest can run with `DBSceneHostSetBackgroundSmoke` and not take focus. | Host design | If the window is not visible, the lane records `FOREGROUND_UNAVAILABLE` and cannot qualify; the owner run remains the visible observation. |
| A9 | The spec-first ancestry check is available and stable in this checkout. | Provenance | If `.git` is unavailable, record the freeze revision and rely on the source-scan and literal-probe guards. |
| A10 | The recommended palette literals (white `0xFFFF`, yellow `0xFFE0`, cyan `0x07FF`, green `0x07E0`, magenta `0xF81F`, red `0xF800`, blue `0x001F`, black `0x0000`) are the frozen words. | Card design | Any different frozen word is fine; the oracle and probe table must agree with the spec. |

## Open Questions (RESOLVED)

1. **Exact card workpoint and `source_revision`**
   - What we know: each VRAM/PVR store increments `source_revision`; 38,400 long stores + 1 sentinel + 4 register stores = 38,405 writes, plus any setup stores.
   - What's unclear: the final word count and the exact retired count after eight loops and setup.
   - Recommendation: derive both from the final listing, freeze them in the manifest, and let the provenance suite's reviewed digest pin them.
   - **Resolved:** Plan 28-03 declares `CASE_WORK` and `CASE_SOURCE_REVISION` 38405 in the listing and records the workpoint in `expectation.frames[0].work` and `derivation`; Plan 28-04 asserts both in the harness and against the manifest; the provenance suite pins the reviewed manifest digest. The final listing is the authority if the store count differs.

2. **Whether the testcard host needs a fourth compile-time value for the workpoint**
   - What we know: the host must not run 1101 per tick.
   - What's unclear: exact-work define vs a generous fixed budget plus a park loop.
   - Recommendation: pass `DB_TESTCARD_WORK` from CMake (derived from the manifest) and end the guest in a `BRA .`/`NOP` park loop as defense in depth.
   - **Resolved:** Plan 28-05 passes `DB_TESTCARD_WORK` from CMake, validates it in the `DB_TESTCARD_HOST` identity block, runs exactly that count in `DBSceneHostCreate` and `resetScene`, runs 0 per update tick, and keeps the guest's `BRA .`/`NOP` park loop.

3. **Full provider frame read vs probe pixels**
   - What we know: the `CGImage` is created from the raw 153,600-byte `frameData` with 640 stride. `[VERIFIED: tools/macos/SceneHost.m:394-405]`
   - What's unclear: whether `CGDataProviderCopyData` always returns the full 153,600 bytes at runtime.
   - Recommendation: add a bounded full-frame provider copy; if it returns a different length, fall back to probe pixels + provider digest with a recorded reason.
   - **Resolved:** Plan 28-05 adds `DBSceneHostCopyProviderFrame` for the bounded 153,600-byte copy. If the length differs, the selftest records the probe pixels plus a provider digest with an admitted reason, and the driver accepts the fallback only with that reason; it is never recorded as a full-frame pass.

4. **Owner observation record placement**
   - What's known: it must be separate from qualification.
   - Recommendation: a phase-local `28-OWNER-OBSERVATION.md` (or a SUMMARY section) with the artifact identity, the exact command, the date and what the owner reported; never a public file and never a suite result.
   - **Resolved:** Plans 28-01 and 28-05 use the phase-local `28-OWNER-OBSERVATION.md` with the artifact identity, the exact `open` command, the date and a `pending owner observation`/`seen`/`not seen` status; it is never a public file or a suite result.

5. **Native driver scope**
   - What we know: `check_host.py` already validates the existing lane; the new driver should import its validators.
   - Recommendation: a new `tools/check_test_card_host.py` with its own report schema and negative controls, importing `read_json_object`, `sha256`, `tree_files_manifest`, `manifest_digest`, `_validate_window_capture`, `run_launch_services`; do not touch `EXPECTED_GUEST_SIZE/SHA256`.
   - **Resolved:** Plan 28-05 adds `tools/check_test_card_host.py`, imports those six validators from `check_host.py`, keeps its own `REPORT_KEYS`, `OBSERVATION_KEYS` and `NEGATIVE_REASONS`, and does not change `EXPECTED_GUEST_SIZE`/`EXPECTED_GUEST_SHA256`.

## Environment Availability

| Dependency | Required By | Available | Version | Fallback |
|------------|------------|-----------|---------|----------|
| macOS | Native host | ✓ | 26.6.2 (25G83), arm64 | — |
| Xcode CLT / Apple clang | Build | ✓ | clang 21.0.0 | — |
| CMake / CTest | Build + suites | ✓ | 4.4.3 | — |
| Python 3 | Admission/oracle/drivers | ✓ | 3.15.2 | Manifests state 3.9 minimum. |
| AppKit / CoreGraphics / AudioToolbox | Native host | ✓ | SDK 26.5 | — |
| ScreenCaptureKit | Optional capture | ✓ (framework) | SDK 26.5 | Capture `unavailable` with a reason if permission/OS refuses. |
| LaunchServices (`open`) | Owner-observed run | ✓ (system) | — | If launch fails, record `NATIVE_LAUNCH`; do not retry or force focus. |
| Git | Provenance ancestry check | ✓ | — | Record the freeze revision if `.git` is unavailable. |

**Missing dependencies with no fallback:** none.
**Missing dependencies with fallback:** ScreenCaptureKit authorization (fallback: `unavailable` with a reason); LaunchServices foreground delivery (fallback: owner observation recorded as not seen).

## Validation Architecture

### Test Framework

| Property | Value |
|----------|-------|
| Framework | CTest (CMake 4.4.3) + Python stdlib `unittest` scripts; canonical driver `tools/check.py` via `scripts/check.sh`. |
| Config file | `tests/required-suites.json` (schema 2), `tests/required-controls.json` (schema 1), `CMakeLists.txt` `add_test` block. |
| Quick run command | `cmake --build build --target db-pvr-testcard && ctest --test-dir build -R "pvr_test_card" --output-on-failure` |
| Full suite command | `sh scripts/check.sh` (full tier); `sh scripts/check.sh -DDREAMBLAST_TIER=portable` for the portable tier. |
| Native lane command | `python3 -I tools/check_host.py --stage all --build-dir build` (existing) and `python3 -I tools/check_test_card_host.py --stage all --build-dir build` (new). |

### What the portable contract suite asserts (VIS-02, VIS-03)

1. **Admission/provenance (`pvr_test_card_provenance`)** — mirrors `tests/test_scene_fixture.py`:
   - source path `tests/test_pvr_test_card.c`, exact SHA-256, `source.revision`;
   - encoder path `tools/encode_pvr_test_card.py`, exact SHA-256, recipe and runtime;
   - rights: `original-local-authorized` / `not-authorized-pending-owner-decision` per item, `external_assets: none`;
   - profile `dreamcast-direct-load-scene` with the scene bases/entry/stack and `image_max` 65536;
   - one case with exact byte size and SHA-256; `binary` identity equals the case;
   - expectation block: pattern-spec path + digest, `vram_offset: 0`, register tuple `FB_CFG_1=5`, `FB_CFG_2=9`, `FB_SIZE=0x0013BC9F`, `FB_ADDR` aligned, workpoint and `source_revision`;
   - `REVIEWED_MANIFEST_SHA256` pin via `canonical_digest(record)`;
   - strict JSON: duplicate-key rejection, non-finite rejection, bounded reads;
   - malformed-source controls: non-`UINT16_C` token, `0x10000`, empty array, duplicate case, unreviewed extra case, 32,769 words, wrong case name;
   - independence guards: oracle source reads only the spec (source scan), guest source contains no expected digest, literal probes agree both ways, spec freeze commit precedes the guest source commit.

2. **Behavior (`pvr_test_card_contract`)** — drives the C harness:
   - `tools/test_card_oracle.py --spec tests/fixtures/sh4/test_card_pattern.json --output <oracle>` produces exactly 153,600 bytes;
   - `tools/encode_pvr_test_card.py` produces the admitted binary;
   - the C harness runs the guest, copies the frame and compares every byte to the oracle;
   - descriptor assertions: `width=320`, `height=240`, `stride_bytes=640`, `format=DB_PIXEL_FORMAT_RGB565_LE`, `valid=1`, `length_bytes=153600`, `vram_offset=0`, `source_revision=<derived>`;
   - the raw dump is independently compared to the oracle a second time;
   - a one-byte oracle mutant reports the exact first-mismatch diagnostic.

### Named negative controls and distinct failure reasons (VIS-03)

| Required control | Producer | Distinct reason (proposed exact wording) |
|------------------|----------|-------------------------------------------|
| Wrong pixel | Guest mutant: one bar's color literal changed, same store count | `pixel-mismatch offset=0x%08x row=%u column=%u expected=0x%04x actual=0x%04x` |
| Wrong stride | Harness expectation mutated to 1280 | `descriptor-stride-mismatch expected=1280 actual=640` |
| Wrong `FB_ADDR` | Guest mutant: `FB_ADDR=4`, fill at 0 | `descriptor-offset-mismatch expected=0x00000000 actual=0x00000004` |
| Truncated fill | Guest mutant: one loop iteration removed (same bytes in the black bar) | `fill-truncated source_revision=%llu expected=%llu` |
| Refused register tuple | Guest mutant: `FB_CFG_1=1` | `register-tuple-refused status=%d` (`DB_UNSUPPORTED`) |
| Missing output | Guest mutant: `FB_CFG_1` enable bit clear | `no-output status=%d` (`DB_NO_OUTPUT`) |
| Guest fault | Guest mutant: unaligned/out-of-VRAM store | `guest-fault stop=%d address=0x%08x` (`DB_STOP_STORE_FAULT`) |
| Malformed fixture (bonus) | Truncated/oversized/wrong-digest binary | `fixture-identity` refusal in the driver/harness |

Order matters: descriptor shape → stride → `vram_offset` → `source_revision` (`fill-truncated`) → byte compare (`pixel-mismatch`) → `retired`. This ordering is what makes the truncated-fill reason distinct from the wrong-pixel reason and what catches the black-bar truncation.

### Oracle independence checks

- `tools/test_card_oracle.py` imports stdlib only (`argparse`, `json`, `hashlib`, `pathlib`, `struct`/`int.to_bytes`) and opens only the spec and the output path.
- A fragment-built source scan asserts the oracle text contains no reference to `tests/test_pvr_test_card.c`, the guest binary, the manifest, or a 64-hex frame digest. The project already builds forbidden patterns from fragments so the scanner does not match itself. `[VERIFIED: tests/test_evidence_contract.py:41-48]`
- The guest source scan asserts no 64-hex digest literal appears in `tests/test_pvr_test_card.c`.
- Literal probes: the spec's palette words and sentinel `(319,239)=0x7E57` appear in both the spec and the C harness probe table.
- Freeze order: `git merge-base --is-ancestor <spec-commit> <guest-commit>` (pattern: `tools/vectors.py:1398-1406`); if `.git` is unavailable, record the freeze revision and rely on the other guards.

### Native-lane assertions (VIS-01, VIS-04)

| Assertion | Existing lane | New test-card lane |
|-----------|---------------|--------------------|
| `window_visible` | `DBSceneHostFocusObservation.window_visible`; recorded by the smoke. `[VERIFIED: tools/macos/SceneHost.m:1369]` | Same, via `orderFront` + `backgroundSmoke`. |
| Exact raw RGB565 pixels | `DBSceneHostReadRawPixel`; neutral `0x07e0`, pressed `0xf800`. `[VERIFIED: tools/macos/SceneHost.m:1198-1204]` | Probe each of the eight bars + the sentinel. |
| Full-frame native check | Optional capture (ScreenCaptureKit) or provider pixels. | Bounded full provider-frame copy compared to the oracle; fallback probe pixels + provider digest. |
| Real PCM callback consumption | `DBSceneHostVerifyConsumedPCM` / `DBSceneHostGetPCMObservation`. | Not required for the silent card; record callback entries as an observation. |
| Reset | `DBSceneHostResetCount` and post-reset replay. | Reset clears the frame and replays the same card. |
| Clean close | `callbacks_balanced_at_dispose` + `synchronous_dispose_succeeded`. | Same. |
| Capture unavailable with reason | `_validate_window_capture` refuses `unavailable` without a reason. `[VERIFIED: tools/check_host.py:732-747]` | Same validator. |
| Exact identity | build id, API revision, executable SHA, bundle SHA before/after. | Same plus the testcard descriptor trio. |

### Core-bound guard (VIS-05)

- `core_bound` measures `tracked_core_lines()` (currently 3,047) against `STOP22 = 3500`, warns above `3150`. `[VERIFIED: tests/test_core_bound.py:46-47,88-99]`
- `elf_loader_bound` measures `loader/` (currently 333) against 350. `[VERIFIED: tests/test_loader_bound.py:9,25]`
- `api_contract` and the header helper read `DB_API_REVISION UINT32_C(8)`. `[VERIFIED: include/dreamblast/dreamblast.h:40; tools/verification.py:20-27]`
- The phase must record both totals and the revision at the phase gate; no new file may enter `src/`, `include/` or `loader/`.

### Phase Requirements → Test Map

| Req ID | Behavior | Test Type | Automated Command | File Exists? |
|--------|----------|-----------|-------------------|--------------|
| VIS-01 | Existing host journey: installed/relocated consumers, visible window, raw pixels, PCM, reset, close, capture unavailable/reason | native + installed consumer | `python3 -I tools/check_host.py --stage all --build-dir build`; `installed_consumer` CTest | ✅ existing |
| VIS-02 | Card admitted and writes the declared frame + registers | portable admission + contract | `ctest --test-dir build -R pvr_test_card --output-on-failure` | ❌ Wave 0 |
| VIS-03 | Full-frame oracle compare, descriptor incl. `vram_offset`, seven named negatives | portable contract | `ctest --test-dir build -R pvr_test_card_contract --output-on-failure` | ❌ Wave 0 |
| VIS-04 | Test-card host displays the admitted identity; interactive guest unchanged; host-source hash recorded | native + contract | `python3 -I tools/check_test_card_host.py --stage all --build-dir build`; `interactive_guest_contract`, `interactive_host_driver_contract` | ❌ driver Wave 0 |
| VIS-05 | Core 3,047/3,500, loader 333/350, revision 8 | portable | `ctest --test-dir build -R "core_bound|elf_loader_bound|api_contract" --output-on-failure` | ✅ existing |

### Sampling Rate

- **Per task commit:** the focused suite(s) for that plan (`pvr_test_card_provenance`, `pvr_test_card_contract`, or the native driver's contract tests).
- **Per wave merge:** `sh scripts/check.sh -DDREAMBLAST_TIER=portable` (fast, hosted-equivalent).
- **Phase gate:** `sh scripts/check.sh` (full) plus the existing native lane; record Core/loader totals and the suite count.

### Wave 0 Gaps

- [ ] `tests/test_pvr_test_card.c` — the word listing and C harness (VIS-02/03).
- [ ] `tests/test_pvr_test_card_contract.py` — the portable behavior suite and named negatives (VIS-03).
- [ ] `tests/test_pvr_test_card_fixture.py` — the portable admission suite and independence guards (VIS-02).
- [ ] `tests/fixtures/sh4/test_card_pattern.json` — frozen before the guest (VIS-03).
- [ ] `tests/fixtures/sh4/pvr_test_card.json` — admission manifest (VIS-02).
- [ ] `tools/encode_pvr_test_card.py`, `tools/test_card_oracle.py` (VIS-02/03).
- [ ] `tools/macos/testcard_selftest.m`, `tools/check_test_card_host.py` (VIS-04).
- [ ] `CMakeLists.txt` `add_test` entries and `tests/required-suites.json`/`test_scene_qualification.py` pins (VER-08, one commit).
- [ ] `docs/verification.md` inventory sentence and stale-native paragraph; `tests/required-controls.json` `tier_contract` line; `LEDGER_PINS` append (VER-08).

## Security Domain

`security_enforcement` is enabled in `.planning/config.json` (`security_asvs_level: 1`, `security_block_on: high`). `[VERIFIED: .planning/config.json workflow.security_enforcement]`

### Applicable ASVS Categories

| ASVS Category | Applies | Standard Control |
|---------------|---------|-----------------|
| V2 Authentication | no | No authentication surface. |
| V3 Session Management | no | No sessions. |
| V4 Access Control | yes | Regular-file, non-symlink, bounded-size admission for the guest/manifest/oracle; SDK prefix containment; owned-process attribution by PID + executable SHA; no capture of other windows. `[VERIFIED: tools/check_host.py:279-369,794-810]` |
| V5 Input Validation | yes | Bounded reads (`NATIVE_JSON_MAX = 1 MiB`), duplicate-key rejection, non-finite rejection, exact size/digest, exact CLI arg grammar, spec validation. `[VERIFIED: tools/check_host.py:71-109; tools/encode_scene_fixture.py:17-53]` |
| V6 Cryptography | yes (identity only) | SHA-256 via CommonCrypto/hashlib; never hand-rolled. No secrets, no encryption. `[VERIFIED: tools/macos/SceneHost.m:332-333]` |

### Known Threat Patterns for this stack

| Pattern | STRIDE | Standard Mitigation |
|---------|--------|---------------------|
| Oversized/malformed guest binary or manifest | Denial of Service / Tampering | Bound the read, require a regular non-symlink file, exact size + SHA-256, extra-byte rejection. `[VERIFIED: tools/macos/SceneHost.m:310-346]` |
| Duplicate JSON keys / non-finite numbers | Tampering | `object_pairs_hook` + `parse_constant` refusal. `[VERIFIED: tests/test_scene_fixture.py:149-166]` |
| Symlink/FIFO substitution | Tampering | `O_NONBLOCK` + `O_NOFOLLOW`, `fstat` + `S_ISREG`, CMake `IS_SYMLINK` refusal, `read_json_object` regular-file check. `[VERIFIED: tools/check_host.py:73-80,794-810; tools/macos/CMakeLists.txt:68]` |
| Digest substitution after admission | Tampering | Re-hash after build and before/after the run; bundle manifest before/after. `[VERIFIED: tools/check_host.py:1393-1399]` |
| Unauthorized screen capture | Information Disclosure | `CGPreflightScreenCaptureAccess`; never request; `unavailable` with a reason; own-window PID/window match only. `[VERIFIED: docs/verification.md:401-414]` |
| Command injection | Tampering | `subprocess` list args, no shell; exact CLI grammar. `[VERIFIED: tools/check_host.py:134-197]` |
| Public-text leakage of private locators | Information Disclosure | Fragment-built forbidden-pattern scan over public roots. `[VERIFIED: tests/test_evidence_contract.py:41-48]` |

## Sources

### Primary (HIGH confidence, read this session)

- `include/dreamblast/dreamblast.h:33-40,90-98,145-146` — frame constants, API revision 8, snapshot struct, copy declaration.
- `src/dreamblast.c:471-500,934` — frame rows, copy contract, `source_revision` increment.
- `src/db_cpu.c:427-453,1106-1136,1160-1174` — scene decode rows, store width/alignment, PC-relative literals.
- `tools/macos/SceneHost.m:16-25,174-177,310-346,394-411,769-807,1037-1050,1077,1366-1379,1450-1683` — descriptor branches, load identity, frame image, update loop, smoke report.
- `tools/macos/CMakeLists.txt:39-129` — target shape and strict descriptor trio.
- `tools/check_host.py:26-61,71-124,279-369,706-791,1366-1421,1494-1500` — identity, validators, launch, report.
- `tools/check_interactive_host.py:24-53,389-470,473-573` — old guest identity, report keys, build/run shape.
- `tests/test_scene_framebuffer.c:28-102,540-873` — word listing, pixel checker, descriptor, controls.
- `tests/test_scene_fixture.py:21-130` — admission and reviewed manifest pin.
- `tests/fixtures/sh4/scene_framebuffer.json:1-160` — manifest shape.
- `tests/required-suites.json:1-5` — 78 = 56 + 22.
- `tests/required-controls.json:626` — `tier_contract` count line.
- `tools/verification.py:60-69,236-300,586-750` — Core inputs, tier policy, `LEDGER_PINS`.
- `tests/test_scene_qualification.py:280-331` — hard-coded inventory sets/counts.
- `docs/verification.md:375,574` — stale-native paragraph and inventory sentence.
- `tests/test_core_bound.py:46-47,88-99` — 3,500 stop / 3,150 warn.
- `tests/test_loader_bound.py:9,25` — 350 loader bound.
- `.planning/STATE.md:481` — sanitizer 169.795 s of 180 s.
- `.planning/research/V09-RESEARCH-SUMMARY.md` — milestone synthesis and corrections.

### Secondary (MEDIUM confidence)

- `.planning/ROADMAP.md:96-107` — Phase 28 goal and success criteria.
- `.planning/REQUIREMENTS.md:12-16,20` — VIS-01..VIS-05 and VER-08.
- `.planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-CONTEXT.md` — locked decisions.
- `.planning/AUTONOMY.md` — background-only, evidence, fan-out policy.

### Tertiary (LOW confidence / design proposals)

- Proposed palette literals, probe coordinates, workpoint and `source_revision` estimates — `[ASSUMED]` until frozen in the spec/manifest.
- Proposed suite names (`pvr_test_card_provenance`, `pvr_test_card_contract`) and file names — recommendations, not locked.

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH — no new dependency; versions probed; all tools pre-existing.
- Architecture: HIGH for seams (every edit site read); MEDIUM for the unbuilt host branch and card workpoint.
- Pitfalls: HIGH for the black-bar/`source_revision` interaction and the evidence/ledger pins; MEDIUM for the sanitizer headroom and capture behavior.

**Research date:** 2026-12-10
**Valid until:** 30 days for the repository facts; re-read the pinned files if the Core or host source changes.
