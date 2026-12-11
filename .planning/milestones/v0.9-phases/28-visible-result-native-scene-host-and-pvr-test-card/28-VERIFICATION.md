---
phase: 28-visible-result-native-scene-host-and-pvr-test-card
verified: 2026-12-10T20:09:42Z
status: passed
score: 15/15 must-haves verified
covered_files: [".planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-01-PLAN.md", ".planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-01-SUMMARY.md", ".planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-02-PLAN.md", ".planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-02-SUMMARY.md", ".planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-03-PLAN.md", ".planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-03-SUMMARY.md", ".planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-04-PLAN.md", ".planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-04-SUMMARY.md", ".planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-05-PLAN.md", ".planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-05-SUMMARY.md", "CMakeLists.txt", "docs/verification.md", "tests/fixtures/sh4/pvr_test_card.json", "tests/fixtures/sh4/test_card_pattern.json", "tests/required-controls.json", "tests/required-suites.json", "tests/test_pvr_test_card.c", "tests/test_pvr_test_card_contract.py", "tests/test_pvr_test_card_fixture.py", "tests/test_scene_qualification.py", "tools/check_test_card_host.py", "tools/encode_pvr_test_card.py", "tools/macos/CMakeLists.txt", "tools/macos/SceneHost.h", "tools/macos/SceneHost.m", "tools/macos/testcard_selftest.m", "tools/test_card_oracle.py", "tools/verification.py"]
covered_digest: "v4:sha256:561510ba5f5edd8327246c77af25100af143872a8c43cab4a1701c99c4695cbd"
behavior_unverified: 0
overrides_applied: 0
deferred:
  - truth: "The recorded VIS-01 scene qualification re-validates with no errors against the current 80-suite inventory"
    addressed_in: "Phase 29"
    evidence: "Phase 29 success criterion 4 (FINAL REF qualification) and docs/verification.md:375, which dates the native-host record and re-runs it once at FINAL REF; the recorded run passed at its own 78-suite artifact."
  - truth: "The committed native evidence record is refreshed at FINAL REF rather than presented as current"
    addressed_in: "Phase 29"
    evidence: "Phase 29 success criterion 4; docs/verification.md:375 and the Phase 28 evidence section state the committed native record is dated and re-run at the final milestone qualification."
---

# Phase 28: Visible Result: Native Scene Host and PVR Test Card Verification Report

**Phase Goal:** The owner sees the existing native scene host run at the current artifact, and an original hand-written SH-4 word-listing test card writes a deterministic 320×240 RGB565 pattern into scene VRAM and sets the four modeled framebuffer registers, proved byte-for-byte against an independent Python oracle and displayed by a new strict-descriptor host target — with no Core change.
**Verified:** 2026-12-10T20:09:42Z
**Status:** passed
**Re-verification:** No — initial verification

## Regression Refresh (2026-12-10)

Phase 29 legitimately changed shared files covered by this report (`tools/verification.py`,
`docs/verification.md`, `tests/test_scene_qualification.py` and the control ledger) for the claim table,
the six Info fixes, the ledger re-pin and the owner-authorized 240 s tests-stage bound. Per the project
policy, this report is not reopened: fresh retained regression evidence at Phase 29 FINAL REF
`25e9f4a` re-runs the full 80-suite Release check (including `pvr_test_card_provenance`,
`pvr_test_card_contract`, `scene_framebuffer`, `core_bound`, `elf_loader_bound`), the Clang sanitizer
full lane, the native test-card lane and the native scene journey, all green (the only Linux failure is
the pre-existing deferred `LINUX2-holly_mutation_lane` translated-tier timeout). The verifier-owned
fingerprint above is refreshed over the same covered set. No Phase 28 criterion is missing and no
regression was found.

## Goal Achievement

### Observable Truths

