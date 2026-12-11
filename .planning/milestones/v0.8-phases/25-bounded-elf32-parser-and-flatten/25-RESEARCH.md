# Phase 25: Bounded ELF32 Parser and Flatten - Research

**Researched:** 2026-12-09
**Domain:** Untrusted-input ELF32 parsing, deterministic flattening, separate-tree line bound, mutant-lane verification
**Confidence:** HIGH for repo mechanics and API placement; MEDIUM for line/cost estimates; MEDIUM for external precedents (cited from project reports, not re-fetched)

<user_constraints>
## User Constraints (from CONTEXT.md)

### Locked Decisions

#### Loader API and packaging
- Call shape is `dbelf_flatten(elf, len, limits, out, out_capacity, info)` returning `dbelf_status`, with a separate stable `dbelf_reason` in `info` and `dbelf_reason_name()` for text — **Reversibility:** costly — the signature, status enum and reason out-parameter are the installed SDK contract that Phase 26 consumers and any later LibFuturo adapter call.
- Separate `loader/dreamblast_elf.h`, installed and relocated as `dreamblast::elf`, with its own `DBELF_API_REVISION 1`; the Core public header stays untouched — **Reversibility:** costly — the installed target name, header path and revision are packaging contracts; moving them later breaks consumers and the consumer lane.
- `dbelf_limits {ram_base, ram_size, image_max}` is taken from `db_profile`; the loader itself requires the window inside P1 and refuses segments overlapping `[ram_base, ram_base+0x4000)` — **Reversibility:** costly — callers and Phase 26 profiles are written against this struct and rule.

#### Refusal reason vocabulary
- The reason enum has 25 stable members: NONE, TOO_SMALL, TOO_LARGE, BAD_MAGIC, BAD_CLASS, BAD_ENDIAN, BAD_TYPE, BAD_MACHINE, BAD_VERSION, BAD_EHSIZE, BAD_PHENTSIZE, BAD_PHNUM, UNSUPPORTED_FLAGS, BAD_PHDR_TABLE, UNSUPPORTED_SEGMENT, SEGMENT_FILE_BOUNDS, FILESZ_GT_MEMSZ, OUTSIDE_RAM, RESERVED_REGION, SEGMENT_OVERLAP, SPAN_TOO_LARGE, ODD_ADDRESS_OR_LENGTH, ENTRY_OUTSIDE, NO_LOAD_SEGMENT, VADDR_PADDR_MISMATCH; refusal rows are derived from the enum, never hand-pinned — **Reversibility:** costly — the names are printed by consumers, pinned by suites and referenced by the Phase 26 stub ledger and Phase 27 exact-artifact record.
- `dbelf_reason_name` returns the lowercase snake_case suffix (for example `bad_magic`); `reason_file_offset` is the byte offset of the offending field or program-header record, or `elf_length` when the fault is "too short" — **Reversibility:** costly — the string form and offset meaning are part of the public refusal contract.

#### Verification inventory and loader bound
- Five suites: `elf_loader_state` (portable), `elf_loader_provenance` (portable), `elf_loader_bound` (portable), `elf_mutation_lane` (portable), `elf_consumer_contract` (local); inventory 78 = 56 + 22 — **Reversibility:** costly — the names, tier split and inventory arithmetic are pinned across CMakeLists, required-suites.json, the qualification sets, the tier-contract ledger and public docs.
- Counted tree is tracked `loader/*.h` plus `loader/*.c` with the Core newline rule; stop 350, warn 315; stages `p25-gate`, `p25-tracer`, `p25-final` print `LINE CHECK`, with no-overlap, no-smuggling, no-dodge and no-stale-record controls — **Reversibility:** costly — the recorded stages and counted tree define the milestone's bound claim and its anti-metric-game controls.
- Corpus counts are 36 rows (26 refusal + 10 positive), 3 sweeps and 14 mutants, all derived mechanically from the enum and tables and pinned — **Reversibility:** costly — the counts are recorded in the exact-artifact evidence and changing them changes the qualification claim.

#### Decided autonomously
- [Acceptance] Q: "e_flags policy" → Selected: "Accept machine class (e_flags & 0x1f) in {9, 0xc, 0x10, 0x11, 0x12}; refuse PIC (0x100) and FDPIC (0x8000); record the observed value" — one constant and one provenance row
- [Address model] Q: "Segment address rule" → Selected: "Require p_vaddr == p_paddr, even, inside P1; refuse P2, physical, P4 and BIOS" — loader-local predicate; adding a form later is additive
- [Segments] Q: "Alignment and odd sizes" → Selected: "p_align 0, 1 or power-of-two only, no padding; even starts and entry; odd p_filesz accepted with one pad byte" — loader-local check
- [Segments] Q: "Zero-size and overlap" → Selected: "Ignore zero-memsz segments unless sole PT_LOAD; refuse overlap on [vaddr, vaddr+memsz) including BSS tails; adjacency passes" — loader-local check
- [Entry] Q: "Entry rule" → Selected: "Even, inside a PT_LOAD with PF_X and p_filesz > 0, inside file bytes not BSS" — loader-local check
- [Arithmetic] Q: "Span cap" → Selected: "max_end - min_start in uint64_t against the cap before any zero-fill; input length cap checked first" — loader-local check
- [Limits] Q: "Reserved region" → Selected: "Refuse segments overlapping [ram_base, ram_base + 0x4000)" — loader-local rule tied to the limits window
- [Parsing] Q: "Section headers" → Selected: "Never read e_shoff, e_shnum, e_shentsize or e_shstrndx; stripped files must load" — removing a read later is local
- [Fixtures] Q: "Fixture posture" → Selected: "Synthesize the valid ELF in-suite from project-original bytes; malformed fixtures by byte mutation at test time; commit no ELF or binary" — test-only change
- [Sweeps] Q: "Sweep shapes" → Selected: "Truncation sweep split into refusal prefixes and valid trailing-truncation prefixes; fixed header-byte (156) and phdr-byte (96) tables, no PRNG" — test-only change
- [Budget] Q: "Sanitizer posture" → Selected: "Measure the addition at p25-gate; keep 180 s if it fits the headroom, otherwise stop and present the measured cost before any bound change; never widen after a timeout" — policy recorded, not a code change

### Claude's Discretion
- Internal helper layout, field-offset table structure, test-module structure and the split of C versus Python test code are Claude's discretion within the accepted public contracts.

### Deferred Ideas (OUT OF SCOPE)
- Boot profile, stub ledger and consumer lane → Phase 26.
- Canonical-check inventory, sanitizer/Linux budget, debt triage and exact-artifact closeout → Phase 27.
- General ELF, images over 128 KiB, non-SH or big-endian ELF, KOS runtimes, gating libFuzzer, CCR read-back and syscall-slot installation → out of this milestone.
</user_constraints>

## Summary

Phase 25 adds a pure, allocation-free portable C module under `loader/` that turns untrusted ELF32 bytes plus profile-derived limits into one contiguous flat image or one stable, attributable refusal. The module is a separate static library exported as `dreamblast::elf`, has its own `DBELF_API_REVISION 1`, its own 350-line counted bound (warn 315), and four portable test suites (including the mutation lane). The Core public header and `DB_API_REVISION` stay at revision 7; `db_load` remains the single mutation site and already re-validates the span, so ELF-06 needs tests, not a new Core entry point.

The phase's main risk is not the parser itself; it is the verification scaffolding. The canonical check is an exact-inventory gate: adding a suite requires coordinated edits to `CMakeLists.txt`, `tests/required-suites.json`, `tests/test_scene_qualification.py`, the `tier_contract` line in `tests/required-controls.json`, a new `LEDGER_PINS` element in `tools/verification.py`, and the inventory sentence in `docs/verification.md`. Missing one fails the check. The second risk is the loader bound being folded into the Core identity or the Core count; the loader must stay outside `tracked_core_lines()` and outside `core-inputs.txt`, or `test_measure.py` and the "no savings" claim break.

