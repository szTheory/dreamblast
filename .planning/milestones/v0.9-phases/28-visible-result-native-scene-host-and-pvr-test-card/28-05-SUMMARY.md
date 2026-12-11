---
phase: 28-visible-result-native-scene-host-and-pvr-test-card
plan: 05
subsystem: native-evidence
tags: [appkit, test-card, native-host, provider-frame, capture-unavailable, core-bound, docs]

# Dependency graph
requires:
  - phase: 28-visible-result-native-scene-host-and-pvr-test-card
    provides: the frozen pattern spec and oracle (28-02), the admitted guest and provenance suite (28-03), and the portable full-frame contract (28-04)
provides:
  - fully gated DB_TESTCARD_HOST branch in the shared AppKit source and the strict testcard descriptor trio
  - dreamblast-testcard-host and dreamblast-testcard-selftest targets that display the admitted card
  - background-only native driver that validates the visible window, eight bar pixels, sentinel, provider-frame digest, reset/replay, clean close and capture unavailable with a reason
  - refreshed stale-native paragraph naming the test-card host-source change and FINAL REF
  - separate dated testcard owner observation with the exact open command and pending status
affects: [29-exact-artifact-closeout]

actuals:
  tokens: 16259
  tasks: 3
  commits: 3
  plan_head_before: 228dff7db997706259868896937cedaf1eac3694
  plan_head_after: 7293df3e9703ff24336268fe88cb9d6d82d5030d

tech-stack:
  added: []
  patterns:
    - keep every testcard edit under DB_TESTCARD_HOST so the interactive 484/496/1101 paths stay textually unchanged
    - run the native lane background-only and exercise reset through a self-test-only hook instead of stealing focus
    - accept a bounded provider-frame digest as the full-frame native check, or the probe-pixel fallback only with a recorded reason

key-files:
  created:
    - tools/macos/testcard_selftest.m
    - tools/check_test_card_host.py
  modified:
    - tools/macos/SceneHost.h
    - tools/macos/SceneHost.m
    - tools/macos/CMakeLists.txt
    - docs/verification.md
    - .planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-OWNER-OBSERVATION.md

key-decisions:
  - "Every testcard host edit is under DB_TESTCARD_HOST; the interactive 484 default, the 496 setup/reset runs and the 1101 update path are textually unchanged, and check_host.py's admitted identity is untouched."
  - "The testcard setup runs exactly DB_TESTCARD_WORK once in DBSceneHostCreate and again after db_reset; the idle update runs db_run(machine, 0) and requires retired == 0."
  - "The background-only lane exercises reset through DBSceneHostResetForSelfTest under DB_HOST_SELFTEST rather than posting a key event that would require focus."
  - "The positive native report's provider-frame SHA-256 equals the oracle 2b74b7d8…; capture is unavailable with screen_capture_access_denied and is never counted as a pass."
  - "The host-source digest moved from 4f790244… (pre-edit, five host inputs) to a4f0a4f3… (post-edit); the driver records a wider eleven-file host_source_sha256 191f4fc1…."

requirements-completed: [VIS-04, VIS-05]

