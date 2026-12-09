# Phase 16: First Outside Program - Context

**Gathered:** 2026-12-01
**Status:** Ready for planning

<domain>
## Phase Boundary

An unmodified public-domain Dreamcast serial example is fetched by pinned hash, assembled with the pinned local tools, loaded under
a named boot-state profile and run, and its greeting ("Hello, world!" then CR LF, 15 bytes) arrives through the installed and relocated
SDK. Requirements: PROG-01, PROG-02, PROG-03, PROG-04.

No cache behavior, serial-port emulation, loader, BIOS, syscalls, interrupts or floating point. "Transmit capture" is the name for what is built.

Read first: `.planning/research/V05-PHASE16.md` (what the program uses, register and alias tables, profile and exit design, drain shape,
API revision list, expected values, rights quote), `.planning/research/V05-GAME-PLAN.md`, and the Phase 15 records
(`.planning/phases/15-third-party-judge/`: SUMMARY files, STOP-GATE, DECISION-SSR, SPLIT-RECORD, VERIFICATION).

</domain>

<decisions>
## Implementation Decisions

All items are adopted from the 2026-12-01 research under the standing instruction in `.planning/AUTONOMY.md` (automatic adoption of coherent
recommendations within selected scope). The roadmap already named the API revision and the profile as expected work. Items rated costly touch
public contracts or many call sites.

### Gate before any Core edit
- Take the Phase 15 closing numbers first: Core line count (1,519 total, Phase 16 warning total 1,967, stop 2,517), the vector lane counts and the judged-form ledger, so line and form estimates rest on measured values.
- Fetch the example source by pinned hash (hash and size recorded: source 3,365 bytes), assemble it unmodified with the pinned binutils under `build-phase9/prefix` (never rebuild the toolchain), extract only `.text` (448 bytes), list its undecoded forms, register accesses and alias use, and cite each register and alias from the SH7750 hardware manual before writing Core code. Record the red result of the unchanged Core on the program before editing it.
- Stop and report if the program needs excluded hardware, a toolchain rebuild or behavior no source supports. Never run downloaded code. Nothing downloaded and no assembled binary is committed.
- [Amended 2026-12-01, A-05: the second reader is a dedicated independent plan; A-01: the source hash is pinned before the first fetch.] Second reader confirms the hand-counted expected values (SCBRR2 = 26, exit after 326 retired instructions, byte-visibility formula, final registers) before any Core code; those literals are committed before the Core commits and are never regenerated from the Core.

### Instruction forms
- Add the 15 forms the program executes (OR Rm,Rn; STS PR,Rn; LDS Rm,PR; BSR; RTS; MOVA; MOV.B @Rm+,Rn; MOV.B R0,@(disp,Rn); MOV.W R0,@(disp,Rn); MOV.W @(disp,Rm),R0; SHLR; SHLL16; ROTCL; DIV0U; DIV1). The two forms only in never-called functions (CMP/PZ, MOV.B @(disp,Rm),R0) stay for Phase 17. — **Reversibility:** costly — decode rows and vector enrolment follow.
- Each added form is enrolled in the Phase 15 vector lane in the same change that adds it: admitted vectors with every memory access, or counted ledger exclusions with a rule and manual citation (rules written before the run), or a tested unsupported stop. The lane's coverage check (every decoded word in exactly one pattern) forces enrolment. Forms the vectors cannot judge get manual-cited expected values written first.
- Only the new program profile admits them. The diagnostic and scene profiles keep their existing refusals and pins (RTS, MOVA, STS PR, LDS PR and the others stay refused there). In the program profile BSR, RTS and MOVA in a delay slot stop with ILLEGAL_SLOT; elsewhere they stay UNSUPPORTED_OPCODE. BSR sets PR before its slot; RTS captures PR before its slot.

### Profile and exit
- Profile `dreamcast-direct-load-program` (public profile id in the API). Scene-sized RAM and a 64 KiB image cap; no VRAM, sound or devices from other profiles; R0 to R14 = 0, R15 = 0x8CFFFFFC, PR = program-exit sentinel 0xFFFFFFF0, SR = 0x400000F0, T = M = Q = 0; RAM zero outside the image. Scene-only capabilities (input, audio, framebuffer calls) stay unsupported in this profile: split the single scene flag into explicit capabilities. [Amended 2026-12-01, A-02: the smaller design is accepted: `scene` stays the device flag, a private `program` flag and one `large_ram` helper cover only the RAM-size sites; no broader split.] — **Reversibility:** one-way — a public profile id and its boot state become part of the published API contract.
- Exit: at the run-loop top, with no pending branch, PC equal to the sentinel stops with a new DB_STOP_PROGRAM_RETURN and retires nothing; a budget ending exactly there reports BUDGET and the next call reports the return, so split runs agree. A return alone is not a pass: tests check the greeting, the retired count and R0.
- The sentinel, boot values and instant transmit are project declarations, not hardware behavior; docs and the `unsupported` list say so.

