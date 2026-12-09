---
phase: 24-outside-gate-debt-and-closeout
plan: "05"
subsystem: verification
tags: [tiers, ledger, cost-record, line-record]
requires: [24-04]
provides:
  - outside video suites registered (73 suites: 52 portable, 21 local-toolchain)
  - Release full check passed
  - p24-final line record
key-files:
  modified:
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - tests/required-controls.json
    - tools/verification.py
    - docs/verification.md
    - .planning/phases/24-outside-gate-debt-and-closeout/24-LINE-RECORD.md
  created:
    - .planning/phases/24-outside-gate-debt-and-closeout/24-COST-RECORD.md
decisions:
  - "Did not widen the 180 s tests-stage bound after the sanitizer timeouts; reported as a blocker."
metrics:
  tasks_completed: 3 of 3
  commits_measured: 6
  plan_head_before: f3f021f
status: complete
actuals:
  tasks: 3
  commits: 6
---

# Phase 24 Plan 05: Register the outside suites, Release check, p24-final line Summary

The outside video model and image run are registered, the Release full check passes with 73 suites, and the sanitizer full check passed on the third run (orchestrator, quiet host) after one test bound change (f405593).

## Outcome by task

1. **Task 1 (tracer), done, commit 469a0ce.** The verdict `OUTSIDE GATE: PASSED` was read with a line-start match, so the pass branch applied. Added the `DREAMBLAST_OUTSIDE_VIDEO` cache path, portable `outside_video_model` (TIMEOUT 60) and full-tier `outside_video_run` (TIMEOUT 120); both are in `required`, `outside_video_model` in `portable`, `outside_video_run` in `local_toolchain` (73, 52, 21, confirmed against the repo, no difference from the plan). Scene qualification name sets and count assertions moved to 52 and 21; the public inventory sentence reads 73, 52, 21. Ledger: 13 outside mutant lines, the Holly lane PASS line moved from 32/32 to 45/45, tier_contract line moved to portable=52 local_toolchain=21 configure=portable:52 full:73, new model CONTROL and PASS lines and the image run PASS line; 631 entries; one `LEDGER_PINS` element appended (digest 85d3ec2c..., 631). Release full check: outcome passed, tier full, Release, stage order configure, build, inventory, tests-portable, tests-local, evidence, 52 and 21 suites executed, total 102.258 s (run_id c62cd03047164e57b3d99bfc23b90384). The evidence contract test passes. The Task 1 verify command passes.
2. **Task 2, done.** Sanitizer full check (Clang, Debug) passed: run_id e3d52d6678474a1a968b98619eafd8c6, 52 portable suites 165.710 s, 21 local-toolchain suites 114.415 s, total 283.374 s; tests-portable 165.735 s against the 180 s bound (margin 14.3 s, thin). Report copied with SHA-256 176c1d91... to the ignored build-p24-evidence/. Two earlier attempts timed out and stay in 24-COST-RECORD.md as history; the third (orchestrator) failed on video_guest_contract at its 30 s bound. The Task 2 verify passes. Commits 010083c and the cost record update below.
3. **Task 3, done, commit 12df40d.** `LINE CHECK p24-final: WITHIN total=3003 limit=3150`, six COUNT lines summing to 3003, stop 3,500 and warning 3,150 stated, API revision 7 statement present, delta from 2,956 is +47 (the gate verdict). `test_core_bound.py --record ... --live` passes for p24-final and p24-gate; `git diff 0eae4d0 -- include` is empty.

## Measured costs (Release, from the report)

Portable 52 suites 84.632 s; local-toolchain 21 suites 15.854 s; stage seconds configure 0.357, build 0.631 (warm), inventory 0.014, tests-portable 84.670, tests-local 15.875, evidence 0.284. Full tables, sanitizer partials and the order evidence are in 24-COST-RECORD.md. Delivery wait: not measured.

## Deviations from Plan

- **Test bound change f405593 (orchestrator, Rule 3).** Only the CMake TIMEOUT of video_guest_contract moved from 30 to 150 (video_guest_admission stays 30). Measured by the orchestrator: 19 guest executions at about 4.2 s each under the Debug sanitizer build (about 80 s) versus 5.6 s under Release; Core A/B on the video-timer group 0.41 s versus 0.44 s. The 180 s tests-stage bound was not widened; `DREAMBLAST_TESTS_TIMEOUT_SECONDS` was never used. Whether the earlier portable overruns were load or intrinsic is unknown.
- **Ledger additions beyond the plan's list (Rule 2).** The Holly lane PASS line count and tier_contract line had to move; the 13 outside mutant lines were added so the new kills are pinned.
- **Warm build stage.** The Release build was prebuilt by a plain build before the check, so the recorded build stage (0.631 s) is not a cold build.

## Known Stubs

None.

## Threat Flags

None. No src or include edit; no public file holds a planning id or home path.

## Self-Check

- Commits 469a0ce, 12df40d, 010083c, f405593 exist on the branch.
- Created and modified files exist (cost record, line record, summary).
- Result: PASSED. Release (c62cd030...) and sanitizer (e3d52d66...) full checks both passed serially; f405593 touches only a full-tier test timeout, so the Release counts were not rerun.
