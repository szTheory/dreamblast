# Phase 17: Integer Breadth - Context

**Gathered:** 2026-12-03
**Status:** Ready for planning

<domain>
## Phase Boundary

Add counted, bounded integer-instruction support to the Phase 16 program profile. Freeze the remaining candidate forms from the live decoder before the first batch; each candidate must have an explicit evidence route: judged vectors, a prewritten manual oracle, or a tested unsupported stop. Preserve diagnostic and scene profile refusals. Report admitted, excluded-by-rule, and unsupported counts without describing emulator-generated agreement as hardware accuracy. Requirements: INT-01, INT-02, INT-03.

The current research inventory reconciles to **109** Phase 17 candidates: the 107-form table plus Phase 16's two deferred forms (`MOV.B @(disp,Rm),R0` in B1 and `CMP/PZ` in B2). The table's original 107 count is pre-Phase-16; a fresh decoder/pattern census is a hard pre-batch check. If it does not produce the reconciled list, stop before implementation and resolve the mismatch.

</domain>

<decisions>
## Implementation Decisions

Within the owner-selected v0.5 scope, recommendations below were adopted under the standing authorization in `.planning/AUTONOMY.md`. The 2,517-line hard cap, hash-pinned fetch-only vector use, no committed corpus data, and unsupported cache/MMU stops are recorded owner decisions; other phase-specific choices below are adopted recommendations, not owner quotations.

### Candidate forms and order
- **D-01:** Freeze the 109 candidates against the real decode table and vector manifest before the first batch. Use family batches B1 through B9 from `.planning/research/V05-PHASE17-18.md` §1. Include the two deferred forms above; the resulting counts are B1 17, B2 12, B3 17, B4 12, B5 7, B6 8, B7 14, B8 13, B9 9. B1–B5 therefore contain 65 candidates. Do not use the stale 107-form total.
- **D-02:** Use B1 calls and memory first, then compare/T, ALU, shifts, multiply, MAC moves, GBR, other transfers, and hints/hard cases. This yields early coverage of indexed, displacement, post-increment and pre-decrement memory accesses and keeps each family reviewable. GCC form-use counts are static upper bounds, not demonstrated guest passes.
- **D-03:** New forms are admitted only in the Phase 16 program profile. Diagnostic and scene profiles keep their current behavior and refusals. Add direct profile-refusal controls; the vector judge's scene/program selection and union coverage do not replace those controls.

### Evidence and unsupported behavior
- **D-04:** For every candidate, use usable vectors with all fetches and every ordered memory access checked. Exclusions must be input-based, independently cited, and counted. For a form with absent or unreliable vectors, write manual-cited expected values before implementation or give it an explicit tested unsupported stop. Keep admitted, excluded, unsupported and unjudged outcomes distinct in the report; no form may disappear from the inventory.
- **D-05:** Before adding any multi-access form, make the vector judge model and compare every effective access in order, with negative controls for wrong address, width, value, write and order. The current unaligned-data classifier models a single access and is insufficient for a multi-access form.
- **D-06:** Admit the GBR forms. Keep DBR, register-bank and SGR moves, `TRAPA`, `RTE`, and status-register loads unsupported in the program profile, with explicit refusal evidence. `MAC.L`, `MAC.W`, and `SLEEP` use tested unsupported stops unless a reliable, independently sourced oracle is established before their code. `PREF` is a manual-cited no-op for RAM and refuses store-queue addresses; write its expected values first. The owner-selected `LDTLB`, `MOVCA.L`, `OCBI`, `OCBP`, and `OCBWB` remain tested unsupported stops.
- **D-07:** New branch forms keep correct delay-slot refusal and commit ordering. In particular, calls set PR before executing the slot; returns capture their target before the slot. Vectors alone do not prove profile refusals or illegal-slot behavior.

### Core budget and stop gates
- **D-08:** The current `src/` plus `include/` total is 1,770 lines. Preserve the owner-set 2,517-line hard stop and never compress code to fit. Reserve 50 lines for Phase 18 fixes, giving Phase 17 a 2,467-line tripwire. Measure B1's actual Core growth, then project the remaining families using that measured density plus helpers and test-facing Core files.
- **D-09:** First test the projection for B1–B5 plus the 50-line reserve. If that cannot fit, stop and report. Before the 2,467 tripwire, cut the already-agreed unsupported/no-vector hard cases in the research order. Do not silently turn additional vector-backed families into unsupported stops: if the measured projection says the tail cannot fit, pause for the owner to decide the scope tradeoff. At 2,517, stop implementation.
- **D-10:** Reuse only the existing hash-pinned corpus in the ignored vector directory. Fetch only through the bounded, hash-checking fetch path; verification must not fetch. Commit project-authored metadata and expected results only, never downloaded vectors, program source or binaries. The recorded corpus-lineage uncertainty does not authorize redistribution.

