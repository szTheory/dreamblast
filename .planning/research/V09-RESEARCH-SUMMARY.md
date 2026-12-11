# v0.9 Research Summary — Visible Result (PVR Test Card)

**Project:** Dreamblast
**Milestone:** v0.9 Visible Result — PVR Test Card (Phases 28–29)
**Researched:** 2026-12-10
**Synthesizes:** `V09-STACK.md`, `V09-FEATURES.md`, `V09-ARCHITECTURE.md`, `V09-PITFALLS.md` (standard researchers) plus `V09-PVR-TESTCARD.md`, `V09-HOST-DEMO.md`, `V09-VISIBLE-VERIFICATION.md`, `V09-RIGHTS-SECURITY.md`, `V09-SCOPE-DELIVERY.md` (five-lens game plan) and `.planning/PROJECT.md`.
**Overall confidence:** HIGH for repository facts, phase shape and acceptance design; MEDIUM for the unbuilt pattern/host details.

Tag legend: `[S]` source fact · `[O]` repository observation · `[I]` inference/recommendation · `[U]` unknown · `[D]` owner decision.

---

## Executive Summary

v0.9 is a proof milestone, not a rendering milestone. The cheapest genuinely new visible result is an original direct-load SH-4 guest that writes a declared 320×240 RGB565 pattern into scene VRAM and sets the four modeled framebuffer registers; the existing Core copies exactly 153,600 bytes and the existing AppKit host draws them. `[O]` The scene profile, `db_copy_framebuffer`, the four registers and the production draw path already exist, so no Core, loader or public-API change is needed. `[O]`

The research converges on one honest contract: **the window is corroboration, not proof.** The proof is a portable, headless, byte-for-byte comparison of the copied frame against an independent Python oracle generated from a frozen pattern spec authored before the guest. `[I]` A window with a plausible pattern is a demo; a full-frame compare with named negative controls and a nonzero last-pixel sentinel is evidence. The visible run and the automated run are siblings, not a chain.

The risks are identity and process, not emulation: an oracle that mirrors the guest (self-consistency), a truncated fill that matches a black tail, a host edit that silently invalidates the native evidence record, and inventory/ledger drift across many pinned files. `[I]` Mitigations are cheap and specified: freeze the spec first, sentinel the last pixel, keep the new fixture parallel to the scene fixture, refresh native evidence once at FINAL REF after freezing `tools/macos`, and land every inventory pin in one commit.

---

## Key Findings

### Stack — no new technology, one new build target

The word-listing path needs **no SH-4 cross toolchain**: the existing scene and interactive guests are hand-written word arrays encoded by stdlib Python. `[O]` A test card can use a new C word listing, a new `tools/encode_pvr_test_card.py` (1 MiB source bound, 32,768-word bound, exact `UINT16_C(0xNNNN)` tokens), and a new manifest. `[O]` The oracle needs only `json`, `struct`/`to_bytes`, `hashlib` and `argparse`; no pytest/numpy/Pillow, no package manager, no network. `[O]`

A compiled-C guest would move the suite to the local-toolchain tier (GCC 16.2.0 / Binutils 2.47) and out of hosted CI for no milestone gain. `[O]` The host needs no new Apple framework, flag or signing step: AppKit, CoreGraphics and AudioToolbox are already linked; ScreenCaptureKit is self-test-only. `[O]` New host target is built by a third strict descriptor trio (`*_TESTCARD_GUEST_FILE/BYTES/SHA256`, 0-or-3 supplied) that mirrors the interactive block. `[O]`

### Features — the card is cheap; the evidence set is the feature

Table stakes: owner-visible window at the current artifact; exact guest identity (size + SHA-256, regular file, no symlink, extra-byte rejection); deterministic known-answer pattern; spec frozen before the guest; independent oracle; full-frame byte compare plus descriptor assertion; last-pixel sentinel; named negative controls; recorded evidence; explicit non-claims; repeatable runbook; no Core change. `[I]` Differentiators that are cheap but cuttable: 1-pixel true-edge border, literal probe table, independence scan, first-mismatch diagnostics, `vram_offset` assertion, enable-last register order, a second `FB_ADDR` control run. `[I]`

Anti-features: PVR/TA rendering, scan-out/VBlank/frame rate, hardware accuracy, input-driven card, audio cue, screenshot-as-oracle, committed expected frame, demo wrapper, compiled-C twin, cycling/animated patterns, 640×480, on-screen PASS/FAIL text, save states/disc/BIOS/VMU, relaxed host admission, hash-only comparison. `[I]`

