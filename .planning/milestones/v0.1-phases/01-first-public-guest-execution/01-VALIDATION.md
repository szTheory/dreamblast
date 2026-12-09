---
phase: 01-first-public-guest-execution
status: validated
nyquist_compliant: true
wave_0_complete: true
created: 2026-11-09
---

# Phase 1 validation strategy

These are execution obligations, not runtime success claims. There is no
implementation or test suite at planning time. Task 1 creates the first test
scaffold before implementation; Task 2 adds the canonical command. Existing
compiler/CMake/CTest/Python availability is recorded in research. No packages
are installed and no protected content is required.

## Commands and test ownership

All commands run from the checkout root. Task 1: `cmake -S . -B build
-DBUILD_TESTING=ON && cmake --build build && ctest --test-dir build
--output-on-failure --no-tests=error -R '^guest_semantics$'`.
Tasks 2/3 and final phase check: `sh scripts/check.sh`.
Tests carry a 20-second CTest timeout; the small full check targets less than
60 seconds locally. Record actual duration rather than treating that target as
evidence. The canonical script verifies required registered/enabled names and
uses `--no-tests=error`; missing tests and toolchain errors cannot pass.

| Requirement | Task | Automated evidence | Fails when |
|-------------|------|--------------------|------------|
| BUILD-01 | 1,2,3 | Strict C17 CMake targets and canonical build/CTest | Compiler configuration fails or required tests are missing/disabled. |
| PROFILE-01 | 1,2 | api_contract initial state and metadata assertions | Name, GPR/RAM/entry/stack/mapping/work unit or unsupported list differs. |
| GUEST-01 | 1,3 | guest_semantics actual runner through public API | Guest mailbox !=42, count !=6, PC !=0x8c01000c, or host fabricated output. |
| RIGHTS-01 | 3 | guest_semantics regeneration/manifest validation | Bytes/digest/prerequisites/provenance or separate rights fields differ/missing. |
| VERIFY-01 | 3 | Three required child-runner semantic rejection cases | A case is skipped, unexpectedly succeeds, or fails for an unrelated reason. |

## Controls and security evidence

| Case | Expected observation | Threat Ref |
|------|----------------------|------------|
| Wrong expectation 43 | Original guest stores42; runner returns2 | T-01-04 |
| Changed second immediate23 | Guest stores43; expected42 returns2 | T-01-04 |
| Missing store, budget4 | Mailbox0, retired4; expected42 returns2 | T-01-04 |
| Empty/odd/oversized/bad-entry/out-of-window/wrapped image | Refusal and unchanged machine | T-01-01 |
| Misaligned/out-of-range fetch/store | Specific fault, no partial instruction or retirement | T-01-01 |
| Unknown instruction | Unsupported stop with faulting PC/opcode | T-01-01 |
| Zero/oversized work budget | Zero execution/refused without mutation respectively | T-01-02 |
| Snapshot/read boundaries | Caller copies, no internal pointers or leaked bytes | T-01-03 |
| Missing fixture or broken harness | Cannot satisfy any expected semantic-mismatch control | T-01-04 |

Review host/core ownership and documented native valid-pointer precondition.
Local review/fixes are authorized. Full harness fault classification, hosted CI,
installed consumers, broader CPU behavior and hardware evidence belong to their
assigned later phases. No approval is needed merely to run these local checks.

## Multi-source coverage audit

Every covered row maps to plan 01-01; no assigned source item is missing.

| Source | Item | Tasks | Status |
|--------|------|-------|--------|
| GOAL | Build and public-API guest semantic output within budget | 1,2,3 | COVERED |
| GOAL | Success criteria: strict build/canonical check; explicit profile; semantic guest/report; bad-result rejection; reproducible rights record | 1,2,3 | COVERED |
| REQ | BUILD-01 | 1,2,3 | COVERED |
| REQ | PROFILE-01 | 1,2 | COVERED |
| REQ | GUEST-01 | 1,3 | COVERED |
| REQ | RIGHTS-01 | 3 | COVERED |
| REQ | VERIFY-01 | 3 | COVERED |
| RESEARCH | Strict C17/CMake/CTest, Python standard library, no install | 1,2,3 | COVERED |
| RESEARCH | Six researched words, little endian, independent42, PC/count | 1,3 | COVERED |
| RESEARCH | 256-byte profile, R0 mailbox, GPR/stack/entry initialization | 1,2 | COVERED |
| RESEARCH | Native lifecycle/ownership; host file/expectation boundaries | 1,2,3 | COVERED |
| RESEARCH | Loader/fetch/store alignment/range, budget and unsupported stop | 1,2 | COVERED |
| RESEARCH | Fixture recipe/digest/prerequisites/rights and negative controls | 3 | COVERED |
| RESEARCH | Architectural tiers, no executable parser/full map/false hardware claims | 1,2,3 | COVERED |
| RESEARCH | Security input validation and honest native-pointer limitation | 1,2,3 | COVERED |
| CONTEXT | D-01 authorized scope and routine checks/review/fixes | 1,3 | COVERED |
| CONTEXT | D-02 portable C and evidenced build | 1 | COVERED |
| CONTEXT | D-03 authored guest/independent mailbox semantics | 1,3 | COVERED |
| CONTEXT | D-04 explicit diagnostic state/work/unsupported behavior | 1,2,3 | COVERED |
| CONTEXT | D-05 deterministic core, native ownership/refusal/no stability promise | 1,2,3 | COVERED |
| CONTEXT | D-06 canonical check and required semantic controls | 2,3 | COVERED |
| CONTEXT | D-07 original recipe/provenance/digest/rights | 3 | COVERED |
| CONTEXT | D-08 native semantics, truthful LibFuturo limit/no adoption | 1,3 | COVERED |

Deferred context items and requirements owned by Phases 2–4 are excluded from
the audit, not silently dropped. Publication/license/visibility remain open;
local authored diagnostic development proceeds within existing authority.

## Execution evidence

Canonical check passed after implementation; both required tests executed.
Verbose semantic run observed all three exact mismatch controls. See plan summary
for source-bound commands/results and limits. No manual-only behavior exists in
this headless phase; no hardware or hosted qualification is inferred.
