---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
plan: "03"
subsystem: verification
status: complete
tags: [holly, spg, stop-table, refusals, mutants, clock-bit]
requires:
  - phase: 23-01
    provides: stop table, mutant table, asymmetry data, fresh-context review with findings F1-F7
  - phase: 23-02
    provides: clock prologue and the recorded scratch refusal patch
provides:
  - stops and profiles groups driven by C row tables that a metadata check compares with the stop table
  - case id in every failure line (FAIL group=<g> case=<id>)
  - three Core refusals (vcount 524, clock bit clear at SPG_LOAD, clock bit change while the SPG runs), each after its own red commit
  - six refusal-logic mutants, pending marks for mutants whose case is not in the suite, and a lint for both
affects: [23-04, 23-05, 23-06]
actuals:
  tokens: 12900
  tasks: 3
  commits: 6
plan_head_before: 99ab3a0f587efecfc8e30b9622326f7bdc49ab61
plan_head_after: 94ad6563e9db78c881fa12f4d3753a2355c1ae72
key-files:
  modified:
    - src/db_holly.c
    - src/dreamblast.c
    - docs/verification.md
    - tests/test_holly_state.c
    - tests/test_holly_metadata.py
    - tests/fixtures/sh4/holly.json
    - tests/fixtures/sh4/holly_asymmetry.json
    - tests/fixtures/sh4/holly_stops.json
    - tests/fixtures/sh4/holly_mutants.json
key-decisions:
  - "The ISTEXT and ISTERR sources are the sources of those two words: no modelled source can set them, so their bits never read set; stores stay accepted and ignored (recorded in the stop table note)."
  - "A CLOCKED stops row retires the clock prologue first; only load-clock-never-written (UNCLOCKED) and the profile rows run without it; istnrm-other-bits (LATCHED) starts the pair-A schedule, spins past both vblank events and ends with an ISTNRM load."
  - "The F2 and F3 asymmetry exemptions (iml-values-distinct, sentinel-non-uniform) stay with their recorded reasons; arrays without sentinel slots carry none by design (sentence added to the asymmetry note)."
requirements-completed: []
metrics:
  duration: not recorded (start time was not captured)
  completed: 2026-12-05
---

# Phase 23 Plan 03: Stop table in the test groups and the three clock-class refusals Summary

Every row of the stop table (49 rows: 43 in the stops group, 6 in the profiles group) is now exercised by a group that prints ` case=<id> ` on failure, and the Core refuses an SPG_LOAD outside the progressive class (vcount not 524), an SPG_LOAD while FB_R_CTRL bit 23 is clear, and an FB_R_CTRL write that changes bit 23 while the SPG runs, each as its own commit after its red commit.

## Results

Rows: the two C row tables are `stops_rows` (video profile, 43 rows) and `profiles_rows` (scene, program and diagnostic, two rows each); the metadata check `stops-table` reports `rows=49 suite_rows=49`.

| Commit | Subject | What it holds |
|---|---|---|
| bc10b4f | test(23-03): stops red pal-load-vcount-624 | case id in CHECK failures; stops group with the four-slot stops guest; rows pal-load-vcount-624 and load-vcount-523; digest and sentinel row of `suite_stops_words` |
| 1a2677d | fix(23-03): refuse SPG_LOAD outside the progressive 640x480 class | one condition in spg_accept (`vcount == 524U &&`) |
| a87ef47 | test(23-03): stops red clock rows | all other stop rows, profiles group, diagnostic-profile guest, stop-table lint and C-table comparison |
| c2cfd15 | fix(23-03): refuse SPG_LOAD while the 27 MHz clock bit is clear | the recorded scratch patch line in holly_write |
| 63bf513 | fix(23-03): refuse a clock bit change while the SPG runs | PVR arm of write_bus, before any mutation |
| 94ad656 | test(23-03): refusal mutants, pending marks and the suite case lint | mutant table, lint, status-write row value |

Red FAIL lines (path shortened; the harness prints the build path):

- Task 1 red, current Core: `FAIL group=stops case=pal-load-vcount-624 tests/test_holly_state.c:1129: result.stop == row->stop`
- Task 2 red (all other groups green, profiles 136 checks green): `FAIL group=stops case=load-clock-never-written tests/test_holly_state.c:1231: result.stop == row->stop`. Three rows are red, not two: the plan named load-clock-bit-clear and clock-bit-cleared-running; load-clock-never-written was added by the orchestrator decision on finding F4. After the first clock Core commit the first failure moved to `case=clock-bit-cleared-running`, and after the second all groups pass.

Green runs at the end (Release build-p23, background): all 18 groups pass (stops 1,086 checks, profiles 136); `ctest -R "holly|scene_framebuffer|timer_state|api"` passes 6 of 6; `--group provenance`, `test_holly_model.py` and `test_core_bound.py` pass; the whole suite also passes built with ASan and UBSan (`-fno-sanitize-recover=undefined`). Ordering checks over `git log --reverse 367520f..HEAD` pass for the vcount refusal and for both clock refusals.

## Core diff and line record

- spg_accept: `return vcount == 524U && ...` (one condition; the comment line updated). Total unchanged at 2,938 (lines edited in place), so the bound sentence needed no change at that commit.
- holly_write: one added line, identical byte for byte to the `+` line of the patch in 23-02-MIGRATION-RECORD.md and with identical context lines (only the hunk header and index line differ). Total 2,939; docs sentence set to 2,939.
- write_bus PVR arm: four lines and one comment line (`pvr_index == 0`, `holly.running`, bit 23 of `value ^ pvr_fb_cfg_1`, unsupported stop, return 0, before `set_pvr_value` and before `source_revision` changes). Total 2,944; docs sentence set to 2,944.
- **Live Core total after this plan: 2,944 lines in src and include**; stage limit p23-stops is 3,010 (66 lines of headroom). p23-stops itself is recorded by 23-04 after its clock-mask edit.
- No retiming, address-range refusal or accept widening was added; the header is untouched.

