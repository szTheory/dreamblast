# Phase 22: Holly Tracer - Research

**Researched:** 2026-12-05
**Domain:** deterministic C17 emulator Core (SH-4 interrupt delivery plus a declared Holly/SPG device), verified by hand-assembled guests, a literal table and an independent Python model
**Confidence:** HIGH for repo wiring and the plan shape (all read this session); MEDIUM for the Holly/SPG semantics (community-grade, shared lineage, as already declared)

Labels: [OBS] read or run this session; [INF] inference or recommendation; [UNK] unknown. Upstream research is reused, not repeated: `V07-GAME-PLAN.md`, `V07-HOLLY-SEMANTICS.md`, `V07-VERIFICATION.md`, `V07-OUTSIDE-PROGRAM-GUEST.md`, `NEXT5-HOLLY-SOURCES.md` (all in `.planning/research/`). This file adds what only the repo can say: exact files, functions, pins that a Core edit moves, and where the upstream recommendations collide with existing tests.

<user_constraints>
## User Constraints (from CONTEXT.md)

### Locked Decisions
(Copied from `22-CONTEXT.md` `## Implementation Decisions`; wording shortened only where a row repeats the roadmap.)

**Plan gate and order**
- Hard gate before any Core edit, in this order: (1) literal table with source keys, grades and `derived:` tags; (2) `tools/spg_model.py` written and self-tested, with its predicted event table pinned by hash; (3) verification stop rule applied to bits 3 and 4; (4) run the real Comstedt `video.s` with register writes logged (one plan, input to Phase 24 only, nothing is admitted or committed from it); then the Core tracer. Reversible.
- Riskiest assumption first: one unmasked vblank delivered through the existing path to a counting handler before any breadth. Phase 23 starts only after the tracer guest passes. Reversible.
- Stop and report (owner decision) if bit 3 or bit 4 lacks two source lineages, an in-slice row has an unresolved source conflict, the tracer needs a struct change, a host clock, a copied library or an unlicensed third-party corpus, or Phase 22 exceeds one executor or the 3,500 total Core line bound. One-way.

**Oracle and evidence grade**
- Own cited literals written first from sources C, N, L, K and R of the NEXT5 ledger, each row tagged with source keys, a grade (`vendor`, `community-2+`, `community-1`, `declared`) and a `derived:` name; emulators corroborate only; a row with an unresolved conflict leaves the slice and becomes a stop test. The C suite, the model and a fixture JSON read one table, and a provenance test fails on three-way disagreement or an untagged literal. Costly.
- Claim wording: "agrees with community-grade sources sharing a reverse-engineering lineage plus the Renesas manual; no hardware measurement". Never "hardware accurate", cycle accurate, or a 59.94 Hz claim. Owner accepted community-grade evidence for this slice when v0.7 was selected.
- Clean-room: emulator source is not read while writing Core code; a fresh-context reviewer re-derives three random literal rows from the cited sources without seeing the table.

**Core shape**
- New private `src/db_holly.c` with Holly state; one interrupt-select function replaces the TMU-only request path; video is a scene-style superset profile and scene, program and diagnostic profiles stay frozen. Costly.
- Delivery reuses the v0.4 rule (level above SR.IMASK, BL=0, VBR+0x600, IMASK unchanged); IRL is a pure function of IST AND IML, level-triggered so an uncleared source re-enters; highest level wins, IRL wins a tie with TMU0, fixed TMU-before-SPG order at a shared boundary, documented as declared.
- Time: event time is anchor plus ceil(pixels times 200 divided by 27) in uint64 with no float; wrap length is count+1 (declared); one retired instruction is one Iclk (declared); the 21-to-520 line distance is the only schedule value an oracle may pin; a frame is about 3.34 M retired so it spans several 1 M-instruction run calls and tests state this. Costly.
- API revision stays 6 unless the tracer proves a need; any revision 7 is additive only (profile id, one format enum, max-frame constant; no new function, no struct change, no snapshot fields). Decision taken at the tracer. One-way.
- Core line bound: total across `src/` and `include/` stops at 3,500 (now 2,767; Holly target at most +250, stop rule +350), warn at 90 percent (3,150), checked in every plan.

**Frame-counting guest**
- One original assembled guest through the public API: programs SPG_LOAD and SPG_VBLANK_INT with asymmetric values (in=260, out=21 plus a second pair), unmasks the level-6 vblank, handler counts frames and clears the source; the count is correct across several run calls; the same guest with the interrupt masked does not count. Negative controls: wrong expected count, constant SPG_STATUS, uncleared source re-entry. Reversible.

**Decided autonomously**
- Checks: model self-test, literal provenance and token lint run before the C suite and sweeps.
- Delivery: one executor at a time, sequential waves, no worktrees; native and container runs in the background only.
- Tests: new suites live in new files named for Holly and SPG, appended to the required-suites inventory and ledger in the same commit.
- Docs: a Holly and SPG section in `docs/verification.md` with the declared-token list.
- Outside gate: `video.s` output in this phase is a register-write log only, kept as a research record; the font shim is Phase 24.

### Claude's Discretion
Plan-internal task splitting, literal-table file format, handler instruction sequence, exact second asymmetric line pair and cost-table layout are at Claude's discretion within the rules above.

### Deferred Ideas (OUT OF SCOPE)
- Scan-out tuples, stop table, mutant lane and compiled video guest (Phase 23).
- `video.s` run, font shim, debt triage and closeout (Phase 24).
- HBlank, interlace and PAL, ISTEXT and ISTERR, PVR and TA, Maple vblank trigger.
</user_constraints>

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|------------------|
| HOLLY-01 | Guest in the video profile reads ISTNRM, write-1-clears bits 3/4, sets IML2/4/6 NRM masks (bits 3/4 only), status latches while masked, ISTEXT/ISTERR ignore writes; all values from literals written before code | Register window and state fields (Architecture, "Holly register map"); literal table plan; pitfalls on observer refusal and wake refresh |
| HOLLY-02 | Unmasked vblank enters the exception path as INTEVT 0x320/0x360/0x3A0 at VBR+0x600 when level > SR.IMASK and BL=0, IMASK unchanged; highest level wins; IRL wins a tie with TMU0; uncleared source re-enters | Run-loop integration, anchor-preserving insertion, accept matrix, re-entry control |
| SPG-01 | Guest programs SPG_LOAD and SPG_VBLANK_INT; one vblank-in and one vblank-out per frame at the programmed lines on 27 MHz vs 200 MHz, count+1, uint64 integer arithmetic, 21-to-520 distance pinned, wrap and frame period labelled declared | Schedule arithmetic with sanity numbers, model design, STATUS closed form |
| VER-01 | Independent Python SPG model committed before the Core change; C suite and model read one literal table, each row with source key, grade, `derived:` tag; planted wrong value fails each | Timer-pattern template (literals JSON, provenance suite, red run), model pattern from `tools/float_model.py` |
| VER-03 | Stop rule applied: bit 3 or bit 4 lacking two lineages, or an in-slice conflict, stops the slice and asks the owner; no unlicensed corpus admitted | Stop-rule evidence audit (new finding: only KOS names bits 3 and 4 among non-emulator sources) |
</phase_requirements>

## Summary

