# Phase 12: System State and Exception Entry Tracer - Research

**Researched:** 2026-11-23
**Domain:** SH-4 (SH7750-family) system registers, TRAPA exception entry, RTE, minimal P4 window in a portable-C deterministic Core
**Confidence:** HIGH for manual literals and code anchors (read this session); MEDIUM for effort/line estimates

Labels: [OBS] observed this session (file read, command run, manual page read); [INF] inference; [UNK] unknown.
Provenance: [VERIFIED: file:lines] means the file was opened with Read this session and the value is quoted beside the claim. [CITED: doc, page] means a primary document read this session. [ASSUMED] means not verified here.

<user_constraints>
## User Constraints (from CONTEXT.md)

### Locked Decisions

**Profile, API and identity**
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

**Opcode and register set**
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

**SR model and exception entry**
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

**P4 window**
- **D-12-13:** P4 resolves only EXPEVT FF000024, INTEVT FF000028 and TRA FF000020 (32-bit,
  aligned, scene profile only). 32-bit values are stored as written. Everything else in 0xFF000000+,
  byte/word access to these registers, unaligned access, the area-7 alias and any diagnostic-profile
  access keep prior `LOAD/STORE_FAULT`. Each neighbour address has a before/after comparison test
  run with the original instruction set in both profiles.

**Verification and delivery**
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

**Decided autonomously**
- [Delivery] Q: "How is the phase sliced into plans?" → Selected: "Two plans, tracer then breadth" — plan files are cheap to regenerate before execution.
- [Tests] Q: "Which suites and harness hold the new tests?" → Selected: "New C unit suite plus fixtures JSON, registered once in required-suites.json with a tier in mind" — suite files can be renamed or moved with one inventory edit.
- [Naming] Q: "What are the new fixture and guest file names?" → Selected: "Follow existing tests/fixtures and tools naming" — renames are local edits.
- [Sanitizers] Q: "How are shift and overflow footguns handled?" → Selected: "uint32_t/uint64_t for imm<<2, level<<4 and wrap arithmetic; Debug ASan/UBSan lane covers the suite" — internal coding rule.
- [Handoff] Q: "How are agents sequenced?" → Selected: "One executor, artifact-first, worktrees off as already recorded" — an execution policy, not persisted state.

### Claude's Discretion
- Exact internal field names, helper structure inside `src/dreamblast.c`, and the guest assembly layout, within the decisions above.
- Whether `.L` forms ship in plan 12-01 or 12-02, provided SYS-01 closes by the end of the phase.

### Deferred Ideas (OUT OF SCOPE)
- GBR/DBR/Rn_BANK forms, SLEEP, architectural 0x1A0 slot-illegal exception, reset-state stop for exceptions with BL=1: out of v0.4.
- Splitting `src/dreamblast.c`: scheduled at the start of v0.5.
- Interrupt acceptance and TMU0: Phase 13. Compiled paced guest and tier split: Phase 14.
</user_constraints>

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|------------------|
| SYS-01 | LDC/STC of SR, SSR, SPC, VBR (+ .L), STC-only SGR, each form cited, positive and negative tests, other forms unsupported stop | Literal table (Table 7.8 rows, sh-elf-as cross-check), neighbour-negative list, SR model and `set_sr` helper, MD=0 refusal, `MOV.L @Rm+,Rn` m==n rule |
| SYS-02 | TRAPA entry at VBR+0x100 with TRA/EXPEVT/SSR/SPC/SGR/MD/RB/BL, RTE with delay slot honored, literals before implementation | Manual 5.6.3(8) pseudocode, RTE slot rule p.210 plus second source, oracle values for the tracer, red-run recipe |
| SYS-03 | Entry/RTE preserve delayed-branch, budget, fault, reset, two-instance behaviour; one documented entry rule | Dormant-equivalence design, rule A anchors in `db_run`, split sweep, same-source private probe for hidden state, `db_load`/`db_reset` -> `initialize()` |
| SYS-04 | P4 exposes only EXPEVT/INTEVT/TRA; other P4 access keeps prior refusal in every profile | `resolve_memory` extension plan, `read_bus`/`write_bus`/`db_read_memory` fallthrough hazard, neighbour-address before/after tests |
</phase_requirements>

## Summary

The SH7750 manual (Rev 7.02) fully supports the CONTEXT decisions. Every literal needed (Table 7.8 encodings, TRAPA pseudocode, EXPEVT 0x160, VBR+0x100, RTE-slot SR rule) was read from the manual PDF this session, and a second independent document (the STMicroelectronics/Hitachi "SH-4 CPU Core Architecture", ADCS 7182230F) agrees on TRAPA, RTE-slot semantics and `MOV.L @Rm+,Rn` with m==n. No encoding needs FPU, MMU, cache or Holly/ASIC, so the Gate G12 stop condition is **not** triggered by sourced entry. Local `sh-elf-as` (binutils 2.47) reproduced every Table 7.8 encoding in scope.

The Core change is small and local. All new forms fit one scene-gated static helper called from the final "unsupported" arm of the `db_run` decode chain, so existing programs pay no extra per-instruction cost and the diagnostic profile is untouched by construction. The real hazards are not the CPU semantics. They are (a) a new memory kind falling through the generic VRAM branches in `db_read_memory`, `read_bus` and `write_bus` (out-of-bounds read/write), (b) hash-pinned existing files that must not be edited (`tests/test_cpu.c`, `tests/test_scene_framebuffer.c`, `tools/encode_scene_fixture.py` and their JSON), (c) RB bank swapping on every SR write (LDC, RTE, entry), and (d) hidden state (SR, VBR, SSR, SPC, SGR, bank) being invisible to `db_snapshot`, which needs a same-source private probe or guest-published state to test split equality.

A baseline of the canonical check on the unmodified tree was run this session: **PASS, 22/22 suites, 15.1 s total** (Release, AppleClang, fresh build dir). The fast local loop (configure + build + 10 suites) is about 2.3 s. This makes "run the full gate every task" affordable.

**Primary recommendation:** Implement all new opcodes in one scene-gated `execute_system()` helper dispatched from the final `else if (opcode != 0x0009)` arm of `db_run`; route every SR write through one `set_sr()` that swaps R0-R7 on RB change; add the P4 kind with an explicit `allow_system` argument and explicit branches in `read_bus`/`write_bus`; write the literals file, new test source and a recorded red run before any `src/` edit; never edit the hash-pinned legacy test and encoder files.

## Findings that change or sharpen the written plan (read first)

