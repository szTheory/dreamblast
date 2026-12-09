---
phase: 14-compiled-paced-journey-and-closeout
plan: "04"
subsystem: verification-closeout
tags: [control-ledger, ctest-junit, check-json, mutation-lane, cross-assembly, public-text-scrub, evidence-contract, frozen-source, exact-artifact-digests, measured-cost]

requires:
  - phase: 14-03
    provides: native paced lane, canonical full-tier binding of the paced image, tools/qualify_paced.py, inventory of 37 suites (29 portable, 8 local)
  - phase: 14-02
    provides: admitted 1,552-byte paced guest, paced_literals.json, tests/test_paced_state.c and the two scene decodes (AND #imm,R0 and SHLD Rm,Rn)
  - phase: 14-01
    provides: schema 2 tier inventory, tier-forced canonical check and the same-commit inventory pin rule
provides:
  - control ledger (tests/required-controls.json, 37 entries) read from CTest JUnit by the canonical check, with CTestCustom.cmake raising the passed-test output cap and a controls block (ledger digest, entry count, tier) in check.json
  - four paced metadata suites (paced_provenance, paced_mutation_lane portable; paced_guest_admission, paced_encoding_crosscheck local) and the evidence_contract portable suite, inventory 37 to 42 (32 portable, 10 local)
  - Phase 14 section of docs/verification.md, a rewritten README scene paragraph and tier section, and a public-text scrub
  - frozen-source closeout evidence: Release, sanitizer, fresh-clone portable, native background, qualifier and benchmark runs with digests and measured costs for the local archive
affects: [independent code review, phase verification, milestone audit, milestone completion and archive, v0.4 tag]

plan_head_before: f04f85ff31b35ce907feee5596d9c424327a467d
plan_head_after: c1c6ef55200342ea5830b2a608d534c9f053918d
commits: 5

actuals:
  tokens: 19900
  tasks: 5
  commits: 5

tech-stack:
  added: []
  patterns:
    - "a control line printed by a suite is evidence only when CTest keeps it: CMake writes CTestCustom.cmake and check.py refuses a build directory without the raised cap before the tests run"
    - "the ledger stores exact whole lines per suite and tier; the check requires each applicable line exactly once in that suite's JUnit output, refuses a truncated or empty output and a suite absent from the run, and records the ledger digest"
    - "the mutation lane applies each textual mutant exactly once to a temporary Core copy and demands a named paced_state group failure; a compile failure is a lane error and a comment-only edit must be reported as survived"
    - "public-text rules are enforced by a portable suite whose patterns are built from fragments so it never matches itself"

key-files:
  created:
    - tests/required-controls.json
    - tests/test_paced_metadata.py
    - tests/test_evidence_contract.py
  modified:
    - CMakeLists.txt
    - tools/verification.py
    - tools/check.py
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - tests/test_system_state.c
    - docs/verification.md
    - README.md

key-decisions:
  - "Owner answer carried through the closeout: Background only. No own-window run, no old 216-byte or 484-byte lane re-run, nothing run in the foreground; own-window evidence is unavailable with reason not-authorised and never counted as passed"
  - "The CTestCustom.cmake cap check runs just before the tests stage, not right after configure, so the existing harness contract (which drives check.py on a synthetic build directory and expects a failure at the inventory stage) keeps its meaning unchanged"
  - "validate_controls takes the inventory policy as an optional fifth argument so a ledger entry for a suite outside the required inventory, or a local-toolchain suite with a portable tier, is refused"
  - "The paced provenance group checks each expected row of tests/test_paced_state.c by resolving its word to a listed encoding and recomputing the result from a second statement of the cited rule; neighbour rows that must not decode count as derived. tests/test_paced_state.c was not edited"
  - "Docs measured-cost bullet was committed before the freeze from the Task 4 runs; the authoritative frozen-source costs are in this file"
  - "QUAL-04 is left open: this plan produced its exact-artifact inputs, but independent review, phase verification, the milestone audit and the archive are lifecycle steps that have not run"

patterns-established:
  - "Ledger lines are generated from a fresh JUnit run, never typed by hand"
  - "Each commit that registers a suite updates the inventory, the hard-coded sets, the docs inventory sentence and the ledger in one commit"

requirements-completed: [QUAL-01, QUAL-03, PACE-02]

coverage:
  - id: D1
    description: "Control ledger end to end: CTestCustom.cmake, required-controls.json, control_ledger_errors, validate_controls and the controls block of check.json, in Release and sanitizer configurations"
    requirement: QUAL-01
    verification:
      - kind: integration
        ref: "DREAMBLAST_BUILD_DIR=build-p14 sh scripts/check.sh and build-p14-san (final frozen runs d773cc2c... and 2488af3a...: controls entries 37, ledger sha256 4c1c8cad..., tier full); ledger mutation script refused a changed reason and a duplicate entry"
        status: pass
    human_judgment: false
  - id: D2
    description: "Four paced metadata suites: admission 8/8, provenance 13/13, mutation lane 10/10 killed with 4/4 self-controls, cross-assembly 40 words with 2/2 controls"
    requirement: QUAL-01
    verification:
      - kind: integration
        ref: "ctest -R '^(paced_guest_admission|paced_provenance|paced_mutation_lane|paced_encoding_crosscheck|scene_qualification_contract)$' 100% passed out of 5; each group log has exactly one complete PASS line"
        status: pass
    human_judgment: false
  - id: D3
    description: "Phase 14 section in docs/verification.md, README scene paragraph and tier section, and the scrub of private paths, review tags and criterion wording"
    requirement: QUAL-03
    verification:
      - kind: unit
        ref: "python3 -I tests/test_evidence_contract.py (PASS: evidence_contract ledger-controls=8/8 public-controls=3/3 rejected public-files=clean; PUBLIC-FILES scanned=102); diff against 4a182c2 of tests/test_system_state.c is four comment lines"
        status: pass
    human_judgment: true
    rationale: "The gates prove required phrases are present and forbidden tokens absent; whether the prose is accurate, complete and readable needs a reader"
  - id: D4
    description: "evidence_contract portable suite with eight ledger controls and three public controls, registered with inventory 42 (32 portable, 10 local)"
    requirement: QUAL-01
    verification:
      - kind: integration
        ref: "full Release check 42 of 42 suites passed with evidence_contract executed; tier_contract and scene_qualification_contract passed"
        status: pass
    human_judgment: false
  - id: D5
    description: "Frozen-source closeout: Release, sanitizer, fresh-clone portable (32 suites, ledger 26), native background positive and controls, qualifier and benchmark all pass on commit c1c6ef5"
    requirement: QUAL-04
    verification:
      - kind: integration
        ref: "build-p14 and build-p14-san check.json, fresh clone build-portable check.json, python3 -I tools/qualify_paced.py (PASS: paced qualification release=d773cc2c... sanitizer=2488af3a... native=b10fe30f... own-window=unavailable)"
        status: pass
    human_judgment: false
  - id: D6
    description: "Own-window key delivery and the old 216-byte and 484-byte native lanes on the current Core were not run: the owner chose background only"
    requirement: PACE-02
    verification: []
    human_judgment: true
    rationale: "Needs an active key window on the shared computer and an owner authorisation that was not given; recorded unavailable with reason not-authorised and never counted as passed"

duration: 21min
completed: 2026-11-25
status: complete
---

# Phase 14 Plan 04: Control Ledger, Paced Metadata Suites, Public Documentation and Frozen-Source Closeout Summary

**The canonical check now fails closed on 37 required control lines read from CTest JUnit (ledger digest and count in check.json), five new suites (four paced metadata suites with a 10 of 10 mutant kill and an evidence contract over the ledger and 102 public files) lift the inventory to 42, the public text states the synthetic time model, the oracle limit and the unqualified claims, and every final gate passed on frozen commit c1c6ef5 with digests and measured costs recorded.**

## Performance

- **Duration:** about 21 min of wall clock (plan start stamp 2026-11-25T13:41:44Z; evidence collection ended 13:59:22Z; this file and the state updates followed)
- **Tasks:** 5 of 5 (Task 5 is evidence-only and made no commit)
- **Files:** 11 changed outside the planning directory (3 created, 8 modified), +1,201 and -26 lines against the plan head, split over 5 commits

## Accomplishments

- **Control ledger (Task 1, tracer):** `CMakeLists.txt` writes `CTestCustom.cmake` (passed and failed output caps 262,144). `tests/required-controls.json` holds verbatim lines taken from a fresh JUnit run: five Phase 12 controls and their summary, eight Phase 13 controls and their summary, the timer mutation PASS line, two identity controls and the system and timer journeys for installed and relocated, the paced journeys (full only), six paced SDK controls with their PASS line and the paced driver contract PASS line. `tools/verification.py` gained `control_ledger_errors`, `validate_controls` and `validate_ctest_custom`; `tools/check.py` refuses a build directory without the raised cap before the tests, validates the ledger after the JUnit check (failure stage `controls`) and writes `report['controls']`.
- **Paced metadata suites (Task 2):** `tests/test_paced_metadata.py` with four groups, registered with their ledger lines in one commit (41 suites, 31 portable, 10 local at that commit).
- **Public documentation (Task 3):** the Phase 14 section, one current inventory sentence, a dated Phase 13 inventory, a rewritten README scene paragraph and a paced guest and tiers section; the private planning path, the roadmap-criterion phrase and four review tags are gone.
- **Evidence contract (Task 4):** `tests/test_evidence_contract.py`, registered as portable (42 suites, 32 portable, 10 local), with its PASS line in the ledger.
- **Frozen-source closeout (Task 5):** see Execution evidence.

## Task Commits

1. **Task 1: control ledger end to end (tracer)** - `1b2bf4f` (feat; amended once, see Deviations)
2. **Task 2: paced admission, provenance, mutation lane and cross-assembly suites** - `2d98752` (feat)
3. **Task 3: Phase 14 documentation, README rewrite and identifier scrub** - `b3f7a61` (docs)
4. **Task 4: evidence_contract suite** - `807e23c` (feat)
5. **Pre-freeze measured-cost record for the docs** - `c1c6ef5` (docs)
6. **Task 5: frozen-source closeout** - no commit by design (evidence only on `c1c6ef5`)

**Plan metadata:** the docs commit that carries this file, STATE.md, ROADMAP.md and REQUIREMENTS.md.

## Files Created/Modified

- `tests/required-controls.json` - the ledger (37 entries; 26 apply to the portable tier)
- `tools/verification.py`, `tools/check.py`, `CMakeLists.txt` - validator, driver binding and CTestCustom.cmake; registrations of the five suites
- `tests/test_paced_metadata.py` - groups admission, provenance, mutation, crosscheck (671 lines)
- `tests/test_evidence_contract.py` - ledger and public groups (255 lines)
- `tests/required-suites.json`, `tests/test_scene_qualification.py` - inventory and pinned sets (42, 32, 10)
- `docs/verification.md`, `README.md`, `tests/test_system_state.c` - public text and four comment lines

## Decisions Made

See key-decisions. The ledger lines were generated by script from a fresh run's output so no line was typed; the four paced metadata lines and the evidence_contract line were copied from the group logs and then proven by the check itself.

## TDD record

- **Task 1 RED (before any change):** `tests/required-controls.json` absent (FileNotFoundError), `control_ledger_errors` absent from `tools/verification.py` (KeyError) and `controls` absent from `build-p14/evidence/check.json` (KeyError), matching the plan's HEAD=error markers. GREEN: both configurations pass with a controls block; a changed reason (`imask=8` to `imask=9`) and a duplicated entry are refused by the validator.
- **Tasks 2 and 4:** the target files did not exist at the plan head, so no failing run of them was possible. The semantic negative evidence is their own counted controls (13, 8 and 3 rejected, each for its asserted reason) and the lane's 10 killed mutants plus 4 self-controls.

## Paced metadata lane results (Task 2)

- **admission:** `PASS: paced_guest_admission controls=8/8 rejected` (changed image byte, changed trampoline word, wrong vector symbol, changed SR literal word, changed source digest, symlinked manifest, duplicate manifest key, rights authorized; each on a temporary copy of the retained build).
- **provenance:** `PASS: paced_provenance literals=14 words=40 controls=13/13 rejected`; 40 guest words (21 core ids, 12 data words, 3 listed encodings, 4 trampoline words counted in the words total), 41 expected rows linked to a listed encoding with their values recomputed from a second statement of the cited rule, 38 neighbour rows counted as derived. Reviewed pin over the canonical `paced_literals.json`: `300389f55aa45b442ca334aa41b1f43da55d79838927c7641425a192b4bb1c6d`.
- **mutation:** `PASS: paced_mutation_lane baseline=pass killed=10/10 self-controls=4/4`. Mutants, each applied exactly once to a temporary copy of `src/dreamblast.c`, with the group that killed it:

| Mutant | Anchor (exact text in the Core) | Killed by |
|---|---|---|
| and-or-operator | `machine->state.gpr[0] &= (uint32_t)(opcode & UINT16_C(0x00ff));` to `\|=` | literals |
| and-sign-extended-immediate | same anchor, immediate sign-extended through `int8_t` | literals |
| and-decode-mask-widened | `(opcode & UINT16_C(0xff00)) == UINT16_C(0xc900)` to mask `0xfd00` | neighbours |
| and-scene-gate-removed | `machine->scene != 0U && (opcode & UINT16_C(0xff00)) == UINT16_C(0xc900)` without the gate | diagnostic |
| shld-direction | `machine->state.gpr[n] <<= amount;` to `>>=` | literals |
| shld-count-mask | `const unsigned amount = (unsigned)(control & UINT32_C(31));` to `UINT32_C(15)` | literals |
| shld-negative-count | `machine->state.gpr[n] >> (32U - amount) : 0U;` to `>> amount : 0U;` | literals |
| shld-sign-test-inverted | `if ((control & UINT32_C(0x80000000)) == 0U)` to `!= 0U` | literals |
| shld-decode-mask-widened | `(opcode & UINT16_C(0xf00f)) == UINT16_C(0x400d)` to mask `0xf00d` | neighbours |
| shld-scene-gate-removed | `machine->scene != 0U && (opcode & UINT16_C(0xf00f)) == UINT16_C(0x400d)` without the gate | diagnostic |

  Lane self-controls (4): an anchor with zero matches, an anchor with two matches (`tmu_refresh(machine);`), new text equal to old, and a comment-only edit (the AND arm comment) reported as survived.
- **crosscheck:** `PASS: paced_encoding_crosscheck words=40 controls=2/2 rejected` (sh-elf-as and sh-elf-objdump reproduce every `suite_paced_*_words` word and the four trampoline words; a changed word and a missing tool are rejected).

## Ledger entry counts

| Configuration or tier | Entries applied | Ledger sha256 |
|---|---|---|
| Release, tier full (`d773cc2c...`) | 37 | `4c1c8cadf94e765e5c0bb86376417023a9cc4fd3377b23c4246c7f6996e06ffa` |
| Debug sanitizer, tier full (`2488af3a...`) | 37 | same |
| Fresh clone, Release configuration, tier portable (`9a33d7fb...`) | 26 | same |

By suite: system_state 6, timer_state 9, timer_mutation_lane 1, installed_consumer 8 (6 portable, 2 paced full only), paced_guest_contract 7 (full only), paced_host_driver_contract 1, paced_provenance 1, paced_mutation_lane 1, paced_guest_admission 1 (full only), paced_encoding_crosscheck 1 (full only), evidence_contract 1.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 1 - Bug] Edit dropped the space after a CMake variable name**
- **Found during:** Task 1, reading the commit diff after the first commit (the Release and sanitizer checks had passed only because the persisted CMake cache still held the old manifest path)
- **Issue:** the edit tool stripped a trailing space, giving `set(DREAMBLAST_COMPILED_MANIFEST"${...` which a fresh configure would have mis-parsed (the fresh-clone portable and every new checkout would have failed)
- **Fix:** restored the space and amended the unpushed Task 1 commit (`d573443` became `1b2bf4f`); the diff against the plan head then showed three pure additions; the Release and sanitizer checks were re-run on the corrected commit (27.91 s and 41.20 s) and every later run reconfigured from the corrected file, including the fresh clone
- **Files modified:** CMakeLists.txt
- **Commit:** `1b2bf4f`

