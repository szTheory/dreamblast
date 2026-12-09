---
phase: 12-system-state-and-exception-entry-tracer
plan: "02"
subsystem: sh4-core
tags: [sh4, ldc-stc, sgr, trapa, rte, p4-window, slot-rule, split-equality, provenance, cross-assembly, gate-g12]

requires:
  - phase: 12-system-state-and-exception-entry-tracer
    provides: 12-01 tracer (SR/VBR/SSR/SPC/SGR state, TRAPA entry, RTE with slot, private P4 kind, installed consumer, literals file and red run)
provides:
  - scene LDC Rm,{SSR,SPC}, LDC.L @Rm+,{SR,VBR,SSR,SPC}, STC.L {SR,VBR,SSR,SPC,SGR},@-Rn and MOV.L @Rm+,Rn with refusals and faults that commit nothing
  - 138-word breadth guest run through the suite and the installed and relocated consumer
  - 59-word neighbour table, both SGR loads and 12 exclusion families pinned in both profiles
  - slot matrix (16 scene and 8 diagnostic pairs), entry rule A tests, 76-row P4 refusal matrix with a committed pre-Phase-12 baseline
  - split sweep, reset and load replay, two-instance isolation and a same-source hidden-state probe
  - system.json provenance, system_provenance (10 mutation controls) and the local-tier system_encoding_crosscheck
  - Gate G12 verdict, Core growth of 183 inserted lines, benchmark before and after
affects: [phase 13 interrupt acceptance, phase 14 qualification and tier split, QUAL-01 and QUAL-03 evidence]

plan_head_before: 858bb7737ef5bb7beb7b748fa510d1860f57b6d1
plan_head_after: 287ed4700856e72dff380e40b44424597de685e7
commits: 6
actuals:
  tokens: 39400
  tasks: 3
  commits: 6

tech-stack:
  added: []
  patterns:
    - "execute_system returns 1 executed, 0 refused and -1 faulted; load32 and store32 share the legacy fault classification"
    - "suite-only tables (suite_system_*) are pinned by digest; shared case_system_* arrays are identical in the suite and the consumer"
    - "the before half of a before/after comparison is a committed baseline captured from the pre-change Core and rendered from the suite table"
    - "same-source private probe for hidden state, labelled a regression check and not an oracle"

key-files:
  created:
    - tests/test_system_probe.c
    - tests/test_system_metadata.py
    - tests/fixtures/sh4/system.json
    - tests/fixtures/sh4/system_p4_baseline.json
  modified:
    - src/dreamblast.c
    - tests/test_system_state.c
    - tests/consumer/system.c
    - tests/test_compiled_cpu.c
    - tests/test_package.py
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - docs/verification.md

key-decisions:
  - "Refusals return before any mutation and reuse UNSUPPORTED_OPCODE; faulting .L and post-increment forms reuse LOAD_FAULT or STORE_FAULT with the access address and commit nothing"
  - "SSR is masked with the SR mask on LDC and LDC.L; SPC, VBR and the P4 registers keep every bit written"
  - "The pre-Phase-12 P4 behaviour is committed as regression evidence (76 lines from f7c0729) and the provenance suite requires the suite table to render to those lines"
  - "Citations to the non-authoritative mirror (ADCS 7182230F) are admitted by document and page only; every other source needs a section too"
  - "Gate G12 passes: no FPU, MMU, cache or Holly dependency arose and the Core grew by 183 inserted lines against the 1,200-line bound"

requirements-completed: [SYS-01, SYS-02, SYS-03, SYS-04]

