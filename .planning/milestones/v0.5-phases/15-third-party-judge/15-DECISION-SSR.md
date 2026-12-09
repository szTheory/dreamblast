# Phase 15 decision: SSR loads store the source unmasked

**Date:** 2026-12-01
**Decided by:** the orchestrator, under the standing authorization in `.planning/AUTONOMY.md` (automatic adoption of
evidence-backed recommendations within selected scope). Reversible by reverting the single Core commit and the literal
update that this decision produces. The owner may overturn it at any time.

## Trigger

The Phase 15 stop gate (`15-STOP-GATE.md`) found one disagreement: the two SSR load forms (`LDC Rm,SSR` and
`LDC.L @Rm+,SSR`). 46 of 48 forms agree with every admitted vector. The Core masked SSR on those two loads as the declared
model choice `ssr-masked-on-ldc` (Phase 12), on the reading that the manual does not say how reserved bits read back.

## Evidence (two independent readings of the same primary source)

Renesas SH-4 Software Manual, REJ09B0318-0600 Rev. 6.00 (printed footer "Rev. 6.00 Sep 13, 2006"):

- Section 9.50, p. 313: `LDCSR`: `SR=R[m]&0x700083F3`. `LDCSSR`: `SSR=R[m]` (no mask). p. 314: `LDCMSSR`: `SSR=Read_Long(R[m])` (no mask);
  the SR form of the same load carries the mask.
- Section 2.2.4, p. 14: SSR holds the SR contents saved at an exception or interrupt; nothing is said about SSR reserved bits or
  the value read back. p. 13: for SR, reserved bits "are always read as 0, and should only be written with 0".
- Section 9.79, p. 366: `RTE`: `SR=SSR` with no mask written in the operation. The Core keeps its existing restore behavior
  (RTE vectors agree today); this decision does not touch RTE.

The corpus stores the source unmasked in every admitted vector of both forms and differs from the Core in field `ssr` only.

## Decision

`LDC Rm,SSR` and `LDC.L @Rm+,SSR` store the loaded 32-bit value unchanged, as the operation text reads. The old declared model
choice is retired. What SSR reserved bits read back as on hardware remains unknown; this is stated as an unknown, not a claim.

## Consequences the executing plan must handle

- Write the manual-cited literals first (replace the `ssr-masked-on-ldc` literal and its tests), show them fail on the current Core, then
  change the Core, then rerun everything. Expectations come from the manual text above, not from the corpus.
- No exclusion rule is created, the pinned file and vector counts do not change, and no vector is withdrawn.
- Any ledger line or recorded literal that changes is updated through a recorded pin update in the same commit.
- Unchanged: public header, RTE, SPC, VBR, SR mask on SR loads, and every other form.
- The Core line count is reported against the 2,517 limit.
