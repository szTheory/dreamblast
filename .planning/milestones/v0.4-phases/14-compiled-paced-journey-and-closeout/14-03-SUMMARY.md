---
phase: 14-compiled-paced-journey-and-closeout
plan: "03"
subsystem: native-paced-host-lane
tags: [appkit, native-host, background-evidence, responder-input, cached-bitmap-draw, exact-artifact-qualification, canonical-check, own-window-unavailable]

requires:
  - phase: 14-02
    provides: admitted 1,552-byte paced guest (mailbox tick 0x8C030000, sampled 0x8C030004, busy 0x8C030008, TCOR0 0x100), installed and relocated consumers and six SDK controls
  - phase: 14-01
    provides: schema 2 tier inventory (34 suites, 27 portable, 7 local) and the same-commit inventory pin rule
provides:
  - separately identified native paced lane (dreamblast-paced-host and dreamblast-paced-selftest) compiled from the unmodified shared host source with the strictly admitted image as its descriptor, rechecked after every link
  - background self-test showing one completed tick per host update, tiles through the production cached-bitmap draw, direct-responder A press and release and a reset replay with zero queued OS events
  - three native controls with their own named reasons (WRONG_EXPECTED_PIXEL, MISSING_OUTPUT, SUPPRESSED_INPUT)
  - tools/check_paced_host.py driver, report and record validators and an own-window path that is implemented but only runnable with explicit authorisation
  - paced_state, paced_host_driver_contract (portable) and paced_guest_contract (local) registered, inventory 34 to 37 (29 portable, 8 local)
  - full-tier check.py binding of the paced image (manifest, image and controls digests) with a per-configuration evidence copy
  - tools/qualify_paced.py exact-artifact qualifier with named refusal codes and claims limited to what passed
affects: [14-04, control ledger, public documentation, closeout runs, milestone archive]

plan_head_before: eff8137ab04d8fe92512e4fde7298e4e58aa40dd
plan_head_after: 83fb39c740a2333ce37a3297e85c87ed9a4f3baf
commits: 3
actuals:
  tokens: 34328
  tasks: 4
  commits: 3

tech-stack:
  added: []
  patterns:
    - "the native lane reuses the production AppKit window, canvas, responder, drawing and reset paths by compiling the unmodified shared host source from a new CMake project"
    - "background input is delivered by calling the production canvas keyDown and keyUp directly, so no OS event is queued and the window stays non-key and inactive"
    - "every native report and run record is re-validated against current Core, host and image inputs by one function that the qualifier and the contract tests share"
    - "a qualifier refusal removes any earlier passing record so a stale record cannot be mistaken for current evidence"

key-files:
  created:
    - tools/macos/paced/CMakeLists.txt
    - tools/macos/paced/paced_selftest.m
    - tools/check_paced_host.py
    - tools/qualify_paced.py
    - tests/test_paced_host.py
  modified:
    - tools/check.py
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - docs/compiled-guest.md

key-decisions:
  - "Owner answer to the one authority item: Background only (2026-11-25). The own-window observation is unavailable with reason not-authorised, never passed, and the old 216-byte and 484-byte lanes are not re-run on the current Core"
  - "Direct responder calls on the production canvas drive press, release and reset without a key window; the run asserts the window is visible, not key, not active and that no event was posted to the OS queue"
  - "The driver builds per run from the canonical Release build directory (install, configure, build) so each record carries its own SDK and bundles; superseded run directories are pruned to the ones latest.json names"
  - "check.py validates the paced evidence itself; validate_tier_evidence still lists two guest-evidence keys, so a full check without paced_guest is refused by the qualifier, not by that function"
  - "The qualifier ignores a stale own-window record as unavailable but refuses a structurally false one (passed without authorisation or events) as unavailable_counted"

patterns-established:
  - "Counted controls in one portable suite: 36 driver controls and 8 qualifier controls, each asserting the damaged thing is named, with undamaged baselines accepted first"
  - "Native self-test report schema 1 with per-observation status (passed, unavailable or failed) and a reason, exact observation sets per mode, and tick trace rows that every observation must repeat"

requirements-completed: [PACE-02, QUAL-01]