coverage:
  - id: D1
    description: "The strict testcard descriptor trio configures dreamblast-testcard-host and dreamblast-testcard-selftest; the native positive report records window_visible, the eight bar pixels and the (319,239) sentinel from both raw and provider reads, a provider-frame digest equal to the oracle, reset/replay and a clean close, with capture unavailable and a reason."
    requirement: VIS-04
    verification:
      - kind: integration
        ref: "python3 -I tools/check_test_card_host.py --stage all --build-dir build-p28-testcard"
        status: pass
      - kind: unit
        ref: "positive native report provider_frame_sha256=2b74b7d8… length=153600 reset_count=1; eight bar words and sentinel 0x7e57 all match"
        status: pass
    human_judgment: false
  - id: D2
    description: "The 484-byte interactive guest's source/digest/semantics stay unchanged, the host-source hash change is recorded, and the stale-native paragraph names the test-card host-source change and FINAL REF instead of presenting the old record as current."
    requirement: VIS-04
    verification:
      - kind: integration
        ref: "ctest --test-dir build-p28 -R 'interactive_host_driver_contract' --output-on-failure (1.85 s)"
        status: pass
      - kind: integration
        ref: "interactive_guest_contract passed in the full check's 22 local-toolchain suites"
        status: pass
      - kind: unit
        ref: "pre/post host-source digests recorded and docs/verification.md stale-native paragraph asserted"
        status: pass
    human_judgment: false
  - id: D3
    description: "No Core change: core_bound reports 3,047/3,500, loader_bound 333/350, api_contract passes at revision 8; the portable tier passes 58 suites and the full check passes 80 (58 portable + 22 local-toolchain)."
    requirement: VIS-05
    verification:
      - kind: unit
        ref: "ctest --test-dir build-p28 -R 'core_bound|elf_loader_bound|api_contract' --output-on-failure"
        status: pass
      - kind: integration
        ref: "DREAMBLAST_BUILD_DIR=build-p28-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable (58 suites, 76.77 s at the gate)"
        status: pass
      - kind: integration
        ref: "DREAMBLAST_BUILD_DIR=build-p28-full sh scripts/check.sh (80 suites: 58 portable 78.85 s + 22 local-toolchain 17.34 s)"
        status: pass
    human_judgment: false

duration: 18min
completed: 2026-12-10
status: complete
---

# Phase 28 Plan 05: Strict-Descriptor Test-Card Host, Native Lane and Evidence Summary

**The admitted eight-bar PVR test card is displayed by a fully gated `dreamblast-testcard-host` whose background self-test matches every bar and the sentinel, reproduces the 153,600-byte oracle digest, resets/replays and closes cleanly — with capture `unavailable` by reason and the interactive 484/496/1101 paths untouched**

## Performance

- **Duration:** 18 min
- **Started:** 2026-12-10T18:35Z
- **Completed:** 2026-12-10T18:53Z
- **Tasks:** 3
- **Files modified:** 7 (2 created, 5 modified)

## Accomplishments

- Added a fully `#ifdef DB_TESTCARD_HOST`-gated branch to the shared AppKit source: identity and load identity from `DB_TESTCARD_GUEST_BYTES`/`DB_TESTCARD_GUEST_SHA256`, one `DB_TESTCARD_WORK` setup run in `DBSceneHostCreate`, the same run again after `db_reset`, `db_run(machine, 0)` idle updates, a silent-smoke validity arm, the `Dreamblast — PVR Test Card` title and bundled `guest.bin`.
- Added `DBSceneHostCopyProviderFrame` under the testcard guard; it copies exactly 153,600 bytes only when the provider length and capacity agree.
- Added the strict `Dreamblast_TESTCARD_GUEST_FILE`/`_BYTES`/`_SHA256` trio plus `Dreamblast_TESTCARD_WORK`, the two testcard targets, the `org.dreamblast.local.testcard[-selftest]` identifiers and the post-build re-hash of the source and bundled guest.
- Added `tools/macos/testcard_selftest.m` with the handshake, visible-window wait, raw/provider bar and sentinel reads, bounded provider-frame digest, reset/replay, clean close and capture-unavailable records, plus the `positive`, `wrong-pixel` and `missing-output` modes.
- Added `tools/check_test_card_host.py`, which imports the proven `check_host.py` validators, admits the encoded guest and oracle, builds Core/SDK/host, launches each mode background-only with owned-process attribution, validates the strict report and writes `report.json`.
- The positive native report records `window_visible=true`, all eight bar words plus the `0x7e57` sentinel from both reads, `provider_frame_sha256=2b74b7d8…` with length 153,600, `reset_count=1`, a clean close and capture `unavailable` with `screen_capture_access_denied`; the negative controls report exactly `WRONG_EXPECTED_PIXEL` and `MISSING_OUTPUT`.
- Updated the stale-native paragraph in `docs/verification.md` to name the test-card host-source change and defer the refresh to FINAL REF, and added the separate dated testcard owner observation with the exact `open` command and `pending owner observation` status.

## Host-Source Digests

The five host inputs (`SceneHost.h`, `SceneHost.m`, `tools/macos/CMakeLists.txt`, `interactive_selftest.m`, `host_selftest.m`) moved:

