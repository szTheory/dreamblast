---
phase: 21-compiled-float-guest-debt-and-closeout
plan: "02"
subsystem: testing
tags: [mutation-lane, case-id, core-bound, freeze-record, float]
status: complete

requires:
  - phase: 21-compiled-float-guest-debt-and-closeout
    provides: Linux gate verdict PASSED-AFTER-FIX (plan 21-01), disposition file
provides:
  - case-id assertion in the shared lane helper (fifth table element, eighth self-control)
  - eight added float mutants, each killed by its named group and case (lane total 29)
  - exact saved-SR equality in the determinism group, bounded sweep read with a control
  - core_bound stages p21-freeze and p21-final, public bound sentence check
  - 21-FREEZE.md, the Core freeze record
affects: [21-03, 21-06, 21-07]

plan_head_before: fbb19d14751b2f110a174d466fd8831bfdb0926d
plan_head_after: aeb27fcfc85313b1ec0910d6820e0a04fff158a1
actuals:
  tokens: 30000
  tasks: 3
  commits: 4

tech-stack:
  added: []
  patterns: [optional fifth table element naming the case that must fire, mutant anchors from source text with a pinned digest and recorded reason, hand-derived expected value in a comment]

key-files:
  created:
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-FREEZE.md
  modified:
    - tests/mutation_lane.py
    - tests/test_float_mutation_lane.py
    - tests/test_float_literals.c
    - tests/test_float_breadth_pins.py
    - tools/float_sweep.py
    - tools/verification.py
    - tests/required-controls.json
    - tests/test_core_bound.py
    - docs/verification.md
    - .planning/phases/21-compiled-float-guest-debt-and-closeout/21-DISPOSITION.md

key-decisions:
  - "No new literal was needed: all eight added mutants were killed on their first run by existing hand-written literals, so no surviving-mutant record exists and no mutant was recorded as equivalent."
  - "The determinism group's saved-SR expectation is per profile and variant: scene profile the handler's loaded word, program profile the SR at the fault with the T of the last FCMP/GT (1 for variant 0, 0 for variant 1)."

requirements-completed: []
---

# Phase 21 Plan 02: Float lane gaps and Core freeze Summary

The float mutation lane now holds 29 mutants (21 original four-element rows plus eight case-checked rows) with a case-id assertion in the shared helper, the Phase 20 test-only carry-ins are fixed, and the Core is frozen by a measured record (2,767 lines, stop 3,150, API revision 6) with no edit under src or include. QUAL-13 stays open (plans 21-06 and 21-07 close it); QUAL-15 is untouched here.

Precondition: the Linux run record ends with the single line `GATE VERDICT: PASSED-AFTER-FIX` beside `LINUX RUN 1: EXECUTED FAILED`, an allowed pair with the one fixed defect listed; the plan proceeded.

## Verdict lines

```
PASS: float_mutation_lane baseline=pass killed=29/29 self-controls=8/8
CORE FREEZE: commit=2c2a565dfcadc4509a750e5ecc3717c85d676c97 lines=2767 api_revision=6 stop=3150 warn=2835
LINE CHECK p21-freeze: WITHIN total=2767 limit=3150
```

## Accomplishments

1. Task 1 (commit ebb436c, tracer): `judge` takes an optional expected case and requires ` case=<id> ` on the first stderr line; `run_mutant` reads four or five elements. The 21 original float rows stay four-element and are all still killed (fifth-element-absent path). Eighth self-control: a kill under another case is a lane error. First new mutant fd-slot-spc (saved address in a delay slot) with its pinned anchor digest and reason; the anchors guard reads four- and five-element rows. Ledger lines, pin element and docs counts moved in the same commit.
2. Task 2 (commit 24e279a): seven more mutants (fd-slot-pending-kept, fd-bl-no-stop, fd-row-clause-f-only, fd-fffd-faults, fcmp-eq-as-ordering, fdiv-overflow-rz-infinite, fmac-sticky-unit), each with digest and reason, all killed on the first run in the planned group under a named case. The determinism group now asserts the saved SR exactly; the hand derivation is in a comment and a copy with the T bit swapped fails. `float_sweep --check` reads at most the bound plus one byte and refuses an oversize file with its FAIL line; the control fails when the bounded read is reverted. Disposition rows of P20-IN-01, -04 and -05 set to fixed (commit 44ccb25).
3. Task 3 (commit aeb27fc): stages p21-freeze and p21-final (limit 3150, WITHIN when total at most 3150, projection refused) with 12 new counted-in-file controls, a public sentence in docs/verification.md checked against the live total, the constants and the header revision, the scene string stated as a documented limit, and 21-FREEZE.md with per-file hashes and both record lines.

