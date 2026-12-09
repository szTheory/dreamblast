---
phase: 12-system-state-and-exception-entry-tracer
verified: 2026-11-24T00:37:30Z
status: passed
score: 14/14 must-haves verified
covered_files:
  - .planning/phases/12-system-state-and-exception-entry-tracer/12-01-PLAN.md
  - .planning/phases/12-system-state-and-exception-entry-tracer/12-01-SUMMARY.md
  - .planning/phases/12-system-state-and-exception-entry-tracer/12-02-PLAN.md
  - .planning/phases/12-system-state-and-exception-entry-tracer/12-02-SUMMARY.md
  - CMakeLists.txt
  - docs/verification.md
  - include/dreamblast/dreamblast.h
  - src/dreamblast.c
  - tests/consumer/CMakeLists.txt
  - tests/consumer/system.c
  - tests/dormant_runner.c
  - tests/fixtures/sh4/dormant_equivalence.json
  - tests/fixtures/sh4/system.json
  - tests/fixtures/sh4/system_literals.json
  - tests/fixtures/sh4/system_p4_baseline.json
  - tests/required-suites.json
  - tests/test_compiled_cpu.c
  - tests/test_dormant_equivalence.py
  - tests/test_package.py
  - tests/test_scene_qualification.py
  - tests/test_system_metadata.py
  - tests/test_system_probe.c
  - tests/test_system_state.c
covered_digest: "v4:sha256:5e04c64523d8a1000cbd7d5e98dd5d71345e0496cdb459c157cd5021fff171bb"
behavior_unverified: 0
overrides_applied: 0
---

# Phase 12: System State and Exception Entry Tracer Verification Report

**Phase Goal:** A developer can run an original guest that uses manual-cited SH-4 system state and enters and leaves a general exception handler, with existing CPU, lifecycle and profile behavior unchanged.
**Verified:** 2026-11-24T00:37:30Z (verified tree: branch `gsd/phase-12-system-state-and-exception-entry-tracer`, HEAD `4ed059b`)
**Status:** passed
**Re-verification:** No, initial verification
**Mode:** mvp (user story format validated with `user-story.validate`: valid)

SUMMARY.md claims were not trusted. Every verdict below rests on a command or read performed in this
verification. Anything I could not verify is labelled **NOT VERIFIED** in the Limits section.

## User Flow Coverage

User story: "As a homebrew developer, I want to enter and return from a manual-cited SH-4 exception handler through the public SDK, so that I can rely on sourced system state before any timer interrupt exists."

| Step | Expected | Evidence (fresh) | Status |
|------|----------|------------------|--------|
| Run an original guest through the installed SDK | A hand-assembled scene guest links only the installed public API and runs | `installed_consumer` passed; `JOURNEY system installed: TRAPA entry, RTE return and the LDC/STC/.L/SGR breadth guest passed` | ✓ |
| Same through a relocated SDK | Same result with the original prefix hidden | `JOURNEY system relocated: ...` (same text) in the same run | ✓ |
| Enter the handler with TRAPA | VBR+0x100, TRA 0x54, EXPEVT 0x160, SPC, SSR, SGR, MD/RB/BL set | `system_state` tracer mailbox equals 25 manual-derived literals (see SC2) | ✓ |
| Leave with RTE | Delay slot runs under the restored SR and bank, execution continues at SPC | `tracer-after-r1` and `tracer-entry-r1-2` literals; the oracle-sensitivity mutants below | ✓ |
| Outcome: rely on sourced state | Each value cites an SH7750 document, section, table and page, written before the Core change | literals commit `5b71e29` is a strict ancestor of the first src commit `97751d8`; red run reproduced | ✓ |

## Goal Achievement

### Observable Truths

ROADMAP success criteria are the contract (R1 to R5). P1 to P9 are the additional plan-level
truths that do not simply restate a success criterion.

