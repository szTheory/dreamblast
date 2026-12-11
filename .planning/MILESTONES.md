# Project Milestones: Dreamblast

## v0.9 Visible Result — PVR Test Card (Shipped: 2026-12-10)

**Phases completed:** 2 phases, 8 plans, 19 tasks

**Key accomplishments:**
- Fresh `build-p28-journey` scene-host journey with a passing 78-suite canonical check, validated qualification record, exact RGB565 pixels and a separately prepared owner observation
- Frozen eight-bar RGB565 pattern spec plus a standard-library oracle that emits the exact 153,600-byte expected frame, including the `(319,239)=0x7e57` sentinel
- Original 142-word SH-4 test card writing eight RGB565 bars plus the 0x7e57 sentinel and four framebuffer registers, proved byte-for-byte against the frozen oracle and admitted by a pinned provenance suite
- The admitted test card is proven byte-for-byte against the frozen oracle on the portable tier, every named negative fails with its own reason, and both suites join the canonical inventory at 80 = 58 + 22 with the control ledger re-pinned
- The admitted eight-bar PVR test card is displayed by a fully gated `dreamblast-testcard-host` whose background self-test matches every bar and the sentinel, reproduces the 153,600-byte oracle digest, resets/replays and closes cleanly — with capture `unavailable` by reason and the interactive 484/496/1101 paths untouched

---

## v0.8 Bounded ELF32 Loader (Shipped: 2026-12-10)

**Phases completed:** 3 phases, 14 plans, 30 tasks

**Key accomplishments:**
- Pure allocation-free ELF32 flattener with all 25 refusal reasons, exported as Dreamblast::elf, proven end to end by a synthesized image that flattens, loads and runs to a program-return stop
- A 36-row deterministic corpus plus three fixed sweeps that make every parser refusal attributable and every accepted shape observable, replacing the thin slice with 26 canaried refusal rows, 10 positive rows and 156/96 header-byte sweeps
- A derived loader provenance suite, a separate 314-line loader bound with four anti-metric-game controls, and the four loader suites registered in one coordinated commit at 56 portable / 77 required
- A loader-only mutation lane that kills 14 named weakenings of `dbelf_flatten` — one per guarded rule — in their exact group and case, with a passing baseline and eight counted self-controls over plain `cc -O1`
- Added the dreamcast-direct-load-elf boot profile with a declared SR/VBR/FPSCR/PR boot state, a profile-sized 128 KiB retained image, an ELF-only reserved-region guard, and a green six-group elf_loader_state suite.
- A 17-row stub citation ledger enforced by one provenance group that rejects missing citations/tests, unresolved or non-unique labels, duplicate ids, and digest or row-count drift
- An installed/relocated SDK consumer proves the flattened ELF and the objcopy flat binary load to the same machine state, both malformed ELF paths are refused with the documented reason and leave the machine byte-identical, and the canonical inventory is complete at 78 = 56 + 22 with a re-pinned control ledger.
- Published the direct-load ELF boot state, its two deviations from the SH-4 reset value and the objcopy divergence disposition, and made the key phrases a hard exact-once gate in elf_loader_bound.
- Synchronized every hard-coded API revision-7 pin to revision 8 across the SDK contract, both consumers, the macOS host, the float-pins fixture and the machine-checked Core sentence, turning the five revision-sensitive suites green under the full tier.
- Measured canonical check evidence: 78 = 56 + 22 with all five loader suites, derived 25/26/10/14/17 counts, 14/14 mutants, loader 314 / Core 3047 and a 636-entry ledger pin
- Measured the sanitizer tests stage at 169.795 s of the unchanged 180 s bound with a 1.293 s loader addition, and recorded a check-record-validated Linux run whose 56 suites include the four loader suites and whose only failure is the deferred translated Holly lane
- Refreshed the stale p25-final record to Core 3047 and froze the eight-file Core/loader artifact by commit and SHA-256, with a review scope ready for the orchestrator's fresh-context pass.
- Qualified the frozen v0.8 artifact at FINAL REF 459cc5a with clone, Release and sanitizer passes, recorded the known deferred Linux translated-tier timeout, and created the annotated local v0.8 tag.

