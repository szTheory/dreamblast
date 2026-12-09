---
phase: 15-third-party-judge
plan: "03"
subsystem: verification
tags: [vector-lane, coverage, reject-controls, ledger-pin, suite-registration]

requires:
  - phase: 15-02
    provides: hash-pinned vector lane, ledger of 48 judged forms, db-vector-judge harness, passed stop gate
provides:
  - enforced counts, sums, rule use and rule names, with named refusals
  - harness coverage probe (30018 decoded words) checked against manifest patterns and the unjudged list
  - three reject controls on an in-memory copy of one admitted load record
  - portable suite vector_contract (19 counted controls on project-authored records)
  - full-tier suite integer_vectors, which fails with missing_corpus and never skips
  - third ledger pin element (110 entries)
affects: [15-04, 15-05, 15-06, 15-07]

actuals:
  tokens: 52000
  tasks: 3
  commits: 3

plan_head_before: 076099ba8f28860d56f388f82e523a0ca0c60e39
plan_head_after: c35f3cb0a64346889c50afc7e601644119964b1e
commits: 3
status: complete

tech-stack:
  added: []
  patterns:
    - "Judge core takes any manifest-shaped value so a portable suite can drive the real harness over synthetic files"
    - "Pure coverage function over decoded set, manifest names and unjudged list"

key-files:
  created:
    - tests/test_vectors.py
  modified:
    - tools/vectors.py
    - tests/vector_judge.c
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - docs/verification.md
    - tests/required-controls.json
    - tools/verification.py

key-decisions:
  - "A decoded manifest pattern with no judged form, and a judged pattern the Core refuses, both fail as unjudged_mismatch"
  - "The decoded-word total is not pinned as a number; the structural pattern check already forces a ledger update when the Core decodes a different set"
  - "The reject-controls harness mode runs on the post-increment long load form"

patterns-established:
  - "Synthetic corpus: two judged forms plus one form with no file, every rule exercised once, so the real harness and the real rule list are used"

requirements-completed: [JUDGE-01, JUDGE-02, JUDGE-04, QUAL-07]

duration: 55min
completed: 2026-12-01
---

# Phase 15 Plan 03: Count enforcement, coverage and reject controls Summary

The vector lane now refuses count drift, bad sums, unused and unknown rules, uncovered decoded words and the three wrong expectations by name, and both suites are registered and pinned in one commit.

## What was built

- **Task 1 (157c592).** `tools/vectors.py` gains `check_ledger_static` (empty_ledger, unknown_rule, bad_sum, unused_rule), `check_result` (unknown_rule, count_drift), `check_ledger_files`, a pure `check_coverage` (unlisted_word, ambiguous_word, half_decoded_pattern, unjudged_mismatch) and a `judge_corpus` core. The harness gains `--coverage` (each of the 65536 words once, budget 1, benign private state) and `--reject-controls` (unaltered copy accepted, then wrong_register, missing_access, extra_access on in-memory copies). The live judge prints the three CONTROL lines and `PASS: integer_vectors files=48 admitted=14038 excluded=9962 unjudged=0 controls=3/3 rejected`; two runs print identical output. The scene profile decodes 30018 words, as the plan expected.
- **Task 2 (f54dc98).** `tests/test_vectors.py` writes project-authored records (a post-increment long load, an add, and one record of each excluded kind) to a private temporary directory, passes the positive run first, then refuses 19 controls each for its own reason. It never names the corpus directory and never uses the network. The three reject controls repeat with identical output and leave the files byte-identical.
- **Task 3 (c35f3cb).** One commit holds the build list (cache variable for the corpus directory, vector_contract in both tiers, integer_vectors in the full block, timeout 120, no skip code), the required suites (44: 33 portable, 11 local-toolchain), the three expected sets and literals, the inventory sentence, 24 ledger lines and the third pin element (110 = 86 + 24).

## Verification

- Portable check: 33 suites passed, `PASS: fresh executed evidence validated; tier portable`.
- Full Release check (build-p15): 44 suites passed, `PASS: fresh executed evidence validated`.
- A new build directory configured with an absent corpus: `integer_vectors` fails with `missing_corpus` and a non-zero exit.
- `git diff v0.4 -- include` is empty. No pinned count or rule changed; the live ledger counts are unchanged and the pin arithmetic held.
- Measured wait: portable check about 30 s, full check about 35 s, vector_contract 0.4 s, judge about 0.3 s.

## Deviations from Plan

None in code or counts. One transient: the first portable check run failed with `verification inputs/artifacts changed during check`; an ignored `.DS_Store` file under `tools/` (touched by the desktop, not by this work) is hashed as a verification input. The identical rerun passed. Not fixed, as it is outside this plan's files.

## Known Stubs

None.

## Threat Flags

None. The coverage and control modes read no new input beyond the existing bounded file reader.

## Self-Check: PASSED

Files tests/test_vectors.py, tools/vectors.py, tests/vector_judge.c found; commits 157c592, f54dc98, c35f3cb are ancestors of HEAD.
