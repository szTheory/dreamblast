---
phase: 12-system-state-and-exception-entry-tracer
plan: "01"
subsystem: sh4-core
tags: [sh4, exception-entry, trapa, rte, sr-bank, p4-window, dormant-equivalence, installed-consumer]

requires:
  - phase: 11-compiled-qualification
    provides: scene profile, installed/relocated consumer flow, admitted 172- and 216-byte compiled guests
provides:
  - dormant-equivalence guard recorded from the unmodified Core (22 programs, two tiers)
  - manual-cited literals file with a recorded red run that precedes the first src commit
  - scene-profile SR/VBR/SSR/SPC/SGR state, TRAPA entry at VBR+0x100, RTE with slot under restored SR and bank
  - private P4 kind for TRA/EXPEVT/INTEVT (guest 32-bit aligned access only; observer still refuses)
  - installed and relocated system-consumer with three named-reason controls
affects: [12-02 breadth plan, phase 13 interrupt acceptance, QUAL-01 and QUAL-03 evidence]

plan_head_before: acb828d6dce85aedd6a656a304d68906d44213cc
plan_head_after: 43635d9d532a27eae48422b73b8df7a8dd376bdf
commits: 4
actuals:
  tokens: 55182
  tasks: 3
  commits: 4

tech-stack:
  added: []
  patterns:
    - "one scene-gated helper (execute_system) reached only from the final decode arm"
    - "single SR writer (set_sr) that swaps R0-R7 only when RB changes"
    - "named-reason checker: pass | missing-output | stop:NAME pc= opcode= | mismatch:FIELD observed="
    - "literals and red run committed before any src/ edit"

key-files:
  created:
    - tests/dormant_runner.c
    - tests/test_dormant_equivalence.py
    - tests/fixtures/sh4/dormant_equivalence.json
    - tests/fixtures/sh4/system_literals.json
    - tests/test_system_state.c
    - tests/consumer/system.c
  modified:
    - src/dreamblast.c
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - tests/consumer/CMakeLists.txt
    - tests/test_package.py

key-decisions:
  - "Dormant equivalence is recorded once against the unmodified Core and compared per program; the recorded Core and header digests are provenance only, so later Core edits stay passable exactly when they are dormant"
  - "Only the forms the plan lists for the tracer are decoded (LDC Rm,SR; LDC Rm,VBR; STC SR/VBR/SSR/SPC/SGR; TRAPA; RTE); every other system encoding keeps UNSUPPORTED_OPCODE for 12-02"
  - "Refusals (LDC SR with MD=0, TRAPA with BL=1, RTE with SSR.MD=0) return before any mutation and reuse the existing UNSUPPORTED_OPCODE stop with fault_address 0"
  - "Execution happened on branch gsd/phase-12-system-state-and-exception-entry-tracer because the commit guard classes main as protected"

requirements-completed: [SYS-01, SYS-02, SYS-03, SYS-04]

coverage:
  - id: D1
    description: "Dormant-equivalence guard: 22 existing programs keep their recorded pre-change state across the Core change (SYS-03)"
    requirement: SYS-03
    verification:
      - kind: integration
        ref: "ctest dormant_equivalence and dormant_equivalence_compiled (tests/test_dormant_equivalence.py, 6 mutation controls)"
        status: pass
    human_judgment: false
  - id: D2
    description: "Manual-cited literals file with recorded red run committed before the first src/ commit (D-12-14)"
    requirement: SYS-02
    verification:
      - kind: other
        ref: "git merge-base --is-ancestor 5b71e29 97751d8 plus the literals JSON assertion command in the plan"
        status: pass
    human_judgment: false
  - id: D3
    description: "TRAPA entry at VBR+0x100 and RTE with slot under the restored SR and bank, observed through the public API (SYS-01 slice, SYS-02)"
    requirement: SYS-02
    verification:
      - kind: unit
        ref: "ctest system_state (tests/test_system_state.c test_tracer, 4 ad hoc Core mutations each caught with a distinct reason)"
        status: pass
    human_judgment: false
  - id: D4
    description: "Installed and relocated system-consumer reproduces the tracer; wrong-vector, wrong-literal and missing-output controls fail with distinct observed reasons"
    requirement: SYS-02
    verification:
      - kind: integration
        ref: "ctest installed_consumer (JOURNEY system installed, JOURNEY system relocated) and system_state CONTROL lines"
        status: pass
    human_judgment: false
  - id: D5
    description: "Diagnostic profile unchanged for the tracer encodings, observer refuses P4, header and API revision 5 byte-identical (SYS-03, SYS-04 slice)"
    requirement: SYS-04
    verification:
      - kind: unit
        ref: "ctest system_state test_diagnostic_and_observer_refusals; git diff --exit-code f7c0729 -- include"
        status: pass
    human_judgment: false