| # | Truth | Status | Evidence |
|---|-------|--------|----------|
| 1 | VIS-01: the existing native journey passes at a fresh `build-p28-journey` artifact — canonical check passed, scene qualification outcome `passed`, `window_visible` 1, exact raw RGB565 pixels, real PCM callback consumption, reset and a clean synchronous close. | ✓ VERIFIED | Run `4191b6a1d4794d519b5610b0f13900c2`: `scene-qualification.json` outcome `passed`; `installed-native-result.json` `window_visible: true`; render neutral `frame_data_pixel=provider_data_pixel=2016` (0x07E0), pressed `63488` (0xF800) at 320×240/640/16bpp; telemetry `callback_entries=75`, `callback_consumed_frames=15852`, `callback_zero_fill_frames=5140`, `reset_count=4`; lifecycle `synchronous_dispose_succeeded=1`, `callbacks_balanced_at_dispose=1`. Caveat below: the record's embedded canonical check executed 78 suites and is stale against the current 80-suite inventory (deferred to FINAL REF). |
| 2 | VIS-01: any own-window capture is `unavailable` with an admitted reason and is never a pass. | ✓ VERIFIED | Both checkpoints record `status=unavailable`, `reason=screen_capture_access_denied`; no image, geometry, samples or sha256; docs and observation file state it is not pixel proof. |
| 3 | VIS-01: the owner-observed run is recorded separately with the exact `open` command, artifact identity, date and an explicit status; it is never a qualification. | ✓ VERIFIED | `28-OWNER-OBSERVATION.md` carries the exact `open -n -a …/host-relocated-build/dreamblast-scene-host.app`, bundle/executable SHA-256, Core build id, date and `Status: pending owner observation`; the owner is named next actor and the entry is separate from the automated journey. |
| 4 | VIS-01: the stale `build-phase9-core` is not presented as current; the fresh build identity and evidence hashes are recorded; no product source changed in this plan. | ✓ VERIFIED | Observation file records `dreamblast-c03b011f…325ff3`, `check.json` SHA `22848056…e54536b`, `ctest.xml` SHA `7c2822e7…3742c6`, and states `build-phase9-core` was not used; `git diff 97e3247..HEAD -- src include loader` is empty. |
| 5 | VIS-02: an original hand-written word listing writes eight 30-row bars in the locked order, the `(319,239)=0x7E57` sentinel last, and `FB_CFG_2=9`, `FB_SIZE=0x0013BC9F`, `FB_ADDR=0`, `FB_CFG_1=5` last, using only scene-decoded instruction forms. | ✓ VERIFIED | `tests/test_pvr_test_card.c` 142 `UINT16_C` words; eight unrolled `MOV.L R1,@R0 / ADD / DT / BF` loops of 4,800 stores; sentinel `0x7e57` written with `MOV.W`; literal pool carries `0xa05f8048=9`, `0xa05f805c=0x0013bc9f`, `0xa05f8050=0`, `0xa05f8044=5`; `CASE_WORK 153641`, `CASE_SOURCE_REVISION 38405`. |
| 6 | VIS-02: the card is admitted with exact source revision, encoder, content digest and rights; the manifest pins the spec, oracle, register tuple, `vram_offset: 0`, workpoint and source revision. | ✓ VERIFIED | Encoded binary 284 bytes, SHA `50580e90…d07fc1` equals `cases[0]`/`binary`; source `3459e2fd…6f9483`, encoder `8c705ea4…103d29`, spec `215583e7…b69613`, oracle `aeee73ae…c3aeaa` all match live files; rights posture and `external_assets: none` pinned. |
| 7 | VIS-02: the provenance suite admits the manifest against a pinned digest, rejects every mutation and malformed JSON, and enforces the independence guards. | ✓ VERIFIED | `python3 -I tests/test_pvr_test_card_fixture.py build-p28/db-pvr-testcard` prints `PASS: pvr_test_card_provenance` plus the 12 exact `CONTROL` lines, exit 0; `REVIEWED_MANIFEST_SHA256 = b08cf74e…be0e4`; oracle source scan, guest 64-hex scan, two-way literal probes and `git merge-base --is-ancestor fc20602 853bcd8` all pass (ancestry unavailable fails closed). |
| 8 | VIS-03: `db_copy_framebuffer` returns the 320×240 RGB565 LE 640-stride 153,600-byte snapshot; the descriptor including `vram_offset` and `source_revision` is asserted before any byte comparison; every byte matches the independent oracle. | ✓ VERIFIED | Harness prints `descriptor width=320 height=240 stride=640 format=1 valid=1 length=153600 vram_offset=0x00000000 source_revision=38405 retired=153641` and PASS; `descriptor_reason` checks shape→stride→offset→source_revision→bytes→retired; dumped frame equals the oracle byte-for-byte (153,600 bytes, SHA `2b74b7d8…433c7e`). |
| 9 | VIS-03: wrong pixel, wrong stride, wrong `FB_ADDR`, truncated fill, refused register tuple, missing output and guest fault each fail with a distinct named reason; the truncated fill reports `fill-truncated`, not `pixel-mismatch`. | ✓ VERIFIED | Contract suite prints the nine exact `CONTROL` lines: `pixel-mismatch`, `descriptor-stride-mismatch`, `descriptor-offset-mismatch`, `fill-truncated source_revision=38404 expected=38405`, `register-tuple-refused`, `no-output`, `guest-fault`, `fixture-identity`, oracle-mutant `pixel-mismatch`; the truncated-fill control is asserted to lack `pixel-mismatch` and vice versa. |
| 10 | VIS-03: the oracle is independent — it reads only the frozen spec, uses only the standard library, refuses malformed/oversized/duplicate-key/non-finite/wrong-shape input, and names no guest, manifest, binary or 64-hex digest; the spec's adding commit precedes the guest's. | ✓ VERIFIED | Oracle source scan and duplicate-key refusal pass; oracle emits 153,600 bytes SHA `2b74b7d8…`; spec added in `fc20602`, guest in `853bcd8`, ancestry `YES`; provenance suite asserts `spec_commit != guest_commit` and ancestor order. |
| 11 | VIS-03: the inventory is 80 = 58 + 22 in every pinned file, the control ledger is re-pinned, and the portable tier passes 58 suites including both test-card suites. | ✓ VERIFIED | `required 80 portable 58 local 22`; both names in required and portable; `validate_ledger_pin` returns `cb5e4b74…c074` for 659 entries matching the last pin; docs sentence present; `sh scripts/check.sh -DDREAMBLAST_TIER=portable` passed 58/58 in 111.76 s. |
| 12 | VIS-04: `dreamblast-testcard-host` and `dreamblast-testcard-selftest` build from the strict testcard descriptor trio and display the admitted card; every testcard edit is under `#ifdef DB_TESTCARD_HOST`; the interactive 484/496/1101 paths are textually unchanged. | ✓ VERIFIED | `tools/macos/CMakeLists.txt` validates the 0-or-3 trio (regular non-symlink `guest.bin`, even 2..65536 bytes, lowercase SHA-256, workpoint 1..1,000,000) and adds both targets with `DB_TESTCARD_HOST=1`; post-build re-hashes source and bundled guest; `DB_HOST_GUEST_BYTES 484U`, `db_run(host.machine, 496U`, `db_run(self.machine, 1101U` still present; both bundles exist with the admitted 284-byte guest. |
| 13 | VIS-04: the native selftest records the visible window, the eight bar pixels and sentinel from raw and provider reads, the full provider-frame digest equal to the oracle, reset/replay, clean close and capture `unavailable` with a reason; the driver validates the report strictly and runs the positive and negative modes. | ✓ VERIFIED | Newest post-fix run `b9c6cd41…dbb3c9`: positive `status=passed`, `provider_frame_sha256=2b74b7d8…` length 153,600, `reset_generation=1`, `snapshot_source_revision=38405`, all nine raw/provider samples match; negatives report `WRONG_EXPECTED_PIXEL` and `MISSING_OUTPUT`; capture unavailable by reason; `report.json` `status=passed` with all observations. |
| 14 | VIS-04: the 484-byte interactive guest's source, digest and semantic observations stay byte-identical; the host-source hash change is recorded; the stale-native paragraph names the test-card change and FINAL REF instead of presenting the old record as current. | ✓ VERIFIED | `tools/check_host.py` still pins `EXPECTED_GUEST_SIZE = 484` / `0c5b3778…48007`; `tests/test_interactive_devices.c` unchanged since the phase base; `interactive_host_driver_contract` passes and the full JUnit carries `interactive_guest_contract`; `docs/verification.md:375` names `SceneHost.m`, `SceneHost.h`, `tools/macos/CMakeLists.txt`, `testcard_selftest.m`, `tools/check_test_card_host.py` and FINAL REF; the live 13-file host-source digest `e554b240…3bb7` matches the post-fix native run. |
| 15 | VIS-05: no Core change — `src/`, `include/` and `loader/` are unchanged; Core 3,047/3,500, loader 333/350, `DB_API_REVISION` 8; the bound suites pass. | ✓ VERIFIED | `git diff 97e3247..HEAD -- src include loader` empty; `PASS: core_bound lines=3047 stop=3500 warn=3150`; `PASS: loader_bound lines=333 stop=350 warn=315 core=3047 core_stop=3500`; `PASS: api_contract …`; `DB_API_REVISION UINT32_C(8)`. |

