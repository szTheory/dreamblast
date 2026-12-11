# Pitfalls Research

**Domain:** Adding a first visible demo and a PVR/VRAM test card to an existing deterministic emulator (Dreamblast v0.9 "Visible Result — PVR Test Card")
**Researched:** 2026-12-10
**Confidence:** HIGH for repository/process facts; MEDIUM for recommendations and wording.

**Scope:** Only the new capabilities — running the existing native scene host for the owner, adding an original hand-written SH-4 word-listing test-card guest with an independent Python frame oracle, and a new strict-descriptor native host target, with **no Core change**. Settled emulator correctness (CPU, FPU, Holly, loader) is not re-researched. Phase names follow the scope lens: **Phase 28** = host run + test card + oracle + display; **Phase 29** = canonical inventory, claim table, debt, exact-artifact closeout. If the roadmap renumbers, map by activity, not number.

**Evidence tags:** `[S]` source/doc fact observed in this tree or a cited source · `[O]` project observation/measured · `[I]` inference/recommendation · `[U]` unknown · `[D]` owner decision.

---

## Critical Pitfalls

### Pitfall 1: The oracle is a mirror of the guest

**What goes wrong:** The Python frame oracle and the SH-4 word listing are written from the same mental model in the same pass, so they share the same bar order, stride, byte order, or fill bound. A wrong frame then matches a wrong expectation and the check is green. The failure mode is self-consistency, not correctness. `[I]`

**Why it happens:** A test card is visually simple, so it is tempting to derive the oracle from the guest's literal table or from one emulator run. The existing scene fixture already proves the project can accidentally accept an altered expectation only if the expectation is regenerated from the same source; its controls exist precisely to catch that. `[S]` `tests/test_scene_fixture.py:196-322`

**How to avoid:**
- Freeze `tests/fixtures/sh4/test_card_pattern.json` (geometry, palette, bar/tile layout, sentinel coordinates, and a short hand-written `literal_probes` table) **before** writing the guest or the generator. `[I]`
- The generator must not import the guest source, the Core, or any emulator output; add a static scan asserting its imports and file reads. `[I]`
- The guest must not embed the expected frame digest or a copy of the expected byte array. `[I]`
- Assert the hand-written literal probes against the generator, so a generator bug is caught by a second manual source. `[I]`
- Pin spec digest, generator digest, guest source digest, and generated-binary digest independently. `[I]`

**Warning signs:** The oracle imports or regex-parses the guest's word array; the guest contains a 64-hex literal; the spec was authored after the first passing run; the only cross-check is a full-frame hash of emulator output. `[I]`

**Phase to address:** Phase 28, in the oracle/provenance plan — before the guest's first judged run.

---

### Pitfall 2: A truncated fill passes because the tail is black

**What goes wrong:** The fill stops early (loop off-by-one, budget stop, wrong row count) and the untouched VRAM is zero. If the expected bottom region is also black, the short frame matches and passes. `[I]`

**Why it happens:** VRAM is zeroed on create/reset and the natural 8-bar card ends in black, so a truncated frame is indistinguishable from a complete one unless the expectation includes a nonzero final write. `[S]` `src/dreamblast.c` zeroes VRAM; the existing scene guest uses sentinels but not a last-pixel sentinel.

**How to avoid:**
- Put a **nonzero sentinel at the last pixel the guest writes**, e.g. `(319,239) = 0x7E57`, and make it the final store. `[I]`
- Add a fill-bound mutant and a budget-stop control: a frame that ends before the sentinel must fail at the sentinel coordinate. `[I]`
- Compare every byte, not a sampled subset, so a zero tail cannot hide. `[I]`

**Warning signs:** The expected frame's last row is all `0x0000`; the check samples only interior pixels; the guest has no explicit final write; a budget-stop is classified as a pass. `[I]`

**Phase to address:** Phase 28 (fixture + oracle), verified again in Phase 29's canonical suite.

---

### Pitfall 3: Wrong `FB_ADDR` hidden by a shifted oracle

**What goes wrong:** The guest writes a nonzero `FB_ADDR` (or the wrong one), and the oracle reads from the same wrong offset, so the descriptor still looks valid and the bytes match. The real defect — the host/Core copies from a different VRAM region than intended — is invisible. `[I]`

**Why it happens:** `db_copy_framebuffer` honours `FB_ADDR` as a VRAM byte offset, not a physical address; if the oracle is parameterized by the guest's own offset instead of a frozen declared offset, both shift together. `[S]` `src/dreamblast.c` `db_copy_framebuffer`; `[S]` KOS/DreamHAL treat `0xA05F8050` as a VRAM offset. `[S]` `.planning/research/V09-PVR-TESTCARD.md` §2.3.

**How to avoid:**
- Fix the oracle to the declared offset (recommend `0`) and assert the returned descriptor's `vram_offset`. `[I]`
- Add a guest mutant that sets `FB_ADDR = 0x40000` (or `4`) and require a descriptor/byte mismatch. `[I]`
- Add a wrong-address negative control with a distinct reason. `[I]`
- Never pass the emulator-reported offset into the expected-frame generator. `[I]`

**Warning signs:** The generator takes `vram_offset` as an argument from the run; no descriptor assertion; only one page is exercised; the control reports "pixel mismatch" rather than "wrong vram offset". `[I]`

**Phase to address:** Phase 28.

---

### Pitfall 4: Hash-only proof

**What goes wrong:** The check compares only a SHA-256 of the frame. A hash of the wrong region, a self-generated frame, or an accidentally matching capture passes; when it fails, the report cannot say where or why. `[I]`

