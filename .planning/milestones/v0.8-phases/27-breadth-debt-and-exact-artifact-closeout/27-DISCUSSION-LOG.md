# Phase 27: Breadth, Debt and Exact-Artifact Closeout - Discussion Log

> **Audit trail only.** Do not use as input to planning, research, or execution agents.
> Decisions are captured in CONTEXT.md — this log preserves the alternatives considered.

**Date:** 2026-12-10
**Phase:** 27-breadth-debt-and-exact-artifact-closeout
**Areas discussed:** Canonical breadth, Budgets, Debt triage, Exact-artifact qualification and tag

---

## Canonical breadth

| Option | Description | Selected |
|--------|-------------|----------|
| Verify and record the existing 78 = 56 + 22 | Phase 26 already registered `elf_consumer_contract` and completed the inventory | ✓ |
| Add a sixth loader suite | Would change the inventory and the ledger pin again | |
| Leave the inventory implicit | No machine-checked evidence for VER-04 | |

**User's choice:** Decided autonomously (reversible technical).
**Notes:** `tests/required-suites.json` reads 78 required / 56 portable / 22 local; `tier_contract` re-derives the count.

---

## Budgets

| Option | Description | Selected |
|--------|-------------|----------|
| Keep 180 s if the measurement fits; otherwise present the cost first | VER-07's own rule | ✓ |
| Raise the bound pre-emptively | Changes a CI contract without measurement | |
| Drop the sanitizer tests stage | Removes a qualification lane | |

**User's choice:** Follow VER-07: measure, keep if it fits, escalate otherwise.
**Notes:** `CORE_LIMIT` 3150 stays; the Linux portable run includes the four portable loader suites; all runs serial and background.

---

## Debt triage

| Option | Description | Selected |
|--------|-------------|----------|
| Fix / defer-with-trigger / accept each item, including WR-05 | QUAL-21's allowed outcomes; keeps the debt ledger honest | ✓ |
| Fix everything now | Turns closeout into an open-ended refactor | |
| Carry the items untriaged into the next milestone | Fails QUAL-21 | |

**User's choice:** Triage each item; defer WR-05 with a trigger and owner; accept IN-02.
**Notes:** Public-text corrections are fixed before FINAL REF.

---

## Exact-artifact qualification and tag

| Option | Description | Selected |
|--------|-------------|----------|
| Record FINAL REF and the full evidence set, tag locally as v0.8 | Matches QUAL-22/QUAL-23 and prior closeouts | ✓ |
| Tag and publish | Out of scope: nothing is published | |
| Record evidence without a tag | Misses the local archive requirement | |

**User's choice:** Record the full exact-artifact set; annotated local tag `v0.8`; nothing published.
**Notes:** Mirror the Phase 18 evidence format.

---

## Claude's Discretion

- Ordering of the debt items, the exact qualification record layout, and the background run cadence.

## Deferred Ideas

- Removing the constant boot fields (WR-05) — deferred with trigger and owner.
- Any published release, remote, or hosted CI work — out of scope.

---

## Decided autonomously

[auto] [Canonical breadth] — Q: "Add a sixth suite or verify the existing 78?" → Selected: "Verify and record the existing 78 = 56 + 22" (reversible technical — decided autonomously: the count is re-derived by tier_contract)
[auto] [Tag] — Q: "Tag name and form?" → Selected: "Annotated local tag v0.8" (reversible technical — decided autonomously: a local tag is deletable and unpublished)
[auto] [Evidence] — Q: "Where do the exact-artifact records live?" → Selected: "The phase directory plus MILESTONES.md" (reversible technical — decided autonomously: planning artifacts, cheap to revise)
