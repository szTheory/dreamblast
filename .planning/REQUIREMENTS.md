# Requirements: Dreamblast v0.8 Bounded ELF32 Loader

**Defined:** 2026-12-09
**Core value:** Run Dreamcast software faithfully through one deterministic machine
with a clear usable host interface and evidence explaining its actual limits.
**Research:** [game plan](research/V08-GAME-PLAN.md), [SH-4 semantics](research/V08-ELF-SEMANTICS.md),
[security](research/V08-ELF-SECURITY.md), [API placement](research/V08-ELF-API-PLACEMENT.md),
[verification/rights/delivery](research/V08-ELF-VERIFICATION.md).
**Owner decisions (2026-12-09):** the parser is a separate portable module with its own 350-line bound; the ELF
profile window is 128 KiB so non-empty `.bss` in the standard layout loads; the boot state is a new profile id with
FPSCR round-to-nearest and `DB_API_REVISION` 8; the stub ledger documents current behaviour only.

## v0.8 Requirements

### Bounded ELF32 loader

- [x] **ELF-01**: A caller can pass untrusted ELF32 bytes plus profile-derived limits to a portable loader module that flattens accepted input to one contiguous image (lowest `p_vaddr` to highest `p_vaddr + p_memsz`, gaps and BSS tails zero-filled) and reports load address, entry, segment count and length; the module has no allocation, no I/O, no global state and no dependency on the machine.
- [x] **ELF-02**: The loader accepts only ELF32, little-endian, `ET_EXEC`, `EM_SH`, `PT_LOAD` and P1 addresses; it accepts the SH-4 machine class (`e_flags & 0x1f` in {9, 0xc, 0x10, 0x11, 0x12}), refuses PIC/FDPIC, ignores section headers entirely, and records the observed flags.
- [x] **ELF-03**: Every refusal is attributable to one stable reason with a file offset: too small or too large, magic, class, endianness, type, machine, version, header sizes, flags, program-header table, header count, unsupported segment, file bounds, `filesz > memsz`, outside RAM, overlap (including BSS tails), span over the cap, odd address or entry, entry outside executable file bytes, no load segment, and `p_vaddr != p_paddr`.
- [x] **ELF-04**: All bounds arithmetic is `uint64_t` difference-form; the span (`max_end - min_start`) is checked against the cap before any zero-fill; no input can cause an over-read, a wrap, or a write before full acceptance.
- [x] **ELF-05**: A refused call leaves the caller's output buffer and the machine byte-identical; a successful call is deterministic (the same bytes twice yield equal state) and independent of host endianness.
- [x] **ELF-06**: `db_load` remains the single mutation site and re-validates the flattened span; media replacement is another flatten plus load; reset replays the retained image.
- [x] **ELF-07**: The loader is a separately counted tree with its own stop (350 lines, warn 315) and controls proving no overlap with the Core list, no decode logic outside `loader/`, no bound raise while code moves, and no stale record.

### Named boot state and profile

- [ ] **BOOT-01**: A new profile `dreamcast-direct-load-elf` declares the boot state: PC = entry, SR `0x400000F0`, VBR 0, FPSCR `0x00040000` (round-to-nearest, DN=1), SP `0x8CFFFFFC`, GPRs 0, PR program-exit, T 0; every deviation from the SH-4 reset value is documented.
- [ ] **BOOT-02**: The profile window is `0x8C010000–0x8C030000` (128 KiB) and the retained image is sized from the profile, so a guest with non-empty `.bss` in the standard layout loads; `[0x8C000000, 0x8C004000)` is loader-owned and overlapping segments are refused.
- [ ] **BOOT-03**: Adding the profile id is an additive public API change and `DB_API_REVISION` becomes 8; the scene, program, video and diagnostic profiles behave exactly as before.
- [ ] **BOOT-04**: A top-level `rts` under the ELF profile stops as program return; reset and load restore the declared boot state; two loads of the same ELF produce equal machine state.

### Stub citation ledger

- [ ] **STUB-01**: A ledger file records every P4, syscall-slot and cable-port stand-in a loaded program can reach, with address, width, access, declared behaviour, citation, grade and test id; a row without a citation or test fails a check.
- [ ] **STUB-02**: The ledger documents current behaviour only (syscall slots are zero because RAM is zeroed on load/reset; CCR is store-only; P4 rows as modelled); no device behaviour changes in v0.8.

### Consumers and fixtures