coverage:
  - id: D1
    description: "Paced native lane compiles the unmodified shared host source with the admitted descriptor (exact bytes and SHA-256), rechecks the bundled image after every link and leaves every file of the 484-, 172- and 216-byte lanes untouched"
    requirement: PACE-02
    verification:
      - kind: integration
        ref: "python3 -I tools/check_paced_host.py build --build-dir build-p14 (bundle image digest 33108bf5... in both bundles); git diff --exit-code f7c0729 over the native host, recipe, qualifier and header set printed nothing"
        status: pass
    human_judgment: false
  - id: D2
    description: "Background positive: 19 completed ticks (one per update, wrap at tick 17 included), tiles drawn through the production cached bitmap in the input-implied colour, A press and release by direct responder calls, reset replay of the initial trace, zero queued OS events"
    requirement: PACE-02
    verification:
      - kind: integration
        ref: "python3 -I tools/check_paced_host.py verify-positive --build-dir build-p14 (PASS: paced native positive mode=background ticks=19 draws=40 responder=3 resets=1 own-window=unavailable)"
        status: pass
    human_judgment: false
  - id: D3
    description: "Three native controls fail in the background with their own reasons and no queued OS event"
    requirement: PACE-02
    verification:
      - kind: integration
        ref: "python3 -I tools/check_paced_host.py verify-controls (CONTROL paced-native wrong-pixel/missing-output/suppress-input; PASS: paced native controls 3/3)"
        status: pass
    human_judgment: false
  - id: D4
    description: "paced_host_driver_contract rejects 36 counted driver controls and 8 qualifier controls (malformed, stale, foreign, skipped and unavailable-as-passed records, a successful empty launch, a timed-out descendant that ignores SIGTERM)"
    requirement: PACE-02
    verification:
      - kind: unit
        ref: "ctest -R paced_host_driver_contract (PASS: paced_host_driver_contract driver-controls=36/36 qualifier-controls=8/8 rejected)"
        status: pass
    human_judgment: false
  - id: D5
    description: "paced_state, paced_host_driver_contract and paced_guest_contract registered with inventory and hard-coded set entries in one commit (37 suites, 29 portable, 8 local)"
    requirement: QUAL-01
    verification:
      - kind: integration
        ref: "ctest -R '^(paced_state|installed_consumer|paced_guest_contract|paced_host_driver_contract|scene_qualification_contract)$' 100% passed out of 5; tier_contract reports portable=29 full=37"
        status: pass
    human_judgment: false
  - id: D6
    description: "Full-tier check binds the paced manifest, image and controls digests with the eight cases and the current Core identity in both Release and sanitizer configurations, with a per-configuration evidence copy"
    requirement: QUAL-01
    verification:
      - kind: integration
        ref: "sh scripts/check.sh in build-p14 (Release, 24.05 s) and build-p14-san (Debug clang sanitizers, 34.10 s), 37 of 37 suites, PASS: fresh executed evidence validated; paced_guest block checked against compiled_paced.json"
        status: pass
    human_judgment: false
  - id: D7
    description: "tools/qualify_paced.py binds both checks, their paced evidence and the native records into build-phase14/qualification.json, claims only what passed, and refuses with named codes"
    requirement: QUAL-01
    verification:
      - kind: integration
        ref: "python3 -I tools/qualify_paced.py --release build-p14 --sanitizer build-p14-san ... (PASS: paced qualification release=3754b625... sanitizer=26b8ab20... native=7abcf3c7... own-window=unavailable); real refusals exit 1 with Refusal: CODE: detail and remove the earlier record"
        status: pass
    human_judgment: false
  - id: D8
    description: "docs/compiled-guest.md states the instruction-budget animation rate, the own-window rule, the commands and the measured costs in public-only wording"
    requirement: PACE-02
    verification:
      - kind: other
        ref: "identifier gate over ten files printed identifier-free 10"
        status: pass
    human_judgment: true
    rationale: "The gate proves absence of identifiers and private paths; whether the prose is accurate and readable needs a reader"
  - id: D9
    description: "Operating-system key delivery to the paced window (own-window observation) was not exercised: the owner chose background only"
    requirement: PACE-02
    verification: []
    human_judgment: true
    rationale: "Needs an active key window on the shared computer; recorded unavailable with reason not-authorised and never counted as passed. The own-window mode and the authorised driver path are implemented and compiled but have never run"