| #  | Truth | Status | Evidence |
|----|-------|--------|----------|
| R1 | SC1: installed and relocated SDK guest reads and writes SR (MD, RB, BL, IMASK), SSR, SPC, VBR via LDC/STC (including .L), SGR via STC only; independent expected values; every other system form is an explicit unsupported stop | ✓ VERIFIED | Fresh Release and sanitizer checks pass `system_state` (breadth guest `case_system_forms_words`, 138 words, 33 mailbox literals) and `installed_consumer` (JOURNEY system installed and relocated, `PASS: system_forms`). IMASK is exercised with a non-initial value (SR word 0x400002A1, IMASK 0xA). Both SGR loads (0x413A, 0x4136), 59 neighbour words and 12 exclusion families are pinned in both profiles. Mutants `sgr-load-accepted`, `ldc-md0-accepted`, `rte-md0-accepted`, `trapa-bl1-accepted`, `stcl-commits-before-store` all killed. |
| R2 | SC2: TRAPA enters at VBR+0x100 with TRA/EXPEVT, saved SSR/SPC/SGR, MD/RB/BL set, matching literals written before implementation; RTE honors its delay slot | ✓ VERIFIED | Tracer expected table (`suite_system_tracer_expected`): tra 0x54, expevt 0x160, ssr 0x400000F0, sgr 0x8CFFFFFC, spc 0x8C01001E (TRAPA at 0x8C01001C), handler sr 0x700000F0, zeroed bank. The table is unchanged between `5b71e29` (no src) and `97751d8` (Core added). Red run reproduced against the f7c0729 Core: exit 1, `stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C010002 opcode=0x482E`. That same `5b71e29` suite passes on the current Core. Mutants `vector-offset-0x104`, `expevt-0x1a0`, `spc-without-plus2`, `sgr-not-saved`, `tra-without-shift`, `trapa-bl-not-set`, `rte-no-bank-swap-at-rte` all killed with distinct reasons. |
| R3 | SC3: existing delayed-branch, budget, fault, reset and two-instance results unchanged; a pending branch or delay slot has one documented entry rule with its own test | ✓ VERIFIED | Dormant driver run by me against a runner built from the f7c0729 Core and against the current Core: both print `PASS ... 22 programs match their recorded pre-change state; 7 mutation controls rejected`. Rule A: `test_entry_rules`, `test_slot_matrix` (16 scene and 8 diagnostic pairs), `test_rte_slot_fault`, `test_split_sweep*`, `test_reset_and_load_replay`, `test_two_instance_isolation` all run in `main` and pass; documented in `docs/verification.md` ("Entry rule A and the slot stop"). |
| R4 | SC4: guest P4 access reaches only EXPEVT, INTEVT, TRA; every other P4 access keeps its prior refusal in every retained profile | ✓ VERIFIED | `--group p4-neighbours` run by me against the f7c0729 Core and the current Core: 76 lines each, `cmp` byte-identical, and equal to the committed `system_p4_baseline.json` lines (baseline `exit_code` 0, Core sha256 `96cd7fb0...88bd1d`). Mutants `p4-window-widened` and `diag-observer-reads-p4` killed (the latter by SIGSEGV, see IN-04). `db_read_memory` passes `allow_system=0`. |
| R5 | SC5: wrong vector offset, wrong expected literal, delay-slot violation, unsupported form, missing output fail explicitly in the canonical check | ✓ VERIFIED | Each exact line appears exactly once (`grep -c -x -F` = 1) in Release and the same five lines print in the sanitizer binary: wrong-vector `stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C00FE00 opcode=0x0000`; wrong-literal `mismatch:tra observed=0x00000054`; missing-output `missing-output`; delay-slot `stop:DB_STOP_ILLEGAL_SLOT pc=0x8C010002 opcode=0xC315`; unsupported-form `stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C010000 opcode=0x413A`; plus `CONTROLS:` summary. The five reasons are pairwise distinct. QUAL-01 itself closes in Phase 14, as the ROADMAP states. |
| P1 | Dormant equivalence is recorded against the unmodified Core, before any Core change, and covers every existing scene program | ✓ VERIFIED | `3dc75da` is the first phase commit and changes no `src/` or `include/` file. The record's `core_source_sha256` is `96cd7fb0dc56c28d...88bd1d`, which equals `sha256(git show f7c0729:src/dreamblast.c)` computed by me; `acb828d` and `f7c0729` have identical Core and tests. 22 programs: 20 portable (2 `scene_framebuffer`, interactive guest, 16 `test_compiled_cpu.c` scene programs, diagnostic mailbox) and 2 compiled images (172 and 216 bytes). |
| P2 | Literals file with per-literal citation and red-run record is a strict ancestor of the first src commit | ✓ VERIFIED | `git merge-base --is-ancestor 5b71e29 97751d8` true and distinct. `system_literals.json`: 165 entries (52 M, 19 S, 94 D), each with document, section or page; `red_run` record matches my reproduction (stop, retired 1, pc 0x8C010002, opcode 0x482E, exit 1). |
| P3 | Diagnostic profile unchanged, observer refuses P4, API revision 5, header and every hash-pinned file byte-identical to f7c0729 | ✓ VERIFIED | `git diff --exit-code f7c0729 -- <header + 14 pinned files>` exit 0; sha256 and git blob equality confirmed for all 15 files; `DB_API_REVISION UINT32_C(5)`; `git diff f7c0729 -- include` empty. Mutant `diag-profile-decodes-system` killed. |
| P4 | Installed and relocated consumer reproduce the tracer and breadth guest, and the consumer controls fail with distinct named reasons | ✓ VERIFIED | `JOURNEY system installed` and `JOURNEY system relocated` each present once in the fresh `installed_consumer` output, which states the three controls "each failed with their own reason". |
| P5 | Every neighbour, SGR load, GBR/DBR/Rn_BANK/SLEEP form and the MD=0, RTE SSR.MD=0 and TRAPA BL=1 refusals are atomic in both profiles; every exclusion family still decodes | ✓ VERIFIED | `test_neighbours_and_exclusions`, `test_existing_refusals`, `test_new_form_faults`, `test_breadth_faults_and_p4_long` pass; `system_state_probe` (whole-struct memcmp on refusals) passes in Release and sanitizer. Probe mutants (BL=1 writing SPC first, initialize keeping TRA or bank, RTE refusal changing SGR) all killed. |
| P6 | Every commit changing `tests/required-suites.json` extends the hard-coded set in `tests/test_scene_qualification.py` in the same commit | ✓ VERIFIED | The four commits that touch the inventory (`3dc75da`, `97751d8`, `30e99da`, `d50bd8c`) each also touch `tests/test_scene_qualification.py`. `scene_qualification_contract` passes; inventory is 28 and `docs/verification.md` says 28. |
| P7 | Provenance and cross-assembly admission with mutation controls | ✓ VERIFIED | `system_provenance` printed 11 controls each rejected for its own reason; 4 expected tables, 48 rows linked to a literal and 53 carrying a `derived:` tag. `system_encoding_crosscheck`: 21 forms (22 words) from `sh-elf-as` equal the literal table, two controls reject, the two SGR loads are excluded. Rights record is `redistribution: not-authorized-pending-owner-decision`. |
| P8 | Gate G12 passes and Core growth stays within the 1,200-line v0.4 bound | ✓ VERIFIED | See "Gate G12" below. 183 inserted lines (9 deleted) over `src/` and the header; 1,177 total lines. |
| P9 | The code review leaves no open Critical or Warning | ✓ VERIFIED | See "Code review closure" below. 0 Critical; WR-01 to WR-07 fixed and re-proved by me; 7 Info open. |

