---
phase: 13-tmu0-timer-interrupt
verified: 2026-11-24T03:46:00Z
status: passed
score: 17/17 must-haves verified
covered_files:
  - .planning/phases/13-tmu0-timer-interrupt/13-01-PLAN.md
  - .planning/phases/13-tmu0-timer-interrupt/13-01-SUMMARY.md
  - .planning/phases/13-tmu0-timer-interrupt/13-02-PLAN.md
  - .planning/phases/13-tmu0-timer-interrupt/13-02-SUMMARY.md
  - CMakeLists.txt
  - docs/verification.md
  - include/dreamblast/dreamblast.h
  - src/dreamblast.c
  - tests/consumer/CMakeLists.txt
  - tests/consumer/timer.c
  - tests/fixtures/sh4/timer.json
  - tests/fixtures/sh4/timer_literals.json
  - tests/required-suites.json
  - tests/test_package.py
  - tests/test_scene_qualification.py
  - tests/test_timer_metadata.py
  - tests/test_timer_probe.c
  - tests/test_timer_state.c
covered_digest: "v4:sha256:a7872c448be4effe0ca0a2d6c3b10d5e5ecb6fa98aff96ee3e9417332bdf9039"
behavior_unverified: 0
overrides_applied: 0
---

# Phase 13: TMU0 Timer Interrupt Verification Report

**Phase Goal:** A developer can program TMU0 and receive its underflow interrupt at instruction boundaries on a declared synthetic time model, with deterministic continuation, reset and isolation.
**Verified:** 2026-11-24T03:46:00Z (verified tree: branch `gsd/phase-13-tmu0-timer-interrupt`, HEAD `1caacd1`; phase base `a81dd2c`; Phase 12 baseline for pinned files `f7c0729`)
**Status:** passed, with one open Warning (W-1, a retained-test sensitivity gap; the Core is correct) and informational items
**Re-verification:** No, initial verification
**Mode:** mvp (user story validated with `user-story.validate`: valid)

SUMMARY.md claims were not trusted. Every verdict below rests on a command run or a file read in this
verification. Anything I could not verify is labelled **NOT VERIFIED** in the Limits section.

## User Flow Coverage

User story: "As a homebrew developer, I want to program TMU0 and take its underflow interrupt with deterministic bounded delivery, so that I can pace guest work from a declared timer instead of a busy loop."

| Step | Expected | Evidence (fresh) | Status |
|------|----------|------------------|--------|
| Program IPRA, TCOR0, TCNT0, TCR0, TSTR from a guest | Original hand-assembled scene guest runs through the public API | `db-timer-state --group tracer`: `TRACER first-entry-delta=0x00000040 period=0x00000040 intevt=0x00000400 vector-offset=0x00000600 entries=2` (exactly once, Release and sanitizer) | ✓ |
| Take the underflow interrupt with bounded delivery | Entry at exact declared-model indices, `RTE` back, `run(a)+run(b)` equals `run(a+b)` | `split`, `budget`, `replay`, `isolation` groups pass; my own differential fuzz, 13 seeds, 0 divergences | ✓ |
| Same through an installed and a relocated SDK | Installed and relocated `timer-consumer` reproduce the tracer | `JOURNEY timer installed` and `JOURNEY timer relocated` each once in fresh `installed_consumer` output, Release and sanitizer | ✓ |
| Outcome: pace guest work from a declared timer | Model is declared, labelled synthetic, pinned by a test, reported not cycle-accurate | `MODEL divisor-4=16 divisor-16=64 divisor-64=256 ...` from observed deltas; scene `unsupported` string carries `cycle-accurate`, `TMU0-time-synthetic`, `retail-timing` | ✓ |

## Goal Achievement

### Observable Truths

ROADMAP success criteria 1 to 5 are the contract (R1 to R5). P1 to P12 are the plan-level truths that do not simply
restate a success criterion.

