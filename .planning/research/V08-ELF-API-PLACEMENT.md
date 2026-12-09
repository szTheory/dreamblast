# V0.8 ELF32 loader placement and API (native API / host / adopter-DX lens)

**Date:** 2026-12-06. Labels: [OBS] read in this repo or the sibling checkout this session, [INF] inferred, [BG]
background knowledge of other projects, not re-verified this run (no web checks were made), [UNK] unknown.
Nothing here replaces discuss-phase.

## Evidence read

- [OBS] The Core loads one contiguous, even-length span: `db_load(machine, bytes, length, load_address, entry)`.
  It copies the span, retains it for `db_reset`, caps it at `image_max` (65,536 in the program profile), requires
  the span inside profile RAM (`0x8c000000` base) and the entry inside the span. Every refusal returns
  `DB_INVALID_ARGUMENT` and preserves the active state. Machine state is never aliased to host memory.
- [OBS] Today's ELF is already produced by the pinned toolchain and flattened with `sh-elf-objcopy -O binary`
  (`tools/compiled_artifact.py`). The Comstedt examples are fetched, assembled, and admitted by
  `tools/outside_program.py`; consumers pass flat bytes plus `--load/--entry`. The host already owns file reads.
- [OBS] The public header carries `db_profile` with `ram_base`, `ram_size`, `entry`, `stack`, `image_max` and
  `initial_gpr`. A loader can take its limits from that struct instead of hard-coding constants.
- [OBS] The Core is 3,003 of 3,500 lines (src plus include, counted by `tests/test_core_bound.py`), so headroom
  is 497 lines. PVR/TA, AICA, disc and timing work still have to fit in it.
- [OBS] LibFuturo (checkout at `621411d`, 2026-12-04): `lf_load` takes one borrowed opaque blob
  (`content_data`, `content_size_bytes`) plus an optional profile-defined `configuration_id`; the implementation
  owns any retained copy. There is no entry address, no segment list and no program-loading concept, and no
  Dreamcast profile. [UNK] No newer upstream state was checked. The fit holds either way: an adapter can accept
  ELF bytes as the blob, flatten inside the adapter, and name the boot state through the profile or
  `configuration_id`. That is a better fit than a flat image, which would need the load address and entry
  smuggled into the configuration string.

## Alternatives

| | A. Core call `db_load_elf` (API 8) | B. Separate non-Core module | C. Build-time converter | D. Host-side only |
|---|---|---|---|---|
| Core lines | +170 to +230 (3,170 to 3,230) | 0 to +40 | 0 | 0 |
| Runtime untrusted-input parser | in Core | in SDK module | none | every host |
| Meets "load a built ELF as bounded untrusted input" | yes | yes | no, that is today's objcopy path | no, not shared or verified |
| Refusal postcondition | Core state preserved | trivially no machine involved | not applicable | per host, unverified |
| Reset/media replacement | needs a multi-segment retain, or flatten internally | unchanged | unchanged | unchanged |
| LibFuturo adapter | one call | adapter calls module then `db_load` | adapter needs pre-flattened input | adapter reimplements |
| Adopter calls | 1 | 2 | 1 (plus build step) | N, own parser |

**Why not C:** `objcopy -O binary` silently picks LMA or VMA, fills gaps, and drops trailing bss. These are the
loader-semantics decisions the milestone must make visible and negative-test. A converter hides them and gives
adopters no error reason.

**Why not D:** this is the Unicorn lesson [BG]. Unicorn exposes memory mapping and no loader, so each project
(and Qiling-style frameworks) re-implements ELF loading with its own bugs. The project's rule that the machine
takes bytes does not mean every host parses containers.

**A versus B:** A is the simplest adopter call, but it spends roughly 40 percent of the remaining Core headroom on
container parsing. That is not machine behavior, and it is the most size-sensitive code to grow later. QEMU keeps
`load_elf()` as a board-agnostic helper that returns entry and low/high addresses, and the board sets CPU state
[BG]. QEMU's `-device loader` and libretro's `retro_game_info` (host passes a blob, the core owns its copy)
point the same way: parse-to-image is a helper, boot state is machine or board policy [BG]. Moving code out of
the counted tree only to dodge a line limit would be a metric game, so B must carry its own visible bound.

