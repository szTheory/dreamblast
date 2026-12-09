---
phase: 21-compiled-float-guest-debt-and-closeout
plan: "03"
subsystem: testing
tags: [float-guest, compiled-guest, operand-search, form-coverage, source-scan, provenance]
status: complete

requires:
  - phase: 21-compiled-float-guest-debt-and-closeout
    provides: Core freeze record (plan 21-02); Core unchanged since 2c2a565dfcadc4509a750e5ecc3717c85d676c97
provides:
  - widened compiled guest: all sixteen single-precision forms, three status phases, 21 result words, four tiles
  - table-driven result layout, per-form deterministic operand search, pin action
  - scene decode union with the breadth rows; refused set narrowed to six forms
  - form coverage by word class on the linked image (missing_form <name>)
  - rewritten source scan with one reason name per rule
  - provenance controls 10 -> 12 -> 21, ledger line and two pin elements
affects: [21-04, 21-06, 21-07]

plan_head_before: e171e10785f7d1715e217014808cafb8a1bf59d7
plan_head_after: d9fe9c5
actuals:
  tokens: 17600
  tasks: 3
  commits: 4

tech-stack:
  added: []
  patterns: [expected words from the exact-rational model written into the independent consumer before the guest changes with recorded red runs, one operand search stream per form, fixture pin action that rewrites only derived fields, word-class form coverage on the reachable image words]

key-files:
  created:
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-GUEST-PROBE.md
  modified:
    - tools/float_guest.py
    - tests/fixtures/sh4/compiled_float.c
    - tests/fixtures/sh4/compiled_float.json
    - tests/fixtures/sh4/float_literals.json
    - tests/consumer/float.c
    - tests/test_float_guest.py
    - tests/required-controls.json
    - tools/verification.py
    - docs/compiled-guest.md

key-decisions:
  - "-frounding-math added to FLOAT_FLAGS: the probe image was byte-identical with and without it; -fno-fast-math is never added (the square root becomes a library call and the link fails)."
  - "The compare word is built from six forward conditional branches, not a branch-free expression: the scene profile decodes no status-flag-to-register transfer, or, and, shift-by-one or carry forms, so no branch-free boolean-to-integer sequence exists in the decode set."
  - "The conversion integer is a separate static const volatile word, because a displacement load from the operand table is not decoded by the scene profile."
  - "Result 6 to 10 and 11 to 20 follow the plan's table; the oracle phase count is 3 (nearest, toward zero, nearest) and the retired bound 16384 is kept (about 4700 retired, doubled about 9400)."

requirements-completed: []
---

# Phase 21 Plan 03: Compiled float guest widened to all sixteen forms Summary

One original compiled guest now uses all sixteen single-precision forms under three status phases (nearest, toward zero, nearest) and shows 21 result words and four pixel tiles equal to literals written from the exact-rational model, in the installed and the relocated consumer, with no Core edit.

Requirement GUEST-02 is not marked complete: this plan delivers the widened guest and its literals; the controls follow in plan 21-04.

## Verdict lines

```
RED RUN 1: exit=77 semantic_mismatch: line 70 word(stored+4U*i)==expected[i]        (divide word, old 368-byte image)
RED RUN 1b: provenance exit=1 identity_mismatch: float source
RED RUN 2: exit=77 semantic_mismatch: line 94 word(stored+4U*i)==expected[i]        (index 7 square root, 396-byte Task 1 image)
GREEN RUN 1: 396-byte image, provenance controls=12, float_guest_contract controls=6/6
GREEN RUN 2: 804-byte image, exit=0, retired=4710, 21 words and four tiles equal the model literals
PASS: float_guest provenance controls=12   (after Task 1)
PASS: float_guest provenance controls=21   (after Task 3)
PASS: float_guest_contract installed relocated controls=6/6
PASS: float_guest admission
FLAG DECISION: add -frounding-math to FLOAT_FLAGS (probe image byte-identical with and without it; -fno-fast-math never added; tools/sh4-toolchain.json untouched)
CORE-UNCHANGED: git diff 2c2a565 -- src include tools/sh4-toolchain.json tools/gcc_torture.py is empty
```

Form coverage (first reachable word index in the 804-byte image): FADD 0x2a, FSUB 0x2f, FMUL 0x35, FDIV 0x5b, FCMP/EQ 0xad, FCMP/GT 0x10d, FMAC 0x65, FSTS 0xcd, FLDS 0xcc, FLOAT 0x6a, FTRC 0x96, FNEG 0x9d, FABS 0xa3, FSQRT 0x5f, FLDI0 0xbc, FLDI1 0xc3; `nm -u` empty; no call, link-register save or sleep word reachable.

