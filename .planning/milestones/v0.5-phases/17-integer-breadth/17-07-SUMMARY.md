---
phase: 17-integer-breadth
plan: "07"
subsystem: cpu
tags: [sh4, integer-breadth, mac-registers, div0s, vectors, budget]
requires:
  - phase: 17-06
    provides: B5 multiply forms, private MACH/MACL state, pinned vectors and measured Core budget
provides:
  - Eight B6 program-only CLRMAC, DIV0S, LDS/LDS.L and STS.L forms
  - Direct execution, older-profile refusal, and fault-atomicity evidence
  - B6 input census, full vector judgment, and measured B7–B9 budget projection
affects: [17-08, 17-09, 17-10, 17-11, 18]
actuals:
  tokens: 12418
  tasks: 3
  implementation_commits: 1
plan_head_before: 84566ff34b01be6a3ae5f7e1ca81abeb17acecf1
plan_head_after: 527a727de76161df5f96a964d404c15bdfadc65c
tech-stack:
  added: []
  patterns:
    - "B6 forms share one program-only handler case and commit checked memory transfers only after success."
    - "Prepared B6 evidence remains input-census-only until the implementation rows are enabled."
key-files:
  created: []
  modified:
    - .planning/phases/17-integer-breadth/17-BUDGET.md
    - src/db_cpu.c
    - tests/fixtures/sh4/vector_ledger.json
    - tests/required-controls.json
    - tests/serial_capture.c
    - tests/test_system_probe.c
    - tests/test_vectors.py
    - tests/vector_judge.c
    - tools/vectors.py
    - tools/verification.py
key-decisions:
  - "All eight B6 forms use the frozen offline-vector route; 2,523 records are admitted and 1,477 longword records are excluded for unaligned data accesses."
  - "Keep the new rows program-only. Diagnostic and scene profiles refuse representative encodings without retirement or state change."
  - "Keep the five selected tested-unsupported routes frozen; the measured B7–B9 estimate retains the Phase 18 reserve."
requirements-completed: [INT-01, INT-02, INT-03]
coverage:
  - id: B6-runtime
    description: "All eight B6 forms execute with the authored state results, and diagnostic and scene profiles refuse them unchanged."
    requirement: INT-01
    verification:
      - kind: integration
        ref: "serial_capture breadth-b6, decode-sets and system_state_probe"
        status: pass
    human_judgment: false
  - id: B6-vectors
    description: "The input census and result judge account for all B6 records with the frozen alignment exclusions."
    requirement: INT-02
    verification:
      - kind: integration
        ref: "tools/vectors.py judge; tools/vectors.py breadth --breadth-stage B6-prepared before Core; final B6 budget stage"
        status: pass
    human_judgment: false
  - id: B6-release
    description: "Required Release and sanitizer evidence passes within the Core limit and keeps the Phase 18 reserve."
    requirement: INT-03
    verification:
      - kind: other
        ref: "DREAMBLAST_BUILD_DIR=build-p17-07-3-release sh scripts/check.sh"
        status: pass
      - kind: other
        ref: "DREAMBLAST_BUILD_DIR=build-p17-07-3-san sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON"
        status: pass
      - kind: other
        ref: "tools/vectors.py breadth --breadth-stage B6 --breadth-budget .planning/phases/17-integer-breadth/17-BUDGET.md"
        status: pass
    human_judgment: false
completed: 2026-12-03
status: complete
---

# Phase 17 Plan 07: MAC Transfers and DIV0S

**B6 adds CLRMAC, DIV0S, and MACH/MACL direct and memory transfers with program-only decode rows and full vector judgment.**

## Results

- Committed the manual expectations and input-only census before editing Core (`a1f22b9`, `84566ff`). Implemented eight disjoint program-only decode rows in one handler case. Direct tests cover every form, all four DIV0S sign pairs, both MAC halves, preserved GPR/SR/T state, longword store neighbors, and unaligned or unmapped transfer faults. Both older profiles refuse all eight representatives without retirement or state change.
- All eight forms retain their frozen `offline-vector-judgment` route. The B6 input census covers 4,000 records: 2,523 admitted and 1,477 excluded, all by `unaligned-data`; the other ordered exclusion rules have no matches. The result judge passed all 134 result-judged files with 51,432 admitted records, 15,568 counted exclusions, zero failures and no unjudged forms.
- The Core is 2,207 lines, 136 decoder rows and 71 distinct dispatch handler cases. Its current source digest is `a5c4351a2d9b63ec7129ae46be43e017b79796e35559e5126a6109351923d423`. The public API is unchanged.
- Independent spec review found no remaining gaps after expanding preservation and fault-boundary checks. The standards review found no hard violations; it noted two non-blocking maintainability calls in `tools/vectors.py`: repeated per-family census verification and prepared-stage branches. Those patterns remain explicit so each frozen family gate is visible.

## Budget and verification

- B6 added 39 lines. The 36-form B7–B9 tail projects to 240 lines at the conservative B1 rate: 2,447 lines raw or 2,497 with the 50-line Phase 18 reserve, 20 lines inside both limits. Keeping the five selected tested-unsupported routes gives 2,414 lines or 2,464 with reserve, 53 lines inside both limits. The `PREF` route remains in scope.
- Final Release passed all 50 suites and fresh evidence validation in 42.64 seconds. Build identity: `dreamblast-7f4e1a034a1ac0de7e48b1a8ef86998eb6d91949612eccadebcb15b7606212ed`.
- Final Clang sanitizer passed all 50 suites and fresh evidence validation in 64.97 seconds. Build identity: `dreamblast-522129ce635d796be4df4f5e4c7dd9e06eef904ffbef186565b325955f317ef1`.
- The final B6 breadth and budget stage passed at 2,207 Core lines. The required-control ledger has 299 entries and raw-byte SHA-256 `014a062ca5c78ac6c1376b0bf33d9e7cfc1f9d8bdb6430d3dad4c0f5b0b1ec1d`. The pinned vector manifest SHA-256 is `011a6fda1733827456598bc0b70bdebe4e656dc5abc9eb659bb3cd3bd0871adc`.
- The pre-Core operation expectations cite Renesas *SH-4 Software Manual*, REJ09B0318-0600 Rev. 6.00, §§9.13, 9.17, 9.52 and 9.93, with transfer/alignment support from Table 7.3 and §§2.5 and 5.6.2(6). [Official manual](https://www.renesas.com/en/document/mas/sh-4-software-manual?language=en). Vector agreement is corpus evidence, not an original-hardware accuracy claim.

## Issues resolved

- The first serial probe exposed that `LDS.L` encodes its base register in bits 11:8. The handler was corrected to use that field before running the final vector judgment.
- The first registered Release run found a stale expected count for the exhaustive decode-set group. The count and raw ledger pin were updated, then Release and sanitizer were rerun against the final evidence.
- Review identified missing unrelated-state assertions and unmapped store faults. The direct tests were expanded to cover both MAC halves and both store boundaries; the final Release and sanitizer runs passed afterward.

## Next plan readiness

Plan 17-07 is complete. The measured budget permits Plan 17-08; no user action is needed before continuing.

---
*Phase: 17-integer-breadth*
*Completed: 2026-12-03*
