---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
plan: "10"
subsystem: video-guest
tags: [tmu0, holly, compiled-guest, consumer, video]
requirements: [VID-02]
status: complete
commits: 4
plan_head_before: ccc88dee558773a79a358cd9b414f4855eddca42
plan_head_after: db11847c09cc724c9777fc9b683aa13756b51880
actuals:
  tokens: 60000
  tasks: 3
  commits: 4
key-files:
  created:
    - tests/fixtures/sh4/compiled_video.c
    - tests/fixtures/sh4/compiled_video.ld
    - tests/fixtures/sh4/compiled_video.json
    - tools/video_guest.py
    - tests/consumer/video.c
  modified:
    - tests/test_holly_state.c
    - tests/fixtures/sh4/holly.json
    - tests/fixtures/sh4/holly_asymmetry.json
    - tests/consumer/CMakeLists.txt
    - CMakeLists.txt
    - tests/test_package.py
decisions:
  - "TMU0 reload [UNK] settled: the Core accepts the 0xFFFFFFFF reload and counter write; the counter equation is exact at three entries and the TPSC 1 control fails."
  - "The video guest handler avoids opcodes the video profile does not decode (shll2, bt.s, compares); admission now refuses any such opcode in the handler, entry or vector."
---

# Phase 23 Plan 10: Original compiled video guest Summary

An original C guest runs in the video profile under a hand-built level-6 handler, and a public-SDK consumer checks its frame pixel by pixel, installed and relocated. The Core is unchanged (`git diff ccc88de -- src include` is empty).

## TMU0 reload finding

A hand-assembled video-timer group (68 setup words, 24 handler words) starts TMU0 with reload and counter 0xFFFFFFFF, TCR0 0 and TSTR 1. The Core accepts it. The TCNT0 value read at each of three interrupt entries equals `0xFFFFFFFF - floor((index - (TSTR store + 1)) / 16)` exactly. The same model at a divisor of 64 fails, so the control proves the divisor is observed. The reload is not refused, so the plan did not stop. Claim wording: agrees with community-grade sources sharing a reverse-engineering lineage plus the Renesas manual; no hardware measurement.

## What was built

- Task 1: `video-timer` group in `tests/test_holly_state.c`, with word arrays digested in `holly.json` and sentinel/load rows in `holly_asymmetry.json` (7a5dd2b).
- Task 2: `compiled_video.c`, a linker script byte-identical to the paced one, a fixture manifest, and `tools/video_guest.py` build/admit with pinned straight-line distances (tstr store index 37, store to marker 1, vector to handler 3, handler to TCNT load 1, TCNT load to store 5) (2111415).
- Task 3: `tests/consumer/video.c` with a C pixel model of the 8-tile bar (three frames, tiles 0 and 1 green, 2 to 7 red, zero outside the bar), exit codes 81 to 85, wired into `test_package.py` and the full CMake tier; installed and relocated lanes produce identical frames (db11847).

## Measured results

- `python3 -I tools/video_guest.py verify-positive --core-build build-p23` passes both lanes; lane frames identical.
- Full portable ctest in `build-p23` (Release): 51 of 51 passed.
- Image 1552 bytes; no `src/` or `include/` edit after the base commit; core stays 2,956 lines.

## Deviations from Plan

**1. [Rule 1 - Bug] Handler used opcodes the Core does not decode.** Found during Task 3: the live run stopped with unsupported opcode 0x4008 (shll2), then 0x644b (neg) and bt.s. Fix: slot pointer kept in memory, per-tile colours staged in a small table, row count in memory, `no-delayed-branch`, so the handler uses only R0-R7 and decoded forms. Added a `SUPPORTED` opcode check to admission (new gap closed). Files: `compiled_video.c`, `compiled_video.json`, `video_guest.py`. Commit db11847.

**2. [Scope] `tests/consumer/video.c` committed with Task 2** (the fixture pins its hash). `holly_literals.json` was not modified.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

Commits 7a5dd2b, 2111415, db11847 exist; the SUMMARY's files exist.
