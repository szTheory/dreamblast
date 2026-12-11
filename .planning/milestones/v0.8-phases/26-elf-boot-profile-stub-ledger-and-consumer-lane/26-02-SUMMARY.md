---
phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
plan: "02"
subsystem: testing
tags: [elf-loader, provenance, stub-ledger, citation, sha256, negative-controls]

# Dependency graph
requires:
  - phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane
    provides: the six `sl-*` ELF-loader-state labels from Plan 26-01 and the revision-8 boot profile
provides:
  - "A 17-row stub citation ledger with sources, grades, per-row citations and suite:label tests"
  - "elf_loader_provenance validation of schema, row shape, citation/test presence, exact-once suite labels, raw SHA-256 and 17-row count"
  - "Seven negative controls proving each ledger check still raises"
affects: [26-03, 26-04, phase-27]

actuals:
  tokens: 6147
  tasks: 2
  commits: 2
  plan_head_before: 12eaf64af42ada9d2689d3e30c880172bd16130d
  plan_head_after: ebb1e34a6b86d3df7c9cbf9ff7c695e8b7d9dd6b

tech-stack:
  added: []
  patterns:
    - "Untrusted fixture read with strict_json(bounded(...)) then fully validated before its pin is trusted"
    - "Suite-to-source map resolves a suite:label claim exact-once against real test source"
    - "Raw SHA-256 plus row-count pin for a hand-authored ledger"

key-files:
  created:
    - tests/fixtures/sh4/elf_stub_literals.json
  modified:
    - tests/test_elf_loader_metadata.py

key-decisions:
  - "Pin the ledger by raw SHA-256 (8115896d19e2...) and a 17-row count in module constants"
  - "Resolve every row test id through a fixed suite-to-source map and require the label exactly once"
  - "Keep the ledger to documented current behaviour: syscall slots are zeroed RAM, CCR is store-only, P4/cable rows are scene/video-only"

patterns-established:
  - "Ledger enforcement: strict-parse, validate every row, then compare digest and count last"
  - "Negative-control per check: mutate one field and assert the resident validator raises"

requirements-completed: [STUB-01, STUB-02]

coverage:
  - id: D1
    description: "A 17-row stub citation ledger (8 P4/timer, 1 CCR, 2 cable, 6 syscall-slot) with citations, grades and suite:label tests"
    requirement: STUB-01
    verification:
      - kind: unit
        ref: "python3 -I tests/test_elf_loader_metadata.py --group provenance"
        status: pass
    human_judgment: false
  - id: D2
    description: "elf_loader_provenance validates and pins the ledger, failing on missing citation/test, unresolved or non-unique labels, duplicate id, and digest/count drift"
    requirement: STUB-02
    verification:
      - kind: unit
        ref: "ctest --test-dir build -R '^elf_loader_provenance$' --output-on-failure"
        status: pass
    human_judgment: false

duration: not measured
completed: 2026-12-09
status: complete
---

# Phase 26 Plan 02: Stub Citation Ledger Summary

**A 17-row stub citation ledger enforced by one provenance group that rejects missing citations/tests, unresolved or non-unique labels, duplicate ids, and digest or row-count drift**

## Performance

- **Duration:** not measured (resumed after a rate-limit interruption; focused suite 0.19 s)
- **Started:** resumed from commit `0215c6c`
- **Completed:** 2026-12-09T23:03:02Z
- **Tasks:** 2
- **Files modified:** 2

## Accomplishments

- Authored the schema-1 `elf_stub_literals.json` ledger: 8 P4/timer rows, 1 CCR row, 2 cable rows and 6 syscall-slot rows, each with a citation, grade (M/C/S), honest profile reachability and a `suite:label` test.
- Extended `elf_loader_provenance` with `validate_stub_ledger()`: strict parse, schema check, exact row keys, unique ids, width/access/grade membership, non-empty `citation.document` and `test`, suite membership, exact-once label resolution, and the raw SHA-256 plus 17-row pin.
- Added seven negative controls (missing citation, missing test, unknown grade, duplicate id, unknown suite, label appearing twice, digest drift) so a weakened check is caught.
- The PASS line now reports `stub_rows=17`, the digest prefix `8115896d19e2` and `stub_controls=7`; the existing provenance line still prints.

## Task Commits

Each task was committed atomically:

1. **Task 1: Author the 17-row stub ledger** - `0215c6c` (test)
2. **Task 2: Enforce the ledger in elf_loader_provenance** - `ebb1e34` (test)

**Plan metadata:** recorded in the final docs commit for this plan.

## Files Created/Modified

- `tests/fixtures/sh4/elf_stub_literals.json` - the 17-row stub citation ledger (created in `0215c6c`)
- `tests/test_elf_loader_metadata.py` - `validate_stub_ledger`, `stub_ledger_controls`, suite-to-source map, pins and PASS-line reporting (modified in `ebb1e34`)

## Decisions Made

- Pin the ledger by raw SHA-256 `8115896d19e2548051246a72107c9f6dd14c8a5101ed519de46c284968f5149f` and `STUB_LEDGER_ROWS = 17`; a drift in either is a `ProvenanceError`.
- Resolve each row's `suite:label` through a fixed `SUITE_SOURCES` map and require the label to appear exactly once in that source.
- Keep the ledger to current behaviour only: syscall slots read zero because load/reset zero RAM, CCR is store-only from the uncached alias, and the P4/cable rows are marked scene/video-only while CCR and the syscall slots include the ELF profile.

## Deviations from Plan

None - plan executed exactly as written.

## Issues Encountered

- Execution resumed after a rate-limit interruption. Task 1 was already committed (`0215c6c`); Task 2 continued from the partial `import copy`/`import hashlib` edit. Both imports are now used (deep-copy mutation in the negative controls and the digest pin).

## User Setup Required

None - no external service configuration required.

## Next Phase Readiness

- The ledger and its single-group enforcement are complete. The focused `elf_loader_provenance` suite passes in 0.19 s.
- The full portable rerun remains deferred to the wave/phase boundary as planned, since Plan 26-05 has now landed the revision-8 pins.

---
*Phase: 26-elf-boot-profile-stub-ledger-and-consumer-lane*
*Completed: 2026-12-09*

## Self-Check: PASSED

- `tests/fixtures/sh4/elf_stub_literals.json`: FOUND
- `tests/test_elf_loader_metadata.py`: FOUND
- `26-02-SUMMARY.md`: FOUND
- commit `0215c6c` is an ancestor of HEAD: FOUND
- commit `ebb1e34` is an ancestor of HEAD: FOUND
