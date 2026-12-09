---
phase: 25-bounded-elf32-parser-and-flatten
plan: 04
subsystem: loader
tags: [c17, elf32, mutation-testing, untrusted-input, loader-only, no-sanitizer]

requires:
  - phase: 25-bounded-elf32-parser-and-flatten
    provides: "loader/dreamblast_elf.{h,c} and the shared tests/elf_loader_cases.h fixture header"
provides:
  - "tests/elf_loader_mutant_harness.c: loader-only harness building one synthesized case per group"
  - "tests/fixtures/sh4/elf_mutants.json: 14 exact-once named mutants, each naming the reason it must stop producing"
  - "tests/test_elf_mutation_lane.py: loader-only cc -O1 lane with a baseline, 14 kills and eight self-controls"
affects: [25-03, 27]

actuals:
  tokens: 8952
  tasks: 2
  commits: 2
  plan_head_before: b2616e51e237e0f0cd1c39e105908c4b39196ee0
  plan_head_after: 656f18169e89cb0106984ca80365d5769137f288

tech-stack:
  added: []
  patterns:
    - "Loader-only mutation lane: loader/*.c plus one harness under plain cc -O1, never the Core and never a sanitizer"
    - "One distinct harness case per mutant, grouped by guarded rule, so a kill is attributable to its group and case"
    - "Refusal cases canary the output buffer and require it byte-for-byte unchanged"

key-files:
  created:
    - tests/elf_loader_mutant_harness.c
    - tests/fixtures/sh4/elf_mutants.json
    - tests/test_elf_mutation_lane.py
  modified: []

key-decisions:
  - "The harness holds no oracle: expected status, reason, offset and canary come from the shared case tables and literals in the harness, while the lane only judges the kill's group and case"
  - "Mutant weaknesses were chosen so every mutated copy still compiles warning-free; comparisons keep every variable in use (for example the overlap mutant keeps a_end in the condition)"
  - "The sum-instead-of-difference mutant sums the two span endpoints, which safely turns a valid image into a span_too_large refusal instead of reaching an out-of-bounds read"
  - "The phnum off-by-one mutant is killed by a wrong acceptance, not a crash, because the plan segment array carries spare slots"
  - "The lane builds its own loader-only compile/judge/run_mutant primitives from the shared mutation_lane primitives rather than the Core-hard-coded ones"

patterns-established:
  - "Eight counted self-controls: zero-match, two-match, unchanged-text, comment-only, wrong-literal, group-mismatch, case-mismatch and isolation"
  - "A baseline unmutated copy passes every harness group before any kill counts, so a broken environment cannot fake kills"

requirements-completed: [ELF-04, VER-06]

coverage:
  - id: D1
    description: "A loader-only harness builds distinct synthesized cases per group and reports FAIL group=<g> case=<id> on a wrong result, with refusal cases proving the canaried output buffer is untouched"
    requirement: "ELF-04"
    verification:
      - kind: unit
        ref: "python3 -I tests/test_elf_mutation_lane.py --cc cc --loader loader"
        status: pass
    human_judgment: false
  - id: D2
    description: "Fourteen named mutants of loader/dreamblast_elf.c die in the exact group and case their rows name, the baseline passes, and eight self-controls reject their failure modes"
    requirement: "VER-06"
    verification:
      - kind: unit
        ref: "python3 -I tests/test_elf_mutation_lane.py --cc cc --loader loader"
        status: pass
    human_judgment: false

duration: 8min
completed: 2026-12-09
status: complete
---

# Phase 25 Plan 04: Loader Mutation Lane Summary

**A loader-only mutation lane that kills 14 named weakenings of `dbelf_flatten` — one per guarded rule — in their exact group and case, with a passing baseline and eight counted self-controls over plain `cc -O1`**

## Performance

- **Duration:** 8 min
- **Started:** 2026-12-09T18:53:20Z
- **Completed:** 2026-12-09T19:01:44Z
- **Tasks:** 2
- **Files modified:** 3 (all created)