**Primary recommendation:** Land `loader/dreamblast_elf.{h,c}` with the locked `dbelf_flatten` contract, wire the four portable suites into the canonical inventory in Phase 25 (56 portable + 21 local = 77), keep the local consumer suite for Phase 26 (78 = 56 + 22), and prove the corpus with a shared in-suite fixture header, a 36-row state suite, three fixed sweeps, and a 14-mutant lane compiled against `loader/*.c` only.

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|------------------|
| ELF-01 | Pure, allocation-free flatten to one contiguous image with load address, entry, segment count and length; no allocation, I/O, global state or machine dependency. | `dbelf_flatten` contract; `loader/` target; two-pass plan-then-commit; `dbelf_image` fields; in-suite synthesized fixture. |
| ELF-02 | Accept only ELF32/LE/`ET_EXEC`/`EM_SH`/`PT_LOAD`/P1; accept SH-4 machine class; refuse PIC/FDPIC; ignore section headers; record observed flags. | Header/field table; `e_flags & 0x1f` set; `dbelf_image.flags`; section-header sweep; reason rows. |
| ELF-03 | One stable reason plus file offset for every refusal. | 25-member enum; `dbelf_reason_name`; field-offset table; 26-row refusal corpus derived from the enum. |
| ELF-04 | All bounds in `uint64_t` difference form; span checked before zero-fill; no over-read/wrap/write-before-acceptance. | Difference-form rules; cap ordering; canary output; arithmetic mutants; ASan lane. |
| ELF-05 | Refusal leaves output and machine byte-identical; success deterministic and host-endian independent. | Two-pass; output canary; explicit LE byte reads; double-call equality; `db_inspect`/RAM hash rows. |
| ELF-06 | `db_load` remains the single mutation site and re-validates; reset replays; media replacement re-flattens. | Existing `db_load` checks; test rows that tamper with the flat image; `db_reset` replay row; no Core signature change. |
| ELF-07 | Separate counted tree, stop 350/warn 315, no-overlap/no-smuggling/no-dodge/no-stale-record controls. | `tests/test_loader_bound.py` mirroring `test_core_bound.py`; `git ls-files loader`; Core/loader side-by-side record. |
| VER-05 | Deterministic corpus: one refusal row per reason plus edges, 10 positive rows, 3 sweeps split refusal/valid. | `tests/test_elf_loader_state.c`; shared fixture header; sweep tables; provenance counts. |
| VER-06 | ~14 named mutants over `loader/*.c`, each dies to its named reason. | `tests/test_elf_mutation_lane.py`; `tests/fixtures/sh4/elf_mutants.json`; harness without Core; `FAIL group=... case=...`. |
</phase_requirements>

## Project Constraints (from CLAUDE.md / AGENTS.md)

- Prefer portable C for core implementation; choose the C edition/toolchain through project evidence. Reopen Rust or C++ only for a concrete requirement. `[VERIFIED: AGENTS.md]` (project instruction, not a file value)
- Keep dependencies small and justified; track copied code. `[VERIFIED: AGENTS.md]`
- Treat disc/container metadata, executable loaders, firmware and save/state imports as bounded untrusted input. `[VERIFIED: AGENTS.md]`
- Require documented permission for any committed or redistributed test binary, asset, firmware or disc content. `[VERIFIED: AGENTS.md]`
- Keep local development and qualification builds unsigned unless a concrete host requirement proves otherwise. `[VERIFIED: AGENTS.md]`
- Launch automated apps and tests in the background by default; use foreground only when the specific check genuinely requires it, explain that need before activation, and bound the interval. `[VERIFIED: AGENTS.md]`
- Keep public artifacts self-contained, citing public evidence directly; exclude private workspace locators/history, personal paths, credentials, protected SDK material, user firmware/game/save inventories and identifying business data. `[VERIFIED: AGENTS.md]`
- Apply AUTONOMY.md's specialist fan-out and recommendation policy at discussion; apply its automation and efficiency policy at planning, verification, CI and release. `[VERIFIED: AGENTS.md]`
- Keep owner decisions, recommendations, measured results, source observations, historical reports and unknowns distinct. `[VERIFIED: AGENTS.md]`
- Public files are scanned for requirement IDs such as `ELF-01`, planning paths, home paths, `criterion` and `addendum`; the new loader source, tests and docs must not contain them. `[VERIFIED: tests/test_evidence_contract.py:43-50]` — quote: `r'\b[A-Z]{2,8}-' + r'[0-9]{2}\b'`, `r'[.]plan' + 'ning'`, `'/(Users|home)' + '/'`

## Architectural Responsibility Map

| Capability | Primary Tier | Secondary Tier | Rationale |
|------------|-------------|----------------|-----------|
| Read bytes, choose media, own the file | Host / SDK consumer | — | The host owns the filesystem and wall clocks; the loader takes borrowed bytes. `[CITED: .planning/research/V08-ELF-API-PLACEMENT.md]` |
| Parse ELF32 and flatten | Portable loader module (`loader/`) | — | Pure function, no machine, fuzzable and mutable in isolation. `[CITED: .planning/research/V08-ELF-API-PLACEMENT.md]` |
| Refusal attribution and text | Loader (`dbelf_reason`, `dbelf_reason_name`) | — | The stable enum is the installed SDK contract. `[VERIFIED: .planning/phases/25-bounded-elf32-parser-and-flatten/25-CONTEXT.md:32-34]` |
| Mutate machine and retain image | Core `db_load` / `db_reset` | — | Single mutation site; re-validates the span; reset replays. `[VERIFIED: src/dreamblast.c:358-385]` |
| Boot state and profile selection | Core profile | — | Out of Phase 25; the loader takes limits only. `[VERIFIED: .planning/phases/25-bounded-elf32-parser-and-flatten/25-CONTEXT.md:18-20]` |
| Line bound and anti-metric controls | Verification (`tests/test_loader_bound.py`) | — | Separate counted tree; never a Core saving. `[CITED: .planning/research/V08-ELF-VERIFICATION.md]` |

## Standard Stack

### Core
| Component | Version | Purpose | Why Standard |
|-----------|---------|---------|--------------|
| C17 compiler | Apple clang 21.0.0 local; GCC 13.3 in the Linux container | Build the loader and suites | Existing `db_strict` policy: C17, extensions off, `-Wall -Wextra -Wpedantic -Werror`. `[VERIFIED: CMakeLists.txt:16-24]` |
| CMake | >= 3.26 (4.4.3 local) | Build, install, export, test registration | Existing build system; `cmake_minimum_required(VERSION 3.26)`. `[VERIFIED: CMakeLists.txt:1]` |
| CTest | 4.4.3 local | Canonical test runner and JUnit evidence | Existing `add_test` / `set_tests_properties` pattern. `[VERIFIED: CMakeLists.txt:238-239]` |
| Python | >= 3.9 (3.15.2 local) | Bound, provenance and mutation suites | Existing `python3 -I` test tooling. `[VERIFIED: CMakeLists.txt:9]` |
| `tests/mutation_lane.py` | in-repo | Exact-once mutation, scratch tree, group/case judgement | Existing timer/paced/serial/float/Holly lane machinery. `[VERIFIED: tests/mutation_lane.py:1-8]` |
| `db_strict` | in-repo CMake function | Strict warnings, C17, sanitizer propagation | Existing pattern; reuse for `dreamblast_elf`. `[VERIFIED: CMakeLists.txt:16-39]` |

