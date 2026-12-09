---
phase: 16-first-outside-program
verified: 2026-12-03T20:15:31Z
status: passed
score: 82/82 must-haves verified
covered_files:
  - .planning/phases/16-first-outside-program/16-01-PLAN.md
  - .planning/phases/16-first-outside-program/16-01-SUMMARY.md
  - .planning/phases/16-first-outside-program/16-02-PLAN.md
  - .planning/phases/16-first-outside-program/16-02-SUMMARY.md
  - .planning/phases/16-first-outside-program/16-03-PLAN.md
  - .planning/phases/16-first-outside-program/16-03-SUMMARY.md
  - .planning/phases/16-first-outside-program/16-04-PLAN.md
  - .planning/phases/16-first-outside-program/16-04-SUMMARY.md
  - .planning/phases/16-first-outside-program/16-05-PLAN.md
  - .planning/phases/16-first-outside-program/16-05-SUMMARY.md
  - .planning/phases/16-first-outside-program/16-06-PLAN.md
  - .planning/phases/16-first-outside-program/16-06-SUMMARY.md
  - .planning/phases/16-first-outside-program/16-07-PLAN.md
  - .planning/phases/16-first-outside-program/16-07-SUMMARY.md
  - .planning/phases/16-first-outside-program/16-08-PLAN.md
  - .planning/phases/16-first-outside-program/16-08-SUMMARY.md
  - .planning/phases/16-first-outside-program/16-09-PLAN.md
  - .planning/phases/16-first-outside-program/16-09-SUMMARY.md
  - .planning/phases/16-first-outside-program/16-10-PLAN.md
  - .planning/phases/16-first-outside-program/16-10-SUMMARY.md
  - .planning/phases/16-first-outside-program/16-11-PLAN.md
  - .planning/phases/16-first-outside-program/16-11-SUMMARY.md
  - CMakeLists.txt
  - README.md
  - docs/verification.md
  - include/dreamblast/dreamblast.h
  - src/db_cpu.c
  - src/db_internal.h
  - src/dreamblast.c
  - tests/consumer/CMakeLists.txt
  - tests/consumer/main.c
  - tests/consumer/outside.c
  - tests/fixtures/sh4/outside_program.json
  - tests/fixtures/sh4/outside_program_literals.json
  - tests/fixtures/sh4/vector_ledger.json
  - tests/host-consumer/CMakeLists.txt
  - tests/host-consumer/scene_contract.c
  - tests/required-controls.json
  - tests/required-suites.json
  - tests/serial_capture.c
  - tests/test_api.c
  - tests/test_compiled_qualification.py
  - tests/test_harness.py
  - tests/test_host_check.py
  - tests/test_interactive_host.py
  - tests/test_measure.py
  - tests/test_outside_consumers.py
  - tests/test_outside_program.py
  - tests/test_paced_host.py
  - tests/test_scene_qualification.py
  - tests/test_serial_metadata.py
  - tests/test_system_probe.c
  - tests/test_vectors.py
  - tests/vector_judge.c
  - tools/check_host.py
  - tools/check_interactive_host.py
  - tools/check_paced_host.py
  - tools/macos/SceneHost.m
  - tools/outside_program.py
  - tools/outside_run.c
  - tools/qualify_compiled.py
  - tools/vectors.py
  - tools/verification.py
