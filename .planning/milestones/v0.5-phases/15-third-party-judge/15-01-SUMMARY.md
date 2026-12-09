---
phase: 15-third-party-judge
plan: "01"
subsystem: verification
tags: [control-ledger, sha256-pin, mutation-lanes, throughput-baseline, evidence-preservation]

requires:
  - phase: 14-paced-journey
    provides: v0.4 guest manifests, ctest reports, consumer and control records, mutation lanes, control ledger
provides:
  - v0.4 records preserved under ignored build-keep-v04/ with a digest-only record
  - control ledger pinned by raw-byte SHA-256 and entry count with an appended history
  - 86 required ledger entries (35 mutant results, 8 pin controls, 1 pin wiring control added)
  - pre-split mutant result lines and first failing lines of the unchanged Core
  - fixed-work throughput tool, interleaved runner and a baseline of the unchanged Core
affects: [15-02, 15-03, 15-04, 15-05, 15-06, 15-07]

actuals:
  tokens: 7000
  tasks: 3
  commits: 9

plan_head_before: b2365b32a74d6f5afd0a9a43a3103feee1a15f21
plan_head_after: cfc45e728b0514b9fc919ca40284a6e0ce38661c
commits: 9

tech-stack:
  added: []
  patterns:
    - "Appended pin history: only the last element is enforced, earlier elements are never edited"
    - "Pin control lines are fixed labels so a ledgered line never depends on its own ledger bytes"
    - "Lane prints a prefix-stripped first failing line after each MUTANT line"

key-files:
  created:
    - .planning/phases/15-third-party-judge/15-V04-PRESERVATION.md
    - .planning/phases/15-third-party-judge/15-MUTANT-BASELINE.txt
    - .planning/phases/15-third-party-judge/15-THROUGHPUT-BASELINE.json
    - tools/throughput.c
    - tools/throughput.py
  modified:
    - tools/verification.py
    - tools/check.py
    - tests/test_evidence_contract.py
    - tests/test_harness.py
    - tests/test_timer_metadata.py
    - tests/test_paced_metadata.py
    - tests/required-controls.json
    - CMakeLists.txt

key-decisions:
  - "Pin compares raw ledger bytes; reason words history, digest and entry count; last history element enforced"
  - "Eight pin controls are counted by their own constant and print only a fixed label"
  - "Throughput record scopes its clean flag to build inputs, because planning state files are rewritten by the workflow"
  - "Tracked paths with a build-machine root mirror are shown as a placeholder in the preservation record"

requirements-completed: [QUAL-07, JUDGE-03]

coverage:
  - id: D1
    description: "v0.4 guest manifests, ctest reports, consumer, control and native run records copied byte-identically into ignored build-keep-v04/ and digested by repository-relative path"
    verification:
      - kind: other
        ref: "diff -r build-phase9/guest build-keep-v04/build-phase9/guest (and build-phase10, build-phase14 guest and native/runs)"
        status: pass
      - kind: other
        ref: "python3 -I tools/compiled_guest.py admit"
        status: pass
    human_judgment: false
  - id: D2
    description: "Control ledger pin (LEDGER_PINS, validate_ledger_pin) enforced by the canonical check before the ledger is used, with eight named refusal controls and one wiring control"
    requirement: "QUAL-07"
    verification:
      - kind: unit
        ref: "tests/test_evidence_contract.py#pin_group"
        status: pass
      - kind: integration
        ref: "tests/test_harness.py#ledger-pin-consulted"
        status: pass
      - kind: integration
        ref: "DREAMBLAST_BUILD_DIR=build-p15-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable"
        status: pass
    human_judgment: false
  - id: D3
    description: "35 mutant result lines, 8 pin control lines and the wiring line are required ledger entries; 35 result lines and 35 first failing lines of the unchanged Core are saved"
    requirement: "QUAL-07"
    verification:
      - kind: integration
        ref: "grep -E '^(MUTANT|FIRST-FAILURE) ' build-p15-portable/evidence/ctest.xml | diff - 15-MUTANT-BASELINE.txt"
        status: pass
    human_judgment: false
  - id: D4
    description: "Throughput baseline of the unchanged Core: three workloads, 500000000 instructions per sample, 9 interleaved A/A pairs, Release, sanitizers off"
    requirement: "JUDGE-03"
    verification:
      - kind: other
        ref: "python3 -I -c baseline assertions on 15-THROUGHPUT-BASELINE.json (samples, instructions, workloads)"
        status: pass
    human_judgment: true
    rationale: "The record was taken on a shared host with load averages of about 6 and 14 over 5 and 15 minutes; whether that noise floor is acceptable for the later speed comparison is a judgment, not a test assertion"