**Score:** 14/14 truths verified (0 present, behavior-unverified; 0 overrides).

Every truth that asserts a state transition or an ordering invariant (RTE bank swap before the slot, atomic
refusals, split equality, reset replay) has a passing behavioral test that I executed, so none is left
PRESENT_BEHAVIOR_UNVERIFIED.

### Gate G12 (D-12-16, ROADMAP hard gate)

**Verdict: PASS.**

| Condition | Result | Evidence |
|-----------|--------|----------|
| TRAPA and RTE pass through the installed and relocated SDK | PASS | `JOURNEY system installed` and `JOURNEY system relocated` in the fresh `installed_consumer`; breadth guest included |
| No FPU, MMU, cache or Holly/ASIC dependency arose | PASS | Added Core lines contain none of fpu, fpscr, mmu, tlb, cache, holly, asic; the only match is the scene `unsupported` string, which lists FPU, MMU and caches as unsupported. FD is only a stored SR bit. |
| RTE slot and bank rule oracled independently of the implementation | PASS, with the recorded independence limit | Expected values (`tracer-after-r0`, `tracer-after-r1`, `tracer-entry-r1-2`) were committed in `5b71e29` before the Core existed and did not change in `97751d8`; cite SH7750 R01UH0456EJ0702 p.210 with ADCS 7182230F pp.425-426 as second reader. Red run reproduced by me. |
| Core insertions within 1,200 | PASS | `git diff --numstat f7c0729 -- src include` = `183 9 src/dreamblast.c`, no header change. 183 inserted lines is the quantity the plan's own assertion tests. Total lines are 1,033 plus 144 = 1,177, which also fits under 1,200. |
| Benchmark before and after | PASS, inside noise | Recorded medians in the SUMMARY are consistent with `build-v04/measurement-*.json` (7.197/7.032 ms before, 7.051/6.765 ms after). My own interleaved direct A/B (40 runs each, f7c0729 build vs current, host load near 10): chunk 1,000,000 base 7.433 ms vs current 7.411 ms (-0.3%); chunk 1,000 base 7.060 ms vs current 7.119 ms (+0.8%). No regression above 10%. |