**Why it happens:** Hashing is cheap and the project already pins digests everywhere, so a hash looks like enough. But a digest is an identity, not a semantic oracle. `[S]` The project already states that hash agreement proves repeatability, not accuracy. `[S]` `.planning/AUTONOMY.md`.

**How to avoid:**
- Compare every byte; report `offset`, `x`, `y`, expected 16-bit and actual 16-bit at the first mismatch. `[I]`
- Record the full-frame SHA-256 only as a secondary identity. `[I]`
- Add a guard test that replaces the byte compare with a hash-only compare and asserts refusal. `[I]`

**Warning signs:** The suite prints only `sha256=...`; no first-mismatch coordinate in failure output; the tooling guard suite has no hash-only refusal control. `[I]`

**Phase to address:** Phase 28 (suite), Phase 29 (guard suite in the canonical check).

---

### Pitfall 5: Capture-unavailable, or a native-only lane, counted as proof

**What goes wrong:** Screen Recording is denied on the shared Mac, so the capture path returns `unavailable`; a new driver prints PASS anyway, or the milestone's only frame proof is the macOS native lane. The visible result then proves nothing about the Core frame. `[I]`

**Why it happens:** A visible demo invites "the window opened" as the acceptance signal. Capture permission is a system privacy grant that the app must not request, and the native lane is slow/macOS-only, so it is easy to let it become the sole evidence. `[S]` `tools/check_host.py:726-791` already refuses this; a new driver that reimplements validation can lose the rule.

**How to avoid:**
- Reuse `tools/check_host.py`'s `_validate_window_capture` and `_window_capture_observation`: `unavailable` is a distinct outcome with a reason and **no** window ID, geometry, samples or digest; it is never `executed_pass`. `[S]` `tools/check_host.py:726-787`
- Keep the portable headless byte-compare suite as the canonical proof; the native lane is additional, one-off, background-only and gated. `[I]`
- Require the canonical inventory to refuse a native-only evidence set. `[I]`

**Warning signs:** A report with `success: true` and no pixels; `unavailable` mapped to PASS; the new suite is optional or absent from `tests/required-suites.json`; the check only runs on macOS. `[I]`

**Phase to address:** Phase 28 (native lane), Phase 29 (canonical inventory).

---

### Pitfall 6: Host hard-pinning breaks, or replacing the default guest stales evidence

**What goes wrong:** The scene host compiles in a 484-byte guest and its SHA-256, and `db_load_guest` compares both; passing the new card via `--fixture` fails the digest and shows an initialization alert. If the team "fixes" this by replacing the default guest, the interactive self-test workpoints/pixels (1597/2698) and the existing native evidence go stale. `[S]` `tools/macos/SceneHost.m:24`, `310-346`; `tools/macos/host_selftest.m` workpoints; `[S]` `.planning/research/V09-PVR-TESTCARD.md` §4.

**Why it happens:** The host's admission is deliberately exact (size + digest + regular file + no extra byte), and that is its main guest-identity control. A new guest looks like a fixture swap but is a host-build change. `[S]`

**How to avoid:**
- Add a **new host target** with its own compile-time descriptor (mirror `Dreamblast_INTERACTIVE_GUEST_FILE/BYTES/SHA256`), keeping the existing 484-byte default untouched. `[I]`
- Keep exact size + SHA-256 + symlink rejection + post-build recheck; never relax to "any size / any hash". `[S]` `tools/macos/CMakeLists.txt:54-129`
- Leave the existing scene guest, its digest and its native evidence unchanged. `[I]`

**Warning signs:** `SceneHost.m` still says `484U`; the plan says "just pass `--fixture`"; a proposal to make the card exactly 484 bytes and reuse the old digest; the interactive self-test workpoints are edited. `[I]`

**Phase to address:** Phase 28, host-admission plan.

---

### Pitfall 7: Native evidence is stale after revision 8 — and after the new host target

**What goes wrong:** The current native evidence is already deliberately stale after API revision 8. Worse, adding a host target edits `tools/macos`, and `check_host.py` binds a tree hash of `tools/macos` as part of the scene qualification identity. Any edit to the host tree after the native run invalidates the run. `[S]` `docs/verification.md:375`; `[S]` `tools/check_host.py:1494-1500`, `1777-1781`.

**Why it happens:** Host source is part of the evidence identity; the milestone adds host source. Running the native lane before the host tree is frozen, or reusing the old scene record, produces a stale or rejected qualification. `[S]`

**How to avoid:**
- Treat the first host run as a tracer and the final run as evidence; freeze `tools/macos` (and `tools/check_host.py`) before the final native lane. `[I]`
- Run `python3 -I tools/check_host.py --stage all --build-dir build` last, background-only, and record fresh run ID, PID, executable digest and capture status. `[S]` `docs/verification.md:359-399`
- Do not edit host source after the evidence run; if a fix is needed, rerun the lane. `[I]`

**Warning signs:** The scene record's `host_source_sha256` differs from the current tree; the record predates the new target; `docs/verification.md` still carries the stale note at closeout; a fix lands after the evidence run. `[I]`

**Phase to address:** Phase 28 (first run), Phase 29 (FINAL REF run after host freeze).

---

## Moderate Pitfalls

### Pitfall 8: Overclaiming PVR or game support

**What goes wrong:** Public text says "PVR emulation", "renders Dreamcast graphics", "hardware-accelerated", "scan-out", "frame rate" or "runs games" after a four-register/VRAM demo. The milestone's claim table omits the "not proved" row. `[I]`

**Why it happens:** A colored test card looks like rendering; the model only latches four FB registers and copies raw VRAM. `[S]` `.planning/research/V09-PVR-TESTCARD.md` §5.