duration: 15min
completed: 2026-12-01
status: complete
---

# Phase 15 Plan 01: Preconditions of the Third-Party Judge Summary

**v0.4 build records preserved by digest, the control ledger pinned by raw bytes and entry count with 44 new required entries, and a throughput baseline of the unchanged Core recorded before any Core edit.**

## Performance

- **Duration:** about 15 min (start reconstructed from the first file and commit timestamps; the start epoch was not captured)
- **Started:** 2026-12-01T19:44Z (approximate)
- **Completed:** 2026-12-01T19:59Z
- **Tasks:** 3 of 3
- **Files modified:** 13 plan files plus 15-01-SUMMARY.md; 1574 lines added and 15 removed across the nine commits

## Accomplishments

- Step zero ran before any build, test or tool edit. 822 files from build-phase9, build-phase10, build-phase14, build-p14 and build-p14-san were copied with `cp -Rp` into ignored `build-keep-v04/` and digested. All five required prefixes matched at the source and in the record: a19c7abc, 56bfb6cc, cb0b75dc, 6387c6b9, 9f5ae05d. The compiled guest counts for later comparison are `neutral=1280` and `pressed=1280` (installed and relocated cases agree). The retained toolchain preflight printed `PASS: compiled admission`; the toolchain was not rebuilt.
- `LEDGER_PINS` holds two elements: the v0.4 ledger (`c2c5030e...6e9d`, 42 entries) and the extended ledger (`d7a4b40b...f511`, 86 entries). `validate_ledger_pin` refuses with `control ledger pin: history`, `digest` or `entry count`, and `tools/check.py` calls it in the controls stage between loading the ledger and `validate_controls`. Eight counted controls (deleted entry, changed byte, stale earlier element, wrong count, empty history, empty reason, malformed digest, non-positive count) each reach one refusal branch and print only `CONTROL <label> refused`. A ninth check, the wiring control `ledger-pin-consulted`, proves the canonical check consults the pin.
- Both mutation lanes now print `FIRST-FAILURE <id> <line>` after each `MUTANT` line with the scratch tree prefix removed; a printed line that still names the scratch tree fails the lane. 15-MUTANT-BASELINE.txt holds the 70 lines (35 killed results, 35 first failing lines) of the unchanged Core.
- Throughput: `dreamblast-throughput` (three workloads over the public API) and `tools/throughput.py` (interleaved A/B runner, fresh process per sample, A/A when one build directory is given). Baseline commit is `b66c819471b59fdcb64192fac05efcb418c8551b`.
- `src/` and `include/` equal the v0.4 tag (`git diff --exit-code v0.4 -- include src` exits 0); 1,317 lines in `src/` and `include/` (milestone stop 2,517).

### Throughput baseline (15-THROUGHPUT-BASELINE.json)

Release, sanitizers off, AppleClang 21.0.0.21000101, arm64 macOS, 9 samples of 500000000 instructions, A and B are the same binary (A/A). Host load averages (1, 5, 15 min): 5.58, 11.04, 16.06 before the run and 6.85, 9.41, 14.62 after, so the host was not idle. Wall time of the runner: 138 s for 54 sample processes.

| Workload | Median seconds | Min to max seconds | Median instructions per second | A/A pair ratio median (min to max) |
|---|---|---|---|---|
| diagnostic-branch | 2.216 | 2.142 to 2.523 | 2.26e8 | 1.005 (0.946 to 1.068) |
| interactive-neutral | 2.278 | 2.235 to 2.394 | 2.20e8 | 1.011 (0.967 to 1.031) |
| system-forms | 3.060 | 2.961 to 3.172 | 1.63e8 | 1.007 (0.983 to 1.076) |

