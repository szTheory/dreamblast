---
phase: 17-integer-breadth
plan: "10"
subsystem: cpu
tags: [sh4, integer-breadth, pref, b9, vectors]
requires:
  - phase: 17-09
    provides: B8 integer forms, offline-vector judging, and measured Core budget gate
provides:
  - Program-only PREF cache hint and explicit store-queue refusal
  - Direct B9 runtime controls for all candidate routes and profile restrictions
  - Updated Core budget, output controls, and pinned ledger history
affects: [17-11, 18]
requirements-completed: [INT-01, INT-02, INT-03]
plan_head_before: f4aa3ff
plan_head_after: e1d5c14
key-files:
  created:
    - .planning/phases/17-integer-breadth/17-10-SUMMARY.md
  modified:
    - .planning/phases/17-integer-breadth/17-BUDGET.md
    - src/db_cpu.c
    - tests/required-controls.json
    - tests/serial_capture.c
    - tests/test_system_probe.c
    - tools/verification.py
key-decisions:
  - "PREF is a program-profile cache hint: on modeled RAM it retires and advances PC without modeled state or data-bus changes."
  - "PREF operands in the manual's store-queue window stop as unsupported before mutation because this Core does not model store queues."
  - "Keep MAC.L, MAC.W, SLEEP, LDTLB, MOVCA.L, OCBI, OCBP, and OCBWB explicit unsupported stops."
completed: 2026-12-04
status: complete
---

# Phase 17 Plan 10: B9 Hints and Hard Cases

**PREF now executes as a program-only cache hint, with the store-queue path and the other eight B9 candidates kept explicitly unsupported.**

## Accomplishments

- Added one disjoint program-only PREF row. Cacheable RAM hints advance PC by two and retire once without changing guest state or issuing data-bus callbacks. Store-queue addresses from `0xe0000000` through `0xe3ffffff` stop before retirement or mutation.
- Added direct checks for every PREF Rn encoding, P0/P1 aliases and RAM endpoints, unaligned hints, both sides of the store-queue range, and older-profile refusals. The bus trace confirms that successful hints and store-queue refusals perform no data read or write.
- Kept MAC.L, MAC.W, SLEEP, LDTLB, MOVCA.L, OCBI, OCBP and OCBWB unsupported. Tests exercise every MAC register pair and every encoded Rn where present, in user and supervisor mode, and require unchanged state and zero data-bus events.
- Reconciled the decoder probe after PREF added a row. The program profile now covers 53,384 words; scene and diagnostic decode totals remain 30,018 and 14,865.
- The six B9 vector files were used for input census only: 3,000 records, 1,753 admitted and 1,247 excluded (494 privileged-in-user, 486 address-in-user, 267 unaligned-data). The three no-file forms are PREF and both MAC forms. PREF remains the single unjudged no-file form; its independent manual route is complete.
- The full offline result judge passed 151 registered files with 57,897 admitted and 17,603 excluded records. The manual-routed files and the unsupported B9 inputs are not represented as judged Core results.
- The final Release and Clang sanitizer checks each passed all 50 required tests, with fresh evidence validation. The B9 budget gate measured 2,294 Core lines, 154 decoder rows and 74 dispatch cases. The 50-line Phase 18 reserve gives a projected 2,344 total, below the 2,467 tripwire and 2,517 hard stop.

## Evidence identity and source

- Frozen candidate identity: `14a9bea3b342b81f94fa876d252206f0ec9d2d2e3d949191660bf3223179d18a`.
- Vector manifest SHA-256: `011a6fda1733827456598bc0b70bdebe4e656dc5abc9eb659bb3cd3bd0871adc`.
- Core source SHA-256: `f1ecc39e8c47acc0ae5c5bd3333595dc5744028f9deb626e8a01ec9deae76769` (four tracked `src/` and `include/` files).
- Required-controls ledger: 330 entries, pinned raw-byte SHA-256 `4b7fec8bbe58ec17f03123a21f317b9f00ba07f511dba3cf5d042e38ae7e45de`.
- Release completed in 40.93 seconds; sanitizer completed in 68.80 seconds. Both were run serially against the same source and ledger.
- PREF expectations were written before the Core row from the Renesas [SH-4 Software Manual](https://www.renesas.com/en/document/mas/sh-4-software-manual): §4.3.9 pp. 70–71, §4.6.3 pp. 79–80, and §9.74 p. 360. This cache hint does not establish broader hardware accuracy.

## Issues resolved

- The first full Release pass exposed a stale expected decoder row count. After correcting it, required-control checks exposed stale expected output for the new unjudged no-file form and exhaustive decoder check count. Those expected values and the raw ledger pin were updated before the final Release and sanitizer pair; both final runs passed.

## Next plan readiness

Plan 17-10 is complete. Plan 17-11 remains within the authorized Phase 17 scope and reconciles all 109 dispositions into the final evidence report. Phase 18 has not started.

---
*Phase: 17-integer-breadth*
*Completed: 2026-12-04*