## Accomplishments
- `tests/elf_loader_mutant_harness.c` builds one synthesized case per group from the shared `elf_loader_cases.h` data, calls `dbelf_flatten` and prints `FAIL group=<g> case=<id> <detail>` on the first wrong result. Refusal cases assert the exact status, reason, `reason_file_offset` and a byte-for-byte unchanged `0xA5` output buffer.
- `tests/fixtures/sh4/elf_mutants.json` holds 14 existing-code rows whose anchors are exact-once excerpts of `loader/dreamblast_elf.c`; each row names the refusal or acceptance its weakening must stop producing.
- `tests/test_elf_mutation_lane.py` compiles only `loader/*.c` plus the harness with plain `cc -O1 -Wall -Wextra -Wpedantic` (no Core, no `db_internal.h`, no sanitizer), requires the unmutated baseline to pass first, then kills all 14 mutants in their named group and case.
- Eight counted self-controls reject a zero-match anchor, a two-match anchor, an unchanged text, a comment-only edit, a wrong expected literal, a wrong group, a wrong case, and any command line naming a network or package tool.
- Measured run: `PASS: elf_mutation_lane baseline=pass killed=14/14 self-controls=8/8`, 0.5 s wall at four workers.

## Task Commits

Each task was committed atomically:

1. **Task 1: Author the loader-only harness and the 14-row mutant table** - `5a9d44d` (feat)
2. **Task 2: Author the mutation lane with baseline, 14 kills and eight self-controls** - `656f181` (feat)

**Plan metadata:** the docs commit that records this summary.

## Files Created/Modified
- `tests/elf_loader_mutant_harness.c` - Public-API-only loader harness: 8 groups, 14 named cases, `--group NAME`, one `PASS:` line.
- `tests/fixtures/sh4/elf_mutants.json` - 14-row named-mutant table (`id`, `file`, `anchor`, `replacement`, `group`, `case`, `status`, `lands_with`, `non_equivalence`, `repinned`).
- `tests/test_elf_mutation_lane.py` - Loader-only lane: baseline, `ThreadPoolExecutor` kills, per-mutant output, eight self-controls, `--only`/`--workers`/`--cc`/`--loader`.

## Decisions Made
- The harness uses the route constants the loader actually checks: the reserved-region case puts the segment at `0x8c000000`, and the address cases use an even but mismatched paddr and an odd vaddr so the intended rule fires first.
- `sum-instead-of-difference` sums the span endpoints rather than rewriting a file-bounds difference; this keeps the mutant safe (no out-of-bounds commit) while a valid image is refused as `span_too_large`.
- `phoff-eq-length-accepted` widens the table-bytes comparison by one record, so a header table starting at the file end falls through to `no_load_segment` instead of an out-of-bounds read.
- `memsz-cap-dropped` replaces the span-cap condition with `if (0)`; the mutant is killed by a `DBELF_CAPACITY` status instead of `DBELF_REFUSED`.
- The lane reuses only the Core-independent `bounded`/`read_text`/`module`/`absolute`/`apply_mutation`/`CC_FLAGS` primitives from `tests/mutation_lane.py`; the loader tree, compile, judge and run_mutant are loader-local.

## Deviations from Plan

None - plan executed as written. One mutant row was tightened during task 2 so the weakened copy still compiles warning-free (see Issues Encountered).

## Issues Encountered
- The first `overlap-dropped` replacement (`b_start < a_start`) left `a_end` unused, so the mutated copy compiled with `-Wunused-variable`; the lane correctly refused to count a compiling warning as a build. The condition now also keeps `b_start < a_end && b_start < a_start`, preserving the identical-start miss and compiling clean. Corrected in the task 2 commit.
- The scratch tree initially omitted the shared `tests/elf_loader_cases.h`, so the baseline compile failed; `make_tree` now writes that header into the scratch `tests/` directory.

## Known Stubs
None. Every group and case is exercised; the lane is not yet registered with `add_test` because the later inventory plan performs that edit.

## Threat Flags
None beyond the plan's threat model. The lane directly pins T-25-31..T-25-38 and T-25-40: the arithmetic, capacity, header, segment, table, address, overlap and entry groups each kill the mutant that weakens their guard, and the isolation self-control forbids package and network tools (T-25-SC).

## User Setup Required
None - no external service configuration required.

## Next Phase Readiness
- The loader lane is complete and green: baseline pass, 14/14 kills, 8/8 self-controls, no repository writes.
- No ELF or flat binary is committed; every input is synthesized at test time.
- The lane's canonical `add_test` registration and inventory arithmetic remain for the later Phase 25 inventory plan.

## Self-Check: PASSED

- `tests/elf_loader_mutant_harness.c` FOUND
- `tests/fixtures/sh4/elf_mutants.json` FOUND
- `tests/test_elf_mutation_lane.py` FOUND
- Commit `5a9d44d` FOUND
- Commit `656f181` FOUND

---
*Phase: 25-bounded-elf32-parser-and-flatten*
*Completed: 2026-12-09*
