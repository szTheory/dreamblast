# Phase 25: Bounded ELF32 Parser and Flatten - Discussion Log

> **Audit trail only.** Do not use as input to planning, research, or execution agents.
> Decisions are captured in CONTEXT.md — this log preserves the alternatives considered.

**Date:** 2026-12-09
**Phase:** 25-bounded-elf32-parser-and-flatten
**Areas discussed:** Loader API and packaging, Refusal reason vocabulary, Verification inventory and loader bound

---

## Loader API and packaging

| Option | Description | Selected |
|--------|-------------|----------|
| `dbelf_flatten(elf, len, limits, out, out_capacity, info)` + separate `dbelf_reason` + `dbelf_reason_name()` | Status/reason split; two-pass; caller-owned output | ✓ |
| One return code conflating status and reason | Fewer symbols, weaker attribution | |
| Core `db_load_elf` entry | Simplest adopter call, but spends Core headroom and mixes container parsing into the machine | |
| Separate `loader/dreamblast_elf.h`, installed as `dreamblast::elf`, own `DBELF_API_REVISION 1` | Core header untouched; module carries its own contract | ✓ |
| Declare it in the Core public header | One header for adopters, but counts against the Core bound | |
| `dbelf_limits` from `db_profile`, P1-only, reserved `[ram_base, ram_base+0x4000)` | Profile-derived limits with loader-enforced address rule | ✓ |
| Hard-code `0x8C…` or caller-supplied reserved range | Less coupling to profiles, more duplicated policy | |

**User's choice:** Accept all (recommended answers)
**Notes:** The three hard-to-reverse answers were accepted together; no changes requested.

---

## Refusal reason vocabulary

| Option | Description | Selected |
|--------|-------------|----------|
| 25 stable reasons, derived rows | One name per refusal; rows derived mechanically from the enum | ✓ |
| Collapse header-field reasons into one `BAD_HEADER` | Smaller enum, weaker per-field attribution | |
| Core status codes instead of a reason enum | Reuses existing statuses, loses stable names | |
| Lowercase snake_case names, byte-offset attribution | `"bad_magic"`; offset of the offending field/record or `elf_length` when too short | ✓ |
| Upper-case enum names; structured (section, index) | Closer to the enum spelling, more structured but less file-offset friendly | |

**User's choice:** Accept all (recommended answers)
**Notes:** The 25-name set and the name/offset semantics were accepted together.

---

## Verification inventory and loader bound

| Option | Description | Selected |
|--------|-------------|----------|
| Five suites, 78 = 56 + 22 | Four portable loader suites plus the local consumer lane | ✓ |
| Four suites by folding the bound check into provenance | Saves one inventory slot, couples two concerns | |
| Track `loader/*.h` + `loader/*.c`, stop 350, warn 315, stages p25-gate/p25-tracer/p25-final | Separate counted tree with its own visible bound | ✓ |
| Count only `.c`, or include tests | Smaller or larger total, different meaning | |
| 36 rows (26 refusal + 10 positive), 3 sweeps, 14 mutants | Counts derived from the enum and tables | ✓ |
| Fewer rows or no sweep gate | Cheaper, weaker untrusted-input claim | |

**User's choice:** Accept all (recommended answers)
**Notes:** Suite inventory, counted tree and corpus counts were accepted together.

---

## Claude's Discretion

- Internal helper layout, field-offset table structure, test-module structure and the C/Python test split within the accepted contracts.

## Decided autonomously

[auto] [Acceptance] — Q: "e_flags policy" → Selected: "Accept machine class (e_flags & 0x1f) in {9, 0xc, 0x10, 0x11, 0x12}; refuse PIC (0x100) and FDPIC (0x8000); record the observed value" (reversible technical — decided autonomously: one constant and one provenance row)
[auto] [Address model] — Q: "Segment address rule" → Selected: "Require p_vaddr == p_paddr, even, inside P1; refuse P2, physical, P4 and BIOS" (reversible technical — decided autonomously: loader-local predicate; adding a form later is additive)
[auto] [Segments] — Q: "Alignment and odd sizes" → Selected: "p_align 0, 1 or power-of-two only, no padding; even starts and entry; odd p_filesz accepted with one pad byte" (reversible technical — decided autonomously: loader-local check)
[auto] [Segments] — Q: "Zero-size and overlap" → Selected: "Ignore zero-memsz segments unless sole PT_LOAD; refuse overlap on [vaddr, vaddr+memsz) including BSS tails; adjacency passes" (reversible technical — decided autonomously: loader-local check)
[auto] [Entry] — Q: "Entry rule" → Selected: "Even, inside a PT_LOAD with PF_X and p_filesz > 0, inside file bytes not BSS" (reversible technical — decided autonomously: loader-local check)
[auto] [Arithmetic] — Q: "Span cap" → Selected: "max_end - min_start in uint64_t against the cap before any zero-fill; input length cap checked first" (reversible technical — decided autonomously: loader-local check)
[auto] [Limits] — Q: "Reserved region" → Selected: "Refuse segments overlapping [ram_base, ram_base + 0x4000)" (reversible technical — decided autonomously: loader-local rule tied to the limits window)
[auto] [Parsing] — Q: "Section headers" → Selected: "Never read e_shoff, e_shnum, e_shentsize or e_shstrndx; stripped files must load" (reversible technical — decided autonomously: removing a read later is local)
[auto] [Fixtures] — Q: "Fixture posture" → Selected: "Synthesize the valid ELF in-suite from project-original bytes; malformed fixtures by byte mutation at test time; commit no ELF or binary" (reversible technical — decided autonomously: test-only change)
[auto] [Sweeps] — Q: "Sweep shapes" → Selected: "Truncation sweep split into refusal prefixes and valid trailing-truncation prefixes; fixed header-byte (156) and phdr-byte (96) tables, no PRNG" (reversible technical — decided autonomously: test-only change)
[auto] [Budget] — Q: "Sanitizer posture" → Selected: "Measure the addition at p25-gate; keep 180 s if it fits the headroom, otherwise stop and present the measured cost before any bound change; never widen after a timeout" (reversible technical — decided autonomously: policy recorded, not a code change)

## Deferred Ideas

- Boot profile, stub ledger and consumer lane → Phase 26.
- Canonical-check inventory, sanitizer/Linux budget, debt triage and exact-artifact closeout → Phase 27.
- General ELF, over-128 KiB images, non-SH or big-endian ELF, KOS runtimes, gating libFuzzer, CCR read-back and syscall-slot installation → out of this milestone.