### Required Artifacts

| Artifact | Expected | Status | Details |
|----------|----------|--------|---------|
| `src/dreamblast.c` | Scene-gated SR, VBR, SSR, SPC, SGR, TRA/EXPEVT/INTEVT state, `set_sr`, `execute_system`, `load32`/`store32`, slot predicate, private P4 kind | ✓ VERIFIED | Read in full (diff vs `acb828d`). Final decode arm only; diagnostic profile reaches it through `machine->scene == 0U ? 0 :`. No mutable globals, no header change. |
| `tests/test_system_state.c` | Tracer, breadth, slot, entry, P4 matrix, sweep, replay, isolation, controls | ✓ VERIFIED | 2,545 lines; `main` runs 21 test groups and `--group p4-neighbours`; no skipped tests. |
| `tests/test_system_probe.c` | Same-source whole-struct and hidden-state probe | ✓ VERIFIED | Passes in Release and sanitizer; four hidden-state mutants killed. Labelled regression check, not an oracle. |
| `tests/fixtures/sh4/system_literals.json` | Manual-cited literals, red run, independence limit | ✓ VERIFIED | 165 entries; strict-ancestor commit order; no planning identifiers (`D-12-` count 0). |
| `tests/fixtures/sh4/system_p4_baseline.json` | Pre-Phase-12 P4 behaviour | ✓ VERIFIED | 76 lines equal to base-Core and current-Core output. Labelled regression evidence. |
| `tests/fixtures/sh4/dormant_equivalence.json` | Pre-change state of 22 programs | ✓ VERIFIED | Recorded at `3dc75da` with the f7c0729 Core digest; passes on both Cores. |
| `tests/fixtures/sh4/system.json` | Provenance, rights, independence limit, tiers | ✓ VERIFIED | Admitted by `system_provenance`; tiers split portable and local-toolchain. |
| `tests/consumer/system.c`, `tests/consumer/CMakeLists.txt`, `tests/test_package.py` | Installed and relocated consumer | ✓ VERIFIED | Exercised by fresh `installed_consumer`. |
| `tests/test_system_metadata.py`, `tests/test_dormant_equivalence.py`, `tests/dormant_runner.c` | Admission, cross-assembly, dormant driver | ✓ VERIFIED | All passing with counted controls (11 and 7). |
| `docs/verification.md` Phase 12 section | Supported forms, simplifications, unsupported tokens, limits, costs | ✓ VERIFIED | Lines 451-534; says 28 suites; no private paths added by this phase. |

**Artifacts:** 10/10 verified.

### Key Link Verification

| From | To | Via | Status | Details |
|------|----|-----|--------|---------|
| `tests/test_dormant_equivalence.py` | `tests/dormant_runner.c` | unedited encoders run through `runpy`, runner output compared to the record | ✓ WIRED | Executed against two different Cores |
| `tests/test_package.py` | `tests/consumer/system.c` | installed then relocated prefix, positive and control modes | ✓ WIRED | JOURNEY lines present once each |
| `tests/test_system_metadata.py` | `tests/consumer/system.c` | bounded regex extraction of `case_system_*_words`, required identical | ✓ WIRED | `consumer-copy-divergence` control rejected |
| `tests/test_system_metadata.py` | `system_p4_baseline.json` | suite P4 table rendered to baseline lines | ✓ WIRED | `changed-baseline-line` control rejected |
| `tests/test_system_probe.c` | `src/dreamblast.c` | same-source include | ✓ WIRED | Mutating the Core copy kills the probe |
| `tests/required-suites.json` | `CMakeLists.txt` | inventory equals registered tests | ✓ WIRED | Check prints "Required enabled inventory verified" with all 28 names |

