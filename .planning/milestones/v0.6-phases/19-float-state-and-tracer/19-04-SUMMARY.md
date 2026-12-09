---
phase: 19-float-state-and-tracer
plan: "04"
subsystem: float-guest
tags: [sh4, fpu, binary32, compiled-guest, scene-profile, toolchain]
requires: ["19-02"]
provides:
  - tools/float_guest.py with FLOAT_FLAGS and actions literals, trial-tools, build, admit
  - original C float guest source and linker script, model-derived literals, pinned guest fixture
  - tests/test_float_guest.py provenance (portable) and admission (local toolchain) groups
affects: [19-14, 19-15, 19-16]
tech-stack:
  added: []
  patterns: [separate float flags beside an untouched toolchain lock, scene decode set read from the Core row table with float rows skipped plus pinned float rows]
key-files:
  created:
    - tools/float_guest.py
    - tests/fixtures/sh4/compiled_float.c
    - tests/fixtures/sh4/compiled_float.ld
    - tests/fixtures/sh4/compiled_float.json
    - tests/fixtures/sh4/float_literals.json
    - tests/test_float_guest.py
    - .planning/phases/19-float-state-and-tracer/19-PROBE.md
  modified: []
key-decisions:
  - "rounding_phases = 2: explicit round to nearest then round toward zero, using a plain inline LDS Rm,FPSCR; the one-phase fallback was not needed"
  - "Scene profile kept; the compiler was steered by reshaping the C source, no form list widened"
  - "Later-phase float forms are the explicit LATER_FLOAT list (compare, truncate, convert, divide, ...); the pinned FPUL transfers are this phase's forms and stay allowed"
requirements-completed: [GUEST-01]
duration: 45 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: 1b33769142cd8d2263954fb3ce6e6867a58aa327
plan_head_after: 7fd0f8f2300b5c93f1b2bca281d8623e4a8da084
actuals:
  tokens: 14000
  tasks: 3
  commits: 3
---

# Phase 19 Plan 04: Float guest build and admission Summary

An original C program for single-precision SH-4 builds reproducibly with its own pinned float flags, every reachable code word decodes in the scene profile, and its expected bits and four tile colours come from the independent model.

## What was built

- `tools/float_guest.py`: `FLOAT_FLAGS` (`-m4-single-only`, `-fno-math-errno`, `-ffp-contract=off`, ...) as its own constant. Actions: `literals [--check]`, `trial-tools`, `build`, `admit`. Scratch is `build-phase19` with an ownership marker. The scene decode set is read (never written) from the row table of `src/db_cpu.c` with every `DB_OP_FPU` row skipped, plus the 20 pinned float rows of `float_pins.json`, so it is the same before and after the Core float rows.
- Guest: sets FPSCR to round to nearest, computes add, subtract and multiply of operands read from volatile image data and stores each result at `0x8c030010` onward; sets round toward zero and repeats; draws four 16 by 16 tiles whose colour is the low halfword of a stored result (no float-to-integer conversion); stores the completion word `0xc0170001` at `0x8c030000` last.
- Literals: add `0x3fdc167e + 0x338427df` gives nearest `0x3fdc167f`, toward zero `0x3fdc167e`; product `0x3fe51c2c * 0x3faa96f5` gives nearest `0x4018abcf`, toward zero `0x4018abce`. Tile colours `0x167f`, `0xabcf`, `0x167e`, `0xabce`.
- Image: 368 bytes, sha256 `79e9f4b520a8c5c2d305a8cdbcf50c37d0dd30a63f8014706b7ed8be2582cf18`, two consecutive builds identical. Retired-instruction bound 16384 (static count about 4500, doubled, rounded up).

## Verification results

- `PASS: float literals match the model`
- `PASS: tool identity and attestation unchanged around a float-flag compile` (lock sha256 `f736bfcb...8181`, attestation sha256 `f96c92b4...8ee7`, equal before and after; no bootstrap run)
- `PASS: original float C guest built; bytes=368`, `PASS: float admission`
- `PASS: float_guest provenance controls=8`, `PASS: float_guest admission`; a missing manifest exits 1
- `python3 -I tests/test_evidence_contract.py --group public` green (`GROUP public pass controls=3`)
- `git diff --quiet HEAD -- tools/sh4-toolchain.json tools/compiled_artifact.py tools/compiled_guest.py src include` exits 0

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] FPSCR builtin emitted program-only forms**
- **Found during:** Task 1 trial
- **Issue:** the compiler builtin that sets the status register merges bits through `sts fpscr; xor; and; xor; lds`; `xor` and `and Rm,Rn` are not scene rows.
- **Fix:** a one-line inline `lds %0,fpscr` with a memory clobber (a pinned row), keeping two rounding phases. The plan's fallback (one phase) was not needed because the shape was reshaped, not abandoned. Recorded in 19-PROBE.md.
- **Commit:** 829ec08

**2. [Rule 3 - Blocking] Interleaved tile loop emitted `mov.w r0,@(0,Rn)`**
- **Fix:** four sequential single-colour tile loops. **Commit:** 829ec08

**3. [Reading note] FPUL transfers**
- The plan text lists FPUL transfers among later-phase forms, but the pinned rows include them as this phase's forms. The admission check follows the pins; the later-phase list names compare, truncate, integer-to-float and the other unpinned forms. No guest word is affected.

Task commits were grouped slightly differently from the task text: `tools/float_guest.py` was committed whole with Task 1 (it carries the build and admit actions), and Task 2 committed the fixture.

## Known Stubs

None.

## Threat Flags

None. Scratch containment and ownership marker follow the paced tool; no new network or trust surface.

## Self-Check: PASSED

Files present: tools/float_guest.py, tests/fixtures/sh4/compiled_float.{c,ld,json}, tests/fixtures/sh4/float_literals.json, tests/test_float_guest.py, 19-PROBE.md. Commits 829ec08, 33cf2ec, 7fd0f8f are ancestors of HEAD.
