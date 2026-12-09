---
phase: 24-outside-gate-debt-and-closeout
plan: "02"
subsystem: testing
tags: [outside-gate, video, host-image, independent-model]
requires:
  - phase: 24-outside-gate-debt-and-closeout
    provides: plan 24-01 base
provides:
  - pinned video example install, recipe check, relinked host image with original glyphs
  - public-API runner for the video profile with VRAM dumps after run and after db_reset
  - independent expected-VRAM model with six controls and a portable suite
  - recorded red run on the unmodified Core and GATE INPUTS verdict
affects: [24-03, 24-04, 24-05]
status: complete
requirements-completed: [OUT-01]
actuals:
  tokens: 30000
  tasks: 3
  commits: 4
plan_head_before: 1ff084877cd8b934489f63bb8b27a66fe29bb012
plan_head_after: ee7c96ac6f328166d64a2fe53dc1251ec6bbf21d
key-files:
  created:
    - tools/outside_video.py
    - tools/outside_video_run.c
    - tools/outside_video_model.py
    - tests/test_outside_video.py
    - tests/fixtures/sh4/outside_video.json
    - tests/fixtures/sh4/outside_video_literals.json
    - tests/fixtures/sh4/outside_video_glyphs.json
    - .planning/phases/24-outside-gate-debt-and-closeout/24-OUTSIDE-GATE.md
  modified:
    - CMakeLists.txt
    - tests/test_evidence_contract.py
key-decisions:
  - "Host image at 0x8C0000B4, 11,052 bytes, font table 0x8C0000E0, program relinked at 0x8C002990"
completed: 2026-12-05
---

# Phase 24 Plan 02: Video example gate inputs Summary

The public-domain video example installs by hash, its Phase 22 image hash is reproduced, an original-glyph host image runs red on the unmodified Core, and an independent model supplies the expected VRAM digest. Verdict: `GATE INPUTS: READY`.

## Tasks and commits

| Task | Result | Commit |
|---|---|---|
| 0 Gate record opened at BASE | BASE p24-02 line | 3ed95b6 |
| 1 Install, recipe, host image, runner, red run (tracer) | `RED: stop=unsupported-opcode pc=0x8c002994 opcode=0x201b retired=2` | af19397 |
| 2 Literals, model, controls, suite | `PASS: outside_video_model groups=6 controls=6/6 rejected`; public evidence group passes | 4071a00 |
| 3 Gate record and verdict | verify command prints ok | ee7c96a |

## Results (measured, observed, unknown)

- Measured: recipe reproduced (592 bytes, Phase 22 hash 2d256cda...); relinked image 11,052 bytes, hash c22afc92...; model digest 27c12cd4...; each of six controls gives a different digest; no Core diff against 0eae4d0.
- Observed: the first program-only form stops the video profile at the second retired instruction (OR Rm,Rn).
- Unknown: the full executed instruction set beyond the first two retired instructions (the disassembly also lists bf.s, bra, jmp, xor, swap.b, shld, muls.w, which were not traced); the two image-side controls (wrong table pointer, scene profile) in judged mode have not been run, since they need the Core change.
- No network fetch; retained Phase 22 copies were installed by hash.

## Deviations from Plan

**1. [Session interruption]** The session ended mid Task 1 after the gate commit; work resumed from the uncommitted files without redoing finished work.

**2. [Plan statement against the repo]** The record carries a `code_address` key and a `tools` block with a `sha256` map for four binutils tools; these are additions inside the plan's recipe and tools keys.

**3. [Observation]** The plan asked for an actuals token count on the chars/4 scale; the value above is an estimate of the changed files, not an exact count.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

- Files exist; commits 3ed95b6, af19397, 4071a00, ee7c96a are ancestors of HEAD; tests/test_outside_video.py passes; no tracked file hashes to a pinned download or image.
