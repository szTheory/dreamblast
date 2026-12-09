# Phase 25: Bounded ELF32 Parser and Flatten - Pattern Map

**Mapped:** 2026-12-09
**Files analyzed:** 17 (10 new, 7 modified)
**Analogs found:** 17 / 17 (10 exact, 5 role-match, 2 partial)

## File Classification

| New/Modified File | Role | Data Flow | Closest Analog | Match Quality |
|-------------------|------|-----------|----------------|---------------|
| `loader/dreamblast_elf.h` | header / public API contract | transform (pure) | `include/dreamblast/dreamblast.h` | role-match |
| `loader/dreamblast_elf.c` | service / pure parser module | transform | `src/dreamblast.c` + `src/db_cpu.c` + `src/db_holly.c` | partial |
| `tests/elf_loader_cases.h` | test fixture / table header | transform | `tests/fixtures/sh4/float_sweep.inc` | role-match |
| `tests/test_elf_loader_state.c` | test (C suite) | request-response / table-driven | `tests/test_paced_state.c` | role-match |
| `tests/elf_loader_mutant_harness.c` | test harness | request-response | `tests/dormant_runner.c` | partial |
| `tests/test_elf_loader_metadata.py` | test (provenance) | transform / validate | `tests/test_system_metadata.py` | role-match |
| `tests/test_loader_bound.py` | test (line bound) | file-I/O + transform | `tests/test_core_bound.py` | exact |
| `tests/test_elf_mutation_lane.py` | test (mutation lane) | batch / process orchestration | `tests/test_holly_mutation_lane.py` | exact |
| `tests/fixtures/sh4/elf_mutants.json` | fixture / config table | config | `tests/fixtures/sh4/holly_mutants.json` | exact |
| `.planning/phases/25-bounded-elf32-parser-and-flatten/25-LINE-CHECKS.md` | record | config | `tests/test_core_bound.py` record format | role-match |
| `CMakeLists.txt` | build config | config | its own Core target/export/install block | exact |
| `tests/required-suites.json` | config (suite inventory) | config | its own schema-2 document | exact |
| `tests/test_scene_qualification.py` | test (inventory gate) | validate | its own `expected_*` sets | exact |
| `tests/required-controls.json` | config (control ledger) | config | its own `tier_contract` entry | exact |
| `tools/verification.py` | tool (ledger pin) | transform | its own `LEDGER_PINS` / `core_source_paths` | exact |
| `docs/verification.md` | docs | — | its own inventory sentence | exact |
| `docs/compiled-guest.md` | docs | — | its own loader paragraph | exact |

---

## Pattern Assignments

### `loader/dreamblast_elf.h` (header, transform)

**Analog:** `include/dreamblast/dreamblast.h`

**Include guard, fixed-width types, C++ linkage** (lines 1-7):
```c
#ifndef DREAMBLAST_DREAMBLAST_H
#define DREAMBLAST_DREAMBLAST_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
```
Copy this shape into `DREAMBLAST_ELF_H`, with the same `#include <stddef.h>` / `<stdint.h>` pair and closing `extern "C"` block.

**Revision macro placement and form** (line 38):
```c
#define DB_API_REVISION UINT32_C(7)
```
The loader uses `#define DBELF_API_REVISION UINT32_C(1)` in the same position. The Core header stays untouched at 7.

**Status enum style — zero-valued success first, no explicit discriminants** (lines 53-56):
```c
typedef enum db_status {
    DB_OK = 0, DB_INVALID_ARGUMENT, DB_UNSUPPORTED, DB_RESOURCE_EXHAUSTED,
    DB_LIMIT_EXCEEDED, DB_NO_OUTPUT
} db_status;
```
Mirror for `dbelf_status` (`DBELF_OK = 0, DBELF_INVALID_ARGUMENT, DBELF_REFUSED, DBELF_CAPACITY`). The 25-member `dbelf_reason` follows the same no-explicit-values style, but each row is derived mechanically by the provenance suite — never hand-pinned.

**Struct and contract-comment style** (lines 63-71 and 111-125):
```c
typedef struct db_profile {
    const char *id;
    ...
    uint32_t ram_base, ram_size, entry, stack, mailbox, max_budget;
    uint32_t initial_gpr[16];
    uint32_t little_endian;
    uint32_t vram_base, vram_size, image_max, initial_t;
} db_profile;
```
```c
/* Experimental source API; no stable ABI. Host serializes calls per instance.
 * Valid, aligned native pointers and disjoint argument/output/instance spans are
 * caller preconditions. The API is not a process sandbox. */
/* Failure leaves metadata unchanged. Strings are immutable library-lifetime data. */
```
Use the same compact multi-field declaration and the same "failure leaves X unchanged / caller preconditions" comment idiom on `dbelf_flatten`, `dbelf_image.reason` and `reason_file_offset`.