Provenance control enumeration as printed: 10 at the start, 12 after Task 1, 21 after Task 3, exactly as the plan enumerates (the ledger line, the pin elements and the printed line carry the same number in the same commit).

## Accomplishments

1. **Task 1 (tracer, FDIV through every layer).** Probes recorded (flag decision, ordering, empty undefined symbols), table-driven `RESULT_TABLE`, deterministic `select_operands`, `search` and `pin` actions, decode union of the breadth rows, `LATER_FLOAT` narrowed to FSRRA, FSCA, FIPR, FTRV, FCNVSD and FCNVDS. Literal and consumer first, red run recorded, then the guest. Commit 2cb17a1, tree green at this cut point.
2. **Task 2 (all sixteen forms, 21 words).** One search stream per form with the plan's predicates (rounding modes differ, normal, flush variants agree, fused differs from the two-rounding value in both modes). Consumer typed first (21 literals), red run 2, then the guest. All 21 words matched the model on the first run. Commit 912d0b6.
3. **Task 3 (coverage and scan).** `FORMS` (sixteen word classes) plus float load, store and status register load checked on the reachable image words; explicit source rules with their reason names; nine new counted controls. Commit dfbb6c0.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Compare word is branchy, not branch-free**
- **Found during:** Task 2 (source probe)
- **Issue:** the sum of shifted boolean values lowers to `movt` (0x0029), which the scene decode set does not contain; the set also lacks or, and, shift-by-one, negate-with-carry and subtract-with-carry, so no branch-free sequence can be decoded. The plan's own fallback text covers a branch only when decoded; `bf` is decoded.
- **Fix:** six `if` statements each add a constant to the volatile result word under a forward `bf`; `x>y` and `y>x` are compiled by GCC into an out-of-line block reached by `bf` and executed at runtime (the operands differ). Result still equals the model word 0x35. Not a Core defect: it is the profile's decode scope.
- **Files modified:** tests/fixtures/sh4/compiled_float.c
- **Commit:** 912d0b6

**2. [Rule 3 - Blocking] Conversion integer moved out of the operand table**
- **Found during:** Task 2
- **Issue:** `mov.l @(52,r1),r3` (0x531d) is not decoded by the scene profile.
- **Fix:** the integer is a separate `static const volatile u32 integer_operand`, loaded through a literal-pool address; `source_operands()` parses both.
- **Commit:** 912d0b6

**3. [Rule 2 - Missing critical] pin also rewrites the fixture flags**
- **Issue:** the plan's pin rewrites source hashes, image and oracle only, but adding `-frounding-math` changes the recipe flags the fixture validator compares.
- **Fix:** pin also sets `flags` from FLOAT_FLAGS.
- **Commit:** 2cb17a1

**4. [Rule 3 - Blocking] Interim source scan relaxed in Tasks 1 and 2**
- The old forbidden-source patterns reject division, the square root builtin and casts, so they were narrowed in place (division allowed in Task 1, builtins and casts in Task 2) until Task 3 replaced them by the explicit rules.

**5. [Rule 2] Public guide text updated** (docs/compiled-guest.md): image size (804 bytes), form list, `-frounding-math` and the three status phases, so the public text does not contradict the pinned fixture. The larger prose rewrite remains with the documentation plan.

## Known Stubs

None.

## Threat Flags

None: no new network, auth or file surface.

## Suite results

- `scripts/check.sh` (default Release tier, background, headless): `100% tests passed out of 62`, `PASS: fresh executed evidence validated`, 52.5 s wall (47.7 s user). The sanitizer configuration was not run in this plan.
- ctest subset `installed_consumer|float_guest|float_literals|tier_contract|evidence_contract`: 7 of 7 passed in 6.12 s (Task 2) and 6 of 6 in 5.94 s (Task 3).
- `python3 -I tests/test_evidence_contract.py --group public`: `GROUP public pass controls=3`.

## Self-Check: PASSED

Files found: tools/float_guest.py, tests/fixtures/sh4/compiled_float.c, compiled_float.json, float_literals.json, tests/consumer/float.c, tests/test_float_guest.py, 21-GUEST-PROBE.md. Commits 2cb17a1, 912d0b6, dfbb6c0 are ancestors of HEAD.