### Architecture — parallel fixture, new target, portable proof, native corroboration

Five decisions carry the milestone: `[I]`

- **A. New target, shared source.** `dreamblast-testcard-host` compiled from the same `SceneHost.m` through a new `DB_TESTCARD_HOST` compile-time branch. The legacy 484-byte `#else` path and the interactive branch stay textually unchanged.
- **B. New fixture set.** `tests/test_pvr_test_card.c`, `tools/encode_pvr_test_card.py`, `tests/fixtures/sh4/pvr_test_card.json`, `tests/fixtures/sh4/test_card_pattern.json`, `tools/test_card_oracle.py`. Never edit the scene source/encoder/manifest; `tests/test_scene_fixture.py:21` pins the whole reviewed manifest digest.
- **C. Proof split.** Portable headless C harness + Python oracle is canonical; the macOS native lane is separate, background-only and outside the suite inventory.
- **D. Build order.** Freeze spec/oracle → guest/encoder/manifest → portable contract → host target → native lane → inventory/claim/closeout. The oracle must predate the guest; the host descriptor needs the final byte count and digest.
- **E. Evidence identity.** Guest bytes, digest and semantic observations stay byte-identical; the shared host-source edit changes source/executable hashes, so the native record is refreshed at FINAL REF.

Major components: the Core (unchanged), `SceneHost.m` (shared, one new descriptor branch), the new host target, the new fixture/oracle pair, two new portable suites, the optional native selftest/driver, and the evidence/inventory pins.

### Pitfalls — six that decide whether the result is real

1. **Oracle mirrors the guest** — freeze the spec first, scan the generator's imports/reads, forbid the expected digest in guest source, assert hand-written literal probes. `[I]`
2. **Truncated fill passes on a black tail** — nonzero sentinel at `(319,239)=0x7E57`, written last, plus a fill-bound mutant. `[I]`
3. **Wrong `FB_ADDR` hidden by a shifted oracle** — fix the oracle to the declared offset (0), assert the descriptor's `vram_offset`, add a wrong-address mutant. `[I]`
4. **Hash-only proof** — compare every byte, report `offset/x/y/expected/actual`, keep SHA-256 secondary, add a hash-only-refusal guard. `[I]`
5. **Capture-unavailable or native-only counted as proof** — `unavailable` is a distinct outcome with a reason and no pixels; canonical inventory refuses a native-only evidence set. `[S]` `check_host.py:726-791` already enforces this.
6. **Stale native evidence / host hard-pinning** — `check_host.py` binds a `tools/macos` tree manifest; freeze the host tree before the final run and never present the old record as current. `[S]` `check_host.py:1494-1500,1777-1781`.

Also material: enable-last register order, infinite `BRA`+`NOP` (the host requires exactly 1101 retired per tick), 32-bit-aligned PVR writes only, and the v0.8 process brakes (≤2 commits/plan, no prerequisite bookkeeping plan, one re-verify after the last product change). `[S]`

---

## Deltas and Conflicts Across the Nine Inputs

Where the four standard researchers agree with, correct, or contradict the five-lens game plan.

