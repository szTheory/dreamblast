---
phase: 06-interactive-guest-journey
plan: 01
subsystem: interactive guest devices
tags: [C17, Maple, AICA, PCM, revision-5]
dependency_graph:
  requires: [Phase 05 scene profile and framebuffer bus]
  provides: [copied scene input, atomic GETCOND, guest-programmed PCM, revision-5 validators]
  affects: [06-02 fixture admission and provenance]
tech_stack:
  added: []
  patterns: [separate input/work/snapshot/audio calls, preflight-before-commit device writes]
key_files:
  created: [tests/test_interactive_devices.c]
  modified: [include/dreamblast/dreamblast.h, src/dreamblast.c, CMakeLists.txt, tests/required-suites.json, tools/verification.py, tests/test_harness.py, tests/test_measure.py, tests/consumer/main.c]
decisions:
  - Maple MDST completes one exact port-A GETCOND transaction immediately and atomically.
  - PCM output reads only guest AICA sound RAM; CPU, framebuffer and audio advancement remain separate.
  - Use an authorized local agent safety branch because main is protected; leave branching_strategy unchanged.
metrics:
  duration: unmeasured
  completed: 2026-11-10
status: complete
actuals:
  tokens: 19970
  tasks: 3
  commits: 3
commits: 3
plan_head_before: 2aec02b8bdff214f3ed48c42df354096bdd3f3ef
plan_head_after: b3bdc47b31150adb58334a4091cafcdabe9bf375
---

# Phase 06 Plan 01: Interactive Guest Journey Summary

Revision 5 now carries copied logical input through a real guest Maple request to a guest-driven VRAM indicator and guest-programmed PCM cue.

## Execution evidence

The first build failed on the missing input/audio API; after those declarations linked, the focused suite ran and failed before the device path worked. The running guest then exposed and fixed the final AICA filter slot and incomplete Maple guest descriptor. The green tracer follows the original explicit-word guest through setup, Maple polling, TST-based A-button branching, tile drawing and audio output.

The guest setup retires 496 instructions. Its poll-and-draw period retires 1101 more, so the released and pressed output waypoints are 1597 and 2698. The neutral packet is 08 00 20 03 00 00 00 01 ff ff 00 00 80 80 80 80. A changes the active-low button byte to fb; an asymmetric control checks right trigger, left trigger, X and Y ordering. The guest draws a 16×16 RGB565 green tile at (64,64), then changes it to red when A is pressed. It writes a 100-sample ±2048 waveform to guest sound RAM; at 44100 Hz the period is 441 Hz. Direct-send zero is silent and direct-send F exposes the guest samples.

The boundary suite checks malformed descriptor and trigger fields, alignment/range/overlap faults, unsupported TL values, active direct-send refusal, sound-RAM bounds, one-shot sample edges, forward-loop edges, output capacity limits, split audio position, reset, copied image/input, and two-instance replay. Refused stores stop before retiring and preserve the affected state/output. Zero-frame audio accepts NULL/zero storage and returns unchanged sample positions. Positive NULL storage is invalid; short capacity returns resource exhaustion; over 4096 frames returns the limit status.

The canonical Release command was sh scripts/check.sh. All 10 required suites passed, including the installed revision-5 consumer, harness controls and measurement validator. The focused command was cmake --build build --config Release followed by ctest --test-dir build -C Release -R '^(interactive_devices|scene_framebuffer|api_contract|cpu_diagnostics|cpu_provenance)$' --output-on-failure --no-tests=error; all five passed. Protocol controls reject stale revisions 4 and 3, boolean revisions, and foreign identity/profile records; the freshly built benchmark reports revision 5 from DB_API_REVISION.

The owner-requested usability refinement replaces a single output pixel and a tiny high-frequency cue with a readable tile and periodic cue. This remains guest-generated data and uses no host pixels, oscillator, new dependency or third-party content. The implementation makes the 64-bit sample-position overflow check before output mutation; its maximum-position branch was not directly exercised because public calls cannot set the internal cursor near UINT64_MAX and this wave did not add a private counter hook.

## Deviations from Plan

- Used a task-specific local safety branch, agent-phase6-01, because the protected-main runtime guard required it. No project branching configuration or remote ref was changed.
- Expanded the guest’s visible indicator to a 16×16 tile and its sound cue to a 100-sample ±2048 square wave at the owner’s direction.

## Self-Check: PASSED

The summary and original guest test exist. Task commits a9e2cf5, 0f3fb21 and b3bdc47 are ancestors of the recorded plan head. No phase-complete status was written; 06-02 remains for fixture admission and provenance.
