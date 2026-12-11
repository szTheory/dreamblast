# Phase 25: Bounded ELF32 Parser and Flatten - Context

**Gathered:** 2026-12-09
**Status:** Ready for planning

<domain>
## Phase Boundary

Deliver the separate portable `dreamblast-elf` loader module
(`loader/dreamblast_elf.{h,c}`): a pure, allocation-free function that turns
untrusted ELF32 bytes plus profile-derived limits into one contiguous flat image
or a single stable, attributable refusal that changes nothing. The phase includes
the loader's own 350-line counted bound (warn 315), the deterministic
refusal/positive/sweep corpus and the about-14-mutant lane.

The phase does not include the boot profile, stub ledger or consumer lane
(Phase 26), and does not include the canonical-check inventory, sanitizer/Linux
budget, debt triage or exact-artifact closeout (Phase 27). `db_load` stays the
single mutation site. Phase 25 adds the loader module and its re-validation
contract, not a new public Core entry point or profile id.

</domain>

<decisions>
## Implementation Decisions

### Loader API and packaging
- Call shape is `dbelf_flatten(elf, len, limits, out, out_capacity, info)` returning `dbelf_status`, with a separate stable `dbelf_reason` in `info` and `dbelf_reason_name()` for text — **Reversibility:** costly — the signature, status enum and reason out-parameter are the installed SDK contract that Phase 26 consumers and any later LibFuturo adapter call.
- Separate `loader/dreamblast_elf.h`, installed and relocated as `dreamblast::elf`, with its own `DBELF_API_REVISION 1`; the Core public header stays untouched — **Reversibility:** costly — the installed target name, header path and revision are packaging contracts; moving them later breaks consumers and the consumer lane.
- `dbelf_limits {ram_base, ram_size, image_max}` is taken from `db_profile`; the loader itself requires the window inside P1 and refuses segments overlapping `[ram_base, ram_base+0x4000)` — **Reversibility:** costly — callers and Phase 26 profiles are written against this struct and rule.

### Refusal reason vocabulary
- The reason enum has 25 stable members: NONE, TOO_SMALL, TOO_LARGE, BAD_MAGIC, BAD_CLASS, BAD_ENDIAN, BAD_TYPE, BAD_MACHINE, BAD_VERSION, BAD_EHSIZE, BAD_PHENTSIZE, BAD_PHNUM, UNSUPPORTED_FLAGS, BAD_PHDR_TABLE, UNSUPPORTED_SEGMENT, SEGMENT_FILE_BOUNDS, FILESZ_GT_MEMSZ, OUTSIDE_RAM, RESERVED_REGION, SEGMENT_OVERLAP, SPAN_TOO_LARGE, ODD_ADDRESS_OR_LENGTH, ENTRY_OUTSIDE, NO_LOAD_SEGMENT, VADDR_PADDR_MISMATCH; refusal rows are derived from the enum, never hand-pinned — **Reversibility:** costly — the names are printed by consumers, pinned by suites and referenced by the Phase 26 stub ledger and Phase 27 exact-artifact record.
- `dbelf_reason_name` returns the lowercase snake_case suffix (for example `bad_magic`); `reason_file_offset` is the byte offset of the offending field or program-header record, or `elf_length` when the fault is "too short" — **Reversibility:** costly — the string form and offset meaning are part of the public refusal contract.

### Verification inventory and loader bound
- Five suites: `elf_loader_state` (portable), `elf_loader_provenance` (portable), `elf_loader_bound` (portable), `elf_mutation_lane` (portable), `elf_consumer_contract` (local); inventory 78 = 56 + 22 — **Reversibility:** costly — the names, tier split and inventory arithmetic are pinned across CMakeLists, required-suites.json, the qualification sets, the tier-contract ledger and public docs.
- Counted tree is tracked `loader/*.h` plus `loader/*.c` with the Core newline rule; stop 350, warn 315; stages `p25-gate`, `p25-tracer`, `p25-final` print `LINE CHECK`, with no-overlap, no-smuggling, no-dodge and no-stale-record controls — **Reversibility:** costly — the recorded stages and counted tree define the milestone's bound claim and its anti-metric-game controls.
- Corpus counts are 36 rows (26 refusal + 10 positive), 3 sweeps and 14 mutants, all derived mechanically from the enum and tables and pinned — **Reversibility:** costly — the counts are recorded in the exact-artifact evidence and changing them changes the qualification claim.

### Decided autonomously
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

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- `db_load` and `db_reset` in `src/dreamblast.c:358-386` — the single mutation site; re-validates span, entry and capacity; a refusal preserves state.
- `db_profile` in `include/dreamblast/dreamblast.h:63-71` — carries `ram_base`, `ram_size`, `entry`, `stack`, `image_max` and `initial_gpr`; the limits source.
- `tests/test_core_bound.py` — the bound-check shape to mirror (stop/warn, `LINE CHECK` stages, `--record`/`--live`, controls).
- `tests/mutation_lane.py` and `tests/test_holly_mutation_lane.py` — the mutant-lane pattern (plain `cc -O1`, exact-once anchors, workers, `FAIL group=… case=…`).
- `tools/linux_portable.py` — `tracked_core_lines()` and `CORE_LIMIT`; the loader must stay outside this list.
- `tests/required-suites.json` schema 2 (73 = 52 + 21) and the hard-coded sets in `tests/test_scene_qualification.py` — the six coordinated edits Phase 27 completes.

### Established Patterns
- Pure plan-then-commit; refusals before mutation; `uint64_t` difference-form arithmetic.
- Deterministic table-driven rows; every refusal row names its reason; every mutant names the reason it must stop producing.
- Project-original fixtures synthesized at test time; no committed binaries.
- C17, extensions off, `-Wall -Wextra -Wpedantic -Werror`.

### Integration Points
- `db_load` re-validation in Phase 25; the new profile id and boot state in Phase 26; suite inventory in Phase 27.
- `loader/` builds as `dreamblast::elf` and is linked by `elf_loader_state` and, in Phase 26, the installed/relocated consumer.

</code_context>

<specifics>
## Specific Ideas

- The v0.8 game plan's resolved contradictions and the owner decisions of 2026-12-09 are binding: module placement, 128 KiB profile, new profile id and `DB_API_REVISION` 8 (Phase 26), docs-only stub ledger.
- The reports' counter-examples are named controls: dcload section loading, QEMU `p_filesz > p_memsz`, libelfin sum-overflow.
- Phase 25 must not rewire `outside_program.py`; the serial example keeps its `objcopy` path and the divergence is recorded in the Phase 26 disposition table.

</specifics>

<deferred>
## Deferred Ideas

- Boot profile, stub ledger and consumer lane → Phase 26.
- Canonical-check inventory, sanitizer/Linux budget, debt triage and exact-artifact closeout → Phase 27.
- General ELF, images over 128 KiB, non-SH or big-endian ELF, KOS runtimes, gating libFuzzer, CCR read-back and syscall-slot installation → out of this milestone.

</deferred>