The A/A spread (up to about 7 percent in single pairs) is the noise floor a later A/B comparison has to be read against. No pass threshold is applied.

### Measured waits

- Portable check from a new build directory: 32 s, 22 s and 28 s wall for the three passing runs (test time 21 to 31 s). Two other runs (35 s and 22 s) were refused at the final step with `verification inputs/artifacts changed during check`: `tools/.DS_Store` was rewritten by the desktop during the run. Both were rerun without changes; this is the hazard the plan anticipated until the identity drops `.DS_Store`.
- Both mutation lanes through CTest: 3.8 s together.
- Throughput runner: 138 s. Throughput target build: a few seconds.

## Task Commits

1. **Task 1: Step zero, preserve the v0.4 records and run the toolchain preflight** - `7114378` (docs)
2. **Task 2: Pin the control ledger (TDD, four commits)**
   - RED: `50265cd` (test) - eight pin controls, positive check and wiring control
   - GREEN: `864f9b7` (feat) - `LEDGER_PINS`, `validate_ledger_pin`, call in the check
   - lanes: `523b233` (test) - first failing line printed from both lanes
   - ledger and second pin element: `a2386c5` (test) - 44 entries, 86 total
   - baseline file: `77dd419` (docs) - 15-MUTANT-BASELINE.txt
3. **Task 3: Throughput baseline**
   - tool, runner and CMake target: `dd05689` (feat)
   - encoder invocation fix: `b66c819` (fix)
   - baseline record: `cfc45e7` (docs)

**Plan metadata:** the docs commit that adds this summary and the state, roadmap and requirement updates.

### TDD record (Task 2)

- **RED:** `python3 -I tests/test_evidence_contract.py --group ledger` failed at the planned assertion `tools/verification.py has no ledger pin`. These tests are standalone assertion scripts that no classifier report adapter reads, so the run was wrapped in a scratch `unittest` module kept outside the repository; `check tdd-red-evidence` returned `RED_EVIDENCE_OK` (`target_test_failed`, format unittest). Semantic assessment: the target executed and failed only because the pin helper did not exist; no syntax, import or fixture fault. The wiring control needs the built runner, so its RED was shown afterwards by a mutation check: with the call to the pin removed from `tools/check.py`, `tests/test_harness.py` failed at `ledger-pin-consulted`; the call was then restored.
- **GREEN:** the same command passes with sixteen ledger controls and eight pin controls; the portable check passes.
- **REFACTOR:** none.

## Files Created/Modified

- `.planning/phases/15-third-party-judge/15-V04-PRESERVATION.md` - repository-relative path, byte size and SHA-256 of each preserved file; compiled guest counts
- `tools/verification.py` - `LEDGER_PINS`, `validate_ledger_pin`
- `tools/check.py` - pin call in the controls stage
- `tests/test_evidence_contract.py` - `pin_group`, `pin_refused`, `EXPECTED_PIN_CONTROLS`
- `tests/test_harness.py` - wiring control `ledger-pin-consulted`
- `tests/test_timer_metadata.py`, `tests/test_paced_metadata.py` - `run_mutant` returns the outcome with the stripped first failing line; lanes print `FIRST-FAILURE`
- `tests/required-controls.json` - 44 new entries (86 total); earlier entries unchanged
- `.planning/phases/15-third-party-judge/15-MUTANT-BASELINE.txt` - 70 baseline lines
- `tools/throughput.c`, `tools/throughput.py`, `CMakeLists.txt` - throughput workloads, runner, `dreamblast-throughput` target and `throughput` key in the targets file; no test added
- `.planning/phases/15-third-party-judge/15-THROUGHPUT-BASELINE.json` - baseline record

## Decisions Made