The Phase 22 plan can be built almost whole by copying the v0.4 timer pattern (`tests/test_timer_state.c`, `tests/fixtures/sh4/timer_literals.json`, `tests/test_timer_metadata.py`) and the v0.6 model pattern (`tools/float_model.py`, `tests/test_float_model.py`). The Core change is small in code but wide in pins: [OBS] adding one source file, one profile, one device kind and one run-loop block moves the control-ledger digest pin, the required-suite inventory, the inventory sentence in `docs/verification.md`, the Core-bound constants (`STOP = 3150` is hard-coded and asserted by literal, so it cannot simply be edited to 3500), three same-source probes that `#include` Core `.c` files by hand, the `float_pins.json` anchor digests (45 exact-once anchors over the Core) and, if the public header changes at all, the pinned header digest and `DB_API_REVISION == 6U` in `tests/test_api.c`. The plans must name those moves up front; v0.6 spent a whole plan (19-05) repairing pins after its tracer.

Two findings change upstream advice. First, [OBS this session] among the non-emulator sources of the NEXT5 ledger, only KallistiOS `asic.h` names ISTNRM bits 3 and 4 (as event codes `0x0003`/`0x0004` under the register at `0xa05f6900`); the pinned Linux `sysasic.h` and NetBSD `sysasic.c`/`sysasicvar.h` do not name vblank bits at all. So the VER-03 two-lineage rule for bits 3 and 4 rests on KOS plus at least one of the four emulators, and the gate plan must record exactly which keys name each bit before the Core is touched. That is the most likely place for a legitimate owner stop. Second, upstream says "one interrupt-select function replaces `tmu_request`". [OBS] Three timer-lane mutation anchors and their pinned digests sit on exactly those lines (`tmu_request(machine)` guard, the `enter_exception(... DB_VECTOR_INTERRUPT)` call, the `tmu_ipra` compare). Replacing them forces edits to `tests/test_timer_metadata.py` and `tests/fixtures/sh4/float_pins.json` with recorded reasons. An insertion design that leaves those lines byte-identical exists (below) and is the lower-risk default.

**Primary recommendation:** Do the gate as four no-Core plans (bound constants and inventory plumbing with the literal table; model; stop-rule record plus clean-room re-derivation; `video.s` log), then one Core tracer plan that adds `src/db_holly.c` and a Holly block inserted before the TMU block (anchors untouched), proving one level-6 vblank into a counting handler, then a suite plan with the full tracer groups and negative controls, then a pin-repair and docs plan. Keep the public header untouched in Phase 22 (video profile id string is private), which avoids the header-digest pin and any revision decision until Phase 23.

## Project Constraints (from CLAUDE.md / AGENTS.md)

- Portable C; C edition and toolchain follow project evidence (existing: `-std=c17`, see `tests/mutation_lane.py` `CC_FLAGS`). Keep dependencies small; track copied code (none allowed here: no copied library, no third-party corpus without recorded licence).
- Deterministic machine; host owns wall clocks. No host clock, float, or jitter in the tracer (stop rule).
- Do not read or copy third-party emulator source while writing Core; clean-room reviewer re-derives rows. [OBS] I read only KOS, Linux and NetBSD driver/SDK headers this session, no emulator source.
- Model SH-4 behaviour from evidence; label evidence grade; "hardware accurate", "cycle accurate", 59.94 Hz are forbidden claims.
- Treat disc/container/firmware/save inputs as bounded untrusted input; guest register writes are untrusted values (bounded, refused when unsupported).
- No protected material. `video.s` is public-domain per its page (hash pin, fetch-only, never committed); the Sega ROM font is never copied.
- Keep local builds unsigned. Do not present admin access as a prerequisite.
- Launch native apps and tests in the background by default; Release and sanitizer runs serial.
- Public artifacts self-contained: no private paths, no planning paths. [OBS] `tests/test_evidence_contract.py` scans `README.md docs CMakeLists.txt cmake include src tests tools scripts` for `[.]planning`, `/Users/`, `/home/`, `\b[A-Z]{2,8}-[0-9]{2}\b` (this matches `HOLLY-01`, `SPG-01`, `VER-01`), `D-NN-NN`, and the words "criterion" and "addendum". New suite comments, JSON and docs must avoid all of these.

## Architectural Responsibility Map

This is a single-process emulator library; tiers are code layers, not web tiers.

| Capability | Primary tier | Secondary tier | Rationale |
|------------|-------------|----------------|-----------|
| Holly ISTNRM/IML state and IRL level function | Core device unit `src/db_holly.c` | `src/db_internal.h` (fields, aliases) | Pure function of private machine state; no host input |
| SPG time and vblank schedule | Core device unit (`db_holly.c`) | run loop top in `src/db_cpu.c` (wake test) | Lazy event time in retired instructions, same idiom as TMU0 |
| Register window (guest-side only) | `resolve_memory`/`read_bus`/`write_bus` in `src/dreamblast.c` | `db_holly.c` index map and value rules | Existing device-address plumbing lives here; host observer must not see it |
| Interrupt acceptance and entry | `db_run` in `src/db_cpu.c` | `enter_exception` (static, same file) | Reuses v0.4 entry; stays where `pending_branch`, BL, IMASK are visible |
| Profile identity and refusals | `db_get_profile`/`db_create` in `src/dreamblast.c` | `src/db_internal.h` flag | Scene-style superset: same RAM/decode rows, extra device kind gated by one flag |
| Expected values and oracle | Literal table JSON + C suite + `tools/spg_model.py` | provenance Python suite | Three readers of one table; Core is never the source of an expected value |
| Frame-counting guest | Hand-assembled word array in the C suite, run via public API | optional local-tier assembler crosscheck | Same shape as `case_timer_tracer_words` |
| Host observation of results | RAM mailbox via `db_read_memory` | `db_run_result.cumulative_retired` | No new API; Holly registers stay invisible to the host observer |

## Standard Stack

No external packages are installed or recommended. All tooling is in-repo or already present on the host.

### Core
| Component | Version | Purpose | Why Standard |
|-----------|---------|---------|--------------|
| C17 (`-std=c17 -Wall -Wextra -Wpedantic`) | Apple clang 21.0.0 on this host [OBS: `cc --version`] | Core and C suites | Existing `CC_FLAGS` in `tests/mutation_lane.py` and `db_strict` in CMake |
| CMake / CTest | 4.4.3 [OBS] | Build, suite registration, JUnit | Existing driver `tools/check.py` |
| Python stdlib, run as `python3 -I` with asserts on | 3.15.2 [OBS] | Model, provenance suites | Existing pattern (`if not __debug__: raise`) |

### Supporting
| Component | Purpose | When to Use |
|-----------|---------|-------------|
| `tools/outside_program.py` recipe (fetch by pinned hash, offline assemble) | Reproduce the `video.s` image for the register-write log | Plan 4 of the gate only; nothing downloaded is committed |
| `tests/mutation_lane.py` | Named-mutant lane | Not used in Phase 22 (lane is Phase 23); only keep anchors compatible |
| Retained SH-4 binutils under an ignored build dir (`tools/sh4-toolchain.json`) | Local-tier word crosscheck | Optional in Phase 22 (see Open Questions) |

### Alternatives Considered
| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| Replace `tmu_request` with one select function (CONTEXT wording) | Insert a Holly block before the TMU block, TMU lines byte-identical | Replacement re-pins 3 timer anchors with reasons; insertion keeps all 45 anchors; both give the same behaviour (see Pattern 2) |
| New public `DB_VIDEO_PROFILE_ID` in the header | Private id in `db_internal.h`, tests pass the literal string | Public macro changes the pinned header digest and forces the revision decision now; private defers to Phase 23 where the SDK consumer needs it |