---

## v0.7 Holly Interrupts and Progressive Vblank (Shipped: 2026-12-05)

**Phases completed:** 3 phases, 30 plans, 3 tasks

**Key accomplishments:**
- The 859-column case kills the plus-25 rounding mutant, an 18-row STATUS sweep matches the independent model, and a registered portable lane kills 29 of 29 runnable mutants by pinned group and case with 8 of 8 self-controls.
- Every fresh-run check now takes its expected API revision from one header-parsing helper, with revision-7 controls in each module, so the additive revision-7 header bump in 23-08 leaves the portable tree green.

---

## v0.6 Single-Precision Float (Shipped: 2026-12-05)

**Phases completed:** 3 phases, 41 plans

**Key accomplishments:**
- Single-precision FPU state (FPSCR, FR0-FR15 banks, FPUL) and 28 float decode rows in the scene and program profiles, with a refused-form set (FIPR, double precision, PR=1) and an FD (FPU-disable) exception with EXPEVT H'800 and H'820 in a delay slot.
- FDIV, FSQRT and FMAC rounded once, FTRC saturation, and a flush rule adopted from the manual's single worked example; the Core ends at 2,767 lines under the 3,150 stop with API revision 6 unchanged.
- A third-party float vector lane (49 files, 1,922 admitted, 22,578 excluded, 66-file closure) judged by an independent exact-rational oracle; claims are agreement with an emulator-generated subset, never hardware accuracy. Nothing downloaded is committed.
- A 29-mutant lane that kills every mutant with 8 of 8 self-controls, and a recorded prediction freeze before Phase 20 code.
- An original compiled float guest (804 bytes, 16 forms, 21 result words, 3 FPSCR phases) running through installed and relocated SDK consumers with determinism, split-budget and refusal controls.
- v0.5 review debt triaged (12 fixed, 3 accepted, 4 deferred) and Phase 19 carry-ins dispositioned; the check grew to 64 suites (47 portable, 17 local-toolchain).
- One Linux portable run passed 47 of 47 at the final product ref under translation, and exact-artifact native qualification passed; QUAL-15 and QUAL-16 satisfied. Three re-qualification passes were needed because each run exposed a separate test-side defect.

**Closeout:** audit status tech_debt (18/18 requirements, no gaps). Disclosed: Phase 20 audit records are manual; Phase 21 review findings IN-02, IN-04 and IN-05 declined; P18-WR-04, WR-08, WR-09 and IN-01 deferred; the scene-profile unsupported text still names the FPU; delivery wait not measured; the GUEST-03 search record retains no candidate names; Linux coverage is the portable tier only on translated amd64.

---

## v0.5 Outside Programs and Integer Breadth (Shipped: 2026-12-04)

**Phases completed:** 4 phases, 36 plans, 13 tasks