duration: 18min
completed: 2026-11-23
status: complete
---

# Phase 12 Plan 01: System State and Exception Entry Tracer Summary

**An original hand-assembled scene guest sets VBR, executes TRAPA #0x15, observes SPC/SSR/SGR/TRA/EXPEVT/INTEVT and a zeroed bank-1 from its handler at VBR+0x100, returns with RTE whose slot runs under the restored SR and bank, and does so identically through the in-tree public API and through an installed and relocated SDK consumer, with the Core change proven dormant for 22 existing programs.**

## Performance

- **Duration:** about 18 min wall clock (agent start was not stamped; estimated from the first scratch file to the last check)
- **Started:** 2026-11-23T18:15 local (approximate)
- **Completed:** 2026-11-23T18:35 local (approximate)
- **Tasks:** 3 of 3 (4 task commits: Task 2 is a RED commit and a GREEN commit)
- **Files modified:** 12 (6 created, 6 modified), plus planning files

## Accomplishments

- Dormant equivalence (D-12-04) is the first Phase 12 commit and touches neither `src/` nor `include/`: a public-API runner records registers, RAM/VRAM/sound digests, PVR/Maple/AICA words, framebuffer and PCM digests for bulk and one-instruction runs of both `scene_framebuffer` cases, the interactive guest, the 16 scene programs in `tests/test_compiled_cpu.c`, the diagnostic mailbox and the admitted 172- and 216-byte compiled images. Both suites stay green after the Core change.
- Literals first (D-12-14): `system_literals.json` has 159 entries with document/section/table/page citations, kind M/S/D, second reader where read, mask/match and xs per encoding, neighbour exclusions and an independence limit. The red run against the unmodified Core is recorded in it, and its commit is a strict ancestor of the first `src/` commit.
- Core: scene-gated SR/VBR/SSR/SPC/SGR/EXPEVT/INTEVT/TRA state, one `set_sr` writer with RB bank swap, `LDC Rm,SR` (MD=0 refused atomically), `LDC Rm,VBR`, `STC` SR/VBR/SSR/SPC/SGR, TRAPA entry, RTE restoring SR and bank at RTE time, a scene-gated slot predicate, and a private P4 kind for the three registers with explicit `allow_system` plumbing. Header and API revision 5 are byte-identical to f7c0729.
- The same guest and reason grammar run through an installed and a relocated SDK prefix with the original hidden; the three controls fail with three distinct observed reasons in the consumer and in `system_state`.

## Task Commits

1. **Task 1: Dormant equivalence against the unmodified Core** - `3dc75da` (test)
2. **Task 2: Tracer - literals and red run first, then Core entry and return**
   - RED: `5b71e29` (test) literals file, unregistered suite, recorded red run
   - GREEN: `97751d8` (feat) Core change, suite registered
3. **Task 3: Installed and relocated SDK with controls** - `43635d9` (test)

**Plan metadata:** the docs commit that carries this file (docs: complete plan)

