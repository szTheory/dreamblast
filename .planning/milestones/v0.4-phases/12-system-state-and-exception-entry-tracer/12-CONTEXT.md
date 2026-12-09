# Phase 12: System State and Exception Entry Tracer - Context

**Gathered:** 2026-11-23
**Status:** Ready for planning

<domain>
## Phase Boundary

SYS-01 through SYS-04: manual-cited SH-4 system state (SR, SSR, SPC, VBR via LDC/STC;
SGR via STC only), TRAPA general-exception entry at VBR+0x100, RTE with delay slot,
and a P4 window limited to EXPEVT/INTEVT/TRA. Existing delayed-branch, budget,
fault, reset and two-instance behavior stays unchanged. No timer, no interrupt
acceptance, no FPU/MMU/cache/Holly, no SLEEP. Hard gate: if sourced entry needs
FPU/MMU/cache/Holly/ASIC, stop for owner rescoping.

Source of the choices below: `.planning/research/V04-GAME-PLAN.md` (upstream fan-out
over SH-4 CPU, native API, QA/oracle, security, performance, delivery lenses plus an
adversarial pass) and the owner's standing policy in AUTONOMY.md to adopt coherent
recommendations within selected scope. Labels: [OBS] observed, [INF] inferred, [UNK] unknown.
</domain>

<decisions>
## Implementation Decisions

### Profile, API and identity
- **D-12-01:** Extend `dreamcast-direct-load-scene` additively and dormant: every new
  opcode and P4 kind is gated on the scene profile; the diagnostic profile is unchanged
  (new encodings join its existing `UNSUPPORTED_OPCODE` refusal list). — **Reversibility:** costly — the scene id is pinned in fixtures, native hosts, consumers and manifests; a new profile id means about ten pinned-id edits.
- **D-12-02:** Keep API revision 5: no new public type, enum, stop code, snapshot field
  or function. `unsupported`/limit strings may gain tokens. Bump to 6 only if a later
  decision forces a public-surface change, which then needs the ~15-file literal sweep. — **Reversibility:** costly — revision literals are hard-coded in about 15 files and pin installed/native evidence.
- **D-12-03:** `db_read_memory` keeps refusing P4; guests observe EXPEVT/INTEVT/TRA by
  loading them and storing to RAM. `db_snapshot` gains no SR/VBR fields. — **Reversibility:** costly — a snapshot field changes a public struct and the revision.
- **D-12-04:** The first Phase 12 commit is a dormant-equivalence suite: run every existing
  scene program and compare to recorded exact state, before any Core change.

### Opcode and register set
- **D-12-05:** In scope: LDC Rm,{SR,SSR,SPC,VBR}; LDC.L @Rm+,same; STC {SR,SSR,SPC,VBR,SGR},Rn;
  STC.L same,@-Rn (SGR STC.L 4n32); RTE (0x002B); TRAPA #imm (0xC3ii); P4 EXPEVT/INTEVT/TRA.
  Also `MOV.L @Rm+,Rn` (0x6nm6) as a named addition, because handler epilogues need it and
  it is absent today. Each form cites its SH7750 manual Table 7.8 row.
- **D-12-06:** SGR is STC-only; any SGR-load encoding is an explicit unsupported stop.
  GBR, DBR, Rn_BANK forms and SLEEP stay unsupported stops (compiled C and the oracle avoid them).
  Every neighbour encoding (4mFA, 4m8E-4mFE, 4m3A, 0nFA and similar) has its own negative
  test so mask-decode collisions are caught.
- **D-12-07:** Literals come from the manual, never from compiler or assembler output.
  Encodings are additionally cross-assembled with local `sh-elf-as` in the local tier only.

### SR model and exception entry
- **D-12-08:** SR stores bits 0x700083F3 (MD, RB, BL, FD, M, Q, IMASK, S, T); `state.t` stays
  the single source of truth for T; inert bits are preserved so `stc sr / or / ldc sr` round-trips.
  An LDC that would write MD=0 is a refusal (user mode and privilege checks are unmodelled).
  — **Reversibility:** costly — SR layout is observable through every guest oracle written against it.