**2. [Rule 3 - Blocking] Output-cap check placed too early broke the harness contract**
- **Found during:** Task 1, first Release check (`harness_contract` failed with `FAIL: controls`)
- **Issue:** `tests/test_harness.py` drives `tools/check.py` on a synthetic build directory without `CTestCustom.cmake` and expects the failure to be at the inventory stage; refusing the build directory right after configure moved the failure earlier
- **Fix:** the cap check now runs just before the tests stage, after the inventory and the guest admissions; the harness contract is unchanged
- **Files modified:** tools/check.py
- **Commit:** `1b2bf4f`

**3. [Rule 3 - Blocking] Trampoline load written in the manual's notation does not assemble**
- **Found during:** Task 2, crosscheck group (`sh-elf-as`: offset to unaligned destination)
- **Issue:** the committed trampoline text `mov.l @(1,pc),r0` uses the manual's longword displacement; the assembler wants a byte offset
- **Fix:** the crosscheck translates `@(N,pc)` to `.+(4N+4)` before assembling (`.+8` gives 0xD001); no committed fixture changed
- **Files modified:** tests/test_paced_metadata.py
- **Commit:** `2d98752`

**4. [Rule 2 - Missing critical] Stale public statements about guest count and manifests**
- **Found during:** Task 3
- **Issue:** the README intro said two compiled guests and named the 172- and 216-byte manifests only; docs/verification.md named only "both" manifests
- **Fix:** three guests with the 1,552-byte manifest named; "the admitted guest manifests"
- **Files modified:** README.md, docs/verification.md
- **Commit:** `b3f7a61`