covered_digest: "v4:sha256:2a86a13016d2907a7bedda8b3c2a640c4af416927e8e2589bbeb51a322a03874"
behavior_unverified: 0
overrides_applied: 4
overrides:
  - must_have: "The gate verdict is derivable from the records and not from either reader's say-so: GATE VERDICT: PASSED is appended to 16-GATE.md only when all 25 Part B rows read agreed and none reads disagreed."
    reason: "Owner amendment A-12 superseded the original SCBRR2 any-byte row with exactly 26. The original STOPPED verdict and disagreement remain visible; a fresh independent third reader re-derived that one row before seeing prior readers, and the amended verdict follows the 24 agreed second-reader rows plus this independent re-check."
    accepted_by: "project owner (A-12)"
    accepted_at: "2026-12-01T18:27:01-05:00"
  - must_have: "The serial registers accept exactly the rows of the gate record's accept table: SCBRR2 stores and reports any byte."
    reason: "Owner amendment A-12 sets the accepted SCBRR2 value to 26, the only value the program writes. The implementation and refusal controls enforce that exact value."
    accepted_by: "project owner (A-12)"
    accepted_at: "2026-12-01T18:27:01-05:00"
  - must_have: "Two instances running different guests in interleaved slices keep separate bytes, offsets, bit rates and final states."
    reason: "A-12 admits only SCBRR2 value 26, so different rates are impossible under the accepted profile. The two-instance guest test uses different messages, observes independent per-instance state, and resets one instance while asserting the other's rate and machine state remain unchanged."
    accepted_by: "project owner (A-12)"
    accepted_at: "2026-12-01T18:27:01-05:00"
  - must_have: "Dropping the cache register's alias rule, widening its value, dropping the transmit-enable gate, dropping the FIFO-reset gate, ignoring a pending branch at the sentinel, comparing the wrong sentinel, booting with the wrong PR, silently dropping a byte on overflow, not removing drained bytes and extending the alias by one address are each killed by the named group of this suite, shown by a mutation lane with its own self-controls."
    reason: "An upper-end extension still maps to a non-RAM address and produces the same fault, so it cannot distinguish the implementation. The lane instead tests the observable boundary by moving the end down, and the alias group kills that mutant. This preserves the boundary-detection intent without claiming the equivalent mutant was killed."
    accepted_by: "project owner (standing authorization in .planning/AUTONOMY.md)"
    accepted_at: "2026-12-03T20:13:18Z"
re_verification:
  previous_status: gaps_found
  previous_score: 81/82
  gaps_closed:
    - "The alias-extended-by-one mutation criterion is accepted as an equivalent-mutant substitution; the end-moved-down mutant and alias boundary assertions verify the observable boundary intent."
  gaps_remaining: []
  regressions: []
---

# Phase 16: First Outside Program Verification Report

**Phase Goal:** As a homebrew developer, I want to run an unmodified public-domain serial example through the installed SDK, so that I can receive output from software this project did not write.
**Verified:** 2026-12-03T20:15:31Z
**Status:** passed
**Re-verification:** Yes — after the owner accepted the equivalent-mutant substitution

## Goal Achievement

The user flow is implemented and exercised through the public SDK. The underlying phase goal and all four PROG requirements pass. The previous plan-level mutation-test gap is closed by the accepted override: the planned one-address extension is equivalent, while the observable upper-bound behavior is exercised by the end-moved-down mutant and alias boundary assertions.

### User Flow Coverage

| Step | Expected | Evidence in codebase | Status |
|---|---|---|---|
| Obtain and admit the outside example | Source is hash-pinned, assembled without editing its source, built with pinned local tools, and rejected on tampering. | `tools/outside_program.py` validates the full source/tool hashes, builds only `.text`, checks the output record and ignored destination, and does not execute fetched or assembled input. `tests/test_outside_program.py` covers synthetic tampering and failure controls; `tests/fixtures/sh4/outside_program.json` carries the source/tool pins. | ✓ VERIFIED |
| Load it under its named profile | The public profile initializes the declared entry, stack, PR and bounded image, with no scene devices. | `include/dreamblast/dreamblast.h` declares `dreamcast-direct-load-program` and bounds. `src/dreamblast.c` selects a per-instance program flag and initializes the program boot state; `tests/serial_capture.c` exercises boot and refusals. | ✓ VERIFIED |
| Run the example and drain output through the SDK | `db_drain_serial` yields exactly `Hello, world!\r\n`; split budgets, reset and separate instances preserve expected output. | `src/dreamblast.c` implements per-instance transmit capture and draining; `src/db_cpu.c` decodes the added instructions and recognizes the declared return. `tools/outside_program.py` compares output and final state with committed literals. `tests/serial_capture.c` and `tests/consumer/outside.c` exercise the API. | ✓ VERIFIED |
| Observe the documented loader return | A fetch at the exact sentinel with no pending branch returns `DB_STOP_PROGRAM_RETURN` without retiring the sentinel. | `src/db_cpu.c` tests that condition before fetch; the public header and README describe the stop. `tests/serial_capture.c` covers exact, neighboring and pending-branch cases. | ✓ VERIFIED |
| Use an installed and relocated SDK | Consumers built from the installed package and after relocation receive the same 15 bytes; named controls reject bad output and image inputs. | `tests/test_outside_consumers.py` installs the package, hides the original prefix during relocation, builds consumers from the public package, and checks the greeting and controls. CMake registers the consumer journey in the full tier. | ✓ VERIFIED |