**How to avoid:** Add the one-page claim/over-claim table to `docs/verification.md` with explicit "not proved" rows (PVR/TA rendering, textures, scan-out, hardware timing, BIOS/disc/KOS, games, physical pixels, audibility). Use the wording "four framebuffer registers and raw VRAM stores only". `[I]`

**Warning signs:** Any public sentence that names a renderer or a frame rate; the claim table lists only "proved" rows; the README calls the card a PVR demo. `[I]`

**Phase to address:** Phase 29, before FINAL REF.

---

### Pitfall 9: A screenshot is treated as physical pixels

**What goes wrong:** A PNG is committed as "proof the display works", or the claim says a screenshot proves the screen. The capture is the app's own window, software-rendered, and may contain desktop content. `[I]`

**Why it happens:** A visible milestone invites a screenshot deliverable. `[S]` The existing capture path records only method, geometry, sampled pixels and digest, and discards the bitmap. `[S]` `tools/macos/host_selftest.m` capture path; `docs/verification.md:401-414`.

**How to avoid:** Do not commit a PNG. Treat provider/bitmap pixels as the host proof; label any capture "software-rendered host window"; keep physical display output unqualified. If a screenshot is retained for the owner, review it for personal data first. `[I]`

**Warning signs:** A new `*.png` in the tree; the claim row says "screenshot proves the display"; capture-unavailable is described as a failure of the demo. `[I]`

**Phase to address:** Phase 29 (claim table, artifact set).

---

### Pitfall 10: Foreground focus stealing or an unbounded demo

**What goes wrong:** The agent runs `open` without announcement, the app activates (`[NSApp activate]`), the shared Mac's focus is taken while the owner is typing, or the process is left running / pattern-killed. `[S]` `tools/macos/SceneHost.m:938-960`; `[S]` `.planning/AUTONOMY.md:151-157`.

**Why it happens:** The milestone's purpose is a visible result, and a visible app necessarily takes focus. That is the one genuine exception to background-by-default, but it must be announced and bounded. `[S]` `AGENTS.md:56-60`.

**How to avoid:** Build and preflight in the background; prefer the owner-initiated `open` from their own Terminal; announce "one window, about 60 s"; fall back to direct-executable launch with a captured PID; `pgrep -fl` first and stop only the exact PID; never pattern-kill. `[S]` `.planning/research/V09-HOST-DEMO.md` §"Foreground/bounded procedure".

**Warning signs:** `open` invoked without an announcement; multiple `dreamblast-scene-host` processes; a `kill` by name; no time bound recorded. `[I]`

**Phase to address:** Phase 28.

---

### Pitfall 11: Audio device misuse

**What goes wrong:** The new test-card target reuses the Audio Queue path and plays a tone on the shared Mac, surprising the owner and creating an audibility claim the milestone does not need. `[I]`

**Why it happens:** `SceneHost.m` wires audio into the same scene lifecycle; a new target inherits it unless deliberately excluded. `[S]`

**How to avoid:** Make the card silent and skip audio setup in its target; if audio is included, announce the run and record audibility as a separate owner observation. `[I]`

**Warning signs:** The card target starts an audio queue; the demo description mentions sound; the claim table says "audible". `[I]`

**Phase to address:** Phase 28.

---

### Pitfall 12: Sanitizer tests-stage bound overrun

**What goes wrong:** The new suite pushes the sanitizer `tests-portable` stage past its 180 s bound (v0.8 measured 178.5 s of 180 s), and someone raises the bound after a timeout instead of measuring first. `[S]` `.planning/RETROSPECTIVE.md` v0.8; `[S]` `tools/verification.py:464-489`.

**Why it happens:** The bound is a fixed default and the headroom is already thin; the suite is added late. `[S]`

**How to avoid:** Measure the new suite at the phase gate; keep 180 s only if the measured addition fits; raise the bound only via the explicit `DREAMBLAST_TESTS_TIMEOUT_SECONDS` (whole seconds 180–900) and record it; never widen after a timeout. Keep the new portable suite sub-second (headless fill + 153,600-byte compare). `[I]`

**Warning signs:** A timeout followed by an environment change; no per-suite seconds recorded; the new suite runs a host or a long fill. `[I]`

**Phase to address:** Phase 29.

---

### Pitfall 13: Inventory and count drift across the many pinned files

**What goes wrong:** `tests/required-suites.json` is updated but the `docs/verification.md` inventory sentence, `tests/test_scene_qualification.py`'s hard-coded expected sets and `78/56/22` counts, the `LEDGER_PINS` entry, or the `tier_contract` control lines are not. The check fails at `inventory`, `public_text`, or `ledger pin`. `[S]` `tools/verification.py:236-256`, `586-752`; `tests/test_evidence_contract.py:294-297`; `tests/test_scene_qualification.py:300-335`.

**Why it happens:** The inventory is intentionally replicated in several places (policy, docs sentence, guard suite, ledger pin, tier contract). Each is a pin; each must move together. `[S]`

**How to avoid:** Land `required-suites.json`, the docs sentence, `test_scene_qualification.py` sets+counts, the new ledger pin, and any tier-contract count in **one commit**; derive counts mechanically; append a new `LEDGER_PINS` element with a reason. `[I]` `[S]` `.planning/RETROSPECTIVE.md` v0.5 "raise a control count and append a ledger pin in one commit".

**Warning signs:** Any file still says 78/56/22; `check_inventory` reports `found == []` or two matches; the ledger digest is unchanged after adding control lines; a "prerequisite bookkeeping plan" appears. `[I]`