**Installation:** none.

**Version verification:** n/a (no packages). Tool versions above were read from the host this session.

## Package Legitimacy Audit

No external packages are installed in this phase. `sh-elf-as`/`sh-elf-objdump` come from the already-admitted retained toolchain (`tools/sh4-toolchain.json`), not a new install.

| Package | Registry | Age | Downloads | Source Repo | Verdict | Disposition |
|---------|----------|-----|-----------|-------------|---------|-------------|
| (none) | - | - | - | - | n/a | n/a |

**Packages removed due to [SLOP] verdict:** none
**Packages flagged as suspicious [SUS]:** none

## Architecture Patterns

### System Architecture Diagram

```
 host test (C suite)                                  Core (one db_machine per instance)
 ------------------                                   -----------------------------------------------
 db_create("...-video") -> db_load(words) -> db_run(<=1M) x N
        |                                                   |
        |                                       run loop top (db_cpu.c), before each instruction
        |                                                   |
        |            +--------------------------------------+---------------------------------+
        |            |  holly_wake <= retired ?  (UINT64_MAX when SPG idle or profile != video)|
        |            |    yes: tmu_fire if due  (fixed TMU-before-SPG order)                   |
        |            |         holly_fire: while next in/out event time <= retired             |
        |            |             latch ISTNRM bit 3 (in) / bit 4 (out); advance by one frame |
        |            |         level = IRL(IST & IML): 6 if IML6, else 4 if IML4, else 2 if IML2
        |            |         accept if pending_branch==0, level > SR.IMASK, BL==0,           |
        |            |             level >= TMU0 candidate level   (IRL wins the tie)          |
        |            |             -> INTEVT = 0x320 / 0x360 / 0x3A0; enter_exception(VBR+0x600)
        |            |         else holly_wake = 0 while IST&IML != 0 (re-test each instr),    |
        |            |              else next event time                                       |
        |            +--------------------------------------+---------------------------------+
        |                                                   |
        |                           existing TMU block (unchanged text) -> TMU0 entry 0x400
        |                                                   |
        |                                          fetch / decode / execute one instruction
        |                                                   |
        |      guest stores/loads to A05F6900.. A05F80xx --> resolve_memory (guest side only)
        |                 ISTNRM write: istnrm &= ~value ; IML write: store ; LOAD write: start SPG
        |                 STATUS read: line = ((retired-anchor)*27/200 / 858) mod 525  (no state)
        v                                                   |
 db_read_memory(mailbox) <---------- handler stores count ---+
```

### Recommended Project Structure
```
src/db_holly.c                       NEW  Holly/SPG state, register index map, fire, IRL level, reset (target <= 150 lines)
src/db_internal.h                    +    db_machine fields, `video` flag, db_ alias macros, constants
src/dreamblast.c                     +    profile, resolve_memory/read_bus/write_bus arms, initialize() reset
src/db_cpu.c                         +    one inserted block in db_run; INTEVT constants
CMakeLists.txt                       +    src/db_holly.c in DREAMBLAST_CORE_SOURCES; add_test rows
tools/spg_model.py                   NEW  independent closed-form model, integers only (~120 lines)
tests/fixtures/sh4/holly_literals.json  NEW  the one literal table
tests/fixtures/sh4/holly.json        NEW  provenance record (word-array digests, controls, rights)
tests/test_holly_model.py            NEW  model self-test (portable)
tests/test_holly_metadata.py         NEW  provenance group (portable); crosscheck group optional (local)
tests/test_holly_state.c             NEW  C suite, groups, `CONTROL ...` lines
tests/required-suites.json, tests/required-controls.json, tools/verification.py (LEDGER_PINS), docs/verification.md
```

### Pattern 1: Literal table, three readers (copy the timer pattern)
**What:** [OBS] `tests/fixtures/sh4/timer_literals.json` has keys `schema, sources, kinds, literals, independence_limit, red_run`; each literal has `id`, `kind` (M manual, S declared, D derived), `fact`, `source{document,section,table,page}`, `value`, `second_source` plus a reason. The C suite holds expected values as constants tagged `/* derived: <name> (...) */`, and `tests/test_timer_metadata.py` `admit()` parses the suite and compares to the JSON, pinning word arrays by digest and requiring the red run to be recorded.
**For Holly:** extend each row with `source_keys` (subset of C, N, L, K, R, M, F, W, X, plus `declared`), `grade` (`vendor`, `community-2+`, `community-1`, `declared`) and `derived` (the name the C constant carries). The model loads the same JSON (`tools/spg_model.py` must not import any other repo tool or C text). Provenance fails on: C constant not in JSON, JSON row without a `derived:` match, model constant differing from JSON, a row with an unknown source key, a bit 3 or bit 4 row with fewer than two lineages, an untagged literal. Counted negative controls plant a wrong value in each reader.
**Lineage grouping (define in the table header):** lineage A = {C, N, L, K, tatest} (Comstedt-credited or Comstedt-derived); lineage B = {M, F, W, X} (emulator authors); R is the vendor manual for the SH-4 half only. [INF] This definition is a project choice; record it as `declared`.

### Pattern 2: Anchor-preserving interrupt insertion
**What:** [OBS] The v0.4 acceptance block is at `src/db_cpu.c` lines 650-657:
```c
if (machine->tmu_wake <= machine->state.retired) {
    tmu_fire(machine);
    if (machine->state.pending_branch == 0U && tmu_request(machine)) {
        machine->intevt = DB_INTEVT_TMU0;
        machine->state.pc = enter_exception(machine, machine->state.pc, DB_VECTOR_INTERRUPT);
        continue; /* entry consumes no budget and no tick; the vector is fetch-checked next */
```
and `tmu_request` (`src/dreamblast.c` 699-702) compares `((machine->tmu_ipra >> 12U) & 15U) > ((machine->sr >> 4U) & 15U) && (machine->sr & DB_SR_BL) == 0U`. [OBS] `tests/test_timer_metadata.py` MUTATIONS anchors `'machine->state.pc = enter_exception(machine, machine->state.pc, DB_VECTOR_INTERRUPT);'`, `'if (machine->state.pending_branch == 0U && tmu_request(machine)) {'` and the `tmu_ipra` compare, each must occur exactly once in the Core, and `tests/fixtures/sh4/float_pins.json` pins the SHA-256 of all 45 anchors (timer 10, paced 25, serial 10) with the rule "a changed anchor needs a recorded reason".
**Recommended design [INF]:** add a separate block before the TMU block, gated by its own `holly_wake`. It fires `tmu_fire` first if the TMU is due (fixed TMU-before-SPG order), then `holly_fire`, then accepts only when `holly_level > SR.IMASK`, `BL == 0`, `pending_branch == 0` and `holly_level >= tmu_candidate` (candidate is `IPRA[15:12]` when `UNF && UNIE`, else 0). If Holly does not accept, control falls to the unchanged TMU block, which accepts only when its own level exceeds IMASK. Truth table: hl > tl accepts Holly; hl == tl accepts Holly (IRL wins the tie); hl < tl and tl > IMASK accepts TMU; hl < tl and tl <= IMASK implies hl <= IMASK so neither accepts for Holly. This equals "highest level wins, IRL wins a tie". The Holly entry call must not reproduce the anchored text verbatim (a second occurrence makes the anchor count 2). Either route the Holly entry through a small `static` helper whose body differs, or accept the replacement route and re-pin with a reason. Pick one in plan 5 and say so in the plan.
**Tradeoff:** insertion costs a few more lines and one extra compare per instruction on the hot path (`holly_wake <= retired`, with `UINT64_MAX` when idle); replacement touches 3 pinned anchors and two test files.

