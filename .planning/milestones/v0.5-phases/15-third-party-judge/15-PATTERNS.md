# Phase 15: Third-Party Judge - Pattern Map

**Mapped:** 2026-12-01
**Files analyzed:** 42 (12 new, 30 modified)
**Analogs found:** new 10 of 12 (1 partial, 1 none; see end); modified files carry in-file patterns
All analog paths are git-tracked. Line numbers hold until the first Core or tool edit. Nothing was built or run.

## Read First: traps found while mapping (not in CONTEXT or RESEARCH)

1. The first failing line holds an absolute scratch path: suites print `__FILE__` (`tests/test_paced_state.c:33`, `tests/test_timer_state.c:31`) and lanes compile `str(directory / 'tests/...')` from `mkdtemp`. Strip the tree prefix before saving, comparing or committing it.
2. `tools/compiled_guest.py:164-201` `fetch` is only half an analog: it returns early when the destination exists (169-172) and renames without a hash check. The vector fetch must hash before rename and re-hash existing files. Do not import or edit that file (guest recipe).
3. `compiled_artifact.strict` caps JSON at 65,536 bytes (line 63). A 167-entry ledger may approach it; choose an explicit cap.
4. The public scan (`tests/test_evidence_contract.py:33-40`) rejects any `[A-Z]{2,8}-[0-9]{2}` word. Tokens such as `UTF-16` in new source or docs would fail it.
5. Lane scratch trees need only `src/db_internal.h` copied beside `src/dreamblast.c`; the quoted include resolves without a new `-I`.

## File Classification

| New file | Role | Data flow | Closest analog | Match |
|---|---|---|---|---|
| `src/db_cpu.c` | core | transform | `src/dreamblast.c:834-1173` (moved code) | exact |
| `src/db_internal.h` | core header | n/a | `src/dreamblast.c:7-100`; guard style `include/dreamblast/dreamblast.h:1-7` | role-match |
| `tests/vector_judge.c` | test harness | file-I/O, batch | `tests/test_system_probe.c`, `tests/dormant_runner.c` | role-match |
| `tools/vectors.py` | utility | file-I/O, batch | `tools/compiled_artifact.py` | role-match |
| `scripts/check-vectors.sh` | wrapper | request-response | `scripts/check-compiled-guest.sh` | exact |
| `tests/test_vectors.py` | test | batch | `tests/test_timer_metadata.py` provenance group | role-match |
| `tests/fixtures/sh4/vector_manifest.json`, `vector_ledger.json` | config | file-I/O | `tests/fixtures/sh4/paced_literals.json`, `system_literals.json` | role-match |
| `tools/throughput.c` | tool | batch | `tools/dreamblast-benchmark.c` | exact |
| throughput runner (for example `tools/throughput.py`) | tool | batch | `tools/measure.py` | role-match |
| sweep program (phase directory) | test | batch, transform | `tests/dormant_runner.c` (digests only) | partial |
| link audit record (phase directory) | doc | n/a | none | none |

| Modified file(s) | Role | Change anchor |
|---|---|---|
| `src/dreamblast.c`, `CMakeLists.txt` | core, config | split, seam, targets, source list |
| `tools/verification.py`, `tools/check.py` | utility, driver | pin, source list, identity, public recheck |
| `tests/test_evidence_contract.py`, `tests/test_harness.py` | test | pin controls, wiring control |
| `tests/required-controls.json`, `required-suites.json`, `test_scene_qualification.py`, `docs/verification.md` | config, test, doc | registration |
| `tests/test_timer_metadata.py`, `test_paced_metadata.py` | test | first line, header copy, multi-file Core |
| `tests/test_audio_counter.c`, `test_system_probe.c`, `test_timer_probe.c` | test | include both `.c` files |
| `tools/compiled_artifact.py`, `interactive_guest.py`, `paced_guest.py`, `check_host.py`, `check_interactive_host.py`, `check_paced_host.py`, `tests/test_package.py` | tool, test | derived Core list |
| `tools/measure.py`, `qualify_paced.py`, `qualify_compiled.py`, `tests/test_measure.py`, `test_tier_contract.py` | tool, test | prose identity acceptance |
| `README.md`, `tests/fixtures/sh4/interactive.json`, `tests/test_interactive_fixture.py` | doc, fixture, test | links, reviewed digest |

## Pattern Assignments

### `src/db_cpu.c`, `src/db_internal.h` (split of `src/dreamblast.c`)