**Public-text guard (apply to every new public comment):** `tests/test_evidence_contract.py:41-48` rejects requirement ids, `criterion`, `addendum`, planning-directory paths and home paths in public files. The header's comments must describe behavior only.

---

### `loader/dreamblast_elf.c` (service, transform)

**Analogs:** `src/dreamblast.c` (validation ordering, single mutation site), `src/db_cpu.c` (explicit LE reads), `src/db_holly.c` (const tables, overflow-guarded arithmetic), `src/db_internal.h` (difference-form containment).

**Explicit little-endian reads, no struct casts** — `src/db_cpu.c:13-19`:
```c
static uint16_t guest_fetch(const db_machine *machine, uint32_t pc) {
    ...
    return (uint16_t)((uint16_t)ram[offset] | ((uint16_t)ram[offset + 1U] << 8U));
}
```
Extend to `le16`/`le32` helpers exactly as in RESEARCH "Pattern 2". Never cast a header byte pointer to a struct.

**Difference-form containment** — `src/db_internal.h:138-145` (the pattern to re-implement locally, since the loader must not include `db_internal.h`):
```c
static inline int span_contains(uint32_t address, size_t length, uint32_t base,
                         uint32_t span_size) {
    if (address < base) return 0;
    const uint64_t offset = (uint64_t)address - (uint64_t)base;
    const uint64_t requested = (uint64_t)length;
    if ((size_t)requested != length || offset > (uint64_t)span_size) return 0;
    return requested <= (uint64_t)span_size - offset;
}
```
The loader's program-header, file-bounds, RAM-window and span checks use this ordering: prove the minuend is at least the subtrahend, then compare a difference. No `a + b <= limit`.

**Overflow-guarded arithmetic and const tables** — `src/db_holly.c:14-27`:
```c
static const uint32_t holly_words[9] = {
    UINT32_C(0xa05f6900), ...
};

/* Event time of a pixel index; UINT64_MAX when the arithmetic would pass 64 bits (the event is then disarmed). */
static uint64_t spg_time(uint64_t anchor, uint64_t pixels) {
    if (pixels > (UINT64_MAX - 26U) / 200U) return UINT64_MAX;
    ...
}
```
Use `static const` tables for the reason-name strings and field offsets, and guard every multiply/add that can pass 64 bits.

**Validation-before-mutation, refusal preserves state** — `src/dreamblast.c:358-376`:
```c
db_status db_load(db_machine *machine, const uint8_t *bytes, size_t length,
                  uint32_t address, uint32_t entry) {
    if (machine == NULL || bytes == NULL || length == 0U || (length & 1U) != 0U ||
        (address & 1U) != 0U || (entry & 1U) != 0U || length > image_capacity(machine) ||
        !span_contains(address, length, ram_base(machine), ram_size(machine)) ||
        entry < address || (uint64_t)(entry - address) >= (uint64_t)length)
        return DB_INVALID_ARGUMENT;

    initialize(machine);
    memcpy(ram_bytes(machine) + (size_t)(address - ram_base(machine)), bytes, length);
    ...
}
```
The loader is stricter: build the whole plan and validate every segment before the first write to `out` (plan-then-commit). `db_load` itself is not modified in Phase 25 except through its tests; it already re-validates the span and preserves state on refusal.

**Boundary of the module:** `src/dreamblast.c` is Core; `loader/*.c` must never include `db_internal.h` or appear in `core_source_paths()`. The loader takes `dbelf_limits`, not `db_machine`.

---

### `tests/elf_loader_cases.h` (fixture header, transform)

**Analog:** `tests/fixtures/sh4/float_sweep.inc`

**Included table header with a count macro** (lines 1-13):
```c
/* Generated by tools/float_sweep.py; regenerate rather than edit. */
/* Row: form, rounding mode, a, b, c, expected result bits, expected T. */
#define FLOAT_SWEEP_FORM_FDIV 1
...
#define FLOAT_SWEEP_COUNT 3802
static const unsigned long float_sweep_table[FLOAT_SWEEP_COUNT][7] = {
```
`elf_loader_cases.h` is the same shape: one include guard, `#define` row counts, `static const` row/sweep tables with per-row id comments. Differences: the ELF bytes are synthesized at test time from project-original bytes (no generator script and no committed binary), and the tables carry the expected `dbelf_reason` and `reason_file_offset` per row. Keep it test-only and outside the counted tree (only `loader/*.h` + `loader/*.c` count).

**Mutation-by-byte-copy pattern:** rows that mutate a valid image at test time follow the same idea as `float_sweep.inc`'s row table — one row names the byte offset, replacement byte and expected outcome. No PRNG, no binary fixture.

---

