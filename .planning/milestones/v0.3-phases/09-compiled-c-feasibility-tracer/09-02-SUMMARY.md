---
phase: 09-compiled-c-feasibility-tracer
plan: "02"
subsystem: qualification
tags: [compiled-c, strict-admission, sanitizer, evidence]
requires:
  - phase: 09-compiled-c-feasibility-tracer
    provides: original C tracer and installed/relocated SDK proof
provides:
  - Complete observed compiled rejection inventory and strict admission
  - Current toolchain attestation against retained source/build products
  - Mandatory canonical compiled suites in Release and sanitizer profiles
  - Per-configuration raw compiled evidence and bounded consumer workspace lifecycle
affects: [compiled-interactive-journey, qualification-and-local-closeout]
tech-stack:
  added: []
  patterns: [stream-bounded child capture, current tool attestation, per-configuration raw evidence]
key-files:
  created: []
  modified: [tools/compiled_artifact.py, tools/compiled_guest.py, tools/check.py, tests/test_compiled_guest.py, tests/test_package.py, tests/test_scene_qualification.py, tests/required-suites.json, CMakeLists.txt, docs/compiled-guest.md]
requirements-completed: [BUILD-02, TRAC-01, TRAC-02]
requirements-implemented: [BUILD-02, TRAC-01, TRAC-02]
coverage:
  - id: compiled-rejections
    description: Strict metadata and actual reason-specific consumer/child controls
    requirement: TRAC-02
    verification:
      - kind: integration
        ref: tools/compiled_guest.py verify-controls
        status: pass
      - kind: unit
        ref: tests/test_compiled_guest.py --group admission
        status: pass
    human_judgment: false
  - id: canonical-compiled
    description: Mandatory compiled and affected regression suites in Release and sanitizer profiles
    requirement: TRAC-01
    verification:
      - kind: integration
        ref: build-phase9-core/evidence/check.json
        status: pass
      - kind: integration
        ref: build-phase9-sanitized/evidence/check.json
        status: pass
    human_judgment: false
completed: 2026-11-10
one-liner: "Current provenance and semantic rejection controls qualify the compiled tracer in both canonical profiles."
status: complete
---

**Tasks:** 2

# Phase 9 Plan 02: Fail-closed compiled evidence

The canonical check now requires the compiled guest's full positive/rejection
inventory, exact source/artifact/current-Core identities and nonempty fresh
per-configuration observations. Missing prerequisites fail rather than silently
skipping or implicitly rebuilding GNU tools.

## Execution evidence

Final source-bound Release and Debug ASan/UBSan checks each pass all 18 required
suites. Current total canonical durations are 23.755 seconds and 32.223 seconds;
test execution is recorded separately. Both configurations retain their own
`evidence/compiled-controls.json`, JUnit and exact current Core/artifact identities.

The 12-observation compiled inventory includes installed/relocated positives,
real wrong-pixel and unsupported-execution failures in both consumers, stale
configure metadata, successfully linked foreign Core refusal, missing artifact,
empty output, timeout and harness startup failure. Strict malformed/oversized,
duplicate/unknown-key, invalid type/range/rights/source/tool/image controls pass.
An actual noisy child is stopped at the streaming output bound. A substituted
compiler is refused before its marker code can execute. Actual descendant
cleanup is checked independently of leader exit.

Current toolchain attestation passed serially after the tests restored their
temporary source mutations. It verifies the locked official pins, retained
extraction path/archive/tree/size records, current source tree digests, exact
successful configure/make commands and any recorded stage identity, locked
versions and installed binaries against retained successful build products,
including cc1. Guest compilation checks that attestation before and after work.
This is current evidence: the original bootstrap report predates binary hashes
and cannot retrospectively prove which executable bytes ran then.

## Review and fixes

Independent standard source review found one provenance blocker and two resource/
lifecycle warnings. All are closed by the reviewer in `09-REVIEW.md` after targeted
rechecks. Output is capped during selector-based draining; owned process groups
are killed/reaped at failure. Package work uses a marked contained directory,
retaining only the latest journey per configuration. Old probe artifacts were
moved without deletion into the owned probe area.

## Deviations and efficiency

The existing scene-inventory guard was updated to retain its exact-inventory
policy with the four added mandatory suites. The existing harness control caught
an ordering regression: inventory validation again precedes compiled admission,
so its controlled inventory failure retains the correct stage. Final canonical
evidence removes old compiled output before tests and validates the complete
observed inventory and unchanged guest identity afterward.

A separately started attestation collided with the admission test's intentional
temporary source-record mutation and correctly refused it. The subsequent serial
attestation passed; do not run these mutation controls concurrently with
attestation. Full GNU bootstrap was not repeated and its window was not renewed.
The source-tree check in the substitution negative controls now contributes
measurable repeated I/O; Phase 11 should inspect cheap metadata-first rejection
and canonical critical-path costs before recurring CI placement.

## Remaining work

Independent phase verification, validation coverage and security mitigation audit
remain before the Phase 9 gate can pass. Requirements remain in progress until
that verification; this summary is not a milestone completion or publication.

## Self-Check: PASSED

Final Release/sanitizer executed evidence, serial attestation and independent
clean source review exist after the final source changes. No unavailable RSS,
foreground, audio, hardware or hosted observation is counted as passing evidence.


Closeout metadata reconciliation2026-11-11UTC: the independently passed Phase9
verification completed the implemented requirement IDs above; the empty header
was a bookkeeping omission. No new execution or scope claim is introduced.