### Memory and devices (exact accept sets, everything else stops with a fault and changes nothing)
- Uncached alias: admit only 0xAC000000 to 0xACFFFFFF as a RAM view for instruction fetch and PC-relative reads; register loads and all stores to it refuse.
- Cache control register: accept only the exact value 0x090D, only while PC is in the alias, with no cache effect and no read-back. Serial registers accept exactly the values the program writes (SCSMR2 0000; SCBRR2 any byte stored and reported, never timed; SCSCR2 0000 or 0030; SCFTDR2 captured only if transmit is enabled and the FIFO reset bit is clear; SCFSR2 reads 0060 always (instant drain); SCFCR2 000C or 0008; SCSPTR2 0000; SCLSR2 read and write 0000). Each value is cited to the SH7750 hardware manual page and checked by a second reader. Neighbouring addresses, other widths and unlisted reads refuse without partial change.

### Host serial path and API revision
- Core-owned fixed 4,096-byte buffer and a drain call (`db_drain_serial`): copies and removes the oldest min(capacity, pending) bytes, capacity 0 queries; reports copied, pending, start and end offsets and the bit-rate register value; other profiles return unsupported; refusal preserves everything. Reset and a successful load clear it, a refused load does not. A store needing a full buffer stops with DB_STOP_SERIAL_FULL without retiring; draining and resuming is lossless. — **Reversibility:** one-way — new public function, constants and two stop codes.
- API revision 6, once for the milestone (new function, profile id, constants, stop codes), in the first commit of the phase's first plan [Amended 2026-12-01, A-04: placed after the hard gate because the stub edits the Core; an orchestrator decision, reversible]; the edit list (header, tools, tests, macOS host, README and docs) is in the research. Public header changes are the only public-API edits allowed in Phase 16 and must leave the revision 5 history references intact where the research says. Run a syntax check of the macOS host source after the bump (no native lane). — **Reversibility:** one-way.

### Fetch, admission, rights and tiers
- Explicit `fetch` command into an ignored build directory, then offline `build` and `admit`. Commit only URL, size, hashes, the rights quote, date, tool versions, recipe and expected values. Reuse the Phase 15 hash-before-rename fetch helper where it fits. A missing, truncated or altered source refuses before assembly. Tests never fetch.
- Rights basis: the author's page says the example "is in the Public Domain" with "no copyright claim" and "no license that restricts its usage" (quote recorded with date and page hash); the owner approved fetching it on 2026-12-01; nothing from it is committed; the legal effect in every jurisdiction is unknown and stated as such.
- Local-toolchain tier: admission, the real program, installed and relocated consumers (image path passed at run time) — fail, never skip. Portable tier: original synthetic guests for forms, devices, exit, API and refusals plus the verifier's altered-input logic on synthetic files; its output never claims the outside program passed.