### Supporting
| Component | Version | Purpose | When to Use |
|-----------|---------|---------|-------------|
| `tests/test_core_bound.py` | in-repo | `--record`/`--live` stage and control shape | Mirror for `tests/test_loader_bound.py`. `[VERIFIED: tests/test_core_bound.py:294-327]` |
| `tools/linux_portable.py` | in-repo | Core line counting and `CORE_LIMIT` | Read-only reference; the loader must stay outside `tracked_core_lines()`. `[VERIFIED: tools/linux_portable.py:35,214-228]` |
| `tests/required-controls.json` + `LEDGER_PINS` | in-repo | Control-line ledger and pin | Only the `tier_contract` line changes; append one pin. `[VERIFIED: tools/verification.py:584-724]` |

### Alternatives Considered
| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| Own ~300-line subset parser | libelf / goblin / a general ELF parser | Adds paths to refuse, new dependency, CVE surface; the accepted subset is tiny. `[CITED: .planning/research/V08-ELF-SECURITY.md]` |
| Explicit byte reads | Struct casts / packed structs | Alignment, padding and host-endian bugs under strict C17. `[CITED: .planning/research/V08-ELF-SECURITY.md]` |
| In-suite synthesized fixture | Committed ELF / flat binary | Reopens `redistribution: not-authorized-pending-owner-decision`; violates the no-committed-binary rule. `[CITED: .planning/research/V08-ELF-VERIFICATION.md]` |
| Deterministic corpus + mutant lane | libFuzzer/AFL++ gating | Toolchain availability and nondeterminism; keep fuzzing non-gating. `[CITED: .planning/research/V08-ELF-SECURITY.md]` |

**Installation:** None. Phase 25 installs no external package; it adds in-repo sources and tests only. `[VERIFIED: CMakeLists.txt:1-15]` — no `find_package` except `Python3` and no external `target_link_libraries`.

**Version verification:** The local toolchain probes returned CMake 4.4.3, Python 3.15.2, Apple clang 21.0.0, CTest 4.4.3, git 2.41.0 and Ninja 1.13.2. `[VERIFIED: local command probes, 2026-12-09]` The project minimums remain CMake 3.26 and Python 3.9. `[VERIFIED: CMakeLists.txt:1,9]`

## Package Legitimacy Audit

Phase 25 installs no external package, so the package-legitimacy gate does not apply. The only build inputs are the repository's own C sources, CMake files and Python stdlib tests.

| Package | Registry | Age | Downloads | Source Repo | Verdict | Disposition |
|---------|----------|-----|-----------|-------------|---------|-------------|
| (none) | — | — | — | — | — | Not applicable |

**Packages removed due to [SLOP] verdict:** none
**Packages flagged as suspicious [SUS]:** none

## Architecture Patterns

### System Architecture Diagram

```
untrusted ELF32 bytes (host-owned file read)
        |
        v
+-----------------------------+
| loader/dreamblast_elf.c     |
|  pass 1: read header        |
|    magic/class/endian/type  |
|    machine/flags/ehsize/    |
|    phentsize/phnum/phoff    |
|  pass 2: scan phdrs         |
|    PT type policy           |
|    file bounds (diff form)  |
|    filesz <= memsz          |
|    vaddr == paddr, even, P1 |
|    outside RAM / reserved   |
|    overlap [vaddr,vaddr+msz)|
|    span cap (max_end-min)   |
|  pass 3: entry rule         |
|  pass 4: write out          |
|    zero-fill gaps/BSS tail  |
|    copy file bytes          |
+-----------------------------+
        |                         \
        | OK                       \ REFUSED (reason + file offset)
        v                           v
dbelf_image {load, entry,     caller's `out` untouched;
 segments, length, flags}      machine untouched
        |
        v
Core db_load(machine, out, info.length, info.load_address, info.entry)
        |
        v
retained image; db_reset replays it; media replacement re-flattens
```

### Recommended Project Structure
```
loader/
├── dreamblast_elf.h        # public: status, reason, limits, image, dbelf_flatten, dbelf_reason_name, DBELF_API_REVISION
└── dreamblast_elf.c        # pure parser/flattener; const tables only; no allocation, I/O or mutable globals
tests/
├── elf_loader_cases.h      # shared synthesized ELF bytes + row/sweep tables (test-only, not counted)
├── test_elf_loader_state.c # full C suite: 36 rows + 3 sweeps + Core-dependent db_load rows
├── elf_loader_mutant_harness.c # minimal loader-only harness for the mutation lane
├── test_elf_loader_metadata.py # provenance: enum/row/mutant/no-binary/no-allocation counts
├── test_loader_bound.py    # loader line bound, stages, --record/--live, controls
├── test_elf_mutation_lane.py # 14 mutants over loader/*.c only
└── fixtures/sh4/elf_mutants.json # mutant table: id, anchor, replacement, group, case, file
```

### Pattern 1: Two-pass plan-then-commit
**What:** Validate the entire input and compute the plan (min start, max end, entry, segment list) before writing a single byte of `out`.
**When to use:** Every `dbelf_flatten` call.
**Example:**
```c
/* Source: .planning/research/V08-ELF-SECURITY.md (plan-then-commit) and V08-ELF-API-PLACEMENT.md (caller-owned out). */
typedef struct dbelf_plan {
    uint32_t min_start;
    uint32_t max_end;
    uint32_t entry;
    uint32_t segments;
    size_t length;
    struct { uint32_t vaddr, offset, filesz, memsz; } seg[DBELF_PH_MAX];
} dbelf_plan;

dbelf_status dbelf_flatten(const uint8_t *elf, size_t elf_length,
                           const dbelf_limits *limits,
                           uint8_t *out, size_t out_capacity,
                           dbelf_image *info) {
    dbelf_plan plan;
    dbelf_status status = dbelf_plan_build(elf, elf_length, limits, &plan, info);
    if (status != DBELF_OK) return status;       /* out and machine untouched */
    if (out_capacity < plan.length) { ... DBELF_CAPACITY ... }
    dbelf_commit(&plan, elf, out);               /* cannot fail after planning */
    return DBELF_OK;
}
```
`[CITED: .planning/research/V08-ELF-SECURITY.md]` (plan-then-commit) and `[CITED: .planning/research/V08-ELF-API-PLACEMENT.md]` (caller-owned `out`).

### Pattern 2: Explicit little-endian field reads
**What:** Read every ELF field with byte shifts, never a struct cast.
**When to use:** All header and program-header decoding.
**Example:**
```c
/* Source: .planning/research/V08-ELF-SECURITY.md (explicit byte offsets, no struct casts). */
static uint16_t le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8));
}
static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
```

### Pattern 3: Difference-form bounds checks
**What:** Prove the minuend is at least the subtrahend, then compare a difference to a limit. Never compare a sum to a limit.
**When to use:** Program-header table, file bounds, RAM window, span, overlap.
**Example:**
```c
/* Source: .planning/research/V08-ELF-SECURITY.md (CERT INT30-C, difference form). */
if (p_offset > elf_length) return DBELF_SEGMENT_FILE_BOUNDS;
if (p_filesz > elf_length - p_offset) return DBELF_SEGMENT_FILE_BOUNDS;
if (p_vaddr < limits->ram_base) return DBELF_OUTSIDE_RAM;
if (p_memsz > (uint64_t)limits->ram_size - (p_vaddr - limits->ram_base))
    return DBELF_OUTSIDE_RAM;
```

### Anti-Patterns to Avoid
- **Writing `out` while validating:** breaks the "refusal changes nothing" contract. Use plan-then-commit and canary the output in tests.
- **Reading section headers to find `.bss`:** stripped files must load; use `p_memsz - p_filesz`. `[CITED: .planning/research/V08-ELF-SEMANTICS.md]`
- **Checking overlap on file ranges:** a BSS segment can share `p_offset` with text; check `[vaddr, vaddr+memsz)`. `[CITED: .planning/research/V08-ELF-SEMANTICS.md]`
- **Summing `memsz`:** two 1-byte segments 16 MiB apart have sum 2 and span 16 MiB; use `max_end - min_start`. `[CITED: .planning/research/V08-GAME-PLAN.md]`
- **Pinning exact `e_flags == 9`:** the pinned toolchain emits `0xc` and `0x11`; accept the machine class. `[CITED: .planning/research/V08-ELF-SEMANTICS.md]`
- **Adding the loader to `tracked_core_lines()` or `core-inputs.txt`:** it is a separate counted tree; folding it in breaks `test_measure.py` and the "no savings" claim. `[VERIFIED: tools/linux_portable.py:214-228]` and `[VERIFIED: tools/verification.py:60-67]`