| Topic | Five-lens position | Four-researcher position | Resolution |
|---|---|---|---|
| **Guest size** | `V09-VISIBLE-VERIFICATION` recommends "exactly 484 bytes (242 words)" to reuse the host length | `PVR-TESTCARD`/`FEATURES` estimate **~100–140 words (<300 bytes)**; `STACK`/`ARCHITECTURE`/`PITFALLS` say length alone is not admission and warn against forcing 484 | **Corrected.** 484 is a false anchor inherited from the interactive guest. Size is not a design constraint; the new descriptor trio carries the exact even byte count. Do not pad to 484. |
| **Host target** | `V09-HOST-DEMO` says mirror the interactive descriptor onto the **existing scene target**, keeping current values as default | `ARCHITECTURE` explicitly rejects that (touches a qualified configure contract) and recommends a **new `dreamblast-testcard-host`**; `STACK`, `FEATURES`, `PITFALLS`, `RIGHTS-SECURITY` agree | **Corrected.** New optional target + own descriptor trio. Headless-only is insufficient; a separate host source is fallback only if byte-identical source hashes are a hard requirement. |
| **Inventory count** | `SCOPE-DELIVERY` says only "78 = 56 + 22, six coordinated edits" | `ARCHITECTURE` commits to **80 = 58 + 22** (provenance + contract pair); `STACK`/`VISIBLE-VERIFICATION` say 79 or 80, leaning pair; `PITFALLS` adds `tests/test_scene_qualification.py` hard-coded sets/counts to the edit set | **Expanded.** Adopt 80 = 58 + 22. The edit set is at least seven files, not six: `required-suites.json`, `required-controls.json`, `LEDGER_PINS`, `docs/verification.md`, `README.md`, tier-contract counts, and `test_scene_qualification.py`. |
| **Evidence identity** | `SCOPE-DELIVERY` VIS-04 and `FEATURES` E2 say the existing guest "digest and evidence are unchanged" | `ARCHITECTURE` decision E and `PITFALLS` 7: guest bytes/digest and semantic observations stay identical, but editing `tools/macos` changes the host source/executable hashes and the bound tree manifest, so the **record must be refreshed** | **Corrected acceptance criterion.** Restate VIS-04 as "guest source, digest and semantic observations unchanged; the native evidence record is refreshed at FINAL REF." Do not claim the old record is current. |
| **Pattern complexity** | `V09-VISIBLE-VERIFICATION` proposes a composite: 1-px border, 8 vertical bars, 16×16 checkerboard bottom half, 4 corner sentinels, center sentinel, last-pixel sentinel | `PVR-TESTCARD`/`FEATURES`/`PROJECT.md`: **8 horizontal bars, 30 rows each, full width, plus last-pixel sentinel**; border/checkerboard are first cuts | **Simplified.** Horizontal bars are contiguous and need no row-stride loop; the composite adds oracle surface and fill cost for no new claim. Freeze 8 bars + `(319,239)=0x7E57`; keep probes/independence scan, cut border and second run first. |
| **Guest naming** | `SCOPE-DELIVERY` calls the 484-byte image the "scene guest" | `PVR-TESTCARD` corrects: 484 bytes is the **interactive** guest; the two-page scene guest is **172 bytes** | **Corrected.** Keep the distinction in plans, docs and claims; both are 484/172-byte *fixtures*, neither is the new card. |
| **Native driver** | `HOST-DEMO` prefers reusing `check_host.py` and building no second harness | `ARCHITECTURE` proposes a new `check_test_card_host.py` + `testcard_selftest.m` to avoid perturbing `EXPECTED_GUEST_SIZE/SHA256`; `STACK`/`PITFALLS` warn against duplicating validation | **Unresolved, low risk.** Extend the existing driver, or add a new driver that imports the proven capture/report validators. Never reimplement `unavailable`/PID/digest rules. |
| **Audio** | `FEATURES`/`STACK`/`PITFALLS`: silent card, skip audio setup | `ARCHITECTURE` I-12: the shared host smoke asserts `callback_entries != 0`, so a silent target still starts an Audio Queue unless a no-audio smoke branch is added | **Open implementation choice.** Either keep the queue silent (parity, no announcement) or add a `DB_TESTCARD_HOST` smoke path that does not require audio. Do not let "silent" break the smoke. |
| **Owner launch** | `SCOPE-DELIVERY`: background launch, "do not force focus" | `HOST-DEMO`/`PITFALLS`: a visible demo is the genuine bounded, announced foreground exception; prefer owner-initiated `open` | **Corrected procedure.** Build and automated evidence stay background-only; the owner-visible launch is one announced, 60–120 s bounded event with exact-PID stop. |
| **No Core change** | All five lenses agree | All four standard researchers agree: host/fixture/tooling only; `src/`, `include/`, `loader/` untouched; API revision 8 | **Agree.** Keep `core_bound` and record Core 3,047/3,500 and loader 333/350 at FINAL REF. |

---

## Implications for Roadmap

### Two-phase shape (Phases 28–29, 4–6 plans)

**Phase 28 — Visible Result: Native Scene Host and PVR Test Card**

- **Rationale:** the host run and the new card are one coherent visible journey, and both are prerequisites for the closeout evidence. `[I]`
- **Delivers:** (1) owner-observed existing scene host at the current artifact with fresh native observations; (2) original word-listing card + frozen spec + independent oracle; (3) portable full-frame contract with named negative controls; (4) new strict-descriptor host target displaying the card; (5) draft claim table and runbook. `[I]`
- **Suggested plans:** host run tracer; fixture + admission + oracle; headless contract + host target + native lane. `[S]` `SCOPE-DELIVERY` effort shape.
- **Avoids:** pitfalls 1–7, 10–11, 15–19, 22.

**Phase 29 — Claim Table, Debt and Exact-Artifact Closeout**

