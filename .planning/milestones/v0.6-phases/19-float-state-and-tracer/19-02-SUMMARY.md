---
phase: 19-float-state-and-tracer
plan: "02"
subsystem: float-verification
tags: [sh4, fpu, vectors, hash-pins, census, gate]
requires: ["19-01"]
provides:
  - tests/fixtures/sh4/vector_float_manifest.json hash-only manifest of 49 judged and 6 refused-form files
  - tools/float_census.py counts-only census, ledger predictions and model cross-check
  - tests/fixtures/sh4/vector_float_predictions.json pre-written exclusion predictions
  - 19-CENSUS.md and 19-GATE.md with GATE VERDICT PASSED
affects: [19-03, 19-07, 19-08, 19-09, 19-10]
tech-stack:
  added: []
  patterns: [hash-only manifest, predictions written before the lane, model checked against recorded results]
key-files:
  created:
    - tools/float_census.py
    - tests/fixtures/sh4/vector_float_manifest.json
    - tests/fixtures/sh4/vector_float_predictions.json
    - .planning/phases/19-float-state-and-tracer/19-CENSUS.md
    - .planning/phases/19-float-state-and-tracer/19-GATE.md
  modified:
    - tools/vectors.py
    - tools/float_model.py
key-decisions:
  - "Bank mapping: fp1 is the front (FR) view and fp0 the back (XF) view for either FPSCR.FR; the fixed-physical-bank assumption is false"
  - "Pair accesses are one 8-byte cycle in the corpus; a pair is aligned only at a multiple of 8, a single access at a multiple of 4"
  - "FLUSH-RULE is OPEN: no screened record separates flush before from flush after rounding; flush after is used"
requirements-completed: []
duration: 90 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: 761a7bfe3d41e31aaee497fc9ac11040d50b5530
plan_head_after: 4974b889d81aeb9bf0682738eb1b56cf912f8401
actuals:
  tokens: 40000
  tasks: 3
  commits: 3
---

# Phase 19 Plan 02: Float vector pins, census, predictions and gate Summary

The float vector files are hash-pinned (49 judged-set files, 6 refused-form pins, 11 double-precision files excluded by name), a counts-only census and ledger predictions were committed before any Core edit, the exact-rational model agrees with all 211 screened recorded add, subtract and multiply results, and the gate record ends in GATE VERDICT: PASSED.

## Accomplishments

- tools/vectors.py: a float lane (`--lane float` for fetch and verify), selection predicates (judged, refused form, excluded double precision), a float manifest loader with two separate entry-digest pins, and a bootstrap that refuses by naming the failing count before any download when the selection is not 49, 6 and 11. The integer lane is unchanged.
- The one authorised fetch: listing 233 files, 91,802,000 bytes transferred, combined digest matched, 55 files (49 + 6) installed in the ignored corpus, only names, sizes and hashes committed. 49 + 6 + 11 = 66.
- tools/float_census.py: stdlib census with a layout cross-check against the harness source, ordered exclusion rules, predictions, a check mode that re-derives the committed predictions, and the model cross-check.
- Predictions: 36 judged files, 18000 records, 1121 admitted. Excluded: fd-set 8904, reserved-rm 4474, dn-clear 2271, fpscr-write-refused 125, unaligned-data 1105. Four rules match no record (enable-bits, pr-set, sz-pr-set, nan-operand-or-result) and are predicted at zero. 13 in-lane forms are listed as never judged (36 + 13 = 49).
- Census findings: pair word order (even register holds the lower-address word, 6000 of 6000), bank map (A1 false), one 8-byte cycle for pair accesses, the corpus performs misaligned accesses and executes with SR.FD set (both excluded by rule), initial enable, cause and flag bits all zero.

## Verdict lines

- GATE VERDICT: PASSED
- FLUSH-RULE: OPEN (flush_after_only=0, flush_before_only=0; the manual does not fix the order; flush after rounding used)
- CAUSE-CLEAR: recorded as a known deviation by CONTEXT decision; the lock stands, the corpus cannot discriminate
- Cross-check: `PASS: float_census cross-check compared=211 agreed=211 disagreed=0 flush_after_only=0 flush_before_only=0`

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Integer evidence path pointed at an archived phase directory**
- **Found during:** Task 1 (the integer judge baseline)
- **Issue:** the integer judge and tests/test_vectors.py read the prepared-evidence file from the phase 17 directory, which was archived with the v0.5 milestone, so both failed at HEAD before this plan (independent of the float work).
- **Fix:** the eight path constants in tools/vectors.py now point at the archived location. Integer judge output is the same as intended (151 files, controls 3/3) and the vector contract passes (77/77).
- **Files modified:** tools/vectors.py
- **Commit:** cacedec

**2. [Rule 2 - Missing critical] Extra exclusion rule for refused FPSCR loads**
- The plan listed the rule set as a minimum. LDS and LDS.L to FPSCR with a value the Core refuses (PR, reserved rounding mode, DN clear, enable bit) would otherwise be judged against a recorded write the Core must refuse, so rule fpscr-write-refused was added (125 records). Consequence: the two FPSCR load files admit 0 records and rely on hand-derived literals.
- **Commit:** 2c695ec

**3. [Plan wording] Cross-check mode landed with the census tool**
- The cross-check mode was written in the same file as the census (task 2 commit) and exercised in task 3; the gate and model comment edits are in the task 3 commit.

**4. [Plan wording] Manual not re-read**
- No document fetch was authorised, so manual section numbers cited in the gate record and census come from the project's earlier research notes, and the quadword alignment statement is flagged for confirmation when plan 19-08 cites it.

**Total deviations:** 1 Rule 3, 1 Rule 2, 2 clarifications. **Impact:** none on scope or on the Core.

## Notes for later plans

- Plans 19-07 and 19-09: the float lane must map fp1 to the FR view and fp0 to the XF view; the access check and 64-bit cycle values must handle one 8-byte cycle for pairs; keep rules that match nothing in the rule table (counts of zero).
- The ignored baseline file build-vectors/integer-judge.sha256 holds the integer judge output hash (computed after the path fix) for later byte-for-byte comparison.
- The harness binary build/db-vector-judge was built in this plan (the build directory is ignored).
- Plan 19-08: PAIR-ALIGN rule (multiple of 8) needs confirming against the manual text.

## Requirement status

FVEC-01 is a prerequisite only here, as the plan states: the lane that closes it is built in later plans, so it is left pending in the requirements record (the standard mark-complete step was run and then reverted).

## Known Stubs

None.

## Self-Check: PASSED

Created files exist (manifest, predictions, census tool, census record, gate record); commits cacedec, 2c695ec and 4974b88 are ancestors of HEAD; src and include unchanged; float verify, census check and cross-check pass.
