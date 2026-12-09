# Phase 19: Float State and Tracer - Research

**Researched:** 2026-12-05
**Domain:** Codebase integration of single-precision SH-4 FPU state, a fetch-only vector lane extension and one compiled float guest, in a C17 emulator Core.
**Confidence:** HIGH for repo integration points (files read this session); MEDIUM for line estimates; LOW where marked [UNK].

Tags: [OBS] read or measured in the repo this session (path:line given); [INF] inference from observations; [UNK] needs the census, a trial or an owner answer. Upstream semantics, verification and delivery research is not repeated; see `.planning/research/V06-*.md`. No network was used, no source edited, no toolchain bootstrap run. One 1-second `sh-elf-gcc -S` probe was run on a scratchpad file to see emitted opcodes.

<user_constraints>
## User Constraints (from 19-CONTEXT.md)

### Locked Decisions
- Own C17 binary32 code in a new private unit `src/db_fpu.c`: pure functions on `uint32_t`, rounding mode passed in, no globals, no host float, host fma, host isnan or host rounding mode, no SoftFloat. Float state (`fr[32]`, `fpscr`, `fpul`) lives in the private machine; the SH-4 wrapper (DN, NaN, PR/SZ/FR, stop-on-unsupported) is in `db_cpu.c`. Fallback: TinyEMU SoftFP (MIT) copy only if the tracer overruns one executor or the Core bound, and only after the owner's license decision; otherwise stop and report. About 40 new decode rows must keep the decode table under the 255 one-byte index limit.
- API revision stays 6. No FPSCR/FR snapshot fields, no new stop value, no header change. Guests report through RAM; private tests read float state through the private includes. A public header change, host float mode or copied library means stop and report.
- Reset FPSCR is H'00040001 (round toward zero, DN=1); write mask H'003FFFFF. The profile does not pre-seed FPSCR. An FPSCR write (LDS, LDS.L) that would select PR=1, SZ=PR=1, RM=2 or 3, DN=0 or any enable bit ends as DB_STOP_UNSUPPORTED_OPCODE with the machine unchanged. FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS and every PR=1 form also stop. Reachable state: PR=0, DN=1, Enable=0, RM in {0,1}. Cause and flag bits written by LDS are kept; arithmetic does not set cause/flag; a test pins the stale-bit pattern.
- Evidence order (hard gate, before any Core edit): Python exact-rational binary32 model first (RZ and RN, DN=1 flush, SH-4 NaN encoding) and self-test; corpus census; hashes of the 41 single-precision and 8 FPUL/FPSCR transfer files (hash-only manifest); pre-written exclusion-ledger predictions; pinned existing mutant lines; float probe opcode list. Then one float state change and one arithmetic form through the vector lane before breadth. Expected values are written before the code; the guest expectation comes from the independent Python model, never from the Core.
- Vector lane: extend the existing fetch-only lane; every float file hash-checked; missing, altered or truncated fails; no downloaded data committed; forms this phase adds are compared with admitted vectors in the change that adds them; NaN and FD=1 results excluded, not rewritten; results are agreement with an emulator-generated subset, never hardware accuracy. TestFloat/SoftFloat/QEMU fetch deferred to Phase 20.
- Compiled float guest: original C, scene profile (pixels), pinned GCC with `-m4-single-only`, `-fno-math-errno`, `-ffreestanding`, no libgcc, pinned `-ffp-contract`. Results written to RAM at a documented address and read with `db_read_memory`; guest sets round mode explicitly or the model computes under round toward zero. Only add, subtract, multiply, moves and what the tracer needs; if the compiler emits other float forms, reshape the tracer. Install and relocated consumers follow the v0.2/v0.3 compiled-guest pattern. Toolchain flag change uses a separate float guest block or per-guest override; a trial must show attestation treats it correctly. Do not run the toolchain bootstrap.
- Core size: stop rule 3,150 total lines in `src/` and `include/` (total, not inserted); warn at 90% (2,835). If Phase 19 exceeds one executor, ship moves, FD and add/sub/mul only and rescope.
- Decided autonomously: tracer hosted in the scene profile with results in RAM; the 16-finding review debt is triaged in Phase 21 (Phase 19 fixes only items in files it already changes); cheap source/hash/census checks before the vector lane, guest and native runs; native checks background only.

### Claude's Discretion
Plan slicing, local names, test file layout and helper organization may follow existing patterns. Prefer small attributed code over a dependency. Keep trees flat.

### Deferred Ideas (OUT OF SCOPE)
TestFloat/SoftFloat/QEMU reference fetch (Phase 20); remaining forms and FD exception (Phase 20: FDIV, FSQRT, FMAC, FLOAT, FTRC, FCMP, FABS, FNEG, FLDI, FLDS/FSTS); public-domain float program hunt, debt triage and closeout (Phase 21); double precision, FIPR/FTRV/FSCA/FSRRA execution, public API changes.
</user_constraints>

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|------------------|
| FPU-02 | FMOV.S forms, FPUL, LDS/STS(.L) FPSCR/FPUL, FRCHG, FSCHG, SZ=1 pairs | Row layout, `execute_fpu` pattern after `execute_system`, bank layout (Architecture) |
| FPU-04 | Refusals end as unsupported stop, machine unchanged | `row_index == 0` stop and `execute_system` return-0 pattern; whole-struct memcmp probe already exists |
| FVEC-01 | Fetch-only lane over 41+8 files, hash-checked | Vector Lane section: separate float manifest, ledger, harness mode |
| GUEST-01 | Original compiled float guest through installed and relocated consumers | Guest section: sibling of `paced_guest.py`, lock file must NOT be edited |
</phase_requirements>

## Summary