| Stage | Digest |
|-------|--------|
| Pre-edit (Task 1) | `4f790244545af89cb1b755a03815b4031e3351c81ffc2d06f9c58dae619c7384` |
| Post-edit (Task 3) | `a4f0a4f33ce8880f26fb2e4a5e16d2bdc891c6adeb9bdcb341436ebe416910a7` |

The Task 2 driver records the wider eleven-file `host_source_sha256` as `191f4fc1ef0812c993bab8eb35e398466432d3f5dda3b03df16f94c4d0f4f498`.

## Recorded Lines

The native lane (`build-p28-testcard/testcard-host-check/runs/2ab9ac1dfb914b838361eed40b0eb608/report.json`) printed:

```text
PASS: testcard native lane passed build-p28-testcard/testcard-host-check/runs/2ab9ac1dfb914b838361eed40b0eb608/report.json
```

The positive child recorded `status=passed`, `provider_frame_sha256=2b74b7d8c318ca7fef8a4692e9df1e56de7086ea8db0cff2f06fab55a4433c7e`, `provider_frame_length=153600`, `reset_count=1`, and samples `white 0xffff`, `yellow 0xffe0`, `cyan 0x07ff`, `green 0x07e0`, `magenta 0xf81f`, `red 0xf800`, `blue 0x001f`, `black 0x0000`, `sentinel 0x7e57`. The capture object is `unavailable` with `screen_capture_access_denied` at both checkpoints.

The bound suites printed:

```text
PASS: core_bound lines=3047 stop=3500 warn=3150
WARN: loader total 333 exceeds the warning of 315
PASS: loader_bound lines=333 stop=350 warn=315 core=3047 core_stop=3500
PASS: api_contract profile, copied ownership, bounded work/access and refusal continuation
```

The checks printed:

```text
PASS: fresh executed evidence validated; tier portable (no compiled or interactive guest evidence); timings in build-local evidence/check.json
PASS: fresh executed evidence validated; timings in build-local evidence/check.json
PASS: phase evidence and Core-bound record
```

The full check ran 80 suites: 58 portable (78.845 s) and 22 local-toolchain (17.339 s). The inventory is 80 = 58 + 22; Core is 3,047/3,500; loader is 333/350; API revision is 8.

## Task Commits

Each task was committed atomically:

1. **Task 1: Add the gated test-card branch to the shared host source and the CMake descriptor trio** - `236cf8c` (feat)
2. **Task 2: Add the native selftest and driver, then run the native lane in the background** - `d109f41` (feat)
3. **Task 3: Record the host-source hash change, the Core-bound totals, the checks and the owner observation** - `7293df3` (docs)

**Plan metadata:** committed with the SUMMARY (docs: complete plan)

## Files Created/Modified

- `tools/macos/SceneHost.h` — the `DBSceneHostCopyProviderFrame` declaration and the self-test-only reset hook.
- `tools/macos/SceneHost.m` — the `DB_TESTCARD_HOST` identity, load, setup, reset, update and smoke arms; the bounded provider-frame copy; the reset hook.
- `tools/macos/CMakeLists.txt` — the strict testcard descriptor trio, the two testcard targets and the post-build guest verification.
- `tools/macos/testcard_selftest.m` — the native observations, reset/replay and the three modes.
- `tools/check_test_card_host.py` — admission, oracle generation, build, background launch, strict report validation and `report.json`.
- `docs/verification.md` — the refreshed stale-native paragraph naming the test-card host-source change and FINAL REF.
- `.planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-OWNER-OBSERVATION.md` — the separate testcard owner command, artifact identity and pending status.

## Decisions Made