- The pin validates its own history first (non-empty, each element a 64-character lowercase digest, a positive integer count and a non-empty reason), then the digest, then the entry count. Booleans do not count as integers.
- The eight pin controls live in `pin_group()`, called at the end of `ledger_group()`, and are counted by `EXPECTED_PIN_CONTROLS`; the ledgered `PASS: evidence_contract ...` line is unchanged (`ledger-controls=16/16`).
- The wiring control's printed line is `CONTROL check-wiring ledger-pin-consulted refused at controls: ValueError: ledger pin validator reached`, a fixed message with no digest or path.
- `clean` in the throughput record is true when no tracked or untracked non-ignored change exists under `src`, `include`, `tools`, `tests`, `scripts`, `cmake` and `CMakeLists.txt`; `.planning` files are excluded because the workflow rewrites them during execution. The scope is written into the record as `clean_scope`.
- Commit A of the plan was split into a RED and a GREEN commit to follow the test-first cycle.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Preservation record would have held home-directory paths**
- **Found during:** Task 1
- **Issue:** Eight preserved object-file paths under the native run directories contain a directory chain that mirrors the build machine's repository root, so the record failed the no home-path acceptance check.
- **Fix:** The chain is shown as `<repo-root-mirror>` in those eight rows and the record states the rule; the digests still identify the files. A Finder metadata file that appeared in `build-keep-v04/` after the copy is not a copied record and is not listed (stated in the record).
- **Files modified:** `15-V04-PRESERVATION.md`
- **Verification:** the record contains no `/Users/` or `/home/` text; every row's copy digest equals its source digest at record time
- **Committed in:** `7114378`

**2. [Rule 1 - Bug] Runner passed an absolute source path to the fixture encoder**
- **Found during:** Task 3 (first baseline attempt, refused before any sample ran)
- **Issue:** `tools/encode_interactive_fixture.py` accepts only the repository-relative source name, so `tools/throughput.py` could not encode the interactive guest.
- **Fix:** The runner runs the encoder from the repository root with the relative name; `encode_guest` returns the 484-byte image with the expected digest.
- **Files modified:** `tools/throughput.py`
- **Verification:** the baseline run completed; the encoded image check (484 bytes, SHA-256 0c5b3778...8007) passed
- **Committed in:** `b66c819` (the baseline commit value is this one)

---

**Total deviations:** 2 auto-fixed (1 blocking, 1 bug)
**Impact on plan:** both were needed to meet the plan's own acceptance checks; no scope change.

## Issues Encountered

- Desktop rewrites of `tools/.DS_Store` made two portable checks fail at the identity comparison; reruns passed. Until the identity ignores `.DS_Store`, a check can fail this way at random.
- The first edit of the throughput baseline command refused at once (see deviation 2); no sample data was lost.

## Known Stubs

None.

## Threat Flags

None. `tools/throughput.c` reads one caller-named guest file with a bound of the scene image maximum plus one byte and `tools/throughput.py` starts children with a 120 s timeout, both as in the plan's threat register.

## User Setup Required

None - no external service configuration required.

## Next Phase Readiness

15-02 may start: the preserved records, the pin and the baselines exist, and no Core file changed. Notes for the next plans:

- Any change to a ledger line needs a new `LEDGER_PINS` element in the same commit; the second element's count is 86.
- Later plans compare `MUTANT` and `FIRST-FAILURE` lines to 15-MUTANT-BASELINE.txt with `grep -E '^(MUTANT|FIRST-FAILURE) '` against `ctest.xml` and `diff`.
- The throughput baseline commit is `b66c819`; the host was loaded, so read A/B ratios against the A/A spread above.
- Full checks must set `DREAMBLAST_BUILD_DIR` to a `build-p15*` directory; nothing was run in an existing `build-phase*` or `build-p14*` directory after step zero, and the native lane and toolchain bootstrap were not run.

## Self-Check: PASSED

- All created and modified files exist (checked with `[ -f ]`); `build-keep-v04/` exists and is ignored.
- All nine task commits (`7114378`, `50265cd`, `864f9b7`, `523b233`, `a2386c5`, `77dd419`, `dd05689`, `b66c819`, `cfc45e7`) are ancestors of HEAD; `check evaluation-scope --plan 15-01 --commits-only` resolved with commits on this branch.
- Acceptance criteria of all three tasks re-run and passing; plan verification (portable check in `build-p15-portable`) passed after the last commit; the mutant lines equal 15-MUTANT-BASELINE.txt.

---
*Phase: 15-third-party-judge*
*Completed: 2026-12-01*