**Score:** 15/15 truths verified (0 present, behavior-unverified)

### Deferred Items

| # | Item | Addressed In | Evidence |
|---|------|-------------|----------|
| 1 | The recorded VIS-01 `scene-qualification.json` re-validates with no errors against the current 80-suite inventory (it recorded the 78-suite inventory of its own artifact). | Phase 29 | Phase 29 success criterion 4 (FINAL REF qualification); `docs/verification.md:375` dates the native-host record and re-runs it at FINAL REF. |
| 2 | The committed native evidence record is refreshed at FINAL REF rather than presented as current. | Phase 29 | Phase 29 success criterion 4; the Phase 28 evidence section states the native record is dated and re-run at the final milestone qualification. |

### Required Artifacts

The plans declare artifacts as bare path strings, so `verify.artifacts` parsed zero entries (`total: 0`); each artifact was checked manually at the existence, substantive and wiring levels.

| Artifact | Expected | Status | Details |
|----------|----------|--------|---------|
| `tests/fixtures/sh4/test_card_pattern.json` | Frozen schema-1 eight-bar spec | ✓ VERIFIED | 58 lines; exact mode, eight 30-row bars in locked order, sentinel `0x7e57` written last, `vram_offset: 0`; SHA `215583e7…b69613`. |
| `tools/test_card_oracle.py` | Independent stdlib expected-frame generator | ✓ VERIFIED | 136 lines; bounded read, strict duplicate/non-finite parser, `validate_spec`, `build_frame`; emits exactly 153,600 bytes; no guest/manifest/digest reference. |
| `tests/test_pvr_test_card.c` | Original word listing + full harness + mutants | ✓ VERIFIED | 433 lines; 142-word listing, `CASE_WORK`/`CASE_SOURCE_REVISION`, probe table, descriptor ordering, `--oracle`/`--dump`/`--wrong-stride` and seven mutant flags; builds as `db-pvr-testcard`. |
| `tools/encode_pvr_test_card.py` | Bounded stdlib encoder | ✓ VERIFIED | 78 lines; 1 MiB/32,768-word bounds, exact reviewed case set, exact `UINT16_C` grammar; emits the 284-byte admitted binary. |
| `tests/fixtures/sh4/pvr_test_card.json` | Admission manifest | ✓ VERIFIED | 154 lines; pins source/encoder/recipe/profile/rights/case/binary/expectation; all digests match live files. |
| `tests/test_pvr_test_card_fixture.py` | Provenance suite | ✓ VERIFIED | 531 lines; pinned reviewed digest, 12 controls, four independence guards; exit 0. |
| `tests/test_pvr_test_card_contract.py` | Full-frame contract suite | ✓ VERIFIED | 150 lines; generates oracle and guest, runs the harness, independently compares the dump, nine controls; exit 0. |
| `tools/macos/SceneHost.h` / `SceneHost.m` | Gated testcard branch + provider-frame copy | ✓ VERIFIED | `DB_TESTCARD_HOST` identity/setup/reset/update/smoke arms; `DBSceneHostCopyProviderFrame` under the guard; interactive constants untouched. |
| `tools/macos/CMakeLists.txt` | Strict descriptor trio + two targets | ✓ VERIFIED | 0-or-3 descriptor rule, `guest.bin` pin, post-build re-hash, `Dreamblast_TESTCARD_ONLY` gating; both bundles built. |
| `tools/macos/testcard_selftest.m` | Native observations + modes | ✓ VERIFIED | 401 lines; handshake, visible-window wait, raw/provider reads, provider frame, reset generation, capture-unavailable, three modes. |
| `tools/check_test_card_host.py` | Background-only native driver | ✓ VERIFIED | 516 lines; strict report validation, admission, build, owned-process launch, positive + negatives, structured `report.json`; guarded `finally`. |
| `docs/verification.md` | Stale-native paragraph + Phase 28 evidence | ✓ VERIFIED | Names the test-card host-source change and FINAL REF; Phase 28 PVR test-card evidence section present; inventory sentence 80/58/22. |
| `28-OWNER-OBSERVATION.md` | Separate dated owner observations | ✓ VERIFIED | Both the scene-host and test-card entries carry the exact `open` command, digests, date and `pending owner observation`. |