| # | Finding | Evidence | Action |
|---|---------|----------|--------|
| F1 | CONTEXT "Reusable Assets" lists `tools/encode_scene_fixture.py` for hand-assembled guests. It cannot be reused: it only accepts source `tests/test_scene_framebuffer.c` and two fixed case names, and its sha256 is pinned in the scene manifest. | [VERIFIED: tools/encode_scene_fixture.py:8-9] `SOURCE_PATH = 'tests/test_scene_framebuffer.c'` / `KNOWN_CASES = {'case_two_page_guest_words', 'case_pvr_setup_words'}`; [VERIFIED: tests/fixtures/sh4/scene_framebuffer.json] `"encoder": {"path": "tools/encode_scene_fixture.py", "sha256": "6fc8c75e..."}`; [VERIFIED: tests/test_scene_fixture.py:51-52] encoder path/sha asserted | Do not edit it. Follow the `tests/test_cpu.c` + `cpu.json` + `tests/test_cpu_metadata.py` pattern: guest words are `static const uint16_t case_*[]` in the new C test and a Python admission test re-extracts them with the same regex. |
| F2 | Frozen (hash-pinned) files: `tests/test_cpu.c` (pinned in `cpu.json` and a reviewed JSON pin in `tests/test_cpu_metadata.py`), `tests/test_scene_framebuffer.c`, `tests/test_interactive_devices.c`, `tools/encode_scene_fixture.py`, `tools/encode_interactive_fixture.py`, `tests/consumer/compiled.c`, `tests/consumer/interactive.c`, `tests/fixtures/sh4/compiled.c`, `compiled_interactive.c`, `compiled.ld`. | [VERIFIED: tests/test_cpu_metadata.py:12,22] `reviewed_pin = 'a8687c9e...'`; fixture JSON `source_sha256` blocks | New tests go in new files. `tests/test_compiled_cpu.c` is **not** hash-pinned (grep of tests/tools/docs found only prose links), so extending its `added[]` refusal list (D-12-01) is allowed. |
| F3 | `stable_fault` in `tests/test_cpu.c` is diagnostic-profile only (256-byte RAM, `DB_RAM_BASE`), so it cannot be reused for scene programs. | [VERIFIED: tests/test_cpu.c:41-46,70-84] | New scene-profile stable-fault helper in the new suite (model it on `tests/test_compiled_cpu.c` `load()`, 2048-byte buffer, `DB_SCENE_ENTRY`). |
| F4 | Game plan lists BRA and JMP as "scene only". They are not: both decode in the diagnostic profile. Only `is_bfs`, `is_bf`, `is_bt`, PC-literal, disp-store, predec-store, TST and DT are scene-gated. | [VERIFIED: src/dreamblast.c:711-723] `is_jmp = (opcode & 0xf0ff) == 0x402b`, `is_delayed_branch = (opcode & 0xf000) == 0xa000 \|\| is_jmp \|\| is_bfs`; `is_bfs` has `machine->scene != 0U &&` | Minor; the diagnostic refusal list is only the six words in `added[]`. |
| F5 | "Revision 5 in ~15 files": confirmed as 14 live files plus `docs/measurement.json`, which is a historical record with `"api_revision": 3` and is not part of any sweep. | [VERIFIED: grep] tests/{test_measure.py,test_scene_qualification.py,test_harness.py,test_interactive_host.py,test_host_check.py,test_compiled_qualification.py,host-consumer/CMakeLists.txt,host-consumer/scene_contract.c,consumer/main.c}, tools/{check_host.py,qualify_compiled.py,check_interactive_host.py,verification.py,macos/SceneHost.m}; header [VERIFIED: include/dreamblast/dreamblast.h:30] `#define DB_API_REVISION UINT32_C(5)` | Keeping revision 5 (D-12-02) is feasible: the planned change adds no public type, enum, stop, field or function. |
| F6 | `tools/measure.py` requires a fresh passing `evidence/check.json` for identical artifacts, and the benchmark exercises only the diagnostic profile (`case_loop` = `FE AF 09 00`). Scene-only additions are not exercised by it. | [VERIFIED: tools/measure.py:74-76, tools/dreamblast-benchmark.c:13] `const uint8_t program[]={0xfe,0xaf,0x09,0x00}` | Before/after procedure below. Placing new decode in the final arm keeps the diagnostic hot path unchanged, which is what the benchmark can show. |
| F7 | The RTE-slot rule is on manual **p.210**, in the section 7.1 introduction text that precedes the 7.2 heading (which starts p.211). CONTEXT/game plan say "sec. 7.2 p.210". | [CITED: SH7750 Rev 7.02 p.210] | Cite as "sec. 7.1, p.210". A second source also states it (below). |
| F8 | `sh-elf-as` 2.47 **assembles** `ldc r1,sgr` (0x413A) and `ldc.l @r1+,sgr` (0x4136) under `-isa=sh4` and `-isa=sh4a`. The assembler therefore cannot serve as evidence that SGR-load encodings are invalid. | [OBS] output pasted in Pitfall 9 | SGR-load refusal rests on SH7750 Table 7.8 listing only STC for SGR [OBS: absent from Table 7.8 and from the ST/Hitachi table] plus the D-12-06 decision. Keep 4m3A/4m36 as explicit unsupported-stop negatives; exclude them from the cross-assembly lane. |
| F9 | `RTE` must also refuse an SSR with MD=0, otherwise the "MD=0 LDC is refused" rule (D-12-08) is bypassed by `LDC Rm,SSR` then `RTE`. D-12-08 does not say this. | [INF] from D-12-08 + Table 7.8 | Recommend: LDC to SSR stores as written (masked); `RTE` with `SSR.MD==0` stops `UNSUPPORTED_OPCODE` before any mutation. Flag for planner confirmation (Open Question 2). |
| F10 | D-12-13 "stored as written" for EXPEVT/INTEVT/TRA differs from manual Figure 5.1: bits 31-12 (EXPEVT/INTEVT) and 31-10, 1-0 (TRA) are reserved, "always read as 0, and should only be written with 0". | [CITED: SH7750 Rev 7.02 p.150, Fig 5.1] | Not infeasible. Flag, do not override. Default per D-12-13: store as written and document it as a declared simplification (guest writes outside the manual contract). Masking is a one-line alternative (Open Question 1). |
| F11 | D-12-10 says TRAPA etc. in a slot "keep" `ILLEGAL_SLOT`. Today those encodings stop `UNSUPPORTED_OPCODE` in a slot (they are undecoded). After the change they must give `ILLEGAL_SLOT` **in the scene profile only**; in the diagnostic profile they must still give `UNSUPPORTED_OPCODE`. | [VERIFIED: src/dreamblast.c:728] `if (had_pending != 0U && (is_delayed_branch \|\| is_bf \|\| is_bt \|\| is_pc_literal)) {` | Gate the new slot predicate on `machine->scene` and evaluate it only when `had_pending != 0U`. Add a diagnostic-profile slot negative. |

## Architectural Responsibility Map

| Capability | Primary Tier | Secondary Tier | Rationale |
|------------|-------------|----------------|-----------|
| SR/SSR/SPC/SGR/VBR state, R0-R7 bank, EXPEVT/INTEVT/TRA storage | Core machine (`struct db_machine`, private) | none | Must stay out of `db_snapshot` (D-12-03); reset/load rebuild via `initialize()` |
| LDC/STC/RTE/TRAPA/`MOV.L @Rm+` execution | Core `db_run` (scene-gated helper) | none | One interpreter loop; diagnostic profile keeps `UNSUPPORTED_OPCODE` |
| P4 EXPEVT/INTEVT/TRA access | Core bus (`resolve_memory`, `read_bus`, `write_bus`) | none | Guest-visible bus only; `db_read_memory` observer refuses it |
| Guest observation of hidden state | Guest program (STC to RAM) | same-source private probe test | No public snapshot field is allowed |
| Oracle literals and provenance | Test fixtures (JSON + C literals + Python admission) | local-tier `sh-elf-as` cross-check | Literals must precede `src/` edits and not derive from emulator output |
| Installed/relocated evidence | `tests/consumer` + `tests/test_package.py` | `installed_consumer` CTest | G12 requires TRAPA+RTE through installed and relocated SDK |
| Host wall clock, files, input | not involved | | Phase 12 adds no host-owned behaviour |

## Standard Stack

No external packages are added. Everything is portable C17, CMake/CTest, and Python stdlib.

| Tool | Version observed | Purpose |
|------|------------------|---------|
| C compiler | Apple clang 21.0.0 (`/usr/bin/cc`) with `-Wall -Wextra -Wpedantic -Werror`, C17, extensions off | Core and C suites [VERIFIED: CMakeLists.txt:11-34] |
| CMake / CTest | 4.4.3 (minimum 3.26) | Build and test registration [VERIFIED: CMakeLists.txt:1] |
| Python | 3.14.4 (minimum 3.9), run as `python3 -I`, asserts required (`__debug__`) | Provenance/admission suites |
| sh-elf binutils/GCC | binutils 2.47.20260726, GCC 16.2.0 under `build-phase9/prefix/bin` (not on PATH) | Local-tier cross-assembly only |
| pdftotext | present (used to extract the manual) | Research only; not a build dependency |

### Package Legitimacy Audit

No external packages are installed or recommended by this phase. `gsd-tools package-legitimacy check` is therefore not applicable. **Packages removed (SLOP): none. Flagged (SUS): none.**

## Architecture Patterns