## Recommendation: B, a small portable-C module `dreamblast-elf`

**Placement.** New tree `loader/` (`loader/dreamblast_elf.h`, `loader/dreamblast_elf.c`), installed and relocated as
a separate static target `dreamblast::elf`. It has no dependency on `db_machine`, no allocation, no I/O, and no
global state. It is a pure function from untrusted bytes to a flat image, so it can be fuzzed and mutated without a
machine. It gets its own recorded stop (suggest 350 lines, warn at 90 percent) in a second check beside
`test_core_bound.py`. The Core public header stays frozen and `DB_API_REVISION` stays 7. The module has its own
`DBELF_API_REVISION 1`. If discuss-phase wants a single revision number, revision 8 would be a no-op bump, which is
worse.

**API sketch.**

```c
typedef enum dbelf_status { DBELF_OK = 0, DBELF_INVALID_ARGUMENT, DBELF_REFUSED, DBELF_CAPACITY } dbelf_status;
typedef enum dbelf_reason {          /* stable names via dbelf_reason_name() */
  DBELF_NONE = 0, DBELF_TOO_SMALL, DBELF_BAD_MAGIC, DBELF_NOT_ELF32, DBELF_NOT_LITTLE_ENDIAN,
  DBELF_NOT_EXEC, DBELF_NOT_SH, DBELF_BAD_PHDR_TABLE, DBELF_TOO_MANY_PHDRS, DBELF_UNSUPPORTED_SEGMENT,
  DBELF_SEGMENT_FILE_BOUNDS, DBELF_FILESZ_GT_MEMSZ, DBELF_OUTSIDE_RAM, DBELF_SEGMENT_OVERLAP,
  DBELF_SPAN_TOO_LARGE, DBELF_ODD_ADDRESS_OR_LENGTH, DBELF_ENTRY_OUTSIDE, DBELF_NO_LOAD_SEGMENT,
  DBELF_VADDR_PADDR_MISMATCH
} dbelf_reason;
typedef struct dbelf_limits { uint32_t ram_base, ram_size, image_max; } dbelf_limits;  /* from db_profile */
typedef struct dbelf_image {
  uint32_t load_address, entry, segments; size_t length;      /* valid on OK */
  dbelf_reason reason; uint32_t reason_file_offset;           /* set on every call */
} dbelf_image;
dbelf_status dbelf_flatten(const uint8_t *elf, size_t elf_length, const dbelf_limits *limits,
                           uint8_t *out, size_t out_capacity, dbelf_image *info);
const char *dbelf_reason_name(dbelf_reason reason);
```

**Host usage.** Read the file, call `dbelf_flatten` into a caller-owned buffer of at least `image_max`, then call
`db_load(machine, out, info.length, info.load_address, info.entry)`. A helper in the SDK samples, not the API, shows
the two-step.

**Contract.**
- Two-pass: validate everything with `uint64_t` arithmetic first, write `out` only after full acceptance. On any
  refusal `out` is untouched, `info` carries reason and offset, and no state anywhere changes.
- Only `ET_EXEC`, `EM_SH`, ELF32, little-endian, `PT_LOAD` segments. Section headers, symbols and notes are ignored,
  because they are untrusted and unneeded. `PT_DYNAMIC`, `PT_INTERP` and `PT_TLS` are refused, not skipped.
- Segments are merged into one flat span from the lowest segment start to the highest segment end, with gaps and
  bss zero-filled. The span must fit `image_max` and RAM. Overlap is refused. This keeps the Core's retained image
  and `db_reset` unchanged.
- `db_load` stays authoritative: it re-checks everything. A caller who passes the wrong limits cannot gain
  anything, only a refusal from `db_load`. This blunts the two-call footgun of mismatched limits.
- The ELF file is not retained. Media replacement is another flatten plus `db_load`. A refused flatten never reaches
  `db_load`, and a refused `db_load` preserves the running machine.