Moves to `db_cpu.c`: `compose_sr`..`db_run` (834-1173). Symbols that block uses from the other side, so the header must declare them: `struct db_machine` (64-100), `db_memory_kind` (53-62), `span_contains`, `ram_base`, `ram_size`, `ram_bytes_const` (102-125), `is_maple_address`, `is_aica_register_address`, `is_aica_sound_address` (151-163), `resolve_memory` (214), `load_u32` (544), `tmu_fire`, `tmu_request` (721-733), `read_bus`, `write_bus` (766-832). Shared SR macros (25-30) go to the header, as do `DB_AICA_COMMON_WORD` and `DB_AICA_REGISTER_WORDS` (16-17), which size a struct member; `DB_VECTOR_INTERRUPT` is a mutation anchor and stays in a `.c` file. `FLIP_ANCHOR`, the observer refusal and both `tmu_refresh(machine);` sites stay in `dreamblast.c`.

Order to keep (`db_run`, 989-1029): fetch check, due-timer fire and accept, decode, slot-illegal, execute, commit (1161-1167).
```c
if ((pc & 1U) != 0U || !span_contains(pc, 2U, ram_base(machine), ram_size(machine))) { /* FETCH_FAULT */ }
if (machine->tmu_wake <= machine->state.retired) {
    tmu_fire(machine);
    if (machine->state.pending_branch == 0U && tmu_request(machine)) {
```
Refusal convention (`execute_system`, 907-976): returns 1 executed, 0 unsupported or refused with nothing mutated, -1 access fault with `result` filled. Commit register side effects only after the access succeeds:
```c
if (store32(machine, address, value, result) == 0) return -1;
machine->state.gpr[n] = address;
```
Six access sites for the bus seam: fetch 1002-1005, store arm 1068-1084, load arm 1093-1102, PC literal 1116-1126, `load32` 878-888, `store32` 890-905. Differences to preserve: the legacy arms gate Maple and AICA fault classes on `machine->scene` (1071-1074, 1095-1098) while `access_fault_stop` (870-874) does not; the literal path checks RAM only and always reports a load fault.

Row table: slot-illegal today is `is_system_slot_illegal` (863-867) plus the flags at 1025-1026; scene gating is `machine->scene != 0U` in 1008-1020 and 1044-1129.

### `tests/vector_judge.c`

Private access, probe style (`tests/test_system_probe.c:10-15`), but link `dreamblast_core` and include `"db_internal.h"` instead of the `.c` file:
```c
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
```
Do not print `__FILE__` in vector failures (file name, index and field only). Bounded read with max+1 (`tests/dormant_runner.c:160-169`):
```c
const size_t got = fread(bytes, 1U, (size_t)DB_SCENE_IMAGE_MAX + 1U, file);
const int failed = ferror(file);
const int closed = fclose(file);
if (failed != 0 || closed != 0 || got == 0U || got > (size_t)DB_SCENE_IMAGE_MAX) return 0;
```
Little-endian assembly and strict option parsing: `dormant_runner.c:183-189` and 63-157 (`DORMANT_USAGE` exit 2, `static` large buffers). State fields to set are those `initialize` writes (`src/dreamblast.c:258-301`).

CMake target (`CMakeLists.txt:110-112`, plus a private include):
```cmake
add_executable(db-dormant-runner tests/dormant_runner.c)
target_link_libraries(db-dormant-runner PRIVATE dreamblast_core)
db_strict(db-dormant-runner)
```

### `tools/vectors.py`, `scripts/check-vectors.sh`

Load shared helpers (`tools/paced_guest.py:14-16`): `spec_from_file_location('compiled_artifact', ROOT/'tools/compiled_artifact.py')`, then reuse `common.bounded` (38-50, no-follow, regular file only), `sha` (52-53), `write` (80-88, temp file plus `os.replace`), `execute` (111-148, owned process group, 1 MiB output cap, deadline).

Named refusal and CLI (`compiled_artifact.py:35`, 434-453): `class Refusal(ValueError)`; `parser.add_argument('action', choices=(...))`; `except (Refusal,OSError,...) as error: print(str(error),file=sys.stderr);return 1`.

Download skeleton (`compiled_guest.py:164-201`; add the hash check before `replace`):
```python
if not url.startswith("https://"): raise Stop(...)
with urllib.request.urlopen(request, timeout=...) as r:
    if not r.geturl().startswith("https://"): raise Stop(...)
    # read in chunks, count, refuse over max_bytes, write to part
part.replace(destination)
```
Wrapper:
```sh
#!/bin/sh
set -eu
exec python3 -I "$(dirname "$0")/../tools/vectors.py" judge "$@"
```
Corpus directory option: copy the cache variable at `CMakeLists.txt:55-56` (`set(... CACHE FILEPATH ...)` then `get_filename_component(... ABSOLUTE BASE_DIR ...)`). Configure must not require the corpus.