### Verification design
- Expected values in two labelled classes: M (source or manual: greeting bytes, SCBRR2 = 26 from the manual's formula) and S (hand count under the instant-drain model: 326 retired, bytes visible after r retired, final registers). Written and committed before Core code.
- Determinism and controls: every split of the run budget with and without drains and drain sizes 0, 1 and 15; reset mid-output; two interleaved instances; an original guest writing 4,097 bytes for overflow; wrong-output controls (altered byte, missing output, extra byte, each with its own reason); wrong-boot-state controls (wrong PR, wrong sentinel check, dropped cache rule, dropped transmit-enable gate); refusal rows for every neighbour of the accepted registers and alias, and for the new forms, serial and alias fetch in the old profiles, with RAM, state and buffer unchanged.
- Register every new suite in CMake, `tests/required-suites.json` (exactly one tier), the hard-coded expected sets in `tests/test_scene_qualification.py`, and the ledger with an appended pin element, in the same commit. Keep public text free of requirement identifiers and planning wording.

### Plan shape and bounds
- [Amended 2026-12-01, A-08: the delivered set is 11 plans, forced by the file-count, one-registration-per-plan and gate-ordering rules.] About 3 plans: (1) tracer: admission tool, revision 6 first, profile, the 15 forms each judged as added, alias, cache register, serial, drain and exit, with the greeting in tree; (2) refusals, slots, split/reset/isolation/overflow and portable guests; (3) installed and relocated consumers, controls, tiers, ledger, docs and line record. The planner may split the first if one executor cannot hold it.
- Core growth soft cap +400 lines for this phase (estimate 280 to 450); total stop remains 2,517; record the total at the end. Never compress code to pass a limit.
- Execution safety carried over: serial Release and sanitizer checks (never concurrent) in new build directories (`build-p16*`), launch automated runs in the background, no native lane, no toolchain bootstrap, rerun once on the Finder or load-related flakes recorded in STATE.md.

### Decided autonomously
- [Delivery] Q: "Names of the fetch/admission commands, suite names and record files?" → Selected: "Planner's choice following the Phase 15 patterns" — local names with few call sites.
- [Verification] Q: "Where to keep the second-reader record of expected values?" → Selected: "A committed phase-directory note and the committed literals file" — documentation only.

### Claude's Discretion
None delegated by the owner.

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- Phase 15 results: `src/db_cpu.c` (decode row table with a per-instance 64 KiB index, one switch), `src/db_internal.h` (private header, NULL-by-default bus pointer), `tools/vectors.py` and `tests/vector_judge.c` (hash-pinned fetch with hash-before-rename, ledger, coverage check), `tools/verification.py` (derived Core source list, pinned control ledger history, public-text gate), `tools/throughput.*`.
- Existing guest tooling: `tools/compiled_guest.py`, `tools/compiled_artifact.py` (retained pinned SH-4 toolchain; never bootstrap), installed and relocated consumers in `tests/consumer/`.

### Established Patterns
- Literals and rules are written and committed before the code they judge; each has a citation and a negative control; independent second reader for hand counts.
- Every new suite is registered in the required lists, exactly one tier and the hard-coded expected sets in the same commit; ledger changes need an appended pin element with a reason.
- Commit guard treats `main` as protected: phase work happens on `gsd/phase-16-first-outside-program`; the orchestrator fast-forwards `main` after verification.

### Integration Points
- Public header `include/dreamblast/dreamblast.h` (revision constant, profile ids, stop codes, drain function) and every file that pins revision 5 (listed in the research).
- Profile and capability gating in `src/dreamblast.c` (scene flag currently selects both large RAM and devices) and the decode table in `src/db_cpu.c`.

</code_context>

<specifics>
## Specific Ideas

- The greeting is exactly "Hello, world!" followed by CR LF through the public API; the retired count (326) and SCBRR2 value (26) are checked independently of the greeting.
- Calling it "transmit capture" in code, docs and the unsupported list; never "serial emulation".

</specifics>

<deferred>
## Deferred Ideas

- CMP/PZ and MOV.B @(disp,Rm),R0 and the remaining integer forms (Phase 17).
- C test programs, return values in R0 through the exit stop, speed comparison (Phase 18).
- Serial receive, timing, FIFO behavior and flow control (listed as unsupported).

</deferred>

<amendments>
## Amendments (2026-12-01, revision pass 1 of plan review)

Recorded orchestrator decisions under `.planning/AUTONOMY.md` (automatic adoption of coherent recommendations within selected scope). They amend the decisions above where they differ; the plans honour the amendment text.

- **A-01 Source pin before first fetch (replaces first-use trust).** The full SHA-256 of the example source, `268dc470ce9b9c0d6eb87001c354159d84fb74d1af86def7afc0d2415ac872f6`, was recorded by earlier research (`.planning/research/NEXT5-RECOMMENDATION.md`, `NEXT5-ADVERSARIAL.md`). It is committed in the fixture before any fetch. The prefix `268dc470`, suffix `72f6`, size 3,365 and the page hash stay as cross-checks. A fetched file whose full hash differs is refused. There is no first-use trust for the source path. (The three local tool-binary hashes are still recorded on the first local build; they are local files, not downloads.)
- **A-02 Capability split is the smaller design.** Keep `scene` as the device flag, add a private `program` flag and one `large_ram` helper used only at the RAM-size sites. The program profile carries no device capability; scene-only calls (input, audio, framebuffer) stay unsupported through their existing `scene` tests. This replaces the earlier wording "split the single scene flag into explicit capabilities". Accepted debt: `scene` still means "devices and large RAM" for the scene profile; a later profile needing a different mix forces a promotion to explicit capability bits.
- **A-03 API revision 6 is partitioned, every commit green.** The revision work moves from one 21-file plan with a knowingly non-building intermediate commit to two plans under 15 files each: plan 04 bumps the pins that are coupled to native-lane evidence and not to the header (self-consistent at 6 while the header still says 5); plan 05 changes the header, the stub and every pin coupled to the built header in one commit. Every commit keeps the portable check green. The plans after the gate are renumbered; the table in the plans and the ROADMAP list are authoritative.
- **A-04 Placement of the revision work (deviation from "in the first commit of the phase's first plan").** The revision-6 plans stay after the hard gate because the stub edits `src/dreamblast.c` and the roadmap gate forbids any Core edit before the gate verdict. The earlier wording "first commit of the first plan" is therefore not followed. Basis: an orchestrator decision under AUTONOMY.md, not an owner decision. The ordering is reversible (no published artifact depends on it). What the owner adopted is the content of revision 6 (one revision for the milestone, the symbols and stop codes), not the placement.
- **A-05 Independent second reader, dedicated plan.** The gate verdict must be derivable from checkable records and must not depend on the first reader. A dedicated plan (16-03; the gate plan is 16-02) runs immediately after the gate plan and before any Core edit, executed by a fresh executor. It recomputes, from the assembled program and the manual, SCBRR2, the retired count, the byte-visibility formula, the final registers and the accept-table register values, writes its results before opening the first reader's values, then compares. Any disagreement stops the phase. `GATE VERDICT: PASSED` is written only from agreeing second-reader rows. A same-reader fallback is not allowed.
- **A-06 Reading the manual is agent research.** Reading the Renesas SH7750 manual to cite pages is agent research of a cited public source (requests carry no project, user or contact details); see A-11 for the canonical page. It is not a path of any project tool and no download-by-tool is added. If a manual copy's SHA-256 differs from the recorded pin (`eaca2e6b...`), it is recorded as a different edition and the gate stops for a decision rather than citing it. The owner-approved fetch (2026-12-01) covers exactly two requests to the example's host: the example source and its page (for the rights quote).
- **A-07 Check cadence.** The portable check runs at every task commit that changes a file outside `.planning/` (commits of planning records only need no check). A serial Release full check runs at the end of every Core-touching plan and every plan that registers a suite. The serial sanitizer full check runs at the end of the plans that change Core memory, profile or device paths (16-06, 16-07, 16-08) and at the final plan (16-11). The vector lane runs where the judged forms change (16-07) and at the close (16-11). Per-commit ledger pin cadence (one appended pin element for each commit that changes the control ledger) is intended.
- **A-08 Plan count (11) is forced, not chosen.** The file-count rule (each plan under 15 files), the one-registration-per-plan rule (a suite's six-file registration set changes in one commit, one suite family per plan) and the hard-gate ordering (gate, independent second reader, then Core) fix the count. This replaces the earlier "about 3 plans" estimate, which the decision already allowed the planner to split.
- **A-10 Tests-first red commits are exempt from "every commit green" (2026-12-01, revision pass 2).** Commits that add expected values and failing tests before the Core code that satisfies them (the oracle and red commits in 16-06, 16-07 and 16-08) are exempt from the rule that every commit keeps the portable check green; they are marked red by design and are not check points. Every other commit of the phase stays green, including the whole revision work (16-04 and 16-05).
- **A-11 Manual source and basis (2026-12-01, revision pass 2).** The Renesas SH7750 hardware manual (document R01UH0456EJ0702 Rev. 7.02) is obtained as agent research of a cited public source, not through any project tool: canonical page https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware. Requests carry no project, user or contact details. A copy may be kept only under the ignored directory `build-outside-program/manuals` to read and hash it, and is never committed. A hash that differs from the pin `eaca2e6b83cad904c2518a693e11633664841520d03b6f3ddc6de778368e95bc` means a different edition and the gate stops for a decision.
- **A-09 Core budget decision point.** At the phase soft cap of 1,919 total Core lines the executor stops and reports to the orchestrator before continuing; the 1,967 warning is never crossed without that report and a decision. Code is never compressed to fit.
- **A-12 SCBRR2 accept set is exactly 26 (2026-12-01; owner chose the fresh-reader re-check option when the gate stopped).** The independent second reader and the first reader agreed on every value row but disagreed on one design row (any byte vs only 26). The accept set for the baud-rate register is exactly the value 26, the only value the program writes (the manual allows 0 to 255; widen only with a source and a test), consistent with the exact-value convention for every other register. The earlier lines saying "any byte" (accept sets, research and the gate's accept table) are superseded. The recorded STOPPED verdict stays in the gate record unedited; a fresh independent reader re-derives this one row under the restated rule and the new verdict is appended to the record, derived only from independent agreement.
</amendments>