## Don't Hand-Roll

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| General ELF parser | A full ELF/section/symbol parser | The bounded subset in `loader/` | The accepted subset is tiny; a general parser adds paths to refuse and CVE surface. `[CITED: .planning/research/V08-ELF-SECURITY.md]` |
| Test fixture | A committed ELF or flat binary | In-suite synthesized bytes + byte mutations | Rights posture; no committed binaries. `[CITED: .planning/research/V08-ELF-VERIFICATION.md]` |
| Mutant runner | A new mutation framework | `tests/mutation_lane.py` primitives | Exact-once anchors, scratch tree, group/case judgement already exist. `[VERIFIED: tests/mutation_lane.py:1-8]` |
| Line-bound checker | A new stage/record format | Mirror `tests/test_core_bound.py` | `--record`/`--live`, stages and controls already exist. `[VERIFIED: tests/test_core_bound.py:294-327]` |
| Package identity | A new build-ID scheme for the loader | Keep `DB_COMPILED_BUILD_ID` Core-only; record loader hashes separately | `test_measure.py` derives the Core list from `core_source_paths()`; adding loader breaks it. `[VERIFIED: tools/verification.py:60-67]` and `[VERIFIED: tests/test_measure.py:70-75]` |
| Bounds arithmetic | `offset + size <= limit` sums | `uint64_t` difference form | CERT INT30-C; the recurring defect in libelfin/glibc/QEMU. `[CITED: .planning/research/V08-ELF-SECURITY.md]` |

**Key insight:** The loader is small because the accepted subset is small. Every added generality is a new refusal path and a new test row; keep the parser narrow and let the reason enum carry the contract.

## Common Pitfalls

### Pitfall 1: Sum-form bounds checks
**What goes wrong:** `p_offset + p_filesz <= elf_length` wraps in 32-bit arithmetic and accepts an over-read.
**Why it happens:** The natural expression is a sum; `p_offset` and `p_filesz` are untrusted 32-bit values.
**How to avoid:** Widen to `uint64_t`, prove `p_offset <= elf_length`, then compare `p_filesz <= elf_length - p_offset`. Same for RAM: `p_memsz <= ram_size - (p_vaddr - ram_base)`.
**Warning signs:** Any check written as `a + b <= limit`; any check in 32-bit; a mutant that replaces a difference with a sum survives.
`[CITED: .planning/research/V08-ELF-SECURITY.md]`

### Pitfall 2: Writing before full acceptance
**What goes wrong:** A refusal leaves a partially written `out` buffer; the caller's machine and buffer are not byte-identical.
**Why it happens:** Streaming validation/copy per segment.
**How to avoid:** Two-pass plan-then-commit; write only after every check passes; canary `out` with `0xA5` in every refusal row and assert it is unchanged.
**Warning signs:** A `memcpy` inside the validation loop; a refusal row that does not check the output buffer.
`[CITED: .planning/research/V08-ELF-SECURITY.md]`

### Pitfall 3: Overlap checked on file ranges
**What goes wrong:** A BSS segment shares `p_offset` with text and is either falsely refused or a real memory overlap is missed.
**Why it happens:** The file range is the obvious loop; the memory range is the contract.
**How to avoid:** Check pairwise `[vaddr, vaddr + memsz)` in `uint64_t`; adjacency passes; BSS tails count.
**Warning signs:** `p_offset + p_filesz` used for overlap; a two-segment BSS positive is refused.
`[CITED: .planning/research/V08-ELF-SEMANTICS.md]`

### Pitfall 4: Span bomb before the cap
**What goes wrong:** `p_memsz = 0xFFFFFFFF` causes a huge zero-fill or a capacity check after the fact.
**Why it happens:** Checking `memsz` per segment but not the total span.
**How to avoid:** Compute `max_end - min_start` in `uint64_t` and compare to `limits->image_max` before any zero-fill; also check `out_capacity` before writing.
**Warning signs:** A `memset` sized from `memsz`; a refusal after a partial zero-fill.
`[CITED: .planning/research/V08-GAME-PLAN.md]`

### Pitfall 5: Section-header trust
**What goes wrong:** Reading `e_shoff`/`e_shnum`/`e_shentsize`/`e_shstrndx` to find `.bss` breaks stripped files and trusts an unneeded table.
**Why it happens:** `objcopy`-style thinking.
**How to avoid:** Never read those fields; use `p_memsz - p_filesz`; a positive row with garbage section headers must load.
**Warning signs:** A `section-headers-trusted` mutant survives; a stripped positive is refused.
`[CITED: .planning/research/V08-ELF-SEMANTICS.md]`

### Pitfall 6: The 64 KiB profile wall
**What goes wrong:** A two-segment positive with `.bss` at `0x8C020000` needs 65,796 bytes, which exceeds the current 64 KiB `image_max`; the test fails before Phase 26 raises the profile.
**Why it happens:** The current program profile's `image_max` is 65,536.
**How to avoid:** Phase 25 tests the loader with caller-supplied `dbelf_limits` (a synthetic 128 KiB `image_max` for the loader-only BSS row); the `db_load` positive row uses a small BSS that fits the current 64 KiB cap. Phase 26 raises the profile and adds the 128 KiB profile row.
**Warning signs:** A loader positive row fails with `SPAN_TOO_LARGE`; a test hard-codes 128 KiB against `db_get_profile` before Phase 26.
`[VERIFIED: include/dreamblast/dreamblast.h:18,23]` — `#define DB_SCENE_IMAGE_MAX UINT32_C(65536)` and `#define DB_PROGRAM_IMAGE_MAX UINT32_C(65536)`; `[CITED: .planning/research/V08-ELF-SEMANTICS.md]` for the 65,796-byte arithmetic.

### Pitfall 7: Inventory drift
**What goes wrong:** A new `add_test` is registered but not added to `required-suites.json`, or the inventory sentence and tier-contract line are stale; the canonical check fails.
**Why it happens:** Six coordinated edits are required, and the tier contract does a real configure.
**How to avoid:** Edit `CMakeLists.txt`, `tests/required-suites.json`, `tests/test_scene_qualification.py`, the `tier_contract` line in `tests/required-controls.json`, append a `LEDGER_PINS` element, and update `docs/verification.md` in the same commit. Phase 25 lands 56 portable + 21 local = 77; Phase 26 lands 56 + 22 = 78.
**Warning signs:** `tier_contract` fails with a registered-name mismatch; `evidence_contract` fails with an inventory sentence mismatch; `validate_ledger_pin` fails with a digest mismatch.
`[VERIFIED: tests/test_scene_qualification.py:320-329]`, `[VERIFIED: tests/required-controls.json:626]`, `[VERIFIED: docs/verification.md:559]`

### Pitfall 8: Loader folded into Core identity
**What goes wrong:** Adding `loader/*.c` to `_db_identity_inputs` or `core-inputs.txt` makes `test_measure.py` fail (the derived Core list differs) and makes the loader look like Core growth.
**Why it happens:** "The package should change when the loader changes" is tempting.
**How to avoid:** Keep `core_source_paths()` and `_db_identity_inputs` Core-only; record loader file hashes in the phase's exact-artifact record and in the loader freeze commit. If Phase 26 wants a package-level loader identity, add it as a separate field, not by changing the Core list.
**Warning signs:** `measurement_contract` fails with "Core source list differs"; the Core total moves without a `src/`/`include/` edit.
`[VERIFIED: tools/verification.py:60-67]` — `return ["include/dreamblast/dreamblast.h"] + sources + ["CMakeLists.txt", "cmake/DreamblastConfig.cmake.in"]`; `[VERIFIED: CMakeLists.txt:320-324]`

