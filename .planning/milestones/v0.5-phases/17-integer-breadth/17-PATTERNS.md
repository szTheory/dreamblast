# Phase 17 Pattern Map

> Recovery map written from tracked current analogs after the pattern-mapper handoff timed out. It identifies reusable boundaries and registration paths; it is not a census of the 109 forms. The pre-B1 live census remains mandatory.

## Core decoder and profile admission

**Primary files:** `src/db_cpu.c`, `src/db_internal.h`, `src/dreamblast.c`.

`db_rows` is the canonical mask/match/profile/slot/opcode table. `db_decode_init()` expands each row into a 65,536-entry per-instance index. `0` means the profile has no form; nonzero values are row index plus one. This keeps dispatch to one table lookup and puts profile policy in row construction.

```c
const uint8_t profile = machine->program != 0U ? DB_ROW_PROGRAM :
    machine->scene != 0U ? DB_ROW_SCENE : DB_ROW_DIAGNOSTIC;
...
machine->decode[db_rows[i].match | subset] = (uint8_t)(i + 1U);
```

Rows define whether a form is legal in a profile and whether it is slot-illegal; `db_run()` returns `DB_STOP_UNSUPPORTED_OPCODE` before entering the instruction arm when the row index is zero, and checks slot legality before mutation. Add one disjoint row per instruction encoding and preserve this refusal/commit ordering. The row index is one byte, with an existing compile-time cap at 255 rows. Existing program-profile policy intentionally includes scene integer rows but not scene system operations; do not broaden diagnostic or scene admission to make the vector lane pass.

## Vector judge and memory access comparison

**Primary files:** `tests/vector_judge.c`, `tests/test_vectors.py`, `tools/vectors.py`.

`vector_judge.c` owns record comparison, profile selection and test-bus traces. `data_access()` currently derives one effective address and width for alignment exclusions. Multi-access instructions need an ordered list representation and comparison for each read/write before they can be admitted. Extend this seam before implementing a multi-access family; retain synthetic rejection controls so wrong address, width, value, write and order fail independently.

```c
static db_machine *pick_machine(const machine_pair *pair, uint32_t opcode) {
    if (pair->only_scene || pair->scene->decode[opcode & UINT32_C(0xffff)] != 0U)
        return pair->scene;
    return pair->program;
}
```

This chooses the scene machine first when it can decode the word; the coverage command can therefore report a union of scene and program forms. Use direct refusal controls per profile; do not use the union report as proof that old profiles still refuse a form. The judge already compares fetch cycles and memory records, so extend its current trace rather than inventing a second reference path.

## Test seam and mutation-safe instruction implementation

**Primary files:** `src/db_cpu.c`, `src/db_internal.h`, `src/dreamblast.c`.

The Core has a private `db_bus` seam for instruction fetch, data reads/writes and PC-relative literals. Alignment, privilege and memory-resolution checks stay above it; default RAM/device behavior remains unchanged with a null bus. Use that seam for deterministic guest evidence and keep new per-machine state in the existing instance object. Follow neighboring load/store arms for width masking and refusal without partial mutation. For branches, the dispatch loop snapshots pending-target state before execution; use the existing branch/slot model rather than duplicating it.

## Form inventory, suite registration and evidence pinning

**Primary files:** `tests/fixtures/sh4/vector_ledger.json`, `tests/required-suites.json`, `tests/required-controls.json`, `tests/test_scene_qualification.py`, `CMakeLists.txt`, `tools/verification.py`.

- `tools/vectors.py` defines the manifest/patterns, input-only exclusion rules, coverage and count checks. `tests/test_vectors.py` supplies synthetic project-authored records and counted rejection controls without network access.
- `tests/required-suites.json` divides the full list into portable and local-toolchain sets. `tests/test_scene_qualification.py` independently hard-codes the expected required, portable and local sets; update both representations together and assert the sets are unique, disjoint and exhaustive.
- `CMakeLists.txt` registers `vector_contract` as portable and `integer_vectors` as full-tier. New suites must join the right tier and keep timeout/serialization properties explicit.
- `tests/required-controls.json` is the canonical control ledger. `tools/verification.py::validate_ledger_pin` compares the raw ledger digest and entry count to the latest history element. Append one new pin with the same commit that changes ledger entries.

No candidate may be omitted from the frozen pre-B1 inventory. Report admitted, excluded, unsupported and unjudged separately; a missing vector file is not an exclusion rule.

## Files likely to change

These tracked paths have existing patterns and are likely implementation touchpoints, subject to the planner's file budget and the live census:

| Path | Role | Closest analog / caution |
|------|------|--------------------------|
| `src/db_cpu.c` | Decoder rows and instruction semantics | Add disjoint table row and one dispatch arm; keep one form's evidence paired with its row. |
| `src/db_internal.h`, `src/dreamblast.c` | Machine state and profile setup | Change only for genuinely necessary state/profile inputs; Core-wide changes invalidate affected evidence. |
| `tests/vector_judge.c` | Vector execution, access comparison and profile selector | Extend access comparison for ordered multi-access records before such forms. |
| `tools/vectors.py`, `tests/test_vectors.py` | Manifest, exclusions, count verification and offline controls | Exclusions use vector inputs only; verification must not fetch. |
| `tests/fixtures/sh4/vector_ledger.json`, `tests/required-controls.json` | Counted evidence and test controls | Add authored rules/expectations only; pin changed ledger bytes. |
| `CMakeLists.txt`, `tests/required-suites.json`, `tests/test_scene_qualification.py` | Suite registration and tier inventory | Update the three tier views atomically so a new suite cannot disappear from CI. |

All paths above are tracked source. Corpus data remains in the ignored vector directory. Keep changes small enough to measure against the 2,467-line tripwire; never compress code to fit and stop at 2,517.

