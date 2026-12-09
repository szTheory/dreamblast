# Phase 14: Compiled Paced Journey and Closeout - Context

**Gathered:** 2026-11-23
**Status:** Ready for planning

<domain>
## Phase Boundary

PACE-01, PACE-02, QUAL-01 (closes here), QUAL-02, QUAL-03, QUAL-04: an original compiled-C guest whose visible
scene advances only through TMU0 timer-interrupt handlers, run through installed and relocated SDK consumers and the
installed native host; the portable / local-toolchain tier split of the required-suite inventory; documentation of
the oracle independence limit, the synthetic time model and the unqualified claims; independent review,
verification, integration audit and local archive tied to the exact tested artifact with measured costs.
Out of scope: KOS, retail software, hardware timing, Holly/ASIC/VBlank, FPU, physical pixels or audibility, hosted CI
runs (no remote), a release (license/visibility undecided), TMU1/2, SLEEP.

Sources: `.planning/research/V04-GAME-PLAN.md` sections 7-10, the Phase 12 and 13 outcomes (12/13-VERIFICATION.md,
REVIEW and REVIEW-FIX files), STATE.md carry-forwards, the v0.3 Phase 10 native-lane context (10-CONTEXT.md decisions
D-10-04 to D-10-06) and the owner's standing policy (AUTONOMY.md). Labels: [OBS] observed, [INF] inferred, [UNK] unknown.
</domain>

<decisions>
## Implementation Decisions

### Plan shape, order and gates
- **D-14-01:** Three plans in this order: 14-01 the QUAL-02 tier split plus the Phase 13 carry-forward test (a TCOR0 write after whole ticks have elapsed, with the pin refresh); 14-02 the paced-guest tracer through the SDK (compile probe, opcode list, literal tests, guest, installed and relocated consumers) plus exact-artifact qualification; 14-03 the native host lane, documentation (QUAL-03) and closeout evidence (QUAL-04). Gate G14: no native work starts until 14-02's SDK consumer is green. Doing the tier split first means every later suite is registered once with its tier known. One executor at a time, artifact-first, on a `gsd/phase-14-...` branch with `main` fast-forwarded after verification. — **Reversibility:** reversible — plan files regenerate cheaply before execution.
- **D-14-02:** The first test of 14-01 is the Phase 13 carry-forward: one `resync` row with a TCOR0 store after whole ticks have elapsed (offset 41 at /4 with N=5: TCNT0 reads 3 and the first underflow lands at anchor+96), then the `timer.json` pin refresh. It must kill the surviving "freeze TCNT, re-arm from the old anchor" mutant.

### QUAL-02 tier split
- **D-14-03:** `tests/required-suites.json` moves to schema 2 with `portable` and `local_toolchain` arrays: the tiers are disjoint, their union equals the full list, and the inventory check demands exactly the selected tier. A CMake option `DREAMBLAST_TIER=portable|full` (default `full`) registers the compiled-guest and interactive-guest tests and the `--compiled-manifest/--interactive-manifest` arguments of `installed_consumer` only in `full`; `tools/check.py` skips compiled/interactive admission when the tier is portable and writes the tier into `check.json`; the hosted workflow file passes `-DDREAMBLAST_TIER=portable` but is never run (no remote). The local gate stays `full` and runs every existing and new suite. A portable result is never reported as qualification of compiled guests. Classification is decided by running each suite on a clean checkout without any `build-phase*` directory, not by guessing. Negative controls: a portable run with a local-tier suite present fails; a missing portable suite fails; a tier mismatch between `check.json` and the CTest inventory fails. — **Reversibility:** costly — the inventory schema, `check.py`, `verification.py`, `check_host.py`, the same-commit inventory pins in `tests/test_scene_qualification.py` and the CI contract all read it.