### Pitfall 9: Mutant lane compiles the Core
**What goes wrong:** The loader lane takes minutes and competes with the sanitizer budget.
**Why it happens:** Copying the Holly lane's `load_core`/`compile_and_run` wholesale.
**How to avoid:** A loader-only harness; compile `loader/*.c` + `tests/elf_loader_mutant_harness.c` with plain `cc -O1`; no Core sources, no sanitizers.
**Warning signs:** The lane's baseline compile includes `src/*.c`; the lane imports `db_internal.h`.
`[VERIFIED: tests/mutation_lane.py:46-66]` — `load_core` reads `src/db_internal.h`; `[VERIFIED: tests/test_holly_mutation_lane.py:97-126]`

### Pitfall 10: Public files carry planning vocabulary
**What goes wrong:** `evidence_contract` fails because a new source, test or doc contains `ELF-01`, `.planning`, `/Users/...`, `criterion` or `addendum`.
**Why it happens:** Copying requirement IDs into comments or docs.
**How to avoid:** Use descriptive names in public artifacts; keep requirement IDs in `.planning` only. The loader header/source comments and test/doc text must avoid the forbidden patterns.
**Warning signs:** `evidence_contract` reports a public-file hit.
`[VERIFIED: tests/test_evidence_contract.py:43-50]`

## Code Examples

### Loader public header shape
```c
/* Source: .planning/phases/25-bounded-elf32-parser-and-flatten/25-CONTEXT.md:28-34 (locked API). */
#ifndef DREAMBLAST_ELF_H
#define DREAMBLAST_ELF_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define DBELF_API_REVISION UINT32_C(1)

typedef enum dbelf_status {
    DBELF_OK = 0, DBELF_INVALID_ARGUMENT, DBELF_REFUSED, DBELF_CAPACITY
} dbelf_status;

typedef enum dbelf_reason {
    DBELF_NONE = 0, DBELF_TOO_SMALL, DBELF_TOO_LARGE, DBELF_BAD_MAGIC,
    DBELF_BAD_CLASS, DBELF_BAD_ENDIAN, DBELF_BAD_TYPE, DBELF_BAD_MACHINE,
    DBELF_BAD_VERSION, DBELF_BAD_EHSIZE, DBELF_BAD_PHENTSIZE, DBELF_BAD_PHNUM,
    DBELF_UNSUPPORTED_FLAGS, DBELF_BAD_PHDR_TABLE, DBELF_UNSUPPORTED_SEGMENT,
    DBELF_SEGMENT_FILE_BOUNDS, DBELF_FILESZ_GT_MEMSZ, DBELF_OUTSIDE_RAM,
    DBELF_RESERVED_REGION, DBELF_SEGMENT_OVERLAP, DBELF_SPAN_TOO_LARGE,
    DBELF_ODD_ADDRESS_OR_LENGTH, DBELF_ENTRY_OUTSIDE, DBELF_NO_LOAD_SEGMENT,
    DBELF_VADDR_PADDR_MISMATCH
} dbelf_reason;

typedef struct dbelf_limits {
    uint32_t ram_base, ram_size, image_max;
} dbelf_limits;

typedef struct dbelf_image {
    uint32_t load_address, entry, segments; /* valid on DBELF_OK */
    size_t length;                          /* valid on DBELF_OK */
    uint32_t flags;                         /* observed e_flags, recorded for ELF-02 */
    dbelf_reason reason;                    /* set on every call with a readable info */
    uint32_t reason_file_offset;            /* field or phdr record offset; elf_length when too short */
} dbelf_image;

dbelf_status dbelf_flatten(const uint8_t *elf, size_t elf_length,
                           const dbelf_limits *limits,
                           uint8_t *out, size_t out_capacity,
                           dbelf_image *info);
const char *dbelf_reason_name(dbelf_reason reason);
#ifdef __cplusplus
}
#endif
#endif
```

### CMake wiring for the loader target
```cmake
# Source: CMakeLists.txt:45-49,354-357 (existing Core pattern).
add_library(dreamblast_elf STATIC loader/dreamblast_elf.c)
target_include_directories(dreamblast_elf PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/loader>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/dreamblast>)
set_target_properties(dreamblast_elf PROPERTIES EXPORT_NAME elf)
add_library(Dreamblast::elf ALIAS dreamblast_elf)
db_strict(dreamblast_elf)

# Add to the existing install/export rules:
install(TARGETS dreamblast_core dreamblast_elf EXPORT DreamblastTargets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(FILES loader/dreamblast_elf.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/dreamblast)
```
The installed header path is `include/dreamblast/dreamblast_elf.h`; consumers include `<dreamblast_elf.h>` because the install interface is `include/dreamblast`. `[VERIFIED: CMakeLists.txt:46-48,354-357]` — quote: `target_include_directories(dreamblast_core PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include> $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)`, `set_target_properties(dreamblast_core PROPERTIES EXPORT_NAME Core)`, `add_library(Dreamblast::Core ALIAS dreamblast_core)`, `install(TARGETS dreamblast_core EXPORT DreamblastTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})`, `install(EXPORT DreamblastTargets NAMESPACE Dreamblast:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Dreamblast)`.

### Test registration snippets
```cmake
# Phase 25: four portable suites.
add_executable(db-elf-loader-state tests/test_elf_loader_state.c)
target_link_libraries(db-elf-loader-state PRIVATE dreamblast_elf dreamblast_core)
db_strict(db-elf-loader-state)
add_test(NAME elf_loader_state COMMAND db-elf-loader-state)
set_tests_properties(elf_loader_state PROPERTIES TIMEOUT 30)

add_test(NAME elf_loader_provenance COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_elf_loader_metadata.py --group provenance)
set_tests_properties(elf_loader_provenance PROPERTIES TIMEOUT 60)

add_test(NAME elf_loader_bound COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_loader_bound.py)
set_tests_properties(elf_loader_bound PROPERTIES TIMEOUT 30)

add_test(NAME elf_mutation_lane COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_elf_mutation_lane.py --cc "${CMAKE_C_COMPILER}" --loader ${CMAKE_CURRENT_SOURCE_DIR}/loader)
set_tests_properties(elf_mutation_lane PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
```
Mirrors the existing `core_bound` and `holly_mutation_lane` registrations. `[VERIFIED: CMakeLists.txt:202-203,238-239]` — quote: `add_test(NAME holly_mutation_lane COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_holly_mutation_lane.py --cc "${CMAKE_C_COMPILER}" --include "${CMAKE_CURRENT_SOURCE_DIR}/include" --generated "${CMAKE_CURRENT_BINARY_DIR}/generated/$<CONFIG>" --suite "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_holly_state.c" --core ${_db_core_paths})`, `set_tests_properties(holly_mutation_lane PROPERTIES TIMEOUT 60 RUN_SERIAL TRUE)`, `add_test(NAME core_bound COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_core_bound.py)`, `set_tests_properties(core_bound PROPERTIES TIMEOUT 30)`.

### Bound record line shape
```
LINE CHECK p25-gate: WITHIN loader=210 limit=350 core=3003 core_limit=3500
LINE CHECK p25-tracer: WITHIN loader=260 limit=350 core=3003 core_limit=3500
LINE CHECK p25-final: WITHIN loader=272 limit=350 core=3003 core_limit=3500
```
The exact totals are recorded, not predicted. `[ASSUMED]` line estimates; the format is the recommendation. The Core total is read live from `tools/linux_portable.py:tracked_core_lines()` so the record shows the split, not a saving. `[VERIFIED: tools/linux_portable.py:214-228]`