duration: 21min
completed: 2026-11-25
status: complete
---

# Phase 14 Plan 03: Native Paced Host Lane, Canonical Binding and Exact-Artifact Qualification Summary

**The timer-paced guest runs in the installed native host entirely in the background (one completed tick per update, cached-bitmap tiles, direct-responder press, release and reset replay, zero queued OS events), its image digest is bound into the Release and sanitizer canonical checks, and tools/qualify_paced.py qualifies the exact artifacts and claims only what passed, with own-window key delivery recorded unavailable.**

## Performance

- **Duration:** about 21 min of wall clock (plan start stamp 2026-11-25T13:20:30Z, end of the last task commit about 13:40Z; this file was written after that)
- **Tasks:** 4 of 4 (Task 0 resolved by the owner before execution; Tasks 1 to 3 executed; 3 code commits plus the docs commit that carries this file)
- **Files:** 10 changed outside the planning directory (5 created, 5 modified), +2,409 and -6 lines against the plan head

## Checkpoint resolution (Task 0)

Task 0 was the owner-authority decision about a bounded own-window foreground check. The owner answered during this session on 2026-11-25: **"Background only"** (option id `background-only`). Consequences carried out: no own-window run was started, no old 216-byte or 484-byte lane was re-run, nothing took focus (no GUI activation, screen capture or computer-use), and the own-window observation is recorded `unavailable` with reason `not-authorised` and is never counted as passed. The same decision is in `build-phase14/task0-decision.json` (ignored scratch) for the next plan, and `qualification.json` carries `own_window: unavailable`.

## Accomplishments

- **Gate G14 met before any native work (Task 1):** a fresh Release canonical check in `build-p14` passed (24 s wall for the pair), then `tools/paced_guest.py verify-positive` passed on the Release identity.
- **Native lane (Task 1):** `tools/macos/paced/CMakeLists.txt` takes the prefix, build id and one all-or-nothing descriptor (file, even byte count up to 65,536, lowercase SHA-256), repeats the package identity and containment checks, builds `dreamblast-paced-host` and `dreamblast-paced-selftest` from `../SceneHost.m` with `DB_INTERACTIVE_HOST`, own bundle ids and a post-build recheck of both bundled images. `tools/macos/paced/paced_selftest.m` carries five modes (positive, wrong-pixel, missing-output, suppress-input, own-window), a 5 s deadline and literal tile geometry and colours.
- **Driver and validators (Task 1):** `tools/check_paced_host.py` (actions build, verify-positive, verify-controls, verify-own-window) rebuilds from the canonical Release directory per run, launches through LaunchServices with the background flag, validates every report (exact keys, ticks, observation sets, counters, focus state) and every record (current Core, host and image inputs, check binding, executable digests, launch stage attribution) and writes `latest.json` pointers.
- **Controls, registration and contract (Task 2):** three named-reason native controls; 36 counted driver controls (including a successful empty launch and a timed-out descendant that ignores SIGTERM); the three suites registered in one commit with the inventory, tier arrays and hard-coded pin sets (37, 29, 8).
- **Canonical binding and qualifier (Task 3):** `tools/check.py` admits the paced guest before the tests, requires the eight cases with the current Core identity after them, re-admits it unchanged and keeps `evidence/paced-controls.json`; `tools/qualify_paced.py` validates both checks, their JUnit, artifacts and paced evidence and the native records, with eight counted qualifier controls and six named refusal codes. `docs/compiled-guest.md` gained the paced section.

## Task Commits

1. **Task 1: native lane, self-test and driver (background tracer)** - `fceb1ba` (feat)
2. **Task 2: native controls, driver contract and the three suite registrations** - `e39c094` (feat)
3. **Task 3: canonical binding, qualifier, qualifier controls and docs** - `83fb39c` (feat)

**Plan metadata:** the docs commit that carries this file, STATE.md, ROADMAP.md and REQUIREMENTS.md.

## Files Created/Modified