- **Rationale:** closeout is a distinct evidence gate; folding it into Phase 28 either buries it or makes the owner wait for expensive qualification before seeing the result. `[I]`
- **Delivers:** inventory + ledger pins in one commit; measured sanitizer addition; one-page claim/over-claim table; debt triage; public-text corrections; exact-artifact qualification at FINAL REF; review/verify/archive/local tag `v0.9`. `[I]`
- **Suggested plans:** canonical inventory + claim table; debt + exact-artifact; review/verification/archive. `[S]`

### Build order (must not be reordered)

1. Freeze `test_card_pattern.json` + `tools/test_card_oracle.py` + literal probes.
2. Write the guest + encoder; derive the workpoint and `source_revision`; encode the binary.
3. Write the manifest + provenance suite; pin the reviewed manifest digest.
4. Write the portable contract suite + `db-pvr-testcard` target; register both suites; run the portable check.
5. Add the `DB_TESTCARD_HOST` branch + CMake block; build the target; background smoke.
6. Add the native selftest/driver; run background-only; record provider pixels/digest.
7. Phase 29: pins, claim table, debt, FINAL REF qualification, review/verify/tag.

### Must be serialized (shared files / coupled digests)

- `tools/macos/SceneHost.m` and `tools/macos/CMakeLists.txt`.
- Root `CMakeLists.txt`, `tests/required-suites.json`, `tests/required-controls.json`, `tools/verification.py` (`LEDGER_PINS`), `docs/verification.md`, `tests/test_scene_qualification.py`.
- `tests/fixtures/sh4/pvr_test_card.json` with the guest/encoder (digest coupling).
- The final native run after the host tree is frozen; no host edit after it.
- Inventory/ledger pins land in the same commit as the suite registration.

### Safe to parallelize

- Spec/oracle authoring with host CMake scaffolding (descriptor values are driver-supplied).
- Claim-table drafting with debt triage (final wording waits for native evidence).
- Runbook drafting with the portable contract (commands stable once the target name is fixed).
- Independent read-only review of spec/oracle against the guest source.

### Research flags

- **Phase 28:** no new external research needed. All patterns are documented in-tree; the only unknowns are runtime probes (whether a full-frame provider read is needed, whether `open` delivers a visible window, whether the shared audio smoke path must change). Treat these as timeboxed spikes inside the phase, not a research-phase.
- **Phase 29:** standard project process (pins, ledger, claim table, qualification). Skip research-phase.

---

## Open Decisions for Discuss-Phase (deduplicated)

**Settled by evidence — confirm only:** `[I]`

1. **New fixture, not the existing tile.** `PROJECT.md` already commits to an original test-card guest; the 484-byte tile is not a card. Confirm and close the "biggest scope lever."
2. **Word listing, not compiled C.** Portable tier, hosted CI, reviewable line by line. Confirm.
3. **New target, not a descriptor on the scene target.** Confirm the new target + descriptor trio.
4. **Static, silent, no input.** Input already lives in the interactive lane; motion would overclaim pacing.

**Genuinely open — decide in discuss:** `[D]`

5. **Suite count:** one combined suite (79 = 57 + 22) or provenance + contract pair (80 = 58 + 22)? Recommendation: pair, following the scene pattern.
6. **Exact pattern spec:** confirm 8 horizontal bars, row split, palette, sentinel `(319,239)=0x7E57`, and `MOV.L` vs `MOV.W` fill (≈2.0 s vs ≈4.1 s). Recommendation: `MOV.L` if the encoder expresses it cleanly.
7. **Full-frame host read:** bounded CoreGraphics provider read vs probe pixels + provider digest. Host-only; the portable compare is the proof either way.
8. **Native driver shape:** extend `check_host.py` vs new `check_test_card_host.py` reusing its validators.
9. **Audio smoke:** keep the Audio Queue silent for parity, or add a no-audio `DB_TESTCARD_HOST` smoke path.
10. **Owner launch mode:** owner-initiated `open` (preferred) vs agent-launched bounded foreground exception; confirm the announcement and time bound.
11. **Native evidence refresh scope:** `--stage all` once at FINAL REF vs lighter `--stage package`; confirm the record is refreshed after the host freeze.
12. **Screen capture / screenshot policy:** no committed PNG; `unavailable` with a reason is never a pass; no Screen Recording request on the owner's behalf.
13. **Rights posture:** keep `not-authorized-pending-owner-decision` for the new fixture; do not infer redistribution from Apache-2.0.
14. **Claim-table rows and placement:** one page in `docs/verification.md`, with a "not proved" column and the exact wording traps.
15. **Linux record:** record a fresh portable run that includes the new suite; state that it does not cover the AppKit path.
16. **Optional extras:** second `FB_ADDR=0x25800` control run, 1-px border, `--run-ms` auto-exit. Recommendation: defer/omit unless free.
17. **Closeout form:** local tag `v0.9` only; no push, PR or release; branch rename/prune is separate owner hygiene.