**Phase to address:** Phase 29, first plan.

---

### Pitfall 14: Tier misplacement (compiled C vs word listing)

**What goes wrong:** The card is written as compiled C, so its suite becomes local-toolchain and hosted CI / the Linux portable run cannot prove the card frame. Or a word-listing suite is put in the local tier and never runs on the portable lane. `[I]`

**Why it happens:** "Compiled is more maintainable" is locally true but changes coverage; the tier split is by retained guest/cross toolchain, not by preference. `[S]` `tools/verification.py:236-256`; `[S]` `.planning/research/V09-RIGHTS-SECURITY.md` §"Fixture admission".

**How to avoid:** Use a hand-written word listing (portable) unless the pattern needs nontrivial math; register it in the portable array and hosted CI. `[I]`

**Warning signs:** The new suite is absent from `tests/required-suites.json["portable"]`; the Linux portable run does not include it; a compiler is required for a flat card. `[I]`

**Phase to address:** Phase 28 (choose form), Phase 29 (tier placement).

---

### Pitfall 15: Editing the existing scene fixture breaks its pinned admission

**What goes wrong:** Adding a case to `tests/test_scene_framebuffer.c` changes its source digest and the reviewed manifest digest, breaking `scene_provenance` and weakening "one fixture, one identity". `[S]` `tests/test_scene_fixture.py:21`, `49-52`; `tools/encode_scene_fixture.py` `KNOWN_CASES`.

**Why it happens:** Reusing the existing encoder is the path of least resistance. `[I]`

**How to avoid:** Add a parallel set (`tests/test_pvr_test_card.c`, `tools/encode_pvr_test_card.py`, `tests/fixtures/sh4/pvr_test_card.json`, `tests/test_pvr_test_card_fixture.py`) with its own reviewed manifest digest; keep the existing scene case bytes unchanged. `[I]`

**Warning signs:** `REVIEWED_MANIFEST_SHA256` changes; the encoder's `KNOWN_CASES` grows; the existing two-page guest bytes change. `[I]`

**Phase to address:** Phase 28.

---

### Pitfall 16: The guest stops instead of returning a budget stop

**What goes wrong:** The host requires every `db_run(1101)` to return `DB_STOP_BUDGET` with `retired == 1101`; a guest that stops or faults shows "Guest stopped" and the demo fails. `[S]` `tools/macos/SceneHost.m:777-800`, `871-879`, `1037-1049`.

**Why it happens:** A word-listing card naturally runs to completion; the scene profile has no declared exit sentinel, and `RTS` is program-only. `[S]` `.planning/research/V09-PVR-TESTCARD.md` §3.4.

**How to avoid:** End with an infinite `BRA .` + `NOP` delay slot; test the first 496 instructions; keep all PVR writes 32-bit aligned. `[I]`

**Warning signs:** The status line shows "Guest stopped"; the first 496 instructions fault; a `MOV.B`/`MOV.W` PVR write. `[I]`

**Phase to address:** Phase 28.

---

## Minor Pitfalls

### Pitfall 17: Encoder bound and refusal gaps

**What goes wrong:** The new encoder reads the whole source before enforcing a bound, accepts malformed tokens, accepts duplicate/missing case names, or silently truncates at 32,768 words. `[S]` The existing encoder and admission suite already test these. `[S]` `tests/test_scene_fixture.py:213-275`.

**How to avoid:** Copy the existing shape: `read(max+1)` before decoding, exact `UINT16_C(0xNNNN)` tokens, 1 MiB source bound, 32,768-word bound, duplicate/missing/oversized refusals, and a CLI that rejects unsupported arguments. `[I]`

**Warning signs:** A `read_text()` before the size check; a new encoder with no negative controls; the admission suite lacks a malformed-token control. `[I]`

**Phase to address:** Phase 28.

---

### Pitfall 18: Byte order or stride mismatch

**What goes wrong:** The card is generated big-endian or with a 320-byte row, so rows shift and the frame fails — or worse, the oracle shares the same mistake (Pitfall 1). `[I]`

**How to avoid:** Freeze `RGB565 little-endian`, stride 640, 153,600 bytes; add `wrong_byte_order` and `wrong_stride` comparator controls with distinct diagnostics. `[I]`

**Warning signs:** First mismatch at `x=0,y=1` with a plausible color; the descriptor says `stride_bytes` 640 but the generator used 320. `[I]`

**Phase to address:** Phase 28.

---

### Pitfall 19: Enable-first exposes a half-configured frame

**What goes wrong:** `FB_CFG_1` (display enable) is written before the fill or before `FB_ADDR`/`FB_SIZE`/`FB_CFG_2`, so the host snapshots a valid-but-wrong or empty frame and shows "No guest frame". `[S]` `db_copy_framebuffer` requires the exact tuple and `FB_CFG_1 & 1`. `[I]`

**How to avoid:** Write `FB_ADDR`, `FB_SIZE`, `FB_CFG_2`, then `FB_CFG_1` last; record the declared workpoint. `[I]`

**Warning signs:** The status line flickers "No guest frame"; the first snapshot precedes the fill. `[I]`

**Phase to address:** Phase 28.

---

### Pitfall 20: "No Core change" asserted but not checked

**What goes wrong:** A convenience edit lands in `src/`, `include/` or `loader/`, changing the Core total, the API revision, or the loader bound, while the milestone still claims no Core change. `[S]` Core 3,047/3,500; loader 333/350; API revision 8. `[S]` `.planning/research/V09-PVR-TESTCARD.md` §4.