**5. [Plan wording] Expected-row gate for the paced suite**
- The plan asks that every expected row name a literal id or a derived tag, which fits tables with per-row comments; the paced suite rows carry none and the suite is not in this plan's file list. The gate resolves each row's word to a listed encoding, recomputes its values from a second statement of the cited rule (41 rows) and counts neighbour rows that must not decode as derived (38).

**6. [Plan wording] Shell and summary line**
- The plan's group loop leaves `$a` unquoted, which zsh does not split; the groups were run under bash. CMake 4.4.3 prints `100% tests passed out of N`, not `0 tests failed out of N`; per-test Passed lines and exit status were used.

**7. [Plan addition] Separate pre-freeze docs commit**
- The measured-cost bullet for the 42-suite checks could only be written after Task 4's runs, so it was committed as its own docs commit before the freeze (`c1c6ef5`), which is the frozen head.

**Total deviations:** 4 auto-fixed (1 bug, 2 blocking, 1 missing-critical) and 3 plan notes. **Impact:** none on outcomes; the amended commit was local and unpushed.

## Issues Encountered

- One first Release attempt failed at the test stage for the reason in deviation 2 (not recorded in the cost sum; its check.json was overwritten by the next run).
- The Release and sanitizer runs after the first Task 1 commit passed with the typo only because of the persisted cache; reading the diff, not a test, found it.

