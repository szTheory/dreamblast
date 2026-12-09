# Phase6 implementation research

Use the three focused PHASE6-* decision artifacts and canonical source corrections,
not older superseded Maple flags. Sources are pinned upstreamKOS and manufacturer
manual references. ZeroTL-only deliberately avoids a remaining address discrepancy;
the exact supported manufacturer filter-through/fastattack tuple is in AICAdecision.
No broad research phase is needed. Investigate only a concrete ambiguous rule that
changes this narrow implementation or independent tests.

## Validation Architecture
Actual original guest uses Maplepacket→guestbranch→VRAM and AICA RAM/regs→rawPCM.
Verify independent packetbytes, pixelvalues and signed16sample vectors, half-open
loop/one-shot edges, orderedreplay and instance/reset/refusal boundaries. Rawinput
submission/CPU/sample/snapshot units remain separate. Add requirednative device
and provenance tests with meaningful wrong/missing/tampered controls. Retain
currentcanonical localRelease and isolatedDebugASanUB coverage includingoldscene/
installedconsumer; nohumanUAT for thisheadlessphase. Currentbaseline9suitespassed.

Small private modules can permit disjoint Maple/AICA ownership with frozen internal
interfaces. Avoid dynamically pluggable devices or new dependencies. Newactual
core/module/header inputs must enter source/config identity and requiredchecksource
hashing. Keep prior scene fixturebytes/oracles/pins intact when onlyAPIpolicy moves.