### Observable Truths

| # | Roadmap truth | Status | Evidence |
|---|---|---|---|
| 1 | Fetch by pinned hash, assemble unmodified with pinned tools, and load under the named profile; altered/missing source refuses; downloaded and built files are untracked. | ✓ VERIFIED | `tools/outside_program.py`, source/toolchain records, synthetic contract controls, and admission scan. |
| 2 | Installed and relocated consumers receive exactly the 15 greeting bytes through the public API across split budgets, reset and two instances. | ✓ VERIFIED | `tests/consumer/outside.c`, `tests/test_outside_consumers.py`, `tools/outside_program.py`; fresh installed and relocated journeys are included in the 50/50 Release and sanitizer evidence supplied for this handoff. |
| 3 | Program return produces a documented stop. | ✓ VERIFIED | Exact sentinel check in `src/db_cpu.c`; API and README contract; run and consumer assertions. |
| 4 | Only the documented register/alias behavior is admitted; refusals are atomic, old profiles keep their behavior, and wrong-output/wrong-boot controls fail. | ✓ VERIFIED | `resolve_memory`, `alias_view`, `read_refused`, `serial_store`, refusal and mutation groups in `tests/serial_capture.c` / `tests/test_serial_metadata.py`; public docs distinguish transmit capture and project declarations. |
| 5 | Added forms are judged or explicitly excluded, and Core line count is compared to 2,517. | ✓ VERIFIED | `tests/fixtures/sh4/vector_ledger.json`, `tools/vectors.py`, `tests/vector_judge.c`, and `16-LINE-RECORD.md`: 63 forms/files, 21,041 admitted, 10,459 excluded, zero unjudged; Core is 1,770 lines. |

**Score:** 82/82 truths verified (0 present but behavior-unverified; 4 accepted overrides; 0 failed plan truths).

### Re-verification

The prior `gaps_found` report identified one plan-level mutation criterion. The owner accepted the equivalent-mutant substitution under standing autonomy authorization. The override's `must_have` text matches the full Plan 16-10 truth, and the test lane's replacement exercises the same upper alias boundary without asserting that the equivalent mutant was killed. The fresh portable evidence already recorded for this phase includes the registered serial mutation lane. No implementation files changed and no tests were rerun during this re-verification.

### Plan Must-Have Audit

All 11 PLAN and SUMMARY pairs were read. The 77 plan `must_haves.truths` and 48 prohibitions were checked against source, tests, phase evidence, tracked-file state and commit history; 4 accepted overrides cover documented plan deviations. The public-text checks, CMake suite tiers, ignored build destination, machine-local mutation scratch, existing profile decode boundaries and tracked-file list support the prohibitions. No plan truth remains failed.

| Plan | Truths verified / total | Artifact query | Manual link check | Evidence checked |
|---|---:|---:|---|---|
| 16-01 | 7/7 | 4/4 passed | Wired | Hash-pinned fetch/build/admit path, redirect and tamper controls, atomic file replacement, tracked-copy checks, isolated process helper. |
| 16-02 | 8/8 | 4/4 passed | Wired | Baseline and unchanged-Core red result; source survey, hardware citations, accept table and first-reader values are present. |
| 16-03 | 7/7 (1 override) | 3/3 passed | Wired | Commit sequence preserves the disagreement and STOPPED result, then records A-12, a fresh third-reader derivation and the amended verdict before literals/Core changes. |
| 16-04 | 4/4 | 2/2 passed | Wired | Checker/API-revision split and historical green sequence are reflected in pins, validators and commits. |
| 16-05 | 6/6 | 3/3 passed | Wired | Revision-6 public contract; commit `885bcfc` has the intermediate stub, later replaced by the implementation. Consumers and validators use revision 6. |
| 16-06 | 8/8 | 4/4 passed | Wired | Program profile boot, return sentinel, old-profile behavior and atomic load refusal are implemented and exercised. |
| 16-07 | 9/9 | 4/4 passed | Wired | All 15 forms enrolled in the lane; vector ledger and decode sets match; manual-value guest groups, slot rules and fault controls are present. |
| 16-08 | 8/8 (1 override) | 4/4 passed | Wired | Alias, CCR and serial acceptance/refusals, full buffer and drain behavior are implemented; SCBRR2 is exactly 26 per A-12. |
| 16-09 | 7/7 | 3/3 passed | Wired | Pinned image is rechecked before each run; output, retired count, rate, final state, split/reset/interleave and wrong-output controls are connected to the runner. |
| 16-10 | 6/6 (2 overrides) | 3/3 passed | Wired | Mutation groups exercise observable boundaries, resets and per-instance state. The accepted override covers the equivalent extension mutant; the end-moved-down mutant is required to fail in the alias group. |
| 16-11 | 7/7 | 4/4 passed | Wired | Installed/relocated consumer, public docs, suite inventory, pin ledger, closing check order and line record. |

