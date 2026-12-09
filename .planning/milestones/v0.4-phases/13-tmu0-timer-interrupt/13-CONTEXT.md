# Phase 13: TMU0 Timer Interrupt - Context

**Gathered:** 2026-11-23
**Status:** Ready for planning

<domain>
## Phase Boundary

TMR-01 through TMR-04: program TMU0 (TSTR, TCOR0, TCNT0, TCR0 with UNF/UNIE and TPSC /4, /16, /64) and
IPRA (TMU0 nibble), count on a declared synthetic time model, and take the underflow interrupt
(INTEVT 0x400, entry at VBR+0x600) at instruction boundaries only when the IPRA level exceeds
SR.IMASK and SR.BL is clear. Builds on Phase 12 (SR/VBR/SSR/SPC/SGR, exception entry, RTE, P4 kind,
entry rule A). Out of scope: Holly/ASIC routing, VBlank, TMU1/TMU2, TOCR, input capture, RTC/WDT/SCI
priority nibbles, SLEEP, a general event scheduler, FPU/MMU/cache, any hardware-timing claim.

Sources of the choices: `.planning/research/V04-GAME-PLAN.md` sections 3, 4 and 6, Phase 12 outcomes
(12-VERIFICATION.md, 12-REVIEW.md) and the owner's standing policy (AUTONOMY.md) to adopt coherent
recommendations within selected scope. Labels: [OBS] observed, [INF] inferred, [UNK] unknown.
</domain>

<decisions>
## Implementation Decisions

### Profile, API and identity
- **D-13-01:** Extend `dreamcast-direct-load-scene` additively and dormant (same placement as D-12-01): a guest that never writes TMU0/IPRA sees byte-identical state, retired and stop behavior; the diagnostic profile is unchanged. Keep API revision 5 with no new public type, enum, stop code, snapshot field or function; `unsupported`/limit strings gain tokens (for example `retail-timing,TMU1-2,Holly-INTC,VBlank,SLEEP,cycle-accurate`). — **Reversibility:** costly — the scene id and revision 5 are pinned across fixtures, hosts and about 14 files.
- **D-13-02:** Phase 12's dormant-equivalence suite is re-run unchanged as the first Phase 13 gate (no new recording needed unless an existing program changes); new P4 addresses extend the Phase 12 refusal matrix tables in the phase's own new files, never in hash-pinned files.
- **D-13-03:** First Phase 13 task adds the explicit `DB_MEMORY_SYSTEM`/P4 refusal in `db_read_memory` as defense in depth (12-REVIEW IN-04), with a test that refuses cleanly (no crash, canary untouched). Amended 2026-11-23 (F6): with the explicit refusal in place a flipped `allow_system` literal is harmless by design, so the lane records that control as expected-to-survive, and an exact-once source assertion on the `db_read_memory` refusal detects its removal.

### Synthetic time model
- **D-13-04:** Declared model [S literals, never hardware timing]: Pck = Iclk/4 and one Iclk per retired instruction, so TCNT0 decrements once per 16 retired instructions at TPSC /4, 64 at /16 and 256 at /64. A period is TCOR+1 ticks. The constants live in one source constant and a separate test uses the literal 16/64/256, never the macro. The model appears in docs and in the limit strings as not cycle-accurate. — **Reversibility:** costly — exact retired indices become pinned oracle literals and documented behavior.
- **D-13-05:** Lazy anchor (no per-instruction tick): store `anchor_retired`, `tcnt_at_anchor` and one `next_underflow_retired`; derive TCNT from `state.retired` on a P4 read; resync on a TSTR/TCR/TCNT write that changes counting state and when the event fires; a TCOR write while counting changes only the reload value (TCNT and the tick phase are untouched; amended 2026-11-23, see the F1 addendum). Hot path adds one compare (`next_event <= retired`, UINT64_MAX when idle). State is rebuilt by `initialize()` (reset and `db_load`). Arithmetic is `uint64_t` (TCOR+1 and tick math) and must survive TCOR=0xFFFFFFFF and retired near UINT64_MAX.
- **D-13-06:** Start phase: counting begins when the TSTR write that sets STR0 retires; the first decrement occurs 16/64/256 retired instructions later (by prescaler). TCNT reads return the value as of the retired count before the reading instruction (manual 12.5.3 pre-decrement rule). Writes to TCOR/TCNT/TCR while running are deterministic and documented, not refused: a TCNT write re-anchors from the write instant; a TCOR write changes only the reload value used at the next underflow (it leaves TCNT and the tick phase untouched); TCR writes follow the F1 rule. Each literal is labeled M (manual) or S (declared model); an S failure means the declared model changed, not hardware.
- **D-13-07:** UNF is a flag: underflows while UNF=1 coalesce; the guest clears it by writing 0; a write of 1 is a no-op (SH7750 12.5.2 quirk, as NEXT4 treated it). TMR-04 wording was clarified in REQUIREMENTS.md: one interrupt acceptance per UNF set-and-accepted, not per underflow. UNIE=1 with UNF=1 re-enters after RTE (an uncleared-UNF negative control).