## Mutants and review findings

- F4 rows added (10): iml2-bit5, iml4-bit5, istnrm-unaligned-load, spg-status-byte-store, spg-load-half-load, iml6-half-store, spg-vint-unaligned-load, spg-control-load, load-clock-never-written, load-vcount-523; plus load-line-equal-vcount-accepted (the in-line-equals-vcount boundary, needed to kill the `<=` mutant). STOP_REQUIRED and the unaligned-row set in the lint were extended; refusing rows at a PVR word now resolve as value refusals.
- F5 mutants added (existing-code, anchors exact-once, each killed in a scratch Core by its pinned group and case, first failing row checked): status-write-accepted (status-write), iml-mask-weakened (iml6-bit5), stray-bits-check-dropped (stray-load-bits), line-bound-weakened (load-line-equal-vcount-accepted), program-profile-holly-window (program-istnrm-store), diagnostic-profile-holly-window (diagnostic-istnrm-store). Re-checked: retime-accepted (different-load-running) and old-profile-holly-window (scene-istnrm-store). The retained count is 31 (it was 25); EXPECTED_RETAINED in the lint is 31, which is above the suggested "22-25 plus".
- The three pending stop mutants carry their anchors now (pal-vcount-accepted `vcount == 524U && ` to `1U && `; clock-bit-ignored the bit-23 test in holly_write to `0U != 0U`; clock-change-accepted the bit-23 difference test in write_bus to `0U != 0U`) and are killed by pal-load-vcount-624, load-clock-never-written and clock-bit-cleared-running in a scratch Core. They stay pending-core so plan 23-04 flips them to existing-code through its lane skeleton; clock-bit-ignored was repinned from case load-clock-bit-clear to load-clock-never-written (first failing row).
- F1/F7: ceil-plus-25, reset-keeps-holly and tmu-first-fire-dropped are pending-core (their cases col859-out26-before, reset-mid-frame and coincide-tmu-higher are not in the suite) with new labels `rounding-case` and `determinism`; the lint now rejects an existing-code mutant whose case id is not a quoted string in the suite (control added; mutant controls 8 to 9, stop controls 5 to 6).
- F2/F3: exemptions kept (iml-values-distinct for the three IML rows, sentinel-non-uniform for suite_ack_words), reasons unchanged.
- F6: the stop table note now says `function` names the deciding refusal and the stop code itself is set in the Holly arm of write_bus or the load and store arms of db_run.

## Deviations from Plan

**1. [Rule 2 - missing coverage] Orchestrator additions to the rows and mutants** - found in the 23-01 review; added ten stop rows, one boundary accepted row and six mutants as listed above. Commits a87ef47, 94ad656.

**2. [Rule 1 - weak row] stray-load-bits and status-write values repinned** - Found during: mutant validation. The pinned stray-load-bits value 0x040C0359 held a vcount of 12, so the line check refused it even with the field-bit check removed; the row now stores 0x060C0359 (bit 26 on top of the VGA fields). The status-write row stored 0, which the new vcount rule refuses by itself, so a mutant accepting register 8 survived; the row now stores 0x020C0359, which only the register 8 refusal stops. Commits a87ef47 and 94ad656.

**3. [Rule 3 - blocking] The diagnostic profile decodes no PC-relative literal** - the four-slot stops guest cannot run there. Added `suite_diagnostic_words` (14 halfwords, built from the original forms through r0 = mailbox) with its digest and sentinel row; the C row runner has a separate path for the diagnostic profile rows. Commit a87ef47.

**4. Plan said one store guest and one load guest** - one four-slot guest holds both (the loader patches the access instruction to the byte, word or load form, and unused slots to NOPs), which also carries the multi-step rows; load slots preload r7 with a sentinel so a load that returned zero is told from one that did not run.

**5. Plan annotations that did not match what was observed** - the Task 2 `profiles` verify is annotated `[HEAD=error:1]`; before the task the group did not exist and the suite returned exit 2 (unknown group). The first Task 3 verify (`cmake --build build-p23 && build-p23/db-holly-state`) is annotated `[HEAD=0]`; at the plan's own HEAD (after the red clock-rows commit) the suite exits 1 by design. The Task 1 docs-sentence step was a no-op (total unchanged at 2,938).

**Total deviations:** 5 (two auto-fixed rows, one blocking profile guest, two notes). **Impact:** none on the Core, which carries exactly the three planned refusals.

## Authentication Gates

None.

## Known Stubs

None.

## Threat Flags

None beyond the plan's register: T-23-06, T-23-07 and T-23-08 are mitigated (the clock change is refused before mutation and before source_revision moves, each refusal row compares snapshot, RAM and VRAM and refuses again).

## Next Phase Readiness

Next actor: plan 23-04 (clock-masked 320x240 copy, p23-stops record with `--live`, lane skeleton). It should flip pal-vcount-accepted, clock-bit-ignored and clock-change-accepted to existing-code (anchors are in the table and verified), and decide whether 31 retained mutants fit its lane-time budget. Requirement ids HOLLY-03, SPG-02 and VID-03 are shared with later plans and are not marked complete here.

## Self-Check: PASSED

All nine modified files exist; commits bc10b4f, 1a2677d, a87ef47, c2cfd15, 63bf513 and 94ad656 are ancestors of HEAD; measured `git rev-list --count 99ab3a0..HEAD` is 6 before this summary.