## Mutant table (case ids found by one run each; none pasted into a literal)

| Mutant | Group | Case that fires |
|---|---|---|
| fd-slot-spc | fd-exception | fd-slot-fadd-after-taken-branch |
| fd-slot-pending-kept | fd-exception | fd-slot-fadd-after-taken-branch |
| fd-bl-no-stop | fd-exception | fd-block-bit-set-stays-unsupported |
| fd-row-clause-f-only | fd-exception | fd-lds-fpscr |
| fd-fffd-faults | fd-exception | fd-fffd-is-not-an-fpu-instruction |
| fcmp-eq-as-ordering | compare | compare-eq-different |
| fdiv-overflow-rz-infinite | div | div-overflow-rz |
| fmac-sticky-unit | fmac | fmac-model-gap-product-above-by-62-rz |

Mutated-compile diagnostics (offline one-off container from the recorded local image, GCC 13.3.0, `-Wall -Wextra -Wpedantic -fsyntax-only`): the unmutated Core and all 29 mutated copies compile with no diagnostic. The Linux suite control against one-line guarded statements still passes (32 controls).

## Suite results

| Suite | Result | Time |
|---|---|---|
| float_mutation_lane | PASS killed=29/29 self-controls=8/8 | 3.7 to 4.4 s |
| float_literals | passed, literals unchanged | 0.2 s |
| float_breadth_pins (all groups) | PASS rows=8 words=16 literals=195 sweep=3802 anchors=29 source=5 controls=29 | 0.2 s |
| tier_contract | PASS portable=45 local_toolchain=17 controls=12/12 | 1.2 s |
| evidence_contract | PASS ledger-controls=16/16 public-controls=3/3 public-files=clean | 0.2 s |
| core_bound | PASS core_bound lines=2767 stop=3150 warn=2835; record check PASS stage=p21-freeze total=2767 limit=3150 verdict=WITHIN | 0.05 s |
| timer, serial, paced mutation lanes | passed; an unrelated regression check on files this plan did not edit, not evidence about the helper | 2 to 3.5 s each |
| scripts/check.sh (background, final tree) | 62 of 62 passed, fresh evidence validated, exit 0 | 52 s |

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] core_bound measured zero Core lines under ctest**
- **Found during:** Task 3 (the new public sentence check failed under ctest with "measured 0")
- **Issue:** `git ls-files -- src include` runs relative to the working directory and ctest runs from the build directory, so the registered suite had been measuring and printing 0 lines.
- **Fix:** `measure()` changes to the repository root first and refuses an empty list.
- **Files modified:** tests/test_core_bound.py
- **Commit:** aeb27fc

**2. [Rule 1 - Bug] Public identifier in a comment**
- **Found during:** Task 1 (evidence_contract public group). A comment above the first digest entry named the review finding id, which the public-file rule refuses; reworded without an identifier before the commit.

**3. [Plan variance] Case ids and group runs.** Candidate anchors from the plan matched exactly once and were used as planned; the BL, FD-row, FFFD, FCMP/EQ, FDIV and FMAC anchors came from source text as listed. No ANCHOR_DIGESTS entry for an original mutant changed.

**4. [Plan variance] Control count of core_bound.** The plan names controls for the p21 stages and the public sentence; they live in the suite's own control function (no printed count, no ledger entry exists for this suite, checked by grep), so no ledger edit was needed for Task 3.

**Total deviations:** 2 auto-fixed, 2 plan variances. **Impact:** none on the Core; src, include, the toolchain lock, the corpus tool and public headers are untouched (`git diff --quiet 2c2a565dfcadc4509a750e5ecc3717c85d676c97 -- src include` holds).

## Known Stubs

None.

## Threat Flags

None. The oversize-sweep control writes one temporary file inside a private temporary directory.

## Self-Check: PASSED

Created and changed files exist (21-FREEZE.md, 21-DISPOSITION.md, tests and tools listed above); commits ebb436c, 24e279a, 44ccb25 and aeb27fc are ancestors of HEAD; `git log -1 --format=%H -- src include` prints 2c2a565dfcadc4509a750e5ecc3717c85d676c97.
