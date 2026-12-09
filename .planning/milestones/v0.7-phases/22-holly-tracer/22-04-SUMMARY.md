---
phase: 22-holly-tracer
plan: "04"
subsystem: testing
tags: [holly, research-record, outside-program, register-writes]
requires:
  - phase: 22-holly-tracer
    provides: stop rule gate PASSED (22-03)
provides:
  - ordered register-write log of the public-domain video example, status LOGGED
affects: [22-05, 24]
actuals:
  tokens: 9000
  tasks: 2
  commits: 1
plan_head_before: db25fc4a00e300c9787b21adc3ee9f227244067c
plan_head_after: 68794d46f33387057f4d9362e4733ca2c8337598
key-files:
  created:
    - .planning/phases/22-holly-tracer/22-04-VIDEO-S-WRITE-LOG.md
key-decisions:
  - "Task commit covers both tasks because they write one record file."
requirements-completed: []
status: complete
---

# Phase 22 Plan 04: Video example write log Summary

Outcome **LOGGED**: the real public-domain video example, fetched and checked against pinned hashes, assembled offline to the pinned 592-byte image, ran to its own return on a scratch Core copy in 1,251,249 retired instructions and wrote 13 non-RAM stores, none to a Holly interrupt register, SPG_LOAD or SPG_VBLANK_INT.

## Results

- Pins: source (6,466 bytes), rights page, the three rights phrases and the assembled image all matched; binutils 2.47.20260726.
- Display values written once, in order: FB_R_CTRL 0x00800001, FB_R_SIZE 0x00177D3F, FB_R_SOF1 0, FB_R_SOF2 0x500, SPG_CONTROL 0x100, SPG_VBLANK 0x00240204 and neighbours; cache control, cable port and output select each once.
- PREF count 26; 307,207 VRAM stores, all zero (the font table was zero); no unserved read or fetch other than the exit sentinel; no scratch fix was needed, no stop pursued.
- Phase 24 note: the display tuple differs from the single tuple the scene-only observation accepts today.

## Deviations from Plan

None. With a bus installed the Core does not recognise the program exit sentinel as a program return, so the driver treated the fetch of that address as the program's own return (recorded in the log).

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

- Record has 4 pin lines and exactly one STATUS line; no personal path or program locator.
- `git diff --quiet ff992ec -- src include` clean; no file under `build-p22-video/` is tracked; commit 68794d4 is an ancestor of HEAD.