### System Architecture Diagram

```
 host (tests / consumer / headless)           Core (one deterministic machine, scene profile only for new paths)
 ----------------------------------           -----------------------------------------------------------
 db_load(image) ----------------------------> initialize(): zero state, scene init
                                               + SR=0x400000F0, VBR/SSR/SPC/SGR/EXPEVT/INTEVT/TRA=0, bank[8]=0
 db_run(budget) ----------------------------> loop top: fetch fault check (pc odd / outside RAM -> FETCH_FAULT)
                                               decode chain (unchanged order)
                                                |-- had_pending && scene && slot-illegal(new forms) -> ILLEGAL_SLOT (no mutation)
                                                |-- existing forms (unchanged)
                                                `-- final arm: opcode != NOP
                                                      scene? -> execute_system(opcode)
                                                        LDC/LDC.L {SR,SSR,SPC,VBR} --> set_sr() swaps R0-R7 if RB changes
                                                        STC/STC.L {SR,SSR,SPC,VBR,SGR}
                                                        MOV.L @Rm+,Rn
                                                        TRAPA: BL==1 -> UNSUPPORTED; else save SPC/SSR/SGR/TRA/EXPEVT,
                                                               set_sr(SR|MD|RB|BL), next_pc = VBR+0x100
                                                        RTE:   SSR.MD==0 -> UNSUPPORTED; else set_sr(SSR) now (bank swap now),
                                                               pending_branch=1, branch_target=SPC
                                                      else -> UNSUPPORTED_OPCODE
                                               commit pc (pending target if slot), ++retired
 guest MOV.L @R,Rn / Rm,@R at 0xFF000020/24/28 -> resolve_memory(allow_system=1) -> DB_MEMORY_SYSTEM -> tra/expevt/intevt
 db_read_memory(0xFF0000xx) ---------------> resolve_memory(allow_system=0) -> INVALID -> DB_INVALID_ARGUMENT (unchanged)
 db_inspect() <---------------------------- snapshot: gpr[0..7] = ACTIVE bank only; no SR/VBR fields
```

### Code anchors (where new code and tests attach)

| Anchor | Current content [VERIFIED] | Phase 12 change |
|--------|----------------------------|-----------------|
| `src/dreamblast.c:28-36` `db_memory_kind` | `DB_MEMORY_INVALID = 0, DB_MEMORY_RAM, DB_MEMORY_VRAM, DB_MEMORY_PVR, DB_MEMORY_MAPLE, DB_MEMORY_AICA_REGISTER, DB_MEMORY_AICA_SOUND` | add `DB_MEMORY_SYSTEM` (private enum, no public change) |
| `src/dreamblast.c:38-69` `struct db_machine` | last field `uint32_t scene;` | add `sr, ssr, spc, sgr, vbr, expevt, intevt, tra`, `uint32_t bank[8]` (inactive R0-R7) |
| `src/dreamblast.c:173-208` `resolve_memory` | signature `(const db_machine *machine, uint32_t address, size_t length, unsigned width, int allow_pvr, int *pvr_index)`; every caller passes `1` for `allow_pvr` (`:362-363`, `:759`, `:783`) so it cannot be repurposed | add a new argument (or a separate P4 resolver) `allow_system`; `db_read_memory` passes 0, load/store paths pass 1; P4 branch inside the `scene && width==4 && aligned` block (`:185-198`) |
| `src/dreamblast.c:386-391` `db_read_memory` tail | `kind == DB_MEMORY_RAM ? ram_bytes_const(machine) : kind == DB_MEMORY_AICA_SOUND ? machine->scene_sound_ram : machine->scene_vram` | a new kind would fall into the VRAM branch with `address - base` far out of range. Must be unreachable (`allow_system=0`) and covered by a test |
| `src/dreamblast.c:636-653` `read_bus`, `:655-687` `write_bus` | generic final path indexes `scene_vram + (address - base)` for any non-RAM/AICA-sound kind | add explicit `DB_MEMORY_SYSTEM` branches **before** the generic path in both |
| `src/dreamblast.c:210-245` `initialize` | scene branch `:234-238` sets `pc`, `gpr[15]`; `state.t = 0` | init SR/VBR/SSR/SPC/SGR/EXPEVT/INTEVT/TRA/bank. `db_load` (`:329`) and `db_reset` (`:343`) both call `initialize()`, so reset/load coverage is automatic |
| `src/dreamblast.c:728` slot check | see F11 | OR in a scene-gated predicate for TRAPA (`0xC300` mask `0xFF00`), RTE (`0x002B`), LDC Rm,SR (`(op & 0xF0FF)==0x400E`), LDC.L @Rm+,SR (`(op & 0xF0FF)==0x4007`) |
| `src/dreamblast.c:842-845` final arm | `} else if (opcode != UINT16_C(0x0009)) { result.stop = DB_STOP_UNSUPPORTED_OPCODE; break; }` | call the scene-gated helper here; unsupported if it declines. NOP path adds zero compares |
| `src/dreamblast.c:838-851` delayed-branch + pc commit | `machine->state.pending_branch = 1U; machine->state.branch_target = ...;` then `machine->state.pc = had_pending != 0U ? pending_target : next_pc;` | RTE reuses this commit; TRAPA sets `next_pc = vbr + 0x100U` (uint32 wrap) |
| `src/dreamblast.c:259` scene `unsupported` string | `"retail-reset,full-exceptions,cycles,FPU,MMU,caches,other-PVR-registers,3D,timing,firmware,media,full-AICA,full-Maple,persistence"`; not pinned by tests (only the diagnostic string is substring-checked, `tests/test_api.c:46`) | append tokens, e.g. `interrupts,TMU,other-P4,SLEEP,user-mode,slot-illegal-exception,exception-reset-state,GBR-DBR-BANK` |
| `tests/test_compiled_cpu.c:76` | `const uint16_t added[]={0x1000U,0x9000U,0xc800U,0x8900U,0x8f00U,0x2ff6U};` loaded in the **diagnostic** profile, each must stop `UNSUPPORTED_OPCODE`, `retired==0U` | append the new encodings (plus slot variants live in the new suite) |
| `tests/test_package.py:81-107` | `build_consumer` globs exactly one `consumer`; `compiled_case` runs `compiled-consumer`/`interactive-consumer` for both installed and relocated | add a `system-consumer` target (new `tests/consumer/system.c`) and run it in both flows |
| `tests/required-suites.json` | schema 1, flat `required` list of 22 names | append the new suite names (one edit) |

### Pattern 1: scene-gated helper in the final arm (hot-path neutral)

**What:** Keep the existing decode chain byte-for-byte; add the new forms behind the last `else if`. **Why:** the diagnostic benchmark loop (`BRA; NOP`) and every existing scene program never reach new code, and dormant equivalence follows by construction. The slot-illegal predicate is evaluated only when `had_pending != 0U` (short-circuit).

```c
/* Sketch only; names are discretionary (CONTEXT). Constants come from the manual literals file. */
#define DB_SR_MASK   UINT32_C(0x700083F3) /* MD RB BL FD M Q IMASK S T (manual p.62 layout) */
#define DB_SR_MD     UINT32_C(0x40000000)
#define DB_SR_RB     UINT32_C(0x20000000)
#define DB_SR_BL     UINT32_C(0x10000000)

static uint32_t compose_sr(const db_machine *m) { return (m->sr & ~UINT32_C(1)) | (m->state.t & 1U); }