The Core is small and regular: one `db_rows[]` table (154 rows) feeding a per-instance 64K `decode[]` byte index, one `switch (row->op)` loop in `db_run`, and a `execute_system` helper that already shows the "validate, access, then commit, return 0 to refuse" pattern. Float fits as one new op (`DB_OP_FPU`) with a sub-dispatcher, rows tagged `DB_ROW_SCENE | DB_ROW_PROGRAM`, and a private `src/db_fpu.c` for binary32 math. Most risk is not in the Core but in the pins around it: three decode-count pins, four exact-once mutation anchors, a lock-file hash bound to the toolchain attestation, an integer-only vector lane (`INTEGER_FILES=167`, `ENTRIES_SHA256`, `check_coverage`), and a stale `CORE_LIMIT = 2517` in `tools/linux_portable.py`.

**Primary recommendation:** Run Slice 0 (model, census, hashes, ledger predictions, anchor pins) with zero Core edits; do not edit `tools/sh4-toolchain.json` (it invalidates the retained GCC attestation); build the float vector lane as a second manifest/ledger/rule-table beside the frozen integer one; write the float guest tool as a sibling of `tools/paced_guest.py` with its own `FLAGS`.

## Architectural Responsibility Map

| Capability | Primary | Secondary | Rationale |
|------------|---------|-----------|-----------|
| binary32 add/sub/mul, RZ/RN, DN flush, NaN encoding | `src/db_fpu.c` pure functions | — | Locked: no globals, rounding mode passed in |
| FPSCR validation, bank select (FR), SZ pairs, stop policy, bus access | `src/db_cpu.c` | `db_internal.h` fields | Wrapper owns profile gating and atomicity |
| Reset of float state | `src/dreamblast.c` `initialize()` | — | `db_load`/`db_reset` both call it [OBS] |
| Profile gating | decode table `profiles` mask | `db_decode_init` | Diagnostic gets no row, so unsupported |
| Judge of vectors | `tests/vector_judge.c` + `tools/vectors.py` | float manifest/ledger | Fetch-only, hash-pinned |
| Pixel and float bit patterns | guest in scene RAM/VRAM | consumer C program via public API | Public API unchanged |

## Standard Stack

No new runtime packages. Core: C17, own `db_fpu.c`. Tooling: Python stdlib only (`python3 -I`), existing CMake/CTest, pinned `sh-elf-gcc` 16.2.0 [OBS tools/sh4-toolchain.json]. Package Legitimacy Audit: no external packages installed by this phase; none to audit.

## Integration Points (observed)

### Decode table, headroom, profile gating
- [OBS] `db_rows[]` has 154 rows (`grep -c` on `^    {UINT16_C` = 154, db_cpu.c:241-394). `_Static_assert(sizeof(db_rows)/sizeof(db_rows[0]) <= 255U, ...)` at db_cpu.c:395. Headroom is 101 rows. Phase 19 needs about 20 rows; Phase 20 about 13 more; both fit.
- [OBS] Row shape: `{mask, match, profiles, slot_illegal, op}`. Profile bits: `DB_ROW_DIAGNOSTIC 1`, `DB_ROW_SCENE 2`, `DB_ROW_PROGRAM 4` (db_cpu.c:212-214).
- [OBS] `db_decode_init` (db_cpu.c:~399-415): a row is admitted in the program profile if it lists `DB_ROW_PROGRAM`, or lists `DB_ROW_SCENE` with `op != DB_OP_SYSTEM` (the `scene_integer` rule). The diagnostic profile gets only rows listing `DB_ROW_DIAGNOSTIC`. A word with no row is `DB_STOP_UNSUPPORTED_OPCODE`, never slot-illegal (db_cpu.c:456-460).
- [INF] Float rows: tag `DB_ROW_SCENE | DB_ROW_PROGRAM`, new op `DB_OP_FPU` (not `DB_OP_SYSTEM`, or the scene-only carve-out in `tools/vectors.py:scene_program_refusals` would misclassify them). Diagnostic needs no change: no row means refused; existing `tests/test_cpu.c:124` (`case_fpu = {0xF000}`) and `tests/test_harness.py:25` (`real-FPU-fault`, word 0xF000) keep passing.
- [INF] Row list for Phase 19 (about 20): FMOV FRm,FRn (F00C); FMOV.S @Rm,FRn (F008); @Rm+ (F009); FRm,@Rn (F00A); FRm,@-Rn (F00B); @(R0,Rm),FRn (F006); FRm,@(R0,Rn) (F007); FADD F000; FSUB F001; FMUL F002; FRCHG FBFD; FSCHG F3FD; LDS Rm,FPUL (405A); LDS.L @Rm+,FPUL (4056); STS FPUL,Rn (005A); STS.L FPUL,@-Rn (4052); same four for FPSCR (406A, 4066, 006A, 4062). These eight transfer words match `FLOAT_TRANSFERS` in tools/vectors.py:303. No overlap with existing rows [INF from the row list; the existing disjointness probe will confirm]. FIPR/FTRV/FSCA/FSRRA/FCNVSD/FCNVDS need no rows: unlisted means unsupported.
- [OBS] `slot_illegal` is per row; float forms are not branches, so use `0U`.