**Wiring:** 6/6 verified.

### Data-Flow Trace (Level 4)

Not applicable in the UI sense. The equivalent trace is guest word to Core to mailbox to checker: the guest stores
each observation to scene RAM, `db_read_memory` reads the mailbox, and `check_tracer` returns a reason built from
what it read. The wrong-vector, wrong-literal and missing-output controls prove the checker is driven by
observed data, not constants (three different observed reasons).

### Behavioral Spot-Checks and Fresh Executed Evidence

All commands were run by me in this verification, in the background-safe scratch or a fresh gitignored build directory.
The working tree was not modified (`git status` shows only the pre-existing `.planning/config.json` and `.planning/state.json` changes).

| Behavior | Command | Result | Status |
|----------|---------|--------|--------|
| Canonical check, Release, fresh dir | `DREAMBLAST_BUILD_DIR=build-verify sh scripts/check.sh` | exit 0; "Required enabled inventory verified" (28 names); `100% tests passed out of 28`; `PASS: fresh executed evidence validated`; `check.json` outcome passed, total 20.2 s, CTest 17.0 s; `ctest.xml` 28 testcases, 0 failures, 0 skipped | ✓ PASS |
| Canonical check, sanitizer, fresh dir | `DREAMBLAST_BUILD_DIR=build-verify-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` | exit 0; 28/28; `PASS: fresh executed evidence validated`; total 28.2 s, CTest 25.5 s; `flags.make` shows `-fsanitize=address,undefined -fno-sanitize-recover=undefined` | ✓ PASS |
| Five criterion-5 controls | `build-verify/db-system-state` and `build-verify-san/db-system-state` | each exact CONTROL line count 1 (Release), same lines in sanitizer; exit 0 | ✓ PASS |
| Dormant equivalence on both Cores | `tests/test_dormant_equivalence.py --group all --runner <f7c0729-built runner>` and `<current runner>` | both `22 programs match`, `7 mutation controls rejected` | ✓ PASS |
| P4 refusal matrix before and after | `db-system-state --group p4-neighbours` built against f7c0729 and current Core | 76 lines each, `cmp` identical, equals committed baseline | ✓ PASS |
| Red run reproduction | `5b71e29` suite against f7c0729 Core | exit 1 at `0x482E`; same suite passes on current Core | ✓ PASS |
| Oracle sensitivity (32 verifier-owned mutants, scratch only) | single-edit copies of `src/dreamblast.c` against `test_system_state.c` and `test_system_probe.c` | 32 of 32 killed (16 mine, plus the 12 review mutants for WR-01 to WR-05 and 4 probe mutants) | ✓ PASS |
| Pinned-file byte equality | `git diff --exit-code f7c0729 -- ...`, sha256 and git blob per file | exit 0; 15 of 15 equal | ✓ PASS |
| Benchmark A/B | interleaved direct runs of both benchmark binaries | -0.3% and +0.8% | ✓ PASS |

### Probe Execution

No shell probes (`scripts/*/tests/probe-*.sh`) exist or are declared by the plans. The C same-source probe
`system_state_probe` is a registered suite and ran in both configurations. Step 7c: not applicable.

### Requirements Coverage

| Requirement | Source Plan | Description | Status | Evidence |
|-------------|-------------|-------------|--------|----------|
| SYS-01 | 12-01, 12-02 | SR/SSR/SPC/VBR via LDC/STC incl. .L, SGR via STC only, cited, independent positives and negatives, others unsupported | ✓ SATISFIED | R1, P5, P7 |
| SYS-02 | 12-01, 12-02 | TRAPA entry at VBR+0x100 with TRA/EXPEVT, SSR/SPC/SGR saved, MD/RB/BL set, RTE with slot, literals before implementation | ✓ SATISFIED | R2, P2, P4 |
| SYS-03 | 12-01, 12-02 | Entry and RTE preserve delayed-branch, budget, fault, reset, isolation; one documented entry rule | ✓ SATISFIED | R3, P1 |
| SYS-04 | 12-01, 12-02 | P4 window exposes only EXPEVT, INTEVT, TRA; other P4 accesses keep prior refusal in every profile | ✓ SATISFIED | R4, P3 |