- `tools/macos/paced/CMakeLists.txt`, `tools/macos/paced/paced_selftest.m` - the separately identified lane (shared host source compiled unchanged)
- `tools/check_paced_host.py` - driver, report and record validators, run pruning
- `tools/qualify_paced.py` - exact-artifact qualifier
- `tests/test_paced_host.py` - suite `paced_host_driver_contract`
- `tools/check.py` - paced block in the full tier
- `CMakeLists.txt`, `tests/required-suites.json`, `tests/test_scene_qualification.py` - registrations and pins
- `docs/compiled-guest.md` - paced section

## Decisions Made

See key-decisions. The self-test is one state machine for all five modes, so the four non-positive modes were written with Task 1 and Task 2 only exercised and validated them. The driver prints the PASS line only after the fresh record validates against inputs hashed again after the run.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Shared host header not found by the new CMake project**
- **Found during:** Task 1, first native build (`'SceneHost.h' file not found`)
- **Issue:** `SceneHost.h` lives in the parent directory and the new project did not add it to the include path.
- **Fix:** `target_include_directories(... "${CMAKE_CURRENT_SOURCE_DIR}/..")` for both targets; no shared file was edited.
- **Files modified:** tools/macos/paced/CMakeLists.txt
- **Verification:** `build` and `verify-positive` passed; the pinned-file diff against f7c0729 printed nothing.
- **Committed in:** `fceb1ba`

**2. [Rule 2 - Missing critical] A qualifier refusal left an earlier passing record behind**
- **Found during:** Task 3, a deliberate real refusal run (`--sanitizer build-p14`)
- **Issue:** the generic exception path printed the refusal but did not remove `build-phase14/qualification.json`, so a stale passing record could be mistaken for current evidence; the printed text also repeated `Refusal:` twice.
- **Fix:** `discard_stale()` runs in both refusal paths and only touches `build-phase14/qualification.json`; the message prints once; an uncounted assertion in the contract exercises it in a temporary directory.
- **Files modified:** tools/qualify_paced.py, tests/test_paced_host.py
- **Verification:** the final Release, sanitizer, native and qualifier sequence was re-run after the fix and passed.
- **Committed in:** `83fb39c`

**3. [Rule 2 - Missing critical] Native run directories would grow without bound**
- **Found during:** Task 3 (21 MB after about eight runs, each holding an installed SDK and two bundles)
- **Fix:** `prune_runs()` removes superseded hex-named run directories that `latest.json` does not name, never follows links and never touches other names; covered by an uncounted assertion.
- **Files modified:** tools/check_paced_host.py, tests/test_paced_host.py
- **Committed in:** `83fb39c`

**4. [Plan wording] ctest summary**
- CMake 4.4.3 prints `100% tests passed out of N`; the plan's phrase `0 tests failed out of N` never appears. Per-test Passed lines and exit 0 were used.

**5. [Plan wording] Task split of the self-test**
- The plan lists the four non-positive modes under Task 2; they share the Task 1 state machine and were committed in `fceb1ba`. Task 2 ran and validated them.

**Total deviations:** 3 auto-fixed (1 blocking, 2 missing-critical) and 2 wording notes. **Impact:** none on outcomes; each fix was found by running the thing it protects.

## Issues Encountered

- The own-window mode and the authorised driver path were not run (no authorisation), so that code is compile-checked and covered only by synthetic record controls; its behaviour on a real key window is unobserved.
- A first test of the missing-output control read a stale pixel from the wrong tile column; the driver contract's expected tile column was fixed before commit.

## User Setup Required

None. A fresh checkout in the full tier needs the retained `build-phase14` guest (`python3 -I tools/paced_guest.py build --scratch build-phase14 --toolchain build-phase9 --timeout 60`) before the full check; the native lane needs macOS and local permission to use LaunchServices, and the portable tier needs neither.

## Execution evidence

Environment: AppleClang 21.0.0.21000101, arm64 Darwin, CMake 4.4.3, Python 3.14.4, branch `gsd/phase-14-compiled-paced-journey-and-closeout`, build directories `build-p14` (Release) and `build-p14-san` (Debug, clang, AddressSanitizer and UndefinedBehaviorSanitizer). Host load average was 7 to 10 during the measurements (9.5, 8.2, 8.8 at the final sequence), so durations are indicative only.