The artifact query reported all 38/38 declared artifacts present and substantive. The generic key-link matcher did not recognize several planning-record and compile-target relationships; each of the 31 declared links was then traced manually. Runtime links were checked through CMake registration, imports/calls and data-flow from the pinned source/image to the public SDK consumer. No runtime link is missing.

### Required Artifacts

| Artifact group | Expected | Status | Details |
|---|---|---|---|
| Plans 16-01 through 16-11 | Implementation/evidence artifacts named by each plan | ✓ VERIFIED | `query verify.artifacts` passed 38/38 across the 11 plans; the artifacts are substantive. |
| Program profile and serial API | Named profile, bounded image, stop codes and drain contract | ✓ VERIFIED | Public header defines revision 6 and the contract; `src/dreamblast.c` owns profile and per-instance state. |
| Program execution and admission | Pinned fetch/build/admission, runner and literal comparison | ✓ VERIFIED | `tools/outside_program.py`, `tools/outside_run.c`, fixtures and CMake full-tier registration connect source to run. |
| Installed consumer | Consumer built only from installed public package and its relocated copy | ✓ VERIFIED | `tests/test_outside_consumers.py` hides the original prefix; `tests/consumer/outside.c` uses public API. |
| Alias boundary mutation | Detect an observable change at the upper alias boundary | ✓ VERIFIED (override) | Extending the accepted range by one remains a fault after translation and is equivalent. The lane substitutes a changed upper bound of `0xACFFFFFD`; `group_alias` asserts that execution at `0xACFFFFFE` reaches RAM and reports the zero word as unsupported. That assertion fails if the boundary mutation is present, and the mutation declaration requires the `alias` group to kill it. |

### Key Link Verification

| From | To | Via | Status | Details |
|---|---|---|---|---|
| `tools/outside_program.py` | `tests/fixtures/sh4/outside_program.json` | Source/tool pin loading | ✓ WIRED | `read_pinned`, source hash, tool-version/hash and build-record checks gate fetch/build/admit. |
| `tests/fixtures/sh4/outside_program_literals.json` | `tools/outside_program.py` | Runtime oracle | ✓ WIRED | Literal validation and run comparison consume committed expectations; the guest is not used to generate them. |
| `CMakeLists.txt` | `tests/test_outside_program.py`, `tools/outside_program.py`, `tests/test_outside_consumers.py` | CTest commands | ✓ WIRED | Contract suite is portable; admission, run and installed/relocated journeys are full-tier suites and fail when inputs are missing. |
| `include/dreamblast/dreamblast.h` | `src/dreamblast.c`, `src/db_cpu.c` | Public API and profile decode | ✓ WIRED | Public constants/function, profile initialization, memory policy and CPU exit path are used by compiled core. |
| `src/dreamblast.c` | `src/db_internal.h` | Per-instance machine state | ✓ WIRED | Program flag, serial bytes, offsets and control registers are stored on the instance; reset/load clear or preserve them as contracted. |
| `tests/consumer/CMakeLists.txt` | `tests/consumer/outside.c` | Installed package link | ✓ WIRED | Installed consumer links `Dreamblast::dreamblast`; relocation runs with original install prefix hidden. |
| `tools/vectors.py` | `tests/vector_judge.c`, `tests/fixtures/sh4/vector_ledger.json` | Census and vector adjudication | ✓ WIRED | Registered integer-vector lane enforces pinned counts and form coverage; the reported lane has zero unjudged forms. |
| `tests/test_serial_metadata.py` | `tests/serial_capture.c` and Core source | Mutation groups | ✓ WIRED (override) | Named observable mutants and self-controls are required by the lane; the accepted equivalent-mutant substitution tests the observable upper boundary in the `alias` group. |

