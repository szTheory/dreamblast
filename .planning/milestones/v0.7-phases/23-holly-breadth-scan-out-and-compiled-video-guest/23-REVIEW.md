---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
reviewed: 2026-12-05T00:00:00Z
depth: standard
files_reviewed: 24
files_reviewed_list:
  - src/db_holly.c
  - src/dreamblast.c
  - src/db_cpu.c
  - src/db_internal.h
  - include/dreamblast/dreamblast.h
  - tests/test_holly_state.c
  - tests/test_holly_probe.c
  - tests/test_holly_metadata.py
  - tests/test_holly_mutation_lane.py
  - tests/mutation_lane.py
  - tools/verification.py
  - tools/video_guest.py
  - tests/fixtures/sh4/compiled_video.c
  - tests/fixtures/sh4/compiled_video.ld
  - tests/fixtures/sh4/compiled_video.json
  - tests/fixtures/sh4/holly_mutants.json
  - tests/fixtures/sh4/video_literals.json
  - tests/consumer/video.c
  - tests/test_package.py
  - tests/test_video_guest.py
  - tools/check_host.py
  - tools/check_interactive_host.py
  - tools/check_paced_host.py
  - tools/macos/SceneHost.m
findings:
  critical: 0
  warning: 3
  info: 1
  total: 4
  necessity: 1
status: issues_found
---

# Phase 23: Code Review Report

**Reviewed:** 2026-12-05
**Depth:** standard (cross-file reading)
**Files Reviewed:** 24
**Status:** issues_found

## Summary

The Core change is small and checks out. In `holly_write` and `write_bus`, each of the three new refusals returns before any state changes. In `spg_accept`, `vcount == 524U` and the `<=` line bounds have no off-by-one. `db_copy_framebuffer` is correct on every point I checked:

- The `SIZE - addr` subtraction cannot underflow because `addr > SIZE` is rejected first.
- The 614,400-byte VGA row fits exactly at 0x76A000.
- Alignment and capacity are checked before `memcpy`, so a refused copy leaves the buffer untouched.
- The scene profile searches only row 0.
- The header additions are additive and consistent with the copy code (`DB_FRAME_MAX_BYTES` = 640x480x2, `RGB555_LE` = 2).
- The macOS host still pins `RGB565_LE` and `DB_FRAME_BYTES`.
- No floating-point tokens appear in the Core files.

I ran the retained `video-consumer` in the background against the admitted image. It passes in about 1.1 s and the bisection cost is not a timeout risk. No planning ids, private paths, credentials or accuracy claims appear in the public text, with one exception: the frame-rate figures in `video_literals.json` (WR-02).

The consumer's timer cross-check really is independent of the declared 27/200 ratio. Its only inputs are the divisor 16 and the admitted straight-line distances, and it requires equality. The findings are test-evidence gaps and one public-text rule violation.

## Warnings

### WR-01: The exact timer-equality check has no negative control (exit 85 is never exercised)

**File:** `tools/video_guest.py:28` (CONTROLS), `tests/consumer/video.c:155-159` (the equality), `tests/required-controls.json`
**Issue:** `video.c` documents and returns `TIMER_MISMATCH` (85) for the stored counter differing from `0xFFFFFFFF - floor((load - anchor)/divisor)`. It also returns 85 for a counter that does not move downward. The control list holds only four modes:
- wrong-value (81)
- unsupported-profile (82)
- no-tick (83)
- wrong-band (84)

No control, in either lane, shows that a counter one count off, or a wrong divisor, is rejected with exit 85. The summary line `controls=N/8` counts only those four modes across two lanes. `validate_report` recomputes the relation in Python, but that only re-checks a report the consumer already passed. The headline claim ("exact equality") is therefore backed only by passing runs. The consumer's equality branch could be weakened to a tolerance, or removed, and every lane and control would stay green.
**Fix:** Add a fifth mode, for example `wrong-divisor`, that passes divisor 4 instead of 16 (or a `counter-off-by-one` mode). Expect exit 85 and a stderr prefix of `timer_mismatch:`. Add it to `CONTROLS`, bump the `/8` count to `/10`, and add the two `CONTROL video {installed,relocated}-wrong-divisor reason=timer_mismatch exit=85` lines to `tests/required-controls.json`. Note that `consumer_args(data)` already takes the divisor from `t['divisor']`, so the mode can substitute a value.

### WR-02: A frame-rate window (59.5 / 60.5) sits in a public fixture

**File:** `tests/fixtures/sh4/video_literals.json:19-24` (and the arithmetic check in `tools/video_guest.py:107-112`)
**Issue:** The band derivation is `"divisor_window": [59.5, 60.5]`, with `"floor(200000000 / 60.5)"` and `"ceil(200000000 / 59.5)"`. These are frame-rate figures, and the project rule is that public fixtures carry no frame-rate figure. The same figures are baked into `timing()`, which recomputes the band from them.
**Fix:** Derive the band from the declared schedule instead. The schedule is 858 x 525 pixel clocks, which the fixture already declares. Express the band as a nominal retired-instructions-per-frame count (3,336,667) with a stated percentage tolerance, and put those fields in `derivation`. Rename `divisor_window` to a non-rate name, then update `timing()` and `longer_band()`. The `625/525` scaling in `longer_band` already works in line counts.

### WR-03: No test shows that a display-control rewrite with bit 23 unchanged is accepted while the SPG runs

**File:** `src/dreamblast.c:818`, `tests/test_holly_state.c:1088`, `tests/fixtures/sh4/holly_mutants.json` (`clock-change-accepted`)
**Issue:** The only row that exercises the running-state guard is `clock-bit-cleared-running`, a refusal. The single mutant for the guard replaces the whole XOR test with `0U != 0U`. Nothing pins the other side of the boundary: a running guest rewriting FB_R_CTRL in other bits (for example `0x00800005` to `0x00800001`, or the same value) must still complete. A mutant such as `((value ^ cfg) & 0x00800000) != 0U` becoming `(value ^ cfg) != 0U` would survive every group. It would refuse any mid-run mode change, and no guest here rewrites the word after the LOAD.
**Fix:** Add stop-table rows `clock-bit-kept-running` and `clock-word-rewritten-running`. Each runs a LOAD and then an FB_R_CTRL store that keeps bit 23. The expected stop is `DB_STOP_BUDGET` with the new value readable. Add a mutant `clock-change-any-bit` (replace `& UINT32_C(0x00800000)` with nothing in that expression) killed by the new row.

## Info

### IN-01: `h->running == 0U` in the SPG_LOAD clock refusal cannot change the outcome

**File:** `src/db_holly.c:81`
**Category:** necessity
**Issue:** `running` becomes 1 only through an accepted first LOAD, which requires `pvr_fb_cfg_1` bit 23 set. The new `write_bus` guard (`src/dreamblast.c:818`) refuses any bit-23 change while `running` is set. A reset clears both `running` (via the Holly memset) and `pvr_fb_cfg_1` (`src/dreamblast.c:189`). Whenever `running != 0`, bit 23 is therefore set and `(cfg & 0x00800000) == 0U` is false. The `running == 0U` conjunct is redundant and no mutant covers it. This is a warning only if the mutant table is meant to cover every guard, and Info otherwise.
**Fix:** Drop the conjunct, giving `if (index == 7 && (machine->pvr_fb_cfg_1 & UINT32_C(0x00800000)) == 0U) return 0;`. With that, `spg_accept` still handles the running case. Alternatively, keep it and add a comment that it is defense in depth.

---

_Reviewed: 2026-12-05_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