coverage:
  - id: D1
    description: "Every D-12-05 form (LDC, LDC.L, STC, STC.L, SGR via STC and STC.L, MOV.L @Rm+,Rn, SR round trip, RB bank flip, LDC.L SR with a banked pointer) matches its manual literal through the suite and the installed and relocated SDK (SYS-01)"
    requirement: SYS-01
    verification:
      - kind: unit
        ref: "ctest system_state (test_forms, 33 mailbox literals); ctest installed_consumer (JOURNEY system installed and relocated, PASS: system_forms)"
        status: pass
    human_judgment: false
  - id: D2
    description: "Every neighbour encoding, both SGR loads, the GBR/DBR/Rn_BANK forms and SLEEP, and the MD=0, RTE SSR.MD=0 and TRAPA BL=1 refusals stop atomically in both profiles; every exclusion family still decodes (SYS-01)"
    requirement: SYS-01
    verification:
      - kind: unit
        ref: "ctest system_state (test_neighbours_and_exclusions, test_existing_refusals, test_breadth_faults_and_p4_long); ctest system_state_probe (whole-struct memcmp over 13 refusals, repeated)"
        status: pass
    human_judgment: false
  - id: D3
    description: "Slot rule, entry rule A, VBR wrap, odd and out-of-RAM FETCH_FAULT after entry, and the faulting RTE slot (SYS-02, SYS-03)"
    requirement: SYS-03
    verification:
      - kind: unit
        ref: "ctest system_state (test_slot_matrix 16 scene and 8 diagnostic pairs, test_entry_rules, test_rte_slot_fault)"
        status: pass
    human_judgment: false
  - id: D4
    description: "P4 window reaches only TRA, EXPEVT and INTEVT; 76 neighbour rows keep their pre-Phase-12 refusal with RAM and VRAM equality (SYS-04)"
    requirement: SYS-04
    verification:
      - kind: unit
        ref: "ctest system_state (run_p4_matrix); build-v04/db-system-state --group p4-neighbours equals tests/fixtures/sh4/system_p4_baseline.json; ctest system_provenance (table renders to the baseline)"
        status: pass
    human_judgment: false
  - id: D5
    description: "Split sweep, db_reset and db_load replay, two-instance isolation and hidden-state split equality (SYS-03)"
    requirement: SYS-03
    verification:
      - kind: unit
        ref: "ctest system_state (test_split_sweep, test_reset_and_load_replay, test_two_instance_isolation); ctest system_state_probe (hidden fields equal for every k, initialize resets every field)"
        status: pass
    human_judgment: false
  - id: D6
    description: "Provenance admission with ten mutation controls and the local-tier sh-elf-as cross-assembly of 21 forms"
    requirement: SYS-01
    verification:
      - kind: integration
        ref: "ctest system_provenance; ctest system_encoding_crosscheck"
        status: pass
    human_judgment: false
  - id: D7
    description: "The five criterion-5 controls fail with five distinct observed reasons in Release and in the sanitizer configuration"
    requirement: SYS-02
    verification:
      - kind: unit
        ref: "build-v04/db-system-state prints the five CONTROL lines and the CONTROLS summary exactly once each; DREAMBLAST_BUILD_DIR=build-v04-san sh scripts/check.sh exit 0"
        status: pass
    human_judgment: false
  - id: D8
    description: "Gate G12 verdict: TRAPA, RTE and the breadth guest pass through the installed and relocated SDK with a bounded Core"
    requirement: SYS-02
    human_judgment: true
    rationale: "The literals are author-derived from the manual (QUAL-03 independence limit); a test cannot establish their independence, so the verifier or owner accepts the gate"

duration: about 20 min
completed: 2026-11-23
status: complete
---

# Phase 12 Plan 02: Breadth, P4 Matrix, Provenance and Gate G12 Summary

**The scene profile now executes every cited LDC, LDC.L, STC, STC.L, SGR-by-STC and MOV.L post-increment form, refuses every neighbour, MD=0, BL=1 and slot violation atomically, keeps all 76 P4 neighbour refusals identical to the pre-Phase-12 Core, and closes Gate G12 with 183 inserted Core lines through an admitted, cross-assembled, mutation-controlled evidence set.**

## Performance

- **Duration:** about 20 min wall clock (the start was not stamped; estimated from the first scratch file to the last check)
- **Completed:** 2026-11-23
- **Tasks:** 3 of 3 (6 commits)
- **Files:** 4 created and 9 modified outside `.planning`