**Key accomplishments:**
- v0.4 build records preserved by digest, the control ledger pinned by raw bytes and entry count with 44 new required entries, and a throughput baseline of the unchanged Core recorded before any Core edit.
- Hash-pinned vector lane, manual-cited exclusion ledger and a NULL-by-default bus seam on the unsplit Core; all 48 decoded forms agree with every one of the 14,038 admitted vectors and the gate is PASSED after the SSR load decision.
- The CPU now lives in src/db_cpu.c behind the private header, with all 35 mutant results, first failing lines, guest counts and the vector lane identical in the portable, Release and sanitizer configurations and no guest rebuild.
- The single-file Core lists are gone: one derived list feeds every recipe, driver and consumer test, three pinned controls prove it matches what CMake builds, and the guests were rebuilt once with identical images, mutant results and compiled counts in Release and sanitizer builds.
- The chain of decode tests is now a 48-row static table, expanded into a per-instance 64 KiB index and run through one switch, and it is proven equivalent to the pre-split Core over 538 million cases with no measured loss in speed.
- Wording edits no longer make executed evidence stale, yet every acceptance path still checks the current public text; the vendor links are replaced by pinned community sources with their gaps labelled; and the phase closes on a Core unchanged since the sweep (1,519 lines).
- An independent second reader agreed with the first reader on 24 of 25 rows; the a-scbrr2 accepted-set row disagreed and the gate STOPPED. After the owner restated the rule (exactly 26), a fresh third reader re-derived that row and agreed, the re-check verdict was appended, and the literals file was committed.
- Nine tool and test files moved from revision 5 to 6 in one commit (5898fa1): 16 one-line edits, no other change, portable check green with the header still at revision 5.
- The header now carries the whole serial contract at API revision 6, a tested stub keeps the library in agreement, and every check coupled to the built header moved to 6 in one green commit (885bcfc).
- A developer can create dreamcast-direct-load-program, load up to 65,536 bytes, and observe the declared boot state and the documented return stop through the public API; the new suite is registered, ledgered (164 entries) and pinned, and the earlier profiles are unchanged.
- The lane now reports files=63, admitted=21041, excluded=10459 (31,500 total), unjudged=0, and the program profile decodes the 15 forms the outside program executes; scene and diagnostic profiles still decode 30,018 and 14,865 words and refuse all 15.
- The program profile now runs from the uncached alias, accepts the cache register and the eight serial registers by exact address, width and value, captures transmitted bytes into a 4,096-byte buffer the host drains, and stops with SERIAL_FULL instead of dropping a byte; every refusal leaves the machine unchanged.
- The unmodified, assembled public-domain serial example runs through the project's own runner and Core, its 15 bytes Hello, world! plus CR LF arrive through db_drain_serial, and the run retires exactly the hand-counted 326 instructions with bit rate 26 and the committed final registers, identically across every split, a reset and two interleaved instances.
- An original 15-byte serial guest gives identical bytes, offsets and final state for all 40 budget splits with no drain, a 1-byte drain and a 15-byte drain, survives reset and two interleaved instances, and is refused by the older profiles; a ten-mutant lane kills each guarded rule in its named group.
- Installed and relocated public-header consumers receive the pinned greeting across all split budgets, reset replay and interleaved instances, with the output contract and limits recorded.
- The bounded Ubuntu runner is in place and the first portable result is inspectable; two serial-capture checks failed, so QUAL-09 remains open.

---

## v0.4 Timed Interrupts (Shipped: 2026-11-25)

**Phases completed:** 3 phases, 8 plans, 29 tasks

