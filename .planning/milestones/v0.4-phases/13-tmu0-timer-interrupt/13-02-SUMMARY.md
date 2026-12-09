---
phase: 13-tmu0-timer-interrupt
plan: "02"
subsystem: sh4-core
tags: [sh4, tmu0, timer, interrupt-acceptance, mutation-lane, provenance, p4-window, gate-g13]

requires:
  - phase: 13-tmu0-timer-interrupt
    provides: 13-01 tracer Core (TMU0 and IPRA registers, lazy anchor, boundary acceptance, shared entry helper), literals file and red run, timer_state tracer suite, observer probe
provides:
  - twelve named breadth groups of timer_state (regs, model, count, period, unf, coalesce, resync, accept-matrix, slot, refusals, p4-neighbours, p4-forms) plus split, budget, replay, isolation, units, dormant, fault and the eight-control group
  - pre-timer P4 baseline (77 lines for 76 accesses) captured from the pre-timer Core inside tests/fixtures/sh4/timer.json
  - probe groups hidden, atomic, saturation and init beside the observer group
  - timer_mutation_lane (ten exact-once Core mutations, five self-controls, observer refusal asserted once), timer_provenance (13 counted controls) and timer_encoding_crosscheck (1,758 guest words reproduced with sh-elf-as)
  - Phase 13 section of docs/verification.md and the 33-suite required inventory
  - Gate G13 closeout evidence
affects: [phase 14 paced journey, native-host requalification of the new Core, QUAL-01 closeout]

plan_head_before: 95ba522b71c4d8cab2466b960238dec58c36f5bf
plan_head_after: 9fa47cc5185f941152fb0df9a334c13d24793261
commits: 4
actuals:
  tokens: 64900
  tasks: 4
  commits: 4

tech-stack:
  added: []
  patterns:
    - "parametric guest: every parameter is a 32-bit pool entry named by data labels, so a variant patches data halfwords and never instruction words"
    - "timeline-placed guests: loop counts place a read pair or a delayed branch at an exact retired offset from the anchor"
    - "exact-once textual mutation lane over a scratch Core copy with a baseline control, named killer groups and counted self-controls"
    - "pre-timer baseline captured from the previous Core and rendered back from a committed suite table"

key-files:
  created:
    - tests/test_timer_metadata.py
    - tests/fixtures/sh4/timer.json
  modified:
    - tests/test_timer_state.c
    - tests/test_timer_probe.c
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - docs/verification.md

key-decisions:
  - "No Core change was needed: every breadth test passed on the 13-01 Core, so the Core stays at 311 inserted lines over src/ and the header and the public header is untouched"
  - "The handler of the new guests reads SR as its first instruction, so the recorded handler SR shows IMASK and T exactly as before the entry (the tracer handler keeps its own TST-before-STC literal)"
  - "The p4-neighbours group prints its 76 rows and then its own GROUP line, so the baseline lines are the whole output and the provenance suite compares the table with the baseline minus that last line"
  - "A guest-built reference interpreter (scratch, outside the repository, written from the literals file and the guest listings) computed the breadth expectations; they are labelled derived and the independence limit stays author-derived from one manual"

requirements-completed: [TMR-01, TMR-02, TMR-03, TMR-04]