## User Setup Required

None. The portable tier needs only CMake, Python and a C compiler; the full tier needs the retained `build-phase9`, `build-phase10` and `build-phase14` directories as before.

## Execution evidence

Environment: AppleClang 21.0.0.21000101, arm64 Darwin, CMake 4.4.3, Python 3.14.4, branch `gsd/phase-14-compiled-paced-journey-and-closeout`, frozen source head `c1c6ef55200342ea5830b2a608d534c9f053918d`. No own-window run, no old-lane run and nothing in the foreground; no GUI activation, key window, screen capture or computer-use. The shared host load was high, so durations are indicative and nothing inside roughly 20 percent is claimed.

**Frozen-source sequence (serial, one background script, 2026-11-25 from 13:56:27Z to 13:58:03Z):** freeze check (clean porcelain under the verification directories), Release, sanitizer, fresh-clone portable, native positive, native controls, qualifier, benchmark; all exit 0.

### Digests for the archive

| Item | Value |
|---|---|
| Branch head (frozen) | `c1c6ef55200342ea5830b2a608d534c9f053918d` |
| Release `check.json` run id / sha256 | `d773cc2ca19c453eabdaad14354d1c88` / `c3c61ff2f8ecdaaada1bd11ee47fcda8912a231189524d5d4652f3d2af292e3f` |
| Sanitizer `check.json` run id / sha256 | `2488af3a65be49669de245504b050579` / `83dcf394eddb6151b39492a1898a0aa6754c4efdd64409a9f5a21984d6857cb7` |
| Portable (fresh clone) `check.json` run id / sha256 | `9a33d7fb3d784285a32a20ac7716e355` / `84a9ccbf329204ee84e03314e74b1d4fb5499b660aa7af5ed95f541890b188b2` |
| Release build identity | `dreamblast-388e722a760023bac5a488d673383a3fc4de923dff55f72bd05c586db26fa7d8` |
| Sanitizer build identity | `dreamblast-a7f40b8feb8ca173c7ea88588e4b3ea68ca54d7318ff7bc44e3cf96b3ba30155` |
| Source manifest digest (SHA-256 of the 99 `verification_source:` entries of `check.json`, sorted keys, compact JSON; identical in both configurations) | `401bb679c349932deb3051445bf3c5330186cbdc6ec9455d1b88bf35f2a7c0bd` |
| Core archive, Release | `2b36524bf0622a5dab8964eaa494d0fc59d89bc462f63057de733fa2233f8a75` |
| Core archive, Debug sanitizer | `d67f4508c9d0f0d19af04a5ddb0d20cc6a4d7803198e9dfc3365a2aaa6b369fc` |
| Release / sanitizer JUnit sha256 | `d98801ebf009dcfdd58e1cfe05ec3f10e8c8e978053eb9092ce559c55fb73dc9` / `e1e170caf6541842d56a7ea5ddf40a0b551eb05eb13e95e3277b0e3c8999ffb8` |
| Ledger `tests/required-controls.json` sha256 | `4c1c8cadf94e765e5c0bb86376417023a9cc4fd3377b23c4246c7f6996e06ffa` |
| Paced manifest sha256 | `cb0b75dce649353b05ba66d99c6496a5fe0dc63a9853abd9dac92864ce980094` |
| Paced image sha256 (1,552 bytes) | `33108bf5d4f32ec16fe8f90b62152f21c981fa1285f117196b84960a51afc64d` |
| Paced controls sha256, Release / Debug | `bf9e3c552d47233843da69e091e60c8211fee57c36e93047006b9ab9f09351cd` / `5c42681f94322a8942aa8ef8d9950c243ea13f3172c716a947c0418ddd8284f9` |
| Native positive run id / record sha256 | `b10fe30ffe2745b091eccb35b7d0171a` / `931d44ebf324b83a1005c96e574248010e72022b98336a87e199f2d9bba663a9` |
| Native controls run id / record sha256 | `15421c12d0f14b37bf9d8b1df928a71b` / `e8edf47341c15068e0e76de9e3e5169cee717daddb613a1264ff8ea378ab9ddc` |
| Qualification record `build-phase14/qualification.json` sha256 | `3dfc8f498b42d75cfdff06350705ddc8a444628ff31cbb209a6b4d044ee1c1cc` |
| Qualification `own_window` status | `unavailable` (no own-window run was authorised); the record holds four claims and nine unqualified items and no own-window claim |
| Native archive relationship | `identical-except-BSD-symbol-index-timestamp` (as in the earlier lanes) |