### Interrupt acceptance and registers
- **D-13-08:** Acceptance follows Phase 12's entry rule A at the top of the run loop: only when `pending_branch==0`, level (IPRA TMU0 nibble, bits 15:12) is greater than SR.IMASK, and SR.BL is clear; BL=1 holds the request pending until BL clears. Entry saves SPC=PC (already the branch destination after a delay slot), SSR=SR, SGR=R15, sets INTEVT=0x400 and MD=RB=BL=1 with the R0-R7 bank swap, and jumps to VBR+0x600; it consumes no budget and no ticks. SR.IMASK is not modified by entry (verify against the manual in research). `run(a)+run(b)` equals `run(a+b)` by construction.
- **D-13-09:** P4 additions, scene profile only, exact width and alignment: TSTR 8-bit FFD80004, TCOR0 32-bit FFD80008, TCNT0 32-bit FFD8000C, TCR0 16-bit FFD80010, IPRA 16-bit FFD00004. Reset values per manual (TCOR/TCNT 0xFFFFFFFF, TCR/TSTR/IPRA 0). IPRA stores 16 bits as written; only the TMU0 nibble has effect. TOCR, TMU1/TMU2 registers and any other width or neighbour address keep their prior LOAD/STORE_FAULT behavior in both profiles with before/after tests (extending the Phase 12 matrix approach).
- **D-13-10:** TPSC values other than /4, /16, /64 (and TCR bits outside UNF, UNIE, TPSC) are an explicit unsupported refusal at the TCR write (atomic, named stop UNSUPPORTED_OPCODE with a documented token), not silently stored.

### Verification and delivery
- **D-13-11:** Manual literals first: a Phase 13 literals file with manual section/table citations and `second_source` fields is committed before any `src/` edit, with an ad hoc red run, exactly as Phase 12 (D-12-14). Independence limit stays author-derived (QUAL-03).
- **D-13-12:** Include a Core mutation lane in the portable suites: at most 10 exact-once textual mutations of a scratch copy of the Core (0x600 to 0x400, `>` to `>=` on IMASK, divisor /4 to /16, no reload, SPC off by 2, bank not swapped on RTE or entry, accept in a delay slot, UNF not coalesced, resync dropped) each required to fail the suite; a mutation that does not apply exactly once fails the lane. Phase 12's ad hoc 75-mutant review harness found real test gaps; this makes it a retained check.
- **D-13-13:** Plan 13-01 is a tracer: IPRA + TSTR/TCOR0/TCR0 program, one underflow interrupt with INTEVT 0x400, SPC and exact first-underflow retired index (S), period 16*(N+1), RTE return, through the public API and the installed/relocated consumer. Plan 13-02 is breadth: TPSC /16 and /64, UNF/UNIE/IPRA/BL/IMASK controls, TCNT reads, resync writes, split sweep, reset and two-instance isolation, mutation lane, same-source probe for hidden state, docs and `unsupported` tokens, benchmark before/after.
- **D-13-14:** Gate G13: split equality plus every mutation caught; stop for owner rescope if the lazy anchor needs a general scheduler, Holly routing is required, or Core insertions exceed the 1,200-line bound. The bound counts inserted lines in `src/` and the header against the f7c0729 baseline (Phase 12 used 183); tests do not count. Report the measured number and the total-lines figure.

### Decided autonomously
- [Delivery] Q: "Where do the new tests and fixtures live?" → Selected: "New files (system-timer suite, literals JSON, consumer program) following the Phase 12 pattern; never hash-pinned files" — files are renamable with one inventory edit.
- [Tests] Q: "How are interrupt and timer guests assembled?" → Selected: "Hand-assembled word arrays with an id comment per word, cross-assembled with local sh-elf-as in the local tier" — test fixtures only.
- [Handoff] Q: "How are agents sequenced and where do commits land?" → Selected: "One executor, artifact-first, on a gsd/phase-13 branch because main is protected for the commit guard, then fast-forward main after verification" — an execution policy.
- [Docs] Q: "Where is the time model documented?" → Selected: "A Phase 13 section in docs/verification.md plus the limit strings" — prose is editable.
- [Probe] Q: "How is hidden timer state observed?" → Selected: "Guest stores to RAM plus a same-source private probe (as test_system_probe.c)" — test-only.

