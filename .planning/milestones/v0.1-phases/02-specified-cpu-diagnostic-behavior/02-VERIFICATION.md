---
phase: 02-specified-cpu-diagnostic-behavior
verified: 2026-11-10T01:23:40Z
status: passed
score: 6/6
covered_files:
  - .github/workflows/check.yml
  - .planning/milestones/v0.1-phases/02-specified-cpu-diagnostic-behavior/02-01-PLAN.md
  - .planning/milestones/v0.1-phases/02-specified-cpu-diagnostic-behavior/02-01-SUMMARY.md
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
covered_digest: "v4:sha256:37b495b6a364a3eaaed40f0a36d47ea4cead89e1befdde6827f6d77a02d62ab2"
behavior_unverified: 0
overrides_applied: 0
decision_coverage:
  honored: 0
  total: 0
  not_honored: []
---

# Phase 2: Specified CPU diagnostic behavior — Verification

**Phase Goal:** As a developer, I want to diagnose selected SH-4 behavior, so that I can trust CPU results and continuation.
**Verified:** 2026-11-10T01:23:40Z
**Status:** passed
**Re-verification:** No

## User Flow Coverage

| Step | Expected | Evidence | Status |
|---|---|---|---|
| Run the selected CPU diagnostics | Original cases execute through the public API and expose register, RAM, branch and stop state | Fresh `sh scripts/check.sh` passed all four suites; `tests/test_cpu.c` loads each literal case and asserts inspect/read results | ✓ |
| Check continuation and faults | Budget splits preserve the saved branch target; invalid or unsupported operations stop without partial state changes | `split_case` compares full snapshot fields and RAM between whole/split runs; `stable_fault` repeats each stop and compares state/RAM | ✓ |

## Observable Truths

| # | Truth | Status | Evidence |
|---|---|---|---|
| 1 | Authored integer diagnostics produce independent register and memory results with primary instruction evidence. | ✓ VERIFIED | `tests/test_cpu.c` asserts literal ADD-immediate/wrap, byte/word/long loads and stores, adjacent-byte preservation and EXTU results; README cites Renesas manual sections. |
| 2 | Signed and unsigned memory accesses demonstrate selected widths and expected extension. | ✓ VERIFIED | Signed byte/word loads assert `0xffffff80`/`0xffff8001`; EXTU.B/W assert `0x80`/`0x8001`; byte/word/long behavior passes `cpu_diagnostics`. |
| 3 | BRA/JMP continuation survives declared budget boundaries with zero overshoot. | ✓ VERIFIED | `split_case` checks branch state after budget 1, zero-work preservation, slot transfer and final result; whole budget 3 equals split 1/0/1/1 in state and RAM. |
| 4 | Unsupported instructions and defined fetch/load/store/illegal-slot faults stop explicitly and preserve inspectable state. | ✓ VERIFIED | Repeated fault assertions check stop, opcode/address where applicable, PC, retired count, registers, pending target and all RAM bytes. FPU and branch-in-slot cases are included. |
| 5 | Faults preserve pending continuation and refused operations do not alter it. | ✓ VERIFIED | `stable_fault` repeats slot faults and zero-budget calls; `split_case` confirms refused load preserves the pending target; successful load clears it. |
| 6 | Phase 1 guest/API behavior remains passing. | ✓ VERIFIED | The canonical check passed `guest_semantics` and `api_contract` with `cpu_diagnostics` and `cpu_provenance`. |

**Score:** 6/6 truths verified.

## Required Artifacts and Wiring

| Artifact / link | Status | Evidence |
|---|---|---|
| `tests/test_cpu.c` | ✓ VERIFIED | Original instruction literals and independent semantic, split-budget and fault-state assertions; plan artifact check passed. |
| `tests/fixtures/sh4/cpu.json` | ✓ VERIFIED | Case source/encoding digests, expected literals, recipe and rights policy; plan artifact check passed. |
| `src/dreamblast.c` ↔ `db_snapshot` | ✓ WIRED | `db_run` carries pending target fields across calls; `db_inspect` copies them to caller state. |
| `scripts/check.sh` ↔ CTest suites | ✓ WIRED | Requires `guest_semantics`, `api_contract`, `cpu_diagnostics`, `cpu_provenance`, checks enabled state and runs CTest with `--no-tests=error`. |
| Guest case → decoder → inspected state/RAM | ✓ FLOWING | `db_load` copies authored words, `db_run` decodes/mutates bounded state, and tests read the actual resulting snapshot and RAM. |

The static key-link query could not model the `db_run` symbol as a file path or recognize the indirect CTest inventory; manual source tracing confirmed both links.

## Behavioral Check

| Command | Result |
|---|---|
| `sh scripts/check.sh` | Exit 0; `guest_semantics`, `api_contract`, `cpu_diagnostics` and `cpu_provenance` all passed (4/4). |

## Bounded Refresh

After the test/manifest update, `sh scripts/check.sh` passed again (exit 0; 4/4). Added assertions check BRA R1=5 and JMP R0=`mailbox+2` both after the slot and after the whole run. The missing-slot fetch fault is repeated across a zero-budget call with snapshot and RAM unchanged. The CPU source/policy pins were refreshed; `cpu_provenance` passed. Core implementation was unchanged.

No separate probe is declared by this phase. No hardware or full-console behavior is inferred.

## Requirements Coverage

| Requirement | Status | Evidence |
|---|---|---|
| CPU-01 | ✓ SATISFIED | Independent integer and signed/unsigned access literals pass. |
| CPU-02 | ✓ SATISFIED | BRA/JMP continuation matches across whole and split budgets with zero overshoot. |
| CPU-03 | ✓ SATISFIED | Unsupported, load/store/fetch and illegal-slot stops are distinct and stable. |

## Decision Coverage

The decision-coverage gate could not parse the CONTEXT.md decisions block and reported a possible format mismatch, so decision coverage was not evaluated. The gate is warning-only and does not affect status.

## Anti-Patterns and Human Verification

No debt markers, placeholders or empty implementations were found in the Phase 2 files. No human verification is required for this headless phase.

## Gaps Summary

No Phase 2 success criterion failed. This verifies only the selected diagnostic encodings and declared stop behavior. It does not establish complete SH-4 behavior, architectural exception entry, FPU/device implementation, cycle timing or hardware accuracy.

## Final Phase 4 Regression Refresh

After the inventory-failure fix, the final Release and isolated Debug ASan+UBSan checks each passed all seven required suites, including `cpu_diagnostics` and `cpu_provenance`. The selected integer, unsigned-extension, split-budget branch and stable-fault assertions remain green in both profiles.

---

_Verified: 2026-11-10T01:23:40Z_  
_Verifier: gsd-verifier_
