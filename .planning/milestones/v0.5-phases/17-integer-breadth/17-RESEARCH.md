---
phase: 17
phase_slug: integer-breadth
researched: 2026-12-03
status: recovery-synthesis
---

# Phase 17: Integer Breadth — Research

> **Research provenance:** This is a recovery synthesis from the audited Phase 15/16 artifacts, the current source and vector-judge code, and the completed Phase 17 CPU/ISA, vector-contract, and budget/security advisor findings. The designated researcher handoff did not produce an artifact after two bounded attempts. This note does not claim a fresh survey or a live decoder census. Run and record that census as a hard gate before B1.

<user_constraints>
## User Constraints (from CONTEXT.md)

### Locked Decisions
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

### Deferred Ideas (OUT OF SCOPE)
- The GCC C-program runner, public limitations cleanup, Linux container qualification, throughput A/B and milestone closeout remain Phase 18.
- Exception entry and return, status-register loads, register-bank transitions and broader system-profile behavior remain outside this phase's supported program profile.
- No new corpus, third-party source or binary redistribution.
</user_constraints>

<phase_requirements>
## Phase Requirements

| ID | Description | Research support |
|---|---|---|
| INT-01 | Execute remaining integer forms only in admitting profiles, judged when usable vectors exist; earlier profile refusals remain. | Current decode/profile structure and vector lane support staged family admission; a live 109-form census and per-profile refusal controls are still required. |
| INT-02 | For forms with wrong or absent vectors, use prewritten manual-cited expected values or tested unsupported stops; cache/MMU forms stop unsupported. | Keep a written evidence-route inventory and use the SH7750 manual operation sections for independent expectations; do not infer expected behavior from Core output. |
| INT-03 | Count admitted vectors, exclusions by rule, and unsupported forms; describe agreement as emulator-subset agreement, not hardware accuracy. | Extend the existing vector ledger and its pin; report unjudged forms separately and fail if any candidate is omitted. |
</phase_requirements>

## Findings

### Existing implementation and useful patterns

- `src/db_cpu.c` owns the decoder rows, profile masks, per-instance decode index and instruction switch. Prefer one disjoint row per form and preserve refusal-before-mutation and instruction commit ordering. Only add machine state in `src/db_internal.h`/`src/dreamblast.c` when the form actually needs it.
- `tests/vector_judge.c` already compares machine state and ordered memory records, but its effective-data-address classifier currently models one data access. It also selects the scene machine when that machine decodes a word and otherwise falls back to the program profile. Its coverage census is consequently a union view, not proof that earlier profiles still refuse the new forms.
- `tools/vectors.py`, `tests/test_vectors.py`, and the ignored `build-vectors/` corpus provide bounded hash-pinned fetch, offline verification, judgment, coverage accounting and synthetic rejection controls. Fetch is the only network path. Do not run fetch from verification or put downloaded vector records in Git.
- Register each added suite/control with CMake, `tests/required-suites.json`, expected tier sets, the public suite inventory, the control ledger and an appended ledger pin in the same registration change. Release and sanitizer checks share compiled-guest state and must run serially.

### Batch risks and evidence routing

1. **B1 calls and memory (17 forms):** prioritize displacement, indexed, predecrement and postincrement addressing. Lock effective addresses, access widths, update timing, alias boundaries, ordered bus records and failure postconditions. This is the required first end-to-end batch and the best place to prove the new access comparator.
2. **B2 compare/T (12) and B3 ALU (17):** pin T/Q/M and signedness behavior with independent initial states. For branches, preserve slot rejection and PR/target capture ordering; do not count a vector pass as an illegal-slot or profile-refusal control.
3. **B4 shifts (12) and B5 multiply (7):** cover count-zero and sign/width boundaries and record every changed flag/register. Before continuing to the tail, measure actual Core growth for B1–B5 plus test-facing Core additions.
4. **B6 MAC (8):** the existing single-access classifier is insufficient if a candidate produces multiple accesses. Compare every access in order and add wrong-address, width, value, write and order controls before judging those forms; otherwise use the explicitly permitted unsupported route.
5. **B7 GBR (14), B8 transfers (13), B9 hints/hard cases (9):** keep the exact profile allowlist visible. `PREF` is only a RAM no-op and must refuse store-queue addresses. Use the locked unsupported inventory for privileged/cache/MMU forms unless a prewritten manual oracle was specifically selected.

These counts reconcile the pre-Phase-16 107-form inventory with two deferred forms. Before any Core edit, enumerate live decoder rows and vector patterns, compare every candidate and evidence route to the 109-entry list, and stop on any discrepancy. The current lane has 63 registered patterns (48 earlier forms plus 15 from Phase 16), 21,041 admitted records and 10,459 excluded records; these totals are emulator-corpus evidence, not hardware qualification. The candidate totals and compiler-use counts do not establish that a guest can execute a form.

### Authoritative source and boundaries

Use the [Renesas SH7750/SH7750S/SH7750R Hardware Manual, Rev. 7.02](https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware) as the primary instruction source. It is the official R01UH0456EJ0702 manual; its register-programming section documents mode-dependent bank access. Cite the exact instruction-operation pages for each oracle, with the expected values written before implementation. Do not generalize manual-specified behavior into claims about all Dreamcast hardware.

The project’s existing implementation stack is portable C17, CMake and Python-based verification with pinned local SH-4 tools; no new runtime dependency is indicated. Corpus generator lineage remains uncertain, so repository licensing or local availability does not authorize corpus redistribution. No new external test data or binaries are needed for this phase.

## Validation Architecture

- **Before B1:** run a fresh decoder/pattern census over the live Core and manifest; save the exact 109-form mapping, profile and evidence route, with the nine family counts. Stop before implementation if it differs. Record initial Core lines and the B1–B5 projection with the 50-line Phase 18 reserve.
- **For each vector-backed form:** judge fetch state and every ordered memory access; require admitted + excluded = file total, no unused exclusion rules and zero unjudged candidates. Exclusion predicates must depend only on vector input and cite an independent rule. Add direct program-profile refusal controls alongside scene/diagnostic controls.
- **For non-vector forms:** write manual-derived expected results before code or assert the tested unsupported stop; include boundary and no-partial-mutation controls. For multi-access forms, first land comparator support and synthetic negatives for wrong address, width, value, write and order.
- **At each batch:** run the targeted portable/vector controls before moving forward. Keep the vector suite offline after the pinned corpus is available. Recompute Core line count and projected remaining-family growth after B1; retain the 2,467 tripwire, 2,517 hard stop and 50-line closeout reserve.
- **At phase close:** run required Release and sanitizer canonical checks serially, independent review and phase verification. Report admitted, excluded-by-rule, unsupported and unjudged separately, and label vector results as agreement with the admitted emulator-generated subset.

## Unresolved gates

- The 109-form live decoder/pattern census has not been performed in this recovery note; it is a hard stop before B1.
- Exact manual pages and prewritten values must be attached to every manual-oracle form before implementation.
- The realized Core growth per form is unknown. Measure B1; do not use static estimates to silently drop vector-backed tail forms.

