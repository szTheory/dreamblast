---
phase: 17-integer-breadth
plan: "11"
subsystem: cpu-evidence
tags: [sh4, integer-breadth, vectors, evidence]
requires:
  - phase: 17-10
    provides: B9 runtime behavior, offline judgment, and measured Core budget
provides:
  - Final witnessed dispositions for all 109 frozen candidates
  - Source-bound breadth evidence and public corpus limitation statement
  - Final Release and Clang sanitizer verification for Phase 17
affects: [18]
requirements-completed: [INT-01, INT-02, INT-03]
plan_head_before: 3441be2
plan_head_after: b20c7e6
key-files:
  created:
    - .planning/phases/17-integer-breadth/17-11-SUMMARY.md
    - .planning/phases/17-integer-breadth/17-VERIFICATION.md
  modified:
    - .planning/phases/17-integer-breadth/17-EVIDENCE.md
    - .planning/STATE.md
    - .planning/ROADMAP.md
    - .planning/REQUIREMENTS.md
    - docs/verification.md
    - tools/vectors.py
    - tests/test_vectors.py
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - All 109 frozen forms have one vector, manual, or tested-unsupported route; unresolved candidates are zero.
  - The final report is required by the breadth action and is checked against current source and the tested Release harness.
  - Stop at the Phase 18 boundary; do not begin Phase 18 in this closeout.
completed: 2026-12-04
status: complete
---

# Phase 17 Plan 11: Final Evidence Reconciliation

**Phase 17 is complete with all frozen integer-form routes accounted for, final offline evidence recorded, and the 50-line Phase 18 reserve intact.**

## Accomplishments

- Reconciled all 109 frozen candidates against 167 manifest files. The final breadth action passed with 109 candidates, 167 files, zero unresolved candidates, and a source-bound final appendix.
- Recorded the result-judged corpus separately from the input-only census: 151 files / 75,500 records, with 57,897 admitted and 17,603 excluded; 16 input-only files / 8,000 records, with 4,006 admitted and 3,994 excluded. Combined: 167 files / 83,500 records, 61,903 admitted and 21,597 excluded.
- Accounted for 88 vector-result routes, 3 manual routes and 18 tested-unsupported routes. Five candidates have no manifest file; PREF remains the one unjudged result form and has a manual route. All candidate forms are resolved.
- Kept exclusions explicit by rule: TRAPA 500, privileged-in-user 7,271, enters-user-mode 384, RTE slot old-bank 65, unaligned-fetch 1,011, address-in-user 486, unaligned-data 11,877, and self-branch 3.
- Published a qualified public statement describing agreement with the admitted subset of the emulator-generated corpus at its pinned revision. No vector contents or private planning locator are included in the public text.
- Added a required final evidence appendix and final-gate option. The final B9 gate on the tested Release harness passed and checked the appendix, report counts, routes, and current Core identity.
- Full Release passed all 50 required tests in 45.67 seconds. Clang sanitizer passed all 50 in 76.36 seconds. The checks ran serially against the same source and 338-entry control ledger (SHA-256 1a716ab55b543e511fc88a715a101bcac752ce9f48d64f5620059b8ba9682e95).
- Final Core identity is SHA-256 f1ecc39e8c47acc0ae5c5bd3333595dc5744028f9deb626e8a01ec9deae76769 at 2,294 tracked src/ and include/ lines. The 50-line Phase 18 reserve projects 2,344 lines, below the 2,467 tripwire and 2,517 hard limit.
- Both final check records contained 117 verification-source entries, and every entry matched between Release, sanitizer and the current working source. Their sorted aggregate SHA-256 is 0e28515f64f2649c6ca6a28ddf439ec93dd8dbc14b56cc32e0c1705ae487b241.
- Final standards and specification reviews of source commit b20c7e6 found no remaining issues. The duplicated B2–B9 validator mapping was consolidated; the missing final appendix was made mandatory; a local planning link was removed from public docs after the public-text check identified it.
- Phase 17 goal-backward verification passed all five roadmap success criteria and INT-01, INT-02 and INT-03. The complete verification is in 17-VERIFICATION.md.

## Issues resolved

The first full Release attempt exposed a public-text contract failure because docs/verification.md linked to a private .planning path. The link and unused path constant were removed, the public-text check passed, and the final Release and sanitizer pair then passed all 50 tests. No source changes followed the final code identity.

## Limitations

The vector result establishes agreement only with the admitted subset of an emulator-generated SH-4 corpus; it does not establish Dreamcast hardware accuracy. Excluded records, manual routes, unsupported stops, and the absent PREF vector file remain distinct in the evidence. Phase 18 owns the Linux/GCC and remaining milestone closeout work.

## Boundary

Plan 17-11 and Phase 17 are complete. Work stops here at the Phase 18 boundary; Phase 18 has not started.

---
*Phase: 17-integer-breadth*
*Completed: 2026-12-04*
