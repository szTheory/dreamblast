# Phase 17: Integer Breadth - Discussion Log

> **Audit trail only.** Do not use as input to planning, research, or execution agents.
> Decisions are captured in 17-CONTEXT.md — this log preserves the alternatives considered.

**Date:** 2026-12-03
**Phase:** 17-integer-breadth
**Areas discussed:** candidate inventory and batch order, evidence and profile boundaries, Core line budget, vector data provenance

---

The discussion ran in automatic mode under the standing authorization in `.planning/AUTONOMY.md` to adopt coherent recommendations within the selected v0.5 scope. CPU/ISA, vector-evidence, and budget/security advisors reviewed independent questions. These selections are orchestrator recommendations adopted for planning, not direct owner quotations. The owner-set requirements and hard line cap are identified separately in 17-CONTEXT.md.

## Candidate inventory and batch order

| Option | Description | Selected |
|--------|-------------|----------|
| Family batches, B1 calls/memory first | Prioritizes memory shapes and full access evidence, then compare, ALU, shifts, multiply, and the tail | ✓ |
| Calls and compare first | Prioritizes a higher early `-Os` static form count, with fewer memory shapes | |
| Greedy per-form ordering | Maximizes early static compiler coverage but mixes families | |

**User's choice:** Automatic selection of the recommended B1-first family order, under the project authorization above.
**Notes:** Reconcile the research table's pre-Phase-16 107 count with the two deferred Phase 16 forms. The candidate total is 109: B1 has 17 and B2 has 12; freeze the exact list against the live decoder before any implementation.

---

## Evidence routes and profile boundary

| Option | Description | Selected |
|--------|-------------|----------|
| Admit in the program profile only; judge usable vectors with every ordered access; use prewritten manual values or tested unsupported stops for the rest | Preserves earlier profile refusals and makes every candidate's evidence route explicit | ✓ |
| Implement first and choose evidence after observing Core output | Faster initially but risks circular expected results or forms disappearing from counts | |
| Admit forms in diagnostic and scene profiles too | Broadens settled compatibility behavior and invalidates refusal evidence | |

**User's choice:** Automatic selection of the scoped evidence route and program-profile-only admission.
**Notes:** GBR forms are included. DBR, register-bank, SGR, `TRAPA`, `RTE` and status-register forms remain unsupported in the program profile. `MAC.L`, `MAC.W` and `SLEEP` use tested stops unless an independent oracle is established before code; `PREF` uses a manual-cited RAM no-op and store-queue refusal. The five cache/MMU stops are already owner-selected. The existing vector judge's single-access classifier and profile selection need explicit attention; vector coverage is not a substitute for direct refusal controls.

---

## Core line budget

| Option | Description | Selected |
|--------|-------------|----------|
| Reserve 50 lines for Phase 18, set a 2,467 Phase 17 tripwire, and project from B1's measured growth | Preserves the 2,517 owner-set hard cap and leaves room for closeout fixes | ✓ |
| Pool all remaining lines through the 2,517 hard cap | Maximizes Phase 17 breadth but may leave no room for Phase 18 fixes | |
| Stop after B1–B5 regardless of measured growth | Leaves more room but discards tail forms without evidence of a budget problem | |

**User's choice:** Automatic selection of the rolling measurement gate and 50-line reserve under the project authorization.
**Notes:** The four budgeted source/header files total 1,770 lines now. The 2,467 value is a planning tripwire; 2,517 remains the hard stop. If measured growth forces removal of further vector-backed families, stop for an owner decision.

---

## Vector data provenance

| Option | Description | Selected |
|--------|-------------|----------|
| Reuse the existing hash-pinned corpus in the ignored directory; commit only project-authored metadata | Keeps verification offline and the external data out of the repository | ✓ |
| Add or redistribute a new vector corpus | Requires new rights and scope decisions | |

**User's choice:** Carry forward the existing owner decision: hash-pinned fetch only, no vector data committed or redistributed.
**Notes:** The corpus generator lineage remains unresolved. No claim about corpus licensing or redistribution rights is added by this phase discussion.

---

## Adversarial pass

- The research table is stale by two forms. The phase plan must census the current decoder and reconcile to 109 before writing any Core code.
- The vector runner's scene/program union and one-access classifier can make a pass appear broader than it is. Add direct old-profile refusal controls and complete ordered-access checks before judging applicable forms.
- The research high estimate exceeds the 697-line Phase 17 allowance after the Phase 18 reserve. Do not treat compiler-use counts or line estimates as qualification; measure B1 and pause before removing vector-backed families.
- Pinned hashes and a repository license do not resolve corpus generator lineage or authorize redistribution. Keep fetched data out of commits and public releases.

## The agent's Discretion

- Plan splitting and private helper/test organization, within the batch order and explicit evidence, profile, rights and line-budget gates.

## Deferred Ideas

- Phase 18's GCC test-program runner, Linux qualification, throughput comparison, public-debt cleanup and local closeout.
- New corpus acquisition, exception/system-profile expansion, or any changes beyond the 2,517-line hard stop.