### Pattern 3: Schedule arithmetic (declared, integer only)
**What:** pixel clock 27 MHz, Iclk 200 MHz, one retired instruction = one Iclk, wrap = count+1. With `H = hcount+1`, `V = vcount+1`, `P = H*V` pixels per frame, absolute pixel `n` of an event fires at `t(n) = anchor + ceil(n*200/27)` computed as `(n*200 + 26) / 27` in `uint64_t`. Anchor = `state.retired` at the SPG_LOAD store plus 1 (the `tmu_arm(now + 1U)` precedent). Event pixels for frame `k`: in `= (k*P + in_line*H)`, out `= (k*P + out_line*H)`. STATUS line at retired `r`: `p = (r - anchor)*27/200`, `line = (p / H) % V`; the line field changes at exactly the retired count at which the ISTNRM bit latches, because `t(n) <= r` is equivalent to `n <= floor((r - anchor)*27/200)`. Before LOAD STATUS reads 0 (declared).
**Sanity values [INF, computed this session with six lines of Python; NOT oracles, the executor must derive its own by hand]:** VGA values hcount 857, vcount 524: line = 858 pixels = 6,355.56 so `t(858) = 6,356`; frame `t(450,450) = 3,336,667`; event offsets from the anchor: line 21 at 133,467, line 260 at 1,652,445, line 520 at 3,304,889; 21 to 520 is 499 lines, 3,171,422 retired (the retired value depends on the ceiling, only the 499-line distance may be pinned). A frame is 3.34 calls of `DB_MAX_BUDGET` (1,000,000) [OBS header line 35], so a guest run needs at least 4 calls per frame and tests must say so.
**Overflow:** `n*200` overflows `uint64_t` only beyond about 9.2e16 pixels, but follow `tmu_arm`: disarm (wake = `UINT64_MAX`) when the sum would pass `UINT64_MAX - anchor`.

### Pattern 4: Holly register map (guest side, aligned 32-bit, P2 addresses)
[OBS from upstream ledgers, KOS addresses re-read this session] ISTNRM `0xA05F6900`, ISTEXT `0xA05F6904`, ISTERR `0xA05F6908`; IML2 NRM `0xA05F6910`, IML4 NRM `0xA05F6920`, IML6 NRM `0xA05F6930`; SPG_VBLANK_INT `0xA05F80CC` (`[9:0]` in-line = bit 3, `[25:16]` out-line = bit 4), SPG_LOAD `0xA05F80D8` (`[9:0]` hcount, `[25:16]` vcount), SPG_STATUS `0xA05F810C` (`[9:0]` line). Tracer window = exactly these 9 words; everything else in `A05F6800-A05F6FFF` and `A05F8000-A05F8FFF` stays the existing fault (existing PVR words `0x44 0x48 0x50 0x5C` stay as they are). IML EXT/ERR words, SPG_CONTROL, HBLANK_INT, HBLANK, VBLANK stay unresolved in Phase 22 (Phase 23 pins them as tested stops). Minimum soundness refusals to include now (3 to 6 lines): an IML NRM write with bits outside {3,4}; SPG_LOAD or VBLANK_INT fields that make an event unreachable (line value above `vcount`); a different LOAD while running. These return 0 from the write path with `*fault = DB_STOP_UNSUPPORTED_OPCODE` (same stop `tmu_write` uses, [OBS] `dreamblast.c` 810-812). Breadth testing of all of them is Phase 23.

### Anti-Patterns to Avoid
- **Storing IRL as state.** Derive it from `istnrm & iml`; recompute on every IST/IML write by refreshing `holly_wake`.
- **Clearing ISTNRM on accept.** Hardware does not; the handler clears. Required negative control (uncleared source re-enters).
- **Resolving Holly addresses under `allow_pvr`.** [OBS] `db_read_memory` calls `resolve_memory(..., allow_pvr=1, allow_system=0, ...)` and its generic tail copies from `scene_vram + (address - base)`; a new kind resolved there would read out of bounds. Gate the Holly kind on `allow_system != 0`, like `DB_MEMORY_SYSTEM`, so the host observer refuses it (and `db_read_memory` returns `DB_INVALID_ARGUMENT`).
- **Using the guest's constants from `db_internal.h` in the suite.** Suite addresses are typed from the literal table, so a wrong shared constant cannot pass.
- **Evaluating events lazily at read time.** Catch up at loop top with a `while`; STATUS read uses the closed form, the latch is already current.
- **Symmetric guest values.** in=260, out=21 only; one named symmetric control (in == out) is allowed in the model, not the guest.

## Don't Hand-Roll

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| Exception entry, SPC/SSR/SGR, BL/RB/MD, bank swap, VBR offset | A second entry routine | `enter_exception` (`src/db_cpu.c` 89-95), `set_sr` | Anchors, bank swap and RTE tests already pin it |
| Lazy device time | A tick-per-instruction counter | `tmu_anchor/event/wake` idiom (retired-instruction wake) | Deterministic, split-safe, no per-instruction cost when idle |
| Named-mutant machinery (Phase 23) | New lane code | `tests/mutation_lane.py` `apply_mutation`, `judge` | Exact-once anchors, group-restricted kills already solved |
| Suite registration plumbing | New inventory format | `tests/required-suites.json`, `tests/required-controls.json`, `LEDGER_PINS` | Validated by `tier_contract` and `evidence_contract` |
| Hand-assembled word cross-check | A new assembler path | `tests/fixtures/sh4/system_literals.json` rows and `core:` rows in `timer.json` decode_table, `timer_encoding_crosscheck` pattern | Provenance already maps each word to a decode row |
| Line count | Manual counting | `tests/test_core_bound.py` `measure()` (git-tracked files) | Counts only tracked files: `git add src/db_holly.c` before measuring |
| Float arithmetic for the clock ratio | `double` or `float` | `uint64_t` rational | Source scan fails on forbidden tokens (below) |

**Key insight:** every piece of verification infrastructure this phase needs already exists and validates itself; the work is wiring a new row set into them, and each wiring point has a control that fails loudly if missed.

## Common Pitfalls

### Pitfall 1: Core-bound constants cannot just be edited
**What goes wrong:** [OBS] `tests/test_core_bound.py` hard-codes `STOP = 3150`, `WARN = 2835` and derives the legacy stage tables from them, then asserts literals (`assert LIMITS == {'tracer': 2470, ...}`, `LIMITS20`, `LIMITS21 = {'p21-freeze': STOP, 'p21-final': STOP}`). Changing `STOP` to 3500 breaks those asserts and the old-stage controls; `controls()` also hard-codes 3151/3150 and the public sentence `The Core holds 2,767 lines in src and include against a stop of 3,150 and a warning at 2,835; the public API revision is 6.`.
**How to avoid:** add v0.7 constants (`STOP22 = 3500`, `WARN22 = 3150`) and new stage names (for example `p22-gate`, `p22-tracer`, `p22-final`) next to the frozen legacy tables; make default mode and the sentence regex check use the new pair; rewrite the controls to the new numbers; update the one sentence at `docs/verification.md` line 1074. The sentence must state the live total, so every plan that changes Core line count must update it in the same commit (test fails with "states N lines, measured M").
**Warning signs:** `core_bound` fails with `stale total` or `states ... lines, measured ...`.

