---
phase: 06-interactive-guest-journey
plan: 02
subsystem: interactive guest provenance
tags: [C17, Python, Maple, AICA, PCM, revision-5]
dependency_graph:
  requires: [06-01 input/audio API and original interactive guest]
  provides: [strict interactive fixture admission, generated-binary causal controls, revision-5 public contract]
  affects: [phase-6 verification, phase-7 host consumer]
tech_stack:
  added: []
  patterns: [bounded stdlib fixture encoder, exact rights and artifact pins, independent semantic mutation controls]
key_files:
  created: [tools/encode_interactive_fixture.py, tests/fixtures/sh4/interactive.json, tests/test_interactive_fixture.py]
  modified: [tests/test_interactive_devices.c, CMakeLists.txt, tests/required-suites.json, README.md, docs/verification.md]
key-decisions:
  - Keep the original guest as explicit C17 words and use a standard-library-only little-endian encoder.
  - Admit each source/data/binary/oracle item for local use only; redistribution remains pending an owner decision.
  - Keep Maple completion immediate and atomic, and keep guest work, framebuffer snapshots, input and PCM sample advancement separate.
actuals:
  tokens: 18181
  tasks: 2
  commits: 2
commits: 2
plan_head_before: ba165135612b700f4a17455146545a0300ee40fa
plan_head_after: f389d2611a2a830c3a8ebba9965cb79185cba7bb
requirements-completed: [INPUT-01, AUDIO-01, TIME-01, API-04, GUEST-02]
duration: unmeasured
completed: 2026-11-10
status: complete
---

# Phase 06 Plan 02: Interactive Guest Fixture Summary

**A bounded 484-byte original guest fixture now proves the revision-5 Maple, VRAM and PCM journey through the generated binary and independent causal oracles.**

## Execution evidence

The new encoder accepts only the whitelisted source and original word array, reads at most 1 MiB, permits at most 32768 explicit 16-bit words, and bounds generated images to 64 KiB. Admission rejects duplicate or non-finite JSON, wrong types or field inventories, altered source/encoder/binary/oracle pins, unsupported recipes, and rights changes before execution. The manifest records the source, encoder and binary hashes, the direct-load prerequisites, exact device data, primary-source derivation and local-only rights. No external assets or new dependencies were added.

The actual regenerated binary reaches the public API packet, full-frame and PCM checks. Wrong input, pixel and sample expectations fail respectively at `semantic-input-mismatch`, `semantic-pixel-mismatch` and `semantic-sample-mismatch`. Mutating the guest's A-button mask, red tile literal, and both signed waveform literals fails the corresponding semantic comparison; each matching expectation control passes. Replacing the guest's MDST store with NOP passes only the explicit unchanged-output control, showing that host input submission alone does not alter guest output.

The native and provenance suites were added to the required inventory, retaining all nine existing suites. The six-suite admission/retained gate passed. Final canonical Release and isolated Debug Clang ASan/UBSan runs each verified and executed all eleven required suites with fresh evidence; both installed-consumer and retained Phase 5 scene/CPU suites passed.

Evidence commands, run sequentially:

Canonical Release: sh scripts/check.sh

Isolated Clang Debug ASan/UBSan: DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON

The public docs now describe revision 5, copied logical input, the narrow immediate Maple approximation, guest-written VRAM/PCM, independent operation units, reset/refusal behavior and explicit hardware limits. Nonzero AICA total-level attenuation remains unsupported because the Yamaha register map and software implementations disagree. Hardware timing, hardware-bit-exact audio, general Maple/AICA devices, host presentation/playback and phase-7/8 work remain unqualified or deferred.

## Task commits

- Task 1: 5be9103 — fixture admission and causal semantic controls.
- Task 2: f389d26 — revision-5 interactive contract documentation.

Plan commits are measured from ba165135612b700f4a17455146545a0300ee40fa through f389d2611a2a830c3a8ebba9965cb79185cba7bb; count: 2.

## Deviations from Plan

None. The chosen test controls use explicit literal expectations and preserve the existing native guest/device suite.

## Self-Check: PASSED

The summary, encoder, manifest, admission test and native test exist. Task commits 5be9103 and f389d26 are ancestors of the recorded plan head. The fresh Release and sanitizer reports both show a passed outcome with all eleven required suites executed.
