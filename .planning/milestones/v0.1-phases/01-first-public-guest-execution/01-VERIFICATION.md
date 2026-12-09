---
phase: 01-first-public-guest-execution
verified: 2026-11-10T01:02:38Z
status: passed
score: 6/6
covered_files:
  - .github/workflows/check.yml
  - .planning/milestones/v0.1-phases/01-first-public-guest-execution/01-01-PLAN.md
  - .planning/milestones/v0.1-phases/01-first-public-guest-execution/01-01-SUMMARY.md
  - CMakeLists.txt
  - README.md
  - cmake/DreamblastConfig.cmake.in
  - docs/libfuturo-fit.md
  - docs/measurement.json
  - docs/verification.md
  - include/dreamblast/dreamblast.h
  - scripts/check.sh
  - src/dreamblast.c
  - tests/consumer/CMakeLists.txt
  - tests/consumer/main.c
  - tests/fixtures/sh4/cpu.json
  - tests/fixtures/sh4/mailbox.json
  - tests/fixtures/sh4/mailbox.words
  - tests/required-suites.json
  - tests/test_api.c
  - tests/test_cpu.c
  - tests/test_cpu_metadata.py
  - tests/test_guest.py
  - tests/test_harness.py
  - tests/test_measure.py
  - tests/test_package.py
  - tools/check.py
  - tools/diagnostic_harness.py
  - tools/dreamblast-benchmark.c
  - tools/dreamblast-headless.c
  - tools/encode_fixture.py
  - tools/measure.py
  - tools/verification.py
covered_digest: "v4:sha256:76ac0d274e09cfa6ad76aaad76e8c12f26d97ebf46a0be3adc67092bfbcd146d"
behavior_unverified: 0
overrides_applied: 0
decision_coverage:
  honored: 0
  total: 0
  not_honored: []
---

# Phase 1: First public guest execution — Verification Report

**Phase Goal:** As a developer, I want to run an authored SH-4 guest, so that I can inspect bounded semantic execution.
**Verified:** 2026-11-10T01:02:38Z
**Status:** passed
**Re-verification:** No

## User Flow Coverage

| Step | Expected | Evidence in codebase | Status |
|---|---|---|---|
| Build and run the canonical check | Strict C17 library and runner build; the authored guest test executes through the public API | Fresh `sh scripts/check.sh` passed; `CMakeLists.txt` registers `guest_semantics` and `api_contract` | ✓ |
| Inspect the guest result | Report identifies the profile, fixture and expected source, and shows mailbox 42 after six retired instructions | `tools/dreamblast-headless.c`; `tests/test_guest.py` asserts mailbox 42, R3 42, PC `0x8c01000c`, six instructions and budget stop | ✓ |
| Confirm bounded semantic execution | The guest itself writes the expected mailbox value within budget | The passing guest test invokes the real runner on regenerated guest bytes and checks the observed RAM value | ✓ |

## Observable Truths

| # | Truth | Status | Evidence |
|---|---|---|---|
| 1 | A developer builds the portable C library and headless runner with documented strict settings and a canonical check. | ✓ VERIFIED | `CMakeLists.txt` requires C17 without extensions and strict warnings; fresh `sh scripts/check.sh` built both targets and ran both required tests. |
| 2 | A named initialized diagnostic profile exposes register/RAM, entry/stack, mapping, work units and unsupported capabilities separately from console reset. | ✓ VERIFIED | `include/dreamblast/dreamblast.h`, `src/dreamblast.c`, `tests/test_api.c` and README profile contract; tests assert the initial registers, zeroed RAM, profile metadata and bounded work unit. |
| 3 | From fresh state, the original guest writes independently expected mailbox 42 within six retired instructions, and the result identifies profile, fixture and expectation source. | ✓ VERIFIED | `tests/test_guest.py` regenerates the fixture and asserts mailbox 42, R3 42, PC `0x8c01000c`, six retired instructions and budget stop; runner JSON emits the identifying fields. |
| 4 | Wrong expectations, changed guest output and missing pre-store output are rejected semantically. | ✓ VERIFIED | Passing `guest_semantics` asserts return code 2 and observed values 42, 43 and 0 respectively; the four-instruction control asserts four retirements and budget completion. |
| 5 | Invalid loads preserve state and unsupported execution reports an inspectable stop. | ✓ VERIFIED | Passing `api_contract` checks refused loads, unchanged snapshots/RAM, unsupported opcode, fetch/store faults and retirement postconditions. |
| 6 | The fixture is reproducible from recorded source/recipe/toolchain, with digest, prerequisites, independent expectation and separate rights statuses. | ✓ VERIFIED | `mailbox.json` records source and encoder hashes, Python 3.9+ standard-library runtime, command, binary digest, profile prerequisites, independent arithmetic and code/assets/binary/redistribution rights. `guest_semantics` regenerates bytes and checks the vector and digest. CMake selected CPython 3.14.4 for this run. |

**Score:** 6/6 truths verified.

## Required Artifacts