`PASS: paced qualification release=d773cc2ca19c453eabdaad14354d1c88 sanitizer=2488af3a65be49669de245504b050579 native=b10fe30ffe2745b091eccb35b7d0171a own-window=unavailable`; `PASS: paced native positive mode=background ticks=19 draws=40 responder=3 resets=1 own-window=unavailable`; `PASS: paced native controls 3/3`.

### Hash-pinned file guards (all printed nothing)

`git diff --exit-code f7c0729` over the native host, recipe, header and v0.3 qualifier set; `4a182c2` over the Phase 12 set (tests/test_system_state.c is covered by its comment-only gate: four section comments changed, nothing else); the commit `8e26b7f2b76a6dc46586be201b3caeffebd17afe` baseline over the Phase 13 suite, fixture and metadata test; `48dc07f` over the timer literals, probe and consumer.

### Benchmark after the 14-02 Core change

Release, `build-p14`, 10 samples, same compiler and configuration as the before run, at load 7.95 8.69 9.43: chunk 1,000,000 median 0.010313 s before and 0.009569 s after (-7.2%); chunk 1,000 median 0.009818 s before and 0.009337 s after (-4.9%). No regression above 10% appeared, so no interleaved A/B was needed; both changes are inside the observed run-to-run noise, no improvement is claimed. The before file `build-p14/measurement-p14-before.json` was recorded on the Core before the 14-02 decode change.