### Pitfall 2: New Core file is invisible until tracked and listed
[OBS] `tracked_core_lines()` in `tools/linux_portable.py` uses `git ls-files -z -- src include`; an untracked `src/db_holly.c` is not counted. [OBS] `CMakeLists.txt` line 40 `set(DREAMBLAST_CORE_SOURCES src/db_cpu.c src/db_fpu.c src/dreamblast.c)` must gain the file (this also feeds `_db_core_paths`, the identity inputs and every mutation lane via `--core`). [OBS] three same-source probes include Core `.c` files textually (`tests/test_timer_probe.c` lines 20-23, `tests/test_system_probe.c` lines 10-13, `tests/test_audio_counter.c` lines 2-5: `#include "../src/dreamblast.c"`, `db_cpu.c`, `db_fpu.c`); each needs `#include "../src/db_holly.c"` or links fail on the new symbols. `tests/test_float_pins.py` `CORE_FILES` and `tests/test_float_breadth_pins.py` `CORE_FILES` list the four current files for anchor counting; add `db_holly.c` only if an anchor text lives there (none should).

### Pitfall 3: Forbidden-token and public-text scans cover new files
[OBS] `tests/test_float_pins.py` `FORBIDDEN_TOKENS` (whole-token match, comments included): `float`, `double`, `math.h`, `fenv.h`, `fma`, `fmaf`, `fmal`, `isnan`, `isinf`, `fesetround`, `fegetround`, `nearbyint`, `rint`. Comments in `db_holly.c` must not use the words "float" or "double" ("doubled" is fine). `tests/test_evidence_contract.py` scans public roots for requirement-id shapes (`HOLLY-01`, `SPG-01`), `.planning`, `/Users/`, "criterion", "addendum". Cite sources by URL and pinned revision, not by planning path.

### Pitfall 4: Wake refresh forgotten after register writes
`holly_wake` must be recomputed after every ISTNRM, IML, LOAD and VBLANK_INT write and after each fire, exactly as `tmu_refresh` runs after `tmu_write`. Rule: wake = 0 while `(istnrm & iml_any) != 0` (a request is asserted, retest every instruction so it delivers on the first instruction after BL clears or IMASK drops), otherwise the earlier of the next in/out event times, else `UINT64_MAX`. A stale wake shows as a late or lost interrupt only in split runs, so the split group must sweep around the first event and around each RTE.

### Pitfall 5: Observer and atomicity probes
[OBS] `tests/test_timer_probe.c` header lists `atomic` (a refused write leaves the whole machine struct unchanged) and `observer` (host `db_read_memory` refuses private P4 addresses). New Holly refusals must validate before mutating, and the observer rule must be extended to the Holly window (host read of `0xA05F6900` and `0xA05F810C` must refuse; a Phase 23 probe will pin it, but plan 5 must at least not weaken it).

### Pitfall 6: Naming conflicts in sources, not values
[OBS this session] KOS `asic.h` labels `0xa05f6904` and `0xa05f6908` as `ASIC_ACK_B` ("IRQB ACK register") and `ASIC_ACK_C` ("IRQ9 ACK register"), `ASIC_IRQ9/B/D` are pin codes 9, 11 (B), 13 (D), and `ASIC_IRQ9_A` is `0xa05f6930`. Other sources call the same words ISTEXT and ISTERR. Resolve by address, record the naming difference in the table, and never derive levels from enum order. This is a naming conflict, not an unresolved value conflict, so it does not trigger the stop rule; say that in the table.

### Pitfall 7: Frame time exceeds a run call
A frame is 3.34 M retired and `DB_MAX_BUDGET` is 1,000,000 [OBS header line 35]; a run that must see two vblank-in events needs at least 7 calls (about 6.7 M retired plus setup). The count expectation after N calls is derived from the event times, not from "N/4". Tests must compare cumulative retired against the derived event times.

### Pitfall 8: `FB_R_CTRL` order and refusals are Phase 23
Upstream proposes stopping SPG_LOAD when FB_R_CTRL bit 23 is clear. That is SPG-02 (Phase 23). For the tracer, declare the 27 MHz clock as fixed (independent of FB_R_CTRL) and leave `0xA05F8044` as the existing stored-only word; the guest may write FB_R_CTRL for realism but nothing depends on it.

## Code Examples

Original sketches for the plan to refine, not source to paste. Values shown are placeholders; the executor derives and tags them.

### Time functions (integer only)
```c
/* Declared model: 27 MHz pixel clock against 200 MHz, one retired instruction per Iclk. */
static uint64_t spg_time(uint64_t anchor, uint64_t pixels) {
    return anchor + (pixels * UINT64_C(200) + UINT64_C(26)) / UINT64_C(27); /* ceiling */
}
static uint32_t spg_line(const db_machine *machine, uint64_t retired) {
    if (machine->spg_running == 0U || retired <= machine->spg_anchor) return 0U;
    const uint64_t pixels = (retired - machine->spg_anchor) * UINT64_C(27) / UINT64_C(200);
    return (uint32_t)((pixels / machine->spg_h) % machine->spg_v);
}
```

### Model shape (closed form, independent algorithm)
```python
# tools/spg_model.py: no import of other repo tools or C text; table loaded from tests/fixtures/sh4/holly_literals.json
def event_index(anchor, h, v, line, frame):
    pixels = (frame * h * v) + line * h
    return anchor + -(-pixels * 200 // 27)          # ceiling, Python integers
def status_line(anchor, h, v, retired):
    return (((retired - anchor) * 27 // 200) // h) % v
```
The Core computes events incrementally (next pixel plus `P` per frame); the model computes each frame in closed form. A wrap off by one, a drift after a split or a swapped field shows as a diff. Pin the predicted event table by SHA-256 in the model self-test; add a planted-wrong-wrap control that must disagree with a hand-computed three-frame table.