All four IDs appear in both PLAN frontmatters and both SUMMARY `requirements-completed` lists, and
`REQUIREMENTS.md` lines 12-15 and 63-66 map exactly SYS-01 to SYS-04 to Phase 12. No ORPHANED requirement
(nothing else maps to Phase 12). Coverage: 4/4.

### Decision Coverage

`check.decision-coverage-verify` returned `total 16, honored 16, not_honored []` (non-blocking, no status impact).

### Test Quality Audit

| Test | Linked Req | Skipped | Circular | Assertion level | Verdict |
|------|-----------|---------|----------|-----------------|---------|
| `system_state` (tracer, breadth, slot, entry, P4, sweep, replay, isolation, controls) | SYS-01 to SYS-04 | 0 | No: expected values are manual-derived literals committed before the Core | Value and behavioral | Sound; 32 of 32 external mutants killed |
| `system_state_probe` | SYS-03 | 0 | Same-source by design, labelled regression and atomicity check | Behavioral (whole-struct memcmp) | Sound, not an oracle |
| `dormant_equivalence`, `dormant_equivalence_compiled` | SYS-03 | 0 | The record is deliberately captured from the pre-change Core; this is the correct reference for an "unchanged" claim and is labelled "not an independent oracle". Verified two-sided. | Value | Sound |
| `system_provenance`, `system_encoding_crosscheck` | SYS-01 | 0 | No. Crosscheck uses a third-party assembler | Value plus mutation controls | Sound; local tier needs the Phase 9 toolchain and fails rather than skips when missing |
| P4 baseline | SYS-04 | 0 | Pre-change Core output, labelled regression evidence | Value | Sound |

Expected-value provenance: 52 M (manual) literals, 19 S (declared model choices), 94 D (derived by arithmetic from M).
Derived values are PARTIAL provenance by the audit's classification (they prove the arithmetic, not a
hardware match), which the phase records as its independence limit.

### Anti-Patterns Found

None. Scans over all Phase 12 source, test, fixture, CMake and docs files found: no `TBD`, `FIXME` or `XXX`;
no `TODO`, `HACK` or `PLACEHOLDER`; no "coming soon" or "not yet implemented" text; no disabled or skipped tests;
no planning identifiers (`D-12-nn`) in public fixtures or docs; no personal paths added by this phase.
(`docs/verification.md:277` mentions a `.planning/` path, but that line predates Phase 12.)

### Code Review Closure

`12-REVIEW.md` (status `issues_found`): 0 Critical, 7 Warning, 9 Info. `12-REVIEW-FIX.md` (status `all_fixed`): WR-01 to WR-07, IN-08 and IN-09 fixed.

| Finding | Verdict by this verification |
|---------|------------------------------|
| Critical | None existed; none open |
| WR-01 to WR-05 (test blind spots) | Fixed and re-proved. I re-applied the review's mutants in scratch (`swap-always`, `set-sr-keeps-t-bit`, `trapa-clears-t`, `trapa-imm-sext`, `trapa-imm-7bit`, `load32` and `store32` alignment, `load32` and `store32` fault address, Maple fault stop, `slot-wide-ldc`, `slot-wide-ldcl`); every one is killed now. The fix commits touch no `src/` or header file (`git diff d006adb HEAD -- src include` empty). |
| WR-06, WR-07 (Python gates) | Fixed. `dormant_equivalence` prints 7 counted controls with fragment-checked reasons; `system_provenance` prints 11 counted controls including `unlinked-expected-row` (48 linked, 53 derived rows). |
| IN-08, IN-09 | Fixed (verified: no `D-12-` identifiers in fixtures or docs; counted controls). |
| IN-01, IN-02, IN-03 (inert Core code) | Open, Info only. Behaviourally equivalent by inspection (`gpr[n] = value` follows the guard; MD is always 1 in this model; `width == 4U` already holds). No action needed. |
| IN-04 (no explicit `DB_MEMORY_SYSTEM` refusal in `db_read_memory`) | Open, Info. Not live: `allow_system` is the literal `0`. My mutant that flips it to `1` crashed with SIGSEGV (out-of-bounds VRAM copy), so the single literal is load-bearing and a regression would be caught only as a crash. Recommended one-line defence in depth at the start of Phase 13. |
| IN-05 (Maple/AICA mapping in three copies) | Open, Info |
| IN-06 (README scene-profile text stale) | Open, Info. The README still lists the scene instruction set without LDC/STC/TRAPA/RTE/`MOV.L @Rm+,Rn` or the P4 window; `docs/verification.md` is current. Not a must-have. QUAL-03 documentation work in Phase 14 is the natural owner. |
| IN-07 (Core budget wording) | Open, Info. See "Open non-blocking items". |