- Kept every testcard edit under `DB_TESTCARD_HOST`; the interactive 484 default, the 496 setup/reset runs and the 1101 update path are textually unchanged, and `check_host.py`'s `EXPECTED_GUEST_SIZE`/`EXPECTED_GUEST_SHA256` are untouched.
- Ran the native lane background-only. Reset is exercised through `DBSceneHostResetForSelfTest` under `DB_HOST_SELFTEST` rather than a posted key event that would require the app to become key and take focus.
- Treated the provider-frame digest as the full-frame native check; the probe-pixel fallback is accepted only with a recorded `provider_frame_unavailable:` reason. The fallback did not trigger.
- Recorded capture as `unavailable` with `screen_capture_access_denied` and never counted it as a pass or as pixel proof.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Task 1's gate built only `dreamblast_core` but the install rule also installs `dreamblast_elf`**
- **Found during:** Task 1 verification
- **Issue:** `cmake --install` failed with `file INSTALL cannot find .../libdreamblast_elf.a` because the gate's build step named only `dreamblast_core`.
- **Fix:** Ran the same configure/build/install/configure/build sequence with `--target dreamblast_core dreamblast_elf`; the rest of the gate (synthetic descriptor trio, testcard-host configure/build, structural assertions) passed unchanged.
- **Files modified:** none (gate invocation only)
- **Commit:** n/a

**2. [Rule 3 - Blocking] Reset could not be exercised in a background-only lane without focus**
- **Found during:** Task 2
- **Issue:** The plan asked for a posted `R` key event, but key delivery requires the app to be key and active, which conflicts with the background-only requirement.
- **Fix:** Added `DBSceneHostResetForSelfTest` under `#ifdef DB_HOST_SELFTEST` and called it from the selftest; the same reset path runs without taking focus.
- **Files modified:** `tools/macos/SceneHost.h`, `tools/macos/SceneHost.m`
- **Commit:** `d109f41`

**3. [Rule 1 - Bug] The selftest encoded window booleans as integers**
- **Found during:** Task 2 first native run
- **Issue:** `@(focus.window_visible != 0U)` boxes an `int`, so the report carried `1`/`0` and the strict driver rejected the booleans.
- **Fix:** Used `[NSNumber numberWithBool:]` for `window_visible`, `window_key` and `application_active`.
- **Files modified:** `tools/macos/testcard_selftest.m`
- **Commit:** `d109f41`

**4. [Rule 1 - Bug] The driver's bundled-guest path omitted the `.app` suffix**
- **Found during:** Task 2 first native run
- **Issue:** The post-build check looked in `dreamblast-testcard-host/Contents/Resources/guest.bin` instead of `dreamblast-testcard-host.app/...`.
- **Fix:** Appended `.app` to both bundle paths.
- **Files modified:** `tools/check_test_card_host.py`
- **Commit:** `d109f41`

## Issues Encountered

- The Task 1 `<automated>` gate has a latent core/elf install mismatch; it is recorded above and the corrected invocation passed. The plan text was not edited.
- `interactive_guest_contract` is not registered in `build-p28`; the standalone focused run registered only `interactive_host_driver_contract` (passed 1.85 s). Both interactive semantic suites passed in the full check's 22 local-toolchain suites.
- `roadmap.update-plan-progress 28` declined with `missing_phase_details` (as in 28-04); the 28-05 checkbox and the `5/5` plans cell were updated manually in ROADMAP.md.

## Known Stubs

None.

## Threat Flags

None - no new network endpoint, auth path, file-access pattern or trust-boundary schema change. The driver bounds the native JSON, treats the guest/oracle as exact-length input, attributes the launched process by executable digest and records capture `unavailable` with an admitted reason.

## User Setup Required

The owner-observed test-card launch is a manual observation, not setup: run the recorded `open -n -a …/build-p28-testcard/host-build/dreamblast-testcard-host.app` command when ready and report seen/not seen. The agent did not run `open`, take focus or request Screen Recording permission.

## Next Phase Readiness

- VIS-04 and VIS-05 are recorded: the strict-descriptor host displays the admitted card, the native lane passed in the background, the interactive guest is unchanged and the Core/loader/API bounds hold.
- The native evidence record is deliberately stale after the host-source change; Phase 29 owns the FINAL REF refresh, the claim table and the local tag.
- The testcard owner observation remains `pending owner observation` with the owner as the next actor.

---

*Phase: 28-visible-result-native-scene-host-and-pvr-test-card*
*Completed: 2026-12-10*

## Self-Check: PASSED