### Paced guest (PACE-01)
- **D-14-04:** Original freestanding C17 guest with minimal `__asm__` glue (`ldc`/`stc` of SR and VBR, vector trampoline at VBR+0x600); the handler is a C `interrupt_handler` leaf with `nosave_low_regs`, confirmed by disassembly with the pinned toolchain (no helper calls, `nm -u` empty). A new pinned linker script `compiled_paced.ld` places vector sections with ASSERTs; the hash-pinned `compiled.ld` and every v0.3 compiled fixture stay byte-identical.
- **D-14-05:** Probe first: compile a draft with the existing toolchain, disassemble, and list the distinct encodings the Core does not decode. Add only those that are needed, each with a manual-cited literal written before the Core edit, a scene-gated decode, and neighbour negatives; literals come from the manual, never from compiler output. Keep libgcc helpers out (no `/`, `%`, 64-bit arithmetic). Core growth is tracked against the 1,200-line insertion bound (311 used); report total lines too.
- **D-14-06:** Scene: Maple GETCOND initialisation as in the v0.3 interactive guest; the timer handler increments a mailbox tick and draws tile i of a row at y=64 in a colour chosen by the latest A-button state, so pixels advance only inside handlers and depend on both timer and input; the main loop only polls Maple into a mailbox and spins (no SLEEP). TCOR is chosen from the measured worst-case handler length so one period (16*(TCOR+1) retired instructions at /4) is at least twice the handler. Consumers wait for "tick n reached and not busy" instead of pinning exact retired counts; one measured work trace is pinned separately and labelled measured.
- **D-14-07:** Admission and fixtures follow the v0.3 pattern through a new script and fixture files (a new recipe module sharing helpers; no edit to hash-pinned tools or sources). Installed and relocated consumers derive pixel and state expectations independently of the guest source (hand-derived literals), with reset replay, two-instance isolation and refused-load recovery as in Phase 10.

### Native host lane (PACE-02)
- **D-14-08:** A separately identified paced-guest host/self-test lane with an exact bounded image size and digest taken from strict admission, reusing the production AppKit window, responder, drawing and reset paths; the existing 484-, 172- and 216-byte lanes stay as they are. The animation rate follows the host's instruction budget per frame, not wall time, and the documentation says so.
- **D-14-09:** Automated evidence runs in the background by default: drawing through the cached bitmap path, reset, and input through the responder interface, with no key window. Native own-window key-event injection needs a visible active key window, which is a bounded foreground action on the shared computer; it is NOT authorised by default. When 14-03 reaches that check the orchestrator asks the owner once; if it is not authorised the check is recorded as unavailable and never counts as passed (PACE-02, ROADMAP criterion 2). No computer-use retry, no privacy-setting changes, no audio or capture claims.

### Qualification, documentation and closeout
- **D-14-10:** QUAL-01 closes here: the canonical check executes every Phase 12-14 negative control (wrong divisor, wrong vector offset, masked, blocked, uncleared UNF, delay-slot, split budget, wrong expected value, missing output, timeout) in Release and sanitizer configurations with exact-artifact, current-source identity (the paced image digest is bound by `qualify_compiled.py`/`check.py`); empty or skipped required evidence cannot pass. Release and sanitizer runs are executed serially, never concurrently (they share one compiled-guest checkpoint).
- **D-14-11:** QUAL-03 documentation states, self-contained in public files: the oracle independence limit (author-derived, manual-cited literals, no second independent author), the synthetic time model (16/64/256 retired instructions per tick, not cycle-accurate), and the unqualified claims (hardware timing, Holly/ASIC/VBlank, KOS, retail software, FPU, physical output, SH7091 equivalence). The same pass removes the private planning path at `docs/verification.md` line 277, the Phase 12 "criterion-5" wording and the stale README scene-profile text; public artifacts carry no decision, finding, requirement or criterion identifiers or `.planning` paths.
- **D-14-12:** QUAL-04: independent code review (with the Core mutation harness approach that found real gaps in Phases 12 and 13), phase verification, then the autonomous lifecycle's milestone audit, completion and cleanup, with the local archive tied to the exact tested artifact digest. Measured check, build and delivery-wait costs are recorded without unmeasured claims. No release is made (license, visibility and publication authority are open owner decisions); the local annotated tag v0.4 is the milestone marker.
- **D-14-13:** The Core line bound is reported two ways in the closeout (inserted lines vs the f7c0729 baseline, and total lines); the insertion reading is the recorded default and the owner is asked to confirm it at milestone closeout.
- **D-14-14:** UI hint is "yes" only for the existing native-host input/drawing/reset seams: reuse the Phase 10 host UI contract, no new frontend design, no UI-SPEC generation unless a gate requires one; any UI review is advisory.

