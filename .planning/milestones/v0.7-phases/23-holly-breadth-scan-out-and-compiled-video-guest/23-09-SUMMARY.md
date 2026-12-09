---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
plan: "09"
subsystem: core
tags: [scan-out, video-profile, rgb555, frame-rows, mutation-lane]
status: complete

requires:
  - phase: 23-holly-breadth-scan-out-and-compiled-video-guest
    provides: 23-08 API revision 7 (RGB555 format, max-frame constant, video profile id) and the keep decision
provides:
  - named frame row table in db_copy_framebuffer (320x240 RGB565 row, 640x480 RGB555 row)
  - independent test-side decoder with cross controls and the scene refusal of the VGA tuple
  - format-flip and scene-accepts-vga lane rows activated (31 of 31 killed)
  - p23-scanout record WITHIN total=2956 limit=3150
affects: [23-10, 23-11, 23-12]

key-files:
  modified:
    - src/dreamblast.c
    - tests/test_holly_state.c
    - tests/fixtures/sh4/holly_literals.json
    - tests/fixtures/sh4/holly_mutants.json
    - tests/test_holly_metadata.py
    - tests/test_holly_mutation_lane.py
    - tests/required-controls.json
    - tools/verification.py
    - README.md
    - docs/verification.md
    - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-LINE-CHECKS.md

key-decisions:
  - "Keep branch: the VGA row ships. Rows are matched on (FB_R_CTRL with bit 23 masked, FB_W_CTRL, FB_R_SIZE); the scene profile searches only the first row, so its tuple check is unchanged."
  - "FB_W_CTRL 0x8 for the 640x480 row and the K bit copy are declared, not sourced, and stay declared."
  - "SOF1 for the VGA copy cases stays at its reset value 0: the stops guest holds four access slots, so the 640x480 control word comes from the clock prologue literal (a new STOP_VGA_CTRL mode) rather than from a fifth store."

requirements-completed: []
requirements-note: "VID-01 and VID-03 are shared with later plans of the phase and are not marked complete here."

commits: 5
plan_head_before: 24784193dd3b70dd50125b74277d38cc0826950d
plan_head_after: 198738314929eb43bcddb2cdf83dfbf5128ca967
actuals:
  tokens: 36000
  tasks: 3
  commits: 5
duration: ~1 h
completed: 2026-12-05
---

# Phase 23 Plan 09: Named frame rows and the 640x480 RGB555 copy Summary

The video profile now copies either a 320x240 RGB565 or a 640x480 RGB555 framebuffer, chosen from a static table of named rows, with the format reported and bounds and capacity taken from the selected row.

## What was built

- **Core** (`src/dreamblast.c`): a `frame_rows` table (control with clock bit masked, write control, size word, width, height, bytes, format). The 640x480 row is control 0x1, write control 0x8 (declared), size 0x00177D3F (derived by the formula that gives 0x0013BC9F), bytes `DB_FRAME_MAX_BYTES`, format `DB_PIXEL_FORMAT_RGB555_LE`. The row search is limited to the first row for the scene profile, so its exact tuple check is unchanged. SOF1 alignment, VRAM bounds and capacity use the selected row's bytes; the K bit is copied, not interpreted.
- **Evidence** (`tests/test_holly_state.c`): group scanout holds 14 cases: rgb565-clocked-copy, rgb565-decode, vga-decode, vga-copy, vga-last-fit, cross-565-vga-size, cross-555-qvga-size, format-bits-2, format-bits-3, sof1-unaligned, sof1-beyond-vram, capacity-short, scene-clocked-refused, scene-refuses-vga. The decoder is written in the test; it reads 0x1234, 0x07E0, 0x03E0 and 0xF800 at rows 1 and 2 with different columns and compares hand-written channel literals for the reported format (0x07E0 is green 63 in RGB565 and red 1, green 31 in RGB555). Refused copies check the status and that every byte of a 0xA5-filled buffer is unchanged.
- **Literals**: four rows (scanout-vga-fb-r-ctrl-low community-1 from the public video example write order, scanout-vga-fb-r-size and scanout-vga-fb-w-ctrl and scanout-rgb555-k-bit declared) and the required-row list updated.
- **Lane**: format-flip (anchor on the 640x480 row format) is killed by vga-decode; scene-accepts-vga (row search limit) is killed by scene-refuses-vga; both repinned from pending-core to existing-code. clock-mask-dropped anchor repinned to the local that now holds the masked word. EXPECTED_MUTANTS 31, EXPECTED_PENDING 0.
- **Public text**: README video-profile paragraph states the copy as a memory observation, not a timed frame, with no frame rate or accuracy claim; docs bound sentence states 2,956.

