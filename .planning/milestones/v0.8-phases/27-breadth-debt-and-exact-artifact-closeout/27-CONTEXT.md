# Phase 27: Breadth, Debt and Exact-Artifact Closeout - Context

**Gathered:** 2026-12-10
**Status:** Ready for planning

<domain>
## Phase Boundary

Close v0.8: confirm the canonical check carries all five loader suites at 78 = 56 + 22, settle the sanitizer/Linux budget from measurement, triage every carried debt item, then run the exact-artifact qualification and record a locally tagged milestone. Nothing is published.

</domain>

<decisions>
## Implementation Decisions

### Canonical breadth (VER-04)
- The inventory is already 78 = 56 + 22 as of Phase 26; Phase 27 verifies and records it rather than adding a sixth suite. — **Reversibility:** reversible — the count is re-derived from `tests/required-suites.json` and `CMakeLists.txt` by the existing `tier_contract` suite.
- The five loader suites are the four portable ones (`elf_loader_state`, `elf_loader_provenance`, `elf_loader_bound`, `elf_mutation_lane`) plus the local `elf_consumer_contract`; refusal rows, sweeps and mutants stay mechanically derived from the final `dbelf_reason` enum and case tables.

### Budgets (VER-07)
- Keep the 180 s sanitizer tests-stage bound if the measured addition fits the headroom; if it does not, present the measured cost to the owner before any bound change. — **Reversibility:** costly — the bound is a CI contract used by every configuration.
- Keep `CORE_LIMIT` 3150 in `tools/linux_portable.py` and include the four portable loader suites in the Linux portable run. — **Reversibility:** costly — the limit is a published budget in the Linux evidence.
- Run every check serially and in the background; do not take focus.

### Debt triage (QUAL-21)
- Triage every carried item (P18-WR-04, WR-08, WR-09, P19-IN-04, alias/`read_bus`, the Linux translated bound, public-text corrections) as fixed, deferred with a trigger and owner, or accepted; fix the public-text corrections before FINAL REF.
- Defer Phase 26 review item WR-05 (the SR/VBR/T boot fields are constant across profiles) with trigger "next public-API change or v0.9 planning" and owner project owner; do not change the public struct during closeout.
- Accept IN-02 (the malformed-mode assertion proves the consumer does not mutate the machine; the loader is a pure transform).

### Exact-artifact qualification and tag (QUAL-22, QUAL-23)
- FINAL REF is the final commit SHA; record the product-only identity pair, Core and loader freeze hashes, totals and bounds, inventory/rows/sweeps/mutants, per-configuration `check.json` and JUnit hashes, stage seconds, the timeout bound, consumer equality lines and the Linux record.
- Independent review, phase verification, integration audit and local archive all run; tag locally as annotated `v0.8`; nothing is published.

### Decided autonomously
- [Canonical breadth] Q: "Add a sixth suite or verify the existing 78?" → Selected: "Verify and record the existing 78 = 56 + 22" — re-derived by `tier_contract`, cheap to undo.
- [Tag] Q: "Tag name and form?" → Selected: "Annotated local tag `v0.8`, matching v0.2-v0.7" — a local tag is deletable and unpublished.
- [Evidence] Q: "Where do the exact-artifact records live?" → Selected: "The phase directory plus MILESTONES.md, as in prior closeouts" — planning artifacts, cheap to revise.

### Claude's Discretion
- Ordering of the debt items, the exact qualification record layout, and which background run cadence to use.

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- `scripts/check.sh` — the canonical tiered check (portable + local).
- `tools/verification.py` — stage bounds, `check.json` and evidence.
- `tools/linux_portable.py` — `CORE_LIMIT` 3150 and the Linux record.
- `tests/test_loader_bound.py` — p25-gate/tracer/final line records.
- `tests/test_scene_qualification.py` — `tier_contract` asserts 78/56/22.

### Established Patterns
- Every suite joins the inventory in one commit with the six coordinated edits and a `LEDGER_PINS` element.
- Evidence is recorded per configuration with `check.json` and JUnit hashes.
- Checks run serially and in the background.

### Integration Points
- STATE.md Deferred Items (the debt ledger), REQUIREMENTS.md traceability, ROADMAP phase 27.

</code_context>

<specifics>
## Specific Ideas
- Mirror the Phase 18 closeout evidence format (`18-HEADLESS-EVIDENCE.md`) for the exact-artifact record.

</specifics>

<deferred>
## Deferred Ideas
- Removing the constant boot fields (WR-05) — deferred with trigger and owner.
- Any published release, remote, or hosted CI work — out of scope; nothing is published.

</deferred>