/* Single SR writer: LDC, LDC.L, RTE and entry all use it. Bank swap only when RB changes. */
static void set_sr(db_machine *m, uint32_t value) {
    const uint32_t new_sr = value & DB_SR_MASK;
    if (((m->sr ^ new_sr) & DB_SR_RB) != 0U)
        for (unsigned i = 0U; i < 8U; ++i) { const uint32_t t = m->state.gpr[i]; m->state.gpr[i] = m->bank[i]; m->bank[i] = t; }
    m->sr = new_sr & ~UINT32_C(1);
    m->state.t = new_sr & 1U;
}
/* execute_system returns 0 = not a system form, 1 = executed, 2 = stopped (result->stop set, nothing mutated). */
```

Order rules (all from sources read this session):
- `LDC.L @Rm+,SR`: read memory, validate MD, **then** `Rm += 4`, **then** `set_sr` (ST/Hitachi p.347 pseudocode orders `Rm <- op1+4` before `SR <- sr`), so the increment hits the pre-swap bank.
- `STC.L X,@-Rn`: compute `Rn-4`, store, and only on success commit `Rn` (mirror `is_predec_store`, `src/dreamblast.c:775-777`: "Commit the decrement only after the bus write succeeds").
- `MOV.L @Rm+,Rn` with m==n: loaded value wins, no increment [CITED: ST/Hitachi ADCS 7182230F p.387 `IF (m_field = n_field) op1 <- op2 ELSE op1 <- op1 + 4`]. A faulting load must not increment Rm.
- Faults for the new load/store forms: reuse the existing stop codes; write two small static `load32`/`store32` helpers used only by new code so legacy blocks are not refactored.

### Pattern 2: dormant-equivalence suite (D-12-04)

Run every existing scene program through the public API for a fixed budget, in one call and in 1-instruction steps for a bounded prefix, and compare to **recorded** exact state: `stop`, `retired`, `pc`, `gpr[16]`, `t`, `pending_branch`, `branch_target`, FNV-1a-64 of scene RAM and VRAM (read with `db_read_memory` in chunks), the four PVR and four Maple register words (`db_read_memory` allows them), framebuffer digest and one PCM digest for the interactive guest. Programs: the two `case_*` arrays in `tests/test_scene_framebuffer.c`, `case_interactive_guest_words` in `tests/test_interactive_devices.c`, the inline arrays in `tests/test_compiled_cpu.c`, and (local tier) the admitted 172-byte and 216-byte compiled images. Reuse the existing encoders through a Python driver (the `scene_provenance` / `interactive_provenance` precedent: encode to bins, pass `--image` paths to the C runner) so no word list is duplicated. Recorded values are captured from the **pre-change** Core and are regression evidence, not an independent oracle; label them so.

### Pattern 3: literals-first, red-run, then implementation (D-12-14)

Commit order that keeps every commit green: (1) dormant suite, registered; (2) `tests/fixtures/sh4/system_literals.json` (one entry per literal: value, form, manual doc/section/table/page, source kind M manual, S declared, D derived-by-arithmetic) + the new C suite source **not yet registered in CMake** + a recorded red run, produced by compiling the suite ad hoc against the unmodified `src/dreamblast.c` and capturing the first failure (the first system instruction stops `DB_STOP_UNSUPPORTED_OPCODE`, `retired==0`, `opcode==` the LDC word); (3) implementation + CMake + `required-suites.json` registration in one commit. The CMake identity hash covers `src/`, header, `CMakeLists.txt` and `cmake/DreamblastConfig.cmake.in` only, so test files do not change the Core identity.

### Pattern 4: hidden-state visibility

`db_snapshot` has no SR/VBR/SSR/SPC/SGR/EXPEVT/INTEVT/TRA/bank (D-12-03) [VERIFIED: include/dreamblast/dreamblast.h:63-70]. Two complementary routes: (a) the guest publishes state with STC to RAM and the test reads RAM (independent, public-API only; this is the oracle); (b) a same-source private probe `#include "../src/dreamblast.c"` (precedent: `tests/test_audio_counter.c:1-2`, `/* Same-source private boundary probe: no public state setter or test ABI. */` then `#include "../src/dreamblast.c"`, which compares `memcmp(machine, saved_machine, sizeof(*machine))`) for whole-struct "refusal leaves state unchanged" and split-equality of hidden fields. (b) is implementation-aware, so label it a regression/atomicity check, not an oracle. It needs `target_include_directories(... include "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>")` like `db-audio-counter` (`CMakeLists.txt:74`).

### Pattern 5: installed and relocated consumer

Add `tests/consumer/system.c` and a `system-consumer` target in `tests/consumer/CMakeLists.txt` (same `EXPECTED_BUILD_ID` define and warning flags as `consumer`). `tests/test_package.py` already copies the whole `tests/consumer` tree for each configure and builds all targets; add a run of `system-consumer` after `build_consumer(installed)` and after `build_consumer(moved)` and assert its `PASS:` line. The consumer embeds its own copy of the guest words (the tree is copied alone, so it cannot include `tests/fixtures`); the Python provenance suite asserts the two word arrays are identical. Measured: `test_package.py` without compiled manifests takes about 2.1 s for the installed, relocated, stale and foreign flows (TIMEOUT 60, per-subprocess 25), so one more small consumer fits [OBS]. Existing `consumer` is matched by exact name, so `system-consumer` does not break the `len(executables)==1` assertion (`compiled-consumer` and `interactive-consumer` already coexist).

### Anti-patterns to avoid
- Computing new `is_*` predicates at loop top for every instruction (adds work to all profiles). Use the final arm.
- Resolving the new P4 kind without `allow_system` in `db_read_memory` (OOB memcpy from `scene_vram`).
- Editing `tests/test_cpu.c`, `tests/test_scene_framebuffer.c`, `tools/encode_scene_fixture.py` or the pinned JSON (breaks `cpu_provenance`/`scene_provenance`).
- Using `sh-elf-as` rejection as a negative control (it accepts the SGR loads, F8).
- Putting a BT/BF/BRA/BSR at VBR+0x100 in the guest (manual restriction 5.8, p.183) [CITED].

## Manual literals (for the committed literals file)

Source A = Renesas SH7750/SH7750S/SH7750R Group Hardware Manual, R01UH0456EJ0702 Rev. 7.02 (Sep 24, 2013) [CITED]. Source B = STMicroelectronics/Hitachi "SH-4 CPU Core Architecture", ADCS 7182230F, preliminary data (2002) [CITED, mirror host; non-authoritative]. "xs" = encoding reproduced by local `sh-elf-as` 2.47 [OBS]. `m`/`n` are register fields.

| Form | Table 7.8 pattern (A pp.223-224) | Word family | xs |
|------|----------------------------------|-------------|----|
| LDC Rm,SR | `0100mmmm00001110` (T bit: LSB) | 0x4m0E | yes (R1: 0x410E) |
| LDC Rm,VBR / SSR / SPC | `0100mmmm00101110` / `...00111110` / `...01001110` | 0x4m2E / 0x4m3E / 0x4m4E | yes |
| LDC.L @Rm+,SR | `0100mmmm00000111` (T bit: LSB) | 0x4m07 | yes |
| LDC.L @Rm+,VBR / SSR / SPC | `0100mmmm00100111` / `...00110111` / `...01000111` | 0x4m27 / 0x4m37 / 0x4m47 | yes |
| STC SR,Rn | `0000nnnn00000010` | 0x0n02 | yes |
| STC VBR,Rn / SSR,Rn / SPC,Rn | `0000nnnn00100010` / `...00110010` / `...01000010` | 0x0n22 / 0x0n32 / 0x0n42 | yes |
| STC SGR,Rn | `0000nnnn00111010` | 0x0n3A | yes |
| STC.L SR,@-Rn | `0100nnnn00000011` | 0x4n03 | yes |
| STC.L VBR / SSR / SPC,@-Rn | `0100nnnn00100011` / `...00110011` / `...01000011` | 0x4n23 / 0x4n33 / 0x4n43 | yes |
| STC.L SGR,@-Rn | `0100nnnn00110010` (odd one out: low nibble 2) | 0x4n32 | yes |
| RTE | `0000000000101011`, delayed branch, "SSR/SPC -> SR/PC" | 0x002B | yes |
| TRAPA #imm | `11000011iiiiiiii`; "PC + 2 -> SPC, SR -> SSR, #imm << 2 -> TRA, H'160 -> EXPEVT, VBR + H'0100 -> PC" | 0xC3ii | yes (#0x15: 0xC315) |
| MOV.L @Rm+,Rn | `0110nnnnmmmm0110` (Table 7.3, A p.216) | 0x6nm6 | yes (@R4+,R5: 0x6546) |

