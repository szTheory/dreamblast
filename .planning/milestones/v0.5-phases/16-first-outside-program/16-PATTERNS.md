# Phase 16: First Outside Program - Pattern Map

**Mapped:** 2026-12-01
**Files analyzed:** 40 (13 new, 27 modified; the revision-6 pin files count as one row)
**Analogs found:** new 12 of 13 (one partial); every analog path below is git-tracked (`git ls-files` checked)
Line numbers are the current tree and hold until the first Core or tool edit. Nothing was built, run or fetched.

## Read First: traps found while mapping (not in CONTEXT or RESEARCH)

1. `tools/compiled_artifact.py`, `compiled_guest.py`, `interactive_guest.py`, `paced_guest.py` and `sh4-toolchain.json` are guest recipe files. Import their helpers (`common.bounded/sha/strict/write/execute/checked/Refusal`, as `tools/vectors.py:19-22` does); never edit them. `tools/interactive_guest.py` verify (117-143) is an analog to copy from, not to extend.
2. The decode-row text of `AND_ROW` and `SHLD_ROW` and the arm text `AND_ARM` (`tests/test_paced_metadata.py:40-42`) must each stay unique; `tmu_refresh(machine);` must still occur exactly twice (`src/dreamblast.c:629,664`, the lane's two-matches control). New code must not repeat any of that text.
3. `src/db_internal.h:81-88` aliases every cross-unit function with a `db_` link name. A new helper shared by `src/dreamblast.c` and `src/db_cpu.c` needs a `#define name db_name` line there or it collides.
4. The newest `LEDGER_PINS` lines share one source line (`tools/verification.py:395`: two tuples). Append the new element on its own line; never reflow earlier elements.
5. `tests/vector_judge.c:420-423` lists `pr` as an unmodelled register that must not change, and `load_state` (366-381) never sets it. LDS Rm,PR and BSR fail `unmodelled_register_changed` until `pr` is modelled (research section 3).
6. First-failure lines carry `__FILE__` (see `tests/test_paced_state.c:33`); the lane strips the scratch prefix (`test_paced_metadata.py:503`). Keep that when copying the lane.
7. `tests/consumer/*.c` are copied wholesale by `tests/test_package.py:69` and built by `tests/consumer/CMakeLists.txt` for every consumer run; a new consumer there is built on each `installed_consumer` run, so it must compile under `-Wall -Wextra -Wpedantic -Werror`.
8. `.gitignore:1` is `/build*/`; `git check-ignore -v build-outside-program/x` confirms the fetch directory is ignored. Hash-pinned fetch output must stay there.

## File Classification

| New or modified file | Role | Data flow | Closest analog | Match |
|---|---|---|---|---|
| `tools/outside_program.py` (fetch, build, admit; name is planner's choice) | utility | file-I/O, batch | `tools/vectors.py` (fetch, verify) + `tools/compiled_artifact.py` (`build_stage`) | role-match |
| `tests/fixtures/sh4/outside_program.json` (url, sizes, hashes, rights quote, tool versions, recipe) | config | file-I/O | `tests/fixtures/sh4/vector_manifest.json` + `compiled.json` rights block | role-match |
| `tests/fixtures/sh4/outside_program_literals.json` (M and S classes, red run, independence limit) | config | file-I/O | `tests/fixtures/sh4/paced_literals.json` | exact |
| `tests/serial_capture.c` | test | request-response | `tests/test_paced_state.c` (groups, stops, slot rows) | exact |
| `tests/test_outside_program.py` (synthetic files, counted controls) | test | batch | `tests/test_vectors.py` | exact |
| serial/program mutation lane (new file or parameterised copy) | test | batch | `tests/test_paced_metadata.py` mutation group | exact |
| `tests/consumer/outside.c` + stanza in `tests/consumer/CMakeLists.txt` | consumer | request-response | `tests/consumer/interactive.c`, `system.c` | exact |
| local consumer driver (action of the tool or a test group) | test | batch | `tools/interactive_guest.py:102-143` | role-match |
| Phase directory notes (gate numbers, red result, second-reader note, line record) | doc | n/a | `15-STOP-GATE.md`, `15-SPLIT-RECORD.md` | role-match |
| `include/dreamblast/dreamblast.h` | public header | request-response | itself; `db_advance_audio` for the drain shape | role-match |
| `src/db_internal.h`, `src/dreamblast.c`, `src/db_cpu.c` | core | transform, CRUD | themselves (Phase 15 split) | exact |
| `tests/vector_judge.c`, `tools/vectors.py`, `vector_ledger.json`, `tests/test_vectors.py` | test harness, utility, config | batch | themselves | exact |
| `CMakeLists.txt`, `tests/required-suites.json`, `required-controls.json`, `test_scene_qualification.py`, `tools/verification.py`, `docs/verification.md` | config, test | registration | Phase 15 `vector_contract` / `integer_vectors` rows | exact |
| revision-6 pin files (research section 2 list, about 30) | mixed | mechanical | each file's own revision-5 line | exact |

## Pattern Assignments

### Revision 6 (header and every pin; first commit of the first plan)

`include/dreamblast/dreamblast.h`: ids sit at 8-9, revision at 30, stops at 49-53. Append, never reorder:
```c
#define DB_SCENE_PROFILE_ID "dreamcast-direct-load-scene"      /* :9, add the program id beside it */
#define DB_API_REVISION UINT32_C(5)                             /* :30 -> 6 */
    DB_STOP_MAPLE_FAULT, DB_STOP_AICA_FAULT                     /* :52, then PROGRAM_RETURN, SERIAL_FULL */
```
Pin lines to change are listed in research section 2. Examples of their shape: `tools/verification.py:17` `API_REVISION = 5`; `tests/consumer/main.c:5` `_Static_assert(DB_API_REVISION==5U,"Expected experimental source API revision5");`; `tools/macos/SceneHost.m:27,29` (assert and the "revision-5 framebuffer layout" string). Leave revision-5 history prose (`docs/verification.md` 468, 560) and `docs/measurement.json`.

### `db_drain_serial` (header comment style, guard order, definition in `src/dreamblast.c`)

**Analog:** `db_advance_audio` (`src/dreamblast.c:386-399`; header comment `dreamblast.h:133-140`). Same shape: output buffer plus capacity plus out struct, profile gate, loaded gate, zero case, refusal preserves everything.
```c
if (machine == NULL || out == NULL) return DB_INVALID_ARGUMENT;
if (machine->scene == 0U) return DB_UNSUPPORTED;            /* program flag here; other profiles unsupported */
if (machine->state.loaded == 0U) return DB_INVALID_ARGUMENT;
if (destination == NULL && capacity != 0U) return DB_INVALID_ARGUMENT;
```
Write `*out` only on success (`*out = metadata;`, 406 and 442). Header comment ends with "Any refusal preserves destination, metadata and machine state." (:137).

### `src/db_internal.h` (private fields and capability split)

Add `program` (private flag), `pr`, serial buffer, head count, start offset, bit-rate register to `struct db_machine` (41-79). Keep `scene` as the device flag (research section 1). Inline helpers use this style (99-109); add `large_ram()` for the six RAM-helper sites only:
```c
static inline uint32_t ram_base(const db_machine *machine) {
    return machine->scene != 0U ? DB_SCENE_RAM_BASE : DB_RAM_BASE;
}
```
Extend `db_memory_kind` (22-32) with `DB_MEMORY_SERIAL`, `DB_MEMORY_CCR`; add `DB_SR_M 0x200`, `DB_SR_Q 0x100` beside `DB_SR_MD` (12-17; `DB_SR_MASK` already contains bits 9 and 8).

### `src/dreamblast.c` (profile, boot state, serial devices)

**Profile lookup, two branches today** (`db_get_profile` 204-237, `db_create` 239-268); add a third branch in the same style:
```c
if (strcmp(profile_id, DB_PROFILE_ID) != 0 && strcmp(profile_id, DB_SCENE_PROFILE_ID) != 0) return DB_UNSUPPORTED;
profile.unsupported = "retail-reset,full-exceptions,...";  /* comma tokens; add transmit-capture, BIOS, loader-state, syscalls */
machine->scene = strcmp(profile.id, DB_SCENE_PROFILE_ID) == 0 ? 1U : 0U;
```
Allocation pattern with all-or-nothing cleanup (248-263): copy it for `scene_ram` and `scene_image` only; `db_destroy` (270-277) frees NULL-safely.

**Boot state and buffer clear:** `initialize` (159-202) runs on create, load (after validation, 279-296) and reset, so putting the serial clear and boot values there yields "reset and successful load clear; refused load does not":
```c
if (machine->scene != 0U) { memset(machine->scene_vram, 0, DB_SCENE_VRAM_SIZE); ...; machine->state.pc = DB_SCENE_ENTRY; machine->state.gpr[15] = DB_SCENE_STACK; }
machine->sr = DB_SR_INITIAL & ~UINT32_C(1);
```
**Register accept sets** copy the exact-address-and-width idiom (`system_register`, 105-113) and the resolve gate `machine->scene != 0U && allow_system != 0 && length == width` (127). Observer isolation is free: `db_read_memory` passes `allow_system` 0 (321; anchor text `length == 4U ? 4U : 0U, 1, 0, &index);` is a mutation anchor, do not edit it).
**Refuse-and-report in `write_bus`** (692-734): return 0 with `*fault` set, nothing changed, as the Maple and AICA branches do:
```c
else { *fault = DB_STOP_MAPLE_FAULT; return 0; }
else if (tmu_write(...) == 0) { *fault = DB_STOP_UNSUPPORTED_OPCODE; return 0; }
```
A full buffer sets `*fault = DB_STOP_SERIAL_FULL` the same way; the STORE arm then stops without retiring.

### `src/db_cpu.c` (rows, forms, alias, sentinel)

**Rows and profile bit.** Row table 221-270, bits 203-204, struct 213-219. Add `DB_ROW_PROGRAM UINT8_C(4)` and 15 rows with it; change only the `0x6006` row's profile bits. `slot_illegal` is a per-row byte, so BSR/RTS/MOVA with `1U` give ILLEGAL_SLOT in the program profile and UNSUPPORTED elsewhere (327-330) with no arm code:
```c
{UINT16_C(0xffff), UINT16_C(0x0009), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_NOP},   /* row shape, 248 */
{UINT16_C(0xf000), UINT16_C(0xa000), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 1U, DB_OP_BRA},   /* 245 */
```
**Inheritance rule** in `db_decode_init` (275-286): replace the single `profile` byte test with the program rule from research section 1 (`PROGRAM` bit, or `SCENE` bit and `op != DB_OP_SYSTEM`); leave the `subset` loop (279-285) alone.
**Sentinel and alias** go inside the existing failing-fetch branch so the hot path gains nothing (299-304):
```c
if ((pc & 1U) != 0U ||
    (machine->bus == NULL && !span_contains(pc, 2U, ram_base(machine), ram_size(machine)))) {
    result.stop = DB_STOP_FETCH_FAULT; result.fault_address = pc; break;
}
```
Test `program && pending_branch == 0 && pc == sentinel` and the alias range there; with a bus the branch is skipped (the judge seam). `guest_fetch` (11-16) and `guest_literal` (48-60) subtract `ram_base`; route both through one alias helper.
**Branch with PR:** BSR shares the BRA/JMP/BFS arm (463-481); set `machine->pr = pc + 4U` where `pending_branch` is set. RTS uses `branch_target = machine->pr` read before the slot.
**Byte and word accesses:** generalize `load32`/`store32` (100-127) to take a width instead of copying the LOAD/STORE arms (375-424). Keep `access_fault_stop` (92-96) and the refusal contract in the comment at 129-132 (0 refused nothing mutated, -1 fault with `result` filled). MOV.L @Rm+ sits at 138-143 in `execute_system` and keeps its `m == n` rule.

### `tests/vector_judge.c` (judge PR support and two machines)

Model PR first, before any form, so the 48-form lane proves no regression:
```c
uint32_t pc, gbr, sr, ssr, spc, vbr, sgr, dbr, macl, mach, pr, fpscr, fpul;     /* :63, pr already read */
{"pr", a->pr, b->pr}, {"fpscr", a->fpscr, b->fpscr}, {"fpul", a->fpul, b->fpul}  /* :422 -> drop "pr" */
```
Add `machine->pr = state->pr;` in `load_state` (366-381) and a `differs(out, "pr", 0U, want->pr, machine->pr)` term in `check_registers` (403-410). Create the program machine beside the scene one (`db_create` at 644 and in `run_coverage` 531) and select per record by `machine->decode[opcode] == 0`. New exclusion predicates extend `odd_fetch` (184-191: add RTS `0x000b` on odd `pr`) and `data_access` (194-231: add `MOV.W R0,@(d,Rn)` `r[n] + d*2` width 2 and `MOV.W @(d,Rm),R0`); the existing `unaligned-data` and `unaligned-fetch` rules cover them, no new rule is expected.

### `tools/vectors.py` and the ledger (enrolment)

`FORMS` (327-352) is ordered and the ledger `files` list must equal the manifest-derived list in FORMS order (`check_ledger_files` 576-581), so append the 15 tuples after `('rte', ...)` and bump `FORM_COUNT` (352, its only use). Coverage fails both ways: a row without a form is `unlisted_word`, a form without a row is `judged pattern ... is refused` (`check_coverage` 402-433). Ledger entry shape:
```json
{"name": "1110nnnniiiiiiii_sz0_pr0.json.bin", "form": "mov-imm", "total": 500, "admitted": 500, "excluded": {}}
```
Get counts from `python3 -I tools/vectors.py census --print` (uses opcode and initial state only, never a Core result). The pass line (671) changes, so `tests/required-controls.json:115` and a new `LEDGER_PINS` element change in the same commit. Add one control to `tests/test_vectors.py` (`profile_mismatch`, a program-only word judged in the scene profile) and raise `EXPECTED_CONTROLS` (27) with the `PASS: vector_contract controls=N/N` line (349 and `required-controls.json:111`).

### `tools/outside_program.py` (fetch, build, admit)

**Fetch and hash-before-rename:** reuse `install_verified` and `sha256_hex` from `tools/vectors.py` (load by `importlib`, as at `vectors.py:19-22`); do not edit `https_get` (`HTTPS_HOSTS` at :31 is global to the vector lane).
```python
descriptor, temporary = tempfile.mkstemp(prefix='.part-', dir=destination.parent)
... if len(written) != entry['size'] or sha256_hex(written) != entry['sha256']: raise VectorRefusal('fetch_refused: size or hash mismatch for ' + entry['name'])
os.replace(temporary, destination)                        # vectors.py:177-184
```
Write the 20-line fetch for `mc.pp.se` beside it (HTTPS only, redirect handler limited to that host, read `cap + 1`, refuse over the cap).
**Offline re-check** copies `check_file` (190-205): `O_NOFOLLOW`, regular file, `read(READ_CAP)`, then `missing_file` / `truncated_file` / `altered_file` before assembly.
**Assemble** with the pinned tools only: `tool_paths`/`tool_id` (`compiled_artifact.py:167-179, 266-277`) for identity, `common.checked([tools/'sh-elf-as', ...])`, then `objcopy -O binary -j .text` as in `build_stage` (292-299); `common.execute` gives owned process group, 1 MiB output cap, deadline (111-148).
**CLI:** `argparse` action choices and `except (Refusal, OSError, KeyError) as error: print(...); return 1` (`vectors.py:683-702`). Refusal text is `reason: detail` with fixed reason words, one per control.
**Rights record:** `RIGHTS_BASIS` (`vectors.py:39-41`) and the manifest key `rights_basis`; use the author's quote, page hash, date and the owner's approval date, and state that legal effect is unknown.

### `tests/fixtures/sh4/outside_program_literals.json`

**Analog:** `paced_literals.json`: `schema`, `fixture_id`, `reference{document,title,revision,role}`, `kinds{M,S,D}`, entries with `id`, `kind`, `statement`, `value`, `citation`; plus `red_run{recorded_against, command, stop, pc, retired, suite_line, groups}` and `independence_limit` (a plain statement that a second reader checked or did not). Use classes M and S exactly as CONTEXT defines them; commit before any Core commit and never regenerate from the Core.

### `tests/serial_capture.c`

**Analog:** `tests/test_paced_state.c`. Copy the `CHECK` counter (31-37), `stop_names` (42-45, append `DB_STOP_PROGRAM_RETURN`, `DB_STOP_SERIAL_FULL`), `report_stop` (48-54), `load_words` (166-174), `compare_registers` (197-207), `stable_refusal` (244-), the slot row table plus control (546-597) and the group table with `main --group NAME` (612-644, each group prints `GROUP name pass checks=N`; those lines are ledger lines).
```c
static const struct { const char *name; int (*run)(void); } groups[] = {
    {"literals", group_literals}, {"neighbours", group_neighbours}, {"diagnostic", group_diagnostic}, {"slot", group_slot},
};
```
**Old-profile pins to reuse as data:** `suite_system_neighbour_words` (`tests/test_system_state.c:910-961`, loop at 1018-1020 with `stable_fault`; includes `nb-rts` 0x000B, `nb-sts-pr` 0x012A, `nb-mova` 0xC755) is refused in diagnostic and scene; assert the same words still refuse there and decode in the program profile where they are admitted. Guest words carry a trailing comment naming the form (`UINT16_C(0xE090), /* core:mov-imm | mov #-112,r0 */`). Expected literals come from the literals file, never from Core macros.

### `tests/test_outside_program.py`

**Analog:** `tests/test_vectors.py`: `if not __debug__: raise RuntimeError('Assertions must be enabled')` (20-21), synthetic project-authored inputs written to a private temp dir (never downloaded data), `refused(label, fragment, call, forbidden)` (167-180), counted controls and one stable end line:
```python
raise RuntimeError('The lane accepted incorrect ' + label)          # :180
assert count == EXPECTED_CONTROLS, 'counted %d controls, expected %d' % (count, EXPECTED_CONTROLS)
print('PASS: vector_contract controls=%d/%d rejected' % (count, EXPECTED_CONTROLS))
```
Its output never claims the outside program passed (portable tier).

### Mutation lane for the new Core text

**Analog:** `tests/test_paced_metadata.py:37-83` (tuple `(id, encoding, anchor, replacement, group)`), `compile_and_run` (462-470), `make_tree` (473-481, copies `src/db_internal.h`), `apply_mutation` (484-489, exact-once), `run_mutant` (492-503, strips the tree prefix), baseline and self-controls (506-553). The suite path is hard-coded at 465 and 478; parameterise it. Mutants to write: dropped CCR alias rule, dropped TE gate, wrong PR, wrong sentinel check; each names the group that must catch it. Anchor on text that occurs once in the whole Core.

### `tests/consumer/outside.c` and the local consumer driver

**Analog:** `tests/consumer/interactive.c`: public header only, `EXPECTED_BUILD_ID` identity check exits 73 (46-47), image path and byte length arguments with `strtoul` validation and a bounded `fread` plus `fgetc` EOF check (48-56), mode argument for negative controls (49-51), `atexit` cleanup, one JSON line on success (92). For output-line controls copy `tests/consumer/system.c`: one line per run, `PASS: ...` or `FAIL: <name> missing-output | mismatch:<field> observed=0x... | stop:NAME pc=0x... opcode=0x...` (713-763); `tests/test_package.py:85-98` checks each control line is distinct and the exit code is nonzero. CMake stanza to copy is `tests/consumer/CMakeLists.txt:34-42` (executable, link `Dreamblast::Core`, `EXPECTED_BUILD_ID`, C17, warnings as errors).
**Driver** copies `tools/interactive_guest.py:102-143`: `validate_report` with exact keys and independent literals (`[1,3,4]`, `[1173,3443,4577]` there; 15 bytes, 326, 26 here), loop over `installed` and `relocated`, controls with distinct exit codes and reason prefixes. Installed and relocated consumers are produced by `tests/test_package.py:66-80` (configure/build) and 163-175 (relocation with the original prefix hidden); a new local group repeats that sequence rather than reading `consumer-*.json` records.

### Registration (one commit per suite)

`CMakeLists.txt`: C suite at 117-119 plus 161-162 (`add_executable`, `target_link_libraries(... dreamblast_core)`, `db_strict`, `add_test`, `TIMEOUT`); Python and mutation suites at 163-171 (`--core ${_db_core_paths}`); local suites inside `if(DREAMBLAST_TIER STREQUAL "full")` (173-201, `integer_vectors` at 200-201 is the fail-never-skip pattern). `tests/required-suites.json` (`required` plus exactly one of `portable`/`local_toolchain`; now 44/33/11). `tests/test_scene_qualification.py:262-299` (three literal sets, `len == 33` and `len == 11`). `docs/verification.md:423` (count sentence). `tests/required-controls.json` entry shape `{"suite": "...", "tiers": ["portable", "full"], "line": "..."}` (local suites `["full"]`), then an appended `LEDGER_PINS` element (`tools/verification.py:392-398`: sha256 of raw ledger, entry count, reason). Control lines are valid only once the suite prints them; the pin comes with or after the suite.

## Shared Patterns

- **Refusal contract:** a refusal changes nothing and repeats identically (`db_cpu.c:129-132`; `stable_refusal`, `test_paced_state.c:244-`). Compare registers, `pc`, `retired`, pending branch, a RAM digest and, here, the serial buffer.
- **Literals first, controls named:** each negative control is refused for its own reason fragment and printed (`test_vectors.py:167-180`); local tools fail, never skip (`CMakeLists.txt:198-201`).
- **Strict bounded input:** `common.bounded` (read max+1, `O_NOFOLLOW`, regular file), `common.strict` (duplicate keys, non-finite numbers, 65,536-byte cap; the outside record is small), hash before rename.
- **C targets:** `db_strict` (C17, no extensions, `-Werror`); `U` suffixes, `(void)fprintf`, `UINT32_C`; no `__FILE__` in judge failure output.
- **Public text:** `tests/test_evidence_contract.py:33-40` rejects any `[A-Z]{2,8}-[0-9]{2}` word and planning wording in public prose; keep requirement identifiers out of source, docs and fixtures.
- **Guest recipe boundary:** do not touch `tests/fixtures/sh4/compiled*.c|ld|json`, `tests/consumer/compiled.c|interactive.c|paced.c` or the recipe tools; the revision bump never forces a guest rebuild.

## No Analog Found

| Item | Reason | Use instead |
|---|---|---|
| Serial byte FIFO with start/end offsets and drain | no byte queue exists in the Core | research section 4 shape; `db_advance_audio` for call style only |
| Program-versus-scene decode-set check (all 65,536 words) | the vector lane sees only scene-decoded words | one C group in `serial_capture`; `run_coverage` (`vector_judge.c:528-554`) is the loop shape |
| Sentinel return stop at the run-loop top | no exit stop exists | CONTEXT exit rule; `db_cpu.c:299-304` edit point |
| Assemble-and-link step (`sh-elf-as`, `sh-elf-ld`, `-j .text`) | `build_stage` compiles C with `sh-elf-gcc` | `build_stage` for tool paths and `checked`; flags from the source's own recipe |

## Metadata

**Analog search scope:** `src/`, `include/`, `tools/`, `tests/`, `tests/consumer/`, `scripts/`, `CMakeLists.txt`, `docs/verification.md`, `.planning/phases/15-third-party-judge/`
**Files scanned:** about 45 read in full or by range
**Extraction date:** 2026-12-01