### Machine state and reset
- [OBS] `struct db_machine` in `src/db_internal.h:38-83` holds `state` (the public `db_snapshot`), `sr, ssr, spc, sgr, vbr, gbr, mach, macl`, `bank[8]`, `pr` and `decode[65536]`. Add `uint32_t fr[32]` (physical bank 0 then bank 1), `fpscr`, `fpul`. Public `db_snapshot` stays untouched (revision 6, include/dreamblast/dreamblast.h:36).
- [OBS] `initialize()` (src/dreamblast.c:178-230) zeroes `state`, `bank`, sets `sr`, `pr`; `db_reset` and `db_load` reach it (dreamblast.c:322-350). Add `memset(fr)`, `fpscr = UINT32_C(0x00040001)`, `fpul = 0` there. [UNK] whether `memset` of `fr` needs a profile gate: diagnostic never touches it, harmless.
- [OBS] The vector judge `load_state` (tests/vector_judge.c:563-582) writes private fields directly and does not set float state; it compares registers in `check_registers` and requires fp0/fp1/fpscr/fpul unchanged in `check_unmodelled` (vector_judge.c:618-635). Both need float variants.

### Stop and refusal mechanism, atomicity
- [OBS] `db_run` fetches, looks up `decode[opcode]`, dispatches; an arm that sets `result.stop != DB_STOP_BUDGET` leaves the switch, the loop `break`s before `pc`, `retired` and `result.retired` advance (db_cpu.c:1120-1134). Refusal = `return 0` from the helper before any mutation, as in `execute_system` (db_cpu.c:138-205: validate MD, then access, then increment, then write).
- [OBS] The existing probe `test_whole_struct_atomicity` (tests/test_system_probe.c:70-99) `memcmp`s the whole `db_machine` plus scene RAM/VRAM/sound before and after a one-instruction refusal, twice. New float fields are therefore covered automatically; add float refusal rows to its `refusals[]` table (same file, line ~40-61).
- [INF] FPSCR write order: load (for LDS.L) with `load_access`, validate the value against the refusal predicate, then increment Rm, then write `fpscr` masked with 0x003FFFFF. STS.L: `store_access` first, decrement after (copy `STC.L` arm).
- [INF] Pair moves (SZ=1) are two 4-byte accesses or one 8-byte access. [UNK] which the corpus records; `valid_access_size` in vector_judge.c:476 accepts only 1, 2, 4 and `MAX_EFFECTIVE_ACCESSES` is 2. Census decides. Stores that fault on the second word must not leave the first committed: pre-resolve both addresses with `guest_resolve` before the first write.
- [INF] FD handling: SR.FD is already in `DB_SR_MASK` (0x700083f3 includes 0x8000) and can be set by LDC. Phase 20 owns the exception. For Phase 19 choose and test one behaviour: float form with SR.FD=1 stops unsupported with the machine unchanged. This matches "FD=1 vectors excluded, not rewritten" and is [UNK] against owner intent: see Open Question 1.

### Core line count, measured the project's way
- [OBS] The project's count is `tracked_core_lines()` in tools/linux_portable.py:209-224: `git ls-files src include`, newline count per file. Measured today by `git ls-files -z -- src include | xargs -0 cat | wc -l` = **2294** (files: include/dreamblast/dreamblast.h 172, src/db_cpu.c 1134, src/db_internal.h 160, src/dreamblast.c 828). `wc` on src alone is 2122.
- [OBS] A new `src/db_fpu.c` counts only once `git add`ed (tracked). `core_source_paths` in tools/verification.py:48-55 picks up every `src/*.c|.h` automatically, so identity/measure lists follow.
- [OBS] There is no 3,150 enforcement today. `CORE_LIMIT = 2517` (tools/linux_portable.py:35) hard-stops the Linux portable run at `lines > 2517` (line 314); Phase 19 will cross it. Raise it to 3150 in the slice that first crosses 2517 (check `tests/test_linux_portable.py` for a pin first) and add a small portable test or `tools/check.py` stage that reuses `tracked_core_lines()`, fails above 3150 and prints a warning above 2835.
- [INF] Budget: `db_fpu.c` 110-150 lines; `execute_fpu` and helpers in db_cpu.c 110-150; rows+enum 25; internal.h 10; dreamblast.c 4. Total +260 to +360, ending near 2,550-2,650. Phase 20 then has about 500 lines for 13 forms (FDIV/FSQRT/FMAC are the large ones). Take a measurement after Slice 1 and project; stop rule per CONTEXT.

### Pins that Core edits will move (update in the same change, expected values written first)
- [OBS] tests/test_system_probe.c:test_decode_table pins `TABLE_ROW_COUNT == 154U`, `count_decoded(DIAGNOSTIC) == 14865U`, `count_decoded(SCENE) == 30018U`. Scene count rises by the number of words the new rows cover; compute from the row list with a script before editing, not from the Core.
- [OBS] tests/serial_capture.c lists program-profile forms and decode sets (lines ~694-716, group_decode_sets 733-760, per-batch `decode` checks 1671-2092); it checks program-profile decode counts and that "new" forms do not leak into scene/diagnostic. Float rows are scene+program, so expected program counts move; a float group should be added rather than editing old groups.
- [OBS] tests/test_vectors.py:~766-775 asserts `harness_coverage(harness) == union of row_profile_coverage(current rows)`, so the judge and `decode_rows()` text parser must agree on the new rows: keep each row on one line in the existing `{UINT16_C(..), UINT16_C(..), PROFILES, 0U, DB_OP_X},` shape (CORE_ROW_PATTERN, tools/vectors.py:440).
- [OBS] Profile `unsupported` strings in src/dreamblast.c:247 (scene), :258 (program), :266 (diagnostic) contain the token "FPU". Diagnostic is pinned verbatim by tests/test_timer_state.c:3683; program is token-pinned by tests/serial_capture.c:223; tests/test_api.c:46 checks `strstr(p.unsupported, "FPU")`. [INF] Leave the "FPU" token (double, FIPR etc. are still unsupported) and state the single-precision subset in docs; changing it needs coordinated test edits. See Open Question 2.
- [OBS] Mutation lanes (tests/test_timer_metadata.py, test_paced_metadata.py, test_serial_metadata.py) are exact-once textual edits of every Core source (`--core ${_db_core_paths}` in CMakeLists.txt:165,184,186). Anchors seen: `REFUSAL_LINE` (timer, dreamblast.c), `AND_ARM`, `AND_ROW`, `SHLD_ROW`, `SHLD_LEFT`, `SHLD_RIGHT` (paced), `EXIT_TEST`, `CCR_RULE`, `GATE`, `FULL` (serial), `FLIP_ANCHOR`. Slice 0 should script the full anchor list (every `old` string in the three MUTATIONS tables) and assert each occurs exactly once in the new Core text; new code must not duplicate an anchor string (for example copy-pasted `machine->state.gpr[n] <<= amount;`). Run the three lanes after every Core change.
- [OBS] tests/test_throughput.py:53-55 and 131-165 pin the source list `["src/db_cpu.c","src/dreamblast.c"]`; tools/throughput.py:333 parses `add_library(dreamblast_core STATIC ...)` from CMakeLists. Adding `src/db_fpu.c` to `DREAMBLAST_CORE_SOURCES` (CMakeLists.txt:40) will likely break the throughput test fixtures. [UNK] extent; the throughput suite is one of the two "untested" suites in Phase 21 debt, so update the literal list and note it.