### Key Link Verification

`verify.key-links` reported pattern-matching false negatives for the provenance/runtime links (it requires a literal target string in the source). Manual verification confirms each link:

| From | To | Via | Status | Details |
|------|----|-----|--------|---------|
| `tools/check_host.py` | `build-p28-journey/.../scene-qualification.json` | `--stage all` journey | ✓ WIRED | The recorded run exists and its native report path resolves; the plan's `<run-id>` is a runtime placeholder. |
| `28-OWNER-OBSERVATION.md` | `…/host-relocated-build/dreamblast-scene-host.app` | exact owner `open` command | ✓ WIRED | The observation names the bundle and executable digests; the plan's `host-build` path was illustrative (documented deviation). |
| `tools/test_card_oracle.py` | `tests/fixtures/sh4/test_card_pattern.json` | spec read at runtime | ✓ WIRED | The oracle opens only the `--spec` path and output; the path is deliberately not hardcoded to preserve independence. |
| `tests/fixtures/sh4/test_card_pattern.json` | `tests/fixtures/sh4/pvr_test_card.json` | manifest records spec path/SHA-256 | ✓ WIRED | The manifest `expectation.pattern_spec` pins the spec path and digest; the provenance suite asserts it. |
| `tests/test_pvr_test_card_contract.py` | `tools/test_card_oracle.py` | oracle generated then passed to harness | ✓ WIRED | Tool confirmed literal reference; the suite generates the oracle in a temp dir. |
| `tests/required-suites.json` | `tests/test_scene_qualification.py` | 80/58/22 sets and counts | ✓ WIRED | The qualification test reads the policy arrays and asserts 80/58/22; the ctest suite passes. |
| `tools/verification.py` | `tests/required-controls.json` | last `LEDGER_PINS` digest/count | ✓ WIRED | `validate_ledger_pin` returns `cb5e4b74…c074` for 659 entries matching the last pin. |
| `tools/check_test_card_host.py` | `tools/macos/testcard_selftest.m` | build/launch/validate | ✓ WIRED | Tool confirmed literal reference; run `b9c6cd41…` passed all modes. |
| `tools/macos/CMakeLists.txt` | `tests/fixtures/sh4/pvr_test_card.json` | descriptor trio supplies guest bytes/SHA/work | ✓ WIRED | The driver admits the manifest and passes the values to CMake; the bundles carry the admitted guest. |
| `docs/verification.md` | `tools/macos/SceneHost.m` | stale-native paragraph | ✓ WIRED | The paragraph names `SceneHost.m` (basename) and FINAL REF; the tool required the full path. |

