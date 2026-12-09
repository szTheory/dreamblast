# V0.8 specialist: SH-4 ELF32 semantics, address model and named boot state

**Date:** 2026-12-09. **Lens:** what a built SH-4 ELF32 program contains and what the loader must honor to run it.
Labels: [OBS] read in this repo or observed by a local probe this session, [INF] inferred/recommended, [BG]
background confirmed by a fetched source but not re-derived here, [UNK] unknown. Nothing here edits source,
tests or planning state. Sibling lenses (placement/API, hardening) are referenced, not repeated.

**Evidence.** [OBS] `AGENTS.md`, `PROJECT.md` (v0.8), the V06/V07 reports, both `V08-ELF-*` siblings,
`dreamblast.h`, `src/dreamblast.c`, `src/db_internal.h`, `docs/compiled-guest.md`, `tools/compiled_artifact.py`,
`tools/outside_program.py`, `tools/sh4-toolchain.json`, `compiled.ld`, `system_literals.json`; local probes with
the pinned `build-phase9/prefix/bin/sh-elf-*` (`/tmp` outputs only): `readelf -h -l` on the retained guests,
`/tmp/elftest` builds for `.bss`/`.data`, `objcopy`/`cmp`, and an `e_flags` sweep. [BG] Web checks: QEMU, dcload,
KOS, SH7750 reset, BIOS syscall vectors, SH-4 ABI.

## 0. Verdict in eight lines

1. [OBS] The toolchain emits `e_flags` **0xc** for `-m4`/`-m4-single-only` and **0x11** for `-m4-nofpu`; it never
   emits `EF_SH4` (9). An exact-value pin rejects the project's own guests.
2. [OBS] Program headers are the load contract; never read section headers. dcload loads by section `sh_addr`, so
   a stripped binary loads as nothing [BG].
3. [OBS] `p_vaddr == p_paddr == 0x8c...` in every artifact. Require equality and P1; refuse P2, physical, P4, BIOS.
4. [OBS] Flattening lowest start to highest `memsz` end with zero-filled gaps reproduces today's `objcopy` bytes
   for the 1,552-byte video guest (1,204 gap bytes, all zero), but `objcopy` drops `.bss`: a bss probe gives a
   56-byte binary and a 65,796-byte true span.
5. [OBS] That span collides with the 64 KiB `image_max`: the project's linker script puts `.bss` at `0x8C020000`,
   so any non-empty bss gives `0x10104` = 65,796 bytes. Cap and layout cannot both stand.
6. [OBS] Boot state is a declaration, not reset: project SR `0x400000F0` vs SH-4 reset `0x700000F0` [BG]; project
   FPSCR `0x00040001` (round toward zero), but compiled code assumes round-to-nearest.
7. [BG] BIOS call slots are RAM words at `0x8C0000B0`–`0x8C0000E0`, installed by the boot ROM, not ROM addresses.
   Leave them zero; a call then faults at 0 with the guest PC visible.
8. [INF] One new profile id is justified on semantics alone (FPSCR, PR, reserved low RAM, stub install).

## 1. SH-4 ELF ABI facts

| Field | Accepted value | Evidence |
|---|---|---|
| `EI_MAG`/`EI_CLASS`/`EI_DATA` | `7f 45 4c 46`, `ELFCLASS32`, `ELFDATA2LSB` | [OBS] all guest ELFs |
| `EI_VERSION`/`EI_OSABI`/`EI_ABIVERSION` | 1 / 0 (SYSV) / 0 | [OBS] |
| `e_type` | `ET_EXEC`; refuse `ET_DYN` (no relocation in scope) | [OBS] |
| `e_machine` | `EM_SH` = **42** | [OBS] `binutils-verified/include/elf/common.h:155` |
| `e_version` / `e_ehsize` / `e_phentsize` | 1 / 52 / 32; ignore `e_shentsize` | [OBS] |
| `e_entry` | virtual, inside a `PT_LOAD` with `PF_X` and `p_filesz > 0`, even | [INF] |