The cross-assembly pairs actually produced (little-endian bytes in objdump, shown as words): `ldc r1,sr` 0x410E, `ldc r1,ssr` 0x413E, `ldc r1,spc` 0x414E, `ldc r1,vbr` 0x412E; `ldc.l @r1+,sr/ssr/spc/vbr` 0x4107/0x4137/0x4147/0x4127; `stc sr/ssr/spc/vbr/sgr,r2` 0x0202/0x0232/0x0242/0x0222/0x023A; `stc.l sr/ssr/spc/vbr/sgr,@-r3` 0x4303/0x4333/0x4343/0x4323/0x4332; `rte` 0x002B; `trapa #0x15` 0xC315; `mov.l @r4+,r5` 0x6546. [OBS]

Behaviour literals:

| Fact | Source | Kind |
|------|--------|------|
| TRAPA is a completion-type exception: `SPC = PC + 2; SSR = SR; SGR = R15; TRA = imm << 2; EXPEVT = H'00000160; SR.MD = 1; SR.RB = 1; SR.BL = 1; PC = VBR + H'00000100;` | A sec. 5.6.3(8), p.171; B ADCS p.130 | M |
| Table 5.2: TRAPA "Completion type", priority 4, vector `(VBR)`, offset `H'100`, code `H'160` | A p.152 | M |
| SR layout: bit 30 MD, 29 RB, 28 BL, 15 FD, 9 M, 8 Q, 7-4 IMASK, 1 S, 0 T; other bits reserved "always read as 0, and should only be written with 0". 0x40000000+0x20000000+0x10000000+0x8000+0x200+0x100+0xF0+0x2+0x1 = 0x700083F3 | A sec. 2.2.4, p.62 | M (arithmetic D) |
| Reset SR is MD=1, RB=1, BL=1, FD=0, IMASK=1111, so reset value 0x700000F0; VBR initial H'00000000; SSR/SPC/SGR/GBR/DBR undefined | A Table 2.1, p.64; p.63 | M |
| EXPEVT 0x0 power-on / 0x20 manual reset; TRA and INTEVT initial undefined; P4 addresses TRA H'FF000020, EXPEVT H'FF000024, INTEVT H'FF000028; area-7 alias H'1F0000xx; access size 32 | A Table 5.1, p.149 | M |
| Figure 5.1: EXPEVT/INTEVT hold a 12-bit code; TRA holds `imm` in bits 9:2; reserved bits "always read as 0, and should only be written with 0" | A p.150 | M |
| RTE: "SPC contents are restored to PC and the SSR contents to SR"; "The SGR contents are not written back to R15 by an RTE instruction" | A sec. 5.3.1 p.151, 5.5.4 | M |
| RTE delay slot: "In instruction access, the MD bit is used before modification, and in data access, the MD bit is accessed after modification. The other bits - S, T, M, Q, FD, BL, and RB - after modification are used for delay slot instruction execution. The STC and STC.L SR instructions access all SR bits after modification." | A p.210 (sec. 7.1 text) | M |
| Second source: "the value of SR used during execution of the instruction in the delay slot, is that restored from SSR by the RTE instruction"; "Interrupts are not accepted between this instruction and the instruction in the delay slot"; invalid branch target faults only after the slot executes | B ADCS pp.425-426 | M (second reader) |
| Exception while BL=1 is a manual reset, EXPEVT H'0000 0020, SPC/SSR undefined; interrupts while BL=1 are held pending | A sec. 5.7 note 2, p.182 | M |
| Completion-type exception in a delayed branch saves the branch destination in SPC | A sec. 5.7 note 3b, p.182 | M |
| "An exception must not be generated in an RTE instruction delay slot, as the operation will be undefined" | A sec. 5.7 note 4, p.183 | M |
| Slot-illegal (code H'1A0) sources include TRAPA, LDC Rm,SR, LDC.L @Rm+,SR, RTE, BT/BF/BT/S/BF/S/BRA/BRAF/BSR/BSRF/JMP/JSR/RTS and PC-relative MOV/MOVA | A sec. 5.6.3(10), p.173 | M |
| No `LDC Rm,SGR` and no `LDC.L @Rm+,SGR` row exists in Table 7.8 of A or in B's table; SGR has STC/STC.L only | A pp.223-224; B Table 44 | [OBS] absence only, not [VERIFIED]; see F8 (the assembler accepts the encodings) |
| `MOV.L @Rm+,Rn`: if m == n the loaded value is the result and Rm is not incremented | B ADCS p.387 | M |
| Vector restriction: no BT/BF/BT/S/BF/S/BRA/BSR at VBR+H'100, +H'400, +H'600 | A sec. 5.8, p.183 | M |
| TRAPA usage-note errata (cache, ITLB, FPU-register corruption) require caches/ITLB enabled; none is modelled | A sec. 7.4.1, p.227 | M (unmodelled; no gate) |

**Declared (S) literals, not manual:** initial direct-load SR 0x400000F0 (D-12-09); initial EXPEVT/INTEVT/TRA = 0 (manual says undefined); initial SSR/SPC/SGR = 0 (manual undefined); initial inactive bank = 0. Label them S in the literals file so a failure means "declared model changed", not "hardware disagrees".

**Tracer oracle values (derived by hand from the literals, independent of the Core):** with initial SR 0x400000F0, `STC SR` reads 0x400000F0; after `LDC R,VBR`, `STC VBR` reads R; `TRAPA #0x15` sets TRA = 0x15<<2 = 0x54, EXPEVT = 0x160, SPC = address of TRAPA + 2, SSR = 0x400000F0 (T=0), SGR = R15 = `DB_SCENE_STACK` (0x8cfffffc [VERIFIED: include/dreamblast/dreamblast.h:18]), handler-visible SR = 0x400000F0 | 0x20000000 | 0x10000000 = 0x700000F0, handler R0-R7 are the zeroed bank 1 (guest bank-0 R0 not visible), PC = VBR + 0x100. After `RTE` whose slot is `STC SR,R0`: R0 (restored bank 0) = SSR = 0x400000F0, bank-1 R0 untouched (observable through a second TRAPA), R15 not restored from SGR, execution continues at SPC. Use R8-R15 for pointers shared across banks; R0-R7 for bank tests.

## Don't Hand-Roll

| Problem | Don't build | Use instead | Why |
|---------|-------------|-------------|-----|
| Per-form SR write paths | Separate bank-swap code in LDC, RTE and entry | One `set_sr()` | RB can change in all three; one site avoids a missed swap |
| Hash of 16 MiB RAM in tests | A new hash dependency | 20-line FNV-1a-64 in the test | No new dependency; the digest is a regression guard, not security |
| Word extraction from C sources | A new parser | The `test_cpu_metadata.py` regex over `static const uint16_t case_*[]` | Established, already guarded by mutation controls |
| Third-party encoder cross-check | A new assembler wrapper | `build-phase9/prefix/bin/sh-elf-as` + `sh-elf-objdump` via the toolchain-root argument pattern of `interactive_guest_contract` | Toolchain is already admitted for the compiled lane |
| Stable-fault comparisons | New state-diff code | Mirror `stable_fault`/`equal_state` shape in the scene profile | Same contract as `db_run` header comment: a faulting instruction never retires or mutates |

## Common Pitfalls

1. **New memory kind falls through to VRAM.** `read_bus`, `write_bus` and `db_read_memory` end with a generic path that treats any unmatched kind as VRAM. A P4 kind reaching it reads/writes `scene_vram + (0xFF000024 - 0xA5000000)`. Avoid: explicit `DB_MEMORY_SYSTEM` branches first; `allow_system=0` in `db_read_memory`. Detect: ASan/UBSan lane plus a test that `db_read_memory(FF000024,4)` returns `DB_INVALID_ARGUMENT` in the scene profile and that P4 load/store never touches VRAM digest.
2. **Mask-decode collisions with neighbours.** Each new mask can swallow an unsupported neighbour. Required negatives (scene profile `UNSUPPORTED_OPCODE`, `retired==0`, state unchanged; diagnostic profile same): LDC family `4m1E`(GBR), `4m5E 4m6E 4m7E`(undefined), `4m8E..4mFE`(Rn_BANK), `4mFA`(DBR), `4m3A`(LDC SGR), `4m0A 4m1A 4m2A 4m5A 4m6A`(LDS); LDC.L family `4m17`, `4m57 4m67 4m77`, `4m87..4mF7`, `4mF6`, `4m36`(LDC.L SGR), `4m06 4m16 4m26`(LDS.L); STC family `0n12`, `0n52 0n62 0n72`, `0n82..0nF2`(Rm_BANK), `0nFA`(DBR), `0n0A 0n1A 0n2A 0n5A 0n6A`(STS); STC.L family `4n13`, `4n53 4n63 4n73`, `4n83..4nF3`, `4nF2`(DBR), `4n02 4n12 4n22 4n52 4n62`(STS.L), and `4n42` (undefined, one below SPC `4n43`); RTE neighbours `000B`(RTS), `001B`(SLEEP), `0038`(LDTLB), `0028`(CLRMAC); TRAPA neighbours `C2ii`, `C4ii`, `C7ii`(MOVA); `6nm4 6nm5 6nm7..6nmB`. Note SGR is special: `STC.L SGR` is `4n32` while the other `STC.L` forms end in 3.
3. **RB bank swap on every SR write.** `LDC Rm,SR` and `LDC.L @Rm+,SR` can flip RB mid-program; RTE flips it at RTE time (slot already sees the restored bank). Read the source register value **before** swapping; for `LDC.L` increment Rm before the swap. Detect: test that sets RB=1 via LDC and checks R0-R7 view, plus after-RTE slot `STC SR,R0`.
4. **MD=0 refusal scope.** Refuse in `LDC Rm,SR`, `LDC.L @Rm+,SR` and at `RTE` (F9). Refusal is atomic: no `Rm` post-increment, no pending branch, no bank change, `retired` unchanged, repeatable (the `stable_fault` contract).
5. **Slot predicate only in the scene profile and only when pending.** Otherwise diagnostic programs `BRA`+new-encoding change from `UNSUPPORTED_OPCODE` to `ILLEGAL_SLOT` (D-12-01 violation). Add a diagnostic slot negative.
6. **TRAPA with BL=1 and entry atomicity.** `TRAPA` with `BL==1` must stop before touching SPC/SSR/SGR/TRA/EXPEVT/SR. `TRAPA` consumes no extra budget; if budget ends exactly after it, the next call starts at VBR+0x100. `VBR+0x100` is `uint32_t` arithmetic (wraps); an odd or out-of-RAM target yields `FETCH_FAULT` with `retired` already counting TRAPA.
7. **RTE with a faulting slot.** RTE has already retired and swapped SR/bank; the slot then faults (e.g. unaligned load). State must be stable on repeat (pending branch preserved, `pending_branch==1`, `branch_target==SPC`). The test must compare the active bank and RAM before and after (SR itself needs the private probe).
8. **Snapshot comparisons across a bank swap.** `db_snapshot.gpr[0..7]` is the active bank; a test that compares R0-R7 before TRAPA and inside the handler sees different banks by design. Compare R8-R15, `pc`, `retired`, `t` and RAM, or the bank-aware private probe.
9. **Assembler accepts the SGR loads.** Output (sh-elf-as 2.47): `ldc r1,sgr` assembles to `3a 41` under `-isa=sh4`, `-isa=sh4a` and `-isa=sh4-nofpu`; `ldc.l @r1+,sgr` to `36 41` under `-isa=sh4` and `-isa=sh4a`. The Core must still refuse 0x413A and 0x4136 (D-12-06); this is a decision, not third-party evidence.
10. **Shifts and wraps.** `imm << 2` and `vbr + 0x100U` on `uint32_t`; never shift a signed value; sign-extension helpers on `uint32_t`. UBSan lane covers.
11. **`stc sr / or / ldc sr` round trip.** `OR`/`AND` are not in the Core's subset today; guest oracles must use `ADD` (supported) to set bits, or the test must not claim an `or`. [VERIFIED: src/dreamblast.c:734-851 has no AND/OR decode]
12. **Handler first instruction.** Do not place BT/BF/BRA/BSR at VBR+0x100 in the hand-assembled guest (manual restriction); use `MOV.L @(disp,PC),Rn` + `JMP @Rn` + slot if a trampoline is needed. The Core does not enforce this.
13. **Native/qualification evidence goes stale.** `core_sources` hashes of `src/dreamblast.c`, the header, `CMakeLists.txt` and the CMake config are recorded in consumer evidence (`tools/compiled_artifact.py:371-373`, `tools/interactive_guest.py:125-126`) and rebuilt on every `installed_consumer` run, so `scripts/check.sh` self-heals. Previously recorded **native-host** qualification (build-phase10 native, `tools/check_host.py` `executed == required`) is not refreshed in Phase 12; do not claim current native qualification of the new Core (Phase 14 owns it). [INF]

## Plan and task split (consistent with D-12-15)

**Plan 12-01 (tracer), suggested tasks**
1. Dormant-equivalence suite and driver; record pre-change state; register (`dormant_equivalence`); commit green.
2. Literals file + new C suite source (unregistered) + tracer guest words + red-run record (ad hoc compile against the unmodified Core); commit before any `src/` edit.
3. Core: machine fields, `initialize()`, `set_sr`, LDC/STC for VBR+SR (and STC SSR/SPC/SGR, which the tracer needs for observation), TRAPA, RTE, scene slot predicate, `unsupported` tokens; register suite in CMake and `required-suites.json`; run full check + benchmark.
4. (Suggestion, not an override of D-12-15, which puts consumers in 12-02) land a minimal `system-consumer` so the packaging risk surfaces early; extend it in 12-02.

**Plan 12-02 (breadth), suggested tasks**
1. Remaining LDC/STC/.L forms, SGR, `MOV.L @Rm+,Rn`, MD=0/RTE refusals, full neighbour-negative table (both profiles).
2. P4 window and every neighbour/width/alignment/alias refusal with before/after state comparison, `db_read_memory` refusal.
3. Slot rule and entry rule tests, split sweep (every k in a window, `run(k)+run(n-k)` vs `run(n)`), reset/`db_load` replay, two-instance isolation, FETCH_FAULT after entry, private same-source probe.
4. Installed and relocated consumer, provenance JSON `system.json` + admission suite (mutation controls), local-tier cross-assembly suite, `docs/verification.md` evidence section, `unsupported` token docs.
5. Closeout: line-count delta, benchmark after, sanitizer lane, full check, G12 evidence line.

`.L` forms: recommend 12-02 (tracer needs none); SYS-01 still closes inside the phase.

## Benchmark and size procedure

- Baseline this session [OBS]: 40 runs of `dreamblast-benchmark --chunk 1000000` (Release, Apple clang, 1,000,000 retired instructions, process start included): median 6.16 ms, min 5.61, max 6.61; `--chunk 1000` median 6.14 ms. Noise is about +/-10%.
- Recommended record: after a passing canonical check on the exact artifacts, `python3 -I tools/measure.py --build-dir <dir> --config Release --samples 10 --output <dir>/measurement-before.json`; repeat after Phase 12 in the same configuration and compiler. State both medians; do not claim a result inside noise. Treat >10% median regression on the diagnostic loop as a finding to explain. [INF: threshold is a recommendation, not in CONTEXT]
- Scene-profile hot path is not measured by the committed benchmark. Do not edit `tools/dreamblast-benchmark.c` (its source hash is part of `artifacts_sha256` identity); if a scene measure is wanted, use an uncommitted ad hoc harness and label it so.
- Core size: baseline is `src/dreamblast.c` 859 lines + header 144 lines = 1,003 [VERIFIED: `wc -l`]. The bound is on **growth** of the exception/timer addition (ROADMAP.md: "grows beyond roughly 1,200 C lines"). Track `git diff --numstat fa3b123 -- src include` (insertions). Estimate for Phase 12: about 200-320 added lines [INF], well inside the bound.

## Code Examples

Hand-assembly draft shape for the tracer (assembler syntax; words must be derived from the literals table, then cross-assembled locally for confirmation):

```
        .text
start:  mov.l   vbr_c,r8        ! R8-R15 are not banked: safe for shared constants
        ldc     r8,vbr
        mov.l   mbox_c,r9
        stc     sr,r1           ! expect 0x400000F0 (declared S literal)
        mov.l   r1,@r9
        mov     #0x11,r0        ! bank-0 R0 marker, invisible in the handler
        trapa   #0x15
after:  mov.l   r0,@(4,r9)      ! expect 0x11 -> bank 0 restored by RTE
        ...
        .org    0x300           ! VBR = entry + 0x200, handler at VBR+0x100
handler: stc    spc,r2          ! store SPC, SSR, SGR, EXPEVT (via P4 load), TRA to the mailbox
        ...
        rte
        stc     sr,r0           ! slot executes under the restored SR/bank; R0 (bank 0) = SSR
```

Scene-profile stable-fault helper contract (mirrors `tests/test_cpu.c:70-84`, scene profile): after the fault, `retired==0`, `pc` unchanged, `db_inspect` equal, RAM digest equal, a second `db_run(1)` repeats the identical stop, `db_run(0)` retires nothing.

## State of the Art

| Old approach | Current approach | Impact |
|--------------|------------------|--------|
| Other emulators model full exception/interrupt acceptance inside one decode loop | Core keeps a single `db_run` loop; v0.4 adds only completion-type TRAPA now and defers acceptance to Phase 13 with rule A | No asynchronous entry exists in Phase 12; "entry rule" is TRAPA-in-slot = documented stop plus split equality |

## Assumptions Log

| # | Claim | Section | Risk if Wrong |
|---|-------|---------|---------------|
| A1 | The ST/Hitachi "SH-4 CPU Core Architecture" mirror (preliminary data, 2002) is a faithful copy of the vendor document; used only as a second reader | Manual literals | Low: every literal also stands on the SH7750 manual |
| A2 | SSR should be masked with the SR mask 0x700083F3 on LDC (reserved bits read 0) | Pattern 1 | Low: only visible if a guest writes reserved bits to SSR |
| A3 | `RTE` with `SSR.MD==0` should stop `UNSUPPORTED_OPCODE` (F9) | Findings | Medium: alternative is to allow user mode, which D-12-08 rules out |
| A4 | The Dreamcast SH7091 matches the SH7750 manual for these forms; claims are worded "per SH7750 manual" | Throughout | Medium: unsourced difference possible [UNK] |
| A5 | The 10% benchmark review threshold and 200-320 line estimate | Benchmark and size | Low: planning aids only |
| A6 | Native-host qualification evidence from Phase 10/11 is not required to be refreshed in Phase 12 | Pitfall 13 | Medium: owner may want it refreshed earlier |

## Open Questions (RESOLVED)

All five are resolved in the 12-CONTEXT.md research addenda (2026-11-23): Q1 stored as written and documented; Q2 RTE refuses SSR.MD==0, LDC SSR stores as written; Q3 minimal consumer at the end of 12-01; Q4 record before/after, explain regression above 10%; Q5 `second_source` per literal.

1. **EXPEVT/INTEVT/TRA reserved bits (F10).** D-12-13 stores 32-bit values as written; Figure 5.1 says reserved bits read 0. Recommendation: keep D-12-13, document "writes outside the manual contract are stored as written" in the provenance JSON and docs; owner may choose the masked alternative (`& 0xFFF` for EXPEVT/INTEVT, `& 0x3FC` for TRA) at no structural cost.
2. **MD=0 refusal scope (F9).** Confirm refusal at `RTE` when `SSR.MD==0` and `LDC Rm,SSR` storing as written. Recommendation: yes.
3. **Where the first consumer lands.** D-12-15 puts the installed/relocated consumer in 12-02; G12 is phase-level. Recommendation: a minimal consumer at the end of 12-01 gives early packaging signal; either placement satisfies G12.
4. **Benchmark threshold.** None in CONTEXT; recommend record-and-explain at >10% (above).
5. **Second-reader depth.** The ST/Hitachi document already corroborates TRAPA, RTE-slot and `MOV.L @Rm+`. Recording it as `second_source` per literal in the literals file strengthens the QUAL-03 independence statement (still author-read, not an independent author).

## Environment Availability

| Dependency | Required By | Available | Version | Fallback |
|------------|------------|-----------|---------|----------|
| cmake, ctest | build/tests | yes | 4.4.3 | none needed |
| C compiler (Release) | Core, suites | yes | Apple clang 21.0.0 | none needed |
| clang for sanitizer lane | ASan/UBSan check | yes | Apple clang 21.0.0 | gcc if clang absent |
| Python 3 (`-I`, asserts on) | provenance/admission, harness | yes | 3.14.4 | none needed |
| `sh-elf-as`/`sh-elf-objdump` | local-tier cross-assembly | yes (not on PATH; `build-phase9/prefix/bin`) | binutils 2.47.20260726 | skip tier locally only if prefix missing; skipped evidence must not count as pass |
| Admitted compiled guest manifests | `scripts/check.sh` (unconditional) | yes (`build-phase9`, `build-phase10`) | n/a | none: the canonical check requires them |

**Missing dependencies with no fallback:** none.

## Validation Architecture

### Test Framework
| Property | Value |
|----------|-------|
| Framework | Strict C17 suites with a local `CHECK` macro run by CTest; Python stdlib admission/provenance scripts run as `python3 -I` with asserts enabled |
| Config file | `CMakeLists.txt` (`add_test`), `tests/required-suites.json` (schema 1, flat `required` list) |
| Canonical full command | `DREAMBLAST_BUILD_DIR=build-v04 sh scripts/check.sh` (configure, build, inventory, tests, compiled/interactive admission, JUnit evidence). Configured test command is `sh scripts/check.sh` [VERIFIED: .planning/config.json]. Measured baseline: PASS, 22/22 suites, 15.1 s |
| Sanitizer command | `DREAMBLAST_BUILD_DIR=build-v04-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` [VERIFIED: docs/verification.md:9] |
| Fast local loop | `cmake -S . -B build-v04 -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release && cmake --build build-v04 --config Release && ctest --test-dir build-v04 -C Release -R '^(system_state|dormant_equivalence|api_contract|cpu_diagnostics|compiled_cpu_support|scene_framebuffer|interactive_devices|audio_counter_boundary|cpu_provenance|system_provenance)$' --output-on-failure` (baseline of the existing 10 suites incl. configure+build: about 2.3 s) |
| Launch policy | Run checks in the background by default (AGENTS.md); build directories `build*/` are git-ignored |

New suite names above are proposals (CONTEXT: follow existing naming); `build-v04` is any ignored `build*/` directory.

### Phase Requirements -> Test Map
| Req | Behavior | Test type | Automated command | File exists? |
|-----|----------|-----------|-------------------|--------------|
| SYS-01 | Each LDC/LDC.L/STC/STC.L form moves the literal value (SR with T=LSB, round trip via ADD, SSR/SPC/VBR, SGR via STC only) | C unit, table-driven literals | `ctest -R system_state` | Wave 0 |
| SYS-01 neg | Every neighbour encoding (Pitfall 2) and both SGR loads stop `UNSUPPORTED_OPCODE`, retired 0, state unchanged, in both profiles; LDC writing MD=0 refused atomically | C unit negative table | `ctest -R "system_state\|compiled_cpu_support"` | Wave 0 (+ extend `added[]`) |
| SYS-02 | Tracer guest: TRAPA sets TRA/EXPEVT/SPC/SSR/SGR/MD/RB/BL/PC; handler bank is zeroed bank 1; RTE restores SR/bank/PC, slot sees restored bank, R15 not restored | C unit + installed/relocated consumer | `ctest -R "system_state\|installed_consumer"` | Wave 0 |
| SYS-02 neg | wrong vector offset (handler at +0x600 -> missing output / stop), wrong expected literal (checker must report failure), delay-slot violation, unsupported form, missing output | controls inside the C suite and mutation loop in the Python admission suite | `ctest -R "system_state\|system_provenance"` | Wave 0 |
| SYS-03 | Dormant equivalence vs recorded exact state; split sweep over every k in a window (RTE/slot boundary and TRAPA/handler boundary included); reset and `db_load` replay; two-instance interleave with different programs; TRAPA-in-slot stops (BRA, JMP, BF/S, RTE); FETCH_FAULT after entry with stable repeat | C unit, same-source private probe, dormant driver | `ctest -R "dormant_equivalence\|system_state"` | Wave 0 |
| SYS-04 | P4 32-bit aligned read/write of the three registers; every neighbour address (FF00001C, FF00002C, FF000000, FF000030, FFFFFFFF), byte/word access, unaligned, area-7 alias 1F000024, and diagnostic-profile access keep prior `LOAD/STORE_FAULT` with before/after equality; `db_read_memory(FF000024)` refused; VRAM digest unchanged | C unit (original instruction set in both profiles) | `ctest -R "system_state\|api_contract"` | Wave 0 |
| Provenance | Literals JSON vs C literals vs consumer word copy identical; rights/independence fields pinned; tamper controls fail | Python admission with mutation loop (pattern: `tests/test_cpu_metadata.py`) | `ctest -R system_provenance` | Wave 0 |
| Encoding cross-check (local tier) | Local `sh-elf-as` words equal the literal table (excluding the two SGR loads) | Python, needs toolchain prefix | `ctest -R system_encoding_crosscheck` | Wave 0 |

### Sampling Rate
- **Per task commit:** fast local loop above (about 2-5 s).
- **Per wave merge:** full canonical check in Release (about 15-20 s expected).
- **Phase gate:** full check Release + sanitizer lane + benchmark before/after + core line delta + local-tier cross-assembly, all green before `/gsd-verify-work`.

### Wave 0 Gaps
- [ ] `tests/test_system_state.c` - SYS-01..04 unit suite and controls (scene-profile stable-fault and load helpers)
- [ ] `tests/test_dormant_equivalence.py` + C runner (or one C file) - SYS-03 dormant guard, recorded state committed first
- [ ] `tests/fixtures/sh4/system_literals.json` - per-literal citations (written before `src/` edits), plus red-run record
- [ ] `tests/fixtures/sh4/system.json` + `tests/test_system_metadata.py` - provenance, rights (`original-local-authorized`, redistribution pending owner), independence limit
- [ ] `tests/consumer/system.c` + `tests/consumer/CMakeLists.txt` target + `tests/test_package.py` run for installed and relocated
- [ ] `tests/test_system_crosscheck.py` (local tier) using the toolchain-root argument pattern
- [ ] CMake `add_test` entries with TIMEOUTs; `tests/required-suites.json` entries (one edit; tier recorded in the suite's provenance JSON until Phase 14's schema 2)
- [ ] Append new encodings to `added[]` in `tests/test_compiled_cpu.c:76`
- [ ] Docs: Phase 12 evidence paragraph in `docs/verification.md`; scene `unsupported` tokens

Tier note for Phase 14 (QUAL-02): all new suites except the cross-assembly one are portable-tier candidates (no toolchain, no `build-phase*`); the cross-assembly suite is local-tier. [INF]

## Security Domain

`security_enforcement` is enabled (ASVS level 1, block on high) [VERIFIED: .planning/config.json].

### Applicable ASVS Categories
| ASVS Category | Applies | Standard Control |
|---------------|---------|-----------------|
| V2 Authentication / V3 Session | no | none (library, no identity) |
| V4 Access Control | no | privilege modes unmodelled; MD=0 is refused, not emulated |
| V5 Input Validation | yes | Guest instruction words, addresses, VBR/SPC/SSR values and image bytes are untrusted: bounds via `span_contains`, `uint32_t`/`uint64_t` arithmetic, refuse before mutation |
| V6 Cryptography | no | none; FNV-1a in tests is a regression digest only |
| V12 Files/Resources, V14 Config | partial | no new file I/O in the Core; test drivers keep bounded reads (`read(max+1)` precedent) |

### Known Threat Patterns
| Pattern | STRIDE | Standard Mitigation |
|---------|--------|---------------------|
| Out-of-bounds access through a new memory kind falling into the generic VRAM path | Tampering / Elevation | Explicit branches, `allow_system=0` for the observer, ASan/UBSan lane, VRAM-digest-unchanged test |
| `uint32_t` wrap or signed shift in `imm << 2`, `VBR + 0x100`, `address - 4` | Tampering | unsigned arithmetic only; wrap yields a stable `FETCH_FAULT`; UBSan with `-fno-sanitize-recover` |
| Partial mutation on refusal (post-increment, bank swap, pending branch) | Tampering | Commit only after all checks; atomic-refusal tests with whole-struct `memcmp` probe |
| Oversized guest work | DoS | Existing `DB_MAX_BUDGET` and bounded images; entry consumes no extra work and adds no loops |
| Redistribution of third-party content | Legal | Original hand-assembled words only; manual cited by document, section, table and page, not copied; no firmware, disc or SDK content (AGENTS.md) |

## Sources

### Primary (HIGH confidence, read this session)
- Renesas SH7750/SH7750S/SH7750R Group Hardware Manual R01UH0456EJ0702 Rev. 7.02, text-extracted: Table 2.1 (p.64), sec. 2.2.4 (p.62-63), Table 5.1 and Fig 5.1 (p.149-150), sec. 5.3 (p.151), Table 5.2 (p.152-154), sec. 5.5.4, sec. 5.6.3(8)-(10) (p.171-173), sec. 5.7-5.8 (p.182-183), sec. 7.1 delayed-branch text (p.210), Tables 7.3 and 7.8 (p.216, p.223-224), sec. 7.4.1 (p.227). Mirror used for retrieval: https://static.chipdip.ru/lib/551/DOC030551492.pdf (third-party host; cite the document number).
- Repository files listed in the anchors and findings tables, read with Read/grep this session.

### Secondary (MEDIUM confidence)
- STMicroelectronics/Hitachi "SH-4 CPU Core Architecture", ADCS 7182230F (preliminary data, 12 Sep 2002): pp.130 (TRAP), 340-347 (LDC/LDC.L), 387 (`MOV.L @Rm+,Rn`), 425-426 (RTE), 475 (TRAPA); retrieved from https://retrocdn.net/images/6/61/SH-4_32-bit_CPU_Core_Architecture.pdf (mirror host).
- Local `sh-elf-as` 2.47.20260726 / `sh-elf-objdump` cross-assembly output (third-party encoder, local toolchain admitted in Phase 9).

### Tertiary (LOW confidence, not relied on)
- Prior art that SH-4A adds `LDC Rm,SGR` (game plan [A]); not verified from an SH-4A manual here. The assembler output (F8) shows the encodings exist in binutils, which is consistent but is not a manual citation.

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH, no external packages, tools probed.
- Manual literals: HIGH, read from the manual text with a second source for the three load-bearing rules (TRAPA, RTE slot, `@Rm+` m==n).
- Architecture/anchors: HIGH, every anchor read with line numbers this session.
- Pitfalls/effort/benchmark thresholds: MEDIUM, partly inference.

**Not verified:** SH7091 vs SH7750 equivalence [UNK]; SH-4A manual; actual hardware behaviour of reserved-bit writes to EXPEVT/INTEVT/TRA [UNK].

**Research date:** 2026-11-23
**Valid until:** 2026-12-23 (stable sources; re-read anchors if `src/dreamblast.c` changes before planning)