**How to avoid:** Keep the `core_bound` suite in the canonical check; record Core/loader totals and API revision side by side at FINAL REF; treat host/tooling/fixture changes as allowed but Core changes as out of scope. `[I]`

**Warning signs:** `src/` diff in the milestone; `DB_API_REVISION` changes; the loader crosses 350 lines. `[I]`

**Phase to address:** Phase 29.

---

### Pitfall 21: Stale public text (README revision, inventory, claim wording)

**What goes wrong:** `README.md` still says "experimental API revision is 6" (header is 8), the inventory sentence is stale, or the new claim table uses forbidden tokens. `[S]` `docs/verification.md:574`; `[S]` `.planning/research/V09-HOST-DEMO.md` §"Milestone deliverables".

**How to avoid:** Fix public-text corrections before FINAL REF; run `tests/test_evidence_contract.py --group public`; avoid requirement IDs (`VIS-01`), "criterion", "addendum", `.planning` paths and home paths in public files. `[S]` `tests/test_evidence_contract.py:41-48`.

**Warning signs:** `evidence_contract` fails `public_text`; the README says revision 6; the new docs quote requirement IDs. `[I]`

**Phase to address:** Phase 29.

---

### Pitfall 22: Host file-open parity (`O_NOFOLLOW`)

**What goes wrong:** The host's guest open lacks `O_NOFOLLOW`, while the Python admission tools use it; a symlink swap is a small residual risk on a single-user Mac. `[S]` `.planning/research/V09-RIGHTS-SECURITY.md` §"Threat model".

**How to avoid:** Add `O_NOFOLLOW` to the host's guest open for parity, and keep the exact size + SHA-256 + regular-file + extra-byte rejection. `[I]`

**Warning signs:** `open(...)` without `O_NOFOLLOW`; no symlink control in the host driver. `[I]`

**Phase to address:** Phase 28 (host target), reviewed in Phase 29.

---

## Technical Debt Patterns

| Shortcut | Immediate Benefit | Long-term Cost | When Acceptable |
|----------|-------------------|----------------|-----------------|
| Reuse the existing 484-byte host default for the card | No host change | Breaks the interactive self-test workpoints and stales existing evidence | Never |
| Relax the host to "any size / any hash" | Card loads easily | Removes the host's main guest-identity control | Never |
| Generate the oracle from the guest table or an emulator run | Fast first pass | Self-consistency; no independent proof | Never |
| Hash-only compare | Cheaper report | No diagnostic; wrong-region frames can pass | Never |
| Extend `tests/test_scene_framebuffer.c` in place | One encoder | Breaks the pinned scene admission and weakens fixture identity | Only with a deliberate new pin in one commit |
| Compiled C "for symmetry" | Maintainable pattern | Moves the card out of portable CI/Linux | Only if the pattern needs nontrivial math |
| Skip the last-pixel sentinel | Simpler spec | Truncated fills pass | Never |
| Leave the native lane optional/absent from canonical | Faster check | Visible result proves only the host path | Never as the sole proof |
| Raise the sanitizer bound after a timeout | Unblocks the run | Hides cost growth; violates the explicit-bound rule | Never; raise explicitly and record before the run |

---

## Integration Gotchas

Adding a new host target and a new portable suite to a 78-suite canonical check touches several independent pins. These are the concrete integration mistakes. `[S]`

| Integration | Common Mistake | Correct Approach |
|-------------|----------------|------------------|
| `tests/required-suites.json` | Add to `required` only, or to both tiers, or duplicate a name | Schema 2: `required` is the full list; `portable` and `local_toolchain` partition it exactly, disjoint, no duplicates (`validate_policy`) `[S]` `tools/verification.py:236-256` |
| CTest registration | Register the suite in the wrong tier block, or forget it | Register under the matching `DREAMBLAST_TIER` condition; `validate_tier_inventory` requires the enabled names to equal the tier exactly `[S]` `tools/verification.py:265-271` |
| Inventory sentence | Update the JSON but not `docs/verification.md` | One exact sentence: `The current required inventory contains N suites: P portable and L local-toolchain.` (`check_inventory`) `[S]` `tests/test_evidence_contract.py:294-297` |
| Guard-suite inventory | Forget `tests/test_scene_qualification.py`'s hard-coded expected sets and `78/56/22` | Update the sets and counts in the same commit `[S]` `tests/test_scene_qualification.py:300-335` |
| Control ledger pin | Add control lines but not a new `LEDGER_PINS` element | Append `(digest, count, reason)` in the same commit; `validate_ledger_pin` enforces the last element `[S]` `tools/verification.py:586-752` |
| Tier evidence | Portable report carrying guest evidence, or full report missing it | `validate_tier_evidence` refuses both; there is no optional bypass `[S]` `tools/verification.py:273-292` |
| Evidence identity | Add test/tool files and reuse an old canonical check | `verification_source_paths` includes `tests`, `tools`, `scripts`; `validate_current_canonical_check` re-hashes current source and artifacts `[S]` `tools/verification.py:31-43`; `tools/check_host.py:410-449` |
| Host evidence identity | Edit `tools/macos` after the native run | `check_host.py` binds `tree_files_manifest(ROOT/"tools/macos")` before/after; any edit stales the record `[S]` `tools/check_host.py:1494-1500`, `1777-1781` |
| Duplicate suites | Register the same name twice in CMake | `validate_inventory` refuses duplicate names; `tier_contract` asserts registration uniqueness `[S]` `tests/test_tier_contract.py:69` |
| Hosted CI | Put a macOS-only or toolchain suite in `portable` | Portable must run on `ubuntu-24.04`; the native lane stays manual/default-false `[S]` `.planning/research/V09-VISIBLE-VERIFICATION.md` §5 |
| Full-tier ordering | Add a portable suite after local suites in the run | `check.py` runs portable first, then local; `validate_suite_order` enforces it `[S]` `tools/check.py:165-178`; `tools/verification.py:362-383` |
| Public-text scan | Put `VIS-01` or a planning path in a public doc | `FORBIDDEN` rejects requirement IDs, `criterion`, `addendum`, `.planning`, home paths `[S]` `tests/test_evidence_contract.py:41-48` |
| New fixture JSON | Add a frame-rate figure or window name | `scan_frame_rate` runs on the five video fixtures; keep the new card fixture free of rates `[S]` `tests/test_evidence_contract.py:29-33` |

