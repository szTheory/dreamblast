---
phase: 09-compiled-c-feasibility-tracer
plan: "01"
subsystem: compiled-guest
tags: [sh4, gcc, portable-c, installed-sdk]
requires:
  - phase: v0.2
    provides: scene profile, Maple/RGB565 and installed package contracts
provides:
  - Pinned local C-only SH-4 toolchain and measured bounded bootstrap
  - Original 172-byte compiled C tracer through installed and relocated SDKs
  - Five sourced scene-only instruction forms with independent tests
  - Strict artifact admission and actual resource/child boundary checks
affects: [09-02, compiled-interactive-journey]
tech-stack:
  added: [workspace-local GNU Binutils 2.47, workspace-local GCC 16.2.0]
  patterns: [no target runtime libraries, reviewed flat-image identity, original C guest]
key-files:
  created: [tools/compiled_guest.py, tools/compiled_artifact.py, tools/sh4-toolchain.json, tests/fixtures/sh4/compiled.c, tests/fixtures/sh4/compiled.ld, tests/fixtures/sh4/compiled.json, tests/consumer/compiled.c, tests/test_compiled_cpu.c, tests/test_compiled_guest.py, docs/compiled-guest.md]
  modified: [src/dreamblast.c, tests/test_package.py, tests/consumer/CMakeLists.txt, CMakeLists.txt]
requirements-completed: [BUILD-01, BUILD-02, TRAC-01]
requirements-implemented: [BUILD-01, BUILD-02, TRAC-01]
coverage:
  - id: compiled-tracer
    description: Original C Maple-to-pixels through installed and relocated SDKs
    requirement: TRAC-01
    verification:
      - kind: integration
        ref: tools/compiled_guest.py verify-positive --scratch build-phase9 --timeout 60
        status: pass
    human_judgment: false
  - id: bounded-bootstrap
    description: Actual GNU source build with retained fixed limits and resource/child controls
    requirement: BUILD-01
    verification:
      - kind: integration
        ref: build-phase9/bootstrap.json
        status: pass
      - kind: unit
        ref: tests/test_compiled_guest.py --group toolchain
        status: pass
    human_judgment: false
completed: 2026-11-10
one-liner: "Pinned local SH-4 tools compile an original C tracer with real input-dependent SDK pixels."
status: complete
---

**Tasks:** 2

# Phase 9 Plan 01: Original C-to-installed-SDK tracer

The real GNU compiler produces a reviewed 172-byte image whose C-owned Maple
branch/loops yield independently expected full-frame pixels in fresh neutral/A
machines through installed and relocated public SDK consumers.

## Execution evidence

- `build-phase9/bootstrap.json`: complete, original cumulative 1,940.11 seconds,
  two jobs, final observed scratch 2,689,176,410 bytes under the 12 GiB cap.
  RSS unavailable; final disk observation is not an instantaneous peak claim.
- GNU Binutils 2.47.20260726 and GCC 16.2.0, official HTTPS archive pins and exact
  local prerequisite/source/configuration records. No target runtime linked.
- Fresh guest build, map/disassembly/section/symbol audit and zero unresolved
  symbols; exact source/image pin in `tests/fixtures/sh4/compiled.json`.
- `verify-positive`: installed and relocated neutral/A semantics passed, each
  guest completed within 1,280 retired instructions. Package stale/foreign
  controls also passed. `verify-controls` executed wrong-pixel and unsupported
  instruction failures; remaining Plan 02 control inventory is not complete yet.
- Toolchain/admission groups passed, including actual descendant cleanup and
  fixed-budget refusal. Independent literal CPU suite passed. Current canonical
  Release check passed all 15 enabled suites with fresh executed evidence.

## Commits

| Task | Commit | Outcome |
|---|---|---|
| 1 | 356b38a | Original compiled C, installed SDK path and observed narrow CPU support |
| 2 | bc2c5da | Boundary tests, shell reproduction and measured documentation |

## Deviations and delivery lessons

The first oversized executor handoff saved only a lock; recovery split execution
into a bootstrap milestone and parent-owned guest/API work. A monitor in the
originating agent owned the agent-scoped exec session while independent guest
files progressed. Source-build driver defects (quadratic scanning, internal
symlink refusal and disappearing temporary files) were investigated/fixed inside
the same original budget; successful stages were reused rather than rebuilt.

Kept bootstrap and guest-artifact logic in two small flat stdlib modules rather
than extending one monolithic driver. Added a separate original CPU suite to
preserve prior admitted CPU fixture bytes/provenance. Five actually emitted
forms were implemented; no broad ABI/runtime/FPU/device expansion was needed.
Some strict admission/negative machinery was naturally implemented with the
first tracer; Plan 02 still owns the full required controls/canonical inventory.

Requirements remain in progress until independent phase verification; a completed
implementation plan is not a completed milestone requirement. Native foreground,
audio changes and all publication/content authority boundaries remain deferred.

## Self-Check: PASSED

The source, fixture, exact local artifacts and current positive/boundary/Release
outputs exist and passed after the final implementation edits. No Phase 9
verification or complete milestone claim is made here.


Closeout metadata reconciliation2026-11-11UTC: the independently passed Phase9
verification completed the implemented requirement IDs above; the empty header
was a bookkeeping omission. No new execution or scope claim is introduced.