**Boot state.** Name it through the profile, not a call parameter. Reuse `dreamcast-direct-load-program` unless
discuss-phase needs a differing SR/FPSCR/VBR/stack. Then add one new profile id, which is an additive Core change
of about +20 to +40 lines. A call parameter would let hosts invent unreproducible boot states, would not map to
LibFuturo's `configuration_id` or profile model, and would make mutants harder to pin. The stub ledger (P4,
ROM-call and cable-port stand-ins) is a document plus the existing declared Core rules. It is not part of the
loader.

**Core-line impact.** 0 (program profile reused) to +40 (one boot-state profile or constants), landing at
3,003 to 3,043 of 3,500. The loader module is an estimated 170 to 230 lines against its own stop of 350.

## Comstedt and other outside programs

`outside_program.py` keeps the fetch, hash, size and statement admission, but assembles with `sh-elf-as` and
`sh-elf-ld` to an ELF and stops there. The objcopy step goes away. The tool records the ELF hash plus the
`dbelf_image` report (segments, span, entry). Nothing downloaded or built from it is committed. Committed ELF
fixtures are limited to project-original guests, and malformed fixtures are generated at test time by byte-edit
mutation of those originals, which satisfies the rights rule. A linker script placing text at `0x8c010000` is
needed, and its output must match the program profile's entry (see the discuss-phase confirmations).

## Patterns, anti-patterns, footguns

- Pattern: parse-to-image as a pure, allocation-free function; reason enum plus file offset; refusal-preserves rules
  mirroring `db_load`; test by reason, not by status alone. Every negative control and mutant names the reason it
  should produce, so a wrong-reason refusal fails (the project's mutation-lane style).
- Anti-pattern: a Core call that takes a path (breaks host-owns-filesystem) or one that retains the ELF and
  re-parses on reset (second source of truth).
- Footgun: trusting `p_memsz` or `p_offset + p_filesz` in 32-bit arithmetic (wrap); accepting `p_vaddr != p_paddr`
  silently; aliasing P1/P2/physical addresses (`0x8c`, `0xac`, `0x0c`) so one guest is accepted under three names;
  trusting `e_phentsize` and `e_phnum` for table bounds; zero-length segments hiding the entry; entry outside any
  loaded segment; a flattened span that quietly spans gigabytes of zero fill (the 64 KB cap prevents it).
- Footgun: reading section headers "to find .bss". Use segment `memsz` only.
- Footgun: reporting reasons that are free text in the Core's refusals; keep the enum stable and versioned.

## Decisions discuss-phase must still confirm

1. Placement B and its own visible bound (350 lines, a second recorded check), versus A if the owner prefers one call
   and accepts roughly +200 Core lines. This is the one owner-level choice. Recommendation: B.
2. Use `p_paddr` or `p_vaddr` as the load address. Recommendation: require equal and refuse a mismatch.
3. Canonical addresses: accept only the P1 `0x8c...` form already used by the profiles. Refuse P2 and physical aliases.
4. Whether `.data`/`.bss` beyond one contiguous span are in scope, and whether the 64 KB `image_max` rises for ELF.
   Recommendation: keep 64 KB and zero-fill gaps.
5. Reuse the program profile versus a new profile id for the ELF boot state (SR, FPSCR, VBR, SP). It decides whether
   the Core grows by 0 or about 40 lines.
6. Whether the public header and docs gain a pointer to the module (a header edit counts toward the Core bound) or
   the module is documented only in SDK docs. Recommendation: docs only.
7. Whether the second consumer set (installed and relocated) gets a fuzz corpus lane. Recommendation: yes, a
   deterministic byte-mutation sweep over one original ELF, no network.
8. Whether the Linux portable lane must run the loader suite. Recommendation: portable tier, no local toolchain.
9. LibFuturo: no adapter is promised. Note the loader as an adapter-ready seam only.

## Confidence

Repo and sibling-header observations: HIGH. Other-project lessons: MEDIUM, from background knowledge and not
re-verified. Line estimates: MEDIUM, no prototype built.