- **D-12-09:** Initial direct-load SR is MD=1, RB=0, BL=0, IMASK=0xF (declared, not the
  0x700000F0 reset value, which has BL=1). EXPEVT, INTEVT, TRA reset to 0.
- **D-12-10:** TRAPA is a completion-type exception: SPC=PC+2, TRA=imm<<2, EXPEVT=0x160, SSR=SR,
  SGR=R15, MD=RB=BL=1 with R0-R7 bank swap, PC=VBR+0x100. It retires and counts one. Entry
  consumes no extra budget. TRAPA with BL=1 is an `UNSUPPORTED_OPCODE` stop documented as
  "manual reset transition not modelled". TRAPA, LDC Rm,SR, LDC.L @Rm+,SR and RTE in a delay
  slot keep `DB_STOP_ILLEGAL_SLOT` (no architectural 0x1A0 conversion in v0.4).
- **D-12-11:** RTE restores SR from SSR and swaps the register bank at RTE time, then executes its
  delay slot under the restored SR; PC continues at SPC after the slot. R0-R7 are banked on RB,
  so `db_snapshot.gpr` shows the active bank only. The delay-slot rule needs an oracle that is
  independent of the implementation (manual sec. 7.2 p.210).
- **D-12-12:** One entry rule for a pending branch or delay slot (rule A): exceptions and later
  interrupts are taken only at an instruction boundary with `pending_branch==0` at loop top, so a
  branch and its slot behave as one instruction and SPC is the branch destination. Zero budget does
  nothing; `run(a)+run(b)` equals `run(a+b)` by construction. A VBR+offset that wraps or lands
  outside RAM commits entry then reports a stable `FETCH_FAULT`. Has its own test.

### P4 window
- **D-12-13:** P4 resolves only EXPEVT FF000024, INTEVT FF000028 and TRA FF000020 (32-bit,
  aligned, scene profile only). 32-bit values are stored as written. Everything else in 0xFF000000+,
  byte/word access to these registers, unaligned access, the area-7 alias and any diagnostic-profile
  access keep prior `LOAD/STORE_FAULT`. Each neighbour address has a before/after comparison test
  run with the original instruction set in both profiles.

### Verification and delivery
- **D-12-14:** Oracle literals live in a committed fixtures file with a manual section/table citation
  per literal, committed before any `src/` edit, plus a recorded red run against the unmodified Core
  (first LDC stops `UNSUPPORTED_OPCODE`). Independence limit (author-derived) is recorded for QUAL-03.
- **D-12-15:** Plan 12-01 is a tracer: dormant-equivalence suite, literals and red run, then LDC/STC
  VBR+SR, TRAPA and RTE through one hand-assembled scene guest via the public API. Plan 12-02 is
  breadth: remaining LDC/STC/.L forms, SGR, P4 and its refusals, slot rule, split sweep, reset and
  isolation, installed and relocated consumer, provenance JSON and `required-suites.json` entry.
  One executor at a time; save code and artifacts early (LESSONS).
- **D-12-16:** Gate G12: TRAPA+RTE pass in installed and relocated SDK evidence; stop for the owner
  if sourced entry needs FPU/MMU/Holly or the RTE-slot/bank rule cannot be independently oracled.
  Core growth is tracked against the 1,200-line v0.4 bound over `src/` and the header only; rescope
  with the owner if exceeded. Run `dreamblast-benchmark` before and after the phase.

### Decided autonomously
- [Delivery] Q: "How is the phase sliced into plans?" → Selected: "Two plans, tracer then breadth" — plan files are cheap to regenerate before execution.
- [Tests] Q: "Which suites and harness hold the new tests?" → Selected: "New C unit suite plus fixtures JSON, registered once in required-suites.json with a tier in mind" — suite files can be renamed or moved with one inventory edit.
- [Naming] Q: "What are the new fixture and guest file names?" → Selected: "Follow existing tests/fixtures and tools naming" — renames are local edits.
- [Sanitizers] Q: "How are shift and overflow footguns handled?" → Selected: "uint32_t/uint64_t for imm<<2, level<<4 and wrap arithmetic; Debug ASan/UBSan lane covers the suite" — internal coding rule.
- [Handoff] Q: "How are agents sequenced?" → Selected: "One executor, artifact-first, worktrees off as already recorded" — an execution policy, not persisted state.

