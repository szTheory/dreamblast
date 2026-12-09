# Phase 15: Third-Party Judge - Research

**Researched:** 2026-12-01
**Domain:** C17 SH-4 core split and test seam, hash-pinned vector lane, evidence tooling (Python, CMake/CTest)
**Confidence:** HIGH for the repository map; MEDIUM for the corpus record layout; LOW for how the Core will fare against the corpus

<user_constraints>
## User Constraints (from CONTEXT.md)

### Locked Decisions
All items below are adopted from the 2026-12-01 research under the standing instruction in `.planning/AUTONOMY.md` (automatic adoption of coherent recommendations within selected scope). None changes scope, authority, cost or a publication boundary. Owner decisions recorded on 2026-12-01 are marked as such.
#### Order and stop gate
- Step zero comes before any build, test or tool edit: copy the unarchived v0.4 records listed in the research (guest manifests and products, `ctest.xml` files, live consumer, control and positive records, `build-phase14/native/runs/`) into a new ignored `build-keep-v04/`, record digests, then use a new build directory. Never run the toolchain bootstrap. Run no native lane in this phase.
- The two cheap preconditions (control-ledger pin including the mutant result lines, then a throughput baseline) come before any Core edit.
- The first Core-touching work is the riskiest assumption: private header plus bus pointer on the unsplit Core, harness linked to the shipped library, the already-decoded vector files run. No build-recipe edits at that point, so a stop costs no guest rebuild. If that exceeds one executor, cut to three files first.
- Stop and report, without working around it, if the split cannot keep existing behavior, the seam needs a public header change or a weaker Core alignment or privilege rule, or the vectors cannot be admitted. The test-program and manual-value fallback is an owner decision.
#### CPU split, seam and dispatch
- Keep `src/dreamblast.c` (lifecycle API, memory map, bus, PVR, Maple, AICA, TMU, observers); add `src/db_cpu.c` (run loop, decode, status register and bank, exception entry, instruction semantics) and an uninstalled private `src/db_internal.h` with a narrow interface. Add the header to build identity inputs. — **Reversibility:** costly — mutation anchors, recipe source lists and the same-source tests all follow the file layout.
- Test seam is a private bus pointer in the machine struct (NULL by default) with fetch, read and write at widths 1, 2 and 4; the harness links the real `dreamblast_core` archive. Alignment and privilege checks stay above the bus; RAM-only fetch and map checks sit below it; PC-relative literals go through `read`. No link-time substitution and no compile-time test build. — **Reversibility:** costly — the harness depends on the private layout.
- Dispatch is one static row table `{mask, match, profile bits, slot-illegal bit, op}` expanded per instance into a 64 KiB decode index, then one switch. Keep fetch check, timer fire and accept, decode, slot-illegal, execute, commit order; a row absent from a profile yields unsupported, never slot-illegal; refusals return before mutation. Keep switch-arm statements and local names verbatim. Profile bits leave room for later profiles. Assert at most 255 rows and disjoint rows. — **Reversibility:** costly — mutation lanes anchor on the rows. If the baseline shows a measured loss, a plain switch is the fallback.
- Prove equivalence with an old-versus-new sweep (all 65,536 words, both profiles, slot and non-slot, register seeds covering RAM, RAM end, video memory, each device window, the P4 window, unaligned, unmapped and both privilege modes) with zero differences, plus unchanged mutants, dormant record and recorded guests in Release and sanitizer builds.
- One derived Core source list replaces the hard-coded lists (helper in `verification.py`, with a control that it equals CMake's list). Recipe files are edited once, followed by one guest rebuild with the retained toolchain.
- Re-anchored mutants must be killed in the same named groups. Save each mutant's result line and first failing line before the split and compare after.
#### Vector lane and exclusion ledger
- `tools/vectors.py fetch|verify|judge`, wrapped by `scripts/check-vectors.sh`. Network use only in `fetch` (owner approved fetch-only, hash-pinned vectors): per-file HTTPS at the pinned commit into ignored `build-vectors/`, read capped, hash checked before an atomic rename. CTest never fetches.
- Commit only project-authored data: a manifest of all 167 integer file names, sizes and hashes (checked once against the combined digest in the differential research) and a ledger with rules, manual citations, per-file total, admitted and excluded-by-rule counts and the unjudged list. No downloaded vector data, and no values derived from it, in files or committed logs.
- A C reader and comparator checks size and magic, the ordered memory-access list and every record field; unmodelled registers must be unchanged or fail. Access reasons outrank register reasons. Failures print file, index and field; values only on request.
- Exclusions are first-match predicates over opcode and initial state, written before the first run, never over the Core's result, each with a manual citation independent of any reference model. Candidate names: `trapa-no-entry`, `rte-slot-old-bank`, `enters-user-mode`, `privileged-in-user`, `unaligned-data`, `self-branch`. Count drift, an unused rule, an unknown rule or admitted plus excluded not equal to the file total fails. A new disagreement stops for a decision. The Core is never changed to match a corpus defect.
- Every decoded word belongs to exactly one manifest pattern or the unjudged list, and each pattern is wholly decoded and judged or wholly refused. A form with no vector file is unjudged, which is not an exclusion rule.
- Two suites: portable `vector_contract` (synthetic project-authored records: wrong register, missing access, extra access, truncated, altered, missing, count drift, unused rule) and full-tier `integer_vectors`. A missing corpus exits non-zero with a named reason; no skip code; the portable tier never claims judgement. The lane also runs the three reject controls on an in-memory copy of one admitted record.
- Register each new suite in CMake, `tests/required-suites.json`, the three sets in `tests/test_scene_qualification.py`, the inventory sentence, the ledger and the pin, in the same commit. Keep requirement identifiers and planning wording out of source, tests, tools and docs.
#### Ledger pin and baseline
- Pin SHA-256 of the raw ledger bytes plus entry count in `verification.py` as an appended history `(sha, count, reason)` whose last element is enforced by `check.py` before use and by `evidence_contract`. First entry is the current ledger (`c2c5030e…6e9d`, 42 entries); the second adds the mutant result lines before any Core edit.
- New small `tools/throughput.c` plus runner, committed before the first dispatch change; the old benchmark stays unchanged. Workloads: the diagnostic branch loop, the admitted interactive guest with neutral input, and a short scene loop of late-chain system forms. Release, sanitizers off, same compiler and machine, at least 500M instructions per sample, 9 interleaved samples, median and range, load and identity recorded in the phase directory, with A/A pairs. No pass threshold. Closeout rebuilds the baseline commit and alternates old and new; stored numbers are reference only.
#### Prose identity and link audit
- Remove `README.md` and `docs/verification.md` from the source identity, ignore `.DS_Store`, keep workflows. Every evidence acceptance path (check validation, paced qualification, native canonical validation) re-runs the public-text checks on current text and refuses by name. Controls in both directions: prose and `.DS_Store` edits stay current; one edit each to source, tests, tools, CMake and fixtures or manifests is stale; prose with an injected identifier is refused.
- Replace the Sega links and the Yamaha audio manual links with pinned community or emulator sources, labelled lower grade, and label the one unsourced check as a gap (owner, 2026-12-01). Pin MAME to a commit, not `master`. Say that replacements are not independent of the vendor documents where that is true. Planning-only links stay in history and are listed in an audit record. Editing `interactive.json` changes the pinned reviewed-manifest digest; update it deliberately.
#### Plan shape and bounds
- About five plans: preconditions; seam and first vector run (stop gate); lane contract; split, table, sweep and re-anchor; prose identity, link audit, docs and line count. The planner may fold the first two only if one executor can hold them.
- Core line warning for this phase: 250 added lines (estimate 140–230); the milestone stop is 2,517 total lines in `src/` and `include/` (owner). Record the total at phase end. Never compress code to pass a limit.
- One plan check, a second only for blockers. Portable tier may run with parallel jobs after repeated Release and sanitizer runs confirm it. Full Release and sanitizer checks run serially, never concurrently, because both share one compiled-guest checkpoint. Record wait time.
#### Decided autonomously
- [Vector lane] Q: "Names of the lane commands, script, suites and exclusion rules?" → Selected: "As listed above; planner may adjust" — local names with few call sites.
- [Delivery] Q: "Where do step-zero copies go?" → Selected: "Ignored build-keep-v04 with recorded digests" — local ignored files.

### Claude's Discretion
None delegated by the owner.

### Deferred Ideas (OUT OF SCOPE)
- New instruction forms (Phases 16 and 17).
- Speed comparison and public limitation wording (Phase 18).
- Widening control-ledger suite coverage and the other v0.4 test leftovers (Future Requirements or unassigned).
</user_constraints>

<phase_requirements>
## Phase Requirements

| ID | Description (short) | Research support |
|----|---------------------|------------------|
| JUDGE-01 | Local lane fetches pinned vectors, verifies hashes, fails on missing/altered/truncated | Map row, Pitfall 7, record layout |
| JUDGE-02 | Every executed integer form judged or excluded by counted, cited rule | Pitfalls 1-3, coverage design |
| JUDGE-03 | Split CPU unit, table dispatch, test seam; public header and behavior unchanged | Map rows, Pitfalls 4-6, 8 |
| JUDGE-04 | Wrong register, missing access, extra access each rejected | Validation Architecture |
| QUAL-07 | Control-ledger contents pinned | Map row, Pitfall 9 |
| QUAL-10 | Sega and Yamaha links audited, nothing rests only on them | Map row |
| QUAL-11 | Prose-only edits keep evidence current | Map row, finding on a fourth acceptance path |
</phase_requirements>

## Summary

No upstream claim checked against the repository was wrong (including the link line numbers and the 9 vendor URLs); the gaps are omissions. Confirmed: 1,317 Core lines; 48 decoded rows (15 diagnostic, 14,865 words; scene 30,018 words, recomputed by hand from `src/dreamblast.c`); 25 paced mutants all in the CPU, 10 timer mutants splitting 5/5; ledger 42 entries over 12 suites with digest `c2c5030e...6e9d`; 101 source-identity files against 99 recorded by the v0.4 check, differing only by the two `.DS_Store` files. All three retained guest manifests still match current recipe and source hashes, so the v0.4 state is intact.

Seven things upstream and CONTEXT do not cover, in order of risk: (1) the Core masks SSR on `LDC`/`LDC.L` as a declared model choice, and corpus behavior there is unknown; (2) odd branch targets would fetch-fault in the Core and no candidate rule covers them; (3) the stop-gate plan must edit both mutation lanes, or they fail as soon as the Core includes a private header; (4) the lanes discard the first failing line that must be saved; (5) a fourth evidence acceptance path exists (`check_paced_host.expectation`); (6) the default test command rewrites unpreserved v0.4 records; (7) a runtime disjointness assert could break the mutation lanes after Phase 17 widens the table.

**Primary recommendation:** Serial plans; split the large fourth plan into "pure move plus recipes plus rebuild" and "table plus sweep" (six plans); make the 15-02 three-file cut include an `LDC Rm,SSR` file and a `JMP` file.

## Project Constraints (from CLAUDE.md / AGENTS.md)
- Portable C core; small justified dependencies; track copied code. Host owns filesystem, clocks and durable writes.
- Imported data is bounded untrusted input; no redistributed test data without documented permission.
- Run apps and tests in the background. Public artifacts carry no personal paths, private locators, credentials or protected material.

## Architectural Responsibility Map

| Capability | Primary tier | Secondary | Rationale |
|------------|-------------|-----------|-----------|
| Instruction semantics, decode, exceptions | Core `src/db_cpu.c` | - | Only place behavior lives |
| Memory map, devices, TMU, bus seam | Core `src/dreamblast.c` | `src/db_internal.h` | Map checks sit below the seam |
| Record parsing, comparison, exclusion predicates | C harness in `tests/` | - | Needs private state; no JSON in C |
| Fetch, hashing, ledger counts, reporting | Python `tools/vectors.py` | - | Host owns network and files |
| Registration, pins, acceptance | CMake/CTest, `tools/verification.py` | `check.py`, qualifiers | Existing evidence chain |

## Standard Stack
Existing only: C17 with `-Wall -Wextra -Wpedantic -Werror` (`db_strict`), `cmake_minimum_required(VERSION 3.26)`, `find_package(Python3 3.9 ...)`, Python standard library (`hashlib`, `urllib.request`, `json`, `os.replace`) [VERIFIED: CMakeLists.txt:1,9,16-39]. No package installs. **Package Legitimacy Audit:** not applicable (no packages).

## Requirement to File Map

| Req | Change | Notes checked against source |
|-----|--------|------------------------------|
| QUAL-07 | `tools/verification.py`: pin history plus `validate_ledger_pin(bytes, ledger)`; `tools/check.py` call right after the ledger read (lines 143-146, stage `controls`); `tests/test_evidence_contract.py` `ledger_group` (delete-entry, changed-byte); `tests/test_harness.py` wiring control that patches `driver['helpers']['validate_ledger_pin']`, like the tier-evidence one | `EXPECTED_LEDGER_CONTROLS = 16` is printed in a pinned ledger line; count pin controls separately, or change the line only in the same commit as pin entry 2 |
| QUAL-07 | `tests/required-controls.json`: +35 `MUTANT <id> killed by group <g>` entries (10 timer, 25 paced), tiers portable and full | Lines already printed by both lanes |
| JUDGE-03 | Both `tests/test_*_metadata.py` lanes: print each mutant's first stderr line (`run_mutant` computes `first`, then discards it), in 15-01, before any Core edit | Do not change the `MUTANT` line text |
| JUDGE-03 | 15-02: new `src/db_internal.h`; `src/dreamblast.c` struct moves out, add `bus`; six access sites (fetch, store arm, load arm, PC literal, `load32`, `store32`) call `guest_fetch/read/literal/write`; `CMakeLists.txt:187` identity inputs gain the header; both lanes' `make_tree` copy the header | See Pitfalls 4, 5 |
| JUDGE-03 | 15-04: `src/db_cpu.c`; one CMake list variable for `add_library` (line 40), identity (187) and `--core` (133, 152, becomes `nargs='+'`); three same-source tests include both `.c` files; lanes copy all `src/*`, apply each anchor exactly once across all files (`two-matches` stays two `tmu_refresh(machine);`) | `observer_refusal` and `FLIP_ANCHOR` stay in `dreamblast.c` |
| JUDGE-03 | Derived list helper in `verification.py` used by `compiled_artifact.py:372`, `interactive_guest.py:21`, `paced_guest.py:30` (keep the name `CORE_SOURCES`), `tests/test_package.py:128`, `check_host.py` and `check_interactive_host.py` `CORE_INPUTS`; `check_paced_host.py:74` derives. Update `--core` commands in `docs/verification.md:621,697` | Leave `f7c0729` citations and dormant `captured_with` (the test checks only the recorded path string). Put the helper-equals-CMake and byte-flip identity controls in `measurement_contract` (no ledgered line) |
| JUDGE-01 | New `tools/vectors.py`, `scripts/check-vectors.sh`, `tests/fixtures/sh4/vector_manifest.json`; `build-vectors/` is already ignored by `/build*/` | CMake cache variable for the corpus directory gives the `missing_corpus` control |
| JUDGE-02/04 | New `tests/vector_judge.c` (links `dreamblast_core`, `-Isrc`), `tests/test_vectors.py`, `tests/fixtures/sh4/vector_ledger.json` | Harness emits per-file counts; Python compares them with the ledger |
| JUDGE-01/02 | Registration, one commit: `CMakeLists.txt` (`vector_contract` portable; `integer_vectors` inside the full-tier block, line 157), `required-suites.json` (42 to 44, 33 portable, 11 local), `test_scene_qualification.py:264-297` (sets and the literals 32 and 10), `docs/verification.md:409` sentence, ledger (local suite tiers must be `["full"]`), pin | |
| QUAL-11 | `verification.py:20-29` drop two files and `.DS_Store`; shared `require_public_text(root)` (runs `test_evidence_contract.py --group public`) called from `measure.validate_check`, `qualify_paced.validate_check` or its caller, `check_host.validate_current_canonical_check` callers, and `check_paced_host.expectation`; controls in `tests/test_measure.py` | Native validator swallows `ValueError` and returns `None`; raise a named refusal where it is visible. `test_tier_contract.native_validation` copies only two files into its synthetic root; supply the new call. Keeping new controls out of `test_paced_host.py` avoids a ledger and pin change (`34/34`) |
| QUAL-10 | `README.md:165`; `docs/verification.md:77,114,117`; `tests/fixtures/sh4/interactive.json:61`; `tests/test_interactive_fixture.py:115` and `REVIEWED_MANIFEST_SHA256` (line 21, digest of compact sorted-key JSON, not of the file) | `interactive.json` is not a guest recipe input; no rebuild |

### Source facts the first Core plan depends on (verbatim)
- Identity: `set(_db_identity_inputs include/dreamblast/dreamblast.h src/dreamblast.c CMakeLists.txt cmake/DreamblastConfig.cmake.in)` [VERIFIED: CMakeLists.txt:187]. Each input is hashed as `path:sha256`, joined with compiler, target, config, flags, library compile options and IPO/PIC settings, into `dreamblast-<sha>`, written to the generated header and `identity-<config>.txt` [VERIFIED: CMakeLists.txt:186-214].
- Guest rebuild triggers: `RECIPES = ('tools/compiled_artifact.py', 'tools/compiled_guest.py', 'tools/sh4-toolchain.json')` [VERIFIED: tools/compiled_artifact.py:25]; interactive and paced add their own tool [VERIFIED: tools/interactive_guest.py:18; tools/paced_guest.py:21]. `CMakeLists.txt`, `verification.py` and the lanes are not recipes. `CORE_SOURCES=('src/dreamblast.c','include/dreamblast/dreamblast.h','CMakeLists.txt','cmake/DreamblastConfig.cmake.in')` [VERIFIED: tools/paced_guest.py:30] guards only consumer records, which every full check rewrites.
- Internals access: `#include "../src/dreamblast.c"` [VERIFIED: tests/test_audio_counter.c:2], same in `test_system_probe.c:10` and `test_timer_probe.c:20`; those targets get `include` and the generated directory only, and link no library.
- Lane tree: `(tree / 'src/dreamblast.c').write_text(core_text, encoding='utf-8')` is the only source copied [VERIFIED: tests/test_timer_metadata.py:459-466]; paced is alike (lines 471-476).
- Registration: `add_test` plus `set_tests_properties(... TIMEOUT)` in CMake; `'portable and local_toolchain must partition required'` [VERIFIED: tools/verification.py:213]; `LEDGER_ENTRY_KEYS = {'suite', 'tiers', 'line'}` [VERIFIED: tools/verification.py:272], each line exactly once in that suite's output (lines 350-352).

## Architecture Patterns

```
pinned commit --(fetch only: HTTPS, cap, SHA-256, atomic rename)--> build-vectors/
manifest.json --> vectors.py verify (hash every file) --> vectors.py judge
   per file: vector_judge: read record -> first-match exclusion predicate (inputs only)
             -> set private state, bus = record -> db_run(4) -> access list, then registers
   counts --> compare with vector_ledger.json --> PASS lines --> CTest --> control ledger + pin
```

**Seam (shape is a recommendation).** `db_bus { fetch, read(width), write(width), context }`, `const db_bus *bus` in `db_machine`, NULL from `calloc`, untouched by `initialize()`. Alignment stays above; `(pc & 1U)` stays at the loop top and only the RAM span moves under `bus == NULL`. The fetch call stays after `tmu_fire`. Write values arrive width-masked (record this). Design these as the final narrow interface so 15-04 only moves them.

**Harness state per record** (never `db_load`): `state.gpr/pc/t`, `state.retired = 0`, pending branch 0, `loaded = 1`, `sr` raw without T, `ssr`, `spc`, `sgr`, `vbr`, `bank`, `tmu_wake = UINT64_MAX`; create one scene-profile instance. Compare SR as `sr | t`.

**Record layout** [CITED: github.com/SingleStepTests/sh4 `transcode_json.py` at `48975cb1`, read through a summarizing fetcher; MEDIUM]: i32 size; initial state (8-byte header, 69 u32); final state (same); cycles (12-byte header, 4 x `<IIIIQIIQI`: actions, fetch addr, fetch val, write addr, write val u64, write size, read addr, read val u64, read size; actions bits 4 fetch, 2 write, 1 read); opcodes (8-byte header, 5 u32). 4+284+284+188+28 = 788. State order: R0-15, R_0-7, FP0[16], FP1[16], PC, GBR, SR, SSR, SPC, VBR, SGR, DBR, MACL, MACH, PR, FPSCR, FPUL. Unmodelled by the Core: FP0, FP1, GBR, DBR, MACL, MACH, PR, FPSCR, FPUL. The script skips the header words, so magic values are not documented there; confirm them on fetched files.

**Coverage check** can be portable: it needs only committed manifest names and the Core. Probe all 65,536 words by executing each with a benign state (MD=1, BL=0, SSR.MD=1, reads returning an aligned value with MD set); "not decoded" is the unsupported stop. Behavioral probing survives the 15-04 refactor.

## Don't Hand-Roll
| Problem | Use instead |
|---------|-------------|
| SHA-256 or JSON in C | Verify and parse in Python (`hashlib`, strict `_pairs`) |
| Bounded reads, atomic writes, child limits | Patterns in `compiled_artifact.py` `bounded`, `write`, `execute` |

## Runtime State Inventory
| Category | Items | Action |
|----------|-------|--------|
| Stored data | Guest manifests, consumer and control records, `check.json` in ignored build directories | Copy first; regenerate |
| Live service config, OS-registered state, secrets | None found in source | - |
| Env vars | `DREAMBLAST_BUILD_DIR` selects the CMake directory only; guest directories are fixed names | Set it on every check |
| Build artifacts | `build-phase9/10/14/guest`, retained toolchain in `build-phase9` | One rebuild in 15-04; never bootstrap |

## Common Pitfalls

1. **SSR mask.** Core: `machine->ssr = machine->state.gpr[n] & DB_SR_MASK;` [VERIFIED: src/dreamblast.c:928; `.L` at 939]. Project record: "the manual does not say how its reserved bits read back, so this is a model choice" [VERIFIED: tests/fixtures/sh4/system_literals.json:982]. Upstream lists no SSR disagreement, but its reference model was not the Core. If the corpus keeps all bits, most vectors of two forms disagree and no manual-silent rule is citable. Test early; this is a stop-for-decision, not a Core edit.
2. **Odd fetch addresses.** The loop faults on `(pc & 1U) != 0U` [VERIFIED: src/dreamblast.c:989]. The corpus answers any fetch address, so an odd `JMP` register or `RTE` SPC would stop the fourth instruction. Before the first run, count predicate matches on inputs; if non-zero, add a cited rule (for example `unaligned-fetch`) in the rules commit.
3. **Rules that may count zero or need record inputs.** Upstream's 3 self-branches are "BF/S or BT/S"; BT/S is not decoded, so `self-branch` may match nothing and fail as unused. `enters-user-mode` for `LDC.L ...,SR` depends on the recorded read value: define "initial state" to include recorded read inputs. Fix precedence before pinning counts. Commit predicates and citations before the first run commit.
4. **Private header breaks the lanes in 15-02.** Scratch trees hold only `dreamblast.c`; copy the header there. Keep every anchored constant in `.c` files. "No recipe edits" still allows CMake and test edits (no rebuild). Until 15-04 the consumer-record guard does not hash the header.
5. **Unifying access paths changes behavior.** PC literals check RAM only and always report load fault (lines 1110-1122); do not route the default path through `resolve_memory`. Legacy load/store arms gate Maple/AICA fault classes on `machine->scene` (lines 1071-1074, 1095-1098); `access_fault_stop` does not. Keep the gate.
6. **Split and table.** TMU stays in `dreamblast.c`, so `tmu_fire`/`tmu_request` become external; keeping anchor names means unprefixed archive symbols (or `#define` aliases in the header). Hot accessors across two units are not inlined (no LTO): keep fetch helpers `static inline` in the header and measure after the move and after the table separately. Rows with the slot-illegal bit are exactly BRA, JMP, BF/S, BF, BT, both PC literals, TRAPA, RTE and both SR loads. Enforce the row limit with `_Static_assert`; check disjointness in a test, not an `assert` in `db_create`: lanes compile with `-O1` and no `NDEBUG`, so a widened-mask mutant that overlaps would abort instead of failing in its group (no overlap with today's 48 rows). Widened rows are `0xfd00/0xc900` and `0xf00d/0x400d`.
7. **Manifest bootstrap.** The combined digest covers 233 files, so creating the manifest needs one fetch of all 233 (including 58 float files) into ignored scratch; the lane then fetches 167. 167 = 175 non-`1111` files minus 8 FPUL/FPSCR transfers [ASSUMED: select by encoding, confirm names]. Corpus directory path and name format are not recorded in repo research.
8. **Recorded guests.** Interactive polls/retired and the paced trace are asserted; compiled `neutral=`/`pressed=` counts are only range-checked. Save them from the step-zero copy and compare after the split.
9. **Pin churn.** Any changed ledger line (counts in a PASS line) needs a new pin entry in the same commit.
10. **Destroying evidence.** `.planning/config.json` has `"test_command": "sh scripts/check.sh"`: full tier, `build/`, and it rewrites consumer, control and package records in `build-phase9/10/14` and prunes older `consumers/package-*`. No executor or orchestrator may run it before step zero. After `integer_vectors` is registered every full check needs the corpus (configure must not: `tier_contract` configures both tiers for real); between recipe edit and rebuild only the portable tier passes.
11. **Two "interactive guests".** The hand-written one is `"id": "case_interactive_guest_words", "size": 484` [VERIFIED: tests/fixtures/sh4/interactive.json:48]; the compiled one is `"bytes": 216` [VERIFIED: tests/fixtures/sh4/compiled_interactive.json:11]. Use the 484-byte words (upstream's choice; portable, `tools/encode_interactive_fixture.py`).
12. **`.DS_Store`** stays in the identity until 15-05; a Finder write mid-check fails it.

## Ordering Hazards and Plan Sizes
All plans are serial: they share `CMakeLists.txt`, `verification.py`, the ledger and the pin.

| Plan | Contents, in commit order | Size for one executor |
|------|---------------------------|-----------------------|
| 15-01 | Step zero; toolchain `admit` preflight; pin entry 1; lane first-line print; `MUTANT` entries plus entry 2; throughput tool, runner, CMake target, baseline with A/A | ~10 files, ~300 lines; fits |
| 15-02 stop gate | Manifest and fetch/verify; reader plus predicates and citations; seam, header, lane copy; 3 files (include SSR and `JMP`); then all 48 | ~10 files, 600-800 lines; largest risk, checkpoint at 3 files; do not fold with 15-01 |
| 15-03 | Pinned counts, contract suite, coverage, both suites registered, pin | ~12 files, ~500 lines; fits |
| 15-04a | Pure move to `db_cpu.c`, derived list, lane file field, recipe edits once, one rebuild, serial Release then sanitizer | ~15 files, mostly moved lines; fits |
| 15-04b | Row table and switch, four row mutants, sweep, throughput check, serial checks | ~5 files, ~200 lines plus scratch sweep; no recipe edit, no second rebuild |
| 15-05 | Prose identity, four acceptance paths, links, audit record, line count, final serial checks | ~14 files, ~200 lines; fits |

Final plan numbering, set at planning, differs from this table and from other plan numbers in this document after 15-03: 15-04 is the pure CPU move; 15-05 is the derived source list, the single recipe edit and the one guest rebuild (the two together are 15-04a here); 15-06 is the row table and sweep (15-04b); 15-07 is prose identity, links and closeout (15-05 here).

Step-zero paths present now: `guest/`, `consumer-*.json`, `*-controls.json`, `*-positive.json` in `build-phase9|10|14`; `build-phase9/package-controls.json`, `consumers/`, `toolchain-attestation.json`; `build-phase14/controls/`, `qualification.json`, `native/runs/`, `native/latest.json`; `build-p14*/evidence/`. Consumer records hold absolute paths: commit digests only.

Throughput: `DB_MAX_BUDGET UINT32_C(1000000)` [VERIFIED: include/dreamblast/dreamblast.h:29] caps one call, so loop; add the tool as a CMake target beside the benchmark, not as a CTest. Core line count: `wc -l src/*.c src/*.h include/dreamblast/*.h` (1,317 today; warn above 1,567; stop above 2,517). Rebuild commands (15-04a): `python3 -I tools/compiled_guest.py build`; `python3 -I tools/interactive_guest.py build`; `python3 -I tools/paced_guest.py build`.

**Sweep.** Compare the 15-03 Core (has the header) with the final Core: one program compiled against each source set, setting private fields (no `db_load` per case), digesting registers, device fields and windows around seeds, with periodic full-memory digests. Keep it in the phase directory, not `tests/`.

## Validation Architecture

CTest over C programs and standard-library Python; configured by `CMakeLists.txt` and the two `tests/required-*.json` files.

| Run | Command |
|-----|---------|
| Quick | `cmake --build build-p15-portable && ctest --test-dir build-p15-portable -R '^(vector_contract\|evidence_contract\|measurement_contract)$' --output-on-failure` |
| Full Release | `DREAMBLAST_BUILD_DIR=build-p15 sh scripts/check.sh` |
| Full sanitizer (after, never alongside) | `DREAMBLAST_BUILD_DIR=build-p15-san sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON` |
| Portable | `DREAMBLAST_BUILD_DIR=build-p15-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` |

v0.4 records show 25.6 s (Release) and 36.1 s (sanitizer) per full check.

| Req | Observable signal | Command | Negative control | Must exist first |
|-----|-------------------|---------|------------------|------------------|
| JUDGE-01 | Every file verified, PASS counts | `sh scripts/check-vectors.sh` | Missing, altered, truncated file; empty corpus directory gives `missing_corpus`, non-zero | Manifest checked against combined digest |
| JUDGE-02 | Per-file admitted plus excluded equals total, equals ledger; coverage clean | `ctest --test-dir build-p15 -R '^(vector_contract\|integer_vectors)$'` | Count drift, unused rule, unknown rule, bad sum, decoded word with no pattern, half-decoded pattern | Predicates and citations committed before first run |
| JUDGE-03 | Both full checks pass; sweep diff empty; 35 `MUTANT` lines and first-failure lines equal; guest counts equal; `git diff --exit-code <phase base> -- include/` | Full commands; sweep | Sweep must report differences against a one-row mutant; one-byte edit per `src/` file changes identity; helper list differs from CMake list | Saved mutant lines and guest counts; pre-split Core commit |
| JUDGE-04 | Three distinct reasons | `vector_contract`; `integer_vectors` on an in-memory admitted record | Wrong register, missing access, extra access; access reason wins over register reason | Synthetic project-authored records |
| QUAL-07 | `check.json` `controls.ledger_sha256` equals last pin | Portable check | Deleted entry and changed byte refused with pin reason; wiring control | Pin entry 1 before any ledger edit |
| QUAL-10 | `git grep -nE 'segaretro\|manuals\.plus' -- . ':!.planning'` empty; no `mamedev/mame/blob/master` in `README.md`, `docs/` | grep; `interactive_provenance` | Provenance suite fails on edited manifest until the digest is deliberately updated | Audit record listing 9 URLs and disposition |
| QUAL-11 | Prose and `.DS_Store` edits keep evidence current | `measurement_contract` | Source, tests, tools, CMake and fixture edits each stale; injected identifier refused at each acceptance path | Shared public-text helper |

**Sampling:** quick or portable per task commit; both full checks serially at the end of 15-02, 15-04a, 15-04b and the phase.
**Wave 0 gaps:** `tools/vectors.py`, `scripts/check-vectors.sh`, `tests/vector_judge.c`, `tests/test_vectors.py`, manifest and ledger JSON, `tools/throughput.c` and runner, pin helper, sweep program. No framework install.

## Security Domain (ASVS level 1)

| Category | Applies | Control |
|----------|---------|---------|
| V5 input validation | Yes | Manifest names matched against a strict pattern (no separators); fixed size 394,000, read cap 394,001; C reader checks every size before indexing, run under sanitizers |
| V6 cryptography | Integrity only | `hashlib.sha256`; hash before atomic rename and again before judging |
| Files and network | Yes | Pinned-commit HTTPS, timeouts, no archive extraction, no symlink follow, never execute downloaded code |

V2 to V4 do not apply. Threats: altered or oversized download (tampering, DoS: pin, cap, atomic rename); path traversal from a name (name pattern, fixed directory); vector values or personal paths in committed logs (disclosure: values off by default, public scan, digests only).

## Environment Availability

| Dependency | Available | Note |
|------------|-----------|------|
| python3 / CMake / Apple clang | 3.15.2 / 4.4.3 / 21.0.0 | Meet minimums |
| Retained `sh-elf` toolchain | Directory present | Not executed here; host library drift unknown. Run `python3 -I tools/compiled_guest.py admit` in 15-01 after step zero; no fallback (stop and report) |
| Network to the pinned corpus | Not probed | Needed once for fetch; upstream deletion leaves only the local copy |
| Disk | 131 GiB free | Sufficient |

## Assumptions Log

| # | Claim | Risk if wrong |
|---|-------|---------------|
| A1 | The 8 excluded files are the FPUL/FPSCR `LDS`/`STS` encodings, identifiable from names | Wrong manifest set |
| A2 | Corpus registers are random bits, so odd targets occur (upstream marks this inferred) | Pitfall 2 may count zero |
| A3 | Cross-unit calls measurably slow the interpreter without `static inline` | Unneeded header code |

## Open Questions (RESOLVED)

Each answer fixes how execution handles the question. The corpus behaviour in questions
1 and 2 has not been observed.

1. **SSR reserved bits** - unknown until a file runs.
   RESOLVED by a rule committed in advance in the seam plan (15-02 Task 2): the `LDC Rm,SSR` file is one of the first three judged; if it disagrees, read the SH-4 software manual operation for `LDC Rm,SSR`, stop and report for an owner decision. No Core edit and no exclusion rule written from a Core result.
2. **Odd targets, odd initial PC** - whether any admitted input has one is unknown.
   RESOLVED by census-derived rules (15-02 Task 1): predicate matches are counted from inputs before the first Core run; an `unaligned-fetch` rule, with its manual citation, is kept only if its count is non-zero, and is dropped otherwise.
3. **Format constants** - whether the reader may commit magic and size values.
   RESOLVED (15-02 Task 1): they are committed as reader constants, as format metadata and not vector values, after being confirmed on the fetched files.

## Sources
- HIGH: repository files cited above, read this session. No build, test, guest or native tool was run; evidence directories were only read.
- MEDIUM: pinned corpus [README](https://github.com/SingleStepTests/sh4/blob/48975cb1a9569abb5a0cba587013ea54edf79100/README.md) and `transcode_json.py` (layout; summarized fetch); `.planning/research/V05-PHASE15.md`, `NEXT5-DIFFERENTIAL-CPU.md`.

**Valid until:** the first Core or tool edit (line numbers); re-confirm layout when files are fetched.
