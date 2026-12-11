# Phase 26: ELF Boot Profile, Stub Ledger and Consumer Lane - Discussion Log

> **Audit trail only.** Do not use as input to planning, research, or execution agents.
> Decisions are captured in CONTEXT.md — this log preserves the alternatives considered.

**Date:** 2026-12-09
**Phase:** 26-elf-boot-profile-stub-ledger-and-consumer-lane
**Areas discussed:** Boot profile and API, Stub ledger, Consumer lane and inventory

---

## Boot profile and API

| Option | Description | Selected |
|--------|-------------|----------|
| New `dreamcast-direct-load-elf` profile with the owner-settled boot state, 128 KiB window, retained image sized from the profile, reserved region, API revision 8 | Additive public profile; documents every deviation from SH-4 reset | ✓ |
| Reuse the program profile | No new profile id, but FPSCR/PR/reserved-region semantics would be wrong for compiled code | |
| Call-parameter boot state | Hosts could invent unreproducible boot states | |

**User's choice:** Accept recommendation
**Notes:** The owner-settled v0.8 boot state and API revision 8 were accepted together.

---

## Stub ledger

| Option | Description | Selected |
|--------|-------------|----------|
| JSON ledger at `tests/fixtures/sh4/elf_stub_literals.json`, enforced by `elf_loader_provenance` with one ledger pin | One schema, one pin, current behaviour only | ✓ |
| Separate dedicated check | Same ledger, different enforcement owner | |
| Device-behaviour implementation | Out of scope for v0.8 | |

**User's choice:** Accept recommendation
**Notes:** Ledger documents current behaviour only; no CCR read-back or syscall-slot changes.

---

## Consumer lane and inventory

| Option | Description | Selected |
|--------|-------------|----------|
| Installed + relocated consumers, two malformed rows, macOS-only `elf_consumer_contract`, registered in Phase 26 to 78 = 56 + 22 | Equality with the flat path; Phase 27 owns the final pin and evidence | ✓ |
| Build in Phase 26, register the 78-suite inventory only in Phase 27 | Delays the exact inventory | |
| Portable-only consumer | Loses the installed/relocated SDK evidence | |

**User's choice:** Accept recommendation
**Notes:** The toolchain ELF stays in ignored scratch; no binary is committed.

---

## Claude's Discretion

- Internal helper layout, ledger row ordering, consumer harness structure and exact malformed-fixture construction within the accepted contracts.

## Decided autonomously

[auto] [Profile] — Q: "Boot state values" → Selected: "PC entry, SR 0x400000F0, VBR 0, FPSCR 0x00040000, SP 0x8CFFFFFC, GPRs 0, PR DB_PROGRAM_EXIT, T 0" (reversible technical — decided autonomously: owner-settled v0.8 choice; changing it is additive)
[auto] [Profile] — Q: "FPSCR rounding" → Selected: "Round-to-nearest, DN=1; document the deviation from the SH-4 reset value" (reversible technical — decided autonomously: one declared constant)
[auto] [Profile] — Q: "Reserved region" → Selected: "Refuse segments overlapping [0x8C000000, 0x8C004000)" (reversible technical — decided autonomously: loader-local rule tied to the profile window)
[auto] [Fixtures] — Q: "Toolchain ELF" → Selected: "Build into ignored scratch, read and hash it, commit nothing" (reversible technical — decided autonomously: test-only change)
[auto] [Consumers] — Q: "Malformed rows" → Selected: "Bad magic and truncated program-header table, machine and RAM byte-identical after the call" (reversible technical — decided autonomously: test-only change)
[auto] [Consumers] — Q: "Platform scope" → Selected: "macOS-only local tier; say so publicly" (reversible technical — decided autonomously: tier placement is already pinned)
[auto] [Ledger] — Q: "Row grades" → Selected: "M, C, E, K, S, each cited and tested" (reversible technical — decided autonomously: one schema)

## Deferred Ideas

- CCR read-back, syscall-slot installation and reserved-region behaviour → separate device-behaviour milestone.
- Final 78-suite ledger pin and exact-artifact closeout → Phase 27.
- General ELF, ET_DYN, PT_INTERP/PT_DYNAMIC, sections/symbols, KOS/retail/BIOS/disc, native arm64 Linux, hosted CI compatibility claims → out of this milestone.
