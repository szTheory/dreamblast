---
phase: 11-qualification-and-local-closeout
plan: "01"
subsystem: qualification
tags: [compiled-c, provenance, evidence, local-delivery]
requires:
  - phase: 10-compiled-interactive-journey
    provides: Admitted continuing guest and independently verified SDK/native semantics
provides:
  - Read-only current admissions/canonical/JUnit/raw SDK/native aggregation
  - Recurring portable strict corruption and actual report-path controls
  - Measured metadata-first attestation with full content protection
  - Fresh exact-artifact qualification and local lifecycle gate ledger
affects: []
tech-stack:
  added: []
  patterns: [bounded evidence aggregation, metadata before full source scans]
key-files:
  created: [tools/qualify_compiled.py, tests/test_compiled_qualification.py]
  modified: [tools/compiled_artifact.py, tools/interactive_guest.py, tools/check_interactive_host.py, tools/macos/host_selftest.m, CMakeLists.txt, README.md, docs/compiled-guest.md, docs/verification.md]
requirements-completed: [QUAL-01, QUAL-02, QUAL-03, QUAL-04]
requirements-implemented: [QUAL-01, QUAL-02, QUAL-03, QUAL-04]
one-liner: "Exact compiled execution qualification binds actual local SDK/native evidence and measured delivery without weakening provenance or expanding emulation scope."
coverage:
  - id: exact-admission
    description: Real both-guest admissions and strict current report/source/tool/artifact bounds
    requirement: QUAL-01
    verification:
      - kind: integration
        ref: build-phase11/qualification.json
        status: pass
    human_judgment: false
  - id: current-configurations
    description: Fresh complete Release and Debug ASan/UBSan inventory, JUnit and raw controls
    requirement: QUAL-02
    verification:
      - kind: integration
        ref: build-phase9-core/evidence/check.json
        status: pass
      - kind: integration
        ref: build-phase9-sanitized/evidence/check.json
        status: pass
    human_judgment: false
  - id: current-native-lanes
    description: Current old and compiled native report/run/PID/Core/image/executable semantics and explicit limits
    requirement: QUAL-03
    verification:
      - kind: integration
        ref: build-phase11/qualification.json
        status: pass
    human_judgment: false
  - id: measured-local-lifecycle
    description: Real repeated guest output costs, avoided scan, local CI placement and separately tracked archive/audit
    requirement: QUAL-04
    verification:
      - kind: integration
        ref: 11-EVIDENCE.md
        status: pass
    human_judgment: false
status: complete
completed: 2026-11-11
---

# Phase 11 Plan 01 — Implementation handoff

**Tasks:** 3

Task1 implements a small read-only qualifier over the actual validators. The
initial actual retained-bundle CLI refused stale evidence. Independent complete
fixtures and meaningful corruptions cover schemas, types, inventory, identities,
semantic reasons, current configurations, raw native children, archive metadata
and actual repository-relative report files. Real final aggregation passes.

Task2 registers the focused GUI-free contract in the required 22-suite inventory.
Measured malformed second-component metadata rejection drops from 9.094848 to
0.003152 seconds by checking both metadata sets before full source scans. Both
complete positive source/product/tool checks remain; actual source-content
substitution refuses and original metadata restores exactly. No tools rebuilt.

Task3 freezes public reproduction docs, measures two absent-output and two
repeated-output builds per guest, and retains fresh sequential Release/SAN and
both native lanes. The old all-stage run includes Release; unchanged compiled
native evidence is revalidated rather than rerun after an aggregator-only fix.
See11-EVIDENCE.md for actual current paths/hashes/timings/units and boundaries.

## Changes justified by actual integration

- Native reproduction now encodes its admitted old companion resource directly,
  removing historical report-directory dependence without changing guest bytes.
- Actual records exposed missing artifact/output row-shape assumptions and an
  omitted interactive stderr stream. The qualifier now uses the real classifier
  and producer retains the real stream; corruption controls cover the seam.
- Old parent child reports are repository-relative; its validator now gets the
  repository root while the separate scene validator gets the run folder.
- Real native foreground intermittently became unavailable. Test-only transition
  snapshots and availability guards stop without reactivation. The owner supplied
  own-window focus; the full final native run passes. Initial wait5s stays within
  the preexisting child limit. The original trigger remains unknown.

Independent source review is clean with concrete findings closed. ASVS1 plan
mitigations and Nyquist task coverage are recorded separately. At this
implementation handoff, independent goal verification/integration and actual
archive/tag/cleanup remained orchestrator-owned actions. Their final outcomes
are recorded below.

## Independent final seal — 2026-11-11

The archived Phase 11 verification now passes all five roadmap truths with no
unverified behavior, override or gap. QUAL-01 through QUAL-04 are independently
verified. The cross-phase audit passes all five flows; the local archive, tag and
cleanup are complete on main, and the exact tested runtime artifacts remain
retained. Publication and the next milestone remain unselected.