---

## Performance Traps

| Trap | Symptoms | Prevention | When It Breaks |
|------|----------|------------|----------------|
| Full-frame fill through the 1101-instruction/60 Hz host tick | Card takes ~2–4 s to appear | Use `MOV.L` stores or a cheaper block card; write enable last | 67,200 `MOV.W` stores ≈ 4.1 s `[S]` |
| Headless fill inside the canonical suite | Suite approaches the 20 s suite timeout | Keep the fill ~150k–300k instructions; compare 153,600 bytes | Well under 1 s; breaks if a host or a full boot is added `[S]` |
| Sanitizer tests-stage growth | `tests-portable` near 180 s | Measure the addition; keep 180 only if it fits; explicit bound | v0.8 was 178.5 s of 180 s `[S]` |
| Native lane in the canonical check | Check becomes slow/macOS-only | Keep the native lane one-off, gated, background | Any Linux/CI run `[I]` |
| Rebuilding the host per run | Repeated multi-second builds | Reuse the installed SDK and a dedicated build dir; do not reuse a Debug/sanitizer cache | Every demo run `[I]` |

---

## Security Mistakes

| Mistake | Risk | Prevention |
|---------|------|------------|
| Relaxing the host's exact image admission | Arbitrary image accepted | Keep size + SHA-256 + regular file + extra-byte rejection + symlink/post-build recheck `[S]` |
| Committing a screenshot | Personal data / desktop content in the repo | Digest + sampled pixels only; review before any commit `[I]` |
| Requesting Screen Recording | Privacy grant the app must not prompt for | Preflight only; denial = `unavailable` `[S]` |
| Accepting a stale/foreign native report | False pass | Validate fresh run ID, PID, executable digest, capture PID `[S]` `tools/check_host.py:726-790` |
| Adding a parser/runtime/network for the card | New attack surface | Hand-written flat path only; no ELF loader, no dependency `[I]` |
| Guest writing outside VRAM | Memory corruption | Existing `resolve_memory` span checks fault before mutation; keep the sanitizer lane `[S]` |

---

## UX / Demo Pitfalls

| Pitfall | User Impact | Better Approach |
|---------|-------------|-----------------|
| Focus stealing | Interrupts the owner on a shared Mac | Announce, bound to ~60 s, prefer owner-initiated `open` |
| "Guest stopped" or blank window | Demo looks broken | Infinite `BRA`+`NOP`; enable-last; test the first 496 instructions |
| Unclear proven/unqualified line | Owner over-reads the demo | One plain sentence plus the claim table |
| Multiple app instances | Confusing windows; wrong PID stopped | `pgrep -fl` first; stop only the exact PID |
| Audio surprise | Unexpected sound on the shared Mac | Silent card; skip audio setup |
| LaunchServices denial | `open` exits non-zero | Direct-executable fallback with captured PID; record visual unavailable |

---

## "Looks Done But Isn't" Checklist

- [ ] **Visible run:** window visible *and* exact raw RGB565 pixels *and* PCM callbacks *and* reset *and* clean close recorded; capture `unavailable` with a reason if denied — verify the scene record, not a screenshot. `[S]`
- [ ] **Frame proof:** every byte compared against an independent oracle, with first-mismatch coordinate — verify a hash-only comparator is refused. `[I]`
- [ ] **Truncation:** nonzero last-pixel sentinel present and written last — verify a fill-bound mutant fails at the sentinel. `[I]`
- [ ] **Address:** descriptor `vram_offset` asserted and a wrong-`FB_ADDR` mutant fails — verify the oracle is not parameterized by the run. `[I]`
- [ ] **Host admission:** new target compiles in its own size+digest; existing 484-byte default still runs — verify the interactive self-test workpoints unchanged. `[S]`
- [ ] **No Core change:** `src/`/`include/`/`loader/` totals and `DB_API_REVISION` unchanged — verify `core_bound` and the recorded totals. `[S]`
- [ ] **Inventory:** JSON, docs sentence, guard-suite sets/counts, ledger pin all agree — verify `check_inventory` and `validate_ledger_pin`. `[S]`
- [ ] **Tier:** new suite is in `portable` and runs on Linux — verify the Linux record includes it. `[S]`
- [ ] **Native evidence:** fresh run after the host freeze — verify `host_source_sha256` matches the current tree. `[S]`
- [ ] **Public text:** no requirement IDs, planning paths, PVR overclaim or frame-rate figure — verify `public_text`. `[S]`
- [ ] **Sanitizer:** new suite measured and the 180 s bound unchanged unless explicitly raised and recorded — verify the phase gate. `[S]`
- [ ] **Rights:** source/encoder/spec/binary rows carry the same `not-authorized-pending-owner-decision` posture — verify the admission suite. `[S]`

---

## Recovery Strategies