coverage:
  - id: D1
    description: "Reset values, prescalers /4 /16 /64, auto-reload, UNF set/clear/write-1/coalesce, UNIE gating and the TCNT, TPSC, STR0, TCOR and TSTR/TCR phase rules observed through the public API with cited literals"
    requirement: TMR-01
    verification:
      - kind: unit
        ref: "build-v04/db-timer-state groups regs, model, count, period, unf, coalesce, resync (MODEL divisor-4=16 divisor-16=64 divisor-64=256)"
        status: pass
    human_judgment: false
  - id: D2
    description: "Acceptance only when IPRA level > IMASK with BL clear, UNIE and UNF set and no pending branch; held requests taken after BL clear, IPRA raise or IMASK lowering; delay-slot SPC; no bank swap when RB is already set"
    requirement: TMR-02
    verification:
      - kind: unit
        ref: "db-timer-state groups accept-matrix (20 rows plus the bank guest) and slot (BRA and BF/S)"
        status: pass
    human_judgment: false
  - id: D3
    description: "Atomic TCR0 and TSTR refusals with register address as fault address, kept LOAD_FAULT and STORE_FAULT for every neighbour, width, alignment, alias and diagnostic access, equal to the pre-timer baseline"
    requirement: TMR-01
    verification:
      - kind: unit
        ref: "db-timer-state groups refusals, p4-neighbours (76 rows), p4-forms (P4-FORMS accepted=4 refused=6 diagnostic=30 mismatched=0); timer_state_probe group atomic"
        status: pass
    human_judgment: false
  - id: D4
    description: "Split equality at every window, budget-end deferral, BL-held delivery across call sizes, reset and load replay, two-instance isolation, audio/observer/framebuffer calls between slices, dormancy, fault ordering and hidden-field equality"
    requirement: TMR-04
    verification:
      - kind: unit
        ref: "db-timer-state groups split, budget, replay, isolation, units, dormant, fault; timer_state_probe groups hidden (145 splits), saturation, init"
        status: pass
    human_judgment: false
  - id: D5
    description: "Eight named controls with distinct observed reasons"
    requirement: TMR-02
    verification:
      - kind: unit
        ref: "db-timer-state --group controls (TIMER-CONTROLS: wrong-vector wrong-expected-value missing-output wrong-divisor masked blocked uncleared-unf split-budget)"
        status: pass
    human_judgment: false
  - id: D6
    description: "Retained mutation lane, provenance admission and cross-assembly"
    requirement: TMR-03
    verification:
      - kind: other
        ref: "ctest timer_mutation_lane (killed=10/10 self-controls=5/5), timer_provenance (controls=13/13 rejected), timer_encoding_crosscheck"
        status: pass
    human_judgment: false
  - id: D7
    description: "Documented model, limits and measured costs; Gate G13 verdict"
    requirement: TMR-03
    verification:
      - kind: other
        ref: "docs/verification.md Phase 13 section; scripts/check.sh Release and sanitizer checks, 33 of 33 suites"
        status: pass
    human_judgment: false

duration: 12min
completed: 2026-11-23
status: complete
---

# Phase 13 Plan 02: TMU0 Breadth, Mutation Lane, Provenance and Gate G13 Closeout Summary

**The 13-01 tracer is now the full Phase 13 contract: all three prescalers, every register rule, the acceptance matrix, the slot rule, atomic refusals with a pre-timer P4 baseline, split, budget, replay, isolation and dormancy proofs, eight named controls, a retained ten-mutant lane that kills every mutant in its named group, admission with 13 counted controls and a cross-assembly of 1,758 guest words, and a documented model, with the Core unchanged at 311 inserted lines; Gate G13 passes.**

## Performance

- **Duration:** about 12 min of wall clock from the recorded start stamp (2026-11-24T02:25:31Z) to the last gate (02:37:41Z); reading, design and scratch tooling before the stamp are not counted
- **Tasks:** 4 of 4 (4 commits; the Task 1 and Task 2 suite groups share one commit, see Deviations)
- **Files:** 8 changed in the tree (2 created, 6 modified), +4,495 and -45 lines, plus planning files

## Accomplishments

- Breadth suite (`tests/test_timer_state.c`): 21 groups, each printing `GROUP NAME pass checks=N`. Expectations are literals written next to hand-placed guests (ten new `suite_timer_*_words` arrays with an `ID | ASM` comment per word); variants only patch data halfwords. The `model` group prints `MODEL divisor-4=16 divisor-16=64 divisor-64=256` from observed first-entry deltas 0x40, 0x100 and 0x400.
- Pre-timer baseline: `p4-neighbours` run on the Core of commit bd17086 (Phase 12 Core plus the observer line) printed 77 lines (76 accesses and the group line); the current Core prints the identical 77 lines. They are stored as `p4_baseline` in `tests/fixtures/sh4/timer.json`, labelled regression evidence and not an oracle.
- Probe (`tests/test_timer_probe.c`): `hidden` (145 splits compare every timer, system and bank field), `atomic` (108 whole-struct and scene-memory comparisons over 27 refusal and fault rows, timer idle and in flight, twice each), `saturation` (exact event at anchor + 2^32 * 256, disarm instead of wrap, TSTR store at UINT64_MAX - 1) and `init`; final line `PASS: timer_state_probe observer=48 hidden-splits=145 atomic=108 saturation=pass init=pass`.
- Lane, provenance, cross-assembly (`tests/test_timer_metadata.py`) registered as `timer_mutation_lane`, `timer_provenance` and `timer_encoding_crosscheck`, with the hard-coded inventory in `tests/test_scene_qualification.py` extended in the same commit (33 names).
- Docs: the Phase 13 section and the 33-suite sentence in `docs/verification.md`.

## Task Commits

