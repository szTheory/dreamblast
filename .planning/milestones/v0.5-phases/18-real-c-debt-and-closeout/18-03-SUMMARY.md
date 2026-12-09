---
phase: 18-real-c-debt-and-closeout
plan: 03
subsystem: testing
tags: [gcc, sh4, c-torture, outcome-manifest]

# Dependency graph
requires:
  - phase: 18-real-c-debt-and-closeout
    provides: Retained GCC archive/toolchain preflight and bounded guest runner
provides:
  - Complete GCC C torture classifications at -Os and -O0
  - First-run outcome floors and exact input/outcome manifest
  - Portable original controls for the GCC lane and freestanding stubs
affects: [18-04, 18-05, 18-06, 18-07, QUAL-05, QUAL-12]

# Actuals
actuals:
  tasks: 3
  commits: 1

# Tech tracking
tech-stack:
  added: []
  patterns: [closed GCC directive subset, temporary archive source cache, outcome floor from repeated guest state]

key-decisions:
  - "Resolve GCC target selectors from the pinned SH target contract; unsupported directive arity remains a named skip."
  - "Pin floors at observed pass counts only; repeat-budget conflicts and guest faults remain non-passing outcomes."
  - "Keep the corpus record local and ignored while committing only project-authored hashes, names, outcomes and evidence."

requirements-completed: []
coverage:
  - id: D1
    description: "All 1,692 pinned top-level C cases were classified once per optimization level with input hashes."
    requirement: QUAL-05
    verification:
      - kind: integration
        ref: .planning/phases/18-real-c-debt-and-closeout/18-GCC-FIRST-RUN.md
        status: pass
    human_judgment: false
  - id: D2
    description: "Repeated passing states agreed across distinct chunks; exact manifest drift and an actual decoder-mutant judgment were rejected."
    requirement: QUAL-05
    verification:
      - kind: integration
        ref: tests/fixtures/sh4/gcc_torture_outcomes.json
        status: pass
    human_judgment: false
  - id: D3
    description: "The portable tier ran the original GCC protocol, parser, stub and manifest controls without the archive or SH-4 toolchain."
    requirement: QUAL-12
    verification:
      - kind: integration
        ref: tests/required-controls.json
        status: pass
    human_judgment: false

# Metrics
duration: not fully measured
completed: 2026-12-04
status: complete
---

# Phase 18 Plan 03: GCC torture classification

**The complete GCC 16.2.0 C torture corpus now has exact classifications and measured pass floors at both optimization levels.**

## Task commit

- `09d89f9` — `feat(18-03): pin GCC torture outcome floor`

## Accomplishments

- Classified all 1,692 top-level cases at `-Os` and `-O0` using a closed
  directive and option policy, bounded source/include closure, and project
  freestanding headers and stubs.
- Pinned pass floors of 1,265 (`-Os`) and 1,224 (`-O0`) in the exact outcome
  manifest. Every input and named outcome is pinned by case; archive content
  and compiled program images remain outside Git.
- Repeated passing cases with distinct chunk sizes and exact exposed-state
  comparison. Five repeat-budget conflicts remain named failures and do not
  contribute to either floor.
- Added original native stub controls and an archive-lane SH guest self-check
  for normal return, `exit(7)`, and `abort()` at both levels.
- Added the GCC contract to the existing portable outside-program suite and
  pinned six new required control lines without changing the tier inventory.
- Tested a temporary Core copy with ADD-immediate changed to subtraction. The
  selected previously passing O0 case faulted, its judgment dropped the count
  below the floor, and `check-record` rejected the changed outcome.
- Kept the working Core unchanged at 2,294 lines. The complete results,
  identities, limits and remaining guest faults are in
  [18-GCC-FIRST-RUN.md](18-GCC-FIRST-RUN.md).

## Verification

- Full archive run: 1,692 cases per level; 55.316 seconds; repeat validation
  completed with the five explicitly excluded repeat-budget conflicts.
- `check-record`: accepted the exact 1,692/1,692 cases at both floors.
- Portable tier: all 36 suites passed in 35.40 seconds. The GCC contract's
  protocol, 25 directive, 12 native stub, 6 manifest, and 4 harness controls
  passed.
- Public-text and Linux portable controls passed after removing two private
  path literals from the portable runner and test fixture while preserving
  their runtime behavior.
- `git diff --check` passed before the implementation commit.

## Remaining limits

Four O0 programs reached the 100-million instruction limit without returning.
Two other cases ended on guest load/store faults; their exact cases and
addresses are recorded, and the cause remains open for Plan 18-05 triage. The
five repeat-budget conflicts cannot be resolved within the authorized per-case
maximum. They remain failed outcomes and stay outside the floors.

## Next

Plan 18-04 adds a revision-checked before/after throughput trial. Plan 18-05
must explicitly triage these corpus findings before the candidate is frozen.

---
*Phase: 18-real-c-debt-and-closeout*
*Completed: 2026-12-04*
