# Phase 20: Float Breadth and Judge - Discussion Log

> Audit trail only. Not read by downstream agents.

**Date:** 2026-12-05
**Phase:** 20-float-breadth-and-judge
**Mode:** autonomous smart discuss under the owner's standing fan-out and recommendation policy

## Specialist lenses (read-only)

| Lens | Question | Outcome |
|------|----------|---------|
| SH-4 FPU numerics | Behavior, encodings, FD entry state, NaN, FTRC, flush rule for the 13 forms | Recommendations adopted; manual claims were recalled, not re-read, so the plan 1 gate re-reads the manual before pinning. FTRC of NaN and qNaN payloads are unknown and ledgered. |
| Verification and mutation | Judging, ledger, independent oracles, mutant lane, determinism | Adopted: shared anchor helper, own named groups, baseline control, 1-ulp control, seeded boundary sweep, no host float. |
| Delivery and Core budget | Batch order, line projection, FD hook, API impact, failure modes | Adopted: A (FD, compare, convert, move) then B (FDIV, FSQRT) then C (FMAC); about 2,815 lines projected, estimate only. |
| Adversarial | Likely failure modes | Folded into the decisions: open flush rule, vacuous tests, shared-oracle blindness, scope creep, stale pins. |

## Questions asked of the owner

None. Every decision falls within the selected milestone scope and AUTONOMY.md authority. The FD exception is a one-way guest-visible contract; it follows the roadmap's own criterion, so it is recorded with its reversibility rather than asked.

## Decided autonomously

[auto] [Delivery] — Q: "plan count and order" → Selected: "about 10 plans, batches A, B, C" (reversible technical — decided autonomously: plan split is easily changed)
[auto] [Delivery] — Q: "FD check location" → Selected: "once at the FPU decode arm" (reversible technical — decided autonomously: moving one check)
[auto] [Verification] — Q: "mutant anchor storage" → Selected: "pin tests and required-controls ledger" (reversible technical — decided autonomously: test metadata only)
[auto] [Verification] — Q: "oracle sweep inputs" → Selected: "boundaries plus fixed seed" (reversible technical — decided autonomously: test data only)

## Deferred

PR=1, FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS, enable bits (not in v0.6); compiled guest use (Phase 21).