## Red Run (Task 2, commit 5b71e29)

- Command: `cc -std=c17 -Wall -Wextra -Wpedantic -Werror -Iinclude -Ibuild-v04/generated/Release tests/test_system_state.c src/dreamblast.c -o build-v04/red-system-state && build-v04/red-system-state`
- Core: `src/dreamblast.c` sha256 `96cd7fb0dc56c28d54f30a7130045aed0b19ffaa42434051eaf3d6274e88bd1d` (identical to f7c0729)
- Result: exit 1; `stop=DB_STOP_UNSUPPORTED_OPCODE retired=1 pc=0x8C010002 opcode=0x482E fault=0x00000000` (the first LDC, `LDC R8,VBR`, after the one retired `MOV.L`)
- First failing line: `tests/test_system_state.c:580: tracer reason=stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C010002 opcode=0x482E`
- Semantic assessment: the target tracer test ran and failed on the planned reason (the first system instruction is refused), not on a compile, load or fixture fault.

## Files Created/Modified

- `tests/dormant_runner.c` - strict-C17 public-API recorder (bounded image read, FNV-1a-64 regression digests)
- `tests/test_dormant_equivalence.py` - driver: unedited encoders through `runpy`, strict JSON, six mutation controls
- `tests/fixtures/sh4/dormant_equivalence.json` - recorded pre-change state, labelled regression evidence and not an oracle
- `tests/fixtures/sh4/system_literals.json` - literal table, red run, independence limit
- `tests/test_system_state.c` - tracer guest, `check_tracer`, P4 round trip, diagnostic refusals, slot rule, controls
- `src/dreamblast.c` - tracer subset of the system-state model (scene profile only)
- `tests/consumer/system.c`, `tests/consumer/CMakeLists.txt`, `tests/test_package.py` - installed/relocated consumer and package case
- `CMakeLists.txt`, `tests/required-suites.json`, `tests/test_scene_qualification.py` - registration, with the hard-coded inventory extended in every commit that changed the suite list

## Decisions Made