## State of the Art

| Old Approach | Current Approach | When Changed | Impact |
|--------------|------------------|--------------|--------|
| `sh-elf-objcopy -O binary` for the runtime image | Bounded `dbelf_flatten` for the project guest; `objcopy` stays for the outside serial example | v0.8 | The loader zero-fills gaps/BSS and returns a stable reason; `objcopy` silently drops BSS and hides errors. `[CITED: .planning/research/V08-ELF-VERIFICATION.md]` |
| Exact `e_flags == 9` pin | Machine class `(e_flags & 0x1f) ∈ {9, 0xc, 0x10, 0x11, 0x12}` | v0.8 | The pinned toolchain emits `0xc`/`0x11`; an exact pin rejects the project's own guests. `[CITED: .planning/research/V08-ELF-SEMANTICS.md]` |
| Sum of `memsz` cap | Span `max_end - min_start` cap | v0.8 | Two far-apart small segments no longer pass as a small sum. `[CITED: .planning/research/V08-GAME-PLAN.md]` |
| Section-header loading (dcload) | Program-header-only loading | v0.8 | Stripped files load; section headers are never trusted. `[CITED: .planning/research/V08-ELF-SEMANTICS.md]` |
| "ELF is never passed to a general guest ELF loader" | Bounded loader for the project guest | Phase 25 | The public sentence becomes false and must be corrected; the outside serial example keeps `objcopy`. `[VERIFIED: docs/compiled-guest.md:55]` — quote: `for audit, never passed to a general guest ELF loader. The runtime image is a` |

**Deprecated/outdated:**
- The exact-`e_flags` pin: replaced by the machine-class set.
- The 64 KiB ELF profile cap: Phase 26 raises it to 128 KiB; Phase 25's loader is limit-driven, so it can test 128 KiB spans with caller-supplied limits before the profile changes. `[CITED: .planning/research/V08-GAME-PLAN.md]`
- The "never passed to a general guest ELF loader" sentence: Phase 25 corrects it.

## Assumptions Log

| # | Claim | Section | Risk if Wrong |
|---|-------|---------|---------------|
| A1 | The two edge refusal rows should be `BAD_PHDR_TABLE` (phoff 51; phoff == length) and `SEGMENT_FILE_BOUNDS` (offset wrap; filesz = length - offset + 1). | Corpus design | The 26-row count still holds, but a different reason pair changes the row table and the provenance derivation. |
| A2 | `DBELF_PH_MAX = 16` and `TOO_LARGE` when `elf_length > limits->image_max + 0x10000`. | Loader limits | A different cap changes the `TOO_LARGE` row and the input bound; a too-tight cap may refuse a legitimate large `.bss` file. |
| A3 | Non-power-of-two nonzero `p_align` maps to `UNSUPPORTED_SEGMENT`. | Reason mapping | If the planner prefers `ODD_ADDRESS_OR_LENGTH`, the row's expected reason changes. |
| A4 | `out_capacity < span` returns `DBELF_CAPACITY` with `reason = SPAN_TOO_LARGE` and offset 0. | API contract | A caller-visible distinction may be expected; adding a reason would change the 25-member enum. |
| A5 | `PT_DYNAMIC`, `PT_INTERP` and `PT_TLS` are refused as `UNSUPPORTED_SEGMENT`; every other non-`PT_LOAD` type is ignored. | Segment policy | If all non-`PT_LOAD` types are refused, a legitimate `PT_NOTE`/`PT_GNU_STACK` file is refused. |
| A6 | `dbelf_image` gains a `uint32_t flags` field to record the observed `e_flags`. | API contract | ELF-02's "record the observed value" has no home; adding it later is a revision bump. |
| A7 | Phase 25 lands the four portable suites in the inventory (56 + 21 = 77); Phase 26 lands the local consumer suite (78 = 56 + 22); Phase 27 records the final 78. | Inventory plan | If all five suites are deferred to Phase 27, Phase 25's `tier_contract` fails when the new `add_test`s are registered. |
| A8 | The loader `LINE CHECK` line carries both `loader=` and `core=` totals. | Bound record | If only the loader total is recorded, the "side by side" no-dodge evidence is weaker. |
| A9 | The mutation lane uses a separate loader-only harness plus a shared `tests/elf_loader_cases.h`; it does not compile the Core. | Lane design | If the full C suite is reused, the lane compiles Core sources and costs more. |
| A10 | The sweeps assert refusal/determinism and the ignored-field positive behavior, not an exact reason per sweep row; the 36 rows carry exact attribution. | Sweep design | A stricter table would catch more, at the cost of a large hand-maintained expected-outcome table. |
| A11 | The loader source may use `<string.h>` `memset` for zero-fill; the "no allocation/I/O/global" scan must allow `static const` tables. | Provenance scan | A naive scan could reject the legitimate zero-fill or the reason-name table. |
| A12 | The installed loader header is `include/dreamblast/dreamblast_elf.h`, with `DBELF_API_REVISION 1`; the Core header and `DB_API_REVISION 7` are untouched. | Packaging | A different path or revision breaks the installed/relocated consumer contract. |

## Open Questions (RESOLVED)

Each question below was open at research time; the plan that chose the answer is named. No question remains open.

1. **Which two reasons get the extra refusal rows?**
   - What we know: 25 enum members, 24 non-`NONE` reasons, 26 refusal rows, so exactly two reasons get a second row.
   - What's unclear: the CONTEXT does not name them; the older verification report's list does not match the final enum.
   - Resolved: `BAD_PHDR_TABLE` and `SEGMENT_FILE_BOUNDS`; both are arithmetic/table edges central to the milestone. Pinned in plan 02 Task 1; the provenance suite derives the 26 count, never hand-pins it.

2. **What is the input length cap?**
   - What we know: `TOO_LARGE` exists; the security report suggests "1 MiB, or image cap plus header slack".
   - What's unclear: the exact formula and whether it is profile-derived.
   - Resolved: `limits->image_max + 0x10000` (header/phdr/padding slack), checked first and in `uint64_t` difference form (prove `elf_length > limits->image_max`, then compare `elf_length - limits->image_max > 0x10000`). Pinned in plan 01.

3. **Does the loader check `EI_OSABI`/`EI_ABIVERSION`?**
   - What we know: the reports accept SYSV 0; the reason enum has no `BAD_OSABI`.
   - What's unclear: whether a non-zero OSABI should be refused or ignored.
   - Resolved: check `EI_VERSION == 1` only; do not reject OSABI/ABIVERSION, which do not affect loading. Documented in plan 01.

4. **What is the exact `p_align` policy?**
   - What we know: accept 0, 1 or power-of-two; no padding.
   - What's unclear: the refusal reason for a non-power-of-two.
   - Resolved: non-power-of-two `p_align` maps to `UNSUPPORTED_SEGMENT`; a dedicated reason would change the enum, so the enum stays 25 members. Implemented in plan 01 and exercised by the `UNSUPPORTED_SEGMENT` refusal row in plan 02.

5. **How does Phase 25 record the loader in the package identity?**
   - What we know: `DB_COMPILED_BUILD_ID` is Core-only; `core-inputs.txt` is derived from `src/` + header + CMake + config.
   - What's unclear: whether the loader should be part of the installed package identity in Phase 26.
   - Resolved: keep Phase 25 Core-only; record loader file hashes in the phase evidence and loader freeze commit (plan 03). Phase 26 can add a separate loader identity field if the consumer lane needs it.

6. **Does the loader bound test read `docs/compiled-guest.md` or a new docs file?**
   - What we know: the verification report says "the loader total and stop stated in `docs/compiled-guest.md`".
   - What's unclear: the exact sentence and regex.
   - Resolved: add a "Bounded ELF32 loader" section to `docs/compiled-guest.md` with one sentence: "The loader holds N lines in loader against a stop of 350 and a warning at 315; its public API revision is 1." The regex is pinned in `tests/test_loader_bound.py` (plan 03).