**Open Critical: 0. Open Warning: 0. Open Info: 7.**

## Human Verification Required

None. All verifiable items were checked programmatically; AUTONOMY.md asks for zero routine manual UAT.
The one judgment item the 12-02 SUMMARY marked `human_judgment: true` (acceptance of Gate G12 given
author-derived literals) is the milestone's own declared constraint: ROADMAP v0.4 states oracle literals are
"author-derived from the Renesas SH7750 manual, cited per literal, written before implementation and paired
with negative controls; that independence limit is recorded". That condition is met and verified above, so
no new owner decision is requested.

## Open Non-Blocking Items (carried forward, not gaps)

1. **Core line-budget wording (IN-07).** Two readings of "1,200 lines" exist. Insertions (D-12-16 "Core growth", ROADMAP "addition"): 183, leaving 1,017. Total lines in `src/dreamblast.c` plus the header: 1,177, leaving 23. The 12-02 SUMMARY phrase "1,177 combined, bound for insertions 1,200" mixes them. Phase 13 (interrupt acceptance plus TMU0) will exceed the second reading. Phase 13 discussion should state which reading binds before planning.
2. **README stale** (IN-06) and **IN-04 hardening**, as above.
3. **`main` is classed protected by the commit guard.** All phase commits live on `gsd/phase-12-system-state-and-exception-entry-tracer`. The orchestrator or owner must fast-forward `main` or set `git.allow_default_branch_commits` before Phase 13.
4. **Bookkeeping not done by this verification:** `ROADMAP.md` still shows the Phase 12 checkbox open and "In Progress" in its progress table; `STATE.md` still says Phase 12 execution started. The orchestrator should update them on acceptance.
5. **Phase 14 owns:** native-host requalification of the new Core, the QUAL-02 portable and local-toolchain tier split (recorded in `system.json`), and QUAL-01/03/04 closure.

## Limits of This Verification (labelled NOT VERIFIED)

- **NOT VERIFIED: primary-manual wording.** No copy of the SH7750 manual PDF is in the repository and I did not fetch it. I checked the cited encodings with a non-author tool (the fresh `system_encoding_crosscheck` run, `sh-elf-as` 2.47, 21 forms), checked the arithmetic (SR mask 0x700083F3 sums correctly; TRAPA at 0x8C01001C gives SPC 0x8C01001E; 0x15 shifted left 2 is 0x54), and found the recorded RTE slot rule consistent with my own recollection of the manual. I did not re-read pages 171, 210, 223-224 against the PDF. This is the recorded QUAL-03 independence limit, not a new gap.
- **NOT VERIFIED: hardware accuracy.** Nothing here claims SH7091 or Dreamcast hardware equivalence; the phase does not either (`docs/verification.md` "Not qualified by Phase 12").
- **NOT VERIFIED: native macOS host with the new Core.** Deferred to Phase 14 by design.
- **Benchmark noise.** The host was loaded (load average about 10 from unrelated jobs). A single `tools/measure.py` run during that load read 8.08 ms and 8.94 ms, which looked like +12% and +27% against the recorded before medians. I treated that as load noise and replaced it with the interleaved A/B above (-0.3% and +0.8%), but I did not repeat `measure.py` on a quiet host. That script also refuses to run without a full check in the build directory, so my A/B used the benchmark binaries directly, not the exact harness.
- **Mutant coverage is sampled.** 32 mutants (plus the reviewer's 75 and the executor's 16) do not prove every behavior is pinned. They show the evidence is sensitive on the claims above.

## Gaps Summary

**No gaps found.** All five ROADMAP success criteria and all plan-level truths are verified by fresh executed
evidence in a fresh Release build directory and a fresh sanitizer build directory. Gate G12 passes. The code
review leaves no open Critical or Warning. Phase goal achieved.

---

_Verified: 2026-11-24T00:37:30Z_
_Verifier: Claude (gsd-verifier)_