### Research addenda (2026-11-23, from 13-RESEARCH.md; decided autonomously, reversible)
- [Research] Q: "F1 re-anchor on writes?" → Selected: "Phase-preserving: TCR writes that only clear UNF or keep TPSC, and TSTR writes that keep STR0, do not move the tick phase; a TCNT write, a TPSC change or an STR0 0-to-1 transition re-anchors from the write instant, while a TCOR write while counting changes only the reload value and keeps the tick phase (amended 2026-11-23 to match research F1: TCOR is the reload value, so writing it does not touch the counter, and re-anchoring would make a handler that rewrites TCOR drift the period), so the period between entries does not drift with handler latency" — one function decides the anchor.
- [Research] Q: "F2 anchor value?" → Selected: "Counting starts when the STR0 store retires, so the anchor is retired+1 (state.retired is incremented at the end of the loop iteration); a TCNT read at retired==r sees the count derived from r minus the anchor" — constant-offset literal pinned by an S test.
- [Research] Q: "F3 acceptance versus fetch fault?" → Selected: "Order at loop top: fetch-validity check first (a FETCH_FAULT stop never mutates state), then timer boundary and request evaluation, then interrupt entry followed by continue" — loop ordering is local.
- [Research] Q: "F4 TSTR bits 7:1?" → Selected: "A TSTR write with any of bits 7:1 set is an atomic UNSUPPORTED_OPCODE refusal with a documented token (same policy as D-13-10)" — one predicate.
- [Research] Q: "F5 unsupported string?" → Selected: "Rewrite the scene unsupported string so interrupts and TMU0 are no longer listed as unsupported while TMU1/2, Holly, VBlank, SLEEP and retail timing stay; keep the pinned tokens user-mode and exception-reset-state unchanged" — string edit.
- [Research] Q: "F6 IN-04 versus literals-before-src?" → Selected: "Land the behaviour-neutral IN-04 refusal first (it adds no timer behaviour); D-13-11 literals-before-src applies to every timer-behaviour src edit; D-13-03 'fails cleanly' reads as 'does not crash'; a lane control for the flipped observer literal is expected to survive by design" — test wording.
- [Research] Q: "F7 UNF write-1?" → Selected: "S literal: write 1 is a no-op, citing manual p.347 and noting the 12.5.2 p.356 SH7750 clear quirk" — literal label.
- [Research] Q: "F11 access widths and sign extension?" → Selected: "P4 8-bit and 16-bit stores mask the value to the access width; narrow reads follow existing MOV.B/W sign-extension (IPRA 0xF000 reads back 0xFFFFF000 through MOV.W)" — documented behavior.
- [Research] Q: "F12 idle sentinel?" → Selected: "Use an explicit armed flag rather than UINT64_MAX as the idle wake value, since retired may reach UINT64_MAX" — internal field.
- [Research] Q: "F9/F10 request model?" → Selected: "The request is level-sensitive (UNF and UNIE); interrupt response latency and the flag-update race are not modelled and are listed as limits" — documented limits.
- [Research] Q: "Inventory and plan shape?" → Selected: "Five new suites (28 to 33) with same-commit pin updates in tests/test_scene_qualification.py; plan split 13-01 four tasks, 13-02 four tasks as in the research; docs/verification.md suite counts at lines 410 and 528 updated at closeout" — planning detail.

- [Process] Q: "Were the 2026-11-23 amendments to D-13-03, D-13-05, D-13-06 and the F1 addendum an owner decision?" → Selected: "No: they were autonomous discuss-stage decisions made under the standing AUTONOMY policy, amended before planning to resolve a conflict with the research; no owner-locked decision changed" — editing CONTEXT before planning is the documented reversal path.

### Claude's Discretion
- Internal field names, helper structure and exact assembly layout of the timer guests within the decisions above.
- Whether the mutation lane is one Python script or a CTest-registered suite, provided it lands in the portable tier.

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- Phase 12 Core: `set_sr`, TRAPA/RTE entry, P4 system kind with `allow_system`, `load32`/`store32`, slot predicate, `initialize()`-rebuilt state.
- Phase 12 tests and tools: `tests/test_system_state.c`, `tests/test_system_probe.c`, `tests/test_system_metadata.py` (strict JSON, mutation controls, cross-assembly), `tests/dormant_runner.c`, `tests/consumer/system.c`, 76-row P4 baseline fixture.

### Established Patterns
- Literals file first, red run, then Core; negative controls with distinct observed reasons; counted gates that compare; same-commit inventory pin updates (`tests/required-suites.json` plus the hard-coded set in `tests/test_scene_qualification.py`).
- Hash-pinned files are never edited; commits on the phase branch then fast-forward `main`.

### Integration Points
- Run-loop top (acceptance and event compare), P4 resolver, `initialize()`, scene `unsupported` strings, `docs/verification.md`.

</code_context>

<specifics>
## Specific Ideas

- Phase 12 review lesson: a retained mutation lane and a same-source probe found gaps the public suites missed; plan them in from the start.
- Cheap early check: benchmark the hot-loop compare before and after the first Core edit.

</specifics>

<deferred>
## Deferred Ideas

- TMU1/TMU2, TOCR, input capture, Holly/ASIC and VBlank interrupt routing, SLEEP with idle fast-forward, a general event scheduler, hardware-cycle timing: out of v0.4.
- README scene-profile text and docs/verification.md private-path cleanup: Phase 14 documentation.
- Splitting `src/dreamblast.c`: start of v0.5.

</deferred>