---

## What Not to Claim

- PVR/TA rendering, polygons, tiles, textures, translucency, depth or fog. `[I]`
- Scan-out, VBlank, frame rate, "60 fps" or real-time. `[I]`
- Hardware or cycle accuracy, or "matches real hardware." `[I]`
- BIOS, boot, retail software, games or a KOS runtime. `[I]`
- Any pixel format, resolution or register beyond the one 320×240 RGB565 tuple. `[I]`
- `FB_ADDR` as a physical address (it is a VRAM byte offset in this model). `[S]`
- That the host renders the pixels (the guest writes them; the host copies and presents). `[I]`
- Physical/Retina display output, or a screenshot as display proof. `[I]`
- Audibility or device output. `[I]`
- Redistribution permission for the fixture or its generated binary. `[S]`
- That the existing native evidence record is current or unchanged after the host-source edit. `[S]`
- That the four-register recipe is a manufacturer PVR specification; it is a project declaration resting on KOS/community software evidence. `[S]`

---

## Confidence Assessment

| Area | Confidence | Notes |
|------|------------|-------|
| Stack | HIGH | Read from `CMakeLists.txt`, `tools/macos/*`, `SceneHost.m`, existing fixtures; no new dependency; host versions measured |
| Features | HIGH | Derived from the milestone goal and the existing evidence contract; acceptance criteria each name a producer and failure mode |
| Architecture | HIGH for seams; MEDIUM for wiring | Exact file/line seams read directly; the new target/descriptor shapes are recommendations, not yet built |
| Pitfalls | HIGH for repository/process facts; MEDIUM for wording | Existing guards prove most mitigations; claim-table and pattern wording need discuss-phase freeze |
| Cross-lens agreement | HIGH | Four standard researchers independently converge on new fixture, new target, portable proof, byte-identical guest, refreshed evidence |

**Gaps to resolve during execution:** the exact fill duration on this host (derived, not measured); whether `open` reliably delivers a visible window on macOS 26.6.2; whether Screen Recording is already authorized; whether a full-frame provider read is needed; the audio-smoke interaction; the final word count and digest of the card.

---

## Sources

**Repository (read directly by the researchers):** `AGENTS.md`, `.planning/AUTONOMY.md`, `.planning/PROJECT.md`, `.planning/RETROSPECTIVE.md`, `README.md`, `docs/verification.md`, `docs/compiled-guest.md`, `include/dreamblast/dreamblast.h`, `src/dreamblast.c`, `src/db_cpu.c`, `src/db_internal.h`, `loader/dreamblast_elf.c`, `tools/check.py`, `tools/verification.py`, `tools/check_host.py`, `tools/macos/CMakeLists.txt`, `tools/macos/SceneHost.m`, `tools/macos/host_selftest.m`, `tools/encode_scene_fixture.py`, `tests/test_scene_fixture.py`, `tests/test_scene_qualification.py`, `tests/test_evidence_contract.py`, `tests/test_tier_contract.py`, `tests/required-suites.json`, `tests/required-controls.json`, `tests/fixtures/sh4/*.json`, `.github/workflows/check.yml`.

**Host measurements (2026-12-10):** macOS 26.6.2 arm64; Apple Clang 21.0.0; SDK 26.5; CMake 4.4.3; Python 3.15.2.

**External (cited, not copied):** Renesas SH-4 Software Manual and SH7750 Hardware Manual (HIGH); KallistiOS `pvr_regs.h`/`video.c` at `38aeee7` and Sega DreamHAL (MEDIUM software evidence); Apple ScreenCaptureKit/CGPreflightScreenCaptureAccess docs; Mooneye/c-sp/240p/av-test-roms/fpgadc-dreamcast-tests as cross-project pattern evidence (MEDIUM, secondary surveys). No manufacturer PVR register manual was found.

---

*Synthesis of nine v0.9 inputs. Read-only upstream of GSD; no source, test or other planning file was changed. Do not overwrite `.planning/research/SUMMARY.md`.*
