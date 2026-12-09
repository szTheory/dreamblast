---
phase: 21-compiled-float-guest-debt-and-closeout
plan: "04"
subsystem: testing
tags: [float-guest, determinism, controls, mutants, contraction, documentation]
status: complete

requires:
  - phase: 21-compiled-float-guest-debt-and-closeout
    provides: widened compiled guest, 21 result words, sixteen forms (plan 21-03); Core frozen at 2c2a565dfcadc4509a750e5ecc3717c85d676c97
provides:
  - split, reset and two-instance determinism modes on the public API, baseline checked against hard-coded literals
  - eight failing controls per lane (16 CONTROL lines) with compiled and patched mutants under the controls directory
  - admitted multiply-add word count equals the fused call count
  - public documentation of the widened guest, its phases, forms, controls and limits
affects: [21-06, 21-07]

plan_head_before: d6aabd5
plan_head_after: b197e45eb22c5ede1614a1d0d68944d174a8c548
actuals:
  tokens: 21000
  tasks: 3
  commits: 3

tech-stack:
  added: []
  patterns: [baseline single-stepped to completion and checked against literals before any comparison, mutant anchors that must match exactly once, mutant must differ from the admitted image, source-derived fused call count versus image word count]

key-files:
  created: []
  modified:
    - tests/consumer/float.c
    - tools/float_guest.py
    - tests/fixtures/sh4/compiled_float.json
    - tests/test_float_guest.py
    - tests/test_package.py
    - tests/required-controls.json
    - tools/verification.py
    - docs/compiled-guest.md
    - docs/verification.md
    - README.md
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-GUEST-PROBE.md

key-decisions:
  - "Status register load boundaries are found by reading the instruction word at the program counter before each single step: the opcode field of a run result is set only on a fault stop."
  - "No frame is valid right after db_reset, so the reset mode compares only the snapshot and the completion and result region there; the frame is compared after the next run."
  - "Compare results stay accumulated through conditional branches (orchestrator decision on the 21-03 deviation); stated plainly in the public guide."

requirements-completed: []
---

# Phase 21 Plan 04: Determinism and sixteen controls for the compiled float guest Summary

The compiled float guest now holds across 183 split budgets, reset and two staggered instances, and fails eight different controls per lane (wrong result, wrong rounding, refused profile, float probe, refused form, contraction, nearest-only and swapped phases) for eight distinct reasons, with the Core untouched.

GUEST-02 is not marked complete here: plan 21-07 closes it.

## Verdict lines

```
RED RUN 3: split exit=64
RED RUN 3: reset exit=64
RED RUN 3: two-instance exit=64
RED RUN 4: diagnostic-load exit=64
RED RUN 4: diagnostic-float exit=64
GREEN RUN 3: split checks=183, reset checks=3, two-instance checks=3 (both lanes); R=4710 retired; status register load boundaries 34, 57, 119
PASS: float_guest provenance controls=24   (after Task 1)
PASS: float_guest provenance controls=25   (after Task 2)
CONTROL float installed-wrong-ulp reason=semantic_mismatch exit=77
CONTROL float installed-wrong-rounding reason=semantic_mismatch exit=77
CONTROL float installed-diagnostic-load reason=profile_refused exit=76
CONTROL float installed-diagnostic-float reason=unsupported_instruction exit=75
CONTROL float installed-unsupported reason=unsupported_instruction exit=75
CONTROL float installed-contract-fast reason=semantic_mismatch exit=77
CONTROL float installed-nearest-only reason=semantic_mismatch exit=77
CONTROL float installed-phase-swapped reason=semantic_mismatch exit=77
CONTROL float relocated-<the same eight modes, same reasons and exits>
PASS: float_guest_contract installed relocated controls=16/16
PASS: float_guest admission
CORE-UNCHANGED: git diff 2c2a565 -- src include tools/sh4-toolchain.json is empty
```

First wrong result index per mutant (scratch consumer with an index print, not committed): contract-fast 10 (unfused canary became fused), nearest-only 3 (toward-zero add holds the nearest value), phase-swapped 0. FMAC words: admitted 2 (equals the two fused calls of the source), contraction mutant 4. Mutant sizes: contract-fast 800, nearest-only 784, phase-swapped 804 bytes; the controls record holds 24 cases and the admitted guest directory still holds seven files.

## Accomplishments

1. **Task 1 (tracer): determinism modes.** Contract and red runs recorded, then split, reset and two-instance in tests/consumer/float.c; a report validator and three provenance refusals (21 to 24); ledger line and pin element; consumer re-pinned, image hash unchanged. Commit 05c203c.
2. **Task 2: eight failing controls per lane.** Diagnostic-load and diagnostic-float consumer modes (red first), mutant builders with exact-once anchors, differ-from-admitted and more-FMAC requirements, orchestration, the admitted FMAC count check and its provenance refusal (25), ten new ledger lines, contract line 16/16, pin element, installed-tree determinism runs in test_package. Commit 5370ba3.
3. **Task 3: public documentation.** compiled-guest guide section rewritten, new verification section "Float guest controls", one README sentence. Stale statements gone (before: one each in the guide and the verification guide; after: zero). Commit b197e45.

## Deviations from Plan

**1. [Rule 3 - Blocking] Status register loads found without the run result opcode**
- **Issue:** the plan's step 3 hedges on the opcode field; the Core sets it only on fault stops, so it is zero on budget stops.
- **Fix:** read the instruction word at the program counter before each step (mask 0xf0ff, match 0x406a); boundaries 34, 57, 119.
- **Commit:** 05c203c

**2. [Rule 1 - Bug in the plan's assumption] Frame not valid right after reset**
- **Issue:** db_copy_framebuffer reports no valid frame immediately after db_reset, so the reset mode cannot compare a frame there.
- **Fix:** compare the snapshot and the region there, the whole frame after the following run. Not a Core defect (nothing has been drawn since the reset).
- **Commit:** 05c203c

**3. [Rule 3] Determinism runs added to verify in Task 1, not Task 2**
- The plan lists the orchestration in Task 2; the runs were wired in Task 1 so the retained record carries the three cases from the start. No printed line changed in Task 1.

**4. Accepted orchestrator decision (21-03):** the compare word uses forward conditional branches; stated in the public guide as a profile decode-scope fact.

## Known Stubs

None.

## Threat Flags

None: no new network, auth or file surface (mutants are written under the existing controls directory).

## Suite results

- ctest subset `installed_consumer|float_guest|tier_contract|evidence_contract|float_literals`: 7 of 7 passed in 6.74 s (Task 2 state).
- `python3 -I tests/test_evidence_contract.py --group public`: `GROUP public pass controls=3`; ctest evidence_contract and tier_contract passed.
- `scripts/check.sh` (default Release tier, background, headless): `100% tests passed out of 62`, total test time 55.33 s, `PASS: fresh executed evidence validated`. The sanitizer configuration was not run (it belongs to plan 21-07).

## Self-Check: PASSED

Files found: tests/consumer/float.c, tools/float_guest.py, tests/fixtures/sh4/compiled_float.json, tests/test_float_guest.py, tests/test_package.py, tests/required-controls.json, tools/verification.py, docs/compiled-guest.md, docs/verification.md, README.md, 21-GUEST-PROBE.md. Commits 05c203c, 5370ba3, b197e45 are ancestors of HEAD.