### Decided autonomously
- [Delivery] Q: "Where do new tests and fixtures live?" → Selected: "New files following the Phase 12 and 13 patterns; never hash-pinned files" — files are renamable with one inventory edit.
- [Tests] Q: "How is the paced guest assembled and cross-checked?" → Selected: "Compiled by the pinned toolchain; its first instructions and trampoline words are also hand-asserted and cross-assembled with local sh-elf-as in the local tier" — fixtures only.
- [Handoff] Q: "How are agents sequenced and where do commits land?" → Selected: "One executor, a gsd/phase-14 branch because main is protected for the commit guard, fast-forward main after verification" — execution policy.
- [Docs] Q: "Where is the evidence documented?" → Selected: "A Phase 14 section in docs/verification.md plus README and limit strings" — prose is editable.
- [CI] Q: "Does the hosted workflow run?" → Selected: "Updated to the portable tier but never run; no remote exists" — a workflow file edit.

### Research addenda (2026-11-23, from 14-RESEARCH.md; decided autonomously, reversible unless noted)
- [Research] Q: "Plan count?" → Selected: "Four plans in D-14-01's order, splitting the research-flagged oversized third plan: 14-01 tier split plus the carry-forward test; 14-02 paced-guest tracer through installed and relocated SDK consumers; 14-03 native paced-guest host lane; 14-04 QUAL-01 control ledger, exact-artifact qualification, documentation scrub and closeout evidence; each plan target at most about 95k tokens, the planner may move the check.py binding skeleton between 14-03 and 14-04 but the SDK consumer stays green before any native work" — plan files regenerate cheaply.
- [Research] Q: "Tier classification result?" → Selected: "Portable tier is the 26 suites that pass on a clean checkout without any build-phase directory (installed_consumer is portable once its two manifest arguments are gated to the full tier); local_toolchain is the 7 suites compiled_guest_admission, compiled_guest_contract, interactive_guest_admission, interactive_guest_contract, dormant_equivalence_compiled, system_encoding_crosscheck and timer_encoding_crosscheck; schema 2 keeps `required` as the full list and adds the two arrays (key spelled local_toolchain; the existing phase JSON tiers records spell local-toolchain and are cross-checked, not edited)" — a classification the clean-checkout run measured; the tier option is forced on every configure to avoid a stale cache.
- [Research] Q: "TCOR and window?" → Selected: "TCOR 0x100 at /4 (period 4,112 retired instructions with a handler of about 1,152) so the period is at least twice the handler; the host single-steps at most 16,384 instructions per completed poll so TCOR must stay at or below 0x3B7; the earlier game-plan figure 0x3FF is infeasible" — one constant in the guest and its literals.
- [Research] Q: "Mailbox protocol?" → Selected: "Reuse the interactive guest's three-word protocol at 0x8c030000 (tick), 0x8c030004 (sampled) and 0x8c030008 (busy, cleared last) so the unmodified host loop fits; 'pixels advance only in handlers' is asserted through a source revision that changes only while busy is 1" — guest layout.
- [Research] Q: "Linker and vector layout?" → Selected: "Naked functions are ignored on SH, so the trampoline is file-scope __asm__; the vector section is named .vector.interrupt (not .text.*) in compiled_paced.ld with ASSERTs on the vector offsets" — guest build detail.
- [Research] Q: "New encodings?" → Selected: "Regenerate the list from the FINAL guest source; the probe drafts need only and #imm,r0 (C9ii) and shld (4nmD), or mov.l @(disp,Rm),Rn (5nmd) and bt/s (8Dxx), all manual-verified; each added with a literal before the Core edit, scene-gated decode and neighbour negatives" — compiler-dependent set.
- [Research] Q: "Qualifier?" → Selected: "A new tools/qualify_paced.py; qualify_compiled.py stays untouched because it also demands the 172/216 admissions and old native lanes and already refuses on stale Release evidence after the Phase 12-13 Core changes" — new file instead of editing a pinned one.
- [Research] Q: "Native host files?" → Selected: "A new tools/macos/paced/ CMake directory compiling the unmodified SceneHost.m plus new paced_selftest.m, tools/check_paced_host.py and tests; none of the ten HOST_INPUTS files is edited; background-capable checks are cached-bitmap drawing, responder-level keyDown/keyUp, reset and control modes, and own-window postEvent injection stays unavailable unless authorised" — host lane layout.
- [Research] Q: "QUAL-01 evidence?" → Selected: "Add tests/required-controls.json and a ledger validator that parses the CONTROL lines the suites print, and a CTestCustom.cmake raising the passed-test output size so the lines survive in JUnit; the v0.4-level timeout control is the paced no-tick control; the Phase 12-14 control lines are enumerated in the research" — check.py currently proves only exit codes.
- [Research] Q: "Docs scrub scope?" → Selected: "Besides the three items in D-14-11: comment-only identifier removals in tests/test_system_state.c (four review-tag comments), README lines about the scene profile, and the suite-count sentences in docs/verification.md; no pinned array digest is touched" — prose and comments.
- [Research] Q: "Owner question scope at 14-03 start?" → Selected: "One bundled owner question: authorise a bounded own-window foreground check for the paced lane, and whether to also re-run the old 216-byte and 484-byte lanes (also foreground); default if declined or unanswered: paced lane background checks only, foreground evidence recorded as unavailable" — this is the only owner-authority item in the phase.