### Data-Flow Trace (Level 4)

| Artifact | Data Variable | Source | Produces Real Data | Status |
|----------|---------------|--------|--------------------|--------|
| `db-pvr-testcard` harness | `frame[153600]` from `db_copy_framebuffer` | The admitted guest runs in the unchanged scene profile and stores VRAM/registers; the copy returns the real snapshot | Yes — dump equals the independent oracle byte-for-byte | ✓ FLOWING |
| `testcard_selftest.m` | `provider_frame_sha256` / `pixel_samples` | AppKit provider data from the displayed `CGImage` of the copied frame | Yes — SHA equals the oracle `2b74b7d8…` and every sample matches | ✓ FLOWING |
| `check_test_card_host.py` | `report.json` identity and native results | Admission manifest + encoded guest + oracle + native child reports | Yes — identity matches live files and the run status is `passed` | ✓ FLOWING |

### Behavioral Spot-Checks

| Behavior | Command | Result | Status |
|----------|---------|--------|--------|
| Provenance admission + 12 controls | `python3 -I tests/test_pvr_test_card_fixture.py build-p28/db-pvr-testcard` | PASS + 12 CONTROL lines, exit 0 | ✓ PASS |
| Full-frame contract + 9 controls | `python3 -I tests/test_pvr_test_card_contract.py build-p28/db-pvr-testcard` | PASS + 9 CONTROL lines, exit 0 | ✓ PASS |
| Focused CTest suites | `ctest --test-dir build-p28 -R 'pvr_test_card_|core_bound|api_contract' --output-on-failure` | 4/4 passed (0.86 s) | ✓ PASS |
| Loader + interactive contract | `ctest --test-dir build-p28 -R 'elf_loader_bound|interactive_host_driver_contract' --output-on-failure` | 2/2 passed (2.00 s) | ✓ PASS |
| Bound PASS lines | `ctest --test-dir build-p28 -R 'core_bound|elf_loader_bound|api_contract' -V` | `core_bound lines=3047 stop=3500`, `loader_bound lines=333`, `api_contract` | ✓ PASS |
| Portable tier | `DREAMBLAST_BUILD_DIR=build-p28-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` | 58/58 passed (111.76 s), PASS line | ✓ PASS |
| Oracle independence/refusal | `python3 -I -c` scan + duplicate-key spec | PASS: independence and malformed-spec refusal | ✓ PASS |
| End-to-end harness | encode + oracle + `db-pvr-testcard --fixture --oracle --dump` | descriptor line + PASS; dump == oracle | ✓ PASS |
| Native test-card lane | `python3 -I -c` over newest `report.json` | `PASS: testcard native lane passed …/b9c6cd41…` | ✓ PASS |
| VIS-01 record validation | `validate_scene_qualification(record, artifact_root=run)` | one error: canonical check suite inventory incomplete/duplicated (78 recorded vs 80 current) | ⚠️ STALE (deferred to FINAL REF; the journey itself passed) |