| Artifact | Status | Evidence |
|---|---|---|
| `include/dreamblast/dreamblast.h` | ✓ VERIFIED | Public experimental instance/profile/load/run/inspect/read API and explicit ownership/refusal comments. |
| `src/dreamblast.c` | ✓ VERIFIED | Bounded 256-byte machine, explicit profile, real guest instruction execution and guest RAM store. |
| `tools/dreamblast-headless.c` | ✓ VERIFIED | Host file loading, public API calls and semantic report/exit classification. |
| `scripts/check.sh` | ✓ VERIFIED | Fail-fast configure/build, required-test inventory, disabled-test guard and `--no-tests=error`. |
| `tests/fixtures/sh4/mailbox.json` | ✓ VERIFIED | Fixture provenance, recipe, digest, profile, expectation and separate rights fields. |
| `tests/test_guest.py` | ✓ VERIFIED | Fixture admission, actual runner path and three required negative controls. |
| `tests/test_api.c`, `tools/encode_fixture.py`, `tests/fixtures/sh4/mailbox.words` | ✓ VERIFIED | API postcondition tests and original six-word fixture/encoder. |

The GSD artifact query passed all six declared artifact checks. Its static key-link query did not recognize C includes/constants or the runner argument passed by CMake; manual source tracing below verified each link.

## Key Link Verification

| From | To | Status | Evidence |
|---|---|---|---|
| `tools/dreamblast-headless.c` | Public API header | ✓ WIRED | Includes the header and calls create/load/run/inspect/read/destroy. |
| `src/dreamblast.c` | Guest mailbox RAM | ✓ WIRED | Profile initializes R0 to `DB_MAILBOX`; decoded `MOV.L` writes the guest register value to validated RAM. |
| `tests/test_guest.py` | Headless runner | ✓ WIRED | CMake passes the built runner as `sys.argv[1]`; the test invokes it and validates status and JSON. |
| `scripts/check.sh` | CTest registrations | ✓ WIRED | Runs CMake, verifies `guest_semantics` and `api_contract` registration/enabled state, then runs CTest with no-empty-suite enforcement. |

## Data Flow Trace (Level 4)

| Artifact | Data | Source and flow | Status |
|---|---|---|---|
| Headless runner | Fixture bytes → RAM → mailbox/report | Authored words are encoded to a fresh binary; runner reads it, `db_load` copies it, `db_run` executes it, and `db_read_memory` supplies the reported mailbox. | ✓ FLOWING |

## Behavioral Spot-Checks

| Behavior | Command | Result | Status |
|---|---|---|---|
| Build and both required suites execute | `sh scripts/check.sh` | Exit 0; `guest_semantics` and `api_contract` passed (2/2). | ✓ PASS |
| Wrong expected value, changed guest and pre-store output reject | `guest_semantics` within the canonical check | Assertions require three actual runner invocations to return exactly 2 with observed mailbox 42/43/0; pre-store run retires 4 and stops on budget. | ✓ PASS |

## Bounded Refresh

After review fixes, `sh scripts/check.sh` passed again (exit 0; both required tests passed). The refreshed guest test round-trips a Unicode/quoted fixture path, checks the manifest digest and exact recipe/rights policy, and rejects altered recipe/runtime/redistribution metadata. The core was unchanged. The passing check confirms the Phase 1 truths above against this refreshed implementation.

## Probe Execution

Not applicable. No probe is declared in the phase plan or summary, and no `scripts/probe-*.sh` exists.

## Requirements Coverage

| Requirement | Status | Evidence |
|---|---|---|
| BUILD-01 | ✓ SATISFIED | Strict C17 build and fresh canonical check. |
| PROFILE-01 | ✓ SATISFIED | Named profile metadata and initialized-state API assertions. |
| GUEST-01 | ✓ SATISFIED | Authored guest writes independent mailbox value 42 through the public API. |
| RIGHTS-01 | ✓ SATISFIED | Reproducible fixture manifest records provenance, digest, prerequisites and rights. |
| VERIFY-01 | ✓ SATISFIED | All three required semantic negative controls execute and reject. |

No additional requirements map to Phase 1.

## Decision Coverage

The decision-coverage gate could not parse the CONTEXT.md decisions block and reported a possible format mismatch, so decision coverage was not evaluated. This gate is warning-only and does not change phase status.

## Anti-Patterns Found

None. The phase implementation files had no unreferenced `TBD`/`FIXME`/`XXX`, placeholder, empty-implementation or console-log-only patterns.

## Human Verification Required

None. Phase 1 is a headless developer flow; its observable behavior and negative controls ran in the canonical check.

## Gaps Summary

No Phase 1 success criterion failed. The verified result is limited to the selected 256-byte direct-load diagnostic and supported instruction subset. It does not establish console reset, full Dreamcast hardware behavior, boot/media support, playable software or hardware accuracy; those limits are documented in README.md.

## Final Phase 4 Regression Refresh

After the inventory-failure fix, the final Release and isolated Debug ASan+UBSan checks each passed all seven required suites. The Phase 1 `guest_semantics` and `api_contract` journeys remain green; `harness_contract` also verifies the original guest negative controls and persisted inventory-failure evidence.

---

_Verified: 2026-11-10T01:02:38Z_  
_Verifier: gsd-verifier_