### Claude's Discretion
- Exact handler layout, tile geometry, colours, mailbox addresses and TCOR value within D-14-06; internal file names; whether the portable-tier classification script is one Python module or part of `check.py`.

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- Phase 12-13 Core (exception entry, TMU0 lazy anchor, interrupt acceptance), the mutation lane and same-source probe patterns, `tests/test_system_state.c`, `tests/test_timer_state.c`.
- v0.3 compiled-guest tooling: `tools/compiled_guest.py`, `tools/compiled_artifact.py`, `tools/qualify_compiled.py`, `tools/interactive_guest.py`, `tests/consumer/compiled.c` and `interactive.c` (hash-pinned), `build-phase9` toolchain prefix, `tools/macos/SceneHost.m` and the interactive self-test.

### Established Patterns
- Literals first, red run, then Core; counted gates that compare exact lines; same-commit inventory pin updates (`tests/required-suites.json` plus the hard-coded set in `tests/test_scene_qualification.py`); hash-pinned files never edited; identifier-free public artifacts; background launches.

### Integration Points
- `tests/required-suites.json`, `CMakeLists.txt`, `tools/check.py`, `tools/verification.py`, `tools/check_host.py`, `.github/workflows/check.yml`, `docs/verification.md`, `README.md`, the native host target under `tools/macos`.

</code_context>

<specifics>
## Specific Ideas

- Cheap early checks: compile and disassemble a draft handler before planning the opcode list; run each suite on a clean checkout (no `build-phase*`) to classify tiers; benchmark before and after any new Core decode.
- Do not run the Release and sanitizer lanes concurrently.

</specifics>

<deferred>
## Deferred Ideas

- Hosted CI execution, a release of the exact tested artifact, license and publication decisions, SDL-class second host, Holly/SPG vblank, Core split of `src/dreamblast.c`, differential SH-4 lane: v0.5+.
- Review leftovers not needed for QUAL: printed-count pinning, unreachable-guard removal, the performance-only `run-fire-no-gate` survivor.

</deferred>
