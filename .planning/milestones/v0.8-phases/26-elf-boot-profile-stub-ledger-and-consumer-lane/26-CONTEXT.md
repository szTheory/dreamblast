# Phase 26: ELF Boot Profile, Stub Ledger and Consumer Lane - Context

**Gathered:** 2026-12-09
**Status:** Ready for planning

<domain>
## Phase Boundary

Give the flat loader a named boot state and a consumer path. This phase adds the
`dreamcast-direct-load-elf` profile (PC = entry, SR `0x400000F0`, VBR 0, FPSCR
`0x00040000`, SP `0x8CFFFFFC`, GPRs 0, PR `DB_PROGRAM_EXIT`, T 0), the 128 KiB
profile window `0x8C010000-0x8C030000` with a retained image sized from the
profile, the reserved `[0x8C000000,0x8C004000)`, `DB_API_REVISION` 8, a
documented per-stub citation ledger, and installed/relocated SDK consumers that
load a toolchain-built ELF to the same machine state as the flat-binary path.

It does not add general ELF support, device-behaviour changes (CCR read-back,
syscall-slot installation), a KOS/retail/BIOS/disc claim, or the Phase 27
exact-artifact closeout. The outside serial example keeps its `objcopy` path.

</domain>

<decisions>
## Implementation Decisions

### Boot profile and API
- New `dreamcast-direct-load-elf` profile with the owner-settled boot state: PC = `e_entry`, SR `0x400000F0`, VBR 0, FPSCR `0x00040000` (round-to-nearest, DN=1), SP `0x8CFFFFFC`, GPRs 0, PR `DB_PROGRAM_EXIT`, T 0; every deviation from the SH-4 reset value is documented — **Reversibility:** costly — it is a public profile id and a new boot-state contract that consumers and the API revision depend on.
- Profile window is `0x8C010000-0x8C030000` (128 KiB) and the retained image is sized from the profile, so a guest with non-empty `.bss` in the standard layout loads; `[0x8C000000,0x8C004000)` is loader-owned and overlapping segments are refused — **Reversibility:** costly — the window, reserved region and retained-image sizing are profile/API contract.
- Adding the profile id is additive and sets `DB_API_REVISION` to 8; the scene, program, video and diagnostic profiles behave exactly as before — **Reversibility:** costly — the public revision and profile behavior are consumed across the SDK.
- A top-level `rts` under the ELF profile stops as program return; reset and load restore the declared boot state; two loads of the same ELF produce equal machine state — **Reversibility:** costly — these are the profile's observable postconditions.

### Stub ledger
- The ledger is `tests/fixtures/sh4/elf_stub_literals.json`, with address, width, access, declared behaviour, citation, grade and test id per row; a row without a citation or test fails the check — **Reversibility:** costly — the file path, schema and pin are a provenance contract.
- The ledger is enforced by `elf_loader_provenance` with one ledger pin, not a separate check — **Reversibility:** costly — it decides which suite owns the ledger and how the pin is recorded.
- The ledger documents current behaviour only (syscall slots are zero because RAM is zeroed on load/reset; CCR is store-only; P4 rows as modelled); no device behaviour changes in v0.8 — **Reversibility:** costly — it bounds what the ledger may claim and forbids device changes.

### Consumer lane and inventory
- Installed and relocated SDK consumers read a toolchain-built ELF, flatten and load it, and produce a machine-state hash equal to the existing flat-binary path for the same guest; each consumer's malformed path (bad magic, truncated program-header table) returns the documented reason with `db_inspect` and RAM byte-identical — **Reversibility:** costly — these are the consumer evidence and equality claim.
- The consumer suite is `elf_consumer_contract` (local tier, macOS-only); it is registered in Phase 26 to reach 78 = 56 + 22, with Phase 27 owning the final ledger pin and exact-artifact evidence — **Reversibility:** costly — the suite name, tier and inventory arithmetic are pinned across the canonical check.
- The portable fixture is synthesized in-suite from project-original bytes; malformed fixtures are byte mutations generated at test time; the only toolchain ELF is built into ignored scratch and read, hashed and discarded; no ELF or flat binary is committed — **Reversibility:** costly — the fixture posture and rights record are part of the phase evidence.
- The outside serial example keeps its `objcopy` path in v0.8; the ELF/flat divergence is recorded in the disposition table and no admitted evidence is re-qualified — **Reversibility:** costly — rewiring would change admitted evidence.