## Environment Availability

| Dependency | Required By | Available | Version | Fallback |
|------------|------------|-----------|---------|----------|
| CMake | Build/test | ✓ | 4.4.3 (min 3.26) | — |
| Python | Bound/provenance/mutation suites | ✓ | 3.15.2 (min 3.9) | — |
| C17 compiler | Loader/suite | ✓ | Apple clang 21.0.0 | GCC 13.3 in the Linux container |
| CTest | Canonical test runner | ✓ | 4.4.3 | — |
| git | Bound/identity/`git ls-files` | ✓ | 2.41.0 | — |
| Ninja | Build generator | ✓ | 1.13.2 | Unix Makefiles |
| Docker | Linux portable lane (Phase 27) | not probed this session | — | Phase 27 decision |
| SH-4 toolchain | Consumer lane (Phase 26) | not probed this session | — | Phase 26 prerequisite |

**Missing dependencies with no fallback:** None for Phase 25. The phase is pure C + Python stdlib + CMake.
**Missing dependencies with fallback:** Docker and the SH-4 toolchain are not needed until Phases 26–27; both have the existing deferred-lane handling.

## Validation Architecture

> `workflow.nyquist_validation` is `true` in `.planning/config.json`. `[VERIFIED: .planning/config.json]`

### Test Framework
| Property | Value |
|----------|-------|
| Framework | CTest 4.4.3 + Python 3.15.2 stdlib; C17 Apple clang 21.0.0 |
| Config file | `CMakeLists.txt` (`BUILD_TESTING`, `DREAMBLAST_TIER`, `add_test`, `set_tests_properties`) |
| Quick run command | `sh scripts/check.sh -DDREAMBLAST_TIER=portable` |
| Full suite command | `sh scripts/check.sh` |

### Phase Requirements → Test Map
| Req ID | Behavior | Test Type | Automated Command | File Exists? |
|--------|----------|-----------|-------------------|-------------|
| ELF-01 | Valid ELF flattens to one contiguous image with load/entry/segments/length | unit (C) | `ctest --test-dir build -R '^elf_loader_state$'` | ❌ Wave 0 |
| ELF-02 | Header/subset acceptance; `e_flags` class; section headers ignored | unit (C) | `ctest --test-dir build -R '^elf_loader_state$'` | ❌ Wave 0 |
| ELF-03 | One stable reason + file offset per refusal | unit (C) + provenance | `ctest --test-dir build -R '^elf_loader_state$'` and `-R '^elf_loader_provenance$'` | ❌ Wave 0 |
| ELF-04 | `uint64_t` difference-form bounds; span cap before zero-fill | unit (C) + mutation | `ctest --test-dir build -R '^elf_mutation_lane$'` | ❌ Wave 0 |
| ELF-05 | Refusal leaves output/machine byte-identical; success deterministic | unit (C) | `ctest --test-dir build -R '^elf_loader_state$'` | ❌ Wave 0 |
| ELF-06 | `db_load` re-validates; reset replays; media replacement re-flattens | unit (C) | `ctest --test-dir build -R '^elf_loader_state$'` | ❌ Wave 0 |
| ELF-07 | Separate counted tree; stop 350/warn 315; four anti-game controls | unit (Python) | `ctest --test-dir build -R '^elf_loader_bound$'` | ❌ Wave 0 |
| VER-05 | 36 rows + 3 sweeps, refusal/positive split | unit (C) + provenance | `ctest --test-dir build -R '^elf_loader_state$'` | ❌ Wave 0 |
| VER-06 | 14 named mutants, each dies to its named reason | mutation (Python) | `ctest --test-dir build -R '^elf_mutation_lane$'` | ❌ Wave 0 |

### Sampling Rate
- **Per task commit:** the focused suite for the file touched (`ctest --test-dir build -R '^elf_loader_state$'`, `-R '^elf_loader_bound$'`, etc.).
- **Per wave merge:** `sh scripts/check.sh -DDREAMBLAST_TIER=portable`.
- **Phase gate:** `sh scripts/check.sh` (full tier) and the Clang ASan/UBSan portable check; the `p25-final` bound record is validated with `python3 -I tests/test_loader_bound.py --record .planning/phases/25-bounded-elf32-parser-and-flatten/25-LINE-CHECKS.md --stage p25-final --live`.

### Wave 0 Gaps
- [ ] `loader/dreamblast_elf.h` and `loader/dreamblast_elf.c` — API and parser skeleton.
- [ ] `tests/elf_loader_cases.h` — shared synthesized ELF bytes and row/sweep tables.
- [ ] `tests/test_elf_loader_state.c` — 36 rows, 3 sweeps, Core-dependent positive rows.
- [ ] `tests/elf_loader_mutant_harness.c` — loader-only harness for the lane.
- [ ] `tests/test_elf_loader_metadata.py` — provenance and no-binary/no-allocation scans.
- [ ] `tests/test_loader_bound.py` — bound stages and controls.
- [ ] `tests/test_elf_mutation_lane.py` — 14-mutant lane.
- [ ] `tests/fixtures/sh4/elf_mutants.json` — mutant table.
- [ ] `.planning/phases/25-bounded-elf32-parser-and-flatten/25-LINE-CHECKS.md` — stage record.
- [ ] Inventory edits: `CMakeLists.txt`, `tests/required-suites.json`, `tests/test_scene_qualification.py`, `tests/required-controls.json`, `tools/verification.py` `LEDGER_PINS`, `docs/verification.md`, `docs/compiled-guest.md`.
- [ ] Framework install: none — CMake, CTest, Python and the C17 compiler are present.

## Security Domain

> `security_enforcement` is `true` and ASVS level 1. `[VERIFIED: .planning/config.json]`

### Applicable ASVS Categories
| ASVS Category | Applies | Standard Control |
|---------------|---------|-----------------|
| V2 Authentication | no | — |
| V3 Session Management | no | — |
| V4 Access Control | no | — |
| V5 Input Validation | yes | `uint64_t` difference-form bounds; explicit LE byte reads; two-pass; caps before zero-fill; no allocation/I/O/global state |
| V6 Cryptography | no | — |

### Known Threat Patterns for the ELF loader stack
| Pattern | STRIDE | Standard Mitigation |
|---------|--------|---------------------|
| `p_offset + p_filesz` wrap / over-read | Tampering / DoS | `p_offset <= len` then `p_filesz <= len - p_offset` in `uint64_t` |
| Huge `p_memsz` / span bomb | DoS | `p_memsz <= ram_end - vaddr`; span `max_end - min_start <= image_max` before zero-fill |
| Struct-cast over-read / alignment / endian | Information disclosure / DoS | Explicit byte shifts; no struct casts; no host-endian dependence |
| Write before validate | Tampering | Plan-then-commit; canary `out` with `0xA5` on every refusal |
| Section-header trust | Tampering | Never read `e_shoff`/`e_shnum`/`e_shentsize`/`e_shstrndx`; stripped positive |
| P2/P4/BIOS alias | Tampering | Accept only P1 inside profile RAM; require `p_vaddr == p_paddr` |
| Overlap / BSS tail | Tampering | Pairwise `[vaddr, vaddr + memsz)` overlap; adjacency passes |
| Entry in BSS / zero page | Code execution of zeros | Entry inside a file-backed `PF_X` `PT_LOAD` |
| PIC/FDPIC | Tampering | Refuse `EF_SH_PIC` (0x100) and `EF_SH_FDPIC` (0x8000) |
| Unknown PT type | Tampering | Refuse `PT_DYNAMIC`/`PT_INTERP`/`PT_TLS`; ignore other non-`PT_LOAD` |