### Data-Flow Trace (Level 4)

| Artifact | Data | Source | Produces real data | Status |
|---|---|---|---|---|
| `tools/outside_program.py` | Assembled image | Hash-verified source bytes plus pinned local assembler/linker/objcopy | Yes | ✓ FLOWING |
| `tools/outside_run.c` | Guest instructions and runtime state | Bounded, hash-verified image passed to the program profile | Yes | ✓ FLOWING |
| `db_drain_serial` | Captured bytes and offsets | Program-profile serial stores in the machine instance | Yes | ✓ FLOWING |
| `tests/consumer/outside.c` | User-visible journey result | Installed library, image bytes, public calls and runtime snapshots | Yes | ✓ FLOWING |
| `tools/vectors.py` | Vector verdict | Fetched files checked by pinned hashes and compared by `tests/vector_judge.c` | Yes | ✓ FLOWING |

### Behavioral Spot-Checks

These are the fresh checks supplied with the handoff and phase evidence; I did not rerun tests.

| Behavior | Command / evidence | Result | Status |
|---|---|---|---|
| Portable phase behavior | `DREAMBLAST_BUILD_DIR=build-p16-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` | 36/36 suites passed | ✓ PASS |
| Release, including installed/relocated journey | `DREAMBLAST_BUILD_DIR=build-p16 sh scripts/check.sh` | 50/50 suites passed | ✓ PASS |
| Sanitizer memory/profile paths | `DREAMBLAST_BUILD_DIR=build-p16-san sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON` | 50/50 suites passed, no sanitizer report | ✓ PASS |
| Integer forms and exclusions | `DREAMBLAST_BUILD_DIR=build-p16 sh scripts/check-vectors.sh` | 63 forms; 21,041 admitted; 10,459 excluded; 0 unjudged; 3/3 rejection controls | ✓ PASS |
| Runner image-path race | `tests/test_outside_program.py` synthetic POSIX child | Child replaced the original path before reading the inherited descriptor and got the captured digest | ✓ PASS (reported fresh) |
| Installed consumer decoy path | `tests/test_outside_consumers.py` | Consumer got bytes captured before launch rather than the private decoy | ✓ PASS (reported fresh) |
| Serial mutation lane | Included in the fresh 36/36 portable run; `tests/test_serial_metadata.py` requires each mutant to fail in its named group | The end-moved-down mutation is assigned to `alias`, and `group_alias` checks the valid final word at `0xACFFFFFE` | ✓ PASS (reported fresh) |

### Probe Execution

No `probe-*.sh` path is declared in the phase plans or summaries. The C probe suites are registered with CTest and were included in the fresh full-suite runs above.

### Requirements Coverage

| Requirement | Source plan(s) | Description | Status | Evidence |
|---|---|---|---|---|
| PROG-01 | 16-01, 16-02, 16-03, 16-06, 16-07, 16-09, 16-11 | Fetch pinned public serial source, assemble it unmodified with pinned tools and load using a named profile. | ✓ SATISFIED | Source/tool pins, admission code and controls, documented profile; `outside_program_admission` fresh run in the full tier. |
| PROG-02 | 16-02 through 16-11 | Installed/relocated SDK consumers receive exactly `Hello, world!\r\n` across splits, reset and instances. | ✓ SATISFIED | Serial buffer/drain API, literal-driven runner and installed/relocated C consumer test. |
| PROG-03 | 16-05, 16-06, 16-09, 16-11 | Observe a documented stop when the program returns to its loader. | ✓ SATISFIED | Public stop declaration, sentinel check and run/consumer assertions. |
| PROG-04 | 16-01, 16-02, 16-03, 16-06 through 16-11 | Limit profile behavior to cited registers and alias; refusals are atomic, old profiles unchanged, controls fail. | ✓ SATISFIED | Exact routing, refusal tests, old-profile controls and mutation lane. |

All requirement IDs mapped to Phase 16 are accounted for; no additional Phase 16 requirement is orphaned in `REQUIREMENTS.md`.