### `tests/test_vectors.py` and the two JSON files

Counted, named negative control (`tests/test_timer_metadata.py:346-353`, count asserted at 431):
```python
try: admit(record, context)
except AssertionError as error:
    assert fragment in str(error), 'control %s rejected for the wrong reason: %s' % (name, error)
    print('CONTROL %s rejected: %s' % (name, str(error)[:96]))
    return 1
raise RuntimeError('Admission accepted incorrect ' + name)
```
End with one stable `PASS: <suite> ... controls=%d/%d rejected` line (ledgered). Pass the harness as `$<TARGET_FILE:...>` (`CMakeLists.txt:114`). Preamble: `if not __debug__: raise RuntimeError('Assertions must be enabled')`.

JSON shape: `paced_literals.json` opens with `schema`, `fixture_id`, `reference{document,title,revision,role}`, `kinds`; entries carry `id` and `citation`. Declared model choice relevant to the SSR rows: `system_literals.json`, entry `ssr-masked-on-ldc` (near line 975).

### `tools/throughput.c` and runner

C (`tools/dreamblast-benchmark.c:18-29`): loop `db_run` and check every result field.
```c
if(db_run(m,budget,&result)!=DB_OK || result.requested!=budget ||
   result.retired!=budget || result.cumulative_retired!=(uint64_t)completed+budget ||
   result.stop!=DB_STOP_BUDGET) {
```
Print one JSON line with `db_build_identity()` (line 35). Register beside the benchmark (`CMakeLists.txt:48-50`), no `add_test`. Do not edit the old benchmark.
Runner (`tools/measure.py`): fresh process per sample 31-46, `validate_benchmark` 18-29, `statistics.median` 88, identity, compiler and platform record 96-103, unchanged-artifact check 94, refusal exit 120-121. Alternate old and new samples, unlike its grouped loop.

### Ledger pin (`tools/verification.py`, `tools/check.py`)

Raise `ValueError` with a named reason, like `validate_controls` (355-360). Call from `check.py:143-146`, between the read and `validate_controls`, inside stage `controls`:
```python
ledger_bytes=ledger_path.read_bytes()
ledger=json.loads(ledger_bytes.decode('utf-8'),object_pairs_hook=helpers['_pairs'],...)
applied=helpers['validate_controls'](junit,ledger,names,tier,policy)
```
Controls: follow `ledger_group` / `refused` (`test_evidence_contract.py:83-152`). Line 23 `EXPECTED_LEDGER_CONTROLS = 16` appears in a ledgered PASS line. Wiring control (`test_harness.py:231-234`):
```python
with mock.patch.dict(driver['helpers'],{'validate_tier_evidence':tier_evidence_failure}):
    refused_at('tier-evidence-validator-consulted','evidence','tier evidence validator reached','portable',guard=(...))
```
Ledger entry form (`required-controls.json`): `{"suite": "...", "tiers": ["portable", "full"], "line": "MUTANT vector-offset killed by group tracer"}`; local-toolchain suites use `["full"]`; `(suite, line)` unique.

### Mutation lanes

| Concern | Timer lane | Paced lane |
|---|---|---|
| compile one Core file | 448-456 | 460-468 |
| `make_tree` copies | 459-466 | 471-477 |
| exact-once `apply_mutation` | 469-473 | 480-484 |
| `run_mutant`, `first` discarded | 476-487 | 487-497 (`first` at 492) |
| `MUTANT` print (text unchanged) | 521 | 523 |
| `two-matches` self-control | 538 | 529 |
| `--core` argument and read | 502, 648 | 504, 719 |

Return `first` from `run_mutant` and print in `MUTATIONS` order after `pool.map`; the comment-only self-control compares the return to `'survived'` (timer 551, paced 539), so update both. Tuples differ: timer `(id, old, new, group)`, paced `(id, encoding, old, new, group)`. CMake passes `--core` at 133 and 152.

### Derived Core list

Model the helper on `verification_source_paths` (`verification.py:17-29`). Replace: `compiled_artifact.py:372`, `interactive_guest.py:21`, `paced_guest.py:30` (keep name `CORE_SOURCES`; `check_paced_host.py:74` derives), `test_package.py:128`, `check_host.py:52-57`, `check_interactive_host.py:24-27` (`CORE_INPUTS`). CMake side: lines 40 and 187.