## Sources

### Primary (HIGH confidence)
- `include/dreamblast/dreamblast.h:8-24,38` — profile ids, RAM/window constants, `DB_PROGRAM_EXIT`, `DB_API_REVISION`. Verbatim: `#define DB_PROGRAM_PROFILE_ID "dreamcast-direct-load-program"`, `#define DB_SCENE_RAM_BASE UINT32_C(0x8c000000)`, `#define DB_SCENE_RAM_SIZE UINT32_C(0x01000000)`, `#define DB_SCENE_IMAGE_MAX UINT32_C(65536)`, `#define DB_PROGRAM_IMAGE_MAX UINT32_C(65536)`, `#define DB_PROGRAM_EXIT UINT32_C(0xfffffff0)`, `#define DB_API_REVISION UINT32_C(7)`.
- `src/dreamblast.c:48-50,265-312,358-385` — `image_capacity`, `db_get_profile`, `db_load`, `db_reset`. Verbatim: `static size_t image_capacity(const db_machine *machine) {` / `return large_ram(machine) ? (size_t)DB_SCENE_IMAGE_MAX : (size_t)DB_RAM_SIZE;`; `db_status db_load(db_machine *machine, const uint8_t *bytes, size_t length,` / `uint32_t address, uint32_t entry) {` / `if (machine == NULL || bytes == NULL || length == 0U || (length & 1U) != 0U || (address & 1U) != 0U || (entry & 1U) != 0U || length > image_capacity(machine) || !span_contains(address, length, ram_base(machine), ram_size(machine)) || entry < address || (uint64_t)(entry - address) >= (uint64_t)length) return DB_INVALID_ARGUMENT;`; `db_status db_reset(db_machine *machine) {`.
- `CMakeLists.txt:1,9,16-24,45-49,238-239,320-324,354-357` — minimum versions, `db_strict`, Core target/export/install, `core_bound`, identity inputs. Verbatim: `cmake_minimum_required(VERSION 3.26)`, `find_package(Python3 3.9 REQUIRED COMPONENTS Interpreter)`, `set_target_properties(dreamblast_core PROPERTIES EXPORT_NAME Core)`, `add_library(Dreamblast::Core ALIAS dreamblast_core)`, `install(TARGETS dreamblast_core EXPORT DreamblastTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})`, `install(DIRECTORY include/dreamblast DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})`, `install(EXPORT DreamblastTargets NAMESPACE Dreamblast:: DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/Dreamblast)`, `add_test(NAME core_bound COMMAND ${Python3_EXECUTABLE} -I ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_core_bound.py)`, `set_tests_properties(core_bound PROPERTIES TIMEOUT 30)`.
- `tests/test_core_bound.py:33-34,46-47,294-327` — stop/warn and record modes. Verbatim: `STOP = 3150`, `WARN = 2835`, `STOP22 = 3500`, `WARN22 = 3150`, `parser.add_argument('--record')`, `parser.add_argument('--stage')`, `parser.add_argument('--live', action='store_true')`.
- `tools/linux_portable.py:35,214-228` — Core line counting. Verbatim: `CORE_LIMIT = 3150`, `code, output, _ = bounded_process(['git', 'ls-files', '-z', '--', 'src', 'include'], 20, limit=4 * 1024 * 1024)`, `total += data.count(b'\n') + int(bool(data) and not data.endswith(b'\n'))`.
- `tests/mutation_lane.py:16,46-66,82-117` — lane primitives. Verbatim: `CC_FLAGS = ['-std=c17', '-O1', '-Wall', '-Wextra', '-Wpedantic']`, `def load_core(core_paths):`, `def compile_and_run(artifact, cc, includes, directory, args, suite_name):`, `def apply_mutation(core, old, new):`.
- `tests/test_holly_mutation_lane.py:29-33,97-126` — lane shape. Verbatim: `EXPECTED_MUTANTS = 45`, `EXPECTED_PENDING = 0`, `EXPECTED_DROPPED = 0`, `assert ran.returncode == 0 and 'PASS: holly_state' in ran.stdout`.
- `tests/test_scene_qualification.py:320-329` — inventory counts. Verbatim: `self.assertEqual(len(expected_portable), 52)`, `self.assertEqual(len(expected_local), 21)`.
- `tests/required-controls.json:626` — tier contract line. Verbatim: `PASS: tier_contract portable=52 local_toolchain=21 controls=31/31 rejected configure=portable:52 full:73`.
- `tools/verification.py:60-67,584-724` — Core source list and ledger pins. Verbatim: `return ["include/dreamblast/dreamblast.h"] + sources + ["CMakeLists.txt", "cmake/DreamblastConfig.cmake.in"]`; last pin `('85d3ec2cd187d17c94f8de3ecafb75225c18cc1d2bf522fc47f33d640210e3ba', 631, 'added the outside video model and image run lines, the thirteen outside mutant lines and moved the Holly lane and tier results')`.
- `docs/verification.md:559` — inventory sentence. Verbatim: `The current required inventory contains 73 suites: 52 portable and 21 local-toolchain.`
- `docs/compiled-guest.md:55` — the sentence Phase 25 corrects. Verbatim: `for audit, never passed to a general guest ELF loader. The runtime image is a`.
- `tests/test_evidence_contract.py:39,43-50` — inventory regex and forbidden public patterns. Verbatim: `INVENTORY = re.compile(r'The current required inventory contains ([0-9]+) suites: ([0-9]+) portable and ([0-9]+) local-toolchain\.')`, `r'\b[A-Z]{2,8}-' + r'[0-9]{2}\b'`, `r'[.]plan' + 'ning'`, `'/(Users|home)' + '/'`.
- `.planning/config.json` — `"nyquist_validation": true`, `"security_enforcement": true`, `"test_command": "sh scripts/check.sh"`.
- `.planning/phases/25-bounded-elf32-parser-and-flatten/25-CONTEXT.md:6-98` — locked decisions, discretion, deferred ideas.

### Secondary (MEDIUM confidence)
- `.planning/research/V08-GAME-PLAN.md` — resolved contradictions, owner decisions, phase shape, stop rules.
- `.planning/research/V08-ELF-SEMANTICS.md` — SH-4 ELF facts, `e_flags` classes, address model, flattening, 64 KiB wall.
- `.planning/research/V08-ELF-SECURITY.md` — threat precedents, plan-then-commit, difference-form arithmetic, corpus/mutant design.
- `.planning/research/V08-ELF-API-PLACEMENT.md` — module placement, API sketch, Core-line impact, `db_load` authority.
- `.planning/research/V08-ELF-VERIFICATION.md` — tiers, suite costs, fixture rights, exact-artifact record.

### Tertiary (LOW confidence)
- None. No external web source was fetched this session; the external precedents (libelfin CVE-2023-24180, glibc libc-alpha 2015, Linux binfmt_elf 2004, QEMU weird-ELF patch, LIEF CVE-2025-15504, CERT INT30-C) are cited from `V08-ELF-SECURITY.md` and were not re-fetched. Treat their exact wording as second-hand until re-checked.

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH — read the build files and toolchain probes.
- Architecture: HIGH — read the Core API, `db_load`/`db_reset`, the CMake export/install rules and the V08 reports.
- Pitfalls: HIGH — the inventory, identity and bounds pitfalls are directly visible in the repo.
- Test wiring: HIGH — read `test_core_bound.py`, `mutation_lane.py`, `test_holly_mutation_lane.py`, `required-suites.json`, `test_scene_qualification.py`, `test_tier_contract.py` and `required-controls.json`.
- Line/cost estimates: MEDIUM — no loader prototype was built; the 170–230-line estimate is from the reports.
- External precedents: MEDIUM — cited from project reports, not re-fetched.

**Research date:** 2026-12-09
**Valid until:** 2026-01-08 (30 days; the repo is stable and the phase is self-contained)