**`e_flags` is a machine class, not one constant.** Binutils defines `EF_SH_MACH_MASK 0x1f`, `EF_SH4 9`,
`EF_SH4A 12`, `EF_SH4_NOFPU 16`, `EF_SH4A_NOFPU 17`, `EF_SH4_NOMMU_NOFPU 18`, `EF_SH_PIC 0x100`,
`EF_SH_FDPIC 0x8000` [OBS `include/elf/sh.h:29-96`]; observed `0xc` for `-m4`/`-m4-single-only`/`-m4a` and
`0x11` for `-m4-nofpu`/`-m4a-nofpu`. [INF] Accept when `(e_flags & 0x1f)` is in `{9, 0xc, 0x10, 0x11, 0x12}`,
refuse PIC/FDPIC and other classes, record the value; a single-value pin needs a toolchain change this milestone
does not own. Images are SH-4A-marked though the CPU is an SH-4 (SH7091): SH-4A-only encodings must stop as
unsupported.

**Program headers from `sh-elf-ld` for a Dreamcast target** [OBS]:

| Image | `PT_LOAD`s | Shape |
|---|---|---|
| 172-byte tracer | 1 | `0x8c010000`, filesz=memsz=0xac, `R E`, align 0x80 |
| 804-byte float guest | 1 | `0x8c010000`, filesz=memsz=0x324, `R E` |
| 1,552-byte video guest | 2 | `0x8c010000` (0x14c), `0x8c010600` (0x10), both `R E` |
| probe with `.data` | 2 | `0x8c010000` filesz=memsz=0x38 `RWE`; bss `0x8c020000` filesz=**0** memsz=0x104 `RW` |

First `p_offset` is `0x80`; a bss segment can share it with text because it has no file bytes, so **overlap must
be checked on `[vaddr, vaddr+memsz)`, never on file ranges**. `.rodata`/`.data` merge into the executable
segment; there is no page-split recipe.

**Sections vs segments.** Only `PT_LOAD` matters. Section headers are untrusted, may be absent, and can disagree
with segments; never read `e_shoff`, `e_shnum`, `e_shentsize`, `e_shstrndx`, even to find `.bss` (use
`p_memsz - p_filesz`). `docs/compiled-guest.md` says ELF is "never passed to a general guest ELF loader"; v0.8
makes that false.

**Entry.** `e_entry` is virtual; QEMU rebases it when `p_vaddr != p_paddr` [BG], and this loader refuses that
case. The loader sets PC only: no synthesized C runtime, no FPSCR write beyond the profile value, no guest-visible
bss clear (the Core zeroes all 16 MiB on load and reset [OBS]).

## 2. Address model

SH-4 areas [BG, Renesas §3.3.1 as cited in `db_internal.h:163`]: P1 `0x80000000–0x9FFFFFFF` cached and P2
`0xA0000000–0xBFFFFFFF` uncached alias physical `0–0x1FFFFFFF`; P4 `0xE0000000–0xFFFFFFFF` (registers at
`0xFF000000`+). RAM is physical `0x0C000000` → P1 `0x8C000000`, P2 `0xAC000000`; BIOS ROM is physical 0 → P1
`0x80000000`, P2 `0xA0000000`. Correction for the hardening sibling: `0xA0...` is the BIOS alias; RAM's uncached
alias is `0xAC...`.

| Form | Project status | Recommendation |
|---|---|---|
| P1 `0x8C000000–0x8CFFFFFF` | `ram_base`/`ram_size` of scene, video, program [OBS] | **the only accepted segment range** |
| P2 `0xAC...` | fetch and PC-relative reads remapped by `alias_view`, program/video only [OBS] | accept as a run address; refuse as a load address |
| Physical `0x0C...` | only the Maple DMA descriptor path maps it to RAM [OBS] | refuse for segments |
| P4 `0xE0...`/`0xFF...` | exact registers only; everything else faults [OBS] | refuse for segments |
| `0xA0...` BIOS | unmapped | refuse; no BIOS image is loaded |