### Hand-assembled guest skeleton (pattern from `case_timer_tracer_words`)
[OBS] Layout used by the timer tracer: image at `0x8C010000`, VBR = `0x8C00FE00` so VBR+0x600 = `0x8C010400` (handler at word 512), handler literal pool near word 550, mailbox `0x8C020000`, SR loaded with MD set and IMASK chosen, handler uses bank-1 R0-R7 with its own constants through `MOV.L @(disp,PC)`, `RTE` with a `NOP` slot. Frame-counting guest: `LDC` VBR; write `SPG_VBLANK_INT = (21<<16)|260`; write IML6 NRM = `0x00000008`; write `ISTNRM = 0x18` (clear stale bits); write `SPG_LOAD = (524<<16)|857` last (it starts the SPG); lower IMASK below 6 with `LDC SR`; `BRA` self loop. Handler: load count, add 1, store to the mailbox, write `0x00000008` to ISTNRM, `RTE`/`NOP`. Variants patch data halfwords only (masked variant: IML6 NRM = 0; uncleared variant: handler's ISTNRM write replaced by NOP; constant-STATUS control is a host-side check that two STATUS reads at different retired counts differ).

## Runtime State Inventory

Not applicable. This is an additive feature phase, not a rename or migration. [VERIFIED: no existing Holly or SPG state exists; `machine->scene` profile string lists `Holly-INTC,VBlank` as unsupported at `src/dreamblast.c` 250, read this session.]

## State of the Art

| Old Approach | Current Approach | When Changed | Impact |
|--------------|------------------|--------------|--------|
| TMU0-only interrupt request path (`tmu_request`) | Highest-level select across IRL (Holly) and TMU0 | This phase | Same entry, new priority rule |
| Core bound 3,150 (v0.6) | 3,500 stop, warn 3,150 | Roadmap v0.7 | Constants live in `tests/test_core_bound.py` and one docs sentence |
| 64 required suites (47 portable, 17 local) [OBS `docs/verification.md` 557, 607] | About 67 after Phase 22 (3 portable added) | This phase | `tier_contract` computes counts; update the inventory sentence |

**Deprecated/outdated:** the scene profile's `Holly-INTC,VBlank` tokens stay (scene frozen); the video profile string drops them and adds tokens (`SPG-time-synthetic`, `SPG-wrap-declared`, `Holly-sources-other-than-vblank`, `interlace-PAL`, `HBlank`, `SPG-STATUS-bits-10-31`, `SPG-reset-values`, `spurious-INTEVT-0`; from the semantics report).

## Plan Shape (recommended, for the planner)

Order is fixed by the CONTEXT hard gate. Waves are sequential, one executor at a time.

| # | Plan (as a user story) | Core edit | Creates / modifies | Done when |
|---|------------------------|-----------|--------------------|-----------|
| 22-01 | Bound and inventory plumbing, then the literal table with source keys, grades, `derived:` tags, lineage definition, claim wording and independence limit | none | `tests/test_core_bound.py` (new constants, controls), `docs/verification.md` sentence, `tests/fixtures/sh4/holly_literals.json`, `tests/test_holly_metadata.py` provenance group, CMake row, `required-suites.json`, `required-controls.json`, `LEDGER_PINS` append | provenance suite green and a planted wrong value fails; `core_bound` green at 2,767 |
| 22-02 | Independent model and self-test, predicted event table pinned | none | `tools/spg_model.py`, `tests/test_holly_model.py`, pin file or section of the JSON | model self-test green; planted wrong-wrap control rejected; committed before any Core line |
| 22-03 | Stop rule on bits 3 and 4, then fresh-context re-derivation of three random rows | none | gate record (stop verdict, keys per bit, conflicts), red-run record | verdict PASSED or the owner is asked |
| 22-04 | Run real `video.s` with register writes logged (input to Phase 24 only) | none (scratch probe, scratch Core copy only if PREF must be stepped) | research record under the phase directory; nothing downloaded is committed | log lists every Holly/PVR/SPG store with values and order |
| 22-05 | Core tracer: one level-6 vblank into a counting handler | yes (`db_holly.c`, profile, window, run-loop block, 3 probe includes, CMake) | Core files above | tracer guest counts, masked twin does not, line total recorded |
| 22-06 | Suite breadth for the tracer slice: groups, accept matrix, ack, latch, re-entry, split, reset, isolation, controls | no | `tests/test_holly_state.c`, `tests/fixtures/sh4/holly.json`, ledger lines | all groups green, controls counted |
| 22-07 | Pin repair, docs section, README limits, final line record, API revision decision | docs and pins only | `float_pins.json`/anchors if touched, `tests/test_api.c` if revision changes, `docs/verification.md` Holly section, README limit sentence | full tier green, line total within 3,500 |

[INF] This is seven plans; if the tracer plan (22-05) or the suite plan (22-06) cannot fit one executor, the CONTEXT stop rule applies, not a silent split. 22-02 and 22-03 are independent of each other after 22-01 and can be reordered, but both precede 22-05. Plan 22-04 needs network once (fetch of `video.s` by hash) and the retained binutils; if either is unavailable, record it as unavailable and continue (it is input to Phase 24 only).

### Stop-rule evidence audit for bits 3 and 4 (VER-03), status entering the gate
| Claim | Evidence that exists | Gap |
|-------|---------------------|-----|
| ISTNRM bit 3 = vblank-in, bit 4 = vblank-out | [CITED: KOS `asic.h` at `9cb0ce9e`, WebFetch this session] `ASIC_EVT_PVR_VBLANK_BEGIN 0x0003`, `ASIC_EVT_PVR_VBLANK_END 0x0004`, register `0xa05f6900+4*regnum`, "bottom integer is the bit index"; [CITED: NEXT5 ledger] F, M, W, X agree (not re-read: emulator source is not read by this research) | Lineage A has only K for the bit names; [OBS this session] pinned Linux `sysasic.h` names only `HW_EVENT_VSYNC (HW_EVENT_IRQ_BASE + 5)` and no bit 3 or 4; pinned NetBSD `sysasic.c` and `sysasicvar.h` define no vblank events |
| Bit 3 at SPG_VBLANK_INT `[9:0]`, bit 4 at `[25:16]` | NEXT5: C, N, K, F, M, W, X agree on the field layout; mapping to bits comes from K plus the emulators | Same: the field-to-bit link is K plus lineage B |
| `tatest` (Comstedt) polls bit 3 and writes `0x08` to `0xA05F6900` | [CITED: V07-OUTSIDE report, hash-pinned download] | Same lineage as K; corroborates bit 3 only, not bit 4 |
**Reading:** the rule can be met only if "two lineages" means K (lineage A) plus at least one emulator (lineage B), with the independence between K and the emulators unproven [INF]. The gate plan must state this reading in the table header, grade the rows `community-2+`, and put the question to the owner if it is not acceptable. If reviewers hold that K plus emulators is one lineage, the phase stops: that is the intended, cheap failure.

## Assumptions Log

| # | Claim | Section | Risk if Wrong |
|---|-------|---------|---------------|
| A1 | "Struct change" in the stop rule means a public struct (`db_snapshot`, `db_profile`, `db_run_result`, `db_framebuffer_snapshot`, ...), not new private fields in `db_machine`. Roadmap wording: "no struct change, no snapshot fields". | Summary, Plan Shape | If it includes `db_machine`, the tracer cannot be built and the phase stops immediately |
| A2 | K plus one emulator counts as two lineages for the VER-03 rule | Stop-rule audit | If not accepted, the phase stops and asks the owner (intended behaviour) |
| A3 | Keeping the public header untouched in Phase 22 (private profile id) is acceptable; the `DB_VIDEO_PROFILE_ID` macro and any revision 7 move to Phase 23 | Alternatives, Plan 22-07 | If the owner wants the macro now, update the pinned header digest in `float_pins.json` and the revision checks in `tests/test_api.c`, `tests/test_core_bound.py` sentence, `tests/test_float_pins.py` |
| A4 | The insertion design (Pattern 2) is acceptable even though CONTEXT says "one interrupt-select function replaces the TMU-only request path" | Pattern 2 | If the planner insists on replacement, three timer anchors and their pinned digests must be edited with recorded reasons; behaviour is the same |
| A5 | Minimal soundness refusals (mask bits outside {3,4}, unreachable lines, different LOAD while running) are implemented in Phase 22, tested in breadth only in Phase 23 | Pattern 4 | If deferred entirely, a guest could store a mask bit 5 or an unreachable line and hang silently in Phase 22 tests |
| A6 | The sanity numbers (6,356, 3,336,667, 133,467, 1,652,445, 3,304,889, 3,171,422) are correct arithmetic of the declared model | Pattern 3 | They only seed a cross-check; the independent model and hand derivations are authoritative |
| A7 | A local-tier assembler crosscheck for the Holly guest is optional in Phase 22 | Open Questions | Without it the guest words are checked only against decode rows, not an assembler |

## Open Questions (RESOLVED)

1. **Replacement versus insertion for the interrupt select.** RESOLVED. Insertion (Pattern 2) is approved by the owner; CONTEXT "Amendments after plan check" records it as behaviourally the locked single selection rule. Plan 22-05 carries it (a separate Holly block before the unchanged TMU block that fires the TMU first), with the three timer anchors left byte-identical.
2. **Public profile id and API revision at the tracer.** RESOLVED. No header edit in Phase 22; the profile id is a private string. Phase 23 decides the public macro and revision 7. The statement "revision 6 stays through the tracer" is recorded with evidence in the closeout plan (22-10, record file 22-10-API-REVISION.md).
3. **Does the Phase 22 guest write FB_R_CTRL?** RESOLVED. Yes: the tracer guest makes one store of a declared value to the existing stored-only word (table rows addr-fb-r-ctrl and guest-fb-r-ctrl-store, value 5, no semantics, no order enforced by the Core). Plan 22-01 writes the rows; plan 22-05 puts the store in the guest. Order and refusals around FB_R_CTRL are Phase 23 (SPG-02).
4. **Local-tier crosscheck now or in Phase 23?** RESOLVED. Deferred to Phase 23, where the compiled video guest needs the retained binutils anyway. In Phase 22 the guest words are checked against decode rows and pinned by digest only; plan 22-07 records the deferral in the provenance record and the closeout docs section states it, so it is not read as covered.
5. **Where the register-write log of `video.s` lives.** RESOLVED. A research record in the phase directory with values and order only (plan 22-04); the fetched source and assembled image stay in an ignored build directory.

## Environment Availability

| Dependency | Required By | Available | Version | Fallback |
|------------|------------|-----------|---------|----------|
| C compiler (`cc`, Apple clang) | Core, suites | yes | 21.0.0 [OBS] | none needed |
| CMake and CTest | build, suites | yes | 4.4.3 [OBS] | none |
| Python 3 (`python3 -I`) | model, provenance, drivers | yes | 3.15.2 [OBS] | none |
| `sh-elf-as`, `sh-elf-gcc` on PATH | assembler crosscheck | no (not on PATH) [OBS] | - | retained toolchain under an ignored build directory (`tools/sh4-toolchain.json`; `build-phase9/` present [OBS]); portable tier does not need it |
| Network (one fetch of `video.s`, hash-pinned) | plan 22-04 | not probed | - | record 22-04 as unavailable and continue; it only feeds Phase 24 |
| Existing `build/` directories | warm builds | many present | - | use a fresh `DREAMBLAST_BUILD_DIR` per plan |

**Missing with no fallback:** none for Phase 22 code and tests.
**Missing with fallback:** SH-4 binutils on PATH (use the retained toolchain or skip the optional crosscheck).

## Validation Architecture

> `workflow.nyquist_validation` is `true` [OBS `.planning/config.json`].

### Test Framework
| Property | Value |
|----------|-------|
| Framework | C suites registered with CTest (JUnit consumed by `tools/check.py`), plus `python3 -I` suites with `if not __debug__: raise` |
| Config file | `CMakeLists.txt`, `tests/required-suites.json`, `tests/required-controls.json` |
| Quick run command | `python3 -I tests/test_holly_model.py && python3 -I tests/test_holly_metadata.py --group provenance && python3 -I tests/test_core_bound.py` (cheap checks first, per CONTEXT) |
| Single group | `build/db-holly-state --group <name>` (suite takes `--group NAME`, prints `GROUP NAME pass checks=N`; failure prints `FAIL group=<g> row=<r> ...`) |
| Build + subset | `cmake -S . -B build-p22 -DBUILD_TESTING=ON -DDREAMBLAST_TIER=portable && cmake --build build-p22 && ctest --test-dir build-p22 -C Release -R "holly|core_bound|timer_|system_|paced_|serial_|float_pins|float_breadth_pins|evidence_contract|tier_contract|api_contract" --output-on-failure` |
| Full suite command | `DREAMBLAST_BUILD_DIR=build-p22 sh scripts/check.sh` (full tier, driven by `tools/check.py`: configure, build, inventory check, portable then local suites, evidence); portable only: add `-DDREAMBLAST_TIER=portable` [OBS `tools/check.py` `tier_arguments`] |
| Sanitizers | `DREAMBLAST_BUILD_DIR=build-p22-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` (serial after Release) [OBS `docs/verification.md` 138-139] |
| Measured cost context | [OBS docs] 47 portable suites 62.6 s, 17 local 9.7 s; run in the background |

### Phase Requirements -> Test Map
| Req ID | Behavior | Test Type | Automated Command | File Exists? |
|--------|----------|-----------|-------------------|-------------|
| HOLLY-01 | Read ISTNRM, write-1-clear bits 3/4 (write 0 keeps, other bit untouched), IML2/4/6 NRM store bits 3/4, latch while masked, unmask after latch delivers, ISTEXT/ISTERR ignore writes | C suite groups `bits`, `ack`, `latch`, `negatives` | `build-p22/db-holly-state --group ack` etc. | no, Wave 0 |
| HOLLY-02 | INTEVT 0x320/0x360/0x3A0 at VBR+0x600, level > IMASK strict, BL deferral, delay-slot deferral, IMASK unchanged, highest level wins, IRL beats TMU0 tie, uncleared source re-enters | groups `levels`, `accept-matrix`, `priority`, `entry-state`, `slot`, `reenter` | `build-p22/db-holly-state --group accept-matrix` | no, Wave 0 |
| SPG-01 | One in and one out event per frame at programmed lines, asymmetric pairs (260/21 and a second pair), STATUS line closed form, line change and latch on the same retired count, 21-to-520 distance (499 lines), no drift over at least 3 frames, split calls | groups `schedule`, `status`, `split`; model diff | `build-p22/db-holly-state --group schedule` and `python3 -I tests/test_holly_model.py` | no, Wave 0 |
| VER-01 | Table read by C suite, model and JSON; planted wrong value fails each; `derived:` tag lint; model events pinned by hash | provenance group + model self-test | `python3 -I tests/test_holly_metadata.py --group provenance`; `python3 -I tests/test_holly_model.py` | no, Wave 0 |
| VER-03 | Per-bit lineage list, conflict list, stop verdict recorded; unlicensed corpus not admitted | provenance group asserts the gate record fields; rights block like `RIGHTS` in timer metadata | same provenance command | no, Wave 0 |
| (frame guest) | Count correct over several calls; masked twin does not count; wrong expected count, constant STATUS, uncleared source controls fail with `CONTROL ...` lines | C suite group `guest` and `controls` | `build-p22/db-holly-state --group guest` | no, Wave 0 |
| (regression) | Scene, program, diagnostic profiles unchanged (refusal baselines, dormant equivalence, timer suite, float/pins) | existing suites | `ctest -R "timer_state|system_state|dormant_equivalence|paced_state|serial_capture|fpu_state|float_pins"` | yes |

### Sampling Rate
- **Per task commit:** the quick run command (model, provenance, core_bound; seconds).
- **Per Core-touching task:** build, then `db-holly-state` for the touched group plus `ctest -R "timer_state|timer_state_probe|system_state|system_state_probe|api_contract|core_bound"`.
- **Per wave merge:** portable tier of `scripts/check.sh` (background), then sanitizer build serially.
- **Phase gate:** full tier green, plus sanitizer run, before `/gsd-verify-work`; record check cost with `DREAMBLAST_DELIVERY_WAIT_SECONDS` only if measured.

### Wave 0 Gaps (all must exist before the Core edit, in gate order)
- [ ] `tests/fixtures/sh4/holly_literals.json` - the one table (rows: addresses, bit 3/4 wiring, field layout, write-1-clear, latch, IML to level to INTEVT, acceptance rule, declared clock/wrap/phase rows, distance 499 lines)
- [ ] `tools/spg_model.py` and `tests/test_holly_model.py` - model, self-test, hash-pinned event table, planted-wrong-wrap control
- [ ] `tests/test_holly_metadata.py` (provenance group; optional crosscheck group) and `tests/fixtures/sh4/holly.json`
- [ ] `tests/test_holly_state.c` red run recorded against the pre-Holly Core: expected first failure is `db_create` of the video profile returning `DB_UNSUPPORTED` (record command, exit code and the printed `FAIL group=...` line in the table's `red_run`, as `timer_literals.json` does)
- [ ] `tests/test_core_bound.py` new constants and controls (Pitfall 1); `docs/verification.md` inventory and bound sentences
- [ ] `tests/required-suites.json` (add `holly_model`, `holly_provenance`, `holly_state`; optional local `holly_encoding_crosscheck`), `tests/required-controls.json` lines, a new `LEDGER_PINS` element (digest, entry count, reason) in the same commit as each ledger change [OBS rule at `tools/verification.py` 569-571: never edit or reorder earlier elements]
- [ ] CMake: `add_test` rows beside lines 133-142 and 179-181 patterns; the C suite target links `dreamblast_core`
- Framework install: none.

**Controls that must exist (per CONTEXT negative controls):** wrong expected count (suite expectation altered by one), constant STATUS (a variant whose STATUS read does not advance must fail the status group), uncleared source re-entry (handler word replaced by NOP must produce re-entry growth bounded by budget and be detected), masked twin does not count, planted wrong literal in each of C, model and JSON, bit swap and field swap in a model self-test. Each prints a `CONTROL name reason=...` line registered in the control ledger.

## Security Domain

`security_enforcement` is not set to false [OBS config has no such key], so this section applies.

### Applicable ASVS Categories
| ASVS Category | Applies | Standard Control |
|---------------|---------|-----------------|
| V2 Authentication | no | - |
| V3 Session Management | no | - |
| V4 Access Control | no | - |
| V5 Input Validation | yes | Guest register writes are untrusted: validate before mutating, refuse with `DB_STOP_UNSUPPORTED_OPCODE` and an unchanged machine (atomic-refusal probe pattern) |
| V6 Cryptography | no | - |
| V12 Resources | yes | Bounded catch-up loop, `uint64_t` saturation like `tmu_arm`, no host clock, no allocation in the run path |

### Known Threat Patterns
| Pattern | STRIDE | Standard Mitigation |
|---------|--------|---------------------|
| Guest programs a degenerate frame (hcount 0, vcount 0) causing an event storm | Denial of service | Catch-up is a `while` over due events; frame pixels `P >= 1`; per-call budget still bounds work; consider refusing `H*V` below a stated minimum as part of the soundness refusals (Open decision for the planner, label as declared) |
| Event line above `vcount` fires in a later frame misaligned | Tampering (silent wrong state) | Validate at LOAD, refuse otherwise |
| Overflow in `n*200` or `anchor + span` | Tampering | Saturate and disarm like `tmu_arm`; test near `UINT64_MAX` is cheap in a same-source probe (Phase 23) |
| Host read of Holly state through the observer | Information disclosure (determinism leak) | Resolve the kind only for guest access (`allow_system`) |
| Downloaded `video.s` or tool output treated as trusted | Tampering | Hash-pinned fetch, offline assemble, data only, nothing executed outside the owned driver, never committed (existing `outside_program.py` rules) |

## Sources

### Primary (HIGH confidence, read this session)
- Repo: `src/db_cpu.c` (lines 1-8, 74-95, 625-660, 1070-1145), `src/dreamblast.c` (1-330, 655-831), `src/db_internal.h` (full), `include/dreamblast/dreamblast.h` (full; lines 1-42 via Read), `CMakeLists.txt` (95-225), `tests/test_core_bound.py` (full), `tests/mutation_lane.py` (full), `tests/test_timer_metadata.py` (1-260), `tests/test_timer_state.c` (1-140, `main`), `tests/test_timer_probe.c` (header), `tests/test_float_pins.py` (header, 295-380), `tests/test_evidence_contract.py` (1-60), `tests/required-suites.json`, `tests/required-controls.json`, `tools/verification.py` (222-260, 495-620), `tools/check.py` (1-140), `tools/linux_portable.py` (`tracked_core_lines`), `tools/float_model.py` and `tests/test_float_model.py` (heads), `tests/fixtures/sh4/timer_literals.json`, `float_pins.json`, `docs/verification.md` (557, 598-613, 1074-1088), `.planning/config.json`, `.planning/ROADMAP.md` Phase 22.
- Upstream research: `V07-GAME-PLAN.md`, `V07-HOLLY-SEMANTICS.md`, `V07-VERIFICATION.md`, `V07-OUTSIDE-PROGRAM-GUEST.md`, `NEXT5-HOLLY-SOURCES.md`.

### Secondary (MEDIUM confidence, fetched this session; community SDK/OS headers, not emulators)
- [KallistiOS `asic.h` at `9cb0ce9e`](https://github.com/KallistiOS/KallistiOS/blob/9cb0ce9eb1da814d55d7a069c77188daee61be72/kernel/arch/dreamcast/include/dc/asic.h): event codes, register addresses, IRQ pin codes, ACK naming.
- [Linux `sysasic.h` at `19cc08c1`](https://github.com/torvalds/linux/blob/19cc08c1a6a650f8e54c0461ff198be6448f425d/arch/sh/include/mach-dreamcast/mach/sysasic.h): only `HW_EVENT_VSYNC` (IRQ base + 5); no bit 3 or 4.
- [NetBSD `sysasic.c`](https://github.com/NetBSD/src/blob/6eadf263fc2f77e2f07532984b05e8061109d751/sys/arch/dreamcast/dreamcast/sysasic.c) and `sysasicvar.h` at `6eadf263`: base addresses `SYSASIC_INTR_ST 0xa05f6900`, `SYSASIC_INTR_EN(level) (0xa05f6910 + ((level) << 4))`; no vblank events.

### Tertiary (LOW, carried from upstream, not re-read)
- Emulator behaviour (Flycast, MAME, WashingtonDC, lxdream) as recorded in `NEXT5-HOLLY-SOURCES.md` and `V07-HOLLY-SEMANTICS.md`; no emulator source was read for this file. SH7750 Rev. 7.02 sections cited by the semantics report (Table 19.3, Table 19.5, 19.4.1) were not re-opened this session.

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH, no new dependencies, all tools probed.
- Architecture and plan shape: HIGH for repo integration points (read this session); MEDIUM for line growth (upstream estimate +180 to +300, not measured).
- Pitfalls: HIGH for the pin and scan hazards (each read in source); MEDIUM for Holly semantics (community grade).
- Stop-rule outlook: MEDIUM-LOW, the lineage reading is a decision the owner may have to confirm.

**Research date:** 2026-12-05
**Valid until:** 2026-12-19 (repo pins move with every phase commit; re-read `tests/test_core_bound.py`, `float_pins.json` anchors and `LEDGER_PINS` at plan time)