- [ ] **CONS-01**: Installed and relocated SDK consumers read a toolchain-built ELF, flatten and load it, and produce a machine state hash equal to the existing flat-binary path for the same guest.
- [ ] **CONS-02**: Each consumer's malformed-file path (bad magic, truncated program-header table) returns the documented reason and leaves `db_inspect` and RAM byte-identical to before the call.
- [ ] **CONS-03**: The portable fixture is synthesized in-suite from project-original bytes; malformed fixtures are byte mutations generated at test time; no ELF or flat binary is committed, and a provenance control scans tracked files for unlisted binaries.
- [ ] **CONS-04**: The outside serial example keeps its `objcopy` path in v0.8; the ELF/flat divergence is recorded in the disposition table and no admitted evidence is re-qualified.

### Verification

- [ ] **VER-04**: Five suites join the canonical check (four portable, one local; inventory 78 = 56 + 22) with the six coordinated edits and a ledger pin in one commit; refusal rows, sweeps and mutants are derived mechanically from the final reason enum and tables.
- [x] **VER-05**: The deterministic corpus includes one refusal row per reason plus edge rows, positive rows (single segment, two segments with BSS, exact capacity, stripped file, double-load equality, entry in the second segment, adjacent segments, odd `filesz`, flat/ELF hash equality), and three sweeps split into refusal prefixes and valid trailing-truncation prefixes.
- [x] **VER-06**: A loader mutation lane of about 14 named mutants, compiled against `loader/*.c` only, each dies to its named reason; the suite fails if any mutant survives.
- [ ] **VER-07**: The sanitizer tests-stage addition is measured at `p25-gate`; 180 s is kept if the measured addition fits the headroom, otherwise the cost is presented to the owner before any bound change; the Linux portable run includes the four portable loader suites and keeps `CORE_LIMIT` 3150.

### Quality, debt and closeout

- [ ] **QUAL-21**: Carried debt is triaged (P18-WR-04, WR-08, WR-09, P19-IN-04, alias/`read_bus`, the Linux translated bound, public-text corrections); the public-text corrections are fixed before FINAL REF; every deferred item keeps a trigger and owner.
- [ ] **QUAL-22**: Final exact-artifact qualification records FINAL REF, the product-only identity pair, Core and loader freeze hashes, totals and bounds, inventory/rows/sweeps/mutants, per-configuration `check.json` and JUnit hashes, stage seconds, the timeout bound, consumer equality lines and the Linux record; runs are serial and background-only.
- [ ] **QUAL-23**: Independent review, phase verification, integration audit and local archive pass; the milestone is tagged locally; nothing is published; check and delivery-wait costs are recorded.

## Future Requirements

- General ELF: `ET_DYN`, `PT_INTERP`, `PT_DYNAMIC`, sections, symbols and relocation.
- Images over 128 KiB, non-SH or big-endian ELF, KOS/Newlib runtimes, BIOS/disc/GD-ROM boot, retail software.
- CCR read-back, syscall-slot installation and reserved-region behaviour as a separate device-behaviour milestone.
- Native arm64 Linux, hosted CI, signing and LaunchServices delivery.

## Out of Scope

| Feature | Reason |
|---|---|
| KOS, retail, BIOS or disc compatibility claim | The loader is a bounded parser, not a runtime or compatibility layer |
| Committing any ELF, flat binary or downloaded content | Rights posture: `redistribution: not-authorized-pending-owner-decision` stays closed |
| Rewiring the outside serial example to ELF | Changes admitted evidence and re-qualifies its consumers for no milestone requirement |
| Device-behaviour changes (CCR read-back, syscall slots) | Owner chose documentation-only ledger scope for v0.8 |
| Public release, license choice, hosted CI | Existing owner authority boundaries |
| Hardware-accuracy claim | Boot values and stubs are declared from cited sources, not measured on hardware |

## Traceability

| Requirement | Phase | Status |
|-------------|-------|--------|
| ELF-01 | Phase 25 | Complete |
| ELF-02 | Phase 25 | Complete |
| ELF-03 | Phase 25 | Complete |
| ELF-04 | Phase 25 | Complete |
| ELF-05 | Phase 25 | Complete |
| ELF-06 | Phase 25 | Complete |
| ELF-07 | Phase 25 | Complete |
| BOOT-01 | Phase 26 | Pending |
| BOOT-02 | Phase 26 | Pending |
| BOOT-03 | Phase 26 | Pending |
| BOOT-04 | Phase 26 | Pending |
| STUB-01 | Phase 26 | Pending |
| STUB-02 | Phase 26 | Pending |
| CONS-01 | Phase 26 | Pending |
| CONS-02 | Phase 26 | Pending |
| CONS-03 | Phase 26 | Pending |
| CONS-04 | Phase 26 | Pending |
| VER-04 | Phase 27 | Pending |
| VER-05 | Phase 25 | Complete |
| VER-06 | Phase 25 | Complete |
| VER-07 | Phase 27 | Pending |
| QUAL-21 | Phase 27 | Pending |
| QUAL-22 | Phase 27 | Pending |
| QUAL-23 | Phase 27 | Pending |