| Pitfall | Recovery Cost | Recovery Steps |
|---------|---------------|----------------|
| Fixture mirrors implementation | MEDIUM | Freeze a new spec, add hand probes, regenerate the oracle, rerun the judged guest; do not tune the guest to the oracle |
| Truncated fill passed | LOW | Add the last-pixel sentinel, fill-bound mutant and budget-stop control; rerun |
| Wrong `FB_ADDR` hidden | LOW | Fix the oracle offset, assert the descriptor, add the wrong-address control |
| Hash-only proof | LOW | Add the byte compare and first-mismatch report; add the hash-only refusal guard |
| Capture counted as pass | LOW | Reuse `check_host.py` validation; reclassify as `unavailable`; rerun |
| Host pinning broken | MEDIUM | Add a new target with its own descriptor; restore the 484-byte default; rebuild and rerun the host lane |
| Default guest replaced | HIGH | Restore the old guest and evidence; rebuild; rerun the interactive self-test and native lane |
| Stale native evidence | MEDIUM | Freeze the host tree, rerun `--stage all`, record the new run ID/PID/digest |
| Inventory drift | LOW | Update all pinned files in one commit; append the ledger pin; rerun |
| Sanitizer timeout | MEDIUM | Measure the suite, reduce cost or explicitly raise and record the bound; rerun in the background |
| v0.8 churn (three commits/plan) | MEDIUM | Enforce DOC-01; fix bookkeeping inside the owning step; re-verify once after the last product change |

---

## Process Pitfalls That Recreate v0.8 Churn

The v0.8 retrospective is explicit: 42 phase-ID commits for 14 plans (about three per plan), two re-verify rounds after a shared-file fix, and a duplicated digest that drifted. `[S]` `.planning/RETROSPECTIVE.md` v0.8; `[S]` `.planning/research/V09-SCOPE-DELIVERY.md` §"Process brakes".

| Process pitfall | What it looks like | Prevention in the roadmap/requirements |
|-----------------|--------------------|----------------------------------------|
| Three commits per plan | implementation, then state, then ledger/verification | **DOC-01:** at most two commits per plan (one implementation/test, one docs/SUMMARY); docs-only plan lands one |
| Prerequisite bookkeeping plan | a plan whose only job is an inventory, ledger, validation, security or STATE update | Fix the bookkeeping inside the step that causes it; no separate plan |
| Stale verification after shared-file fixes | a fix to a shared tree invalidates earlier phase verification | Freeze → independent review → fix (reopen the freeze once) → FINAL REF; re-verify once after the last product change; scoped re-review of fix commits only |
| Duplicated digests | the same count/digest quoted in two records, drifting after the next fix | Quote once and reference; one machine check across public counts |
| Premature requirement checkboxes | a requirement marked complete several plans before its evidence | Mark complete only when the last evidence plan lands |
| Scattered deferrals | review-fix deferrals missed by the state file | One deferral register, triaged at closeout |
| Validation/security at milestone audit | Phase 17/20 records written retroactively | Run validate and secure at phase close |
| Review-before-fix counted as review | a review that precedes the fix commits | Record the limit; run a scoped re-review of the fixes |
| Long native/Linux runs on a loaded host | repeated timeouts and re-runs | Background-only, serial, bounded; record `DREAMBLAST_DELIVERY_WAIT_SECONDS`; never widen a bound after a timeout |

---

## What Would Look Successful While Proving Little

This milestone is unusually exposed to a "demo that looks done" because the deliverable is visual. The acceptance criteria must block each of these. `[I]`

| Apparent success | Why it proves little | Acceptance criterion that blocks it |
|------------------|----------------------|-------------------------------------|
| "The window opened" | A window can open with no guest frame or a stale frame | VIS-01 requires `window_visible` **and** exact raw RGB565 pixels **and** PCM callback consumption **and** reset **and** clean close, background-only, capture `unavailable` recorded with a reason |
| "A screenshot shows colors" | The screenshot is the host's own software-rendered window | Portable full-frame byte compare against the independent oracle; screenshot optional, labelled, never a pass |
| "The hashes match" | A hash is an identity, not a semantic proof | Byte compare with first-mismatch coordinate; hash secondary; hash-only comparator refused |
| "The host drew something" | The native lane can draw while the Core frame is wrong | Headless portable suite proves the Core bytes; native lane is additional |
| "The card is mostly right" | A truncated or shifted frame can still look plausible | Nonzero last-pixel sentinel + full-frame compare + fill-bound and wrong-stride mutants |
| "Capture was unavailable but it passed" | No pixels were observed | `unavailable` is a distinct outcome with a reason and no pixels/hash; never `executed_pass` |
| "No Core change" (asserted) | A convenience edit may have landed | `core_bound` suite + recorded Core/loader totals + `DB_API_REVISION` 8 |
| "The existing guest still works" (assumed) | Replacing the default guest breaks its oracles | Existing scene guest digest/evidence unchanged; the 484-byte default still runs |
| "Release passed" | The sanitizer/Linux lanes were not run or failed | Exact-artifact qualification records per-configuration evidence, the Linux record, and the settled bound |

---

## Already Mitigated vs Genuinely New