## Accomplishments

- **Breadth in the Core (Task 1).** `execute_system` now decodes `LDC Rm,{SSR,SPC}`, `LDC.L @Rm+,{SR,VBR,SSR,SPC}`, `STC.L {SR,VBR,SSR,SPC,SGR},@-Rn` and `MOV.L @Rm+,Rn`. `LDC.L` loads, validates MD, increments Rm in the pre-swap bank and only then calls `set_sr`; `STC.L` and the post-increment load commit their pointer only after the access succeeds; m equal to n keeps the loaded value. Two small helpers (`load32`, `store32`) resolve through the same P4 window as the legacy MOV.L arms. The header, API revision 5 and the diagnostic profile are unchanged.
- **Neighbours first, then forms.** The 59 kind-D neighbour words, both SGR loads and the 12 exclusion families were pinned and committed against the then-current Core before any breadth code existed, so a loose new mask could not hide. `tests/test_compiled_cpu.c` `added[]` gained 21 words so every new family is refused in the diagnostic profile.
- **Breadth guest.** `case_system_forms_words` (138 words, 33 literal mailbox expectations) covers the SR round trip without OR or AND (0x400000F0 plus 0x301 gives 0x400003F1 with T=1), writing 0xFFFFFFFF (reads 0x700083F3), the RB flip, `LDC.L @R1+,SR` with R1 banked, SSR masked and SPC unmasked, STC.L of all five registers, the m equal to n load and a TRAPA whose handler reads SGR through `STC.L`. An identical copy passes in the installed and relocated consumer (`JOURNEY system installed` and `relocated`, `PASS: system_forms`).
- **Slot and entry rules (Task 2).** 16 scene pairs stop `ILLEGAL_SLOT` with the branch retired and `pending_branch` and `branch_target` preserved; 8 diagnostic pairs stop `UNSUPPORTED_OPCODE`. TRAPA as a BRA target saves target+2; a zero budget retires nothing; a budget ending exactly after TRAPA leaves pc at VBR+0x100. VBR 0xFFFFFF80 (wraps to 0x80), 0x8C010201 (odd) and 0x00001000 (outside RAM) retire the TRAPA and then stop `FETCH_FAULT` stably with the bank exchanged. A faulting RTE slot stops `LOAD_FAULT` with the branch to SPC pending and bank 0 already restored.
- **P4 matrix with a real before half.** 76 rows (neighbour addresses, byte and word access to the three registers, unaligned, area-7 aliases, diagnostic access, scene displacement and predecrement stores) each check the stop and fault address, retired 0, state, RAM and VRAM equality, a repeat and a refusing observer. `--group p4-neighbours` printed the same 76 lines against the unmodified f7c0729 Core and against the current Core, and the committed baseline holds them.
- **Split, reset and isolation.** `run(k)+run(n-k)` equals `run(n)` in public state, retired total and RAM digest in a window around every TRAPA and RTE of four guests; `db_reset` and `db_load` after running into the handler give the fresh state and an identical second trace; two machines with different VBR and TRAPA immediates interleave in 7- and 5-instruction chunks and keep their own mailboxes.
- **Same-source probe.** `system_state_probe` includes the Core, memcmp's the whole machine struct and scene RAM, VRAM and sound RAM across 13 refusals and faults (each twice), checks the hidden SR/SSR/SPC/SGR/VBR/EXPEVT/INTEVT/TRA registers and the inactive bank for every split k, and checks that `initialize` resets every field on reset and load. It is labelled a regression and atomicity check, not an oracle.
- **Provenance and cross-assembly (Task 3).** `system.json` pins two shared arrays (suite and consumer copies identical), 25 suite-only tables, rights, the independence limit, six declared simplifications and the tiers. `system_provenance` rejects ten mutations (digest, missing case, consumer divergence, rights, wrong literal, missing citation, duplicate JSON key, removed red run, wrong family id, changed baseline line), each for its own reason. `system_encoding_crosscheck` assembles 21 forms with `sh-elf-as` and requires the 22 words (RTE plus its NOP) to equal the literal table; the two SGR loads are excluded and a missing tool fails.

