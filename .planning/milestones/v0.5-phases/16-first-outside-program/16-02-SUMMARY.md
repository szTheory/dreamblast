---
phase: 16-first-outside-program
plan: "02"
subsystem: testing
tags: [outside-program, gate, sh4, scif, manual-citations, runner]
requires:
  - phase: 16-first-outside-program
    provides: admission path, pinned 448-byte text, record-first hash pins (plan 01)
provides:
  - 16-GATE.md closing numbers, program survey, manual citations, accept table and stop conditions (no verdict)
  - 16-FIRST-READER.md fifteen hand-derived proposals (class M and S) with derivations
  - tools/outside_run.c and target db-outside-run (public-API runner, one JSON line)
  - 16-RED-RESULT.md observed stops of the unchanged Core
affects: [16-03]
status: complete
actuals:
  tokens: 10000
  tasks: 3
  commits: 3
plan_head_before: e86da21d7a9b68de4d6cbd73d7ff57d44ce77f7b
plan_head_after: b2c5f2febf937e2f3515cb7a41420f60f6505273
tech-stack:
  added: []
  patterns:
    - "expected values committed before any Core change and never taken from a Core result"
    - "public-API runner reports the first run only; exit code 0 budget, 4 other stop, 3 refused, 5 harness failure"
key-files:
  created:
    - .planning/phases/16-first-outside-program/16-GATE.md
    - .planning/phases/16-first-outside-program/16-FIRST-READER.md
    - .planning/phases/16-first-outside-program/16-RED-RESULT.md
    - tools/outside_run.c
  modified:
    - CMakeLists.txt
key-decisions:
  - "No stop condition was observed by the first reader; the verdict line is intentionally not written (plan 16-03 owns it)"
  - "The software manual was read under the same research terms as the hardware manual, recorded as a note"
requirements-completed: []
---

# Phase 16 Plan 02: Gate survey and first reader Summary

The first half of the hard gate is on record: the Phase 15 numbers equal the verification record, the program's needs are surveyed and cited to manual pages read this session, the first reader's fifteen expected values are committed before any Core change, and the unchanged Core is recorded failing on the program. No verdict and no literals file exist.

## What was done

- **Task 1 (3736176).** `16-GATE.md`. Closing numbers measured from the tree: Core 1,519 lines, 48 judged forms, 14,038 admitted and 9,962 excluded vectors, 7 rules, unjudged 0, 44 suites before this phase (46 now), 135 control entries before the first pin (150 now), last src/include commit 135786e. All equal 15-VERIFICATION.md. Survey: 15 undecoded forms with static and executed counts (140 of 326 retired instructions), 2 dead-only forms (CMP/PZ, MOV.B @(disp,Rm),R0), reused-form counts (186), all 61 device accesses by address, width, direction and value, 13 alias fetches, 3 PC-relative alias reads, the single stack write, and every delay slot. The hardware manual copy hashed to the pin (`eaca2e6b...e95bc`), so its pages are cited: P1/P2 pp.79 to 82, CCR pp.113 to 116, slot rule p.173, SCIF registers pp.729 to 756 including the SCBRR2 formula on p.745. Each of the 15 forms carries a software manual section and page.
- **Task 2 (8631c28).** `tools/outside_run.c` and the CMake target `db-outside-run` (public header only). The portable check passes with it (34 of 34 tests, `PASS: fresh executed evidence validated; tier portable`). The unchanged Core: scene profile stops UNSUPPORTED_OPCODE (stop 1) at 0x8C010004 after 2 retired on OR Rm,Rn; the diagnostic profile refuses the load (image over the 256-byte cap), exit 3; the same stop at 0x8C020004 with load 0x8C020000.
- **Task 3 (b2c5f2f).** `16-FIRST-READER.md`: 15 rows (greeting bytes, length 15, SCBRR2 26, exit after 326 retired, the 15 store indices 131 + 12(k-1), the visibility formula, nine final-register rows), each with a derivation from the survey. Labelled as proposals; no verdict.

## Verification

| Check | Result |
|---|---|
| `git diff --quiet HEAD -- src include` | holds at every commit |
| Portable check, build-p16-portable | PASS, 34 of 34 |
| Runner on the program, scene profile | `"stop":1`, retired 2 |
| Gate headings (5) and no PASSED line | present; absent |
| First-reader rows | 15 unique ids |
| Literals file | absent |
| No instruction address followed by a mnemonic in the gate record | grep finds none |

## Deviations from Plan

**1. [Finding, not an error] The research's red-run prediction for load 0x8C020000 differs.** It predicted a stop at 0xAC01000A after 5 retired; the observed stop is 0x8C020004 after 2 retired, on the same OR form, because the OR that builds the alias address is itself undecoded. Recorded in 16-RED-RESULT.md as a finding.

**2. [Note] Software manual read.** Amendments A-06 and A-11 name only the hardware manual. The per-form citations the plan requires come from the SH-4 software manual, read under the same terms (agent research of a cited public page, ignored directory, not committed, no project details in the request). Its hash (`577a998d...b1e7`) equals the research's record. Recorded in 16-GATE.md.

**3. [Disclosure] Cross-check script.** Besides the hand count I ran a small throwaway interpreter outside the repository (not the Core, not committed) over the same bytes; it agreed on 326, the 15 store indices, 61 accesses and the final registers. This lessens the first reader's independence only in the way the plan already accepts: the values are proposals and plan 16-03 re-derives independently.

Otherwise the plan was executed as written.

## Known Stubs

None.

## Threat Flags

None. The runner is a bounded reader of one operator-named file loaded as data under a budget cap; it adds no network use.

## Self-Check: PASSED

- Files present: 16-GATE.md, 16-FIRST-READER.md, 16-RED-RESULT.md, tools/outside_run.c.
- Commits present: 3736176, 8631c28, b2c5f2f.
