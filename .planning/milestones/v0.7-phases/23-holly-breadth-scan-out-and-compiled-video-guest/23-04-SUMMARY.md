---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
plan: "04"
subsystem: verification
status: complete
tags: [holly, scan-out, clock-bit, mutation-lane, encoding-crosscheck]
requires:
  - phase: 23-03
    provides: stop table groups, clock refusals, pending mutant marks
provides:
  - video-profile frame copy that masks display control bit 23 (the 27 MHz clock), scene profile unchanged
  - scanout group (rgb565-clocked-copy, scene-clocked-refused) committed red first
  - p23-stops line record WITHIN total=2945 limit=3010
  - tests/test_holly_mutation_lane.py reading the mutant fixture (five-mutant slice killed)
  - holly_encoding_crosscheck local-tier suite over every Holly guest array
affects: [23-05, 23-06]
actuals:
  tokens: 60000
  tasks: 3
  commits: 4
plan_head_before: 8fa8ad5
plan_head_after: 736474c6b3422bafad9df3c3576294142e328c6a
key-files:
  created:
    - tests/test_holly_mutation_lane.py
  modified:
    - src/dreamblast.c
    - tests/test_holly_state.c
    - tests/test_holly_metadata.py
    - tests/fixtures/sh4/holly.json
    - tests/fixtures/sh4/holly_mutants.json
    - tests/required-suites.json
    - tests/required-controls.json
    - tests/test_scene_qualification.py
    - tools/verification.py
    - CMakeLists.txt
    - docs/verification.md
    - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-LINE-CHECKS.md
key-decisions:
  - "The scanout cases reuse the stops guest through a park hook (run_stop_row_hook): the four slots carry FB_W_CTRL, FB_R_SIZE and two long stores holding the four asymmetric halfwords (first two pixels and last two pixels of the frame). FB_R_SOF1 is left at its reset value 0 because the four slots are used."
  - "Notes after a guest word comment moved into a second block comment; the metadata array reader joins both so sentinel slot parsing still sees them."
  - "The crosscheck rewrites the manual spelling @(N,pc) into an address expression from the instruction position; the committed words are never regenerated."
requirements-completed: []
metrics:
  core_lines: 2945
  p23_stops_limit: 3010
---

# Phase 23 Plan 04: Clock-masked copy, p23-stops, lane skeleton and encoding crosscheck Summary

The 320x240 RGB565 frame is readable from a 27 MHz video-profile guest (FB_R_CTRL 0x00800005), the Holly mutation lane exists and kills a five-mutant slice, and the hand-assembled Holly guests are cross-checked by the pinned assembler.

## Tasks and commits

| Task | Commit | Subject |
| ---- | ------ | ------- |
| 1 red | a6c138d | test(23-04): scanout red rgb565-clocked-copy |
| 1 core | 96cfc8d | fix(23-04): mask the clock bit in the video-profile frame check |
| 2 | 1b32704 | test(23-04): p23-stops record and the Holly mutation lane skeleton |
| 3 | 736474c | test(23-04): Holly encoding crosscheck from the hand-written mnemonics |

- Red evidence: `FAIL group=scanout case=rgb565-clocked-copy ... db_copy_framebuffer(...) == DB_OK`, then the hook line. After the Core edit scanout passes (32 checks), the full holly_state suite passes, scene_framebuffer, holly_provenance, core_bound, tier_contract, evidence_contract and scene_qualification_contract pass. The ordering check over `367520f..HEAD` exits 0.
- Core edit: one condition in db_copy_framebuffer, video profile compares the word with bit 23 masked; the scene path keeps the exact tuple (scene-clocked-refused returns DB_UNSUPPORTED with the buffer untouched).

## Measured results

- Line record: `LINE CHECK p23-stops: WITHIN total=2945 limit=3010`, validated with `--live`. Core total 2,945 (one line added by the mask); public sentence in docs/verification.md updated in the Core commit.
- Lane slice (retime-accepted, pal-vcount-accepted, clock-bit-ignored, clock-change-accepted, clock-mask-dropped): 5/5 killed by their pinned group and case, baseline passes, 2/2 self-controls. Measured 0.4 s per mutant (4 workers), 0.8 s wall for the slice, projected full lane of 26 existing-code mutants about 3 s at four workers. The fixture holds 31 retained rows; 26 are existing-code, 5 remain pending-core (not run by the lane).
- Crosscheck: `PASS: holly_encoding_crosscheck guests=20 words=806 controls=3/3 rejected` against the pinned toolchain in build-phase9.
- Inventory: 67 suites, 49 portable, 18 local-toolchain; control ledger pin appended (550 entries).

## Deviations from Plan

**1. [Rule 1 - Bug] Position-dependent displacement spellings in nine mnemonic comments.** The crosscheck found eight `mov.l .+N` comments (suite_const, suite_handler, six in suite_main) whose N assumed an aligned position, and one `bra loop` with no label. Comments corrected (`.+22`, `.+82` and so on, `bra .-4`); every word and digest is unchanged. Found during Task 3; included in the Task 3 commit.

**2. [Plan wording] Scanout guest uses the stops guest, SOF1 not stored.** The plan names a guest that writes SOF1 0; all four slots are used by FB_W_CTRL, FB_R_SIZE and the two halfword-pair stores, so SOF1 keeps its reset value 0 (which equals the plan's value).

**3. [Plan wording] Three crosscheck controls, not two.** A parenthetical-note refusal control was added to the wrong-word and missing-tool controls; the ledger line records controls=3/3.

**4. [Rule 3] p23-stops line did not exist.** 23-LINE-CHECKS.md held only p23-gate; the record verb requires an existing line, so the measured line was appended and then validated with `--live`.

**5. Planted control text.** The planted `planted-crosscheck-deferral-removed` keeps its name; its reason is now `record lacks the local-tier crosscheck entry` and the ledger line was updated in the same commit as the new pin.

## Plan verify annotations

- Task 1 scanout verify `[HEAD=error:1]`: observed exit 1 at the test commit (red) and 0 after the Core commit. Ordering check `[HEAD=error:1]`: matched while the Core commit was absent.
- Task 2 lane verify `[HEAD=error:2]`: before the lane file existed Python exits 2 (file not found), as annotated.
- Task 3 crosscheck verify `[HEAD=error:2]`: before the group existed argparse exits 2, as annotated.
- The guard-mutation clauses of the Task 1 ctest and core_bound verifies were not run as separate planted runs; the lane slice shows clock-mask-dropped is killed by rgb565-clocked-copy.

## Known Stubs

None.

## Threat Flags

None. T-23-09 mitigated (mask only in the video branch, scene-clocked-refused case, unchanged scene suite). T-23-10 mitigated (assembler text from the hand-written comments, wrong-word control).

## Self-Check: PASSED

Created files exist (tests/test_holly_mutation_lane.py, this summary); commits a6c138d, 96cfc8d, 1b32704, 736474c are ancestors of HEAD.
