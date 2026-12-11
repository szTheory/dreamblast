# Phase 28: Visible Result: Native Scene Host and PVR Test Card - Context

**Gathered:** 2026-12-10
**Status:** Ready for planning

<domain>
## Phase Boundary

Show the owner the existing native scene host running at the current artifact, then add an original
hand-written SH-4 word-listing test card that writes a declared 320×240 RGB565 frame into scene VRAM
and sets the four modeled framebuffer registers. Prove the copied frame byte-for-byte against an
independent Python oracle generated from a pattern spec frozen before the guest, display the card
through a new strict-descriptor `dreamblast-testcard-host`, and keep `src/`, `include/` and `loader/`
unchanged. No PVR/TA rendering, textures, scan-out, frame rate, hardware accuracy, audio cue, input,
BIOS, disc or KOS work.

</domain>

<decisions>
## Implementation Decisions

### Evidence structure (VER-08)
- Land the test card as a provenance + contract suite pair: an admission suite (source, encoder, digest, rights, manifest pin) and a behavior suite (frame, registers, descriptor, named negative controls). Inventory moves from 78 = 56 + 22 to 80 = 58 + 22. — **Reversibility:** costly — the suite count is pinned across `tests/required-suites.json`, `tests/required-controls.json`, `tools/verification.py` `LEDGER_PINS`, `docs/verification.md`, `README.md`, the tier contract and `tests/test_scene_qualification.py`; changing it later is a coordinated multi-file edit.

### Owner-visible run
- The owner-observed run shows the existing 484-byte interactive guest's frame in the existing scene host, then the new test card in `dreamblast-testcard-host`. The automated journey and the owner observation are recorded separately; the owner observation is an observation, never a qualification.
- Launch is owner-initiated: the agent builds and prepares the exact command, the owner runs `open` and observes. Build and automated evidence stay background-only. The run is announced and bounded; nothing takes focus without the owner starting it.

### Card appearance
- The pattern is eight horizontal colour bars, 30 rows each, full width, in SMPTE-style order: white, yellow, cyan, green, magenta, red, blue, black. The last pixel `(319,239)` is the nonzero sentinel `0x7E57`, written last, replacing the bottom bar's final pixel.

### Decided autonomously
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

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- `tools/encode_scene_fixture.py` — bounded stdlib word-list encoder with exact `UINT16_C(0xNNNN)` tokens and reviewed case names.
- `tests/test_scene_fixture.py` — admission/provenance pattern, including a pinned reviewed manifest digest.
- `tests/fixtures/sh4/scene_framebuffer.json` — manifest shape: source/encoder hashes, profile, rights, cases, expectation, frames.
- `tools/macos/CMakeLists.txt` — the interactive descriptor trio and post-build re-verification pattern to mirror.
- `tools/check_interactive_host.py` — native driver with report keys, observation keys, pixel samples and negative reasons; imports shared validators from `tools/check_host.py`.
- `tools/verification.py` — `LEDGER_PINS`, stage bounds, `core_source_paths`, `header_api_revision`.
- `tools/check.py` / `scripts/check.sh` — the canonical tiered check.

### Established Patterns
- Each suite joins the inventory in one commit with the coordinated pins and a new `LEDGER_PINS` element.
- Native evidence is background-only; `unavailable` with a reason is distinct from a pass.
- Host source edits change tree/source hashes, so the native record is refreshed at FINAL REF.
- Checks run serially and in the background.

### Integration Points
- Root `CMakeLists.txt`, `tests/required-suites.json`, `tests/required-controls.json`, `tools/verification.py`, `docs/verification.md`, `README.md`, `tests/test_scene_qualification.py`.
- STATE.md current position, REQUIREMENTS.md traceability, ROADMAP phase 28.

</code_context>

<specifics>
## Specific Ideas
- Freeze `tests/fixtures/sh4/test_card_pattern.json` and `tools/test_card_oracle.py` before writing the guest; the guest must not contain the expected digest.
- Mirror the scene fixture's manifest fields exactly so the provenance suite reads the same shape.
- Record the shared `tools/macos` host-source hash change explicitly so the refreshed native record is dated, not presented as the old one.

</specifics>

<deferred>
## Deferred Ideas
- A second `FB_ADDR` control run, a 1-pixel border, and an auto-exit `--run-ms` — omitted unless free.
- Any PVR/TA rendering, scan-out, frame-rate or hardware-accuracy claim — out of scope for v0.9.
- Publishing, pushing, merging or releasing — the local tag is the milestone marker.

</deferred>
