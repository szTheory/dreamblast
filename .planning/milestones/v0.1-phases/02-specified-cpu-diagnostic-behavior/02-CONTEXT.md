# Phase 2 context

Autonomous single-pass discussion, based on selected CPU-01/02/03 and Phase1 evidence.

## Boundary and decisions

- D-01: Keep the same deterministic public core and explicit diagnostic window.
- D-02: Add only specified ADD-immediate, byte/word stores, byte/word/long loads,
  unsigned byte/word extension, BRA and JMP encodings needed by original cases.
- D-03: Budget remains retired instructions with zero overshoot. Pending branch
  target/slot state must survive calls. Stop can occur between branch and slot.
- D-04: Faults are diagnostic stop reasons, not full SH-4 exception entry. Preserve
  the faulting instruction and pending branch state; reject a branch in its slot.
- D-05: Original literals have independent register/memory expectations and rights
  records; no imported vectors, FPU approximation or new dependency.
- D-06: Reuse scripts/check.sh and prior tests; extend required suite inventory.
  Profile remains experimental and truthful; broader console work is deferred.

All are reversible implementation choices within accepted scope; no new material
owner choice. Read .planning/LESSONS.md: reuse evidence, write concise artifacts,
validate MVP goal before execution, bound review refresh to concrete changes.