### Probe Execution

N/A — no phase-declared `probe-*.sh` scripts; the phase uses the CTest/Python suites above.

### Requirements Coverage

| Requirement | Source Plan | Description | Status | Evidence |
|-------------|-------------|-------------|--------|----------|
| VIS-01 | 28-01 | Existing native journey at the recorded artifact; visible window; raw pixels; PCM callbacks; reset; clean close; capture unavailable; separate owner observation | ✓ SATISFIED | Run `4191b6a1…` passed; observation file pending and separate; inventory drift deferred to FINAL REF. |
| VIS-02 | 28-03 | Original word-listing card admitted with source/encoder/digest/rights; writes the pattern and four registers; no Core change | ✓ SATISFIED | 142-word listing, 284-byte binary `50580e90…`, manifest pinned, provenance PASS. |
| VIS-03 | 28-02, 28-04 | `db_copy_framebuffer` snapshot; independent oracle matches every byte; descriptor including `vram_offset`; distinct named negatives | ✓ SATISFIED | Contract suite PASS, dump == oracle, nine controls, truncated fill `fill-truncated`. |
| VIS-04 | 28-05 | Strict-descriptor `dreamblast-testcard-host` displays the admitted card; interactive guest unchanged; host-source hash change recorded; native record refreshed at FINAL REF | ✓ SATISFIED | Both targets build, native run `b9c6cd41…` passed, interactive identity unchanged, docs paragraph present. |
| VIS-05 | 28-05 | No Core change: 3,047/3,500, loader 333/350, API revision 8 | ✓ SATISFIED | Empty src/include/loader diff; bound suites pass; `DB_API_REVISION 8`. |

No orphaned requirements: REQUIREMENTS.md maps VIS-01..VIS-05 to Phase 28, and every ID appears in a plan's `requirements` frontmatter.

### Decision Coverage

The automated decision-coverage query returned `skipped: true`, `reason: "no trackable decisions"` (the CONTEXT.md decisions are prose bullets, not the trackable shape). The decisions were nonetheless observed in the artifacts: the provenance+contract suite pair and 80 = 58 + 22 inventory; owner-initiated `open` with a separate observation; eight bars plus the `(319,239)=0x7E57` sentinel; the new word-listing guest with a stdlib encoder; full-frame oracle with independence guards; the new strict-descriptor target and driver; capture policy; FINAL REF refresh; no Core change.

