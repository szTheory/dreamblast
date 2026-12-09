# Phase 15: Third-Party Judge - Context

**Gathered:** 2026-12-01
**Status:** Ready for planning

<domain>
## Phase Boundary

Every integer instruction form the Core already executes is checked against hash-pinned
third-party vectors, on a split CPU unit that leaves existing behavior unchanged.
Requirements: JUDGE-01, JUDGE-02, JUDGE-03, JUDGE-04, QUAL-07, QUAL-10, QUAL-11.

No new instruction forms, no public header change, no new profile and no native lane run.

Read first: `.planning/research/V05-PHASE15.md` (file-level findings, re-anchor table,
link inventory), `.planning/research/V05-GAME-PLAN.md` and
`.planning/research/NEXT5-DIFFERENTIAL-CPU.md` (corpus facts and defects).

</domain>

<decisions>
## Implementation Decisions

All items below are adopted from the 2026-12-01 research under the standing instruction in
`.planning/AUTONOMY.md` (automatic adoption of coherent recommendations within selected
scope). None changes scope, authority, cost or a publication boundary. Owner decisions
recorded on 2026-12-01 are marked as such.

### Order and stop gate
- Step zero comes before any build, test or tool edit: copy the unarchived v0.4 records listed in the research (guest manifests and products, `ctest.xml` files, live consumer, control and positive records, `build-phase14/native/runs/`) into a new ignored `build-keep-v04/`, record digests, then use a new build directory. Never run the toolchain bootstrap. Run no native lane in this phase.
- The two cheap preconditions (control-ledger pin including the mutant result lines, then a throughput baseline) come before any Core edit.
- The first Core-touching work is the riskiest assumption: private header plus bus pointer on the unsplit Core, harness linked to the shipped library, the already-decoded vector files run. No build-recipe edits at that point, so a stop costs no guest rebuild. If that exceeds one executor, cut to three files first.
- Stop and report, without working around it, if the split cannot keep existing behavior, the seam needs a public header change or a weaker Core alignment or privilege rule, or the vectors cannot be admitted. The test-program and manual-value fallback is an owner decision.