## Vector Lane

### How it works today [OBS]
- tools/vectors.py: pinned `REPOSITORY`, `COMMIT`, `COMBINED_SHA256`/`COMBINED_FILES = 233` for the whole listing, a committed manifest `tests/fixtures/sh4/vector_manifest.json` (167 integer entries `{name,size,sha256}`, sorted, size 394000) bound by `INTEGER_FILES = 167` and `ENTRIES_SHA256`, `https_get` with host allow-list, `install_verified`, `check_file` (distinguishes `missing_file`, `truncated_file`, `altered_file`), `action_fetch` (per-file fetch + verify), `bootstrap` (downloads all 233, verifies the combined digest, then selects `integer_file(name)`, i.e. not `1111...` and not one of the eight `FLOAT_TRANSFERS` patterns), and `action_judge` -> `judge_corpus` with `FORMS` (152 forms), the ledger `tests/fixtures/sh4/vector_ledger.json` (rules, per-file totals, `unjudged`) and `check_coverage`.
- [OBS] The corpus on disk (`build-vectors/sh4`) holds exactly the 167 integer files and no `1111*` file: float files have never been fetched here.
- [OBS] Harness `tests/vector_judge.c`: 500 records per file, rule enum `RULE_COUNT` with 8 names (line 55), `classify()` assigns exclusion rules, `judge_record()` runs 4 instructions and compares registers; RULE lines are matched in order against the ledger rule names (`check_result`, vectors.py:1940).

### What the float extension needs
1. [INF] Do not edit the integer manifest, `INTEGER_FILES`, `ENTRIES_SHA256` or `FORMS`; those pins protect the closed v0.5 evidence and the frozen breadth records (`validate_breadth_inventory`, B2-B9 prepared records). Add `tests/fixtures/sh4/vector_float_manifest.json` (49 entries: 41 single-precision plus 8 transfer files; same entry keys, own count constant and own entries digest) and `vector_float_ledger.json`. The names pass `SAFE_NAME` (`[01a-z]{16}_sz[01]_pr[01]`) [INF from the pattern; exact names UNK until listing].
2. [UNK] Hashes need the 233 files once. The existing `fetch --bootstrap` path downloads all of them (about 26 MB) and checks the combined digest, so a float-hash step can reuse it (add a `--float` selection or a `float_file(name)` predicate = complement of `integer_file`). This is the one network step of Slice 0 and must be executed by an executor with the owner's standing fetch authority; this research did not fetch.
3. [OBS->INF] `check_coverage` (vectors.py:1764) raises `unlisted_word` for any decoded word that matches no manifest or unjudged pattern, and `unjudged_mismatch` for an unjudged form that is not decoded. Once float rows exist, the integer lane's call (`harness_coverage` -> `check_coverage`) would fail on the new words. Pass a `decoded` set that excludes the float words to the integer call (the parameter exists: `judge_corpus(..., decoded=None)`), and give the float call its own `FLOAT_FORMS` and `decoded` set restricted to float words. A float file whose pattern is wholly refused (FIPR, FTRV, FSCA, FSRRA, and every Phase 20 form) passes `check_coverage` silently (found == 0) but then needs an explicit "refused by design" list in the float ledger so it is hash-checked but not judged and not counted as passed. Of the 41, those forms are likely among them [UNK]; the census names them.
4. [INF] Harness rule table is shared: adding float exclusion rules to `rule_names` appends RULE lines to every file, which breaks the integer ledger's rule-order match. Select the rule table with a flag (for example `--lane float`) and keep the default lane byte-identical. Float rules to pre-write: FD=1, reserved RM (2,3), PR=1 initial FPSCR, enable bits, DN=0, NaN patterns, unaligned. Predicted counts must exist before any Core edit; a changed count or unused rule fails.
5. [INF] Judge changes: `load_state` sets `fr` (fp0 = bank 0, fp1 = bank 1 [UNK mapping to FPSCR.FR; census-verify with an FRCHG vector]), `fpscr`, `fpul`; `check_registers` compares them; `check_unmodelled` must stop treating them as unmodelled for judged float forms but keep it for integer forms; `data_accesses` gets FMOV.S forms (sizes 4, and the pair size from the census). A vector whose recorded initial FPSCR is refused by policy is a profile refusal: classify it as an excluded rule, not a `core_stop` failure.
6. [INF] The reject controls (`--reject-controls`, CONTROL_FORM `mov-l-load-postinc`) should get a float twin: a float file with a wrong register, a missing and an extra access must be rejected.
7. [OBS] `scripts/check-vectors.sh` runs `fetch`, `verify`, `judge` (local-toolchain tier, test `integer_vectors` in CMakeLists.txt:233). Add a float sibling test (`float_vectors`) to `tests/required-suites.json` `required` and `local_toolchain`; the portable tier gets a float vector contract test (synthetic corpora only, like `vector_contract` -> tests/test_vectors.py).