### Registration (one commit)

1. `CMakeLists.txt`: `add_test` plus `set_tests_properties(... TIMEOUT n)`; full-only suites inside `if(DREAMBLAST_TIER STREQUAL "full")` (157-183), subprocess-heavy ones `RUN_SERIAL TRUE`.
2. `tests/required-suites.json`: `required` and exactly one of `portable`, `local_toolchain`.
3. `tests/test_scene_qualification.py`: sets at 264, 279, 284; literals 32 and 10 at 296-297.
4. `docs/verification.md:409` sentence (regex at `test_evidence_contract.py:31`).
5. Ledger entry and new pin.

### Prose identity and acceptance paths

Identity: `verification.py:20-21` `declared` tuple; copy the `.DS_Store` filter from `test_evidence_contract.py:206`: `path.name != '.DS_Store'`. Controls extend `test_measure.py:26-47` (temporary root, change a file, `validate_check` must raise).

| Path | Location | Refusal style | Test hazard |
|---|---|---|---|
| `measure.validate_check` | 74-76 | `ValueError` | `test_measure` uses a synthetic root; run the text check against the repo root |
| `qualify_paced.build_summary` / `validate_check` | 228-249 / 83-100 | `require(cond, code, message)` | `test_paced_host.py:399-401` calls `validate_check` directly; prefer the caller (pinned 34/34) |
| `check_host.validate_current_canonical_check` | 411-450; callers 517, 568, `qualify_compiled.py:138` | returns `None` | name the refusal at callers; `test_tier_contract.py:183-186` synthetic root copies two files only |
| `check_paced_host.expectation` | 401-424 | `DriverError(code, message)` | - |

The helper runs `[sys.executable, '-I', root/'tests/test_evidence_contract.py', '--group', 'public']` with a timeout (`verification.py` does not yet import `sys`).

### Links

Edit `README.md:165`; `docs/verification.md:77,114` (vendor links) and `117` (MAME `master` link); `interactive.json:61`; mirrored list `test_interactive_fixture.py:115`. Digest at line 21 is `canonical_digest` (50-52: compact sorted-key JSON), asserted at 176.

## Shared Patterns

- **Strict bounded JSON** (all new Python): `compiled_artifact.py:55-66`, `check_paced_host.py:85-100`: read max+1, reject duplicate keys and non-finite numbers.
- **Standard library only, `python3 -I`, `ROOT = Path(__file__).resolve().parent.parent`**; asserts for tests, `ValueError` subclasses for tools.
- **Negative controls** are counted, refused for their own reason (fragment match) and printed; a missing tool or input fails, never skips (`test_timer_metadata.py:580-582`).
- **C targets**: `db_strict` (C17, no extensions, `-Werror`, sanitizers; `CMakeLists.txt:16-39`); existing `U` suffix and `(void)fprintf` style.
- **Guest recipe boundary** (`compiled_artifact.py:25`, `interactive_guest.py:18`, `paced_guest.py:21`): editing `compiled_artifact.py`, `compiled_guest.py`, `interactive_guest.py`, `paced_guest.py` or `sh4-toolchain.json` forces a rebuild; batch into the single recipe edit in 15-05.
- **Leave unchanged**: `f7c0729 src/dreamblast.c` citations (`test_timer_metadata.py:225`, `test_system_metadata.py:185`) and `CORE_PATH` in `test_dormant_equivalence.py:29`.

## No Analog Found

| Item | Reason | Use instead |
|---|---|---|
| Row table and 64 KiB decode index | Core decodes by `if` chain; only test row tables exist (`test_system_probe.c:27-68` shows struct-table style) | CONTEXT dispatch decision, RESEARCH Pitfall 6 |
| Binary vector record reader | no structured binary parser in the repository | RESEARCH record layout; bounded-read excerpt above |
| Old-versus-new sweep | only digest recording (`dormant_runner.c:55-61` FNV, 171-181 region digest) and saved-memory compare (`test_system_probe.c:70-74`) | RESEARCH Sweep paragraph |
| Link audit record | no prior audit file | planner defines; phase directory only |

## Metadata

**Search scope:** `src/`, `include/`, `tools/`, `tests/`, `scripts/`, `CMakeLists.txt`, `docs/`, `README.md`
**Extraction date:** 2026-12-01