**Already mitigated by existing code or process (reuse, do not re-invent):** `[S]`
- Capture-unavailable-as-pass: `check_host.py` `_validate_window_capture` / `_window_capture_observation` already enforce the distinct outcome and the no-pixels rule. `[S]` `tools/check_host.py:726-787`
- Skipped/missing evidence: `validate_junit`, `validate_tier_evidence`, `validate_ctest_custom`. `[S]` `tools/verification.py`
- Inventory and ledger pins: `validate_policy`, `validate_tier_inventory`, `validate_ledger_pin`, `check_inventory`. `[S]`
- Stale evidence refusal: `validate_current_canonical_check` re-hashes current source and artifacts; the scene record binds source and host-tree hashes. `[S]` `tools/check_host.py:410-459`
- Host exact-image admission: size + SHA-256 + regular file + extra-byte rejection; CMake symlink rejection and post-build recheck. `[S]` `tools/macos/SceneHost.m:310-346`; `tools/macos/CMakeLists.txt:54-129`
- Foreground/background policy and bounded launch: `AGENTS.md:56-60`, `.planning/AUTONOMY.md:151-157`.
- Audio path is caller-owned, bounded and nonblocking. `[S]`
- Public-text scan for requirement IDs, planning paths and frame-rate figures. `[S]` `tests/test_evidence_contract.py:41-48`
- Core-size/API guard: `core_bound` suite and recorded totals. `[S]`

**Genuinely new (needs a deliberate design or control):** `[I]`
- The test-card oracle and its independence controls (frozen spec, hand probes, import/read scan).
- The last-pixel nonzero sentinel for a full-frame fill.
- A new host target with its own compile-time size/digest descriptor, and the decision to keep the 484-byte default.
- The `FB_ADDR` shifted-oracle trap and its descriptor assertion.
- Inventory growth and sanitizer-bound headroom measurement.
- The visible demo runbook and the owner-observation record.
- The four-register claim-table wording and the PVR over-claim scan (the existing scanner does not catch "PVR emulation").
- The v0.9 process brakes (DOC-01, no prerequisite bookkeeping plans, one re-verify after the last fix).

---

## Pitfall-to-Phase Mapping

| Pitfall | Prevention Phase | Verification |
|---------|------------------|--------------|
| Oracle mirrors implementation | Phase 28 (oracle/provenance plan) | spec frozen before guest; static scan; hand probes; digest pins |
| Truncated fill passes | Phase 28 | last-pixel sentinel + fill-bound mutant fails at the sentinel |
| Wrong `FB_ADDR` hidden | Phase 28 | descriptor `vram_offset` asserted; wrong-address mutant fails |
| Hash-only proof | Phase 28 (suite), Phase 29 (guard) | first-mismatch coordinate; hash-only comparator refused |
| Capture/native-only counted as proof | Phase 28 (lane), Phase 29 (inventory) | `unavailable` distinct; canonical inventory refuses native-only |
| Host hard-pinning / default guest replaced | Phase 28 (host target) | new descriptor target; existing 484-byte guest unchanged |
| Stale native evidence | Phase 28 (first run), Phase 29 (FINAL REF) | `host_source_sha256` matches the frozen tree; fresh run ID/PID/digest |
| PVR/game overclaim | Phase 29 | claim table with "not proved" rows; public-text review |
| Screenshot as physical pixels | Phase 29 | no committed PNG; capture labelled software-rendered |
| Focus stealing / unbounded demo | Phase 28 | announced, bounded, owner-initiated; exact PID stop |
| Audio misuse | Phase 28 | silent target; no audio queue |
| Sanitizer bound overrun | Phase 29 | measured addition; explicit recorded bound |
| Inventory/count drift | Phase 29 | all pinned files agree; ledger pin appended |
| Tier misplacement | Phase 28/29 | portable array + Linux record include the suite |
| Existing scene fixture broken | Phase 28 | `scene_provenance` still passes; old case bytes unchanged |
| Guest stops instead of budget | Phase 28 | status shows budget stop; first 496 tested |
| Encoder bound/refusal gaps | Phase 28 | copy the existing admission controls |
| Byte order/stride | Phase 28 | wrong-byte-order and wrong-stride controls |
| Enable-first | Phase 28 | enable written last; declared workpoint |
| "No Core change" unchecked | Phase 29 | `core_bound`; totals and API revision recorded |
| Stale public text | Phase 29 | `public_text` passes; README revision fixed |
| `O_NOFOLLOW` parity | Phase 28/29 | host open includes it; symlink control |
| v0.8 process churn | Phase 28/29 planning | DOC-01; one re-verify after the last fix; one deferral register |

---

## Sources

- `AGENTS.md`; `.planning/AUTONOMY.md`; `.planning/PROJECT.md`; `.planning/LESSONS.md`; `.planning/RETROSPECTIVE.md` (v0.5–v0.8).
- `.planning/research/V09-PVR-TESTCARD.md`; `V09-HOST-DEMO.md`; `V09-VISIBLE-VERIFICATION.md`; `V09-RIGHTS-SECURITY.md`; `V09-SCOPE-DELIVERY.md`.
- `docs/verification.md` (native-host stale note at 375; inventory sentence at 574; capture rules at 401-414).
- `tools/check.py`; `tools/verification.py`; `tools/check_host.py`; `tools/macos/SceneHost.m`; `tools/macos/CMakeLists.txt`; `CMakeLists.txt`.
- `tests/test_scene_fixture.py`; `tests/test_scene_qualification.py`; `tests/test_evidence_contract.py`; `tests/test_tier_contract.py`; `tests/required-suites.json`; `tests/required-controls.json`.
- External: Renesas SH-4 Software Manual (instruction behavior); KallistiOS `pvr_regs.h` / `video.c` at `38aeee7` (register offsets and selected mode values); Sega DreamHAL (VRAM offset fact); Apple `CGPreflightScreenCaptureAccess` and ScreenCaptureKit documentation. No external source was fetched or copied for this note; repository facts were read directly.

---

*Pitfalls research for: adding a visible demo and PVR/VRAM test card to an existing deterministic emulator*
*Researched: 2026-12-10*