### Decided autonomously
- [Profile] Q: "Boot state values" → Selected: "PC entry, SR 0x400000F0, VBR 0, FPSCR 0x00040000, SP 0x8CFFFFFC, GPRs 0, PR DB_PROGRAM_EXIT, T 0" — owner-settled v0.8 choice; changing it is additive
- [Profile] Q: "FPSCR rounding" → Selected: "Round-to-nearest, DN=1; document the deviation from the SH-4 reset value" — one declared constant
- [Profile] Q: "Reserved region" → Selected: "Refuse segments overlapping [0x8C000000, 0x8C004000)" — loader-local rule tied to the profile window
- [Fixtures] Q: "Toolchain ELF" → Selected: "Build into ignored scratch, read and hash it, commit nothing" — test-only change
- [Consumers] Q: "Malformed rows" → Selected: "Bad magic and truncated program-header table, machine and RAM byte-identical after the call" — test-only change
- [Consumers] Q: "Platform scope" → Selected: "macOS-only local tier; say so publicly" — tier placement is already pinned
- [Ledger] Q: "Row grades" → Selected: "M (manual), C (community), E (emulator corroboration), K (KOS/dcload), S (declaration), each cited and tested" — one schema

### Claude's Discretion
- Internal helper layout, ledger row ordering, consumer harness structure and the exact malformed-fixture construction are Claude's discretion within the accepted contracts.

</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- `db_get_profile`, `db_create` and `initialize` in `src/dreamblast.c` — profile registration, machine allocation and boot-state setup; the new profile and retained-image sizing attach here.
- `db_load` and `db_reset` — the single mutation site and replay path; the ELF profile reuses them.
- `loader/dreamblast_elf.{h,c}` — the Phase 25 flatten contract; the profile consumes its `dbelf_limits` and `dbelf_image`.
- `tools/compiled_artifact.py` — the toolchain guest build, `guest.elf` in scratch and the flat `objcopy` path; the consumer lane reads `guest.elf` without committing it.
- `tests/test_outside_consumers.py` — installed/relocated consumer pattern, stale-metadata and foreign-archive controls.
- `tests/test_elf_loader_metadata.py` — provenance suite and ledger pin pattern.

### Established Patterns
- Project declarations over hardware claims; every boot value documented with its source.
- No committed ELF or binary; synthesize at test time or keep in ignored scratch.
- Consumer equality is the claim: the ELF path's machine-state hash must equal the flat path's.
- A row without a citation or test fails the check.

### Integration Points
- `db_get_profile`/`db_create` and `initialize` (profile id, boot state, retained image).
- `loader/dreamblast_elf.*` limits (128 KiB window) and the reserved region.
- `tests/required-suites.json`, qualification sets, tier contract, ledger pin and docs (inventory to 78).
- Phase 27 consumes the ledger pin and exact-artifact evidence.

</code_context>

<specifics>
## Specific Ideas

- The v0.8 game plan's resolved contradictions are binding: new profile id, 128 KiB window, API revision 8, ledger documents current behaviour, keep `objcopy` for the serial example.
- The stub ledger cites the pinned `system_literals.json` rows where they exist and records the grade for each source.
- The consumer equality line is the phase's central claim; malformed rows prove the machine is untouched.

</specifics>

<deferred>
## Deferred Ideas

- CCR read-back, syscall-slot installation and reserved-region behaviour → separate device-behaviour milestone.
- Final 78-suite ledger pin and exact-artifact closeout → Phase 27.
- General ELF, ET_DYN, PT_INTERP/PT_DYNAMIC, sections/symbols, KOS/retail/BIOS/disc, native arm64 Linux, hosted CI compatibility claims → out of this milestone.

</deferred>