### Research addenda (2026-11-23, from 12-RESEARCH.md; reversible, decided autonomously)
- [Research] Q: "RTE with SSR.MD==0?" → Selected: "RTE refuses (atomic stop) when SSR.MD==0, closing the LDC SSR then RTE bypass of D-12-08" — one predicate to change.
- [Research] Q: "Slot stop code?" → Selected: "TRAPA, LDC SR, LDC.L SR and RTE in a delay slot stop ILLEGAL_SLOT in the scene profile only; diagnostic profile stays UNSUPPORTED_OPCODE" — scene-gated branch.
- [Research] Q: "EXPEVT/INTEVT/TRA reserved bits?" → Selected: "Store 32-bit as written and document that manual Figure 5.1 reads reserved bits as 0; mask later if evidence requires" — one-line change.
- [Research] Q: "Red run form?" → Selected: "Ad hoc compile of the new unregistered suite against the unmodified Core, recorded in the literals file, so every commit stays green" — recording only.
- [Research] Q: "Hash-pinned files?" → Selected: "Do not edit hash-pinned files (tests/test_cpu.c, test_scene_framebuffer.c, test_interactive_devices.c, encode_*_fixture.py, consumer compiled.c/interactive.c, compiled fixture sources and linker script); follow the test_cpu.c + cpu.json + test_cpu_metadata.py pattern with new files; tests/test_compiled_cpu.c added[] may be extended" — planning constraint.
- [Research] Q: "Core integration shape?" → Selected: "Single set_sr() for every SR write (swap R0-R7 only when RB changes; increment Rm before swap for LDC.L @Rm+,SR); explicit P4 branches with an allow_system argument in db_read_memory, read_bus and write_bus; new forms dispatched from the final else-if arm through a scene-gated helper" — internal structure.
- [Research] Q: "Benchmark threshold and second source?" → Selected: "Record before/after; explain any diagnostic-loop regression above 10%; add a second_source field per literal" — review policy.
- [Research] Q: "Where does the consumer land?" → Selected: "Minimal system consumer at the end of 12-01 for early packaging signal; .L forms and breadth in 12-02" — plan ordering only.

### Claude's Discretion
- Exact internal field names, helper structure inside `src/dreamblast.c`, and the guest assembly layout, within the decisions above.
- Whether `.L` forms ship in plan 12-01 or 12-02, provided SYS-01 closes by the end of the phase.

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- `src/dreamblast.c` (859 lines) with one `while (retired < budget)` loop, `pending_branch` state and the existing `stable_fault` pattern in `tests/test_cpu.c`.
- `tests/test_compiled_cpu.c` refusal list, `tests/consumer/main.c` installed/relocated consumer, `tools/encode_scene_fixture.py` for hand-assembled guests, `tools/dreamblast-benchmark.c`.

### Established Patterns
- New forms are gated on `machine->scene`; the diagnostic profile keeps `UNSUPPORTED_OPCODE`.
- Literal-first oracles with negative controls; provenance JSON plus `required-suites.json` entry per suite; canonical check in `tools/check.py`.

### Integration Points
- Revision 5 literals in `tools/verification.py`, `check_host.py`, `check_interactive_host.py`, `qualify_compiled.py`, `SceneHost.m`, `tests/host-consumer/CMakeLists.txt`, python tests and `docs/measurement.json` (untouched under D-12-02).
- sh-elf symbols carry a leading underscore; hand-written asm uses `_name`.

</code_context>

<specifics>
## Specific Ideas

- SYS-01 and criterion 1 were already reworded in ROADMAP/REQUIREMENTS: SGR is STC-only.
- Cheap early check: `sh-elf-as` cross-assembly of the tracer guest in the local tier.

</specifics>

<deferred>
## Deferred Ideas

- GBR/DBR/Rn_BANK forms, SLEEP, architectural 0x1A0 slot-illegal exception, reset-state stop for exceptions with BL=1: out of v0.4.
- Splitting `src/dreamblast.c`: scheduled at the start of v0.5.
- Interrupt acceptance and TMU0: Phase 13. Compiled paced guest and tier split: Phase 14.

</deferred>