### Decision Coverage

`check.decision-coverage-verify` found no trackable decisions in its decision index. The concrete A-12 owner amendment is recorded directly in `16-CONTEXT.md` and was applied above; the alias-mutant substitution has no corresponding owner override.

### Security and Review

`16-SECURITY.md` reports all 45 distinct threats resolved and zero blocking open threats. T-16-30 is verified for the POSIX runner handoff: the runner reads bounded no-follow bytes, verifies the digest, and passes those bytes through an inherited descriptor. Native Windows runner execution is explicitly unqualified because the shared process helper is POSIX-oriented; this report makes no Windows qualification claim. The independent code review is clean, with no open findings; the review disposition records prior warnings as fixed.

### Anti-Patterns Found

| File | Line | Pattern | Severity | Impact |
|---|---:|---|---|---|
| `tools/check_host.py` | 234 | `return []` on non-Darwin platform | Info | Intentional platform guard for a macOS process inventory helper; not an empty implementation. No unreferenced TBD/FIXME/XXX markers or placeholder implementations were found in the reviewed 41-file scope. |

### Human Verification Required

None for the current SDK output goal. The UAT-only workflow reported no UAT artifacts and no blockers. Native Windows runner execution remains unqualified and is not included in this phase's platform claim.

### Advisory (New Scope, Unevidenced)

No new-scope findings were added during this re-verification.

### Gaps Summary

The installed SDK user flow works and all five roadmap success criteria and four PROG requirements are met. The prior plan-level test gap is closed with the accepted override for the equivalent alias-extension mutant. The end-moved-down mutant is tied to the alias group, and that group verifies the final valid word at `0xACFFFFFE`; the existing fresh portable run includes the serial mutation lane. No gaps, regressions or new-scope findings remain. Native Windows runner execution remains explicitly unqualified and is outside the verified platform claim.

---

_Verified: 2026-12-03T20:15:31Z_  
_Verifier: the agent (gsd-verifier)_

## Phase 18 regression check (2026-12-04)

Re-checked at HEAD from retained evidence only (no native lane, guest rebuild or full check rerun). Evidence: `build-p18-final-release` and `build-p18-final-san` (both `check.json` passed, tier full, 50/50 tests, 0 failures), `python3 -I tools/vectors.py verify` (`PASS: vectors verify files=167`) and `python3 -I tests/test_evidence_contract.py --group public` (pass).

**Criteria that still hold at HEAD**
- Truth 1 (pinned fetch, unmodified assembly, named profile, tamper refusal): holds. `outside_program_contract` and `outside_program_admission` pass in both configurations.
- Truth 2 (15 greeting bytes through installed and relocated consumers, split budgets, reset, two instances): holds. `outside_program_run` and `outside_program_consumers` pass in both configurations; Phase 18 records the 15-byte greeting for both consumers and the named wrong-byte, missing-output, extra-byte, image-size and image-path controls failing for their reasons.
- Truth 3 (documented program-return stop): holds. `serial_capture` and `serial_mutation_lane` pass, and `src/` is unchanged since the Phase 18 freeze commit.
- Truth 4 (register/alias admission, atomic refusals, old profiles): holds. `serial_capture` and `serial_mutation_lane` pass in both configurations.
- Truth 5 (added forms judged or excluded; line count versus 2,517): holds, with the numbers superseded below.
- The four accepted overrides still apply unchanged. The Core still enforces SCBRR2 value 26.

**Superseded by Phase 17 or 18 (not regressions)**
- Vector counts: 63 forms/files, 21,041 admitted and 10,459 excluded are now 151 judged files with 57,897 admitted and 17,603 excluded (8 rules, zero unjudged), plus a 16-file input-only census.
- Core line count: 1,770 lines is now 2,294 of 2,517.
- Required controls and tests: the control ledger is now 344 entries (digest eb0e2ab4... after the paced driver pin moved 41 to 48) and the full tier runs 50 tests.
- Public wording: README and `docs/verification.md` were revised by Phases 17 and 18 (guest counts, the Linux result, LaunchServices delivery unqualified). The outside-program limits wording still agrees across files per the public evidence contract.
- Native lanes: not run in this phase; unchanged.

No criterion of this phase fails at HEAD. The report's status stays `passed`.