1. **Tasks 1 and 2 (suite):** `a9006b5` test - twelve named groups, pre-timer P4 baseline, split/budget/replay/isolation/units/dormant/fault groups and the eight controls
2. **Task 2 (probe):** `d8dba08` test - probe groups hidden, atomic, saturation, init
3. **Task 3:** `69e04db` test - mutation lane, provenance, cross-assembly, CMake registration, inventory pins
4. **Task 4:** `9fa47cc` docs - Phase 13 section, 33-suite sentence, measured costs

**Plan metadata:** the docs commit that carries this file.

## Fail-First Record (new tests against the pre-timer Core)

The same suite compiled with the pre-timer Core (`git show bd17086:src/dreamblast.c`, sha256 812a005f12577d5323b34e4e88cfc51062b8de08d12984aac75e1cd2d8cfcd49, provenance only) failed every group that needs a timer, each for its stated reason, and passed only the frozen-baseline group:

| Group | Result on the pre-timer Core | First failing check |
|---|---|---|
| tracer | exit 1 | `stop:DB_STOP_STORE_FAULT pc=0x8C01000A opcode=0x2A81 fault=0xFFD00004` (first IPRA store) |
| regs, model, count, period, unf, coalesce, resync, accept-matrix, slot, dormant, split, budget, replay, isolation, controls | exit 1 | the guest stopped before its sentinel at its first P4 timer access |
| refusals | exit 1 | `access.stop == DB_STOP_UNSUPPORTED_OPCODE` (pre-timer gives STORE_FAULT) |
| p4-forms | exit 1 | the MOV.L @Rm+ load from TCOR0 faults |
| units | exit 1 | scene unsupported string lacks the added tokens |
| fault | exit 1 | the guest stops at its first P4 timer store, so no FETCH_FAULT at the vector |
| p4-neighbours | exit 0, 1474 checks | by design: every row is a refusal that existed before the timer |

On the 13-01 Core every group then passed on its first run except `dormant`, which failed once on a defect in the new test itself (its RAM digest covered the patched pool words of the redirected twin); the test was corrected before the commit. No Core fix was exposed and none was made. Detection power is shown by the lane (below), not by the passing run.

## Mutation Lane

Baseline control passes the whole suite; each mutant applies its anchor exactly once, compiles with `-std=c17 -O1 -Wall -Wextra -Wpedantic` and must exit 1 with a first stderr line `FAIL group=GROUP`.

| Mutation | Anchor (exact text in `src/dreamblast.c`) | Killed by |
|---|---|---|
| vector 0x600 to 0x400 | `#define DB_VECTOR_INTERRUPT UINT32_C(0x600)` | tracer |
| IMASK `>` to `>=` | `((machine->tmu_ipra >> 12U) & 15U) > ((machine->sr >> 4U) & 15U)` | accept-matrix |
| divisor /4 16 to 64 | `static const uint32_t tmu_ticks[3] = {16U, 64U, 256U};` | tracer |
| no reload | `machine->tmu_tcnt = machine->tmu_tcor;` | period |
| SPC off by two | `enter_exception(machine, machine->state.pc, DB_VECTOR_INTERRUPT)` | tracer |
| no bank swap on entry | `set_sr(machine, compose_sr(machine) \| DB_SR_MD \| DB_SR_RB \| DB_SR_BL);` (RB dropped) | tracer |
| no bank swap on RTE | `set_sr(machine, machine->ssr); /* SR and bank are restored now` (RB forced on) | tracer |
| accept in a delay slot | `if (machine->state.pending_branch == 0U && tmu_request(machine)) {` | slot |
| UNF not coalesced | `if (machine->tmu_armed != 0U && machine->tmu_event <= machine->state.retired) {` plus `&& (machine->tmu_tcr & DB_TCR_UNF) == 0U` | coalesce |
| TCNT-write resync dropped | `if (machine->tmu_str0 != 0U) tmu_arm(machine, now + 1U);` (the TCNT write arm; unique) | resync |

Result `PASS: timer_mutation_lane baseline=pass killed=10/10 self-controls=5/5 observer-refusal=present-once observer-flip=survived`. The five self-controls are zero matches, two matches, unchanged text, a comment-only edit reported as survived, and a Core copy without the explicit observer refusal. The observer flip (`allow_system` 0 to 1 in `db_read_memory`) survives by design and the probe still prints `OBSERVER refused=48 canary=intact`. The anchor `new` text differs from `old` in every row (the lane rejects equal text).

## Decisions Made