### Core size both ways

- **Inserted lines over `src/` and the header against f7c0729:** **323** (0 in the header, 323 in `src/dreamblast.c`, 9 deleted) of the 1,200-line bound. This is the recorded default reading; this plan changed neither the Core nor the header.
- **Total lines:** `src/dreamblast.c` 1,173 plus `include/dreamblast/dreamblast.h` 144 = **1,317**.
- **Owner request for milestone closeout:** please confirm that the inserted-lines reading (323 against 1,200) is the intended meaning of the Core bound, rather than total lines.

### Measured costs

Host load average is the 1, 5 and 15 minute figure printed by `uptime` at the start of the step.

| Run | Config / tier | Suites | Total s | Stages (seconds) | Load at start |
|---|---|---|---|---|---|
| Task 1 first | Release full | 37 | 24.43 | configure 0.31, build 0.41, inventory 0.01, tests 23.25, evidence 0.18 | not captured |
| Task 1 first | sanitizer full | 37 | 38.76 | 0.38, 1.66, 0.01, 36.21, 0.21 | not captured |
| Task 1 re-run on the corrected commit | Release / sanitizer | 37 | 27.91 / 41.20 | not retained | not captured |
| Task 2 | Release full | 41 | 25.19 | not retained | not captured |
| Task 4 | Release full | 42 | 26.22 | 0.31, 0.41, 0.01, 25.04, 0.21 | 12.45 9.73 9.90 |
| Task 4 | sanitizer full | 42 | 41.11 | 0.42, 2.00, 0.02, 38.19, 0.19 | 10.99 9.60 9.85 |
| **Final, frozen** | **Release full** | 42 | **24.57** | configure 0.31, build 0.37, inventory 0.01, tests 23.50, evidence 0.17 | 8.84 9.46 9.78 |
| **Final, frozen** | **sanitizer full** | 42 | **35.30** | 0.26, 0.36, 0.01, 34.25, 0.20 | 7.03 8.99 9.60 |
| **Final, frozen** | **portable (fresh clone, built from scratch)** | 32 | **27.1** | 0.70, 3.64, 0.01, 22.66, 0.00 | 5.61 8.42 9.37 |

