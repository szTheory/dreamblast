---
phase: 10-compiled-interactive-journey
plan: "01"
subsystem: compiled-sdk
tags: [compiled-c, lifecycle, sh4, strict-admission]
requires:
  - phase: 09-compiled-c-feasibility-tracer
    provides: Qualified local tools and original C tracer
provides:
  - Separate continuing original 216-byte C scene and reviewed oracle
  - Installed/relocated repeated input and independent lifecycle evidence
  - Scene-only MOV.L predecrement store with independent sourced literals
  - Shared safe guest publishing and required canonical evidence
affects: [qualification-and-local-closeout]
tech-stack:
  added: []
  patterns: [completed guest poll protocol, private-stage atomic publishing]
key-files:
  created: [tests/fixtures/sh4/compiled_interactive.c, tests/fixtures/sh4/compiled_interactive.json, tests/consumer/interactive.c, tools/interactive_guest.py, tests/test_interactive_guest.py]
  modified: [src/dreamblast.c, tests/test_compiled_cpu.c, tools/compiled_artifact.py, tests/test_compiled_guest.py, tests/test_package.py, CMakeLists.txt, tools/check.py]
requirements-completed: [HOME-01, HOME-02, HOME-03]
requirements-implemented: [HOME-01, HOME-02, HOME-03]
coverage:
  - id: continuing-c
    description: Fresh completed neutral/pressed/released polls and every framebuffer pixel
    requirement: HOME-01
    verification:
      - kind: integration
        ref: build-phase9-core/evidence/interactive-controls.json
        status: pass
      - kind: integration
        ref: build-phase9-sanitized/evidence/interactive-controls.json
        status: pass
    human_judgment: false
  - id: sdk-lifecycle
    description: Exact reset, isolation, full-RAM refused-load preservation, continuation and output canaries
    requirement: HOME-02
    verification:
      - kind: integration
        ref: tests/consumer/interactive.c
        status: pass
    human_judgment: false
  - id: integer-store
    description: Actual compiler-required predecrement store, same-register/fault/profile boundaries
    requirement: HOME-03
    verification:
      - kind: unit
        ref: tests/test_compiled_cpu.c
        status: pass
    human_judgment: false
completed: 2026-11-11
one-liner: "A continuing original C scene passes full-frame input and lifecycle checks through installed and relocated SDKs."
status: complete
---

**Tasks:** 3

# Phase 10 Plan 01 — Continuing compiled C through the SDK

The separate original freestanding scene repeatedly polls real Maple GETCOND,
draws a 16×16 tile at (64,64), and publishes sampled input/count only after its
writes complete. The consumer requires a newer completed matching poll, checks
every pixel against literals, and deliberately changes input mid-iteration.
The original 172-byte tracer, linker, source/oracle and consumer remain intact.

## Executed evidence

Both installed and relocated public-SDK consumers pass eight lifecycle
observations on the same admitted 216-byte image: neutral, pressed, released,
reset replay, isolated instances, refused load, output canaries and mid-iteration
sampling. SDK polls 1/3/4 occur at retired work 1173/3443/4577. Full 16-MiB RAM,
architectural state and framebuffer survive rejected loads, and the session then
continues. Wrong pixels and unsupported instruction controls fail with distinct
semantic reasons through both real executables.

Current frozen-source canonical Release and Debug ASan/UBSan each pass all 21
required suites, with per-configuration raw compiled/interactive controls and
JUnit. Total durations are 37.574 and 43.043 seconds. `measure.validate_check`
and JUnit validation confirm present artifacts/source maps still match after
native execution. Required prerequisites are explicit; no GNU bootstrap ran.

Actual GCC output needed scene-only MOV.L Rm,@-Rn (Renesas manual §9.56).
Independent literals prove old-source storage when m==n, decrement only after
successful write, fault preservation and diagnostic-profile refusal. The BT
comment now cites §9.11. No FPU/runtime/ABI/device/timing expansion occurred.

## Review and bounded fixes

Independent `10-SDK-REVIEW.md` is clean. Review found output-link and ignored
child-timeout defects. Both builders now use the same private stage and atomic
publish helper; workspace JSON writes are atomic and reject nonregular/multilink
leaves. Actual outside-file sentinel controls cover every old/new output plus
report paths/hardlinks. Timeouts reach compiler, tool-version and consumer
children. Shared original-lane fixes strengthen its boundary without changing
its guest bytes or renewing its completed bootstrap window.

## Commits and deviations

SDK tracer/lifecycle: `66d0307`; bounded-output/timeouts: `94c17f1`; shared old/new
safe publishing: `a550b6c`; canonical/native integration: `6a86f02`. The tightly
coupled CMake required-suite integration shares the final native commit. Final
Release uses the existing native driver's `--stage all --build-dir
build-phase9-core`, which already executes the canonical gate; it was not
preceded by a duplicate Release run. Debug uses build-phase9-sanitized. Fresh
source-aware Phase 9 regression/fingerprint refresh belongs to the verifier.

## Limits and next gate

Independent phase verification passed all four roadmap criteria; requirement
checkboxes are complete and linked in10-VERIFICATION.md. Guest build measurements before the
shared safety refactor were 0.281/0.297 seconds for absent/repeated output;
Phase 11 repeats final measurements. Work counts are not console cycles, and
this slice does not qualify KOS, general ELF, retail software or hardware.

## Self-Check: PASSED

Referenced source, both exact configuration records, installed/relocated raw
controls, current JUnit and independently clean source review exist. Native
qualification is recorded separately in Plan 02.
