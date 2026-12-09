# Phase 13: TMU0 Timer Interrupt - Research

**Researched:** 2026-11-23
**Domain:** SH7750-family TMU0 (timer) and INTC (IPRA) acceptance on a lazy retired-instruction time model in a portable-C deterministic Core
**Confidence:** HIGH for manual literals and code anchors (read this session); MEDIUM for design recommendations, effort and lane-cost estimates

Labels: [OBS] observed this session (file read, command run, manual page read); [INF] inference; [UNK] unknown; [S] declared model choice (not a hardware claim).
Provenance: [VERIFIED: file:lines] = file opened this session and the value quoted beside the claim. [CITED: SH7750 pN] = SH7750/SH7750S/SH7750R Group Hardware Manual R01UH0456EJ0702 Rev. 7.02 (Sep 24, 2013), page N of 1076, read from a local text extraction of the PDF this session (PDF sha256 `eb4fc675a4414b453e84b7c67098677289cc1913a66105e6b4b484f10fa091ef`, 6,026,254 bytes; the extraction's first page states the document number and revision). [ASSUMED] = not verified here.
Independence limit (carried, QUAL-03): every literal is author-derived from one document; no hardware or third-party emulator result was consulted.

<user_constraints>
## User Constraints (from CONTEXT.md)

### Locked Decisions

**Profile, API and identity**
- **D-13-01:** Extend `dreamcast-direct-load-scene` additively and dormant (same placement as D-12-01): a guest that never writes TMU0/IPRA sees byte-identical state, retired and stop behavior; the diagnostic profile is unchanged. Keep API revision 5 with no new public type, enum, stop code, snapshot field or function; `unsupported`/limit strings gain tokens (for example `retail-timing,TMU1-2,Holly-INTC,VBlank,SLEEP,cycle-accurate`). — **Reversibility:** costly — the scene id and revision 5 are pinned across fixtures, hosts and about 14 files.
- **D-13-02:** Phase 12's dormant-equivalence suite is re-run unchanged as the first Phase 13 gate (no new recording needed unless an existing program changes); new P4 addresses extend the Phase 12 refusal matrix tables in the phase's own new files, never in hash-pinned files.
- **D-13-03:** First Phase 13 task adds the explicit `DB_MEMORY_SYSTEM`/P4 refusal in `db_read_memory` as defense in depth (12-REVIEW IN-04), with a test that fails cleanly (not by crash) when the observer's `allow_system` literal is flipped.

**Synthetic time model**
- **D-13-04:** Declared model [S literals, never hardware timing]: Pck = Iclk/4 and one Iclk per retired instruction, so TCNT0 decrements once per 16 retired instructions at TPSC /4, 64 at /16 and 256 at /64. A period is TCOR+1 ticks. The constants live in one source constant and a separate test uses the literal 16/64/256, never the macro. The model appears in docs and in the limit strings as not cycle-accurate. — **Reversibility:** costly — exact retired indices become pinned oracle literals and documented behavior.
- **D-13-05:** Lazy anchor (no per-instruction tick): store `anchor_retired`, `tcnt_at_anchor` and one `next_underflow_retired`; derive TCNT from `state.retired` on a P4 read; resync on any TSTR/TCR/TCOR/TCNT write and when the event fires. Hot path adds one compare (`next_event <= retired`, UINT64_MAX when idle). State is rebuilt by `initialize()` (reset and `db_load`). Arithmetic is `uint64_t` (TCOR+1 and tick math) and must survive TCOR=0xFFFFFFFF and retired near UINT64_MAX.
- **D-13-06:** Start phase: counting begins when the TSTR write that sets STR0 retires; the first decrement occurs 16/64/256 retired instructions later (by prescaler). TCNT reads return the value as of the retired count before the reading instruction (manual 12.5.3 pre-decrement rule). Writes to TCOR/TCNT/TCR while running resync deterministically from the write instant and are documented, not refused. Each literal is labeled M (manual) or S (declared model); an S failure means the declared model changed, not hardware.
- **D-13-07:** UNF is a flag: underflows while UNF=1 coalesce; the guest clears it by writing 0; a write of 1 is a no-op (SH7750 12.5.2 quirk, as NEXT4 treated it). TMR-04 wording was clarified in REQUIREMENTS.md: one interrupt acceptance per UNF set-and-accepted, not per underflow. UNIE=1 with UNF=1 re-enters after RTE (an uncleared-UNF negative control).

**Interrupt acceptance and registers**
- **D-13-08:** Acceptance follows Phase 12's entry rule A at the top of the run loop: only when `pending_branch==0`, level (IPRA TMU0 nibble, bits 15:12) is greater than SR.IMASK, and SR.BL is clear; BL=1 holds the request pending until BL clears. Entry saves SPC=PC (already the branch destination after a delay slot), SSR=SR, SGR=R15, sets INTEVT=0x400 and MD=RB=BL=1 with the R0-R7 bank swap, and jumps to VBR+0x600; it consumes no budget and no ticks. SR.IMASK is not modified by entry (verify against the manual in research). `run(a)+run(b)` equals `run(a+b)` by construction.
- **D-13-09:** P4 additions, scene profile only, exact width and alignment: TSTR 8-bit FFD80004, TCOR0 32-bit FFD80008, TCNT0 32-bit FFD8000C, TCR0 16-bit FFD80010, IPRA 16-bit FFD00004. Reset values per manual (TCOR/TCNT 0xFFFFFFFF, TCR/TSTR/IPRA 0). IPRA stores 16 bits as written; only the TMU0 nibble has effect. TOCR, TMU1/TMU2 registers and any other width or neighbour address keep their prior LOAD/STORE_FAULT behavior in both profiles with before/after tests (extending the Phase 12 matrix approach).
- **D-13-10:** TPSC values other than /4, /16, /64 (and TCR bits outside UNF, UNIE, TPSC) are an explicit unsupported refusal at the TCR write (atomic, named stop UNSUPPORTED_OPCODE with a documented token), not silently stored.

**Verification and delivery**
- **D-13-11:** Manual literals first: a Phase 13 literals file with manual section/table citations and `second_source` fields is committed before any `src/` edit, with an ad hoc red run, exactly as Phase 12 (D-12-14). Independence limit stays author-derived (QUAL-03).
- **D-13-12:** Include a Core mutation lane in the portable suites: at most 10 exact-once textual mutations of a scratch copy of the Core (0x600 to 0x400, `>` to `>=` on IMASK, divisor /4 to /16, no reload, SPC off by 2, bank not swapped on RTE or entry, accept in a delay slot, UNF not coalesced, resync dropped) each required to fail the suite; a mutation that does not apply exactly once fails the lane. Phase 12's ad hoc 75-mutant review harness found real test gaps; this makes it a retained check.
- **D-13-13:** Plan 13-01 is a tracer: IPRA + TSTR/TCOR0/TCR0 program, one underflow interrupt with INTEVT 0x400, SPC and exact first-underflow retired index (S), period 16*(N+1), RTE return, through the public API and the installed/relocated consumer. Plan 13-02 is breadth: TPSC /16 and /64, UNF/UNIE/IPRA/BL/IMASK controls, TCNT reads, resync writes, split sweep, reset and two-instance isolation, mutation lane, same-source probe for hidden state, docs and `unsupported` tokens, benchmark before/after.
- **D-13-14:** Gate G13: split equality plus every mutation caught; stop for owner rescope if the lazy anchor needs a general scheduler, Holly routing is required, or Core insertions exceed the 1,200-line bound. The bound counts inserted lines in `src/` and the header against the f7c0729 baseline (Phase 12 used 183); tests do not count. Report the measured number and the total-lines figure.

**Decided autonomously**
- [Delivery] Q: "Where do the new tests and fixtures live?" → Selected: "New files (system-timer suite, literals JSON, consumer program) following the Phase 12 pattern; never hash-pinned files" — files are renamable with one inventory edit.
- [Tests] Q: "How are interrupt and timer guests assembled?" → Selected: "Hand-assembled word arrays with an id comment per word, cross-assembled with local sh-elf-as in the local tier" — test fixtures only.
- [Handoff] Q: "How are agents sequenced and where do commits land?" → Selected: "One executor, artifact-first, on a gsd/phase-13 branch because main is protected for the commit guard, then fast-forward main after verification" — an execution policy.
- [Docs] Q: "Where is the time model documented?" → Selected: "A Phase 13 section in docs/verification.md plus the limit strings" — prose is editable.
- [Probe] Q: "How is hidden timer state observed?" → Selected: "Guest stores to RAM plus a same-source private probe (as test_system_probe.c)" — test-only.

### Claude's Discretion
- Internal field names, helper structure and exact assembly layout of the timer guests within the decisions above.
- Whether the mutation lane is one Python script or a CTest-registered suite, provided it lands in the portable tier.

### Deferred Ideas (OUT OF SCOPE)
- TMU1/TMU2, TOCR, input capture, Holly/ASIC and VBlank interrupt routing, SLEEP with idle fast-forward, a general event scheduler, hardware-cycle timing: out of v0.4.
- README scene-profile text and docs/verification.md private-path cleanup: Phase 14 documentation.
- Splitting `src/dreamblast.c`: start of v0.5.
</user_constraints>

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|------------------|
| TMR-01 | Program TSTR, TCOR0, TCNT0, TCR0 (UNF, UNIE, TPSC /4 /16 /64); observe auto-reload counting, UNF set/clear and TCNT0 reads with cited, independent literals | Manual literal table (Table 12.2 p.339, 12.2.2-12.2.6 pp.342-349, 12.3.1 p.350, 12.5 pp.355-356); data model and read-as-of rule; S literal recipe |
| TMR-02 | Take the TMU0 underflow interrupt (INTEVT 0x400, VBR+0x600) only when the IPRA level exceeds SR.IMASK and SR.BL is clear; masked, blocked, uncleared-UNF cases each have a distinct negative control | Acceptance rule verified at pp.180, 182, 834, 836, 843; control table (distinct observed reasons); mutation lane |
| TMR-03 | Declared, labeled synthetic time model pinned by a test, separate from budget, snapshot and audio units, present in unsupported/limit strings as not cycle-accurate | Model constants and S literals, token plan, audio/snapshot independence check, docs section |
| TMR-04 | Identical results across split runs, reset and two instances; budget exhaustion never loses or duplicates an acceptance (one acceptance per UNF set-and-accepted; coalescing) | Boundary algorithm, split sweep windows, same-source probe, level-sensitive request finding (12.4 p.355) |
</phase_requirements>

## Summary

The SH7750 manual supports every CONTEXT decision that can be checked against it. TMU0 addresses, widths and reset values (Table 12.2, p.339), the TCR bit layout and TPSC encodings (pp.346-349), UNF write semantics (p.347), the underflow-request rule (p.355), IPRA TMU0 nibble bits 15:12 and INTEVT H'400 (Table 19.5, p.834), the vector VBR+H'600 (Table 5.2, p.153), the acceptance rule IMASK < level with BL=0 (p.180, p.843), pending while BL=1 (p.182) and "IMASK is not changed by acceptance" (p.843 note 1, p.831) were all read. Nothing needs FPU, MMU, cache or Holly/ASIC, so the G13 rescope triggers for sourced behaviour are not hit. Two model literals are not manual text and must be labeled S, not M: the period TCOR+1 ([INF]; the manual never states "+1", p.352 Fig 12.3 only) and the start phase (the manual is silent).

The Core change is small: one lazy timer state block, six P4 registers in the existing private `DB_MEMORY_SYSTEM` kind, one boundary check at the run-loop top, and an entry helper shared with TRAPA. Estimated 180-300 inserted lines [INF], on top of Phase 12's 183 (measured now: `183 9 src/dreamblast.c`, no header change [OBS]); the 1,200-line insertion bound is not at risk. Baseline this session: canonical check PASS, 28/28 suites, CTest 15.38 s in a fresh gitignored build directory [OBS].

Six findings sharpen or flag CONTEXT wording (table below). The one that matters most: "resync on any TSTR/TCR/TCOR/TCNT write" must not reset the tick phase for writes that only clear UNF or leave STR0 unchanged, otherwise every ISR that clears UNF stretches the period by its own latency and the Phase 14 paced guest drifts. The manual itself allows clearing UNF and writing TSTR while counting (12.5.1, p.355).

**Primary recommendation:** keep D-13-04..14; adopt the phase-preserving re-anchor (F1), the "anchor = retired+1" definition (F2), fault-before-acceptance order (F3) and TSTR bit refusal (F4); write `timer_literals.json` and an unregistered `tests/test_timer_state.c` with an ad hoc red run before any timer-behaviour `src/` edit; land IN-04 first as a behaviour-neutral hardening; register five suites (28 to 33) with the same-commit inventory pin rule.

## Findings that flag or sharpen CONTEXT (read first; flag, not override)

| # | Finding | Evidence | Recommended handling |
|---|---------|----------|----------------------|
| F1 | **Phase drift.** If "resync" resets the tick phase, an ISR that clears UNF (a TCR write) at latency L shifts every later underflow by `L mod div`, so the period between entries depends on handler timing. The manual allows UNF clear and TSTR writes while counting and says other TCR bits must not change when doing so. | [CITED: SH7750 p.355 12.5.1] "the timer start register (TSTR, TSTR2) can be written to, and the underflow flag (UNF) ... can be cleared while the count is in progress. When the flags (UNF, ICPF) are cleared while the count is in progress, make sure not to change the values of bits other than those being cleared." | Re-anchor with the phase preserved for writes that do not change the counter (UNF clear, UNIE, TSTR with STR0 unchanged, TCOR). Restart phase at the write's retirement only for STR0 0 to 1, a TCNT write, and a TPSC change. Pin with an S literal and a negative control: entry retired indices form an arithmetic progression of `16*(TCOR+1)` regardless of handler latency. |
| F2 | **Off-by-one on the anchor.** During execution of an instruction `state.retired` is still the count before it; `++machine->state.retired` happens at the end of the iteration. The TSTR store that starts counting executes at `retired == s`, so the anchor must be `s+1`. A TCNT read executing at `retired == r` sees ticks `floor((r-anchor)/div)`, which is exactly the "as of before the reading instruction" rule. | [VERIFIED: src/dreamblast.c:1021-1026] `machine->state.pc = had_pending != 0U ? pending_target : next_pc;` ... `++machine->state.retired;` | Define in the literals file: `A = s+1`, `E1 = A + div*(N+1)`; mutation "anchor = retired" must be killed. |
| F3 | **Acceptance vs fetch fault order is unspecified.** Table 5.2 gives instruction address error priority level 2 and the peripheral interrupt level 4. | [CITED: SH7750 p.152-153 Table 5.2] | Place the timer boundary after the existing fetch-validity check, so a `FETCH_FAULT` stop never mutates anything (stable on repeat) and keeps priority; after entry `continue` so the vector address gets the same check (entry then stable `FETCH_FAULT`, as TRAPA does in Phase 12). |
| F4 | **TSTR bits 7:1 are not covered by D-13-10.** STR1/STR2 are R/W in hardware (TMU1/TMU2 are out of scope) and bits 7:3 must be written 0. Storing them silently would claim TMU1/2 behaviour. | [CITED: SH7750 p.342 12.2.2] "Bits 7 to 3-Reserved: ... A write to these bits is invalid, but the write value should always be 0." | Refuse a TSTR write with any of bits 7:1 set, atomically, same stop and token style as D-13-10. TSTR reads return STR0 only. |
| F5 | **The scene `unsupported` string now says the opposite.** It lists `interrupts` and `TMU` as unsupported; after Phase 13 TMU0 and its interrupt are supported. `user-mode` and `exception-reset-state` are pinned by a Phase 12 test and must stay. | [VERIFIED: src/dreamblast.c:283] `...,persistence,interrupts,TMU,other-P4,SLEEP,user-mode,slot-illegal-exception,exception-reset-state,GBR-DBR-BANK`; [VERIFIED: tests/test_system_state.c:1011-1012] `strstr(profile.unsupported, "user-mode") != NULL && strstr(profile.unsupported, "exception-reset-state") != NULL` | Replace `interrupts,TMU` by e.g. `interrupts-other-than-TMU0,TMU1-2,TOCR,input-capture,Holly-INTC,VBlank,retail-timing,cycle-accurate,TMU0-clock-model-synthetic`; keep `timing`, `cycles`, `other-P4`, `SLEEP`, `user-mode`, `exception-reset-state`. |
| F6 | **D-13-03 and D-13-11 pull in opposite directions, and D-13-03's test wording is not literally satisfiable.** (a) D-13-11 says no `src/` edit before the literals commit; D-13-03 says the first task edits `db_read_memory`. (b) With the explicit refusal present, flipping the observer literal alone is behaviour-neutral by design (that is the defence), so no black-box test can fail on the flip; without the refusal the flip crashes (Phase 12 verifier: SIGSEGV). | [VERIFIED: src/dreamblast.c:386-387] `kind = resolve_memory(machine, address, length, length == 4U ? 4U : 0U, 1, 0, &index);` (the `0` is `allow_system`); 12-VERIFICATION.md IN-04 row | (a) Land IN-04 first as a behaviour-neutral hardening commit; the literals-before-`src/` rule binds the timer behaviour commits. (b) Interpret "fails cleanly" as "does not crash": test = public refusal of every old and new P4 address with an untouched canary buffer, plus one lane control that flips the literal on the defended Core and must still refuse (expected to survive, listed apart from the must-fail mutations). Record the interpretation in the plan. |
| F7 | **UNF write-1.** The register table says a 1 write does not change the value; 12.5.2 says on the SH7750 a 1 write to an already-set UNF "may be cleared". D-13-07 cites only 12.5.2. | [CITED: SH7750 p.347] "Note: * Writing 1 does not change the value."; [CITED: SH7750 p.356 12.5.2] "If 1 is written to the UNF bit in TCR when the UNF bit is already set to 1, the UNF bit may be cleared to 0." | Keep "no-op" (it is the register-table behaviour); label the literal S with both citations; UNF can never be set by a write. |
| F8 | **Period TCOR+1 is inferred, not manual text.** | [CITED: SH7750 p.352 Fig 12.3 and p.344 12.2.5] Figure shows TCNT falling from TCOR to H'00000000 and reloading on underflow; text says "When a TCNT counter underflows while counting down ... TCOR value is set in TCNT"; a web search found no authoritative "+1" statement [OBS] | Literal kind S with note "[INF] from Fig 12.3"; first underflow after `N+1` ticks follows from the same reading. |
| F9 | **The request is level-sensitive.** | [CITED: SH7750 p.355 12.4] "An underflow interrupt request is generated (for each channel) when the UNF bit in TCR is 1 and the interrupt enable bit for the corresponding channel is 1."; [CITED: SH7750 p.351 Fig 12.2 note] "If the interrupt enabled state is set without clearing the flag, another interrupt will be generated." | Request = `UNF && UNIE`; no separate latch. Writing UNIE=1 with UNF=1 raises it at once; clearing UNIE or UNF drops it. Consistent with D-13-07. |
| F10 | **Two hardware effects are deliberately not modelled** and belong in the declared simplifications: interrupt response latency (peripheral minimum 9 Icyc) and the flag-update race (an INTEVT of 0 handler entry when flags change with BL=0). | [CITED: SH7750 p.846 Table 19.9] peripheral modules total `5Icyc + 2Bcyc + (S - 1)Icyc`, minimum 9 Icyc; [CITED: SH7750 p.832] "the program may jump to the interrupt handling routine when the INTEVT register value is 0" | Entry is immediate at the next boundary and consumes nothing (D-13-08); say so in docs and the limit tokens. |
| F11 | **P4 8/16-bit accesses receive the whole register value, and loads sign-extend.** The legacy store arm passes `machine->state.gpr[source]` (32 bits) to `write_bus` for width 1 and 2; the legacy load arm sign-extends width 1 and 2. | [VERIFIED: src/dreamblast.c:940, store arm] `machine->state.gpr[source], &store_fault) == 0) {` (the whole register is passed); [VERIFIED: src/dreamblast.c:963-964, load arm] `if (width == 1U && (value & UINT32_C(0x80)) != 0U) value \|= UINT32_C(0xffffff00);` `if (width == 2U && (value & UINT32_C(0x8000)) != 0U) value \|= UINT32_C(0xffff0000);` | Mask the stored value to the access width before validating (else `MOV.W` with upper garbage is wrongly refused). IPRA 0xF000 read through `MOV.W` returns 0xFFFFF000 in Rn: pin it. |
| F12 | **Hot-path sentinel.** `UINT64_MAX` as "idle" collides with `retired == UINT64_MAX`, which the existing check allows (`UINT64_MAX - retired < budget` refuses only larger budgets). | [VERIFIED: src/dreamblast.c:861] `if (budget > DB_MAX_BUDGET \|\| UINT64_MAX - machine->state.retired < budget)` | Keep an explicit `armed` flag; the slow path re-verifies exactly and a saturated index disarms (an event beyond UINT64_MAX is unreachable). |
| F13 | **No new opcodes are needed.** All timer guests use existing scene forms (MOV.B/W/L loads and stores, `MOV.L @(disp,PC)`, `MOV #imm`, ADD, DT, BF/S, BRA, NOP, LDC/STC, RTE, TRAPA). `tests/test_compiled_cpu.c` `added[]` is not touched. | [VERIFIED: src/dreamblast.c:903-1019 decode chain, read in full this session] | Do not add opcodes. Handler constants come from `MOV.L @(disp,PC)` because R0-R7 are bank 1 (zeroed) on entry. |
| F14 | **Existing tests do not depend on the new addresses.** No test, tool or doc references FFD8xxxx or FFD0xxxx. The Phase 12 76-row P4 matrix and its pre-Phase-12 baseline are unaffected. | [OBS] grep of tests, tools and docs for `FFD8`/`FFD0` found nothing | New rows go in new files with a new baseline captured from the pre-timer Core. |
| F15 | **Pinned Phase 12 artifacts must stay byte-stable or be re-pinned in the same commit:** `system_literals.json`, `system_p4_baseline.json`, the shared `case_system_*` arrays and 25 `suite_system_*` tables (pinned by digest in `system.json`, reviewed pin in `tests/test_system_metadata.py`), plus the 14 Phase 12 hash-pinned files. | [VERIFIED: tests/test_system_metadata.py:21] `REVIEWED_PIN = '09bc4d6132b229124c3dae6323a862f223eb141d92a177f21b53eddbaf078236'`; 12-REVIEW-FIX.md | Phase 13 creates new files only. Leave `include/dreamblast/dreamblast.h` untouched (keeps "header byte-identical to f7c0729" free). |
| F16 | **Default dormancy.** The initial SR has IMASK 0xF, so no level can exceed it; a guest must lower IMASK (`LDC Rm,SR` with MD=1) before any interrupt. | [VERIFIED: src/dreamblast.c:30] `#define DB_SR_INITIAL UINT32_C(0x400000f0)` | Dormancy test: IPRA/TCR programmed, STR0 set, IMASK left at 0xF: no entry, byte-identical to the same guest without the writes except the P4 register contents. |

## Architectural Responsibility Map

| Capability | Primary Tier | Secondary Tier | Rationale |
|------------|-------------|----------------|-----------|
| TMU0 count, UNF, reload, request, acceptance | Core machine (`struct db_machine`, private) | none | One deterministic machine; no public timer type (D-13-01) |
| Time model constants (16/64/256) | Core source constant | docs + `unsupported` tokens + literal test | Declared model, never hardware timing (D-13-04) |
| P4 TSTR/TCOR0/TCNT0/TCR0/IPRA | Core bus (`resolve_memory`, `read_bus`, `write_bus`) | none | Guest-visible bus only; observer refuses (IN-04) |
| Interrupt entry | Core run loop top + shared entry helper | none | Same helper as TRAPA keeps SR/SPC/SSR/SGR/bank handling in one place |
| Observation of hidden timer state | Guest (loads to RAM) + host single-stepping `db_inspect` | same-source private probe | No snapshot field allowed (D-13-01) |
| Oracle literals, time-model S literals | Fixtures (`timer_literals.json`, C literal tables) | local-tier `sh-elf-as` cross-assembly | Written before the Core edit |
| Core mutation sensitivity | Portable Python lane over a scratch Core copy | none | D-13-12 |
| Installed/relocated evidence | `tests/consumer/timer.c` + `tests/test_package.py` | `installed_consumer` CTest | D-13-13 |
| Wall clock, files, physical input | host (not involved) | | Time is a pure function of `state.retired` |

## Standard Stack

No external packages are added or recommended. [OBS] tools probed this session:

| Tool | Version | Purpose |
|------|---------|---------|
| C compiler | Apple clang 21.0.0 (`cc`), `-O3 -DNDEBUG -std=c17 -Wall -Wextra -Wpedantic -Werror` in CTest | Core and C suites (flags from build flags.make) |
| CMake / CTest | 4.4.3 (minimum 3.26) | build and test registration |
| Python | 3.14.4, run as `python3 -I` with asserts required | provenance, mutation lane |
| sh-elf binutils | 2.47.20260726 in `build-phase9/prefix/bin` (not on PATH) | local-tier cross-assembly only |

### Package Legitimacy Audit
No external packages are installed. `package-legitimacy check` is not applicable. **Removed (SLOP): none. Flagged (SUS): none.**

## Architecture Patterns

### System Architecture Diagram

```
 guest word stream (scene profile)                       Core (one deterministic machine)
 ---------------------------------                       --------------------------------
 MOV.B/W/L store @P4 ---> resolve_memory(allow_system=1) --> DB_MEMORY_SYSTEM index 3..7
   TSTR FFD80004 (8)                                          write_bus: mask to width, validate, then mutate
   TCOR0 FFD80008, TCNT0 FFD8000C (32)                          TSTR  STR0 0->1: anchor=retired+1, arm event
   TCR0 FFD80010, IPRA FFD00004 (16)                            TCR   refuse bad bits/TPSC; UNF&=bit8; TPSC change re-anchors
 MOV.B/W/L load  @P4 ---> read_bus: TCNT0 = tcnt - (retired-anchor)/div; TCR/TSTR/IPRA stored values
                                                           (retired = count BEFORE the reading instruction)

 db_run loop top
   fetch-validity check (unchanged)  --bad--> FETCH_FAULT stop (nothing mutated)
   if tmu_wake <= state.retired:       <- the single hot-path compare
        fire due underflow:  UNF=1, tcnt=TCOR, anchor=E, event=E+(TCOR+1)*div   (coalesces while UNF=1)
        if pending_branch==0 && UNF&&UNIE && level>IMASK && !BL:
             entry: SPC=pc, SSR=SR, SGR=R15, INTEVT=0x400, SR|=MD|RB|BL (bank swap), pc=VBR+0x600
             continue  (no budget, no ticks; fetch-validity re-checked at the vector)
   decode/execute (unchanged) ... ++retired
```

### Recommended data model (inside D-13-05)

State in `struct db_machine` (names discretionary): `tmu_str0`, `tmu_tcor`, `tmu_tcnt` (value as of the anchor), `tmu_tcr` (UNF, UNIE, TPSC), `tmu_ipra`, `uint64_t tmu_anchor`, `tmu_event`, `tmu_wake`, `tmu_armed`. All reset in `initialize()` (TCOR/TCNT 0xFFFFFFFF, rest 0, wake UINT64_MAX).

Invariant (the simplification that falls out of firing at every boundary): no underflow is ever due in `(anchor, retired]` when guest code runs, so `TCNT(r) = tmu_tcnt - (r - anchor)/div` for `r >= anchor` and `tmu_tcnt` otherwise. No post-underflow formula and no modulo is needed on the read path. A TCOR write therefore needs no resync at all (the reload happens at the fire, which uses the TCOR current then).

Fire (when `armed && event <= retired`): `UNF=1` (idempotent: coalesces), `tcnt = TCOR`, `anchor = retired` (equals `event`), `event = anchor + (uint64_t)(TCOR+1) * div` saturating, disarm if it saturates. Writes: STR0 0 to 1 sets `anchor = retired+1` and arms; STR0 1 to 0 freezes `tcnt = TCNT(retired)` and disarms; TCNT write sets `tcnt`, `anchor = retired+1`; TPSC change freezes `tcnt = TCNT(retired)`, sets `anchor = retired+1`, new divisor; UNF/UNIE-only TCR writes and TSTR with STR0 unchanged touch no counter state. After any of these, `tmu_wake = (UNF && UNIE) ? 0 : (armed ? event : UINT64_MAX)`, so while a request is asserted (accepted, blocked or masked) the slow path runs each instruction and handles IPRA/SR changes without touching `set_sr`; otherwise the hot path stays one compare.

### Code anchors in `src/dreamblast.c` (post-Phase-12, 1,033 lines) [VERIFIED by Read this session]

| Anchor | Current content | Phase 13 change |
|--------|-----------------|-----------------|
| `:26-35` constants | `#define DB_SR_MASK UINT32_C(0x700083f3)`, `DB_SR_MD`, `DB_SR_RB`, `DB_SR_BL`, `#define DB_SR_INITIAL UINT32_C(0x400000f0)`, `#define DB_VECTOR_GENERAL UINT32_C(0x100)`, `DB_P4_TRA/EXPEVT/INTEVT` | add TMU/IPRA addresses, `DB_INTEVT_TMU0`, interrupt vector offset 0x600, TCR bit masks, and one time-model constant |
| `:38-85` `struct db_machine` | last field `uint32_t bank[8];` (`:83`) | append the timer block |
| `:188-228` `resolve_memory` | system branch only inside `machine->scene != 0U && width == 4U && (address & UINT32_C(3)) == 0U` (`:200`), with `allow_system != 0 && length == 4U` (`:201`) | add width-1 (TSTR) and width-2 (TCR0, IPRA) branches outside the width-4 gate, each requiring `length == width`; extend the 4-byte set by TCOR0 and TCNT0 |
| `:230-269` `initialize` | `machine->sr = DB_SR_INITIAL & ~UINT32_C(1);` (`:265`), `memset(machine->bank, 0, sizeof(machine->bank));` (`:268`) | reset every timer field here (reset and `db_load` both call it) |
| `:283` scene `unsupported` | see F5 | rewrite tokens |
| `:381-415` `db_read_memory` | resolver call with literal `0` for `allow_system` (`:386-387`) then generic VRAM copy tail | IN-04: `if (kind == DB_MEMORY_SYSTEM) return DB_INVALID_ARGUMENT;` before the copy |
| `:660-680` `read_bus` | SYSTEM branch `:669` returns tra/expevt/intevt by `pvr_index` | extend with the five registers; `read_bus` takes `const db_machine *`, which is enough because TCNT is a pure function of `state.retired` |
| `:681-718` `write_bus` | SYSTEM branch `:702`; `db_stop *fault` out-parameter, caller pre-sets `STORE_FAULT` | validate first, then mutate; refusals set `*fault = DB_STOP_UNSUPPORTED_OPCODE` and return 0 (the legacy store arm reports `result.fault_address = address`) |
| `:720-736` `compose_sr`, `set_sr` | single SR writer, swaps R0-R7 only when RB changes | unchanged |
| `:787-852` `execute_system` | TRAPA arm saves `spc/ssr/sgr`, sets TRA/EXPEVT, `set_sr(... \| DB_SR_MD \| DB_SR_RB \| DB_SR_BL)`, `*next_pc = machine->vbr + DB_VECTOR_GENERAL;` (`:846`) | factor a shared `enter_exception(machine, spc, offset)` for TRAPA and interrupts |
| `:858-1032` `db_run` | budget check `:861`, loop `:866`, fetch check `:869`, `had_pending` `:893`, final arm `:1012`, pc commit `:1021`, `++machine->state.retired;` `:1026` | boundary block after the fetch check (see diagram); no change to the decode chain |

### Anti-patterns to avoid
- Per-instruction tick work, or any second compare on the hot path.
- Using `result.retired` (per call) instead of `machine->state.retired` (cumulative) for any timer arithmetic: breaks split equality (lane mutation).
- Letting the resolver return `DB_MEMORY_SYSTEM` to `db_read_memory` (OOB copy from `scene_vram`).
- Editing Phase 12 pinned tests or fixtures (F15).
- Placing BT/BF/BRA/BSR as the first instruction at VBR+0x600 in a guest [CITED: SH7750 p.183 5.8].

## Manual literals (for `tests/fixtures/sh4/timer_literals.json`)

Kinds: M manual statement, S declared model or simplification (a failure means the model changed), D derived by arithmetic, INF inferred reading. Source A = SH7750 R01UH0456EJ0702 Rev. 7.02. A second reader for the TMU chapter was not read this session; record `second_source: null` with reason, or cite the SH7751 manual's identical chapter only if read.

| Id (suggested) | Value | Source A (section, table/figure, page) | Kind |
|----------------|-------|----------------------------------------|------|
| tstr-address-width | P4 H'FFD80004, area 7 H'1FD80004, 8 bits, reset H'00 | 12.1.4 Table 12.2, p.339 | M |
| tcor0-address-width | H'FFD80008 / H'1FD80008, 32 bits, reset H'FFFFFFFF | Table 12.2, p.339 | M |
| tcnt0-address-width | H'FFD8000C / H'1FD8000C, 32 bits, reset H'FFFFFFFF | Table 12.2, p.339 | M |
| tcr0-address-width | H'FFD80010 / H'1FD80010, 16 bits, reset H'0000 | Table 12.2, p.339 | M |
| tocr-neighbour, tmu1-neighbours, tstr2 | TOCR H'FFD80000 (8); TCOR1 H'FFD80014, TCNT1 H'FFD80018, TCR1 H'FFD8001C; TSTR2 H'FE100004 (SH7750R only) | Table 12.2, pp.339-340 | M (refusal neighbours) |
| tstr-bits | bit 0 STR0 (0 stopped, initial; 1 counts); bits 2:1 STR2/STR1 R/W; bits 7:3 reserved, "write value should always be 0" | 12.2.2, p.342 | M |
| tcr-layout-ch0 | bit 8 UNF R/W; bit 5 UNIE R/W; bits 4:3 CKEG1:0 R/W; bits 2:0 TPSC R/W; bits 15:9, 7, 6 reserved ("always read as 0 ... write value should always be 0"); initial H'0000 | 12.2.6, pp.346-347 | M |
| tpsc-encoding | 000 Pck/4 (initial), 001 Pck/16, 010 Pck/64, 011 Pck/256, 100 Pck/1024, 101 reserved, 110 RTC output clock, 111 external clock | 12.2.6, p.349 | M |
| unf-semantics | cleared by writing 0; set when TCNT underflows; "Writing 1 does not change the value" | 12.2.6, p.347 | M |
| unf-write-one-noop | model: a 1 write never changes UNF (12.5.2 says the SH7750 may clear it) | p.347 note and 12.5.2 p.356 | S |
| unie-semantics | 0 not enabled (initial), 1 TUNI enabled | 12.2.6, p.348 | M |
| underflow-reload | on underflow UNF is set and TCOR is copied into TCNT; counting continues | 12.2.5 p.344; 12.3.1 p.350 | M |
| countdown-direction | TCNT counts down on the selected clock | 12.2.5 p.344 | M |
| request-level | request when UNF=1 and UNIE=1 | 12.4, p.355 | M |
| uncleared-reenter | enabling the interrupt with the flag uncleared generates another interrupt | Fig 12.2 note, p.351 | M |
| tcnt-read-pre-decrement | a read simultaneous with a count returns the value before the decrement | 12.5.3, p.356 | M |
| writes-while-running | TCOR/TCNT/TCR must be written with STR0 cleared; TSTR writes and UNF clears are allowed while counting | 12.5.1, p.355 | M (behaviour of the forbidden writes is [UNK]) |
| ipra-address | P4 H'FFD00004, area 7 H'1FD00004, 16 bits, reset H'0000 | 19.1.4 Table 19.2, p.827 | M |
| ipra-tmu0-nibble | TMU0 = IPRA bits 15:12; TMU1 11:8; TMU2 7:4; RTC 3:0 | Table 19.5 p.834; 19.3.1 Table 19.6 p.836 | M |
| ipra-level-range | H'F = level 15 highest; H'0 = level 0, requests masked | 19.3.1, p.836 | M |
| tuni0-code-vector | INTEVT H'400; vector (VBR) + H'600; peripheral module interrupt, completion type | Table 5.2 p.153; Table 19.5 p.834 | M |
| accept-rule | accepted when the SR interrupt mask is smaller than the module level and BL=0, at an instruction boundary | 5.6.3(3), p.180; 19.4.1 step 3, p.843 | M |
| bl-pending | an ordinary interrupt with BL=1 is held pending and accepted after software clears BL | 5.7 note 2b, p.182 | M |
| entry-saves | SPC = PC after the accepted instruction; SSR = SR; SGR = R15; INTEVT code; MD, RB, BL set to 1; PC = VBR + H'600 | 5.6.3(3), p.180; 19.4.1 steps 5-8, p.843 | M |
| imask-unchanged | "The interrupt mask bits (IMASK) in the status register (SR) are not changed by acceptance of an interrupt in this LSI." | 19.4.1 note 1, p.843; also p.831 and the p.180 pseudocode | M |
| delayed-branch-spc | exception or interrupt at a delayed branch saves the branch destination in SPC; branch plus slot are indivisible | 5.7 note 3b p.182; 5.6.4 p.181 | M |
| no-bra-at-vector | no BT/BF/BT/S/BF/S/BRA/BSR at VBR+H'600 | 5.8, p.183 | M |
| pck-ratio-model | Pck = Iclk/4 (the manual makes the ratio a CPG/FRQCR setting, not fixed) | 10.1.1, p.287 (ratio configurable) | S |
| instr-per-iclk | one Iclk per retired instruction | model | S |
| div-4-16-64 | decrement every 16 / 64 / 256 retired instructions at TPSC 0 / 1 / 2 | model | S |
| period-tcor-plus-1 | a period is TCOR+1 ticks | Fig 12.3, p.352 reading | S (INF) |
| start-phase | counting starts when the STR0-setting store retires: `A = s+1`; first decrement at `A + div` | model; manual silent | S |
| first-underflow | `E1 = A + div*(N+1)` for TCNT0 = N at start; entry boundary `E1`, handler's first instruction is retired instruction `E1+1`; deferred by one if instruction `E1-1` was a delayed branch | derived from the three S rows + rule A | D |
| tcnt-read-as-of | a read executing at `retired == r` returns `N - floor((r-A)/div)` before the first underflow | derived from 12.5.3 reading | D (S) |
| response-latency | none modelled (hardware: 5Icyc + 2Bcyc + (S-1)Icyc) | Table 19.9, p.846 | S |
| tcr-unsupported-bits | CKEG nonzero, reserved bits nonzero and TPSC 3-7 are refused atomically | 12.2.6 p.346-349 | S |
| tstr-unsupported-bits | any of bits 7:1 nonzero refused atomically | 12.2.2 p.342 | S |
| ipra-stored-as-written | 16 bits stored as written; only the TMU0 nibble acts | Table 19.6 p.836 | S |

Derived oracle recipe for guests (D): TSTR store is the 0-based instruction index `s`; `A = s+1`; reads at index `r >= A`: `N - floor((r-A)/div)`; first entry boundary `E1 = A + div*(N+1)`; later entries `E_{k+1} = E_k + div*(C+1)` while the handler clears UNF and returns before the next underflow. The host observes `E` by single-stepping `db_run(1)` and reading `db_inspect`: after run of `E` instructions the entry has not yet happened (it happens at the next call's loop top); after `E+1` the handler's first instruction has retired and `pc == VBR+0x602`.

## Mutation lane design (D-13-12)

File (discretionary): `tests/test_timer_mutation.py`, registered as CTest `timer_mutation_lane`, portable tier (needs only `--cc`, the include directories and Python stdlib; no `build-phase*`, no sh-elf).

Algorithm [INF, modelled on the Phase 12 scratch harness; that harness lives outside the repository and is not reusable as-is]:
1. Read `src/dreamblast.c` with a byte bound (`read(max+1)`), as Phase 12's `bounded()` does.
2. Baseline control: compile the unmutated copy with the suite exactly as the lane compiles every mutant (`cc -std=c17 -O1 -Wall -Wextra -Wpedantic -I<include> -I<generated> tests/test_timer_state.c <copy>`), run it, require exit 0. A broken environment must fail here, not look like 10 kills.
3. For each mutation `(id, old, new, expected_group)`: require `new != old` and `src.count(old) == 1` (exact-once; zero or two matches fail the lane); write the copy into a `tempfile.TemporaryDirectory`; compile (a compile failure is a lane error, never a kill); run with a timeout; require a clean assertion exit (exit code 1 from the suite's `CHECK`, not a signal) and that the first failing group printed by the suite equals `expected_group`, so a mutant cannot be "killed" by an unrelated group.
4. One must-survive control: flip the observer literal (`... 1, 0, &index)` to `1, 1`) on the defended Core; every observer-refusal group must still pass (proves IN-04 defence in depth; F6).
5. Lane self-controls, counted and compared to a reviewed number (IN-09 lesson): a no-op mutation, a duplicated anchor, `new == old`, and a surviving mutant are each rejected for their own reason.
6. Run mutants in a small `ThreadPoolExecutor` (4 workers); subprocess lists only, no shell, no network, never write inside the repository. Print a counted PASS line.

Cost [OBS]: Phase 12's 2,545-line suite compiles in 0.20 s (`-O1`) and runs in 0.23 s with a scratch Core copy, so about 0.45 s per mutant serial; ten mutants plus baseline is about 5 s serial and about 1.5 s with four workers. Set CTest `TIMEOUT 60`.

Candidate mutations (anchors must be written from the final Core text; each anchor must be unique, so prefer shared-helper sites and named constants):

| Id | Mutation (behavioural class) | Expected killer group |
|----|------------------------------|-----------------------|
| m1 | interrupt vector offset 0x600 to 0x400 | tracer (wrong-vector reason) |
| m2 | `level > imask` to `>=` | acceptance matrix (IMASK == level masked) |
| m3 | divisor shift for TPSC 0 /4 (16) to /16 (64) | tracer first-underflow index |
| m4 | reload dropped (`tcnt = TCOR` removed at fire) | period/reload group |
| m5 | SPC = pc + 2 instead of pc | tracer SPC literal |
| m6 | bank not swapped on interrupt entry (drop `DB_SR_RB` from the entry SR) | handler R0-R7 / bank group |
| m7 | acceptance allowed with `pending_branch != 0` | delayed-branch/slot group (SPC = target, one entry) |
| m8 | BL check dropped | blocked control |
| m9 | write-1 sets or clears UNF (instead of no-op), or a TCNT write that does not re-anchor | UNF / resync group |
| m10 | anchor = retired instead of retired+1, or event compare on `result.retired` | tracer index / split sweep |

D-13-12's "UNF not coalesced" and "resync dropped" are not single-site edits until the Core text exists; the executor picks the nearest exact-once equivalent (m9) and records it. Do not exceed 10.

## Don't Hand-Roll

| Problem | Don't build | Use instead | Why |
|---------|-------------|-------------|-----|
| Entry state save and bank swap | a second copy of the TRAPA sequence | one `enter_exception()` over `set_sr` | RB can change in entry, LDC and RTE; one writer |
| Strict JSON, bounded reads, word-array extraction | new parsers | helpers in `tests/test_system_metadata.py` (`bounded`, `strict_json`, `table_body`) and the `case_*` regex | counted, mutation-controlled already |
| Toolchain invocation | new wrapper | `tools/compiled_artifact.py execute` with the toolchain-root argument, as `crosscheck()` | admitted local tier |
| Hash of RAM in tests | a hash dependency | the 20-line FNV-1a-64 already in Phase 12 tests | regression digest only |
| Stable-fault comparison | new diff code | mirror `stable_fault`/`same_state` in `tests/test_system_state.c` | same contract as the `db_run` header |
| Mutation harness | an external tool | the lane above | needs exact-once and group matching |

## Common Pitfalls

1. **Anchor off by one (F2).** Use `retired+1` at the store and `state.retired` (pre-increment) for reads. Detect: tracer first-entry index; mutation m10.
2. **Per-call counter.** `result.retired` resets each call. Only `state.retired` may enter timer math. Detect: split sweep over every k around start, underflow, entry and RTE.
3. **Phase reset on UNF-clear writes (F1).** Detect: constant-period control with handler latencies that are not multiples of 16.
4. **Unmasked 8/16-bit values (F11).** `MOV.W R,@TCR0` with R = 0xFFFF0020 must store 0x0020 and be accepted. Pin both the masked-accept case and a real reserved-bit refusal (value 0x0040).
5. **Sign extension on read.** IPRA nibble 0xF reads as 0xFFFFF000 through `MOV.W`; TCR/TSTR reads never set bit 15/7. Guests must `EXTU.W` if they want the raw value.
6. **Refusal atomicity.** Validate everything before mutating; refused TCR/TSTR writes leave every timer field, retired, pc and the predecrement pointer unchanged (whole-struct probe). The legacy store arm reports `fault_address` = the register address (not 0 as Phase 12's `execute_system` refusals do); document it.
7. **Saturation at UINT64_MAX (F12).** TCOR=0xFFFFFFFF at /64 gives `2^32 * 256 = 2^40` ticks-times-divisor, fine, but `anchor + that` can overflow near `retired == UINT64_MAX`; disarm instead of wrapping. Reach it only through the same-source probe.
8. **Uncleared UNF with UNIE=1.** Entry, RTE, immediate re-entry forever; the guard in tests is a budget, and the control reports an observed entry count (not a timeout).
9. **Request stays asserted while blocked.** With `wake = 0` the slow path runs per instruction until the request clears; benchmark the diagnostic loop (wake is UINT64_MAX there) and note the cost of the blocked state in docs rather than optimising it.
10. **IMASK semantics.** Level 0 never accepts even at IMASK 0 (`0 > 0` is false); IMASK 0xF blocks everything. Boundary matrix: levels {0, 1, 8, 15} x IMASK {0, level-1, level, 15}.
11. **Handler cannot use bank 0 registers** and R0-R7 are zero on first entry: constants via `MOV.L @(disp,PC),Rn` into R0-R7 are valid, but values meant to survive across entries must live in memory or R8-R15.
12. **TRAPA inside the handler** (BL=1) stays an `UNSUPPORTED_OPCODE` refusal (Phase 12 rule); do not use it in timer guests.
13. **Stale evidence.** The Core identity hash covers `src/`, header, `CMakeLists.txt`, `cmake/DreamblastConfig.cmake.in`; every Core edit rebuilds consumer evidence in `installed_consumer`. Native-host qualification of the new Core is Phase 14; do not claim it.
14. **Docs counts.** `docs/verification.md:410` and `:528` state 28 suites; update once at closeout.

## Code Examples

Sketch only (names discretionary; constants from the literals table):

```c
/* write_bus SYSTEM branch for TCR0: validate, then mutate */
const uint32_t v = value & UINT32_C(0xffff);                 /* mask to the 16-bit access */
const uint32_t tpsc = v & UINT32_C(7);
if ((v & ~(TCR_UNF | TCR_UNIE | UINT32_C(7))) != 0U || tpsc > 2U) {
    *fault = DB_STOP_UNSUPPORTED_OPCODE;                     /* atomic: nothing changed yet */
    return 0;
}
machine->tmu_tcr = (machine->tmu_tcr & v & TCR_UNF) | (v & (TCR_UNIE | UINT32_C(7))); /* UNF: 0 clears, 1 no-op */
/* if tpsc changed: freeze tcnt, anchor = retired + 1, new divisor; then refresh wake */
```

```c
/* run-loop top, after the unchanged fetch-validity check */
if (machine->tmu_wake <= machine->state.retired) {           /* the only hot-path cost */
    timer_boundary(machine);                                 /* fire a due underflow, refresh wake */
    if (machine->state.pending_branch == 0U && timer_accepts(machine)) {
        enter_exception(machine, machine->state.pc, DB_INTEVT_TMU0, DB_VECTOR_INTERRUPT);
        continue;
    }
}
```

## State of the Art

| Old approach | Current approach | Impact |
|--------------|------------------|--------|
| Per-instruction timer tick | Lazy anchor derived from `state.retired` | no new clock in the API; hot path one compare |
| Ad hoc review mutants | Retained exact-once lane | Phase 12's 75-mutant review found 13 real gaps |

## Assumptions Log

| # | Claim | Section | Risk if Wrong |
|---|-------|---------|---------------|
| A1 | Period is TCOR+1 ticks and first underflow is `N+1` ticks after start | Literals (F8) | Medium: all S index literals shift by one tick; labeled S/INF |
| A2 | SH7091 (Dreamcast) matches the SH7750 manual for these registers, including the UNF write-1 behaviour and prescaler phase | whole phase | Medium [UNK]: claims are worded "per SH7750 manual" |
| A3 | Hardware prescaler phase at STR0 set is not reset; the model's start-anchored phase is a simplification | Literals | Low: S literal, never a hardware claim |
| A4 | Core insertions 180-300 lines | Estimate | Low: planning aid, measured at closeout |
| A5 | Mutation lane about 0.45 s per mutant for the timer suite | Lane cost | Low: extrapolated from the Phase 12 suite compile and run |
| A6 | Reading a TCNT/TCR value is side-effect free (no read-to-clear) | Data model | Low: manual describes no read side effects in the TMU chapter pages read |
| A7 | Interpretation of D-13-03 "fails cleanly" as "does not crash" (F6) | Plan | Low: test wording only |

## Open Questions (RESOLVED)

F1, F3, F4 and F6 and the smaller findings are resolved in the 13-CONTEXT.md research addenda (2026-11-23); the line-budget reading, API revision and lane format were resolved by D-13-14, D-13-01 and Claude's Discretion.


1. **Which line-budget reading binds?** RESOLVED by D-13-14: inserted lines in `src/` and the header against f7c0729 (183 now); report the measured insertions and the total-lines figure (1,177 now; expect about 1,350-1,500 total, which is not the bound).
2. **API revision and header.** RESOLVED by D-13-01: revision 5, no public change; recommend leaving the header file untouched.
3. **Where does the mutation lane live?** RESOLVED by Claude's Discretion in CONTEXT: a CTest-registered portable Python suite.
4. **Phase-preserving re-anchor (F1).** OPEN, recommendation: adopt as written above; the plan records it as an S literal because CONTEXT's "resync on any write" is ambiguous (re-derive versus phase reset). Cost is nil (fewer code paths). If the planner prefers the literal reading, add the drift as a documented S behaviour and drop the constant-period control.
5. **TSTR bits 7:1 (F4).** OPEN, recommendation: refuse like D-13-10.
6. **Acceptance versus fetch-fault order (F3).** OPEN, recommendation: fault first, as above.
7. **D-13-03 test interpretation (F6).** OPEN, recommendation: as above.
8. **Hardware equivalence (A2, A3).** UNKNOWN; not resolvable from the manual; stays a documented limit.

## Environment Availability

| Dependency | Required By | Available | Version | Fallback |
|------------|------------|-----------|---------|----------|
| cmake, ctest | build, tests | yes | 4.4.3 | none needed |
| C compiler | Core, suites, lane | yes | Apple clang 21.0.0 | none needed |
| clang with ASan/UBSan | sanitizer lane | yes | Apple clang 21.0.0 | none needed |
| Python 3 (`-I`, asserts on) | provenance, lane | yes | 3.14.4 | none needed |
| `sh-elf-as`, `sh-elf-objdump` | local-tier cross-assembly | yes (`build-phase9/prefix/bin`, not on PATH) | binutils 2.47.20260726 | missing tool must fail, never skip |
| Admitted compiled guest manifests | `scripts/check.sh` | yes (`build-phase9`, `build-phase10`) | n/a | none |

**Missing dependencies:** none. Host load average was about 10 during this session [OBS]; benchmark comparisons must be interleaved or repeated (Phase 12 verifier lesson).

## Validation Architecture

### Test Framework
| Property | Value |
|----------|-------|
| Framework | Strict C17 suites with a local `CHECK` macro under CTest; Python stdlib admission scripts run as `python3 -I` with asserts |
| Config files | `CMakeLists.txt` (`add_test`), `tests/required-suites.json` (schema 1), hard-coded set in `tests/test_scene_qualification.py` |
| Canonical full command | `DREAMBLAST_BUILD_DIR=build-v04 sh scripts/check.sh` [VERIFIED: .planning/config.json `test_command`]. Baseline this session in a fresh gitignored directory: exit 0, 28/28, CTest 15.38 s [OBS] |
| Sanitizer command | `DREAMBLAST_BUILD_DIR=build-v04-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` (Phase 12 measured 28.2 s total) |
| Fast loop | `cmake -S . -B build-v04 -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release && cmake --build build-v04 --config Release && ctest --test-dir build-v04 -C Release -R '^(timer_state\|timer_state_probe\|timer_provenance\|timer_mutation_lane\|system_state\|system_state_probe\|dormant_equivalence\|api_contract\|cpu_diagnostics\|compiled_cpu_support\|scene_framebuffer\|interactive_devices\|audio_counter_boundary\|scene_qualification_contract)$' --output-on-failure` (the 11 existing suites of this shape ran in 2.0 s CTest [OBS]) |
| Red run (ad hoc, not registered) | `cc -std=c17 -Wall -Wextra -Wpedantic -Werror -Iinclude -Ibuild-v04/generated/Release tests/test_timer_state.c src/dreamblast.c -o build-v04/red-timer-state && build-v04/red-timer-state` |
| Lane direct | `python3 -I tests/test_timer_mutation.py --cc cc --include include --generated build-v04/generated/Release --suite tests/test_timer_state.c` |
| Provenance / cross-check | `python3 -I tests/test_timer_metadata.py --group provenance`; `python3 -I tests/test_timer_metadata.py --group crosscheck --toolchain build-phase9` |
| Core growth | `git diff --numstat f7c0729 -- src include` (now `183 9 src/dreamblast.c`) |
| Pinned-file guard | `git diff --exit-code f7c0729 -- include tests/test_cpu.c tests/test_scene_framebuffer.c tests/test_interactive_devices.c tools/encode_scene_fixture.py tools/encode_interactive_fixture.py tests/consumer/compiled.c tests/consumer/interactive.c tests/fixtures/sh4/compiled.c tests/fixtures/sh4/compiled_interactive.c tests/fixtures/sh4/compiled.ld tests/fixtures/sh4/cpu.json tests/fixtures/sh4/scene_framebuffer.json tests/fixtures/sh4/interactive.json tests/fixtures/sh4/compiled.json tests/fixtures/sh4/compiled_interactive.json` (plus no diff in the Phase 12 pinned artifacts of F15) |
| Benchmark | after a passing check on the same artifacts: `python3 -I tools/measure.py --build-dir build-v04 --config Release --samples 10 --output build-v04/measurement-p13-before.json`, repeat after; record load average; do not claim results inside the roughly 10% noise [CITED: 12-02-SUMMARY, 12-VERIFICATION] |
| Launch policy | Run all of the above in the background (AGENTS.md); `build*/` is gitignored |

### Phase Requirements to Test Map
| Req | Behavior | Test | Automated command | Exists |
|-----|----------|------|-------------------|--------|
| TMR-01 | reset values of the five registers read by the guest (TSTR 0, TCOR/TCNT 0xFFFFFFFF, TCR 0, IPRA 0); TCNT counts down at /4 /16 /64 at literal offsets; auto-reload; UNF set, write 0 clears, write 1 no-op; UNIE | `timer_state` groups `regs`, `count-*`, `unf` | `ctest -R timer_state` | Wave 0 |
| TMR-01 neg | TPSC 3-7, CKEG, reserved bits, TSTR bits 7:1, wrong width, neighbour addresses (TOCR, TCOR1, TCR1, IPRB, ICR, area-7 aliases), diagnostic profile: atomic refusals, before/after equal to a baseline from the pre-timer Core | `timer_state` group `p4-matrix` + `timer_p4_baseline.json` | `build-v04/db-timer-state --group p4-neighbours` | Wave 0 |
| TMR-02 | entry only when `level > IMASK`, `BL=0`, UNIE, UNF, IPRA nibble; INTEVT 0x400, SPC, SSR, SGR, handler SR (IMASK unchanged), bank swap, VBR+0x600, RTE returns | `timer_state` groups `tracer`, `accept-matrix` | `ctest -R timer_state` | Wave 0 |
| TMR-02 neg | distinct observed reasons, printed as `CONTROL NAME reason=...`: wrong-divisor (first entry index), wrong-vector (stop at VBR+0x600 zero word), masked (IMASK == level: entries observed 0), blocked (BL=1: entries observed 0 then 1 after BL clear), uncleared-UNF (entries observed > 1), wrong-expected-value, missing-output, IPRA=0, wrong nibble, UNIE=0, STR0 cleared | `timer_state` controls; five-plus distinct strings asserted by `timer_provenance` | `build-v04/db-timer-state` | Wave 0 |
| TMR-03 | literal 16/64/256 (never the macro) pinned by indices; `db_get_profile` scene string contains the new tokens and the retained `user-mode`/`exception-reset-state`; diagnostic string unchanged; audio frames and `db_inspect`/framebuffer reads between slices do not change entry indices | `timer_state` groups `model`, `units` | `ctest -R timer_state` | Wave 0 |
| TMR-04 | `run(k)+run(n-k) == run(n)` for every k in a window around STR0 write, underflow, entry, RTE and the BRA/slot boundary; exact budget end at the due boundary then `run(1)`: one entry; zero budget; BL-held request across splits; reset/`db_load` replay equals fresh; two instances with different TMU programs interleaved; hidden timer fields equal at every k; retired near UINT64_MAX; TCOR=0xFFFFFFFF arithmetic | `timer_state` groups `split`, `replay`, `isolation`; `timer_state_probe` | `ctest -R "timer_state\|timer_state_probe"` | Wave 0 |
| Dormancy | all 22 Phase 12 dormant programs unchanged; IPRA/TCR programmed without STR0 or with IMASK 0xF: no entry, byte-identical | `dormant_equivalence`, `timer_state` group `dormant` | `ctest -R "dormant_equivalence"` | existing + Wave 0 |
| IN-04 | `db_read_memory` of the 3 old and 5 new P4 addresses returns `DB_INVALID_ARGUMENT`, canary untouched; flip control survives | `timer_state_probe` group `observer`; lane control | `ctest -R timer_state_probe` | Wave 0 |
| Mutation | 10 exact-once mutants each fail their expected group; baseline passes; lane self-controls | `timer_mutation_lane` | `ctest -R timer_mutation_lane` | Wave 0 |
| Provenance | literals vs C tables vs consumer copy identical; every expected row carries a literal id with a matching hex value or a `derived:` tag; counted controls; rights record | `timer_provenance` | `ctest -R timer_provenance` | Wave 0 |
| Encodings | guest words equal `sh-elf-as` output of the committed listings (local tier) | `timer_encoding_crosscheck` | `ctest -R timer_encoding_crosscheck` | Wave 0 |
| Installed/relocated | timer tracer through the SDK with three named-reason controls | `installed_consumer` (`JOURNEY timer installed`, `JOURNEY timer relocated`) | `ctest -R installed_consumer` | Wave 0 |

### Sampling Rate
- **Per task commit:** fast loop (about 2-6 s plus build).
- **Per plan merge:** full canonical check in Release (about 16-20 s).
- **Phase gate (G13):** Release check, sanitizer check, lane, benchmark before and after, core insertion count and total lines, pinned-file guard, split equality, every mutation killed; all green before `/gsd-verify-work`.

### Wave 0 Gaps
- [ ] `tests/test_timer_state.c` (suite `timer_state`; new file, unregistered until the Core lands, as Phase 12 did)
- [ ] `tests/test_timer_probe.c` (`timer_state_probe`; same-source; first registered with the IN-04 group)
- [ ] `tests/fixtures/sh4/timer_literals.json` (+ red-run record), `timer.json` (provenance), `timer_p4_baseline.json` (captured from the pre-timer Core)
- [ ] `tests/test_timer_metadata.py` (groups `provenance`, `crosscheck`), `tests/test_timer_mutation.py`
- [ ] `tests/consumer/timer.c`, `tests/consumer/CMakeLists.txt` target `timer-consumer`, `tests/test_package.py` `timer_case`
- [ ] CMake `add_test` entries with TIMEOUTs; five new suite names in `tests/required-suites.json` and in the hard-coded set in `tests/test_scene_qualification.py`, in the same commit as each addition
- [ ] `docs/verification.md` Phase 13 section; update the two "28 suites" statements once

**Inventory-pin rule (same commit):** every commit that changes `tests/required-suites.json` also extends the hard-coded `expected` set in `tests/test_scene_qualification.py` (`test_required_gui_free_suites_are_registered_once_with_timeouts`, currently 28 names ending `"system_provenance", "system_encoding_crosscheck"`), or `scene_qualification_contract` fails at that commit. Phase 12 honoured this in four commits [VERIFIED: 12-VERIFICATION P6]. Expected end state 33 names: `timer_state`, `timer_state_probe`, `timer_provenance`, `timer_mutation_lane` (portable) and `timer_encoding_crosscheck` (local-toolchain); record the tier split in `timer.json` like `system.json`.

## Security Domain

`security_enforcement` is enabled, ASVS level 1, block on high [VERIFIED: .planning/config.json].

### Applicable ASVS Categories
| ASVS Category | Applies | Standard Control |
|---------------|---------|-----------------|
| V2/V3 Authentication, Session | no | library, no identity |
| V4 Access Control | no | privilege modes unmodelled (MD=0 refused in Phase 12) |
| V5 Input Validation | yes | guest register values, widths, addresses and TPSC are untrusted: mask to width, validate before mutate, `uint64_t` arithmetic, saturate and disarm |
| V6 Cryptography | no | FNV digests are regression only |
| V12 Files/Resources | partial | lane reads `src/` with a byte bound and compiles in a temp directory with list arguments and timeouts; no new Core file I/O |

### Known Threat Patterns
| Pattern | STRIDE | Standard Mitigation |
|---------|--------|---------------------|
| New memory kind reaching the generic VRAM copy (observer flip) | Tampering | IN-04 explicit refusal; probe and lane control |
| Overflow in `(TCOR+1) * div` or `anchor + ...` near UINT64_MAX | Tampering | 64-bit math, saturate, disarm; same-source probe case |
| Partial mutation on a refused TCR/TSTR write | Tampering | validate then mutate; whole-struct memcmp probe |
| Interrupt storm (uncleared UNF with UNIE) as DoS | DoS | each entry costs a boundary, budget still bounds the call (`DB_MAX_BUDGET 1000000`) |
| Lane executing a compiler on repository text | Tampering | list-argument subprocess, temp dir, no shell, timeouts, no network |
| Redistribution of third-party content | Legal | original hand-assembled words only; cite the manual by document, section, table, page; no firmware, disc or SDK content |

## Project Constraints (from CLAUDE.md / AGENTS.md)

- Portable C; one deterministic machine; no new public type, enum, stop or function (revision 5); host owns wall clock and files.
- Keep owner decisions, recommendations, measured results, source observations and unknowns distinct (this document does).
- Treat guest-controlled values as bounded untrusted input; require documented permission for any committed third-party binary (none planned).
- Public artifacts (fixtures, docs, tests) must be self-contained: no private workspace paths, no `D-13-xx` or research identifiers (Phase 12 IN-08 lesson), no user firmware or game inventories.
- Launch automated apps and tests in the background by default; name the blocker and next actor at every handoff.
- Apply AUTONOMY.md: adopt coherent recommendations within selected scope; apply automation and efficiency policy at planning, verification and CI steps.
- Commits go on a `gsd/phase-13-...` branch (main is guard-protected), then fast-forward `main` after verification; one executor, artifact-first.

## Recommended plan and task split (consistent with D-13-13)

**Plan 13-01 (tracer)** — user story as ROADMAP Phase 13. Four tasks:
1. **IN-04 and gates, no timer behaviour.** Record before-numbers (dormant suite green on HEAD, D-13-02; benchmark before; insertion count 183). Add `if (kind == DB_MEMORY_SYSTEM) return DB_INVALID_ARGUMENT;` to `db_read_memory`. Create `tests/test_timer_probe.c` with group `observer` (3 old and 5 new P4 addresses refused, canary untouched), register `timer_state_probe`, extend inventory and the hard-coded set in the same commit. Re-run dormant equivalence unchanged. Green commit.
2. **Literals first and red run.** `tests/fixtures/sh4/timer_literals.json` (per-literal citation, kind, `second_source`, independence limit, red-run record), `tests/test_timer_state.c` with the tracer guest and expected table (hand-assembled words, id comment per word), NOT registered. Ad hoc red run against the unmodified Core; expected first failure is the guest's first P4 store (IPRA, `MOV.W`) stopping `DB_STOP_STORE_FAULT` at FFD00004 [INF from the Phase 12 matrix rows `{0x2121, 0xFF000020, ..., DB_STOP_STORE_FAULT}`; record the observed values]. Commit is a strict ancestor of the first timer `src/` commit.
3. **Core tracer and registration.** Machine block, `initialize()`, resolver widths, `read_bus`/`write_bus`, boundary block, shared `enter_exception`, tokens (F5), STR0/TCOR0/TCNT0/TCR0/IPRA subset with /4 only if desired, `timer_state` registered (CMake, inventory, hard-coded set). Run full check; measure insertions.
4. **Installed and relocated consumer.** `tests/consumer/timer.c` with its own copy of the guest words (the Python admission asserts equality), `timer-consumer` target, `timer_case` in `tests/test_package.py` for installed and relocated, three controls with distinct reasons.

**Plan 13-02 (breadth)** — four tasks:
1. **Register semantics and refusals, tests first.** TPSC /16 and /64, TCNT read table, UNF/UNIE/IPRA/BL/IMASK matrix, F1 constant-period control, TCNT/TPSC/TSTR write semantics, TCR/TSTR refusals, P4 neighbour matrix with a baseline captured from the pre-timer Core (`git show <IN-04 commit>:src/dreamblast.c`), then Core adjustments until green.
2. **TMR-03/04 breadth.** Split sweep windows, exact-budget boundary, BL-held request across calls, reset and `db_load` replay, two-instance isolation, FETCH_FAULT after entry, audio and snapshot independence, the five-plus `CONTROL` lines, same-source probe (hidden timer fields, saturation, TCOR=0xFFFFFFFF, whole-struct refusals).
3. **Lane, provenance, cross-check.** `tests/test_timer_mutation.py`, `timer.json` and `tests/test_timer_metadata.py` with counted controls and a reviewed pin, `timer_encoding_crosscheck`; register the remaining suites with the same-commit inventory rule.
4. **Docs and closeout.** `docs/verification.md` Phase 13 section (model, S literals, simplifications F10, tokens, limits, costs), 28 to 33 count updates, benchmark after, sanitizer lane, insertion count and total lines, pinned-file guard, G13 verdict.

Gate G13 stop conditions (D-13-14): lazy anchor needing a scheduler, Holly routing, or insertions above 1,200. None is indicated by this research.

## Sources

### Primary (read this session)
- Renesas SH7750/SH7750S/SH7750R Group Hardware Manual R01UH0456EJ0702 Rev. 7.02 (Sep 24, 2013): Table 5.2 pp.152-154; sec. 5.6.3-5.6.4 pp.178-181; sec. 5.7-5.8 pp.182-183; sec. 10.1.1 p.287; Table 12.2 pp.339-340; sec. 12.2.2-12.2.6 pp.342-349; sec. 12.3.1 p.350; Fig 12.2-12.4 pp.351-352; sec. 12.4-12.5 pp.355-356; sec. 19.2.3-19.2.4 pp.831-832; Table 19.2 p.827; Table 19.5 pp.833-834; sec. 19.3.1 and Table 19.6 pp.835-836; sec. 19.4.1 and Fig 19.3 pp.843-844; Table 19.9 p.846. Retrieval mirror used in Phase 12: `https://static.chipdip.ru/lib/551/DOC030551492.pdf` (third-party host; cite the document number).
- Repository: `src/dreamblast.c`, `include/dreamblast/dreamblast.h`, `CMakeLists.txt`, `tests/test_system_state.c`, `tests/test_system_probe.c`, `tests/test_system_metadata.py`, `tests/test_package.py`, `tests/consumer/CMakeLists.txt`, `tests/required-suites.json`, `tests/test_scene_qualification.py`, `.planning/config.json`, Phase 12 research, verification, review, fix and summary files, `V04-GAME-PLAN.md` sections 3, 4, 6 (reused, not redone), `NEXT4-CPU-DEVICE.md` (prior TMU reading).

### Secondary / not relied on
- Web search for an authoritative "TCOR+1" statement: none found [OBS]; period stays [INF].

## Metadata

**Confidence breakdown:**
- Manual literals: HIGH (page-cited this session); TCOR+1 and start phase are S/INF by design.
- Code anchors and estimates: HIGH for anchors, MEDIUM for insertion and lane-cost estimates.
- Design recommendations (F1-F4, F6): MEDIUM; each is flagged for the planner to record.
- Not verified: SH7091 versus SH7750 equivalence; hardware prescaler phase; hardware behaviour of the forbidden running writes [UNK].

**Research date:** 2026-11-23
**Valid until:** 2026-12-23, or earlier if `src/dreamblast.c` changes before planning (re-read the anchors table)
