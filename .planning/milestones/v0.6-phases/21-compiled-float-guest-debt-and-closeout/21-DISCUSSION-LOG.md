# Phase 21: Compiled Float Guest, Debt and Closeout - Discussion Log

Autonomous smart discuss, 2026-12-05. Three specialist reports (guest widening and controls, debt and Linux, closeout shape and outside-program search) were synthesized; coherent recommendations were adopted within the selected scope per the owner's standing policy. No question required an owner answer.

## Decided autonomously

[auto] [Plans] — Q: "Linux image network scope?" → Selected: "Local ubuntu:24.04, no pull; record unavailable if network is needed" (reversible: a run choice)
[auto] [Tooling] — Q: "Rename tier names?" → Selected: "Document mapping, no rename" (reversible: avoids a multi-file rename)
[auto] [Tests] — Q: "Where do new controls live?" → Selected: "New files and appended ledger entries" (reversible: renamable)
[auto] [Docs] — Q: "Where is evidence documented?" → Selected: "docs/verification.md and docs/compiled-guest.md sections" (reversible: prose)
[auto] [Delivery] — Q: "Agent sequencing?" → Selected: "One executor, sequential, background runs" (reversible: policy)

## Adopted recommendations (hard-to-reverse, recorded with their reversibility in CONTEXT.md)

- Six-plan order with Linux run and debt triage first; Core frozen after plan 2.
- Pinned flags with per-guest FLOAT_FLAGS, volatile-only operands, explicit FPSCR phases, disassembly-proven form coverage, model-derived expected values.
- QUAL-15 dispositions: fix cheap, accept WR-06/07/IN-02, defer WR-04/08/09/IN-01 with owner and trigger; add two suites to the required inventory.
- GUEST-03: record "none found, bounded, not exhaustive".

## Alternatives considered

- Admit a KOS or template program: rejected, needs KOS/Holly/disc outside scope.
- Rename the tier key: rejected, touches many pinned readers for no behavior change.
- Widen the earlier network approval for an image rebuild: rejected, it is a prior-session grant.
