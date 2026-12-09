---
phase: 20-float-breadth-and-judge
plan: "02"
subsystem: float-verification
tags: [sh4, fpu, census, ledger, predictions, corpus-cross-check]
requires:
  - phase: 20-float-breadth-and-judge
    provides: 20-01 exact-rational model for the 13 remaining forms, evidence record
provides:
  - tools/float_census.py breadth cross-check, breadth rule table, --write-breadth, extended --check
  - additive `breadth` key in the float predictions fixture (frozen before any Core edit)
  - 20-CENSUS.md counts-only record with the freeze line
affects: [20-03, 20-07, 20-11, 20-13]
tech-stack:
  added: []
  patterns: [predictions derived from encoding and recorded state only, additive key merge that refuses to overwrite]
key-files:
  created:
    - .planning/phases/20-float-breadth-and-judge/20-CENSUS.md
  modified:
    - tools/float_census.py
    - tests/fixtures/sh4/vector_float_predictions.json
key-decisions:
  - "No fpscr-flags-set rule: zero screened records in the 13 files change FPSCR"
  - "breadth_core_commit is the last commit touching src or include (cc1191e); the Phase 19 core_commit key is untouched"
requirements-completed: [FVEC-02, FPU-03]
duration: 40 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: c114d53e7762d3204f40f8a807c2c95d49cbacc2
plan_head_after: 3e216794c4e9f597deff95debe258c3cdf80e7a7
actuals:
  tokens: 12000
  tasks: 3
  commits: 3
---

# Phase 20 Plan 02: Breadth cross-check and frozen predictions Summary

The independent model agrees with every comparable record of the 13 remaining corpus files, the two ledger classes are exactly the predicted ones, and the exclusion counts are frozen before any Core change. src/ and include/ are untouched.

## Verdict lines

```
PASS: float_census breadth cross-check compared=830 agreed=801 ledgered=29 disagreed=0 flush_after_only=0 flush_before_only=0
PASS: float_census breadth files=13 admitted=801 excluded=5699 disagreements=6 stages=3
PREDICTIONS FROZEN: breadth files=13 admitted=801 excluded=5699 disagreements=6
```

## Accomplishments

- Cross-check: 13 forms compared on destination, unrelated registers, SR and FPSCR. 801 agree; 29 are ledgered (6 FTRC positive overflow, 23 non-canonical NaN patterns: 22 FSQRT, 1 FMAC); 0 true disagreements; fpscr_changed is 0 in every file. The Phase 19 line is byte-identical (compared=211).
- Breadth rule table frozen with the real order: fd-set, reserved-rm, dn-clear, enable-bits, pr-set, sz-pr-set, fpscr-write-refused, nan-pattern, nan-operand-or-result, ftrc-disagree, unaligned-data. Totals over the 13 files: fd-set 3143, reserved-rm 1699, dn-clear 828, nan-pattern 23, ftrc-disagree 6, the other five 0; 6500 records, 801 admitted. These equal the research prototype in every field.
- Per-batch lane totals (referenced by the later judging plans): A files=46 admitted=1752 excluded=21248 refused=3; A+B files=48 admitted=1865 excluded=22135 refused=1; A+B+C files=49 admitted=1922 excluded=22578 refused=0.
- Disagreement ids pinned (6, all in the FTRC file at indices 206, 210, 359, 399, 402, 470).
- `--write-breadth` merges only the new key and refuses to overwrite one; `--check` re-derives and compares the breadth key (mutation of a pinned count is refused).

## Flush-variant counts requested by the orchestrator (after, before, grid)

| Set | Compared | after | before | grid | Records that separate the variants |
|---|---|---|---|---|---|
| FADD, FSUB, FMUL (Phase 19 files) | 211 | 211 | 211 | 211 | 0 |
| FDIV, FSQRT, FMAC (breadth) | 193 | 170 | 170 | 170 | 0 |

The 23 records short of 193 are the ledgered NaN-pattern records, which miss under all three variants for the NaN reason only. No admitted record separates the variants, so the corpus gives no evidence for the Core default; the manual's worked FMUL example is still the only separating evidence. Predictions default unchanged (`after`). The FLUSH-RULE status remains OPEN for the orchestrator.

## Suite results

| Check | Result | Time |
|---|---|---|
| `float_census.py --cross-check` | exit 0, both PASS lines | a few seconds |
| `float_census.py --check` | both PASS lines (Phase 19 line unchanged) | a few seconds |
| `tests/test_float_vectors.py --harness build/db-vector-judge` (background) | PASS: float_vector_contract controls=23, exit 0 | under 1 s |
| `tests/test_evidence_contract.py --group public` | GROUP public pass controls=3 | about 1 s |
| `git diff --quiet HEAD -- src include` | clean | |

## Deviations from Plan

**1. [Plan vs repo] FLDS and FTRC register field**
- **Found during:** Task 1 first run (79 apparent disagreements).
- **Issue:** the plan text reads FRm for FLDS and FTRC as the bits 7..4 field; their encodings (`1111mmmm...`) carry FRm in bits 11..8.
- **Fix:** the form table reads bits 11..8 for those two (documented in the docstring and in 20-CENSUS.md). The model and corpus were not touched; the first run was a decode error in the tool, not a disagreement.
- **Commit:** 0a70aea.

**2. [Orchestrator addition] Three-variant counts**
- Added per orchestrator instruction: `INFO` lines with per-variant counts and `SEPARATES` lines (none printed), a separate report for the Phase 19 forms, and a section in 20-CENSUS.md.

**3. [Judgment] No fpscr-flags-set rule**
- Task 2 makes the rule conditional on Task 1 finding changed FPSCR; the finding is zero, so the rule is not in the table.

**4. [Judgment] Commit split**
- Task 2 committed the predictions file together with the tool (one commit), and the plan's "commit nothing, the orchestrator commits" for the write step was read as the freeze commit being separate from any Core change, which it is.

## Auth gates

None.

## Known Stubs

None.

## Threat Flags

None. No new endpoint or trust boundary; no record value is printed or committed; corpus files are read only after the manifest check.

## Self-Check: PASSED

- tools/float_census.py, tests/fixtures/sh4/vector_float_predictions.json and 20-CENSUS.md exist.
- Commits 0a70aea, 0aa18c5, 3e21679 are ancestors of HEAD.
- The freeze line appears once in 20-CENSUS.md and its numbers equal the pinned breadth totals.