### `tests/test_elf_loader_state.c` (C suite, request-response/table-driven)

**Analog:** `tests/test_paced_state.c`

**Includes, CHECK macro and group state** (lines 18-37):
```c
#include "dreamblast/dreamblast.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))

static const char *current_group = "none";
static unsigned checks;

/* Every CHECK that passes is counted; a group prints the count on its GROUP line. */
#define CHECK(condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "FAIL group=%s %s:%d: %s\n", current_group, __FILE__, __LINE__, #condition); \
        return 1; \
    } \
    ++checks; \
} while (0)
```
This exact `CHECK` macro produces the `FAIL group=<g>` first line that `mutation_lane.py:judge` matches. For Phase 25, the suite must also print ` case=<id> ` on a row failure (the lane's optional fifth row element). Keep `__FILE__` so the lane can strip the scratch prefix (`mutation_lane.py:109`).

**Table row + named row failure** (lines 502-520):
```c
static int group_neighbours(void) {
    ...
    for (size_t i = 0U; i < ARRAY_COUNT(suite_paced_anchor_rows) && failed == 0; ++i)
        failed = run_anchor(machine, &suite_paced_anchor_rows[i]);
    ...
        if (failed != 0) (void)fprintf(stderr, "FAIL group=%s row=%s\n", current_group, suite_paced_refused_rows[i].name);
```
The ELF state suite carries 36 rows (26 refusal + 10 positive) and 3 sweeps; each row names its expected `dbelf_reason` and `reason_file_offset`, and each refusal row canaries `out` with `0xA5` and asserts it is unchanged.

**Group dispatch and PASS line** (lines 612-644):
```c
static const struct {
    const char *name;
    int (*run)(void);
} groups[] = {
    {"literals", group_literals}, {"neighbours", group_neighbours}, ...
};

int main(int argc, char **argv) {
    const char *only = NULL;
    if (argc == 3 && strcmp(argv[1], "--group") == 0) {
        only = argv[2];
    } else if (argc != 1) { ... return 2; }
    ...
        (void)printf("GROUP %s pass checks=%u\n", groups[i].name, checks);
    ...
    if (only == NULL)
        (void)puts("PASS: paced_state ...");
    return 0;
```
Copy the `--group NAME` / `GROUP ... pass checks=N` / single `PASS: elf_loader_state ...` shape. The suite is registered portable and linked against `dreamblast_elf` and `dreamblast_core` (the Core-dependent `db_load`/`db_reset` positive rows live here).

**Core-dependent rows:** `db_load` re-validation (ELF-06) uses `db_create(DB_PROGRAM_PROFILE_ID, ...)`, a small flat image, `db_load`, `db_reset` replay and a tampered-image refusal, mirroring `test_paced_state.c`'s `load_words` + `stable_refusal` helpers. Keep the BSS span under the current 64 KiB profile cap in these rows; the 128 KiB span row uses caller-supplied `dbelf_limits`.

---

### `tests/elf_loader_mutant_harness.c` (harness, request-response)

**Analog:** `tests/dormant_runner.c` (minimal, public-API-only runner; no oracle in the harness)

**Shape** (lines 1-16, 40-44):
```c
/* Public-API-only state recorder for dormant-equivalence regression evidence. ...
 * The recorded output is compared by tests/test_dormant_equivalence.py; this program holds no oracle. */
#include "dreamblast/dreamblast.h"
...
static int fail(const char *message) {
    (void)fprintf(stderr, "dormant-runner: %s\n", message);
    return 1;
}
```
The loader harness is smaller: include `dreamblast_elf.h`, build one synthesized case in memory, call `dbelf_flatten`, and print `FAIL group=<g> case=<id> <detail>` on a wrong result. It holds no expected-value oracle of its own; the mutant table names the group and case. It links `loader/*.c` only — no Core, no sanitizer, compiled with plain `cc -O1` (RESEARCH Pitfall 9).

---

### `tests/test_elf_loader_metadata.py` (provenance, transform/validate)

**Analog:** `tests/test_system_metadata.py`

**Docstring, assert-enabled guard, bounded reads, strict JSON** (lines 1-28, 31-48):
```python
"""Admit the Phase 12 system-state evidence (stdlib only, run as python3 -I with asserts on).
...
Semantic truth stays in the C suite; this file only admits what the suite and consumer execute."""
...
if not __debug__:
    raise RuntimeError('Assertions must be enabled')
ROOT = Path(__file__).resolve().parent.parent
FIXTURES = ROOT / 'tests/fixtures/sh4'
...
def bounded(path, maximum):
    with open(path, 'rb') as stream:
        data = stream.read(maximum + 1)
    assert len(data) <= maximum, 'input over its byte bound: ' + str(path)
    return data

def strict_json(data):
    def pairs(items):
        result = {}
        for key, value in items:
            assert key not in result, 'duplicate JSON key: ' + key
            result[key] = value
        return result
    def constant(_):
        raise AssertionError('non-finite JSON number')
    return json.loads(data.decode('utf-8'), object_pairs_hook=pairs, parse_constant=constant)
```
Use the same `--group provenance` CLI, `bounded()` reads and `strict_json()`.

**Derived counts + counted controls + PASS line** (lines 301-370):
```python
def provenance():
    context = load_context()
    record = strict_json(bounded(FIXTURES / 'system.json', 262144))
    stats = admit(record, context)
    print('ADMITTED system fixture: ...')

    controls = 0
    def fresh():
        return copy.deepcopy(record), {key: copy.deepcopy(value) for key, value in context.items()}

    rec, ctx = fresh()
    rec['sources']['shared_arrays'][0]['suite_sha256'] = '0' * 64
    controls += expect_rejected('digest', 'digest: ', rec, ctx)
    ...
    assert controls == EXPECTED_CONTROLS, 'ran %d mutation controls, expected %d' % (controls, EXPECTED_CONTROLS)
    print('PASS: system_provenance admitted the system fixture; %d mutation controls executed and rejected' % controls)
```
The loader provenance suite derives the 25 enum members, 26 refusal rows and 10 positive rows from the header/table text (regex over `loader/dreamblast_elf.h` and `tests/elf_loader_cases.h`) rather than pinning them by hand, asserts 14 mutants match the fixture table, scans tracked files for committed ELF/binary content, and scans `loader/*.c` for allocation/I/O/mutable globals while allowing `static const` tables and `memset` (RESEARCH A11). `EXPECTED_CONTROLS` must be a counted constant.

---

### `tests/test_loader_bound.py` (bound, file-I/O + transform)

**Analog:** `tests/test_core_bound.py` — this is the closest match in the repository; mirror its structure closely.

**Constants, table asserts, copied-limit guard** (lines 32-68):
```python
ROOT = Path(__file__).resolve().parent.parent
STOP = 3150
WARN = 2835
...
# The existing hard limit owned by tools/linux_portable.py (CORE_LIMIT); copied here, never imported or changed.
HARD_LIMIT = 3150
LIMITS24 = {'p24-gate': 3060, 'p24-freeze': HARD_LIMIT, 'p24-final': HARD_LIMIT}
assert LIMITS24 == {'p24-gate': 3060, 'p24-freeze': 3150, 'p24-final': 3150}
LIMITS.update(LIMITS24)
DOCS = 'docs/verification.md'
HEADER = 'include/dreamblast/dreamblast.h'
READ_BOUND = 1048576
SENTENCE = re.compile(r'The Core holds ([0-9,]+) lines in src and include against a stop of ([0-9,]+) and a warning at ([0-9,]+); '
                      r'the public API revision is ([0-9]+)\.')
```
For Phase 25: `STOP = 350`, `WARN = 315`, stages `p25-gate`, `p25-tracer`, `p25-final`. The record line carries both totals:
```
LINE CHECK p25-gate: WITHIN loader=210 limit=350 core=3003 core_limit=3500
```
The Core total is read live (never predicted) so the record shows the split, not a saving.

**Live measurement** (lines 89-97):
```python
def measure():
    # git lists the tracked files relative to the working directory, and ctest runs from the build directory
    os.chdir(ROOT)
    module = runpy.run_path(str(ROOT / 'tools/linux_portable.py'))
    check_limit_copies(module['CORE_LIMIT'], (STOP, HARD_LIMIT))
    total = module['tracked_core_lines']()[0]
    if total <= 0:
        raise BoundError('measured no Core lines: the tracked file list is empty')
    return total
```
Replace the loader measurement with `git ls-files -z -- loader`, count newlines with the Core rule (`data.count(b'\n') + int(bool(data) and not data.endswith(b'\n'))`, `tools/linux_portable.py:214-228`), refuse symlinks/non-regular files, and keep a **read-only** import of `tools/linux_portable.py` for the side-by-side Core total. Do not add `loader` to `tracked_core_lines()` or `core-inputs.txt`.

**Record checking and controls** (lines 131-148, 173-179):
```python
def check_record(text, stage, live_total=None):
    if stage not in LIMITS:
        raise BoundError('unknown stage ' + stage)
    found = line_pattern(stage).findall(text)
    if len(found) == 0:
        raise BoundError('no line for stage ' + stage)
    ...
    if live_total is not None and total != live_total:
        raise BoundError('stale total %d, measured %d' % (total, live_total))

def expect_failure(label, call, reason):
    try:
        call()
    except BoundError as error:
        assert reason in str(error), (label, str(error))
        return
    raise AssertionError('control accepted: ' + label)
```
Required controls (RESEARCH decision): no-overlap (loader and Core trees are disjoint), no-smuggling (no `loader` path in `core-inputs.txt`/`core_source_paths()`), no-dodge (the public loader sentence states the live loader total, stop 350 and warning 315), no-stale-record (`--live` total equality). Add one `expect_failure` per control.

**CLI** (lines 294-327):
```python
parser.add_argument('--record')
parser.add_argument('--stage')
parser.add_argument('--live', action='store_true')
...
    print('PASS: core_bound lines=%d stop=%d warn=%d' % (total, STOP22, WARN22))
...
except BoundError as error:
    print('FAIL: core_bound: ' + str(error))
    sys.exit(1)
```
Use `PASS: loader_bound ...` / `FAIL: loader_bound: ...` and the same `--record FILE --stage NAME [--live]` mode.

---

### `tests/test_elf_mutation_lane.py` (mutation lane, batch/process orchestration)

**Analog:** `tests/test_holly_mutation_lane.py` + `tests/mutation_lane.py`

**Reuse verbatim from `tests/mutation_lane.py`:**
- `bounded`, `read_text`, `absolute`, `module` (lines 23-43)
- `make_tree`, `apply_mutation`, `judge`, `run_mutant` (lines 69-117) — `judge` already enforces exit status 1 + first stderr line `FAIL group=<g>` and optional ` case=<id> ` (lines 101-109).
- `CC_FLAGS = ['-std=c17', '-O1', '-Wall', '-Wextra', '-Wpedantic']` (line 16) — plain `-O1`, no sanitizers.

**Adapt — do not copy — the Core loader:** `load_core` reads `src/db_internal.h` and asserts the header is not passed as a source (`mutation_lane.py:46-52`). The loader lane must replace this with a loader-only loader:
```python
def load_loader(loader_dir):
    names = sorted(path.name for path in loader_dir.glob('*') if path.suffix in ('.c', '.h'))
    return {name: read_text(loader_dir / name, lane.SUITE_BOUND) for name in names}
```
and `compile_and_run` must compile `loader/*.c` + `tests/elf_loader_mutant_harness.c`, not `src/*.c` (`mutation_lane.py:55-66` hard-codes `directory/'src'`; the loader lane needs a `loader/` tree instead). This is RESEARCH Pitfall 9: no Core sources, no sanitizers.

**Table and counts** (lines 29-46, 63-77):
```python
SUITE_NAME = 'tests/test_holly_state.c'
MUTANTS = 'tests/fixtures/sh4/holly_mutants.json'
EXPECTED_SELF_CONTROLS = 8
EXPECTED_MUTANTS = 45
EXPECTED_PENDING = 0
EXPECTED_DROPPED = 0
...
def table_rows(only):
    data = json.loads((ROOT / MUTANTS).read_text(encoding='utf-8'))
    rows = [row for row in data['rows'] if row['status'] == 'existing-code']
    ...
    return [(row['id'], row['anchor'], row['replacement'], row['group'], row['case'], row['file']) for row in rows]
```
Phase 25: `EXPECTED_MUTANTS = 14`, one row per named arithmetic/policy rule; each row's `file` is `loader/dreamblast_elf.c`. Assert every anchor occurs exactly once before running (lines 116-118).

**Baseline, pool, per-mutant output, self-controls** (lines 97-201):
```python
tree = lane.make_tree(parent, core, suite, SUITE_NAME)
built, ran = lane.compile_and_run(recorder, cc, includes, tree, [], SUITE_NAME)
assert built.returncode == 0, 'baseline did not compile: ' + built.stderr[-400:]
assert built.stderr.strip() == '', 'baseline compiled with a warning: ' + built.stderr[-400:]
assert ran.returncode == 0 and 'PASS: holly_state' in ran.stdout, 'baseline suite failed: ' + ran.stderr[-400:]
print('BASELINE unmutated copy passes every holly_state group')
...
with concurrent.futures.ThreadPoolExecutor(max_workers=args.workers) as pool:
    outcomes = list(pool.map(mutant, rows))
...
print('MUTANT %s %s by group %s case %s' % (row[0], outcome, row[3], row[4]))
print('FIRST-FAILURE %s %s' % (row[0], first))
...
print('PASS: holly_mutation_lane baseline=pass killed=%d/%d self-controls=%d/%d' % (...))
```
Keep the eight self-control kinds (zero-match, two-match, unchanged, comment-only, wrong-literal, wrong-group, wrong-case, isolation) and the `--only` / `--workers` / `--cc` options (lines 204-213), with `--loader` replacing `--core`/`--include`/`--generated`.

---

### `tests/fixtures/sh4/elf_mutants.json` (fixture, config)

**Analog:** `tests/fixtures/sh4/holly_mutants.json`

**Schema and row fields** (lines 1-20):
```json
{
  "schema": 1,
  "note": "Named mutants of the Core that the test groups must kill: exact-once anchors for code that exists, pending rows for code that later work adds, and the excluded equivalents with their reasons. A repinned entry is append-only.",
  "rows": [
    {
      "id": "vblank-bits-swapped",
      "file": "src/db_holly.c",
      "anchor": "h->ist |= UINT32_C(8) << i;",
      "replacement": "h->ist |= UINT32_C(16) >> i;",
      "group": "bits",
      "case": "pair-a",
      "status": "existing-code",
      "lands_with": null,
      "non_equivalence": "Event 0 latches status bit 4 and event 1 bit 3 instead of the reverse; ...",
      "repinned": []
    },
```
For Phase 25 use the same keys with `file: "loader/dreamblast_elf.c"`, `status: "existing-code"`, a `non_equivalence` sentence naming the exact refusal reason the mutant must stop producing, and `repinned: []`. 14 rows; the provenance suite lints the fields and the lane asserts the counts.

---

### `CMakeLists.txt` (build config, config)

**Analog:** the file's own Core target and test registration.

**Strict function and library target** (lines 16-24, 45-49):
```cmake
function(db_strict target)
  set_target_properties(${target} PROPERTIES C_STANDARD 17 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
  if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
  ...
endfunction()
...
add_library(dreamblast_core STATIC ${DREAMBLAST_CORE_SOURCES})
target_include_directories(dreamblast_core PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
set_target_properties(dreamblast_core PROPERTIES EXPORT_NAME Core)
add_library(Dreamblast::Core ALIAS dreamblast_core)
db_strict(dreamblast_core)
```
Add `dreamblast_elf` beside it:
```cmake
add_library(dreamblast_elf STATIC loader/dreamblast_elf.c)
target_include_directories(dreamblast_elf PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/loader>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/dreamblast>)
set_target_properties(dreamblast_elf PROPERTIES EXPORT_NAME elf)
add_library(Dreamblast::elf ALIAS dreamblast_elf)
db_strict(dreamblast_elf)
```

**Install and export** (lines 354-357):
```cmake
install(TARGETS dreamblast_core EXPORT DreamblastTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/dreamblast DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT DreamblastTargets NAMESPACE Dreamblast:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Dreamblast)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/package/$<CONFIG>/DreamblastConfig.cmake" "${CMAKE_CURRENT_BINARY_DIR}/DreamblastConfigVersion.cmake" DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Dreamblast)
```
Change the first line to `install(TARGETS dreamblast_core dreamblast_elf EXPORT DreamblastTargets ...)` and add `install(FILES loader/dreamblast_elf.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/dreamblast)`.

**Test registration** (C executable lines 118-122; Python lines 238-239; lane lines 202-203):
```cmake
add_executable(db-system-state tests/test_system_state.c)
target_link_libraries(db-system-state PRIVATE dreamblast_core)
db_strict(db-system-state)
add_test(NAME system_state COMMAND db-system-state)
set_tests_properties(system_state PROPERTIES TIMEOUT 30)
...
add_test(NAME core_bound COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_core_bound.py)
set_tests_properties(core_bound PROPERTIES TIMEOUT 30)
...
add_test(NAME holly_mutation_lane COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_holly_mutation_lane.py --cc "${CMAKE_C_COMPILER}" --include "${CMAKE_CURRENT_SOURCE_DIR}/include" --generated "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>" --suite "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_holly_state.c" --core ${_db_core_paths})
set_tests_properties(holly_mutation_lane PROPERTIES TIMEOUT 60 RUN_SERIAL TRUE)
```
Add the four Phase 25 suites as `elf_loader_state` (C executable linked `dreamblast_elf dreamblast_core`), `elf_loader_provenance`, `elf_loader_bound`, `elf_mutation_lane` (TIMEOUT 120, `RUN_SERIAL TRUE`), following the research snippets. Register them inside `if(BUILD_TESTING)` and outside the `DREAMBLAST_TIER STREQUAL "full"` block (all four are portable).

**Identity boundary** (lines 320-324): `_db_identity_sources` / `_db_identity_inputs` stay Core-only. Do not add `loader/` to `core-inputs.txt`.

---

### `tests/required-suites.json` (config, config)

**Analog:** its own schema-2 document.

Current document is one line per key with `schema`, `required`, `portable`, `local_toolchain`. Add the four names to both `required` and `portable` (not `local_toolchain`):
```
"elf_loader_state", "elf_loader_provenance", "elf_loader_bound", "elf_mutation_lane"
```
Portable count becomes 56; required/full becomes 77. `elf_consumer_contract` is Phase 26 (78 = 56 + 22).

---

### `tests/test_scene_qualification.py` (inventory gate, validate)

**Analog:** its own `expected_*` sets and counted asserts (lines 288-333).

**Sets and counts** (lines 308-329):
```python
expected_portable = {
    "guest_semantics", ...
    "linux_portable_contract", "throughput_contract", "holly_provenance", "holly_state", "holly_state_probe", "holly_mutation_lane", "outside_video_model",
}
...
self.assertEqual(set(required), expected)
self.assertEqual(len(required), len(expected), "required CTest inventory must be unique")
self.assertEqual(len(expected_portable), 52)
self.assertEqual(len(expected_local), 21)
self.assertFalse(expected_portable & expected_local, "the tiers must be disjoint")
self.assertEqual(expected_portable | expected_local, expected, "the tiers must cover the full inventory")
...
self.assertEqual(set(policy["portable"]), expected_portable)
self.assertEqual(set(policy["local_toolchain"]), expected_local)
```
Add the four names to `expected` and `expected_portable` and change `52` to `56`; leave `21` and `expected_local` unchanged. The `required` set at lines ~280-299 must gain the same four names.

---

### `tests/required-controls.json` (control ledger, config)

**Analog:** its own `tier_contract` entry (line 626):
```json
{"suite": "tier_contract", "tiers": ["portable", "full"], "line": "PASS: tier_contract portable=52 local_toolchain=21 controls=31/31 rejected configure=portable:52 full:73"},
```
Change to `portable=56 ... configure=portable:56 full:77` (confirm the control count with a real `tier_contract` run before pinning). Then append a `LEDGER_PINS` element in `tools/verification.py` for the new ledger bytes.

---

### `tools/verification.py` (ledger pin, transform)

**Analog:** its own `core_source_paths` and `LEDGER_PINS`.

**Keep the Core list Core-only** (lines 60-67):
```python
def core_source_paths(source_root):
    """The one derived Core source set: public header, every C source and header under src/, build recipe, package config.
    ...
    sources = sorted(path.relative_to(root).as_posix() for path in (root / "src").iterdir()
        if path.is_file() and path.suffix in (".c", ".h"))
    return ["include/dreamblast/dreamblast.h"] + sources + ["CMakeLists.txt", "cmake/DreamblastConfig.cmake.in"]
```
No loader edit here. `test_measure.py` compares this list with `core-inputs.txt`.

**Append-only pin** (lines 584-597):
```python
# Each element is (SHA-256 hex of the raw ledger bytes, entry count, reason), in append order. The last element is the one
# enforced. An earlier element is history: never edit, reorder or remove one, and append a new element in the same commit
# that changes any ledger entry.
LEDGER_PINS = (
    ...
    ('85d3ec2cd187d17c94f8de3ecafb75225c18cc1d2bf522fc47f33d640210e3ba', 631,
     'added the outside video model and image run lines, the thirteen outside mutant lines and moved the Holly lane and tier results'),
)
```
Append one tuple whose digest is the SHA-256 of the new `tests/required-controls.json` bytes and whose count is the new entry count; the reason names the loader suites.

---

### `docs/verification.md` (docs)

**Analog:** its own inventory sentence (line 559):
```
The current required inventory contains 73 suites: 52 portable and 21 local-toolchain.
```
Update to `77 suites: 56 portable and 21 local-toolchain.` `tests/test_evidence_contract.py:39` pins the regex and compares it with `tests/required-suites.json`.

---

### `docs/compiled-guest.md` (docs)

**Analog:** its own ELF paragraph (line 55):
```
for audit, never passed to a general guest ELF loader. The runtime image is a
172-byte flat binary; ...
```
Phase 25 corrects the now-false sentence and adds a "Bounded ELF32 loader" section with one sentence stating the loader total in `loader`, the stop of 350, the warning at 315 and `DBELF_API_REVISION 1`. Pin the sentence in `tests/test_loader_bound.py` (the no-dodge control). Keep requirement ids and planning vocabulary out of this public file.

---

## Shared Patterns

### Public header contract
**Source:** `include/dreamblast/dreamblast.h:1-7, 38, 53-71, 111-125`
**Apply to:** `loader/dreamblast_elf.h`
Guard + `<stddef.h>`/`<stdint.h>` + `extern "C"`, revision macro at the top, zero-valued success enum, compact multi-field structs, and "failure leaves X unchanged / caller preconditions" comments. `DB_API_REVISION` stays 7; `DBELF_API_REVISION` is 1.

### Difference-form bounds arithmetic
**Source:** `src/db_internal.h:138-145`, `src/db_holly.c:22-27`, `src/dreamblast.c:358-364`
**Apply to:** every check in `loader/dreamblast_elf.c` and the arithmetic mutants
Prove the minuend is at least the subtrahend, then compare a `uint64_t` difference. Guard every multiply/add against overflow. Never `a + b <= limit`, never 32-bit sums.

### Plan-then-commit
**Source:** `src/dreamblast.c:358-376` (validate everything before `initialize`/`memcpy`)
**Apply to:** `dbelf_flatten` and every refusal row
Build the full plan, validate every segment, check `out_capacity`, then write. A refusal leaves `out` and the machine byte-identical; canary `out` with `0xA5`.

### Test row / CHECK / group dispatch
**Source:** `tests/test_paced_state.c:18-37, 502-520, 612-644`
**Apply to:** `tests/test_elf_loader_state.c` and `tests/elf_loader_mutant_harness.c`
`CHECK` prints `FAIL group=<g> <file>:<line>`; row failures add `row=<name>`; `--group NAME`; `GROUP ... pass checks=N`; one final `PASS: <suite> ...`.

### Bounded reads and strict JSON
**Source:** `tests/test_core_bound.py:100-104`, `tests/test_system_metadata.py:31-48`
**Apply to:** `test_elf_loader_metadata.py`, `test_loader_bound.py`, `test_elf_mutation_lane.py`
Every file read is bounded; every JSON parse refuses duplicate keys and non-finite numbers; assert-enabled guard (`if not __debug__: raise`).

### Exact-once mutation
**Source:** `tests/mutation_lane.py:16, 69-117`
**Apply to:** `test_elf_mutation_lane.py`
`apply_mutation` asserts the anchor matches exactly once and the edit changes text; `judge` kills only on exit 1 + `FAIL group=<g>` (+ optional ` case=<id> `); plain `cc -O1` with `-Wall -Wextra -Wpedantic`; scratch tree only.

### Suite-inventory edit (six coordinated edits)
**Sources:** `CMakeLists.txt:118-122, 238-239`; `tests/required-suites.json`; `tests/test_scene_qualification.py:308-329`; `tests/required-controls.json:626`; `tools/verification.py:584-597`; `docs/verification.md:559`
**Apply to:** the same commit that registers the four suites
1. `CMakeLists.txt` `add_test` + `set_tests_properties`.
2. `tests/required-suites.json` `required` + `portable`.
3. `tests/test_scene_qualification.py` expected sets and `52` → `56`.
4. `tests/required-controls.json` `tier_contract` line (`portable=56 ... full=77`).
5. `tools/verification.py` append one `LEDGER_PINS` element.
6. `docs/verification.md` inventory sentence (`77 suites: 56 portable and 21 local-toolchain`).
Missing any one fails `tier_contract`, `evidence_contract` or `validate_ledger_pin`.

### Loader stays outside the Core identity
**Sources:** `tools/linux_portable.py:214-228` (`git ls-files -- src include`), `tools/verification.py:60-67`, `CMakeLists.txt:320-324`, `tests/test_measure.py`
**Apply to:** all loader work
`tracked_core_lines()` and `core_source_paths()` remain Core-only. The loader has its own counted tree (`git ls-files loader`) and its own record; `test_measure.py` must keep passing unchanged.

### Public-text guard
**Source:** `tests/test_evidence_contract.py:39-48`
**Apply to:** `loader/*`, `tests/*`, `docs/*`, `CMakeLists.txt`
Public files must not contain requirement ids (`[A-Z]{2,8}-[0-9]{2}`), `criterion`, `addendum`, `.planning` paths or home paths. Keep all such vocabulary in `.planning` only.

---

## No Analog Found

| File | Role | Data Flow | Reason |
|------|------|-----------|--------|
| (sub-pattern) `test_elf_loader_metadata.py` no-binary / no-allocation scans | test (provenance) | transform | No existing suite scans tracked sources for allocation, I/O or committed binaries. Use RESEARCH A11: allow `static const` tables and `<string.h>` `memset`; scan `git ls-files loader` and reject ELF magic / non-text fixtures. |
| (sub-pattern) `loader/dreamblast_elf.c` plan-then-commit | service | transform | No existing pure plan-then-commit parser in the repository. Use the RESEARCH "Pattern 1" plan struct and `db_load`'s validate-before-mutate ordering as the nearest shape. |
| (sub-pattern) `elf_loader_mutant_harness.c` loader-only compile | test harness | request-response | `mutation_lane.compile_and_run` is hard-coded to a `src/` tree and Core header. The loader lane must supply a `loader/` tree and loader-only compile; there is no existing example. |

The `elf_consumer_contract` suite and any installed/relocated consumer are Phase 26 and are intentionally absent here.

---

## Metadata

**Analog search scope:** `src/`, `include/`, `tests/`, `tools/`, `docs/`, `CMakeLists.txt`
**Files scanned:** 21 tracked files read directly; tracked status verified with `git ls-files` for every analog path
**Pattern extraction date:** 2026-12-09