- No Core edit: the 13-01 Core already implemented the whole register model, and every breadth group passed on it. The anchor table and the lane are the proof that the tests would catch a wrong Core.
- Guests are placed on a timeline (a TSTR store at index s, anchor s + 1) with loop counts so reads and delayed branches land on exact retired offsets; the same drive guest serves the model, period, coalesce, matrix, isolation, fault and split rows by patching pool data.
- The new handlers read SR before any instruction that changes T, so `handler_sr` is `ssr | MD | RB | BL` with T and IMASK unchanged (rows with T = 1 at entry pin that).
- The lane compares first stderr lines rather than stdout, because a group may have printed lines before it fails.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] ctest summary wording**
- **Found during:** Task 1 verify
- **Issue:** CMake 4.4.3 prints `100% tests passed out of N`, so the plan's literal `0 tests failed out of N` phrase never appears.
- **Fix:** none needed in code; the intent (all N pass, exit 0) is met, and every subset and full run shows `100% tests passed out of 9`, `4`, `6`, `30`, `33`.
- **Files modified:** none.

**2. [Rule 1 - Bug] `objdump -d` collapses runs of zero words**
- **Found during:** Task 3, first crosscheck run (`108 != 556` words for the tracer)
- **Issue:** the disassembly skipped the zero gap of the tracer guest.
- **Fix:** disassemble with `-z` so every word is listed. All 10 guests (1,758 words) now match the assembler.
- **Files modified:** `tests/test_timer_metadata.py`. **Commit:** `69e04db`.

**3. [Rule 2 - Missing critical test] T and IMASK unchanged at entry were not observable**
- **Found during:** Task 2 design review against the Phase 12 surviving-mutant classes
- **Issue:** a handler that executes TST before STC SR hides whether entry clears T.
- **Fix:** the new guests' handler reads SR as its first instruction (`stc sr,r6` stored as M[5]); matrix rows with T = 1 at entry pin it (for example `ssr 0x40000071`, handler SR `0x70000071`). The tracer handler is unchanged.
- **Files modified:** `tests/test_timer_state.c` (generated guests). **Commit:** `a9006b5`.

**4. [Process] Tasks 1 and 2 share one suite commit**
- The two tasks edit one file written together, so the groups of both landed in `a9006b5` (fast-loop subset run before the commit, full check after the probe commit `d8dba08`). Fail-first evidence was taken before any commit.

**5. [Process] Two Release checks after the docs edit**
- `docs/verification.md` is part of the declared verification-source identity, so the benchmark was measured on the check run before the measured numbers were written into the docs, and a final Release check was run after the docs edit (33 of 33, 19.19 s). The two runs differ by 0.07 s total.

**Total deviations:** 3 auto-fixed (1 blocking tool wording, 1 bug in the new script, 1 test strengthening) plus 2 process notes. **Impact:** none on content or order of the plan outcomes.

## Execution evidence

Environment: AppleClang 21.0.0.21000101, arm64 Darwin, CMake 4.4.3, build dirs `build-v04` (Release) and `build-v04-san` (Debug, clang, ASan and UBSan). Host load average was 6.7 to 7.5 during every measurement, so nothing inside roughly 10% is claimed.

**Task 1 fast loop (before the first commit):** `ctest -R '^(timer_state|timer_state_probe|system_state|system_state_probe|dormant_equivalence|dormant_equivalence_compiled|cpu_provenance|installed_consumer|scene_qualification_contract)$'` 9 of 9 passed (5.15 s). The twelve group runs each printed their `GROUP NAME pass checks=N` line exactly once, `P4-FORMS accepted=4 refused=6 diagnostic=30 mismatched=0` once, and the MODEL line once with the exact text of the plan. `--group p4-neighbours` printed 77 lines equal to the `p4_baseline` lines (`timer p4 before==after 77`). Pinned-file guards (`f7c0729` and `4a182c2` sets, plus README.md at closeout) printed no diff.

**Task 2:** `--group controls` printed the eight exact `CONTROL` lines once each and the `TIMER-CONTROLS` summary; `db-timer-probe` printed `PASS: timer_state_probe observer=48 hidden-splits=145 atomic=108 saturation=pass init=pass`; full check 30 of 30 suites (CTest 15.70 s) at that commit.

**Task 3:** ctest `timer_mutation_lane` 1.71 s, `timer_provenance` 0.25 s (`literals=75 arrays=10 expected-rows=74 controls=13/13 rejected`; 3 rows compared with a literal, 71 with a derivation), `timer_encoding_crosscheck` 0.11 s (`10 guests (1758 words) assembled by sh-elf-as equal the committed arrays`, wrong word and missing tool rejected), `scene_qualification_contract` passed with 33 names.