**Gate G14 (before any native work):** fresh Release check in `build-p14` exit 0, tier full, 34 of 34 suites, total 23.19 s (configure 0.3, build 0.4, tests 22.1, evidence 0.1); `verify-positive` on `build-p14/identity-Release.txt` printed `PASS: timer-paced C installed/relocated journey`; both together took 23 s wall.

**Red evidence:** before the driver existed, `python3 -I tools/check_paced_host.py verify-positive` exited 2 (file absent).

**Native background positive (final run 7abcf3c7...):** `PASS: paced native positive mode=background ticks=19 draws=40 responder=3 resets=1 own-window=unavailable`. Tick trace rows: ticks 1 to 18 then the replayed tick 1; retired 5,304 at tick 1, then 9,416 / 13,528 / 17,642 (tick 4, A pressed, word 0xFFFB, red tile) / 21,754 / 25,864 (tick 6, released) and so on to 75,208 at tick 18; the replayed tick 1 completed at 5,304 again. Tick 1 equals the measured trace of the SDK consumer. The report records `window_visible` true, `window_key` false, `application_active` false, `queued_events` 0, `dispatched_events` 3 (press, release, reset), `reset_count` 1.

**Did direct responder input work without a key window?** Yes. The press, release and reset reached the production canvas by direct `keyDown:` and `keyUp:` calls, changed the sampled controller word (0xFFFB then 0xFFFF), and the following completed ticks drew red then green tiles; the reset cleared the guest image, replayed tick 1 and cleared the later tiles. Nothing needed activation.

**Native controls (final run 52a4e7e1...):** `CONTROL paced-native wrong-pixel reason=WRONG_EXPECTED_PIXEL`, `... missing-output reason=MISSING_OUTPUT`, `... suppress-input reason=SUPPRESSED_INPUT`, then `PASS: paced native controls 3/3`. Each ran in the background with zero queued events; the suppress control kept the released word 0xFFFF and a green tile where the pressed oracle expected 0xFFFB and red; the missing-output control cleared the stale frame after a completed second tick.

**Native stage durations (several runs, load 7 to 10):** SDK install 0.02 s, configure 0.46 s, build of both bundles 1.2 s, build total 1.7 to 1.9 s including admission; positive run 0.7 to 1.1 s; three controls 1.1 s; whole action 2.5 to 2.9 s.

**Canonical checks (all exit 0, `PASS: fresh executed evidence validated`, tier full, 37 of 37 suites):**

| Run | Configuration | Total | Stages (seconds) |
|---|---|---|---|
| Task 2 registration check | Release | tests 22.6 | not retained |
| Task 3 first, then re-run after the qualifier fixes (final) | Release | **24.05** | configure 0.32, build 0.42, inventory 0.01, tests 22.9, evidence 0.17 |
| Task 3 final | Debug clang sanitizers | **34.10** | configure 0.32, build 0.37, inventory 0.01, tests 33.0, evidence 0.18 |

Five slowest Release suites: installed_consumer 3.90 s, host_driver_contract 3.82, compiled_toolchain_contract 2.41, paced_host_driver_contract 2.00, timer_mutation_lane 1.89. New suites: paced_state 0.02 s, paced_host_driver_contract 2.00 s, paced_guest_contract 0.19 s (Release) and 0.74 s (sanitizer). Release then sanitizer ran serially.

**Paced binding (both configurations):** `paced_guest` block holds manifest `cb0b75dce649353b05ba66d99c6496a5fe0dc63a9853abd9dac92864ce980094`, image `33108bf5d4f32ec16fe8f90b62152f21c981fa1285f117196b84960a51afc64d` (1,552 bytes), the eight sorted case names and the controls digest; per-configuration evidence copies hash to the digests in their checks (Release controls `fe61d316...` in the earlier run; the final run values are in `qualification.json`).