**Key accomplishments:**
- An original hand-assembled scene guest sets VBR, executes TRAPA #0x15, observes SPC/SSR/SGR/TRA/EXPEVT/INTEVT and a zeroed bank-1 from its handler at VBR+0x100, returns with RTE whose slot runs under the restored SR and bank, and does so identically through the in-tree public API and through an installed and relocated SDK consumer, with the Core change proven dormant for 22 existing programs.
- The scene profile now executes every cited LDC, LDC.L, STC, STC.L, SGR-by-STC and MOV.L post-increment form, refuses every neighbour, MD=0, BL=1 and slot violation atomically, keeps all 76 P4 neighbour refusals identical to the pre-Phase-12 Core, and closes Gate G12 with 183 inserted Core lines through an admitted, cross-assembled, mutation-controlled evidence set.
- An original hand-assembled scene guest programs IPRA (level 8), TCOR0 = TCNT0 = 3 and TCR0 = UNIE at /4, starts TMU0 with IMASK 7, takes the TMU0 underflow interrupt at VBR+0x600 with INTEVT 0x400 exactly 0x40 retired instructions after the anchor and again 0x40 later, returns with RTE, and does so identically through the in-tree public API and through an installed and relocated SDK consumer, using a lazy anchor derived from the retired count and one compare on the run-loop hot path.
- The 13-01 tracer is now the full Phase 13 contract: all three prescalers, every register rule, the acceptance matrix, the slot rule, atomic refusals with a pre-timer P4 baseline, split, budget, replay, isolation and dormancy proofs, eight named controls, a retained ten-mutant lane that kills every mutant in its named group, admission with 13 counted controls and a cross-assembly of 1,758 guest words, and a documented model, with the Core unchanged at 311 inserted lines; Gate G13 passes.
- The required-suite inventory is now schema 2 with a 27-suite portable tier and a 7-suite local_toolchain tier enforced by a CMake option, a tier-forced canonical check and a ten-control tier_contract suite, and four new resync rows kill the stale-anchor TMU0 mutant that survived Phase 13, with the Core untouched at 311 inserted lines.
- An original compiled C guest paced by the TMU0 interrupt (a leaf interrupt_handler drawing one 16 by 16 tile per tick) runs through installed and relocated SDK consumers with an independent tile model, pixel-exact frames and a source-revision proof that pixels change only inside the handler, after the Core gained two manual-cited scene decodes (AND #imm,R0 and SHLD Rm,Rn) in 12 inserted lines.
- The timer-paced guest runs in the installed native host entirely in the background (one completed tick per update, cached-bitmap tiles, direct-responder press, release and reset replay, zero queued OS events), its image digest is bound into the Release and sanitizer canonical checks, and tools/qualify_paced.py qualifies the exact artifacts and claims only what passed, with own-window key delivery recorded unavailable.
- The canonical check now fails closed on 37 required control lines read from CTest JUnit (ledger digest and count in check.json), five new suites (four paced metadata suites with a 10 of 10 mutant kill and an evidence contract over the ledger and 102 public files) lift the inventory to 42, the public text states the synthetic time model, the oracle limit and the unqualified claims, and every final gate passed on frozen commit c1c6ef5 with digests and measured costs recorded.

---

## v0.3 Compiled Homebrew (Locally complete: 2026-11-10)

**Phases completed:** 3 phases, 5 plans, 13 tasks

**Key accomplishments:**
- Pinned local SH-4 tools compile an original C tracer with real input-dependent SDK pixels.
- Current provenance and semantic rejection controls qualify the compiled tracer in both canonical profiles.
- A continuing original C scene passes full-frame input and lifecycle checks through installed and relocated SDKs.
- The same compiled guest passes actual AppKit input, production drawing, reset and strict native controls.
- Exact compiled execution qualification binds actual local SDK/native evidence and measured delivery without weakening provenance or expanding emulation scope.

**Closeout:** verified_closeout;12of12requirements,3of3phases and5of5runtime
integration flows verified. All Nyquist/task coverage is compliant, plan-authored
security registers have0open threats, and independent source review is clean.
No in-scope gaps, behavior-unverified items, accepted risks, overrides or
suppressed open items remain. Final canonical Release and Debug ASan/UBSan each
execute22required suites; exact compiled SDK/native aggregation passes.

**Evidence:** [audit](milestones/v0.3-MILESTONE-AUDIT.md),
[integration](v0.3-INTEGRATION.md),
[executed evidence](milestones/v0.3-phases/11-qualification-and-local-closeout/11-EVIDENCE.md),
[actual local lifecycle](milestones/v0.3-phases/11-qualification-and-local-closeout/11-CLOSEOUT.md).

**Publication:** none. v0.3 is a local development tag; package0.0.1 remains
unreleased. Both original guests and generated binaries are local-use only;
license, visibility and redistribution remain owner decisions. No KOS/general
ELF/runtime, retail/game compatibility, hardware timing, physical pixels,
audibility or hosted success is implied. Qualified tools and raw evidence remain
local. This milestone's merged safety branch is removed; unrelated branches remain.

**Next:** scope unselected. Use the saved restart brief and recorded fan-out when
the owner requests a new milestone; no new execution or publication is authorized.

---

## v0.2 Interactive Scene (Locally complete: 2026-11-10)

**Delivered:** An original controller-driven guest scene through the portable-C
SDK and native AppKit/Audio Queue host, with exact-artifact automated evidence.

**Phases completed:**5–8;4phases,8plans,22planned tasks. Task count is
reconciled from the actual eight plans; the archive helper recognized only12.

**Key accomplishments:**

- Separate scene profile and copied320×240RGB565 snapshots from guest VRAM/PVR state.
- Original484-byte guest responds through exact Maple GETCOND and programs selected AICA PCM16; causal input/pixel/sample controls are independent.
- Installed/relocated C SDK consumers and a native host exercise actual responder, drawing, callback, reset and close paths without Core framework dependencies.
- Fourteen recurring portable suites and meaningful native semantic controls bind current guest/Core/host/raw outputs and fresh check/JUnit identities.
- Separate work/sample/snapshot/callback/time/self-test-RSS measurements; optional capture denied/unavailable, never a false pass; gated native CI definition remains unrun remotely.

**Closeout:**verified_closeout;16of16requirements,4of4phases and4of4selected
integration flows verified. Clean code review, UI24/24 and13closed security
mitigations. Zero in-scope gaps, overrides or suppressed items. No routine human
visual/listening UAT was required; an available Mac session was a real prerequisite.

**Evidence:**[audit](milestones/v0.2-MILESTONE-AUDIT.md),
[integration](v0.2-INTEGRATION.md),
[final qualification](milestones/v0.2-phases/08-scene-qualification-and-closeout/08-EVIDENCE.md).

**Publication:**none. v0.2 is a local development tag; package0.0.1 remains
unreleased. Actual-window pixels, audibility, hosted CI, hardware timing and game
compatibility remain unqualified. LibFuturo adoption and later execution are unselected.

**Next:**owner selects the next milestone. Recommend a source-built rights-cleared
homebrew journey through the same SDK/host; this remains a proposal.

---

## v0.1 Diagnostic Foundation (Locally complete: 2026-11-09)

**Delivered:** An inspectable portable-C diagnostic core and reproducible native
embedding/evidence foundation toward useful Dreamcast emulation.

**Phases completed:** 1–4; four plans, twelve planned tasks. The archive helper
reported zero tasks because it did not recognize the SUMMARY formatting; the
four actual plans each contain three completed tasks.

**Key accomplishments:**

- Strict C17 public API executes original admitted SH-4 guests and independent
  mailbox expectations with bounded work and explicit unsupported behavior.
- Selected integer/access-width/extension/delayed-flow semantics preserve correct
  continuation and diagnostic fault postconditions.
- Independent fresh installed and relocated consumers prove copied ownership,
  reset, two-instance isolation and exact stale/foreign identity rejection.
- Fail-closed host classification and fresh required executed evidence run in
  local Release and Debug ASan+UBSan profiles; source review and integration pass.
- Fixed-work local measurements bind exact artifacts and verification inputs;
  early/current LibFuturo comparison retains explicit adoption gaps.

**Closeout:** verified_closeout; all15 selected requirements satisfied; zero
verification overrides, suppressed items or deferred in-scope gaps. Hosted CI
remains intentionally unrun. Full console/playable/hardware and other-target
qualification remain outside this diagnostic milestone.

**Development history:** 2026-11-09; baseline cf6b355 through implementation0448670
and closeout history. 330 C implementation/header lines excluding tests. No model
cost, coverage percentage or guest-cycle claim is inferred. Detailed evidence:
[milestone audit](milestones/v0.1-MILESTONE-AUDIT.md),
[integration](v0.1-INTEGRATION.md),
[measurement limits](../docs/verification.md).

**Publication:** none. v0.1 is a local development tag, not a software release.
Internal package0.0.1, project license, visibility and release channel remain open.

**Next:** owner scope selection; recommend an original controller-driven scene
with independently checked graphics/audio/input and real presentation. This is
a proposal, not an active milestone.