## Measured results

| Check | Result |
|-------|--------|
| group scanout | pass (14 cases) |
| full mutation lane | `PASS: holly_mutation_lane baseline=pass killed=31/31 self-controls=8/8` |
| `--only format-flip,scene-accepts-vga` | killed=2/2 |
| full portable ctest, Release (build-p23) | 51 of 51 passed, 38.5 s |
| Holly encoding crosscheck (build-phase9) | pass, 27 guests, 1088 words (no new guest array was added) |
| evidence contract, core bound, scene qualification | pass |

p23-scanout line record: `LINE CHECK p23-scanout: WITHIN total=2956 limit=3150` (validated with `--live`). The Core grew by 9 lines from 2,947 against a drafted projection of 2,962; the headroom to 3,150 is 194 lines.

Red-first ordering: `test(23-09): scanout red vga-copy` (ebdb899) precedes `fix(23-09): select the video-profile frame from named rows` (fd15b5f) in `git log 367520f..HEAD`. The red run failed at the first `db_copy_framebuffer` check of vga-copy.

## Commits

- ebdb899 test(23-09): scanout red vga-copy
- fd15b5f fix(23-09): select the video-profile frame from named rows
- 653783c test(23-09): independent decoder, cross controls and the two scan-out mutants
- 3aa0700 docs(23-09): video profile copy sentence and the ledger pin for the killed scan-out lines
- 1987383 docs(23-09): record p23-scanout within the limit

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] VGA control word through the clock prologue, not a slot store**
- **Found during:** Task 1
- **Issue:** The stops guest has four access slots; the plan's vga-copy sequence (FB_R_CTRL, FB_W_CTRL, FB_R_SIZE, SOF1 and two pixel stores) needs six.
- **Fix:** A new row mode STOP_VGA_CTRL patches the prologue's display control literal to 0x00800001 (the prologue writes it first, as the video example does); SOF1 stays at its reset value 0. No guest array changed, so the assembler crosscheck found nothing new to cover.
- **Files modified:** tests/test_holly_state.c
- **Commit:** ebdb899

**2. [Rule 1 - Bug] Mutant anchor and case repins**
- **Found during:** Task 1 and Task 2
- **Issue:** The clock-mask-dropped anchor no longer existed after the table edit (provenance failed). The plan's format-flip case name rgb565-decode only decodes the 320x240 row, which that mutant does not change; and vga-copy runs the format check first.
- **Fix:** Repinned the anchor (in the Core commit so no commit leaves provenance red); format-flip is pinned to vga-decode, which runs before vga-copy, as the plan's must-haves require.
- **Commit:** fd15b5f, 653783c

**3. [Rule 3 - Blocking] Control ledger pin**
- **Found during:** Task 3
- **Issue:** Changing the two ledger lines (PENDING to MUTANT) and the lane total changed tests/required-controls.json, which the evidence contract pins by digest; the evidence suite failed at 653783c.
- **Fix:** Appended a pin element in tools/verification.py (same entry count, 597). The evidence contract failed at 653783c and is green from 3aa0700.
- **Commit:** 3aa0700

**4. Plan numbers outdated.** The plan text says EXPECTED_MUTANTS 25; the lane holds 29 existing plus these 2, so the value is 31. No required-suites or tier count moved (no suite added).

## Plan verify annotations

All `[HEAD=...]` annotations matched what was observed except: the evidence contract and ledger checks the plan did not list (control ledger pin) failed on the middle commit and are green at the final commit.

## Known Stubs

None.

## Threat Flags

None. T-23-25 mitigated: bounds and capacity come from the selected row before the copy; sof1-beyond-vram, vga-last-fit (exact fit succeeds) and capacity-short cover them; the sanitizer run belongs to the final plan. T-23-26 mitigated: independent decoder and the format-flip mutant.

## Self-Check: PASSED

- src/dreamblast.c frame_rows present; tests/test_holly_state.c group scanout present
- Commits ebdb899, fd15b5f, 653783c, 3aa0700, 1987383 are ancestors of HEAD