### Test Quality Audit

| Test File | Linked Req | Active | Skipped | Circular | Assertion Level | Verdict |
|-----------|-----------|--------|---------|----------|-----------------|---------|
| `tests/test_pvr_test_card_fixture.py` | VIS-02 | 12 controls + admission | 0 | No | Value/behavioral | ✓ STRONG |
| `tests/test_pvr_test_card_contract.py` | VIS-03 | 9 controls + full-frame compare | 0 | No | Value/behavioral | ✓ STRONG |
| `tools/test_card_oracle.py` | VIS-03 | generator + refusal | 0 | No (reads only the frozen spec) | Value | ✓ STRONG |
| `tests/test_pvr_test_card.c` | VIS-02/VIS-03 | positive + 7 mutants | 0 | No (independent oracle) | Behavioral | ✓ STRONG |

**Disabled tests on requirements:** 0 → no blocker.
**Circular patterns detected:** 0 → the oracle is independent of the guest and the spec's adding commit precedes the guest's.
**Insufficient assertions:** 0 → byte-for-byte and exact-line assertions throughout.

### Anti-Patterns Found

| File | Line | Pattern | Severity | Impact |
|------|------|---------|----------|--------|
| — | — | No `TBD`/`FIXME`/`XXX`/`TODO`/`HACK`/`PLACEHOLDER` in any changed file | — | Clean |
| — | — | No placeholder/empty implementation in the harness or host | — | Clean |

**INFO — VIS-01 record inventory drift.** The recorded `build-p28-journey` scene qualification embeds a canonical check that executed the then-current 78 suites; `tests/required-suites.json` is now 80. `validate_scene_qualification` therefore returns `canonical check suite inventory is incomplete or duplicated`. This is the documented dated-record policy (`docs/verification.md:375`: the native-host record is dated and re-run at FINAL REF), not a defect in the journey, which passed at its own artifact. Deferred to Phase 29.

**INFO — owner-observation artifact identity.** The test-card owner entry in `28-OWNER-OBSERVATION.md` references native run `2ab9ac1d…` and a bundle tree digest captured before the review fixes; the current post-fix run is `b9c6cd41…`. The observation is `pending`, is explicitly not a qualification, and the `open` path is current, so this is documentation staleness only. The owner should refresh the digests when reporting seen/not-seen.

### Human Verification Required

N/A for the qualifiable criteria. Both owner-observed runs are recorded separately as observations, not qualifications, and remain `pending owner observation` by design (VIS-01/VIS-04 requirements and `28-VALIDATION.md` manual-only rows). The automated journey and native lane evidence above are the qualifiable part; the owner's not-yet-given observation is not counted as a failure of those criteria.

### Gaps Summary

No blocking gaps. All five requirements are satisfied in the codebase and by executed evidence:

- The existing native scene-host journey passed at `build-p28-journey` with `window_visible`, exact raw RGB565 pixels, 75 PCM callback entries / 15,852 consumed frames, four resets, a clean synchronous close and capture `unavailable` with `screen_capture_access_denied`; the owner observation is recorded separately as pending.
- The original 142-word test card encodes to 284 bytes, writes the eight bars, sentinel and four registers, and its full 153,600-byte copied frame matches the independent oracle byte-for-byte with `source_revision` checked before bytes.
- The strict-descriptor `dreamblast-testcard-host` and selftest build and display the admitted card; the newest post-fix native run passed with the oracle provider-frame digest, reset generation 1, snapshot source revision 38,405 and all nine samples matching.
- No `src/`, `include/` or `loader/` file changed; Core is 3,047/3,500, loader 333/350, `DB_API_REVISION` is 8.
- The 15 critical/warning review findings are present in code (reset generation, required provider frame, snapshot source revision, fail-closed ancestry, `guest.bin` pin, `Dreamblast_TESTCARD_ONLY`, guarded driver), and the 11 Info findings are deferred to Phase 29's debt triage.

Two items are deferred to Phase 29's FINAL REF: re-validating the dated VIS-01 qualification against the final inventory and refreshing the committed native evidence record.

---

_Verified: 2026-12-10T20:09:42Z_
_Verifier: Claude (gsd-verifier)_