## Task Commits

1. **Task 1:** `4ffaf59` (test: neighbours, exclusions, refusals, unsupported-form control, `added[]`) then `f8309b3` (feat: Core breadth, breadth guest, consumer)
2. **Task 2:** `b900995` (test: slot, entry, P4 matrix and baseline, sweep, replay, isolation, delay-slot control) then `30e99da` (test: same-source probe and inventory)
3. **Task 3:** `d50bd8c` (test: system.json, provenance and cross-check suites, inventory of 28) then `287ed47` (docs: Phase 12 evidence section)

**Plan metadata:** the docs commit that carries this file.

## Red Run (Task 1 breadth, recorded against the 12-01 Core)

- Command: the extended suite compiled against the Core as committed at 4ffaf59 (identical to the 12-01 Core) and run: `build-v04/db-system-state`.
- Result: exit 1, `tests/test_system_state.c:1089: forms reason=stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C01003C opcode=0x4107` (the first `LDC.L @R1+,SR`). The earlier forms instructions (SR round trip, RB flip, all-ones write) passed on the 12-01 Core, which independently confirms those expectations.
- Semantic assessment: the target test ran and failed on the planned reason (the first breadth form is refused), not on a compile, load or fixture fault.
- The red state was observed ad hoc and not committed as a failing commit, so every commit stays green (the 12-01 precedent). The neighbour, exclusion and refusal tests that already pass on the 12-01 Core were committed first (`4ffaf59`).

## Gate G12 verdict

**G12 PASSES.** TRAPA and RTE and the breadth guest pass through the installed and the relocated SDK (`JOURNEY system installed` and `JOURNEY system relocated` each print once, with the forms assertion). No FPU, MMU, cache, Holly or ASIC dependency arose. The RTE slot and bank rule is oracled from source A (SH7750 manual, section 7.2) with source B (ADCS 7182230F pp.425-426) as second reader, and the expected values were written before the Core change (12-01 red run first). Core insertions over `src/` and the header since f7c0729 are 183 (the numstat gives `183 9 src/dreamblast.c`, header untouched), against the 1,200-line bound. The independence limit stands: all literals are author-derived (QUAL-03), so the verifier or owner accepts the gate.

## Neighbour exclusions and the pre-Phase-12 neighbour baseline

- No new exclusion was needed: every listed neighbour is undecoded, and the 12 `neighbour_exclusions` families (`0x6nm0` to `0x6nm3`, `0x6nmC`, `0x6nmD`, `0x4m2B`, `0x0009`, `0xC8ii`, `0x4n10`, `0x2nm6`, `0x2nm8`) each retire one instruction in the profiles they list (the last four are scene-only and refuse in the diagnostic profile).
- Baseline run: `git show f7c0729:src/dreamblast.c` (sha256 `96cd7fb0dc56c28d54f30a7130045aed0b19ffaa42434051eaf3d6274e88bd1d`) compiled with the 12-01 red-run flags and run with `--group p4-neighbours` exited 0 and printed 76 lines; the current Core printed the byte-identical 76 lines (`p4 before==after 76`).

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Admission rejected two source-B-only citations**
- **Found during:** Task 3, first `system_provenance` run
- **Issue:** the plan requires document, section and page on every literal, but `mov-l-postinc-m-eq-n` and `ldc-l-increment-order` (committed in 12-01) cite only the second reader ADCS 7182230F, p.387 and p.347, which has no section numbers in this record (section is null).
- **Fix:** the admission requires document and page for citations to the non-authoritative mirror and document, section and page for every other source. The literals file was left as committed; inventing a section would have been a fabricated citation. These two facts have no primary-source page in the record, which is a documented limit (the plan itself names them "source B p.387" and "p.347").
- **Files modified:** `tests/test_system_metadata.py`
- **Commit:** `d50bd8c`

