---
phase: 03-independent-embedding-and-lifecycle
verified: 2026-11-10T01:48:17Z
status: passed
score: 4/4
covered_files:
  - .github/workflows/check.yml
  - .planning/milestones/v0.1-phases/03-independent-embedding-and-lifecycle/03-01-PLAN.md
  - .planning/milestones/v0.1-phases/03-independent-embedding-and-lifecycle/03-01-SUMMARY.md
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
covered_digest: "v4:sha256:146899f70f575161b35cc8438073b069b3001262c5a1ecf47beb97b14f3d266b"
behavior_unverified: 0
overrides_applied: 0
decision_coverage:
  honored: 0
  total: 0
  not_honored: []
---

# Phase 3: Independent embedding and lifecycle — Verification

**Phase Goal:** As a core consumer, I want to embed the installed core, so that I can manage isolated diagnostic instances.
**Verified:** 2026-11-10T01:48:17Z
**Status:** passed
**Re-verification:** No

## User Flow Coverage

| Step | Expected | Evidence | Status |
|---|---|---|---|
| Configure and run the copied consumer against a fresh install | Consumer uses installed public headers and `Dreamblast::Core`; separate machines produce independent mailbox results | Passing `installed_consumer` copies consumer sources out of tree, installs the library, links it and checks values 42/43 | ✓ |
| Relocate the package and check identity failures | Relocated prefix works with the original hidden; stale package config and linked foreign archive fail for their exact identity reasons | Passing harness moves the install, checks imported paths, then asserts exact configure error and exit 73/runtime error after successful foreign-archive link | ✓ |

## Observable Truths

| # | Truth | Status | Evidence |
|---|---|---|---|
| 1 | Two instances can be created, inspected, run and destroyed independently; either can be destroyed while the survivor remains usable. | ✓ VERIFIED | `tests/consumer/main.c` interleaves distinct 42/43 guests, checks copies/state isolation and runs both destruction orders. |
| 2 | The consumer can rely on documented ownership, buffer, bounded-work and host/core rules. | ✓ VERIFIED | Public header and README document copied inputs/outputs, pointer preconditions, per-instance serialization and retired-instruction budget; core contains no host file or clock calls. |
| 3 | Reset and malformed replacement operations have exact refusal postconditions and preserve the accepted guest where promised. | ✓ VERIFIED | Native and copied-consumer tests assert unchanged state/RAM/output on refusals, reset restored non-default image/load/entry, cleared writes/pending branch, repeated semantics and survivor continuity. |
| 4 | Fresh out-of-tree and relocated consumers use only the selected installed prefix; stale metadata and foreign archive identity are rejected exactly. | ✓ VERIFIED | `tests/test_package.py` checks imported path containment, hides original prefix, requires `Dreamblast package identity mismatch`, then requires successful link followed by exit 73 and exact `Dreamblast runtime identity mismatch`. |

**Score:** 4/4 roadmap truths verified.

## Required Artifacts and Wiring

| Artifact / link | Status | Evidence |
|---|---|---|
| `cmake/DreamblastConfig.cmake.in`, public header, copied consumer and package harness | ✓ VERIFIED | All four plan artifact checks passed; CMake exports `Dreamblast::Core`, revision 3 and selected build identity. |
| `tests/consumer/CMakeLists.txt` → `Dreamblast::Core` | ✓ WIRED | Explicit `find_package`, prefix/registry controls and imported include/archive containment checks. |
| `tests/test_package.py` → selected build metadata | ✓ WIRED | Reads `identity-<config>.txt` before package discovery and passes that value as the expected identity. |
| `db_reset` → accepted instance image | ✓ WIRED | Core restores its per-instance copied bytes and load/entry; lifecycle tests verify restored RAM and execution. |
| Installed consumer data flow | ✓ FLOWING | Public API calls execute guest instructions in the linked archive; consumer reads the resulting mailbox through `db_read_memory`. |

## Behavioral Check

| Command | Result |
|---|---|
| `sh scripts/check.sh` | Exit 0; `guest_semantics`, `api_contract`, `cpu_diagnostics`, `cpu_provenance` and `installed_consumer` passed (5/5). |

The installed-consumer assertions cover both positive journeys and the exact stale/foreign negative controls. No hardware or manual UI check is in scope.

## Requirements Coverage

| Requirement | Status | Evidence |
|---|---|---|
| API-01 | ✓ SATISFIED | Two-instance ownership, isolation and survivor execution pass in the copied consumer. |
| API-02 | ✓ SATISFIED | Reset and malformed replacement postconditions pass in native and installed-consumer tests. |
| PKG-01 | ✓ SATISFIED | Fresh and relocated prefixes work; stale config and foreign archive controls fail exactly. |

## Decision Coverage

The decision-coverage gate could not parse the CONTEXT.md decisions block and reported a possible format mismatch, so decision coverage was not evaluated. The gate is warning-only and does not affect status.

## Anti-Patterns and Human Verification

No debt markers, placeholders or empty implementations were found in the Phase 3 files. No human verification is required for this headless installed-consumer flow.

## Gaps Summary

No Phase 3 success criterion failed. The installed package and identity establish local artifact selection and mismatch detection, not ABI stability, authentication, other-platform qualification or a public SDK release.

## Final Phase 4 Regression Refresh

After the inventory-failure fix, the final Release and isolated Debug ASan+UBSan checks each passed all seven required suites, including `installed_consumer`. The copied/relocated consumer, survivor, stale-config and foreign-archive controls remain green in both profiles.

---

_Verified: 2026-11-10T01:48:17Z_  
_Verifier: gsd-verifier_