**Task 4 closeout:**

| Measure | Value |
|---|---|
| Release check (33 suites) | exit 0; 19.12 s total, CTest 18.15 s (first run); 19.19 s total, CTest 18.23 s (final, after the docs edit); `PASS: fresh executed evidence validated` |
| Sanitizer check (Debug, clang, ASan and UBSan) | exit 0; 29.09 s total, CTest 26.79 s; 33 of 33 passed; `PASS: fresh executed evidence validated` |
| Lane duration | `timer_mutation_lane` 1.72 s Release, 1.76 s sanitizer build |
| `timer_state` / `timer_state_probe` | 0.22 s / 0.06 s Release; 0.65 s / 0.14 s sanitizer build |
| Benchmark before (`measurement-p13-before.json`, taken before any Phase 13 change) | median 7.144 ms (chunk 1,000,000), 6.936 ms (chunk 1,000), 10 samples |
| Benchmark after (`measurement-p13-after.json`) | median 7.172 ms (+0.4%), 7.071 ms (+1.9%), 10 samples; inside noise, no A/B needed, no regression or improvement claimed |
| Core insertions over `src/` and the header since f7c0729 | 311 (`311 9 src/dreamblast.c`, header 0) against the 1,200-line bound |
| Total lines | `src/dreamblast.c` 1,161 plus the header 144 = 1,305 (reported, not the bound) |
| Pinned-file guard | `git diff --exit-code` clean for the `f7c0729` set, the `4a182c2` set and README.md |
| Identifier gate | no decision, finding, requirement or planning-path identifier in the literals, `timer.json`, both C suites, the metadata script, the consumer or the docs section |

## Gate G13 verdict

**Gate G13 passes.** Split equality holds (the `split` group compares snapshot, retired, RAM digest and the entry count for every k in 21-wide windows around the STR0 store, each entry and each RTE of four guests, and n single steps; the probe compares every hidden field at 145 splits). All ten lane mutants are killed in their named groups. No general event scheduler (one armed flag, one event, one wake value) and no Holly or ASIC routing were needed. Core insertions are 311, within 1,200, with 1,305 total lines of `src/dreamblast.c` plus the header. TMR-01 to TMR-04 each have literal positives and named negatives: TMR-01 (reset values, three prescalers, auto-reload, UNF rules; atomic refusals and the P4 baseline), TMR-02 (acceptance matrix with eight named controls: wrong vector, wrong expected value, missing output, wrong divisor, masked, blocked, uncleared UNF, split budget), TMR-03 (literal 16, 64 and 256 pinned by indices, model separate from budget, snapshot and audio, tokens in the unsupported string), TMR-04 (split, budget end, reset, load, two instances, units, dormancy, fault order). The independent verifier, not this executor, confirms requirement closure.

## Remaining limits

- Independence limit (QUAL-03 input): every literal is author-derived from one manual with no second reader of the TMU or INTC chapters and no hardware or third-party emulator result. The breadth expectations were computed with a throwaway reference interpreter (not in the repository) written from the literals file and the guest listings; it agreed with the 13-01 Core on every row on the first run, but it is the same author's reading, so it is not an independent oracle. `timer.json` states this in `expected_source`.
- The `checks=N` counts include per-step observation checks, so they measure executed assertions and not distinct behaviours.
- The probe holds its own copy of one drive guest (`probe_timer_period_words`); provenance checks that every word decodes, not that it equals the suite's patched row.
- The lane mutates exact Core text; a semantically equal rewrite of the Core invalidates an anchor and fails the lane loudly rather than silently.
- Not qualified: hardware timing, SH7091 equivalence, Holly or ASIC and VBlank routing, TMU1, TMU2, TOCR, input capture, SLEEP, and native-host requalification of the new Core (Phase 14).

## Known Stubs

None. No placeholder data, skipped tests or unrun verifies; the windows ledger needs no entries from this plan.

## Threat Flags

None. The lane compiles repository text in a temporary directory with argument lists, per-child timeouts and bounded reads (planned T-13-09); no new endpoint, auth path or file-access surface was added to the Core.

## Self-Check: PASSED

All created and modified files exist, the four task commits (`a9006b5`, `d8dba08`, `69e04db`, `9fa47cc`) are ancestors of HEAD, `check evaluation-scope --plan 13-02 --commits-only` resolved, the public header is byte-identical to `f7c0729`, and the final Release check passed with 33 of 33 suites.
