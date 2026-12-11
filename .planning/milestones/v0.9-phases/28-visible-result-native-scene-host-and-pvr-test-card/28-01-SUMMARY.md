---
phase: 28-visible-result-native-scene-host-and-pvr-test-card
plan: 01
subsystem: native-evidence
tags: [appkit, scene-host, rgb565, pcm, screencapturekit, check-host, qualification]

# Dependency graph
requires:
  - phase: 27-verification-debt-and-closeout
    provides: the existing canonical check, installed/relocated consumers and the native scene-host journey
provides:
  - fresh `build-p28-journey` run identity with a passing canonical check and validated scene qualification
  - recorded `window_visible`, raw RGB565 pixels, PCM callback consumption, reset, clean close and capture unavailable/reason
  - exact owner `open -n -a` command and a separate pending owner-observation entry
affects: [28-05, 29-exact-artifact-closeout]

actuals:
  tokens: 1776
  tasks: 2
  commits: 2
  plan_head_before: 97e32470239909098422bff9477a9a938ed42233
  plan_head_after: a85f1208b047fc5886fdb190101578973dbd7551

tech-stack:
  added: []
  patterns:
    - run the existing `--stage all` journey at a dedicated build directory, then re-read and validate its scene qualification
    - keep the owner observation a dated, phase-local entry that is never a qualification

key-files:
  created:
    - .planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-OWNER-OBSERVATION.md
  modified: []

key-decisions:
  - "The VIS-01 record comes from the existing `python3 -I tools/check_host.py --stage all --build-dir build-p28-journey` lane at a fresh run; `build-phase9-core` is never presented as current."
  - "The production scene-host bundle in the package flow lives at `host-relocated-build/dreamblast-scene-host.app`; the exact path was derived from the run rather than assumed."
  - "Own-window capture is `unavailable` with `screen_capture_access_denied` at both checkpoints; it is recorded as a non-pass and no screenshot is pixel proof."
  - "The owner observation stays `pending owner observation`; the owner initiates `open`, and the entry is separate from the automated journey."

patterns-established:
  - "Fresh-artifact journey record: canonical check hashes, native report path, observations and capture outcomes in one phase-local file."
  - "Owner observation entry: exact `open -n -a` command, bundle/executable digests, date and explicit seen/not-seen/pending status."

requirements-completed: [VIS-01]

coverage:
  - id: D1
    description: "The existing native scene-host journey runs at a fresh `build-p28-journey` artifact and its qualification record validates with no errors, outcome passed, window_visible 1, raw RGB565 pixels, PCM callback consumption, reset and clean close."
    requirement: VIS-01
    verification:
      - kind: integration
        ref: "python3 -I tools/check_host.py --stage all --build-dir build-p28-journey"
        status: pass
      - kind: unit
        ref: "validate_scene_qualification over build-p28-journey/host-check/runs/4191b6a1d4794d519b5610b0f13900c2/scene-qualification.json"
        status: pass
    human_judgment: false
  - id: D2
    description: "The owner-observed scene-host launch is prepared as an exact `open -n -a` command and recorded separately as a dated observation with an explicit status."
    requirement: VIS-01
    verification:
      - kind: manual_procedural
        ref: "owner runs open -n -a .../host-relocated-build/dreamblast-scene-host.app and reports seen/not seen"
        status: unknown
    human_judgment: true
    rationale: "A human-observed window is the requirement; the observation is not automatable and own-window capture is unavailable, so only the owner can report it."

duration: 4min
completed: 2026-12-10
status: complete
---

# Phase 28 Plan 01: Existing Native Scene Host Journey Summary

**Fresh `build-p28-journey` scene-host journey with a passing 78-suite canonical check, validated qualification record, exact RGB565 pixels and a separately prepared owner observation**

## Performance

- **Duration:** 4 min
- **Started:** 2026-12-10T18:01:57Z
- **Completed:** 2026-12-10T18:05:46Z
- **Tasks:** 2
- **Files modified:** 1 (created)

## Accomplishments

- Ran the existing native journey end-to-end at a dedicated artifact (`build-p28-journey`); the canonical full check passed 78 suites in 95.94 s at build identity `dreamblast-c03b011f…5ff3`.
- Re-read and validated `scene-qualification.json`: no errors, outcome `passed`, `window_visible` 1, neutral `0x07E0` / pressed `0xF800` raw pixels, 75 real Audio Queue callback entries with 15,852 consumed frames, 4 resets and a balanced synchronous close.
- Recorded own-window capture as `unavailable` with `screen_capture_access_denied` at both checkpoints — explicitly not a pass and not pixel proof.
- Prepared the exact owner `open -n -a` command with the bundle/executable digests and left the owner observation `pending`, separate from the automated journey.
- No product source changed: `src/`, `include/`, `loader/`, `tools/macos/`, tests, fixtures and the inventory are untouched.

## Task Commits

Each task was committed atomically:

1. **Task 1: Run the existing native journey and record the observations** - `a6eac0e` (docs)
2. **Task 2: Prepare the owner-initiated command and separate observation** - `a85f120` (docs)

**Plan metadata:** committed with the SUMMARY (docs: complete plan)

## Files Created/Modified

- `.planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-OWNER-OBSERVATION.md` — fresh run identity, canonical evidence hashes, native observations, capture outcome, and the separate owner entry.

## Decisions Made

- Used `build-p28-journey` as the dedicated artifact and did not touch `build-phase9-core`.
- Derived the production bundle path from the actual `--stage all` package flow (`host-relocated-build/dreamblast-scene-host.app`); the plan's illustrative `host-build/` path does not apply to this flow.
- Kept the owner observation `pending owner observation`; the agent did not run `open`, take focus or request Screen Recording permission.

## Deviations from Plan

None - plan executed exactly as written. The only plan-text inaccuracy was the illustrative bundle path in the key links; the action correctly required deriving the exact path from the run, and the recorded path is `host-relocated-build/dreamblast-scene-host.app`.

## Issues Encountered

None.

## User Setup Required

None - no external service configuration required. The owner-visible launch is a manual observation, not setup: run the recorded `open -n -a` command when ready and report seen/not seen.

## Next Phase Readiness

- VIS-01's automated journey is a measured record at the current artifact; later plans can rely on `build-p28-journey` and the recorded build identity.
- The owner observation remains the only open VIS-01 item and is named as `pending owner observation` with the owner as next actor.
- Phase 28 continues with the frozen pattern spec and oracle (28-02); no Core, loader or API change has occurred.

---
*Phase: 28-visible-result-native-scene-host-and-pvr-test-card*
*Completed: 2026-12-10*

## Self-Check: PASSED

- FOUND: `.planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-OWNER-OBSERVATION.md`
- FOUND: `.planning/phases/28-visible-result-native-scene-host-and-pvr-test-card/28-01-SUMMARY.md`
- FOUND: `a6eac0e` (Task 1 commit)
- FOUND: `a85f120` (Task 2 commit)