## Compiled Float Guest

### Pattern to follow [OBS]
- Three sibling guests exist: compiled (tools/compiled_artifact.py), interactive (tools/interactive_guest.py), paced (tools/paced_guest.py). Each has a Python tool (`build`, `admit`, `verify-controls`), a fixture JSON with source hashes, a consumer C program under `tests/consumer/`, a metadata test, a scratch dir (`build-phase9`, `-phase10`, `build-phase14`) and CMake tests gated on a manifest path (CMakeLists.txt:76-78, 207-231). `tests/test_package.py` takes manifests by argv position (`len(sys.argv) in (7,9,11)`, test_package.py:23) and builds installed and relocated consumers; a fourth manifest needs that argv contract extended and `_db_consumer_manifests` (CMakeLists.txt:153) widened.
- The consumer for paced (`tests/consumer/paced.c`) holds hand-written literals and its own model; the pixel frame is compared pixel for pixel through `db_copy_framebuffer`. The float consumer follows this: expected float bits and tile colours are literals generated by the Python model, never read from guest or Core.

### Toolchain flags and attestation [OBS]
- `FLAGS` is a module constant in tools/compiled_artifact.py:27-29 containing `-m4-nofpu` and `-Os`; the guest tools call `common.FLAGS`. `tools/sh4-toolchain.json` also carries a `guest.cflags` copy (same flags) that `validate_lock` only shape-checks (compiled_guest.py:91).
- **The attestation and bootstrap record bind `sha256(tools/sh4-toolchain.json)`** (`lock_sha256` in compiled_artifact.py:194, 261, 271, 290, 316, 344; compiled_guest.py:452-456, 463). Any edit to that file, including adding a float block, invalidates `toolchain-attestation.json` (`identity_mismatch: attested bootstrap/source/configuration`) and the bootstrap record (`identity_mismatch: toolchain lock`), and the resume rule at compiled_guest.py:456 would re-run the multi-hour build. `RECIPES` in paced_guest.py:21 and interactive_guest.py include that file by hash too.
- [INF] Therefore: do not touch `tools/sh4-toolchain.json`. Put float flags in the new `tools/float_guest.py` as its own constant (`FLOAT_FLAGS = [... '-m4-single-only' ... '-fno-math-errno', '-ffp-contract=off' ...]`), call `common.checked([... *FLOAT_FLAGS ...])`, record `flags` in the float manifest, and have its admit step compare to `FLOAT_FLAGS`. The trial the CONTEXT asks for is then: `attest-tools`/`tool_id` still passes unchanged (read only, no bootstrap). Run that one cheap command in the first guest plan.
- [OBS] Trial run this session: `build-phase9/prefix/bin/sh-elf-gcc -std=c17 -m4-single-only -ml -ffreestanding -fno-builtin -fno-math-errno -ffp-contract=off -fno-pic -Os -S` on a three-line scratch function compiled, with this float opcode set: `fmov.s @r5,fr2`, `fmov fr2,fr3` (register move), `fadd`, `fsub`, `fmul`, `fmov.s fr,@r`, plus `mova`/`add #imm,r1` for addressing. A float to int cast emitted `fcmp/gt`, `fcmp/eq`, `ftrc`, `sts fpul,r1` (all Phase 20 forms): the tracer must not convert float to int in C. `x*y+x` with `-ffp-contract=off` stayed separate `fmul` and `fadd` (no `fmac`). Arguments arrive in fr4/fr5 under the single-only ABI.
- [OBS] `mova` is a `DB_ROW_PROGRAM`-only row (db_cpu.c:320) so it is not decodable in the scene profile; so are `or`, `jsr`, `shlr`, `cmp/*` and the memory forms with indexes. The CONTEXT-locked scene profile therefore forces a restricted integer subset (like tests/fixtures/sh4/compiled.c, 39 lines, which uses WORD() stores, MOV.W literal, TST, BT, BF/S). [INF] Float guest sketch within scene: constants as `const u32` words in the image read by `fmov.s @Rn,FRm` (no `FLOAT`, no `FLDI`); `fadd/fsub/fmul` between registers; `fmov.s FRm,@Rn` to a RAM result area (suggest 0x8C030000, same area as the other guests' mailbox [OBS compiled.json completion_address 2349006848 = 0x8C030000]); integer side picks the pixel colour by comparing the stored bit pattern against literal integers using only `tst`/`and`/`bt`/`bf`. If GCC emits a program-only form, the objdump check (the `FORBIDDEN` pattern in paced_guest.py:29 is the model) fails the build and the C is reshaped, per CONTEXT.
- [INF] A profile switch to program is a reversible fallback if scene is too narrow (CONTEXT says a variant can be added later); do not take it without noting that the scene/program separation then no longer proves scene-profile float.

## Recommended Plan Slicing (consistent with the hard gate)

| Slice | Content | Core edit | Est. Core lines | Gate to leave slice |
|-------|---------|-----------|-----------------|---------------------|
| S0 Evidence | `tools/float_model.py` (Fraction-based binary32, RZ/RN, DN flush, SH-4 NaN) + `tests/test_float_model.py` with hand-derived literals; float manifest (49 hashes via one bootstrap fetch); census (`--census`) of the 41+8 files; ledger-rule predictions with counts; anchor pin script for the three mutation lanes; opcode list of the float guest probe; `CORE_LIMIT` decision | none | 0 | Model self-test green; manifest verifies; predictions committed before S1 |
| S1 Riskiest slice | `fr/fpscr/fpul` fields, `initialize`, `db_fpu.c` with `fadd` only, `execute_fpu` for LDS Rm,FPSCR + FMOV.S @Rm,FRn + FMOV.S FRm,@Rn + FADD (one state change, one arith form, the load/store needed to observe it); judge float mode and `--lane float`; compare to admitted vectors for exactly those forms; private literal test written before code | yes | +120 to +170 | Vector lane agrees; measure lines; project S2 and Phase 20 against 3,150; if the projection busts, take the CONTEXT fallback |
| S2 Breadth (Phase 19 forms) | remaining 6 FMOV.S forms, FPUL/FPSCR LDS/STS/.L, FRCHG, FSCHG, SZ=1 pairs, FSUB, FMUL, refusal predicate and FD policy, atomicity rows in the system probe | yes | +120 to +180 | Each added form judged in the same change; float refusal rows green; the three mutation lanes and all decode pins updated and green |
| S3 Lane closure | all 41+8 files hash-checked in verify, ledger/refused list complete, `required-suites.json` + CMake entries, portable float vector contract test, Core-line guard, docs sentence | no | 0 | `tier_contract` green; cheap checks pass |
| S4 Guest | `tools/float_guest.py`, `tests/fixtures/sh4/compiled_float.{c,ld,json}`, `tests/consumer/float.c`, `test_package.py`/CMake manifest plumbing, negative controls (1-ulp-wrong expectation, FIPR guest = unsupported stop), Python model expectation generation | no | 0 | Installed and relocated consumers pass; background native lane not required |

Order inside S1 follows the Hard gate. If S1 alone exceeds roughly 200 lines, stop and report.

## Architecture Patterns

```
guest words/vector record
   |
   v
db_run: fetch -> decode[opcode] -- 0 --> DB_STOP_UNSUPPORTED_OPCODE (diag; Phase 20+ forms; FIPR...; PR=1)
   |                                      
   v row->op == DB_OP_FPU
execute_fpu(machine, opcode, &next_pc, &result)
   |-- FD=1 or invalid FPSCR write --> return 0 (machine untouched) --> unsupported stop
   |-- memory form: load_access/store_access (fault -> -1, nothing committed)
   |-- FADD/FSUB/FMUL: db_fpu_add/sub/mul(a, b, rm) -> bits (DN flush, NaN canon)
   v
commit regs, fpscr, fpul; db_run advances pc/retired
```

Float-in-db_cpu.c rules: FR effective index = `(n) ^ (fpscr & FR ? 16 : 0)` over `fr[32]`; pair moves index by the even register; apply the 0x003FFFFF mask on every FPSCR write; store nothing in `db_snapshot`.

### Anti-Patterns to Avoid
- Editing the toolchain lock for flags (re-attestation cascade).
- Setting a float field before validating the whole instruction (breaks the whole-struct memcmp probe).
- Making float rows `DB_OP_SYSTEM` (excluded from program by the `scene_integer` rule and treated as scene-only refusals by the vector tooling).
- Using a host `float`, `fmaf`, `isnan`, `fesetround` or `<math.h>` in Core files; add a portable grep control for them.

## Don't Hand-Roll

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| Corpus fetch/hash/verify | new downloader | `tools/vectors.py` `https_get`, `install_verified`, `check_file`, `combined_digest` | Host allow-list, size caps, no-follow reads already tested |
| Guest build/admit/relocate | new build script from scratch | clone `tools/paced_guest.py` and `tests/consumer/paced.c` | Existing admission, control and package plumbing |
| Core line count | ad hoc `wc` | `tracked_core_lines()` | The project's definition (git-tracked, newline count) |
| Mutation harness | new lane | `tests/test_paced_metadata.py` pattern (exact-once edit of copies) | Phase 20 reuses it |
| Exact-rational reference | hand tables | Python `fractions.Fraction` + integer bit packing | Independent of the Core and exact |

## Common Pitfalls

1. **Lock-file hash cascade.** Editing `tools/sh4-toolchain.json` invalidates attestation and would trigger a rebuild. Avoid; see Compiled Float Guest.
2. **`check_coverage` rejects float words in the integer lane.** Pass restricted `decoded` sets or the integer test (`integer_vectors`, `vector_contract`) fails the moment the first row lands.
3. **Shared harness rule table.** Appending float rules changes every integer file's RULE output and the integer ledger's order check.
4. **Untracked `db_fpu.c` is invisible to the line count and to `git ls-files`-based identity.** `git add` before measuring.
5. **Mutation anchors duplicated or moved.** Exact-once edits fail on duplicates (`not present exactly once`); run the three lanes after each Core change.
6. **Scene profile lacks `mova`, `or`, `jsr`, `shlr`, indexed forms.** GCC `-Os` may emit them for anything beyond straight-line code; keep the guest straight-line and check the disassembly.
7. **Constant folding and contraction.** `-ffp-contract=off` pinned; avoid compile-time constant operands so the guest actually executes the forms; read inputs from `volatile` memory or image data.
8. **Initial vector FPSCR.** Vectors may set PR=1, enable bits or DN=0 in their initial state; the Core refuses writes through `LDS`, but `load_state` writes private fields directly. The Core's execute path must still refuse float forms when the already-loaded state is invalid, or the judge must classify those as an exclusion rule: [UNK] until the census shows initial FPSCR values.
9. **Pair-move atomicity.** Do not commit the first of two stores before the second is resolved.
10. **Linux portable limit.** `CORE_LIMIT = 2517` will refuse Phase 19's end state.
11. **Profile `unsupported` text and README.** Still says FPU unsupported; leave the token but add an honest subset statement in docs when the guest lands.

## Code Examples

Row shape to copy (existing, db_cpu.c:241): `{UINT16_C(0xf00f), UINT16_C(0x6003), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_MOV_REG},`. A float row therefore reads `{UINT16_C(0xf00f), UINT16_C(0xf000), DB_ROW_SCENE | DB_ROW_PROGRAM, 0U, DB_OP_FPU},` [INF].

Refusal-before-mutation shape to copy (execute_system, db_cpu.c:151-153, LDC to SR): `if ((machine->state.gpr[n] & DB_SR_MD) == 0U) return 0; set_sr(...)`. The FPSCR analogue validates `value` against the predicate (PR, SZ&PR, RM>=2, DN==0, enable bits) and returns 0 before writing.

## State of the Art
Not applicable beyond upstream reports. Note GCC 16.2.0 accepts `-m4-single-only` under `--disable-multilib` for compile-only use [OBS trial]; linking against libgcc is neither needed nor available (`gcc_build_targets` are `all-gcc`, `install-gcc` only [OBS sh4-toolchain.json]).

## Assumptions Log

| # | Claim | Section | Risk if Wrong |
|---|-------|---------|---------------|
| A1 | fp0/fp1 in the vector record map to physical FR bank 0/1 independent of FPSCR.FR | Vector Lane 5 | Judge compare off by bank swap; census with an FRCHG vector resolves it |
| A2 | Pair-move vectors record 4+4 accesses (not one 8-byte access) | Integration Points | Judge `valid_access_size` needs size 8 handling |
| A3 | SR.FD=1 on a float form should stop unsupported in Phase 19 | Stop/refusal | Owner might prefer silent execution; changes expected counts |
| A4 | 41 files include forms Phase 19 refuses (FIPR, FTRV, FSCA, FSRRA...) | Vector Lane 3 | If not, ledger "refused" list is empty and simpler |
| A5 | Row count ~20 for Phase 19, 13 for Phase 20 | Decode table | Still under 255 either way (101 headroom) |
| A6 | Throughput test breaks on adding a source file | Pins | May need no change |
| A7 | Line estimates (+260 to +360) | Core line count | Bound projection; re-measure after S1 |

## Open Questions (RESOLVED)

1. **SR.FD=1 in Phase 19.** (RESOLVED) What we know: FD exception is Phase 20; vectors with FD=1 are excluded. Decision: stop unsupported with the machine unchanged, tested, replaced in Phase 20, recorded as a phase policy decision (reversible, assumption A3, no owner prompt needed). Adopted by plan 19-12 (FD guard, sweep, and the `POLICY RECORDED: FD1-REFUSAL` line in 19-LANE-RESULT.md).
2. **Profile `unsupported` string and docs.** (RESOLVED) Decision: keep the "FPU" token in the scene profile's unsupported description, document the supported subset in docs, and defer revising the string to Phase 21. Adopted by plan 19-16 (docs and README, which state the deferral).
3. **Float manifest hashes need the 233-file download.** (RESOLVED) Decision: one authorized fetch in S0 using the existing bootstrap path; commit hashes only. Adopted by plan 19-02 Task 1.
4. **Whether `float_vectors` joins `required` + `local_toolchain` or `portable`.** (RESOLVED) Decision: corpus-dependent judge in `local_toolchain` (and `required`), synthetic contract test in `portable`, matching the integer split. Adopted by plan 19-13 Task 2 (float_vectors in required and local_toolchain, float_vector_contract in required and portable).

## Environment Availability

| Dependency | Required By | Available | Version | Fallback |
|------------|------------|-----------|---------|----------|
| python3 | tooling, model | yes | [UNK] not queried; `python3 -I` used throughout this session | none |
| sh-elf-gcc | float guest | yes | 16.2.0 at build-phase9/prefix/bin [OBS] | none; not rebuilt |
| Retained toolchain attestation | guest build | [UNK] not run (read only) | — | `compiled_artifact.py attest-tools` is the cheap check |
| Network to raw.githubusercontent.com | S0 float hashes | not used here | — | none; executor step |
| Float corpus files | S0/S3 judge | no (build-vectors/sh4 has 167 integer files only) | — | fetch in S0 |

## Validation Architecture

### Test Framework
| Property | Value |
|----------|-------|
| Framework | CTest over C probes and `python3 -I` tests; no third-party test framework |
| Config file | CMakeLists.txt; `tests/required-suites.json` (schema 2: `required`, `portable`, `local_toolchain`) |
| Quick run command | `ctest --test-dir build -R 'float_|system_state_probe|vector_contract|tier_contract'` plus `python3 -I tests/test_float_model.py` |
| Full suite command | `scripts/check.sh` (Release, full tier), then the sanitizer build serially; native lanes background only |

### Phase Requirements to Test Map
| Req ID | Behavior | Test Type | Automated Command | File Exists? |
|--------|----------|-----------|-------------------|-------------|
| FPU-02 | FMOV.S forms, FPUL/FPSCR transfers, FRCHG/FSCHG, SZ=1 pairs vs literals | private C unit (`tests/test_fpu_state.c`, links Core, includes `db_internal.h`) | `ctest -R fpu_state` | no, Wave 0 |
| FPU-02 | decode counts and row disjointness | system probe edit | `ctest -R system_state_probe` | yes, edit |
| FPU-04 | each refused FPSCR write and refused form: unsupported stop, `memcmp` of whole machine | system probe `refusals[]` rows + `test_fpu_state.c` | `ctest -R 'system_state_probe|fpu_state'` | partial |
| FVEC-01 | 41+8 hash-checked; missing/altered/truncated fail; no data committed | `python3 -I tests/test_float_vectors.py --harness build/db-vector-judge` (synthetic) + `tools/vectors.py judge --lane float` (corpus) | `ctest -R 'float_vector_contract|float_vectors'` | no, Wave 0 |
| GUEST-01 | build with pinned tools, installed and relocated consumers, pixel tile and bit patterns equal model | `tools/float_guest.py verify-controls`, `tests/test_package.py` (4th manifest), `tests/consumer/float.c` | `ctest -R 'float_guest|installed_consumer'` | no, Wave 0 |

### Negative controls (each must fail by named reason)
- Model self-test: a 1-ulp-perturbed literal and a round-to-nearest result under RZ; FADD(x, -x) sign-of-zero case under RN vs RZ.
- Vector lane: delete a float file (`missing_file`), flip a byte (`altered_file`), truncate (`truncated_file`); manifest with 48 or 50 entries; ledger count off by one; unused rule; float word decoded but absent from the float manifest (`unlisted_word`).
- Core: FPSCR write each of PR=1, SZ=PR=1, RM=2, RM=3, DN=0, one enable bit via LDS and LDS.L: unsupported, `memcmp` unchanged, `retired` unchanged; FIPR/FTRV/FSCA/FSRRA/FCNVSD/FCNVDS words; diagnostic profile refuses a sample of every float row; stale cause/flag bits written by LDS are read back by STS.
- Guest: guest containing FIPR (unsupported stop, exit 75 style as in paced consumer); consumer with a 1-ulp-wrong expected float bit pattern; consumer comparing under RN when the guest ran under RZ.
- Source control: grep of Core files for `<math.h>`, `float`, `double`, `fmaf`, `isnan`, `fesetround`.
- Mutants (optional in 19, required in 20): round-to-nearest for RZ, ignored DN; each must be killed by the named group (full lane in Phase 20).

### Sampling Rate
- Per task commit: cheap source/hash/census and model tests, then `ctest -R` quick set.
- Per slice merge: `ctest` portable tier, the three mutation lanes, float vector judge.
- Phase gate: `scripts/check.sh` Release then sanitizer, serial; installed and relocated consumers; Core line measure against 3,150.

### Wave 0 Gaps
- [ ] `tools/float_model.py`, `tests/test_float_model.py`
- [ ] `tests/fixtures/sh4/vector_float_manifest.json`, `vector_float_ledger.json`, `--lane float` in judge and tools
- [ ] `tests/test_fpu_state.c` (literals written first), CMake entry, `required-suites.json` names
- [ ] anchor pin script for the three mutation lanes
- [ ] `tools/float_guest.py`, fixtures, `tests/consumer/float.c`, package argv extension
- [ ] Core line guard (portable test) and `CORE_LIMIT` update

## Security Domain

### Applicable ASVS Categories
| ASVS Category | Applies | Standard Control |
|---------------|---------|-----------------|
| V5 Input validation | yes | Corpus files: size cap, SHA-256 per file, HTTPS host allow-list, no-follow reads (existing `https_get`, `check_file`); guest images: bounded `db_load` |
| V6 Cryptography | no | SHA-256 only via Python `hashlib`; no custom crypto |
| V2/V3/V4 | no | not applicable (library, no sessions) |

### Known Threat Patterns
| Pattern | STRIDE | Standard Mitigation |
|---------|--------|---------------------|
| Altered or truncated corpus file | Tampering | per-file hash, size check, lane fails |
| Corpus-defined state reaching refused FPSCR combos | Tampering | refusal predicate and exclusion rule, never "fix" the Core to the corpus |
| Malformed guest memory forms (unaligned, device) | Tampering | reuse `load_access`/`store_access` checks and fault stops |
| Redistributing downloaded vectors | Info disclosure / rights | manifest holds only names, sizes, hashes (existing `RIGHTS_BASIS`) |

## Sources

### Primary (HIGH confidence, [OBS], read this session)
- src/db_cpu.c (rows 240-395, `db_decode_init`, `db_run`, `execute_system`), src/db_internal.h, src/dreamblast.c (initialize, reset, profiles), include/dreamblast/dreamblast.h:36,56-59
- CMakeLists.txt (sources, test registration, mutation lanes), tests/required-suites.json
- tests/test_system_probe.c, tests/test_cpu.c, tests/vector_judge.c, tests/test_vectors.py, tests/test_package.py, tests/consumer/paced.c, tests/fixtures/sh4/{compiled.c,compiled.json,vector_manifest.json,vector_ledger.json}
- tools/vectors.py, tools/compiled_artifact.py, tools/compiled_guest.py, tools/paced_guest.py, tools/linux_portable.py, tools/verification.py, tools/sh4-toolchain.json, scripts/check-vectors.sh
- `git ls-files`-based line measure (2294) and a scratch `sh-elf-gcc -S` probe

### Secondary / Tertiary
- Upstream `.planning/research/V06-*.md` (not re-read in depth here; semantics, FPSCR bit layout and manual citations are taken from them by the planner, not restated).

## Metadata
**Confidence breakdown:** repo integration points HIGH (read directly); vector census details LOW until the S0 fetch; line estimates MEDIUM; guest codegen MEDIUM (one trial, not the real source).
**Research date:** 2026-12-05
**Valid until:** until db_cpu.c, vectors.py or the toolchain lock changes (about 30 days; sooner if Phase 19 lands code)
