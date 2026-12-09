# Phase 2 bounded research

2026-11-09. Current primary manufacturer source independently opened by the
orchestrator: [SH-4 Software Manual Rev.6](https://www.renesas.com/ja/document/mas/sh-4).
No third-party implementation or vectors copied. Phase1 supplies C/build/API and
mapping evidence; do not repeat its broad research.

## Selected instruction evidence

- Section9.1 ADD: 7nii immediate encoding, sign-extended immediate, modular32-bit sum.
- Section9.57 MOV (printed9-113/114): stores2nm0/1/2 write low8/16/32bits;
  loads6nm0/1 sign-extend byte/word, 6nm2 copies32bits.
- Section9.24 EXTU (printed9-48): 6nmC/D select low8/16bits with zero extension.
- Section9.7 BRA (printed9-22): Axxx sign-extends12-bit displacement and branches
  to instruction-PC+4+disp*2 after executing the next instruction.
- Section9.48 JMP (printed9-97): 4m2B targets Rm after the next instruction.
- A branch in a delay slot is illegal. This diagnostic reports a distinct slot
  stop without implementing architectural exception registers or handlers.

## Implementation recommendation

Use unsigned fixed-width arithmetic, explicit sign extension, byte-wise RAM access,
width alignment and complete containment preflight. Snapshot gains pending-branch
and target fields; successful load clears them. Decode and validate a slot before
mutating state. A retired slot consumes the saved target and clears pending state.
A fault consumes no instruction and retains continuation. Budget0 cannot consume
pending state. These are bounded diagnostic API rules, not cycle timing or full
exception qualification. Undefined/unimplemented encodings remain explicit stops.

## Validation Architecture

Keep existing guest_semantics/api_contract. Add cpu_diagnostics with independent
literal expectations: signed/unsigned8/16 and32-bit load/store, overflow and negative
immediates, neighboring-byte preservation, split-vs-whole BRA/JMP including zero
budget between branch and slot, backwards branch and fixed-budget loop, slot fault
continuation, unsupported FPU, misaligned/out-of-window accesses with no mutation.
Use CTest timeout20s and canonical suite inventory. Add original case provenance
and exact source/encoding digests; no external runtime or fixture rights inferred.

## Resolved scope

No unresolved prerequisite remains. Exact silicon/reset, full exception state,
MMU/cache/FPU and device scheduling are explicitly outside this diagnostic scope.