**Qualifier:** `PASS: paced qualification release=3754b625572f4145a88052a60f5a8b78 sanitizer=26b8ab2089364e3ca82d010e440e7529 native=7abcf3c731a847ada8056664876a35e4 own-window=unavailable`. Qualifier wall time 0.22 s. Digests: `build-phase14/qualification.json` sha256 `8610f9a1f9201f85e4330cd1f50120f27e85e178c7c13db2640d7b4af7f1e0c2`; Release `check.json` `cde642b8da8bd8bc5cb3219bb4fe9cd6fa243a7fa36496d85e1fdd7b2eeec86a`; sanitizer `check.json` `15d67f5a6401203be0ccfcc66203c3d2dadb2d89096fa72fb15c72352b50d601`; native record digests `4e302a09b63de170b30a2f1fbac095247c9e0055dda79527acac2249e5d44549` (positive) and `8be71c76d2caef88de837e2ff893fcce34a2f09226457efe41d51f6b61114295` (controls). The Release build identity is `dreamblast-cc25f0259d01b2edccf863391850054906fcf42e2473e811dedf5456c3e7c9a9` and its installed archive is identical to the build archive except the BSD symbol-index timestamp. The record holds four claims (SDK consumers in both configurations, six SDK controls, the native background positive, three native controls) and nine unqualified items; it holds no own-window claim.

**Real qualifier refusals:** `--sanitizer build-p14` and `--release build-p14-san` each exited 1 with `Refusal: missing_evidence: ...` and removed the record; the good run was repeated afterwards.

**Contract:** `PASS: paced_host_driver_contract driver-controls=36/36 qualifier-controls=8/8 rejected`.

**Core size:** unchanged by this plan: **323** inserted lines over `src/` and the header against f7c0729 (of the 1,200 bound), total lines 1,173 + 144 = **1,317**. `git diff --exit-code f7c0729` over the native host, recipe, v0.3 qualifier and header set printed nothing.

**Identifier gate:** identifier-free across the ten public files of this plan (no decision, finding, requirement or criterion identifier, no planning-directory path, no home-directory path).

## Remaining limits

- OS-queue keyboard delivery to the paced window is unavailable (not authorised); the own-window mode of the self-test and `verify-own-window --own-window authorised` have never executed. The old 216-byte and 484-byte native lanes were not re-run and stay stale against the current Core.
- Native evidence is software drawing and input observation (raw frame, image provider, cached bitmap through the production draw), not window capture or physical pixels, and the animation rate follows the host's instruction budget per frame, not wall time or audio.
- The oracle is author-derived and the time model is synthetic; only macOS arm64 was exercised and the native run needs LaunchServices in a login session.
- `tools/verification.py` was not extended: `validate_tier_evidence` still lists two guest-evidence keys, so a full-tier check without `paced_guest` is refused by `tools/qualify_paced.py`, not by that function.
- The ledger of control lines, the portable fresh-clone check, the public documentation updates and the closeout runs on frozen source belong to the next plan.

## Next Phase Readiness

- 14-04 inputs: `build-phase14/native/latest.json` (positive and controls records), `build-phase14/qualification.json`, `build-phase14/task0-decision.json` (answer background-only for the old-lanes record), the inventory at 37 suites (29 portable, 8 local) and the docs inventory sentence still to update there.
- Any edit under `tools/`, `tests/`, `scripts/`, `cmake/`, `include/`, `src/`, `README.md`, `docs/verification.md` or `.github/workflows` stales the canonical checks; the host inputs listed in `PACED_HOST_INPUTS` also stale the native records.

## Known Stubs

None. No placeholder data, skipped tests or unrun `<verify>` commands in the files of this plan; the unexecuted own-window path is listed under Remaining limits.

## Threat Flags

| Flag | File | Description |
|------|------|-------------|
| threat_flag: file-delete | tools/check_paced_host.py | `prune_runs` removes superseded hex-named directories under the owned `build-phase14/native/runs`; it follows no links, touches no other names and never runs outside that directory |

The planned mitigations hold: the descriptor comes only from strict admission and is rechecked after every link; own-window authorisation is accepted only by `verify-own-window`; background runs assert zero queued events and a non-key, inactive window; bounded children and owned process groups are reused; the identifier gate passes.

## Self-Check: PASSED

All five created files and the changed docs exist, the three task commits (`fceb1ba`, `e39c094`, `83fb39c`) are ancestors of HEAD, `check evaluation-scope --plan 14-03 --commits-only` resolved with those commits on this branch, the measured commit count is 3, and the final serial Release check, sanitizer check, native positive and controls, qualifier and driver contract all passed from the recorded end state.