- Recorded dormant provenance hashes are metadata only (as the plan specifies); equality of observed state per program is the pass condition.
- One-instruction runs use K equal to the full budget for every program: single-stepping 614,440 instructions costs about 12 ms, so the recorded split-equality covers the whole program rather than a prefix.
- Dormant coverage was widened beyond the plan minimum with an AICA register digest, a sound-RAM digest and the diagnostic mailbox program, because the interactive guest drives AICA state and the diagnostic profile must stay unchanged (D-12-01).
- The `tests/test_compiled_cpu.c` programs are selected by a pinned name list, so a later edit of its diagnostic `added[]` array (12-02) does not disturb the recorded set.
- The consumer's expected-value table is named `consumer_system_tracer_expected`, keeping the `suite_system_*` prefix reserved for suite-only tables (naming rule in the plan).

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Commit guard classes `main` as protected**
- **Found during:** pre-commit assertion before Task 1
- **Issue:** `gsd query git.base-branch --is-protected main` returned `true` and `git.allow_default_branch_commits` is not set in the project config. The guard requires HALT on a protected branch. The orchestrator dispatched this plan onto the main working tree.
- **Fix:** Created and checked out `gsd/phase-12-system-state-and-exception-entry-tracer` (the project's configured `git.phase_branch_template`) from `acb828d` before any commit. No config file was edited and nothing was committed to `main`. Tracked planning changes (`STATE.md`, `ROADMAP.md`, this summary) are committed on the same branch.
- **Next actor:** the orchestrator or owner. Either fast-forward `main` (`git checkout main && git merge --ff-only gsd/phase-12-system-state-and-exception-entry-tracer`) or set `git.allow_default_branch_commits: true` before dispatching 12-02. Plan 12-02 will hit the same guard on `main`.
- **Files modified:** none (branch only)
- **Commit:** n/a

**Total deviations:** 1 auto-fixed (1 blocking). **Impact:** commit lineage lives on a phase branch; content, order and tests are as planned.

### Additions within the plan's scope (not rule deviations)

- `test_p4_roundtrip` in `system_state`: guest stores and loads of the three P4 registers with a VRAM digest guard, because the plan's "exact three-address P4 path" had no write-side check in its behaviour list.
- Four ad hoc Core mutations (SPC without +2, RTE that never restores RB, wrong handler offset, TRA without the shift) were compiled in the scratchpad against the committed suite to confirm the oracle is sensitive. They are not committed.

## Execution evidence

Environment: AppleClang 21.0.0.21000101, arm64 Darwin, Release, CMake build dir `build-v04`.

**Baseline before any change:** `DREAMBLAST_BUILD_DIR=build-v04 sh scripts/check.sh` exit 0, 22/22 suites, ctest total 13.01 s.

**Task 1**
- Record: `python3 -I tests/test_dormant_equivalence.py --group all --runner build-v04/db-dormant-runner --compiled-manifest build-phase9/guest/manifest.json --interactive-manifest build-phase10/guest/manifest.json --record` printed `RECORDED 22 programs` in 1.28 s, against a Core identical to f7c0729 (`git diff --exit-code f7c0729 -- src include` exit 0; `src/dreamblast.c` sha256 `96cd7fb0...88bd1d`, header sha256 `85dbfdc3...5ffb4`).
- `ctest -R '^(dormant_equivalence|dormant_equivalence_compiled|scene_qualification_contract)$'`: 3/3 passed (1.23 s, 0.24 s, 0.07 s).
- Full check: exit 0, 24/24 suites, ctest total 14.39 s, `PASS: fresh executed evidence validated`.
- Benchmark baseline (`python3 -I tools/measure.py --build-dir build-v04 --config Release --samples 10 --output build-v04/measurement-before.json`, uncommitted): median 7.197 ms for chunk 1,000,000 (1 call, 138.94 M retired instructions per host second) and median 7.032 ms for chunk 1,000 (1,000 calls, 142.22 M/s), 10 samples each, AppleClang 21.0.0.21000101.

**Task 2**
- Red run: see above (exit 1, UNSUPPORTED_OPCODE at 0x8C010002, opcode 0x482E).
- After the Core change: `ctest -R` over the 12-suite subset passed 12/12 in 3.94 s (`system_state` 0.02 s, `installed_consumer` 2.30 s, `dormant_equivalence` 1.23 s, `dormant_equivalence_compiled` 0.24 s).
- Ordering check: literals commit `5b71e296e91d7ccd01087f6b4f2f678188ce9554` is a strict ancestor of the first src commit `97751d8e552e37a65ae2f14d3209786f6b827ce8` (`git merge-base --is-ancestor` exit 0).
- `git diff --exit-code f7c0729 -- include tests/test_cpu.c tests/test_scene_framebuffer.c tests/test_interactive_devices.c tools/encode_scene_fixture.py tools/encode_interactive_fixture.py tests/consumer/compiled.c tests/consumer/interactive.c tests/fixtures/sh4/compiled.c tests/fixtures/sh4/compiled_interactive.c tests/fixtures/sh4/compiled.ld tests/fixtures/sh4/cpu.json tests/fixtures/sh4/scene_framebuffer.json tests/fixtures/sh4/interactive.json tests/fixtures/sh4/compiled.json tests/fixtures/sh4/compiled_interactive.json` exit 0, no output.
- Literals assertion command from the plan printed `literals ok 159`.
- Full check after the Core change: exit 0, 25/25 suites, ctest total 14.43 s.
- Oracle sensitivity (ad hoc, uncommitted): SPC=pc gave `missing-output`; RTE that never restores RB gave `mismatch:after_r0 observed=0x00000000`; handler offset 0x104 gave `mismatch:entry_r1_2 observed=0x00000000`; TRA without the shift gave `mismatch:tra observed=0x00000015`.

**Task 3**
- `ctest -V -R '^(system_state|installed_consumer)$'`: exit 0, `JOURNEY system installed` count 1, `JOURNEY system relocated` count 1.
- `build-v04/db-system-state` exit 0 with exactly one each of `CONTROL wrong-vector reason=stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C00FE00 opcode=0x0000`, `CONTROL wrong-literal reason=mismatch:tra observed=0x00000054`, `CONTROL missing-output reason=missing-output`.
- Final full check: exit 0, 25/25 suites, ctest total 15.01 s, `PASS: fresh executed evidence validated`. `check_total_seconds` 15.97 per the later measurement record.
- Informational benchmark after the tracer (same configuration, uncommitted `measurement-after-12-01.json`): medians 7.522 ms (chunk 1,000,000) and 7.322 ms (chunk 1,000), +4.5% and +4.1% against the baseline. This is inside the roughly 10% noise recorded in research; no regression or improvement is claimed. The phase-closeout before/after comparison belongs to 12-02.

**Core growth**
- `git diff --numstat f7c0729 -- src include`: `109  9  src/dreamblast.c`, no header change. `src/dreamblast.c` 859 to 959 lines, header 144 lines, 1,103 combined (planning bound 1,200).

## Gate G12 status

- No stop condition was reached. The sourced TRAPA entry needs no FPU, MMU, cache or Holly/ASIC state. The RTE slot/bank expectations (`tracer-after-r0`, `tracer-after-r1`, `tracer-entry-r1-2`) were written from SH7750 p.210 with ADCS 7182230F pp.425-426 as second reader before the Core edit existed (red run first), so the oracle does not depend on the implementation.
- First G12 evidence: TRAPA entry and RTE return pass through the installed and the relocated SDK consumer. G12 is not claimed passed until 12-02 also passes the .L and SGR breadth through the consumer.
- Independence limit: all literals are author-derived from the manual (second source read by the same author). This is QUAL-03 input, not an independent oracle.

## Issues Encountered

- None blocking beyond the branch deviation above.
- Not exercised by 12-01 tests, by design (12-02 owns them): `LDC Rm,SR` (valid value, RB flip, MD=0 refusal), `RTE` with SSR.MD=0, `TRAPA` with BL=1, ILLEGAL_SLOT for RTE and the LDC SR forms, the P4 neighbour/width/alias matrix and the neighbour-encoding negatives. They are implemented and gated, but only the TRAPA/RTE/STC/LDC VBR/P4 paths are covered here.

## Known Stubs

None. No placeholder data, skipped tests or unrun verifies. The windows ledger needs no entries from this plan.

## Threat Flags

None. The only new trust-boundary surface (the private P4 kind) is the one in the plan's threat model (T-12-01): `db_read_memory` passes `allow_system=0`, `read_bus` and `write_bus` have explicit system branches before the generic VRAM path, and the three observer addresses return `DB_INVALID_ARGUMENT` in both profiles.

## Next Phase Readiness

- Ready for 12-02. Carry-forwards: the branch/guard decision above; `execute_system` currently refuses every system form not listed in the plan, so 12-02 adds LDC SSR/SPC, the .L forms, SGR STC.L and `MOV.L @Rm+,Rn` through the same helper; the `added[]` list in `tests/test_compiled_cpu.c` is still unextended; the "22 suites" prose in `docs/verification.md` now reads 25 and is updated once in 12-02 Task 3.
- The sanitizer lane, benchmark after, cross-assembly lane and provenance suites remain 12-02 work.

## Self-Check: PASSED

All created files exist, the four task commits (`3dc75da`, `5b71e29`, `97751d8`, `43635d9`) are ancestors of HEAD, the header is byte-identical to f7c0729, and the final full canonical check passed with 25/25 suites.