Five slowest suites, final Release: host_driver_contract 3.84 s, installed_consumer 3.49, compiled_toolchain_contract 2.41, paced_host_driver_contract 2.00, interactive_host_driver_contract 1.82. Sanitizer: installed_consumer 5.14, host_driver_contract 3.83, dormant_equivalence 3.65, compiled_toolchain_contract 2.42, paced_host_driver_contract 2.00. Portable: installed_consumer 4.00, host_driver_contract 3.82, compiled_toolchain_contract 2.43, paced_host_driver_contract 2.01, interactive_host_driver_contract 1.88. New suites in the final Release run are in the tens of milliseconds to about one second (`paced_mutation_lane` 1.0 s in Task 4's run, `evidence_contract` 0.11 s).

Native stages (load 7.60 8.63 9.41): positive run build 2.0 s, native 0.9 s, total 2.9 s; controls build 1.8 s, native 1.3 s, total 3.2 s. Qualifier: under one second (the sequence timer has whole-second resolution and read 0 s). Benchmark run: 2 s wall including process spawns.

Plan wall times and token actuals (chars/4 over the realized diff): 14-01 14 min and 9,500 tokens, 14-02 25 min and 19,430, 14-03 21 min and 34,328, 14-04 about 21 min and 19,900 (79,651 characters of added and removed lines outside the planning directory; this file is not counted).

**Delivery wait.** From the plan start stamp (13:41:44Z) to the end of evidence collection (13:59:22Z) is 1,058 s of wall clock. The summed recorded check seconds are 311.79 s (the ten runs in the table above that have a total, excluding the first unrecorded failed attempt, the native steps and the benchmark). The remainder, about 746 s (12.4 min), is delivery wait: reading, writing code, polling and waiting on background runs. It includes authoring time and is not a pure queue measurement.

## Old native lanes

Owner decision: **Background only** (answered 2026-11-25). `build-phase14/old-lanes.json` (schema 1):

```json
{
  "schema": 1,
  "decision": "background-only",
  "status": "not authorised",
  "owner_answer": "Background only",
  "answered_on": "2026-11-25",
  "own_window": "unavailable (not-authorised); never counted as passed",
  "results": [],
  "note": "The old 484-byte and 216-byte native lanes and tools/qualify_compiled.py were not re-run on the current Core; their retained records stay stale against it."
}
```

The old 484-byte lane, the old 216-byte lane and `tools/qualify_compiled.py` were not re-run. Their retained records remain stale against the current Core (the Core inputs already changed in Phases 12 and 13). Own-window operating-system key delivery for the paced window is `unavailable`, not passed.

## Remaining limits

- Own-window key delivery and the old native lanes on the current Core were not exercised (see above); the own-window mode and its authorised driver path have never run.
- The oracle is author-derived from one manual with a second reading, the time model is synthetic, only macOS arm64 was exercised, native evidence is software drawing and input observation, and the hosted workflow has never run.
- `validate_tier_evidence` in `tools/verification.py` still lists two guest-evidence keys; a full check without `paced_guest` is refused by `tools/qualify_paced.py`, not by that function (carried from the previous plan).
- QUAL-04 is not complete: the independent code review, phase verification, milestone audit, completion with the local archive and cleanup and the local v0.4 tag follow in the lifecycle and consume the digests above.

## Owner items for milestone closeout

1. Confirm the Core-bound reading: 323 inserted lines over `src/` and the header against f7c0729 (of 1,200), with 1,317 total lines.
2. Own-window evidence is `unavailable` (not authorised) and the old 216-byte and 484-byte native lanes were not re-run on the current Core; decide whether either needs a separately authorised bounded foreground run before the tag.
3. License, repository visibility and publication remain open owner decisions; no release is made.

## Known Stubs

None. No placeholder data, skipped tests or unrun `<verify>` commands in the files of this plan; the unexecuted own-window path and the old lanes are listed above as not authorised.

## Threat Flags

None. The new files read repository sources and copy a retained build into a temporary directory that is removed afterwards; no network endpoint, authentication path or schema at a trust boundary was added. The planned mitigations hold: truncation and empty output are refused (T-14-15), the ledger schema forbids duplicates and local suites outside the full tier (T-14-16), the public scan is retained as a suite (T-14-17), the freeze held during every final gate (T-14-18) and nothing ran in the foreground (T-14-19).

## Self-Check: PASSED

The three created files exist, the five commits (`1b2bf4f`, `2d98752`, `b3f7a61`, `807e23c`, `c1c6ef5`) are ancestors of HEAD, `check evaluation-scope --plan 14-04 --commits-only` resolved with those commits on this branch, the measured commit count over `f04f85f..HEAD` is 5, and the frozen-source gates (Release, sanitizer, fresh-clone portable, native positive and controls, qualifier, benchmark, old-lane record and every pinned-file guard) passed from the recorded end state.

## Evidence refreshed after review fixes

The independent review of this phase (`14-REVIEW.md`) found seven test-strength warnings and the fixes are recorded in `14-REVIEW-FIX.md`. Those fixes edited tests, tools, scripts under `tools/`, the README and `docs/` (never the Core, the header or a hash-pinned file), so every canonical check and native record in the tables above went stale and was re-run on the new frozen head **`499f4f466f8ab834cb3530c44df4bd3bdde57a19`** with the same sequence (Release, sanitizer, Release again last, fresh-clone portable, native background positive and controls, qualifier, benchmark after-run, pinned-file guards). All passed. **The digests, run ids and costs in the "Digests for the archive" and "Measured costs" tables of this file are superseded by the table in `14-REVIEW-FIX.md`; use that one for the archive.**

What changed and what did not:

| Item | After the review fixes |
|---|---|
| Frozen head | `499f4f466f8ab834cb3530c44df4bd3bdde57a19` (was `c1c6ef55200342ea5830b2a608d534c9f053918d`) |
| Release / sanitizer / portable `check.json` run ids | `b31904f89ade46e2b516e4da030b2f42` / `3be8aff169c844989afd13c095d7b708` / `e6fb731dea2f49f299aba30c3f32c1b9` |
| Release / sanitizer / portable `check.json` sha256 | `b8cf7614...dd0b` / `4e184ab8...23ab` / `f36b6392...2a24` (full values in `14-REVIEW-FIX.md`) |
| Ledger sha256, entries | `c2c5030e9f21b0328afe0a2220ae6f22a437191d03dd60da0a18636b73c96e9d`, 42 entries (31 portable); 37 lines of the old ledger plus the five `paced_state` count lines |
| Source manifest digest (99 entries) | `4c7edefc792d9135b673a9607c833032db39b7916f23baa7d3df586fd691fb7e` |
| Qualification record sha256 | `6edabe9dd370041d5cf51391446ade8eddb81500ece9ea1dd07a344a1bc62eff` |
| Native positive / controls run ids | `60f737e2b1c241e39d107b9dd52571a1` / `913321fa3c7845468e4c8f07319e452b` |
| Unchanged | Release and sanitizer build identities, both Core archive digests, the paced manifest, image (1,552 bytes) and per-configuration controls digests, Core size (323 inserted lines, 1,317 total), the inventory (42 suites: 32 portable, 10 local) |

The counts of this file that changed with the fixes: the mutation lane kills 25 of 25 mutants (was 10 of 10), `paced_state` prints counted check lines that the ledger pins, the paced host driver contract counts 41 driver and 34 qualifier controls (was 36 and 8), `tier_contract` counts 12 controls (was 10) and `evidence_contract` 16 ledger controls (was 8). The frozen runs took 25.57 s (Release), 36.15 s (sanitizer) and 25.05 s (portable); own-window evidence and the old lanes remain unavailable and were not run.