[INF] Require `p_vaddr == p_paddr`, both even and inside `[0x8C000000, 0x8CFFFFFF]`, span inside RAM; this fits
every Dreamcast linker script seen and QEMU's `p_paddr` convention. Reserve `[0x8C000000, 0x8C004000)` for
loader-owned stub state [BG boot map] and refuse overlapping segments, or a program clobbers the ledger's slots.

## 3. Segment flattening and what `db_load` forces

`db_load` accepts one contiguous even-length span inside RAM, at most `image_max` (65,536), with an even entry
inside, and re-copies it on reset [OBS `src/dreamblast.c:358-386`].

- **Span** = `[min(p_vaddr), max(p_vaddr + p_memsz))`, gaps and `memsz > filesz` tails zero-filled. Matches
  `objcopy` for file-backed segments [OBS: video guest 1,552 bytes, gap zero, `cmp` equal] and fixes what
  `objcopy` gets wrong [OBS: bss probe, 56-byte binary vs 65,796-byte span]. Flattening to
  `max(p_offset + p_filesz)` instead loses bss and mis-sizes the span.
- **Zero-size segments**: `ld` does not emit one here. [INF] Ignore (no bytes, no claim), record, refuse only if
  it is the sole `PT_LOAD`.
- **Overlap**: refuse any memory-range overlap, including a bss tail over another segment's bytes and identical
  segments; adjacency is a positive control. Never check file ranges.
- **Alignment**: `p_align` is 0x80 everywhere [OBS] and advisory. Validate 0/1/power-of-two; do not pad or align;
  do not require `p_offset ≡ p_vaddr (mod p_align)`.
- **Odd sizes**: odd `p_filesz` is legal (a 5-byte string). Require even starts and entry; round the span up with
  one zero byte. Refusing odd `p_vaddr` is a documented Core halfword limit, not an ELF rule.
- **The 64 KiB wall**: text at `0x8C010000` plus the project's own bss at `0x8C020000` gives 65,796 > 65,536
  [OBS arithmetic], so any ELF with non-empty bss in the standard layout is refused. [INF] Recommend (a) raise the
  ELF profile's `image_max` to 128 KiB (`0x8C010000–0x8C030000`) and size the retained image from the profile,
  matching the existing `__bss_end <= 0x8c030000` assertion; alternatives are (b) keep 64 KiB and require bss
  immediately after data, or (c) retain a segment list and re-flatten on reset. A KOS-like heap hole (bss at
  `0x8C800000`) gives a ~448 KiB span and stays refused: the profile text must say "segments must fit one
  contiguous window", not "ELF support".

## 4. Named boot state

Core today [OBS `initialize`, `db_get_profile`] vs SH-4 reset [BG] vs the de facto homebrew handoff (dcload
`go.s`: R15/PR/SR/VBR/FPSCR from data words, R0–R3 and R5–R14 zeroed, `jmp @r4`) [BG]:

| Item | Project now | SH-4 reset | dcload | ELF profile recommendation |
|---|---|---|---|---|
| PC | `e_entry` | `0xA0000000` | `e_entry` (P2 bit OR'd at execute) | `e_entry`, even, file-backed `PF_X` |
| SR | `0x400000F0` (MD=1, IMASK=15, FD=0) | `0x700000F0` (MD/RB/BL=1) | data word | keep `0x400000F0`; document RB/BL=0 as declared |
| VBR | 0 | 0 | data word | keep 0; no table; programs install their own |
| FPSCR | `0x00040001` (RZ, DN=1) | `0x00040001` | data word | **`0x00040000` (RN, DN=1)** |
| SP/R15 | `0x8CFFFFFC` | undefined | data word | keep; 4-byte aligned is the SH-4 ABI rule [BG] |
| R0–R14 | 0 | undefined | zeroed | 0 |
| PR | `0xFFFFFFF0` in program only | undefined | `e_entry` | `DB_PROGRAM_EXIT`, so top-level `rts` stops as program return |
| GBR/MACH/MACL/SSR/SPC/SGR/T | 0 | undefined | partly | 0 |
| RAM | zeroed, span copied | BIOS-installed | program copied | zeroed except span; `[0x8C000000,0x8C004000)` reserved |
| EXPEVT/INTEVT/TRA | 0 | EXPEVT=0x000 | unknown | 0 |

[INF] FPSCR is the load-bearing change: `-m4-single-only` code never writes it, so float results are whatever the
loader left; RZ would silently change every compiled computation, and the float guest passes today only because
it sets RN/RZ/RN itself. `0x00040000` keeps the Core's DN=1 policy and the ABI default rounding. Do not "fix" SP
to 8 bytes: 4-byte alignment is correct (`ST RM0197`), and `long long`/`double` are 4-byte aligned on this ABI.

**Declarable now:** PC, SR, VBR, FPSCR, SP, GPRs, PR, T, RAM contents, reserved region, absent syscall table,
absent MMU/TLB, unmodeled caches, the P4 rows below, the profile `image_max`. **[UNK]:** what SR/FPSCR/VBR the
real BIOS leaves at disc handoff; the exact dcload stack word; whether hardware executes from P1 or P2; CCR/cache
state at handoff; whether the BIOS table exists for every launch path. Claim none of these.

## 5. Per-stub citation ledger

Rows follow `system_literals.json` (document, number, revision, section/table/page, second reader) and carry a
width, direction and test id; a row without a citation or test fails a check. Grades: **M** Renesas manual;
**C** community-grade Dreamcast docs; **E** emulator corroboration only; **K** KOS/dcload; **S** declaration.

| Id | Address | W | Access | Declared behaviour | Citation | Grade |
|---|---|---|---|---|---|---|
| tra/expevt/intevt | `FF000020/24/28` | 32 | rw | stored value | SH7750 HW manual, exception chapter (pinned in `system_literals.json`) | M |
| tstr/tcor0/tcnt0/tcr0/ipra | `FFD80004/08/0C/10`, `FFD00004` | 8/32/32/16/16 | rw | synthetic TMU | manual, TMU/INTC chapters | M+S |
| ccr | `FF00001C` | 32 | w today | store accepted, read refused | manual, cache chapter | M |
| sci2 | `FFE80000`+8 offsets | 2/1/2/1/2/2/2/2 | rw | transmit capture only | manual, serial chapter | M |
| cable | `FF80002C` / `FF800030` | 32 / 16 | rw / r | VGA selected | Comstedt hardware page; KOS | C |
| holly/pvr | `A05F80xx`, `A05F69xx` | 32 | rw | named video tuples | Comstedt hardware page; Flycast | C+E |
| sysinfo | `8C0000B0` | 32 | r | slot zero: call faults at 0 | Comstedt syscalls page; Flycast `reios.cpp` | C+E |
| romfont | `8C0000B4` | 32 | r | slot zero, or the v0.7 stub if a named program needs it | same | C+E |
| flashrom | `8C0000B8` | 32 | r | slot zero | same | C+E |
| gd/misc, gd2, menu | `8C0000BC/C0/E0` | 32 | r | slot zero | same | C+E |
| pref | instruction | — | — | no-op outside the store-queue range | SH-4 Software Manual | M |
| sleep | instruction | — | — | tested unsupported stop | manual + project stop | M+S |

[INF] Make CCR read return the last written value — a cache-init sequence that saves CCR currently dies at the
first read. Zero the syscall slots after the span copy on load/reset and refuse segments overlapping the
reserved region, or a program's image overwrites the ledger's own slots. The font row stays conditional.

## 6. Precedents

- **QEMU** loads at `p_paddr`, rebases `e_entry` by `paddr - vaddr` when they differ, and heuristically handles
  memsz overlap for XIP kernels; a 2026 patch adds the `filesz > memsz` check [BG]. Refuse, do not guess.
- **dcload/dc-tool** uploads sections by `sh_addr`, jumps to `e_entry | 0xA0000000`, and `go.s` sets R15/PR/SR/
  VBR/FPSCR [BG]; the boot-state list is community-expected, section loading is a defect.
- **KOS** installs its own VBR and stack and uses the BIOS vectors for font/flash/GD [BG]; a KOS-linked ELF starts
  and stops at its first BIOS call. **Flycast/lxdream** hook the same `0x8C0000B0–0x8C0000E0` vectors by address
  [BG]: precedent for address-keyed stubs, where this project chooses trap-and-stop.

## 7. Decisions discuss-phase must still confirm

1. **Address rule:** `p_vaddr == p_paddr`, even, inside P1; refuse P2/physical/P4/BIOS. Recommend yes.
2. **`e_flags`:** accept machine class in `{9, 0xc, 0x10, 0x11, 0x12}`, refuse PIC/FDPIC, record the value.
3. **Span cap:** keep 64 KiB and refuse bss past `0x8C020000`, or raise the ELF profile to 128 KiB with a
   profile-sized retained image. Recommend 128 KiB.
4. **Reserved region:** `[0x8C000000, 0x8C004000)` loader-owned; overlapping segments refused.
5. **Boot-state home:** new profile id `dreamcast-direct-load-elf` vs extending the program profile. Recommend a
   new id: FPSCR, PR, reserved region and stub install differ, and the program profile declares FPU, video, input
   and interrupts unsupported, which would stop any float-using ELF.
6. **FPSCR:** `0x00040000` (RN, DN=1), documented as a deviation from SH-4 reset.
7. **PR:** `DB_PROGRAM_EXIT`, so a top-level `rts` yields `DB_STOP_PROGRAM_RETURN`.
8. **Syscall slots:** zero (call faults at 0, PC visible), font stub only if a named program needs it.
9. **CCR read:** model read-back versus keep the fault. Recommend read-back.
10. **Positive fixture:** the two-segment video guest as canonical, plus one project-built fixture with non-empty
    `.bss` to exercise `memsz > filesz` and the span cap.
11. **`p_align`/odd sizes:** power-of-two check only, no padding; even starts and entry; odd `filesz` accepted
    with one pad byte.

## Confidence

- ELF header/`e_flags`/program-header facts and flattening: **HIGH** (own artifacts, pinned tools).
- Address model and boot values: **HIGH** for repo values, **MEDIUM** for manual/dcload values (fetched
  summaries; page numbers not re-read).
- Ledger citations and span/profile recommendations: **MEDIUM** (two lineages; exact manual page per P4 row must
  be filled at plan time; line cost not prototyped).

## Sources

- Local: `sh-elf-readelf -h -l` on the three retained guest ELFs; `/tmp/elftest` probes; `objcopy`/`cmp`;
  `build-phase9/sources/binutils-verified/include/elf/{common.h,sh.h}`.
- QEMU `include/hw/elf_ops.h.inc`, `hw/core/loader.c`: https://github.com/qemu/qemu/blob/master/include/hw/elf_ops.h.inc
- dcload `dc-tool.c`, `go.s`: https://github.com/KallistiOS/dcload-ip ; https://www.dcemulation.org/phpBB/viewtopic.php?t=101373
- KOS: https://github.com/KallistiOS/KallistiOS (kernel/arch/dreamcast/kernel)
- SH7750 reset: Renesas SH7750 Hardware Manual R01UH0456EJ0702, Table 2.1 / §5.6.1 (secondary copies at
  manualslib, theretroweb).
- Syscall vectors: https://mc.pp.se/dc/syscalls.html; Flycast `core/reios/reios.cpp`; lxdream `src/bios.c`.
- Boot map: https://dreamcast.wiki/Boot_process. SH-4 ABI stack alignment: `ST RM0197`, 4-byte.