| #  | Truth | Status | Evidence |
|----|-------|--------|----------|
| R1 | SC1: a guest programs TSTR, TCOR0, TCNT0, TCR0 (UNF, UNIE, TPSC /4, /16, /64) and observes auto-reload counting, UNF set/clear semantics and TCNT0 reads matching cited, independently written literals | ✓ VERIFIED | Groups `regs`, `model`, `count`, `period`, `unf`, `coalesce`, `resync`, `stopped`, `freeze`, `zero-count` all exit 0 with a counted `GROUP NAME pass checks=N` line in Release and sanitizer builds. `MODEL ... first-entry-delta-4=0x00000040 first-entry-delta-16=0x00000100 first-entry-delta-64=0x00000400` printed once. Literals file: 76 entries (25 M, 15 S, 36 D), each with document, section, page. My own late-TCOR-write guest (see Spot-Checks) shows reload-only behaviour at 2 elapsed ticks on the real Core. Mutants: divisor swaps, `UNF write-1 sets/toggles/clears`, `no-reload`, `period-without-plus-one`, anchor off-by-one all killed. |
| R2 | SC2: interrupt (INTEVT 0x400, entry at VBR+0x600) only when IPRA level > SR.IMASK and BL clear; masked, blocked and uncleared-UNF each fail a distinct negative control | ✓ VERIFIED | `accept-matrix` (21 rows plus bank guest, 12,417 checks) and `slot` pass. Controls print `masked reason=no-entry ipra=0x8000 imask=8 bl=0 tcr=0x0120`, `blocked reason=no-entry ipra=0x8000 imask=7 bl=1 tcr=0x0120`, `uncleared-unf reason=excess-entries observed=3 expected=2`, each exactly once; pairwise distinct. Mutants `level == IMASK accepts` (`>=`), `<`, wrong nibble, BL ignored, BL inverted, vector 0x400/0x100/0x700, INTEVT 0x420, SGR/SSR not saved, IMASK set at entry, T cleared at entry, accept in slot: all killed. |
| R3 | SC3: declared, labelled synthetic time model (retired-instruction-to-tick relation) pinned by a test, separate from budget, snapshot and audio units, reported as not cycle-accurate in unsupported/limit strings | ✓ VERIFIED | `db_get_profile` run by me: scene string contains `cycle-accurate`, `TMU0-time-synthetic`, `retail-timing`, `interrupt-latency`, `interrupts-other-than-TMU0`, `TMU1-2`, `TOCR`, `input-capture`, `Holly-INTC`, `VBlank`, `timing`, `cycles`, `other-P4`, `SLEEP`, `user-mode`, `exception-reset-state`, and no whole `interrupts` or `TMU` token; the diagnostic string is identical to the `f7c0729` Core's. Group `units` (audio advance, framebuffer copy, observer reads, inspect between single steps change no entry index; entry consumes no budget). Mutants `entry counts as result.retired`, `entry ticks machine.retired`, `wake uses the per-call counter` killed in `budget`, `tracer`. Documented in the Phase 13 section of `docs/verification.md`. |
| R4 | SC4: results identical when a bounded run is split across `db_run` calls, after reset and across two instances; budget exhaustion never loses or duplicates an interrupt | ✓ VERIFIED | Groups `split` (8,426 checks), `budget`, `replay`, `isolation`, `dormant`, `fault` pass; probe `hidden-splits=145 invariant-steps=808 atomic=108`. My independent differential fuzz (reviewer's generator, harness stop-handling corrected, see Spot-Checks): 13 seeds x 3,000 programs, 4 random splits each, 0 divergences. |
| R5 | SC5: the phase's own negative controls (wrong divisor, wrong vector offset, masked, blocked, uncleared UNF, split budget, wrong expected value) fail explicitly in the canonical check | ✓ VERIFIED | All eight `CONTROL` lines and the `TIMER-CONTROLS:` summary appear exactly once with the exact reasons, in the Release and the sanitizer binaries: wrong-vector `stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C010600 opcode=0x0000`; wrong-expected-value `mismatch:intevt observed=0x00000400`; missing-output `missing-output`; wrong-divisor `mismatch:first-entry-delta observed=0x00000040`; masked; blocked; uncleared-unf; split-budget `split-diverged at=due-boundary field=retired delta=-1`. Exactly 8 `CONTROL` lines. The group is part of `timer_state`, which the canonical check runs. QUAL-01 closes in Phase 14, as the ROADMAP states. |
| P1 | IN-04 refusal is the first Phase 13 commit, adds no timer behaviour, and a 48-case observer probe proves a clean refusal | ✓ VERIFIED | `69c1137` is the first commit after `a81dd2c`; its `src/` diff is the single line `if (kind == DB_MEMORY_SYSTEM) return DB_INVALID_ARGUMENT;`. `db-timer-probe` prints `OBSERVER refused=48 canary=intact` exactly once. The line occurs once in the whole Core (line 421, inside `db_read_memory`). My mutant removing the refusal and flipping `allow_system` together crashes (rc -11), killed by `timer_state`, `timer_probe`, `system_state`. |
| P2 | Literals file and unregistered suite precede the first timer-behaviour `src/` commit; red run recorded and reproducible | ✓ VERIFIED | `69c1137` -> `bd17086` -> `9d11d0f` -> `fc7a3b9` by `git merge-base --is-ancestor`; `bd17086` is the latest suite or literals commit before `9d11d0f` (`git log -1 9d11d0f^ -- ...`). The suite and literals are byte-identical across `bd17086..9d11d0f` (`git diff --quiet`). Core at `bd17086` differs from `4a182c2` by `1 0 src/dreamblast.c`. I reproduced the red run: the `bd17086` suite compiled against the `69c1137` Core (sha256 `812a005f...cfcd49`, matches the record) exits 1 with `FAIL group=tracer reason=stop:DB_STOP_STORE_FAULT pc=0x8C01000A opcode=0x2A81 fault=0xFFD00004`, equal to the `red_run.printed` field. The same suite then passes (`--group tracer`) on the `9d11d0f` Core. |
| P3 | Diagnostic profile unchanged, `DB_API_REVISION` 5, header and every hash-pinned file byte-identical | ✓ VERIFIED | `git diff --exit-code f7c0729 -- include <15 pinned files>` exit 0; `git diff --exit-code 4a182c2 -- <11 Phase 12 pinned files> README.md` exit 0. Header blob `9205901803948a5750d893064dcce2940f92260d` is identical at `f7c0729`, `HEAD` and the worktree. `DB_API_REVISION UINT32_C(5)`. No timer symbol in the header. |
| P4 | Installed and relocated timer consumer reproduce the tracer; wrong-vector, wrong-expected-value, missing-output fail with three distinct observed reasons | ✓ VERIFIED | `ctest -V -R installed_consumer` run by me in both build dirs: `JOURNEY timer installed` and `JOURNEY timer relocated` count 1 each. `tests/test_package.py::timer_case` asserts nonzero exit and the exact full `FAIL: timer_tracer ...` line for each control and that the three lines are distinct. |
| P5 | Every commit that changes `tests/required-suites.json` extends the hard-coded set in `tests/test_scene_qualification.py` in the same commit; final inventory 33 | ✓ VERIFIED | Three commits touch the inventory (`69c1137`, `9d11d0f`, `69e04db`); each also touches `test_scene_qualification.py`. Inventory is 33 names, 33 unique (28 at `a81dd2c`); `scene_qualification_contract` passes; `docs/verification.md` line 410 says 33. |
| P6 | Pre-timer P4 neighbour matrix unchanged: refused addresses keep their prior stop, equal line for line to the pre-timer Core | ✓ VERIFIED | I compiled the HEAD suite against the pre-timer Core (`69c1137`) and against the current Core and ran `--group p4-neighbours`: both exit 0, 77 lines, `cmp` byte-identical, and equal to `timer.json` `p4_baseline.lines` (label "regression evidence ... not an independent oracle"). `P4-FORMS accepted=4 refused=6 diagnostic=30 mismatched=0` once. |
| P7 | TCR and TSTR refusals are atomic with the register address as `fault_address` | ✓ VERIFIED | `refusals` group (214 checks) and probe `atomic=108` (whole-struct memcmp, twice, timer idle and in flight). Mutants `TSTR high bits accepted`, `TPSC above 2 accepted`, `CKEG accepted`, `width mask dropped` killed in `refusals`/`regs`; a non-atomic TCR refusal (state mutated before `return 0`) is killed by the probe. |
| P8 | Diagnostic profile dormant; a guest that never writes TMU0/IPRA is byte-identical | ✓ VERIFIED | `dormant_equivalence` and `dormant_equivalence_compiled` pass in both configs (22 recorded programs, unchanged recording); `dormant` group (111 checks); mutant `diag-profile-sees-timer` killed by `p4-forms`, `system_state`, `timer_probe`. |
| P9 | Code review closure: 13-REVIEW findings resolved by 13-REVIEW-FIX | ✓ VERIFIED | See "Code Review Closure". 0 Critical; WR-01 to WR-05 fixed and re-proved; IN-02, IN-04, IN-05 (part), IN-06 fixed; IN-01 and IN-03 open Info by the fixer's stated scope. |
| P10 | Provenance admission, cross-assembly and the 33-suite inventory | ✓ VERIFIED | `timer_provenance`: `literals=76 arrays=12 expected-rows=89 controls=13/13 rejected`. `timer_encoding_crosscheck`: `14 guests (2144 words) assembled by sh-elf-as equal the committed arrays`, wrong word and missing tool rejected (a missing tool is a failure). Both ran directly and inside the canonical check. |
| P11 | Observer refusal asserted exactly once; observer flip recorded as expected-to-survive | ✓ VERIFIED | Lane output: `FLIP observer literal changed, the explicit refusal keeps every address refused (survives by design)` and `SELF-CONTROL refusal-removed rejected: the explicit system-memory refusal is not present exactly once in db_read_memory`. My grep: one occurrence in the Core, inside `db_read_memory`. |
| P12 | Gate G13 passes: split equality, every lane mutation killed in its named group, no general scheduler or Holly routing, Core within the bound | ✓ VERIFIED | See "Gate G13". Bound reported under both readings. |

**Score:** 17/17 truths verified (0 present, behavior-unverified; 0 overrides).

Every truth that asserts a state transition or an ordering/cancellation invariant (entry saves and bank exchange,
budget-end deferral, split equality, reset replay, atomic refusal) has a passing behavioural test that I executed, so
none is left PRESENT_BEHAVIOR_UNVERIFIED.

### Gate G13 (D-13-14)

**Verdict: PASS** under the recorded reading of the bound, with the alternative reading reported below.

| Condition | Result | Evidence |
|-----------|--------|----------|
| Split equality | PASS | Public `split` group (snapshot, retired, RAM digest, entry count at every k in 21-wide windows around STR0, each entry and each RTE, plus n single steps) and probe `hidden-splits=145`; independent fuzz 13 seeds x 3,000 programs x 4 splits, 0 divergences |
| Every lane mutation caught in its named group | PASS, 10/10 | Lane run by me: `vector-offset` tracer, `imask-compare` accept-matrix, `divisor-4-to-16` tracer, `no-reload` period, `spc-off-by-two` tracer, `no-bank-swap-on-entry` tracer, `no-bank-swap-on-rte` tracer, `accept-in-delay-slot` slot, `unf-set-blocks-fire` coalesce, `tcnt-write-resync-dropped` resync. `PASS: timer_mutation_lane baseline=pass killed=10/10 self-controls=5/5 observer-refusal=present-once observer-flip=survived` |
| No general event scheduler | PASS | One armed flag, one event, one wake value; the added Core lines contain no scheduler or queue. |
| No Holly/ASIC routing | PASS | Added Core lines contain no holly, asic, vblank, fpu, mmu, tlb or cache identifier; the only string hit is the scene `unsupported` list naming them as unsupported. |
| Core growth within the 1,200-line bound | PASS (recorded reading) | See below. |

**The 1,200-line bound, both readings, stated plainly.**

| Reading | Quantity | Result |
|---------|----------|--------|
| Insertions over `src/` and the header against `f7c0729` (the recorded default in STATE.md "Blockers/Concerns" and 13-CONTEXT D-13-14; also the plan's own assertion) | `git diff --numstat f7c0729 HEAD -- src include` = `311 9 src/dreamblast.c`, header 0 (net +302). Of these, 183 are Phase 12's, so Phase 13 added 128. | 311 of 1,200, headroom 889: within the bound |
| Total lines of `src/dreamblast.c` plus the header | `wc -l` = 1,161 + 144 = **1,305** (859 + 144 = 1,003 at `f7c0729`) | **Exceeds 1,200 by 105.** It was 1,177 at the end of Phase 12 and the Phase 12 verification warned that Phase 13 would exceed this reading. |

The ROADMAP stop text is "if the exception/timer addition grows beyond roughly 1,200 C lines, stop and rescope with the owner". "Addition"
supports the insertion reading, and D-13-14 fixed that reading before planning, so the gate is evaluated against it and passes. If the owner
intends the total-lines reading, the bound is exceeded and the stop would apply; nothing in the phase artifacts hides that, and the SUMMARY, docs and
review all report both figures. This is not counted as a gap, but it is the one scope reading an owner might wish to confirm. (The Core was not edited
after commit `9d11d0f`; `git log` over `src/dreamblast.c` shows only `69c1137` and `9d11d0f`.)

### Required Artifacts

| Artifact | Expected | Status | Details |
|----------|----------|--------|---------|
| `src/dreamblast.c` | IN-04 refusal, scene-gated TMU0/IPRA registers, lazy anchor, one hot-path compare, shared entry helper | ✓ VERIFIED | Full Core diff against `f7c0729` read. `tmu_write` validates before mutating; `tmu_arm` uses `uint64_t` and disarms instead of wrapping; one `tmu_wake <= retired` compare at loop top after the unchanged fetch check; `enter_exception` shared with TRAPA; all resolver branches gated on `machine->scene`. |
| `tests/test_timer_state.c` | Public-API suite, 24 groups (`tracer` plus 23 counted), eight controls | ✓ VERIFIED | All 24 groups run in both builds (`tracer` prints its own `TRACER` line, the other 23 a counted `GROUP` line); no skipped test. |
| `tests/test_timer_probe.c` | Same-source observer, hidden, atomic, saturation, init, stopped groups | ✓ VERIFIED | `PASS: timer_state_probe observer=48 hidden-splits=145 invariant-steps=808 atomic=108 saturation=pass init=pass`, Release and sanitizer. Labelled regression/atomicity check, not an oracle. |
| `tests/fixtures/sh4/timer_literals.json` | Manual-cited literals, red run, independence limit | ✓ VERIFIED | 76 entries with source; every `second_source` is null with a stated reason; the one inferred literal (`period-tcor-plus-1`) is marked `inferred`. |
| `tests/fixtures/sh4/timer.json` | P4 baseline, provenance, rights, controls | ✓ VERIFIED | Admitted by `timer_provenance` (13 controls). |
| `tests/test_timer_metadata.py` | Lane, provenance, cross-assembly | ✓ VERIFIED | All three groups run directly and inside the canonical check. |
| `tests/consumer/timer.c`, `tests/consumer/CMakeLists.txt`, `tests/test_package.py` | Installed/relocated consumer | ✓ VERIFIED | Exercised by fresh `installed_consumer` in both configs. |
| `docs/verification.md` Phase 13 section | Time model, acceptance, refusals, simplifications, limits, cost | ✓ VERIFIED | Present; states 33 suites, both line figures, independence limit, not-qualified list. |

**Artifacts:** 8/8 verified.

### Key Link Verification

| From | To | Via | Status | Details |
|------|----|-----|--------|---------|
| `tests/test_timer_state.c` | `src/dreamblast.c` | public `db_*` API only; guest stores into scene RAM and host single-stepping | ✓ WIRED | Suite links `dreamblast_core`; the red run fails at the first P4 store on the pre-timer Core and passes on the new one. |
| `tests/test_package.py` | `tests/consumer/timer.c` | installed then relocated prefix, positive and control modes | ✓ WIRED | JOURNEY lines once each, both configs. |
| `tests/test_timer_probe.c` | `src/dreamblast.c` | same-source include | ✓ WIRED | Mutating the Core copy kills the probe (13 mutants killed only by the probe in the review, and the probe killed `fire-no-refresh`, `refresh-wake-or`, `refresh-wake-unf-only` in my re-run). |
| `tests/test_timer_metadata.py` | `src/dreamblast.c` | bounded read, exact-once textual mutation of a temp copy, compile, run named group | ✓ WIRED | Lane output above. |
| `tests/test_timer_metadata.py` | `tests/consumer/timer.c` and `timer.json` | identical `case_timer_*_words` arrays; suite P4 table rendered to baseline lines | ✓ WIRED | Provenance controls `consumer-copy-divergence` and `changed-baseline-line` rejected. |
| `tests/required-suites.json` | `CMakeLists.txt` | inventory equals registered tests | ✓ WIRED | `Required enabled inventory verified` lists all 33 names in both runs. |

**Wiring:** 6/6 verified.

### Data-Flow Trace (Level 4)

The equivalent of a UI data-flow trace is guest word to Core to mailbox to checker. Guests store each observation into scene RAM, the host reads
the mailbox through `db_read_memory`, and `check_timer` builds its reason string from what it read. The wrong-vector, wrong-expected-value,
missing-output, wrong-divisor, masked, blocked, uncleared-unf and split-budget controls return eight different observed reasons, which shows the checker is driven by
observed data and not constants. The `TRACER` and `CONTROL` lines I grepped are printed from returned strings.

### Behavioral Spot-Checks and Fresh Executed Evidence

All commands were run by me in this verification, in fresh gitignored build directories or scratch directories outside the repository. The working tree
was not modified (`git status` shows only the pre-existing `.planning/config.json` and `.planning/state.json` changes).

| Behavior | Command | Result | Status |
|----------|---------|--------|--------|
| Canonical check, Release, fresh dir | `DREAMBLAST_BUILD_DIR=build-verify13 sh scripts/check.sh` (serial) | exit 0; `Required enabled inventory verified` (33 names); `100% tests passed out of 33`; `PASS: fresh executed evidence validated`; `check.json` outcome passed, total 22.8 s, CTest 21.5 s; `ctest.xml` 33 testcases, 0 failures, 0 skipped | ✓ PASS |
| Canonical check, sanitizer, fresh dir | `DREAMBLAST_BUILD_DIR=build-verify13-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` (serial) | exit 0; 33/33; `PASS: fresh executed evidence validated`; total 34.6 s, CTest 33.1 s; `flags.make` shows `-fsanitize=address,undefined -fno-sanitize-recover=undefined`; `CMAKE_BUILD_TYPE=Debug`, compiler `clang` | ✓ PASS |
| Tracer, model, eight controls, probe line | `build-verify13*/db-timer-state --group tracer|model|controls`, `db-timer-probe` | every exact line count 1 in both builds; 8 `CONTROL` lines | ✓ PASS |
| All 24 `timer_state` groups | `--group NAME` per group, both builds, and the default all-groups run | each exit 0 (`tracer` prints its `TRACER` line; the other 23 print a counted `GROUP NAME pass checks=N` line); `P4-FORMS accepted=4 refused=6 diagnostic=30 mismatched=0` | ✓ PASS |
| Installed and relocated timer consumer | `ctest -V -R installed_consumer` per build | `JOURNEY timer installed` and `relocated` count 1 each, Release and sanitizer | ✓ PASS |
| Mutation lane, provenance, cross-assembly | `tests/test_timer_metadata.py --group mutation|provenance|crosscheck` | killed=10/10 self-controls=5/5; controls=13/13 rejected; 14 guests (2144 words) equal `sh-elf-as` | ✓ PASS |
| Red run reproduction | `bd17086` suite against `69c1137` Core (scratch) | exit 1, exact recorded FAIL line; same suite passes on the `9d11d0f` Core | ✓ PASS |
| P4 matrix before/after | HEAD suite `--group p4-neighbours` against `69c1137` Core and current Core | 77 lines each, `cmp` identical, equal to `timer.json` baseline | ✓ PASS |
| Scene and diagnostic `unsupported` strings | `db_get_profile` program (scratch) against current and `f7c0729` Core | all required tokens present, no whole `interrupts`/`TMU`, diagnostic string identical | ✓ PASS |
| Reviewer's 193 mutants re-applied unchanged (scratch, nine-program portable C battery) | `mutate.py`, `mutate2.py` copied from `rev13/` against a fresh tree built from HEAD | 19 survivors, exactly the 19 listed in 13-REVIEW-FIX; the 14 real-gap mutants and 3 wake-cache mutants are all killed in groups `stopped`, `accept-matrix`, `freeze`, `zero-count` and by the probe | ✓ PASS |
| Verifier-owned mutants (58, scratch) | `vmut.py` | 56 killed (including the corrected `entry-no-continue`), 1 behaviourally equivalent, **1 survivor = W-1** (below) | ⚠️ see W-1 |
| Late TCOR write probe (scratch, same-source) | TCNT0=TCOR0=5 at /4, TCOR0=9 written at anchor+41 (2 ticks elapsed) | real Core: first underflow at anchor+96, TCNT0 as of anchor+42 = 3, TCOR0 = 9 (model holds). Stale-anchor mutant: underflow at anchor+64, TCNT0 1 (violated) | ✓ PASS (Core) |
| Independent differential fuzz (scratch) | reviewer's generator, 13 seeds x 3,000 programs, run(n) vs single steps vs 4 random splits over every hidden timer, system, bank and RAM field | 0 divergences, 0 invariant violations (see note on the harness) | ✓ PASS |
| Benchmark A/B | interleaved 60 runs each, `a81dd2c` Core vs current Core, same flags, `dreamblast-benchmark` | chunk 1,000,000: median 6.831 vs 6.948 ms (+1.7%, min 6.299 vs 6.249); chunk 1,000: 6.799 vs 6.903 ms (+1.5%, min 6.197 vs 6.128). Inside noise, no regression above 10% | ✓ PASS |
| Pinned-file byte equality | `git diff --exit-code` for the `f7c0729` and `4a182c2` sets, header blob hash | exit 0, identical | ✓ PASS |
| Debt markers and disabled tests | scan of every added line | no `TBD`, `FIXME`, `XXX`, `TODO`; only benign "skip" in data labels and a comment saying a missing tool is never a skip | ✓ PASS |

**Process note on the harness (not a phase defect).** My first attempt ran the Release and the sanitizer checks at the same time. The Release run failed with
`FAIL: evidence: compiled observations use another Core configuration` although 33/33 CTest passed: `tools/check.py` keeps one shared "latest-consumer
checkpoint" in the compiled-guest workspace, which the concurrent sanitizer run overwrote. I reran both serially and both pass. The two configurations must not
be checked concurrently in one checkout.

**Fuzz note.** On its default seed the reviewer's generator reports a "whole vs single-step" divergence at program 1790. I traced it to the harness: after a
fault stop the single-step machine was not given the final stopping call, so the loop-top timer fire that the whole run performs before faulting was not replayed
(whole TCR 0x0101, event 1,778; step TCR 0x0001, event 562, equal pc, registers, RAM). The Core is not at fault: that fire is not guest-observable because a guest
read always follows a loop-top fire. With the stopping call replayed, the default seed and seeds 1 to 12 all pass (about 39,000 programs, 156,000 splits). The
reviewer's recorded run used seed 1.

### Probe Execution

No shell probes (`scripts/*/tests/probe-*.sh`) exist or are declared by the plans. The C same-source probe `timer_state_probe` is a registered suite and ran in
both configurations. Step 7c: not applicable.

### Requirements Coverage

| Requirement | Source Plan | Description | Status | Evidence |
|-------------|-------------|-------------|--------|----------|
| TMR-01 | 13-01, 13-02 | Program TSTR, TCOR0, TCNT0, TCR0 (UNF, UNIE, TPSC /4, /16, /64); auto-reload, UNF semantics, TCNT0 reads; cited, independent literals | ✓ SATISFIED | R1, P6, P7. "Independent" is the recorded author-derived limit (QUAL-03 input), see Limits. |
| TMR-02 | 13-01, 13-02 | Interrupt only when IPRA level > IMASK and BL clear (INTEVT 0x400, VBR+0x600); masked, blocked, uncleared-UNF each have a distinct negative control | ✓ SATISFIED | R2, R5, P4 |
| TMR-03 | 13-01, 13-02 | Declared, labelled synthetic time model, pinned by a test, separate from budget, snapshot and audio units, listed as not cycle-accurate | ✓ SATISFIED | R3, P3 |
| TMR-04 | 13-02 | Identical across split `db_run` calls, reset and two instances; no lost or duplicated acceptance; coalescing while UNF is set | ✓ SATISFIED | R4, P8 |

IDs declared across the plans: 13-01 `[TMR-01, TMR-02, TMR-03]`, 13-02 `[TMR-01, TMR-02, TMR-03, TMR-04]`; union TMR-01 to TMR-04. REQUIREMENTS.md maps exactly
TMR-01 to TMR-04 to Phase 13 and nothing else; PACE-01/02 and QUAL-01 to QUAL-04 map to Phase 14. **No orphaned requirement; coverage 4/4.**

### Test Quality Audit

| Test | Linked Req | Skipped | Circular | Assertion level | Verdict |
|------|-----------|---------|----------|-----------------|---------|
| `timer_state` (24 groups) | TMR-01 to TMR-04 | 0 | Literals are manual-cited and committed before the Core; breadth expectations were computed by the executor's throwaway interpreter from the same author's reading (declared) | Value and behavioural | Sound; all 14 review real-gap mutants and 3 of the 4 wake-cache mutants killed, 56 of 58 verifier mutants killed; one retained blind spot (W-1) |
| `timer_state_probe` | TMR-03, TMR-04 | 0 | Same-source by design, labelled regression check, not an oracle | Behavioural (invariants after every step, whole-struct memcmp) | Sound |
| `timer_mutation_lane` | TMR-02, TMR-03 | 0 | No | Mutation (10 mutants, 5 self-controls, baseline control) | Sound but small: the ten committed mutants are a thin subset of what the suites catch |
| `timer_provenance`, `timer_encoding_crosscheck` | TMR-01 | 0 | Crosscheck uses a third-party assembler | Value plus 13 and 2 counted controls | Sound; local tier fails rather than skips when the toolchain is missing |
| P4 baseline | TMR-01 | 0 | Pre-timer Core output, labelled regression evidence | Value | Sound; reproduced |

Expected-value provenance: 25 M, 15 S (declared model choices and simplifications), 36 D (derived by arithmetic). Derived values prove the arithmetic and the
declared model, not hardware equivalence, which is the recorded independence limit.

### Anti-Patterns Found

None blocking. No `TBD`, `FIXME`, `XXX`, `TODO`, `HACK` or `PLACEHOLDER` marker, no "coming soon" text and no disabled or skipped test was added by the phase.
**Identifier-free public artifacts: PASS.** The plan's own gate regex over `timer_literals.json`, `timer.json`, `test_timer_state.c`, `test_timer_probe.c`,
`test_timer_metadata.py`, `tests/consumer/timer.c` and the Phase 13 section of `docs/verification.md` finds no decision, finding, addendum, requirement or criterion identifier, no planning
path, no `RESEARCH`/`CONTEXT` word and no home path. A broader scan of every line added since `a81dd2c` in non-planning files (decision ids, review ids, ADR ids,
`.planning`, `/Users/`, `/home/`) is also clean. Two older lines in `docs/verification.md` match the gate pattern but predate Phase 13: line 277 (a `.planning`
path, commit `ae64db0`, Phase 8) and line 528 ("criterion-5 controls", commit `287ed47`, Phase 12). STATE.md assigns the line 277 cleanup to Phase 14; line 528 is the
same class and is worth including there.

### Code Review Closure

`13-REVIEW.md` (status `issues_found`): 0 Critical, 5 Warning, 6 Info. `13-REVIEW-FIX.md` (status `all_fixed`).

| Finding | Verdict by this verification |
|---------|------------------------------|
| WR-01 stopped timer arms or fires (`fire-no-armed-gate`, `w-tcr-rearm-stopped`, `w-tcnt-no-str0-gate`) | Fixed and re-proved: all three killed in group `stopped` and by the probe (commit `04cf031`) |
| WR-02 TCOR write with STR0 clear (`w-tcor-loads-tcnt`) | Fixed: killed in group `stopped` row `tcnt_kept` (`f722947`) |
| WR-03 IPRA store and read-back (`w-ipra-or`, `-mask`, `-clear-low`, `-read-only-top`, `rd-ipra-masked`) | Fixed: all five killed in `accept-matrix` rows 12 and 17 (`102441d`) |
| WR-04 freeze instant (`w-str0-freeze-plus1/-minus1`, `w-tcr-freeze-plus1/-minus1`) | Fixed: all four killed in group `freeze` (`3587ef7`) |
| WR-05 zero count (`arm-tcor0-special`) | Fixed: killed in group `zero-count` and by the probe (`0259fcb`) |
| IN-02 wake cache has no pin | Partly fixed: `fire-no-refresh`, `refresh-wake-or`, `refresh-wake-unf-only` killed by the probe. `run-fire-no-gate` (always take the slow path) still survives; it is performance-only. |
| IN-04 orphaned comment | Fixed: the comment is gone |
| IN-05 uncompared printed counts, misnamed mutant | Partly fixed: the mutant is renamed `unf-set-blocks-fire` (still killed in `coalesce`); printed counts are still compared only against "non-zero" in one gate |
| IN-06 stale Phase 12 docs | Fixed: the Phase 12 P4-window, unsupported-token and not-qualified paragraphs now say "As of Phase 12 ... Phase 13 later ..."; "owned by Phase 14" wording replaced |
| IN-01 impossible-state guards, IN-03 bare register indices | Open, Info, out of the fixer's stated scope; behaviourally inert |

Re-applying the reviewer's 193 mutants over the fixed tree leaves exactly the 19 survivors that 13-REVIEW-FIX lists (7 unreachable or redundant guards, 7 equivalent
rewrites, 2 no-op harness edits, 2 survive-by-design, 1 performance-only). **Open Critical: 0. Open review Warning: 0.** The fixes edited no `src/` or header file.

## Warnings

### W-1: Retained tests do not pin a TCOR0 write that arrives after whole ticks have elapsed (verifier-found; the Core is correct)

**Evidence.** A single-edit mutant of `tmu_write` index 4 that freezes TCNT at the write instant but re-arms from the old anchor
(`machine->tmu_tcnt = tmu_count(machine, now); tmu_arm(machine, machine->tmu_anchor);`) survives all nine portable C suites, including `timer_state`, `timer_state_probe`
and `system_state`. It is not a rare class: against the real Core it changes the final guest-visible state of 582, 635, 654 and 605 of 3,000 random programs on four
seeds. My scratch guest (TCNT0 = TCOR0 = 5 at /4, TCOR0 = 9 stored at anchor+41) shows the mutant firing at anchor+64 instead of anchor+96 and reading TCNT0 1 instead of 3.
**Why it survives.** The only running-timer TCOR guest (resync block B2) stores TCOR0 at offset 12, before the first 16-instruction tick, so "freeze and re-arm from the old
anchor" equals "do nothing" there. The re-anchoring variants I tried (`anchor = now + 1` from the count, and a write that reloads TCNT) are killed in group `resync`.
**Impact.** This is regression protection for the pinned rule "a TCOR0 write while counting changes only the reload value", not a defect. On the real Core that rule holds after two
elapsed ticks (guest above), so the success criteria are met. It is the same class as the review's WR-02 and WR-04.
**Recommended fix (small, no Core change).** Add one `resync` row with the TCOR0 store at an offset above one tick (for example 41 at /4 with N = 5) that reads TCNT0 just after
the store (literal 3) and the first underflow index (literal anchor + 96), with a `derived:` tag and a `timer.json` pin refresh; optionally add `v-tcor-write-rearm-same-anchor` to
the lane, which needs the lane cap of 10 raised to 11. Either close it before the merge or carry it as the first test item of Phase 14; it does not need a new plan.

## Human Verification Required

None. All verifiable items were checked programmatically, which matches AUTONOMY.md's request for zero routine manual UAT. The one judgment already recorded by the
milestone (literals are author-derived from one manual and are not an independent oracle) is the declared independence limit, not a new owner decision. The
total-lines reading of the Core bound is reported above for awareness; it does not need a decision unless the owner prefers that reading.

## Open Non-Blocking Items (carried forward, not gaps)

1. **W-1** above.
2. **Core bound reading.** See Gate G13. Total lines 1,305 exceed 1,200; insertions 311 do not. Phase 14 or v0.5 ("splitting `src/dreamblast.c`" is already deferred in 13-CONTEXT) should be aware that the total-lines figure will keep growing.
3. **Review Info items left open:** IN-01 (impossible-state guards), IN-03 (bare register indices), the performance-only `run-fire-no-gate` survivor, and uncompared printed counts (IN-05).
4. **Docs.** `docs/verification.md` line 277 (`.planning` path) and line 528 ("criterion-5") predate Phase 13 and belong to the Phase 14 documentation pass. The measured-cost figures in the Phase 13 docs section (Release 19.1 s, sanitizer 29.1 s) are single-run values on a loaded host; my fresh serial runs took 22.8 s and 34.6 s on a host with load 7 to 10, so they differ by 15 to 20 percent. Nothing relies on them.
5. **Bookkeeping not done by this verification:** `ROADMAP.md` still shows the Phase 13 checkbox open and "In Progress"; `STATE.md` says "EXECUTING"; `13-VALIDATION.md` is still `status: draft`, `nyquist_compliant: false`; `REQUIREMENTS.md` already shows TMR-01 to TMR-04 Complete (set by plan completion before this verification). `main` is classed protected by the commit guard, so the orchestrator must fast-forward it from `gsd/phase-13-tmu0-timer-interrupt`. `.planning/config.json` and `.planning/state.json` carry pre-existing uncommitted changes that this verification did not touch.
6. **Deferred to Phase 14 by design (not Phase 13 truths):** native-host requalification of the new Core, the stale README scene-profile text, the QUAL-01/02/03/04 closeout.

## Limits of This Verification (labelled NOT VERIFIED)

- **NOT VERIFIED: primary-manual wording.** No copy of the SH7750 manual (R01UH0456EJ0702 Rev. 7.02) is in the repository and I did not fetch it. I did not re-read the cited pages (for example sections 12.2.6, 12.3.1, 12.5.1, 12.5.2, 19.4.1) against the PDF. I checked encodings with a non-author tool (`sh-elf-as`, 14 guests, 2,144 words) and checked the arithmetic and the declared model with independent guests and mutants. Every literal has `second_source` null with a stated reason, so the oracle is author-derived from one manual: the recorded QUAL-03 independence limit. The model constants 16, 64 and 256, the anchor at store index + 1 and the freeze instant are declared project choices (kind S), not manual statements.
- **NOT VERIFIED: SH7091 equivalence and hardware timing.** The phase claims neither (`TMU0-time-synthetic`, `cycle-accurate` and `retail-timing` are unsupported tokens).
- **NOT VERIFIED: native macOS host with the new Core.** Deferred to Phase 14 by design.
- **Benchmark A/B is coarse.** Each sample is a short process run (about 7 ms) and the host load was 7 to 13, so it resolves roughly 2 to 5 percent; I did not use `tools/measure.py`.
- **Mutant coverage is sampled.** 58 verifier mutants plus the reviewer's 193 do not prove every behaviour is pinned. They show the evidence is sensitive on the claims above, with W-1 as the one measured exception.
- **Equivalence of two survivors is argued, not proved:** `fire-rearm-now` produced identical guest-visible state on 12,000 random programs (the fire always occurs at `retired == event`), and the guards in IN-01 are unreachable by inspection.

## Gaps Summary

**No gaps found.** All five ROADMAP success criteria and all plan-level truths are verified by fresh executed evidence in a fresh Release build directory and a fresh
sanitizer build directory. Gate G13 passes under the recorded reading of the bound (311 inserted lines of 1,200), with the 1,305-line total reported and exceeding 1,200
under the alternative reading. The code review leaves no open Critical or Warning. One new Warning (W-1) is recorded: a small retained-test blind spot for a late TCOR0 write,
with the Core behaving correctly. Phase goal achieved.

---

_Verified: 2026-11-24T03:46:00Z_
_Verifier: Claude (gsd-verifier)_