### The agent's Discretion
- Plan slicing, private helpers and test fixture organization may follow existing project patterns as long as batches stay in order, each family's evidence gate is complete before the next family, and all listed profile, evidence, rights and line-budget rules hold.

</decisions>

<canonical_refs>
## Canonical References

**Downstream agents MUST read these before planning or implementing.**

### Scope and owner direction
- `.planning/ROADMAP.md` §Phase 17 — phase goal, success criteria and hard gate.
- `.planning/REQUIREMENTS.md` §Integer breadth — INT-01 through INT-03.
- `.planning/AUTONOMY.md` — automatic adoption boundary, useful evidence, review and cost preferences.
- `.planning/research/V05-GAME-PLAN.md` §Owner decisions and §Phase 17 — milestone-level decisions and recommended sequence.
- `.planning/research/V05-PHASE17-18.md` §§1–2 — candidate list, batch estimates, evidence routes and line-budget gates; reconcile its pre-Phase-16 counts as recorded above.

### CPU and evidence
- `.planning/phases/15-third-party-judge/15-CONTEXT.md` — vector semantics, exclusion rules, coverage and lane contracts.
- `.planning/phases/15-third-party-judge/15-STOP-GATE.md` — corpus provenance, rights limits and unresolved generator lineage.
- `.planning/phases/16-first-outside-program/16-CONTEXT.md` — current program profile, two deferred forms, branch ordering and boundaries.
- `.planning/research/NEXT5-DIFFERENTIAL-CPU.md` — corpus defects and differential-emulator limits.
- `src/db_cpu.c` and `src/db_internal.h` — current decode rows, per-instance profile index, instruction dispatch and machine state.
- `tests/vector_judge.c`, `tests/test_vectors.py`, `tools/vectors.py`, and `tests/fixtures/sh4/vector_ledger.json` — judge, coverage, fetch bounds, corpus accounting and current lane evidence.
- Renesas SH7750 Hardware Manual R01UH0456EJ0702 Rev. 7.02 — cite the exact instruction-operation or exception section for every authored oracle; public source: https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware.

</canonical_refs>

<code_context>
## Existing Code Insights

### Reusable Assets
- `src/db_cpu.c` owns the row table, profile masks, one-byte per-instance decode index and instruction switch.
- `tests/vector_judge.c` already compares instruction state and ordered memory records, and selects a scene or program machine for a word; its current access classifier is single-access and needs extension before any multi-access form.
- `tools/vectors.py` and `tests/test_vectors.py` provide pinned fetch/verify/judge paths, coverage checks and synthetic reject controls.

### Established Patterns
- Add one disjoint decode row per form and preserve refusal-before-mutation and instruction commit ordering.
- Write manual-derived values before implementation; vector exclusions are input predicates with manual citations, never predicates on Core results.
- Each suite/control change updates CMake, tier inventories, expected sets, public inventory text, required-control ledger and its appended pin in one registration commit.
- Release and sanitizer full checks run serially because they share compiled-guest state; no automatic network fetch occurs during checks.

### Integration Points
- New decode rows and semantics touch `src/db_cpu.c`; only genuinely required state touches `src/db_internal.h` and `src/dreamblast.c`.
- Form classification, ordered-access checking, vectors, unsupported counts and per-profile refusals connect through `tests/vector_judge.c`, vector metadata, suite registration and the control ledger.
- Any Core change invalidates the affected vector evidence; keep evidence tied to the current source identity.

</code_context>

<specifics>
## Specific Ideas

- B1 first is preferred over calls-plus-compare or greedy form ordering because it puts broad memory semantics and the required memory-access evidence in front.
- A form-use count from the pinned cross-compiler is a prioritization signal only. It does not count as execution, compatibility, or hardware accuracy.
- Keep `PREF` behavior narrowly scoped to program-profile RAM and refusal of store-queue addresses; do not add store-queue emulation here.

</specifics>

<deferred>
## Deferred Ideas

- The GCC C-program runner, public limitations cleanup, Linux container qualification, throughput A/B and milestone closeout remain Phase 18.
- Exception entry and return, status-register loads, register-bank transitions and broader system-profile behavior remain outside this phase's supported program profile.
- No new corpus, third-party source or binary redistribution.

</deferred>

---

*Phase: 17-Integer Breadth*
*Context gathered: 2026-12-03*