### CPU split, seam and dispatch
- Keep `src/dreamblast.c` (lifecycle API, memory map, bus, PVR, Maple, AICA, TMU, observers); add `src/db_cpu.c` (run loop, decode, status register and bank, exception entry, instruction semantics) and an uninstalled private `src/db_internal.h` with a narrow interface. Add the header to build identity inputs. — **Reversibility:** costly — mutation anchors, recipe source lists and the same-source tests all follow the file layout.
- Test seam is a private bus pointer in the machine struct (NULL by default) with fetch, read and write at widths 1, 2 and 4; the harness links the real `dreamblast_core` archive. Alignment and privilege checks stay above the bus; RAM-only fetch and map checks sit below it; PC-relative literals go through `read`. No link-time substitution and no compile-time test build. — **Reversibility:** costly — the harness depends on the private layout.
- Dispatch is one static row table `{mask, match, profile bits, slot-illegal bit, op}` expanded per instance into a 64 KiB decode index, then one switch. Keep fetch check, timer fire and accept, decode, slot-illegal, execute, commit order; a row absent from a profile yields unsupported, never slot-illegal; refusals return before mutation. Keep switch-arm statements and local names verbatim. Profile bits leave room for later profiles. Assert at most 255 rows and disjoint rows. — **Reversibility:** costly — mutation lanes anchor on the rows. If the baseline shows a measured loss, a plain switch is the fallback.
- Prove equivalence with an old-versus-new sweep (all 65,536 words, both profiles, slot and non-slot, register seeds covering RAM, RAM end, video memory, each device window, the P4 window, unaligned, unmapped and both privilege modes) with zero differences, plus unchanged mutants, dormant record and recorded guests in Release and sanitizer builds.
- One derived Core source list replaces the hard-coded lists (helper in `verification.py`, with a control that it equals CMake's list). Recipe files are edited once, followed by one guest rebuild with the retained toolchain.
- Re-anchored mutants must be killed in the same named groups. Save each mutant's result line and first failing line before the split and compare after.

### Vector lane and exclusion ledger
- `tools/vectors.py fetch|verify|judge`, wrapped by `scripts/check-vectors.sh`. Network use only in `fetch` (owner approved fetch-only, hash-pinned vectors): per-file HTTPS at the pinned commit into ignored `build-vectors/`, read capped, hash checked before an atomic rename. CTest never fetches.
- Commit only project-authored data: a manifest of all 167 integer file names, sizes and hashes (checked once against the combined digest in the differential research) and a ledger with rules, manual citations, per-file total, admitted and excluded-by-rule counts and the unjudged list. No downloaded vector data, and no values derived from it, in files or committed logs.
- A C reader and comparator checks size and magic, the ordered memory-access list and every record field; unmodelled registers must be unchanged or fail. Access reasons outrank register reasons. Failures print file, index and field; values only on request.
- Exclusions are first-match predicates over opcode and initial state, written before the first run, never over the Core's result, each with a manual citation independent of any reference model. Candidate names: `trapa-no-entry`, `rte-slot-old-bank`, `enters-user-mode`, `privileged-in-user`, `unaligned-data`, `self-branch`. Count drift, an unused rule, an unknown rule or admitted plus excluded not equal to the file total fails. A new disagreement stops for a decision. The Core is never changed to match a corpus defect.
- Every decoded word belongs to exactly one manifest pattern or the unjudged list, and each pattern is wholly decoded and judged or wholly refused. A form with no vector file is unjudged, which is not an exclusion rule.
- Two suites: portable `vector_contract` (synthetic project-authored records: wrong register, missing access, extra access, truncated, altered, missing, count drift, unused rule) and full-tier `integer_vectors`. A missing corpus exits non-zero with a named reason; no skip code; the portable tier never claims judgement. The lane also runs the three reject controls on an in-memory copy of one admitted record.
- Register each new suite in CMake, `tests/required-suites.json`, the three sets in `tests/test_scene_qualification.py`, the inventory sentence, the ledger and the pin, in the same commit. Keep requirement identifiers and planning wording out of source, tests, tools and docs.

### Ledger pin and baseline
- Pin SHA-256 of the raw ledger bytes plus entry count in `verification.py` as an appended history `(sha, count, reason)` whose last element is enforced by `check.py` before use and by `evidence_contract`. First entry is the current ledger (`c2c5030e…6e9d`, 42 entries); the second adds the mutant result lines before any Core edit.
- New small `tools/throughput.c` plus runner, committed before the first dispatch change; the old benchmark stays unchanged. Workloads: the diagnostic branch loop, the admitted interactive guest with neutral input, and a short scene loop of late-chain system forms. Release, sanitizers off, same compiler and machine, at least 500M instructions per sample, 9 interleaved samples, median and range, load and identity recorded in the phase directory, with A/A pairs. No pass threshold. Closeout rebuilds the baseline commit and alternates old and new; stored numbers are reference only.

### Prose identity and link audit
- Remove `README.md` and `docs/verification.md` from the source identity, ignore `.DS_Store`, keep workflows. Every evidence acceptance path (check validation, paced qualification, native canonical validation) re-runs the public-text checks on current text and refuses by name. Controls in both directions: prose and `.DS_Store` edits stay current; one edit each to source, tests, tools, CMake and fixtures or manifests is stale; prose with an injected identifier is refused.
- Replace the Sega links and the Yamaha audio manual links with pinned community or emulator sources, labelled lower grade, and label the one unsourced check as a gap (owner, 2026-12-01). Pin MAME to a commit, not `master`. Say that replacements are not independent of the vendor documents where that is true. Planning-only links stay in history and are listed in an audit record. Editing `interactive.json` changes the pinned reviewed-manifest digest; update it deliberately.

### Plan shape and bounds
- About five plans: preconditions; seam and first vector run (stop gate); lane contract; split, table, sweep and re-anchor; prose identity, link audit, docs and line count. The planner may fold the first two only if one executor can hold them.
- Core line warning for this phase: 250 added lines (estimate 140–230); the milestone stop is 2,517 total lines in `src/` and `include/` (owner). Record the total at phase end. Never compress code to pass a limit.
- One plan check, a second only for blockers. Portable tier may run with parallel jobs after repeated Release and sanitizer runs confirm it. Full Release and sanitizer checks run serially, never concurrently, because both share one compiled-guest checkpoint. Record wait time.

### Decided autonomously
- [Vector lane] Q: "Names of the lane commands, script, suites and exclusion rules?" → Selected: "As listed above; planner may adjust" — local names with few call sites.
- [Delivery] Q: "Where do step-zero copies go?" → Selected: "Ignored build-keep-v04 with recorded digests" — local ignored files.

### Claude's Discretion
None delegated by the owner.

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- `src/dreamblast.c` (1,173 lines) and `include/dreamblast/dreamblast.h` (144 lines): the whole Core.
- `tools/verification.py` (source identity, control-ledger validation), `tools/check.py` (canonical check behind `sh scripts/check.sh`), `tests/required-controls.json`, `tests/required-suites.json` (schema 2, portable and local-toolchain tiers).
- Timer and paced mutation lanes (`tests/test_timer_metadata.py`, `tests/test_paced_metadata.py`) and the dormant-equivalence record.

### Established Patterns
- Expected values and rules are written and committed before the code they judge, each with a citation and a negative control.
- Every new suite is added to the required list, exactly one tier array and the hard-coded expected sets in the same commit.
- Commit guard treats `main` as protected: work happens on `gsd/phase-15-third-party-judge`; the orchestrator fast-forwards `main` after verification.

### Integration Points
- Core source lists are repeated in `CMakeLists.txt`, `tools/compiled_artifact.py`, `tools/compiled_guest.py`, `tools/interactive_guest.py`, `tools/paced_guest.py`, `tools/check_host.py`, `tools/check_interactive_host.py`, `tests/test_package.py`; the metadata tests copy Core files and three probes include the `.c` file.
- Retained guest manifests hash several tool files, so editing them forces a rebuild that overwrites `build-phase9`, `build-phase10` and `build-phase14` outputs.

</code_context>

<specifics>
## Specific Ideas

- Any research or planning step must not build into the existing `build*` directories before step zero is done.
- A vector pass is agreement with an admitted subset of an emulator-generated corpus, never hardware accuracy.
- Failure output and committed evidence carry no vector values and no personal paths.

</specifics>

<deferred>
## Deferred Ideas

- New instruction forms (Phases 16 and 17).
- Speed comparison and public limitation wording (Phase 18).
- Widening control-ledger suite coverage and the other v0.4 test leftovers (Future Requirements or unassigned).

</deferred>