### Choices inside the plan's latitude (not rule deviations)

- **Red run kept ad hoc.** Task 1's forms test was observed failing on the 12-01 Core but committed together with the Core change; tdd.md would normally want a separate RED commit. The 12-01 precedent (every commit green) was kept and the neighbour tests were committed first. The plan type is `execute`, so no `## TDD Gate Compliance` finding applies.
- **Sweep windows.** The split sweep covers k in a window of -2 to +3 around every TRAPA and RTE of four guests plus k=0 and k=n (the plan's "windows"), not every k of every guest.
- **P4 address 0xFFFFFFFC.** The matrix uses the 32-bit aligned top address 0xFFFFFFFC as the plan states; the literals entry `nb-p4-ffffffff` documents 0xFFFFFFFF (not aligned for a long access). Both are refusals; the aligned form isolates the address from the alignment rule.
- **Test helper signature.** `check_tracer` gained a sentinel-index parameter in the suite and the consumer so the 33-word forms mailbox reuses it; the consumer now prints two PASS lines in positive mode and `tests/test_package.py` asserts both.
- **Oracle sensitivity (ad hoc, uncommitted).** Sixteen Core mutations were compiled in the scratch directory against the committed suites: ldc-l increment after the bank swap, m equal to n incrementing, SSR unmasked, SPC masked, STC.L SGR reading SR, LDC.L VBR from the wrong slot, STC.L and post-increment committing before the access, LDC.L MD=0 incrementing first, P4 allowing 0xFF00002C, an area-7 alias, RTE not an illegal slot, RTE restoring after the slot, SPC without +2, VBR wrap clamped, a neighbour decoded. Each was caught. Four hidden-state mutations (TRAPA BL=1 writing SPC first, initialize keeping TRA, initialize keeping the bank, RTE refusal changing SGR) were caught by the probe; three of those four were invisible to the public suite.

**Total deviations:** 1 auto-fixed (1 blocking). **Impact:** none on scope; one admission rule is narrower for a documented reason.

## Execution evidence

Environment: AppleClang 21.0.0.21000101, arm64 Darwin, Release (CMake dir `build-v04`); sanitizer lane Debug with Clang, ASan and UBSan (dir `build-v04-san`).

- **Task 1 verify:** configure, build and `ctest -R` over the 11-suite subset passed 11/11 in 4.3 s (`installed_consumer` 2.7 s); `git diff --exit-code f7c0729 --` over the header and 14 hash-pinned files printed nothing (exit 0).
- **Task 2 verify:** `DREAMBLAST_BUILD_DIR=build-v04 sh scripts/check.sh` exit 0, 26/26 suites, CTest 15.06 s, `PASS: fresh executed evidence validated`; the five exact CONTROL lines and the `CONTROLS:` line each appeared once; `p4 before==after 76`.
- **Task 3 verify:** `ctest -R '^(system_provenance|system_encoding_crosscheck|scene_qualification_contract)$'` 3/3 passed (0.22 s). Final Release check on the committed tree exit 0, 28/28 suites, check total 16.4 s (CTest 15.5 s), `PASS: fresh executed evidence validated`. Sanitizer check exit 0, 28/28 suites, check total 24.3 s (CTest 22.0 s), `PASS: fresh executed evidence validated`.
- **Per-suite CTest times (Release):** `system_state` 0.19 s, `system_state_probe` 0.03 s, `system_provenance` 0.09 s, `system_encoding_crosscheck` 0.05 s, `installed_consumer` 2.62 s, `dormant_equivalence` 1.23 s, `dormant_equivalence_compiled` 0.23 s.
- **Benchmark** (`python3 -I tools/measure.py --build-dir build-v04 --config Release --samples 10`, same compiler and configuration, uncommitted `measurement-before.json` and `measurement-after.json`):

  | Chunk | Median before (f7c0729 Core) | After 12-01 | Median after 12-02 | Change vs before |
  |---|---|---|---|---|
  | 1,000,000 (1 call) | 7.197 ms (138.9 M retired/s) | 7.522 ms | 7.051 ms (141.8 M/s) | -2.0% |
  | 1,000 (1,000 calls) | 7.032 ms (142.2 M/s) | 7.322 ms | 6.765 ms (147.8 M/s) | -3.8% |

  Both are inside the roughly 10% run-to-run noise recorded in research; no improvement or regression is claimed, and no median regressed by more than 10% on the diagnostic loop. The diagnostic fixture does not execute the new forms, so this measures only the cost of the added decode arm and helpers on the existing path.
- **Core growth:** `git diff --numstat f7c0729 -- src include` is `183 9 src/dreamblast.c`; `src/dreamblast.c` is 1,033 lines and the header 144 lines (1,177 combined, bound for insertions 1,200). `python3 -I -c` over the numstat printed `core insertions 183`.
- **Limitations:** all expected values are author-derived from the manual; the cross-assembly lane is local tier (needs the admitted Phase 9 `sh-elf-as` and `sh-elf-objdump`); the benchmark ran on one host with 10 samples; native-host requalification of the new Core is Phase 14; sixteen oracle mutations were run ad hoc and are not committed.

## Decisions Made

- Faulting memory forms and refusals follow one convention: a refusal is atomic `UNSUPPORTED_OPCODE` with fault address 0, a bus fault is the legacy load or store stop with the access address, and neither commits any register.
- `suite_system_*` tables are suite-only and pinned by digest; `case_system_*` arrays are the only ones shared with the consumer and are required identical; the consumer's own expected table is named `consumer_system_*`.
- The system fixture pins arrays and the literals file instead of the whole test source, so Phase 13 can extend `tests/test_system_state.c` without pin churn beyond its own tables.

## Issues Encountered

- The `mov-l-postinc-m-eq-n` and `ldc-l-increment-order` literals cite only the non-authoritative second reader (see deviation 1).
- The two-instance interleaving loop was first written with an unequal remainder; it was simplified to per-machine totals before the first commit.
- No blocker and no Rule 4 stop. The same commit-guard branch decision from 12-01 applies: commits live on `gsd/phase-12-system-state-and-exception-entry-tracer` because `main` is classed protected; the owner or orchestrator must fast-forward `main` or set `git.allow_default_branch_commits`.

## Known Stubs

None. No placeholder data, skipped tests or unrun verifies; the P4 matrix, probe and cross-check all execute. The windows ledger needs no entries from this plan.

## Threat Flags

None. The only trust-boundary surface added is the .L forms through `load32` and `store32`, which resolve through the same `allow_system=1` path as the 12-01 P4 kind and are covered by the plan's T-12-07 to T-12-09: exact masks with the full neighbour table in both profiles, the 76-row P4 matrix with the pre-Phase-12 baseline and VRAM equality, atomicity by whole-struct memcmp, and the sanitizer lane. No package-manager install occurred (T-12-SC).

## Next Phase Readiness

- Phase 12 has both plans complete; the independent verifier owns requirement closure for SYS-01 to SYS-04 and the G12 acceptance.
- For Phase 13: the system registers, TRAPA entry at VBR+0x100, the BL and MD rules and the instruction-boundary entry rule A are in place; interrupt acceptance and TMU0 are not started. The sanitizer lane and the 28-suite inventory are green on the committed tree. Phase 14 owns native-host requalification of the new Core and the QUAL-02 tier split recorded in `system.json`.

## Self-Check: PASSED

All created and modified files exist, the six task commits (`4ffaf59`, `f8309b3`, `b900995`, `30e99da`, `d50bd8c`, `287ed47`) are ancestors of HEAD, the header and the 14 hash-pinned files are byte-identical to f7c0729, no private path appears in the committed fixtures, tests or docs, and the final Release check (28/28) and the sanitizer check (28/28) both passed on the committed tree.
