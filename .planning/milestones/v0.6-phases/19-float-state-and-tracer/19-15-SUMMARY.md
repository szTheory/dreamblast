---
phase: 19-float-state-and-tracer
plan: "15"
subsystem: float-guest-controls
tags: [controls, provenance, float-guest, inventory]
requires: ["19-14"]
provides:
  - "tools/float_guest.py verify-positive and verify-controls (six controls, three per lane)"
  - "tests/test_float_guest.py consumer-literal equality with consumer_literal controls (provenance controls=10)"
  - "float_guest_provenance (portable), float_guest_admission and float_guest_contract (local-toolchain) registered"
  - "control ledger 383 entries with deliberate pin"
affects: [19-16]
key-files:
  modified: [tools/float_guest.py, tests/test_float_guest.py, CMakeLists.txt, tests/required-suites.json, tests/required-controls.json, tools/verification.py, docs/verification.md, tests/test_scene_qualification.py]
key-decisions:
  - "Two-phase guest shape (rounding_phases 2): wrong-rounding makes the consumer expect the toward-zero add value where nearest is correct; the one-phase fallback is not exercised because it was not reported"
  - "Ledger carries the six CONTROL lines, the contract PASS line and the admission PASS line (full) and the provenance PASS line (portable and full)"
requirements-completed: [GUEST-01]
actuals:
  tokens: 12000
  tasks: 2
  commits: 2
plan_head_before: ba92e1a0cab38f9b3ddd4f8abfa9e5a72bfaf736
plan_head_after: 15544fe9a072f497c4f7854d3a72c42799211876
status: complete
completed: 2026-12-05
---

# Phase 19 Plan 15: Float guest controls and registered inventory Summary

A 1-ulp-wrong expectation, a wrong-rounding expectation and a FIPR-replaced image copy each fail by their named reason (exit 77 semantic_mismatch, 77 semantic_mismatch, 75 unsupported_instruction) in both the installed and relocated lane, and the consumer's literals are proved equal to the model-derived literals file.

## Verdict lines (verbatim)

```
CONTROL float installed-wrong-ulp reason=semantic_mismatch exit=77
CONTROL float installed-wrong-rounding reason=semantic_mismatch exit=77
CONTROL float installed-unsupported reason=unsupported_instruction exit=75
CONTROL float relocated-wrong-ulp reason=semantic_mismatch exit=77
CONTROL float relocated-wrong-rounding reason=semantic_mismatch exit=77
CONTROL float relocated-unsupported reason=unsupported_instruction exit=75
PASS: float_guest_contract installed relocated controls=6/6
PASS: float_guest provenance controls=10
```

Inventory: 59 suites, 42 portable, 17 local-toolchain (matches the planned sentence). Full check (scripts/check.sh, background, headless): 59/59 passed, fresh executed evidence validated.

## Tasks

1. fa7ff99: verify-positive / verify-controls. The guest was rebuilt and re-admitted after the edit (recipe hash refreshed, image sha256 unchanged, build checks it against the fixture). The unsupported control writes a copy (first word replaced by H'F1ED) into the owned controls directory; the admitted image hash is re-checked after every run.
2. 15544fe: consumer-literal provenance (result table, tile colours, completion address and value, result base, bound, tile size, rounding alternative), two consumer_literal controls (one-ulp result, changed tile colour), registrations, ledger and pin, docs inventory sentence, scene qualification inventory test.

## Deviations from Plan

**1. [Rule 3 - Blocking] Build tree refresh after the CMakeLists.txt edit**
- Found during: Task 2 verification
- Issue: CMakeLists.txt is a Core identity source, so editing it made the retained consumer records and the built library stale (identity_mismatch: current Core, and a runtime identity mismatch from the installed consumer).
- Fix: re-ran cmake, `cmake --build build --config Release`, then installed_consumer (refreshes the retained records); no source change.
- Files modified: none (build outputs only)

**2. [Rule 2 - Completeness] tests/test_scene_qualification.py inventory sets**
- The hard-coded suite sets and counts (41/15) were updated to 42/17 with the three new suites, as the project rules required.

**Total deviations:** 2 (1 blocking build refresh, 1 inventory sync). No Core, public header, toolchain lock or src change (git diff guard clean). Core line count unchanged.

## Known Stubs

None.

## Threat Flags

None.

## Self-Check: PASSED

Commits fa7ff99 and 15544fe exist; verify-controls, provenance, admission, tier_contract, evidence_contract and scripts/check.sh all pass.
