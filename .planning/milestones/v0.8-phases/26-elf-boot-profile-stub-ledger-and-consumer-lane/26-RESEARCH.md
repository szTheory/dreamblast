# Phase 26: ELF Boot Profile, Stub Ledger and Consumer Lane - Research

**Researched:** 2026-12-09
**Domain:** Core profile/boot-state extension, profile-sized retained image, citation-ledger enforcement, installed/relocated SDK consumer equality, canonical-check inventory
**Confidence:** HIGH for repo mechanics and inventory; HIGH for the loader/profile boundary; MEDIUM for the exact public `unsupported` string and ledger citation grades; MEDIUM for the Core line delta (no prototype built)

<user_constraints>
## User Constraints (from CONTEXT.md)

### Locked Decisions

#### Boot profile and API
- New `dreamcast-direct-load-elf` profile with the owner-settled boot state: PC = `e_entry`, SR `0x400000F0`, VBR 0, FPSCR `0x00040000` (round-to-nearest, DN=1), SP `0x8CFFFFFC`, GPRs 0, PR `DB_PROGRAM_EXIT`, T 0; every deviation from the SH-4 reset value is documented — **Reversibility:** costly — it is a public profile id and a new boot-state contract that consumers and the API revision depend on.
- Profile window is `0x8C010000-0x8C030000` (128 KiB) and the retained image is sized from the profile, so a guest with non-empty `.bss` in the standard layout loads; `[0x8C000000,0x8C004000)` is loader-owned and overlapping segments are refused — **Reversibility:** costly — the window, reserved region and retained-image sizing are profile/API contract.
- Adding the profile id is additive and sets `DB_API_REVISION` to 8; the scene, program, video and diagnostic profiles behave exactly as before — **Reversibility:** costly — the public revision and profile behavior are consumed across the SDK.
- A top-level `rts` under the ELF profile stops as program return; reset and load restore the declared boot state; two loads of the same ELF produce equal machine state — **Reversibility:** costly — these are the profile's observable postconditions.

#### Stub ledger
- The ledger is `tests/fixtures/sh4/elf_stub_literals.json`, with address, width, access, declared behaviour, citation, grade and test id per row; a row without a citation or test fails the check — **Reversibility:** costly — the file path, schema and pin are a provenance contract.
- The ledger is enforced by `elf_loader_provenance` with one ledger pin, not a separate check — **Reversibility:** costly — it decides which suite owns the ledger and how the pin is recorded.
- The ledger documents current behaviour only (syscall slots are zero because RAM is zeroed on load/reset; CCR is store-only; P4 rows as modelled); no device behaviour changes in v0.8 — **Reversibility:** costly — it bounds what the ledger may claim and forbids device changes.

#### Consumer lane and inventory
- Installed and relocated SDK consumers read a toolchain-built ELF, flatten and load it, and produce a machine-state hash equal to the existing flat-binary path for the same guest; each consumer's malformed path (bad magic, truncated program-header table) returns the documented reason with `db_inspect` and RAM byte-identical — **Reversibility:** costly — these are the consumer evidence and equality claim.
- The consumer suite is `elf_consumer_contract` (local tier, macOS-only); it is registered in Phase 26 to reach 78 = 56 + 22, with Phase 27 owning the final ledger pin and exact-artifact evidence — **Reversibility:** costly — the suite name, tier and inventory arithmetic are pinned across the canonical check.
- The portable fixture is synthesized in-suite from project-original bytes; malformed fixtures are byte mutations generated at test time; the only toolchain ELF is built into ignored scratch and read, hashed and discarded; no ELF or flat binary is committed — **Reversibility:** costly — the fixture posture and rights record are part of the phase evidence.
- The outside serial example keeps its `objcopy` path in v0.8; the ELF/flat divergence is recorded in the disposition table and no admitted evidence is re-qualified — **Reversibility:** costly — rewiring would change admitted evidence.

#### Decided autonomously
- [Profile] Q: "Boot state values" → Selected: "PC entry, SR 0x400000F0, VBR 0, FPSCR 0x00040000, SP 0x8CFFFFFC, GPRs 0, PR DB_PROGRAM_EXIT, T 0" — owner-settled v0.8 choice; changing it is additive
- [Profile] Q: "FPSCR rounding" → Selected: "Round-to-nearest, DN=1; document the deviation from the SH-4 reset value" — one declared constant
- [Profile] Q: "Reserved region" → Selected: "Refuse segments overlapping [0x8C000000,0x8C004000)" — loader-local rule tied to the profile window
- [Fixtures] Q: "Toolchain ELF" → Selected: "Build into ignored scratch, read and hash it, commit nothing" — test-only change
- [Consumers] Q: "Malformed rows" → Selected: "Bad magic and truncated program-header table, machine and RAM byte-identical after the call" — test-only change
- [Consumers] Q: "Platform scope" → Selected: "macOS-only local tier; say so publicly" — tier placement is already pinned
- [Ledger] Q: "Row grades" → Selected: "M (manual), C (community), E (emulator corroboration), K (KOS/dcload), S (declaration), each cited and tested" — one schema

### Claude's Discretion
- Internal helper layout, ledger row ordering, consumer harness structure and the exact malformed-fixture construction are Claude's discretion within the accepted contracts.

### Deferred Ideas (OUT OF SCOPE)
- CCR read-back, syscall-slot installation and reserved-region behaviour → separate device-behaviour milestone. (The reserved-region *refusal* is in scope; changing its behaviour is not.)
- Final 78-suite ledger pin and exact-artifact closeout → Phase 27.
- General ELF, ET_DYN, PT_INTERP/PT_DYNAMIC, sections/symbols, KOS/retail/BIOS/disc, native arm64 Linux, hosted CI compatibility claims → out of this milestone.
</user_constraints>

<phase_requirements>
## Phase Requirements

| ID | Description | Research Support |
|----|-------------|------------------|
| BOOT-01 | New profile `dreamcast-direct-load-elf` declares the boot state; every deviation from SH-4 reset documented. | Profile fields and branch in `db_get_profile`; boot fields on `db_machine`; `initialize` uses them; docs table; private-state assertions. |
| BOOT-02 | Profile window `0x8C010000-0x8C030000` (128 KiB), retained image sized from the profile; `[0x8C000000,0x8C004000)` loader-owned and overlapping segments refused. | `db_profile.image_max` 131072; `machine->image_capacity`; `db_create` allocation; loader already returns `DBELF_RESERVED_REGION`; optional ELF-only `db_load` guard. |
| BOOT-03 | Profile id is additive, `DB_API_REVISION` 8; other profiles unchanged. | Revision-bump checklist (13+ files); regression suites unchanged; profile branch isolated. |
| BOOT-04 | Top-level `rts` stops as program return; reset/load restore boot state; two loads equal. | ELF profile shares the program flag so the existing PR/return path and decode set apply; `initialize` is deterministic; private-state and hash rows. |
| STUB-01 | Ledger records every reachable P4, syscall-slot and cable-port stand-in with address, width, access, behaviour, citation, grade, test id; missing citation/test fails. | `elf_stub_literals.json` schema; `elf_loader_provenance` validation and pin; reachability table; `suite:label` test markers. |
| STUB-02 | Ledger documents current behaviour only; no device changes in v0.8. | Rows limited to existing `system_state`/`serial_capture`/`holly_state`/`elf_loader_state` observations; no Core device edits. |
| CONS-01 | Installed/relocated consumers flatten and load a toolchain ELF to a machine-state hash equal to the flat path. | New `elf-consumer.c` over `Dreamblast::Core` + `Dreamblast::elf`; `guest.elf`/`guest.bin` from admitted scratch; same-profile load-state hash. |
| CONS-02 | Malformed path (bad magic, truncated phdr table) returns the documented reason; `db_inspect` and RAM byte-identical. | `dbelf_flatten` reasons `bad_magic`/`bad_phdr_table`; consumer captures snapshot/RAM before and after; Python asserts both consumers. |
| CONS-03 | Portable fixture synthesized in-suite; malformed fixtures generated at test time; no committed ELF/flat binary; provenance scan. | Phase 25 `elf_loader_cases.h`; existing `scan_committed_binaries`; toolchain ELF only in ignored `build-phase9`. |
| CONS-04 | Outside serial example keeps `objcopy`; divergence recorded; no admitted evidence re-qualified. | No change to `tools/outside_program.py`; disposition-table row; `outside_program_run`/`outside_program_consumers` untouched. |
</phase_requirements>

## Summary

Phase 26 is a thin Core extension plus a substantial verification/scaffolding change. The loader already does everything the ELF format needs: `dbelf_flatten` validates untrusted ELF32, refuses segments overlapping `[ram_base, ram_base + 0x4000)`, and flattens to one image (`[VERIFIED: loader/dreamblast_elf.c:149-159]`). The 128 KiB ELF profile needs only a new public profile id, a per-profile retained-image capacity, and profile-carried boot fields; the loader itself should not change. The most reliable implementation keeps the ELF profile on the *program* machine flags (so `db_decode_init` selects the program/scene row set including `RTS`, `alias_view`, and the program-return path) and overrides only the boot state and capacity. That avoids touching `src/db_cpu.c` and keeps every existing profile bit-identical.

The phase's real work is in the gate. Phase 25 already added the four loader suites and the inventory moved to 77 = 56 + 21 (`[VERIFIED: tests/test_scene_qualification.py:323-324]`); Phase 26 adds `elf_consumer_contract` local, reaching 78 = 56 + 22. That requires the six coordinated edits plus a new control-ledger pin (`[VERIFIED: tools/verification.py:584-724]`). Separately, `DB_API_REVISION` 8 breaks hard-coded revision-7 assertions in the installed and host consumers, the API suite, the float pin fixture, and the machine-checked Core-size sentence in `docs/verification.md`; those must all change in the same phase or the portable gate fails before the new work is judged.

**Primary recommendation:** Add `DB_ELF_PROFILE_ID`/`DB_ELF_IMAGE_MAX` and four public boot fields (`initial_sr`, `initial_vbr`, `initial_fpscr`, `initial_pr`), set the ELF profile onto the program machine flags with its own boot values and 131072-byte capacity, extend `tests/test_elf_loader_state.c` with an ELF-profile group, add `tests/fixtures/sh4/elf_stub_literals.json` validated and pinned by `elf_loader_provenance`, add `tests/consumer/elf.c` and `tests/test_elf_consumers.py` as `elf_consumer_contract`, and perform the revision-8 and inventory edits in the same commit series.

## Project Constraints (from CLAUDE.md / AGENTS.md)

- Prefer portable C; choose the C edition/toolchain through project evidence; reopen Rust/C++ only for a concrete requirement. `[VERIFIED: AGENTS.md]`
- Keep dependencies small and justified; track copied code. `[VERIFIED: AGENTS.md]`
- Treat executable loaders and container metadata as bounded untrusted input. `[VERIFIED: AGENTS.md]`
- Require documented permission for any committed or redistributed test binary, asset, firmware or disc content. `[VERIFIED: AGENTS.md]`
- Keep local development and qualification builds unsigned unless a concrete host requirement proves otherwise. `[VERIFIED: AGENTS.md]`
- Launch automated apps and tests in the background by default; use foreground only when the check genuinely requires it, explain before activation, and bound the interval. `[VERIFIED: AGENTS.md]`
- Keep public artifacts self-contained and free of private workspace locators, personal paths, credentials and identifying data. `[VERIFIED: AGENTS.md]`
- Public files are scanned for requirement IDs, `.planning` paths, home paths, `criterion` and `addendum`; the new ledger, consumer source, tests and docs must not contain them. `[VERIFIED: tests/test_evidence_contract.py:43-50]` — quote: `r'\b[A-Z]{2,8}-' + r'[0-9]{2}\b'`, `r'[.]plan' + 'ning'`, `'/(Users|home)' + '/'`
- Do not present Mac administrator access as a prerequisite for building or testing the emulator core; privileged actions are separate host decisions. `[VERIFIED: AGENTS.md]`

## Architectural Responsibility Map

| Capability | Primary Tier | Secondary Tier | Rationale |
|------------|-------------|----------------|-----------|
| Read guest files and choose media | Host / SDK consumer | — | The host owns the filesystem; the loader takes borrowed bytes. `[CITED: .planning/research/V08-ELF-API-PLACEMENT.md]` |
| Parse/flatten ELF32 | Portable loader (`loader/`) | — | Pure, allocation-free, already shipped and bounded. `[VERIFIED: loader/dreamblast_elf.h:9-12]` |
| Boot state and profile selection | Core (`db_get_profile`, `db_create`, `initialize`) | — | Profile/boot values are machine policy; the loader only takes limits. `[VERIFIED: .planning/phases/25-bounded-elf32-parser-and-flatten/25-CONTEXT.md:18-20]` |
| Retained image sizing and reset replay | Core (`db_load`, `db_reset`, `image_capacity`) | — | Single mutation site; reset replays the retained image. `[VERIFIED: src/dreamblast.c:358-386]` |
| Stub citation ledger and pin | Verification (`elf_loader_provenance`) | — | Provenance contract; no separate check/suite. `[VERIFIED: .planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-CONTEXT.md:33-35]` |
| Installed/relocated consumer equality | Local suite (`elf_consumer_contract`) | — | Needs the retained SH-4 toolchain and admitted scratch; macOS-only. `[CITED: .planning/research/V08-ELF-VERIFICATION.md]` |

## Standard Stack

### Core
| Component | Version | Purpose | Why Standard |
|-----------|---------|---------|--------------|
| C17 compiler | Apple clang 21.0.0 local; GCC in the Linux lane | Core/profile and C suites | Existing `db_strict` C17 with `-Wall -Wextra -Wpedantic -Werror`. `[VERIFIED: CMakeLists.txt:16-24]` |
| CMake | 4.4.3 (min 3.26) | Build, install, export, CTest registration | Existing build system and package export. `[VERIFIED: CMakeLists.txt:1]` |
| CTest | 4.4.3 | Canonical runner and JUnit evidence | Existing `add_test` pattern. `[VERIFIED: CMakeLists.txt:254-261]` |
| Python | 3.15.2 (min 3.9) | Provenance, consumer harness, inventory tests | Existing `python3 -I` tooling. `[VERIFIED: CMakeLists.txt:9]` |
| Retained SH-4 toolchain | GCC 16.2.0, Binutils 2.47 | Build/read the toolchain ELF for the consumer lane | Present under `build-phase9/prefix/bin`; already used by `compiled_artifact.py`. `[VERIFIED: local probes, 2026-12-09]` |

### Supporting
| Component | Version | Purpose | When to Use |
|-----------|---------|---------|-------------|
| `tests/test_elf_loader_state.c` / `elf_loader_cases.h` | in-repo | Existing 36-row corpus and Core-dependent positives | Extend with an ELF-profile group; reuse the synthesized valid ELF. `[VERIFIED: tests/test_elf_loader_state.c:340-446]` |
| `tests/test_elf_loader_metadata.py` | in-repo | Provenance checks and the no-committed-binary scan | Extend to validate and pin the stub ledger. `[VERIFIED: tests/test_elf_loader_metadata.py:18-35]` |
| `tests/test_outside_consumers.py` | in-repo | Installed/relocated consumer pattern | Mirror for `elf_consumer_contract` (do not alter the outside suite). `[VERIFIED: tests/test_outside_consumers.py:27-175]` |
| `tools/compiled_artifact.py` | in-repo | Produces `guest.elf`/`guest.bin` in ignored scratch | Read the admitted ELF and its hashes; do not commit. `[VERIFIED: tools/compiled_artifact.py:285-320]` |

### Alternatives Considered
| Instead of | Could Use | Tradeoff |
|------------|-----------|----------|
| ELF profile sharing the program machine flags | A separate `elf` machine path with every `program` gate extended | More edits in `db_cpu.c`/`resolve_memory`; higher regression risk for no requirement gain. |
| Four boot fields on `db_profile` | Internal constants keyed by profile id | Smaller public surface, but the boot state is not observable through `db_get_profile`; the locked decision says the profile "declares" it. |
| Same-profile flat vs ELF load comparison | Compare the ELF load to the scene-profile compiled-guest run | Profiles differ in boot state (FPSCR/SR) and device map; equality would be undefined or require excluding profile state. |
| `suite:label` test ids in the ledger | Suite-name-only ids | A suite can exist without exercising the row; the label form is mechanically checkable at low cost. |

**Installation:** None. Phase 26 adds in-repo sources, tests and fixtures only; no package is installed. `[VERIFIED: CMakeLists.txt:1-15]`

**Version verification:** Local probes returned CMake 4.4.3, Python 3.15.2, Apple clang 21.0.0, CTest 4.4.3, git 2.41.0, Ninja 1.13.2 and the retained SH-4 GCC 16.2.0/Binutils 2.47. `[VERIFIED: local command probes, 2026-12-09]`

## Package Legitimacy Audit

Phase 26 installs no external package. The package-legitimacy gate does not apply; all inputs are repository sources, the retained toolchain already under `build-phase9`, and Python/CMake standard tooling.

| Package | Registry | Age | Downloads | Source Repo | Verdict | Disposition |
|---------|----------|-----|-----------|-------------|---------|-------------|
| (none) | — | — | — | — | — | Not applicable |

**Packages removed due to [SLOP] verdict:** none
**Packages flagged as suspicious [SUS]:** none

## Architecture Patterns

### System Architecture Diagram

```
toolchain build (ignored scratch)
  tests/fixtures/sh4/compiled.c + compiled.ld
        |
        v
  build-phase9/guest/guest.elf  (and guest.bin from objcopy)
        |                                      \
        |                                       \ manifest.json pins both hashes
        v                                        v
  SDK consumer (installed / relocated)      provenance/consumer test
   db_get_profile(ELF)                         reads manifest, passes paths
   dbelf_flatten(guest.elf, limits)            compares installed == relocated
        |  OK                                  asserts malformed reasons
        v
   db_load(machine, out, length, load, entry)
        |
        v
   Core machine: PC=e_entry, SR 0x400000F0, VBR 0,
   FPSCR 0x00040000, SP 0x8CFFFFFC, PR 0xFFFFFFF0, T 0
   retained image capacity = profile.image_max (131072)
        |
        +--> flat path: db_load(guest.bin) under the same profile
        |         |
        |         v
        |    machine-state + RAM hash
        v
   equality: ELF hash == flat hash
```

### Recommended Project Structure (delta)

```
include/dreamblast/dreamblast.h        # DB_ELF_PROFILE_ID, DB_ELF_IMAGE_MAX, DB_API_REVISION 8,
                                       # four boot fields on db_profile
src/db_internal.h                      # DB_ELF_FPSCR_INITIAL, machine boot fields + image capacity
src/dreamblast.c                       # ELF profile branch, db_create flags/capacity, initialize boot fields,
                                       # optional ELF-only db_load reserved guard
tests/elf_loader_cases.h               # unchanged fixture builders (reused)
tests/test_elf_loader_state.c          # ELF-profile boot/128 KiB/return/double-load group
tests/test_elf_loader_metadata.py      # stub ledger validation + pin
tests/fixtures/sh4/elf_stub_literals.json
tests/consumer/elf.c                   # installed/relocated ELF consumer
tests/consumer/CMakeLists.txt          # elf-consumer target + elf target containment
tests/test_elf_consumers.py            # elf_consumer_contract harness (local tier)
CMakeLists.txt                         # add_test(elf_consumer_contract) in the full-tier block
tests/required-suites.json             # required + local_toolchain
tests/test_scene_qualification.py      # expected/expected_local sets, 56/22 assertions
tests/required-controls.json           # tier_contract line + elf_consumer_contract lines
tools/verification.py                  # append one LEDGER_PINS element
docs/verification.md                   # inventory sentence; Core API revision sentence
docs/compiled-guest.md                 # ELF profile boot-state table and window
```

### Pattern 1: Profile-carried boot state, machine-carried capacity
**What:** `db_get_profile` returns every declared boot value; `db_create` copies them into the machine; `initialize` applies them on create, load and reset.
**When to use:** The ELF profile and every future profile.
**Why:** The locked contract says the profile *declares* the boot state; keeping the values as hidden constants would make the declaration unobservable and drift-prone.

```c
/* Source: 26-CONTEXT.md locked boot state; shape mirrors src/dreamblast.c:206-263. */
typedef struct db_profile {
    ...
    uint32_t initial_sr, initial_vbr, initial_fpscr, initial_pr; /* added for the ELF declaration */
} db_profile;

/* db_get_profile, ELF branch */
profile.ram_base = DB_SCENE_RAM_BASE;
profile.ram_size = DB_SCENE_RAM_SIZE;
profile.entry = DB_PROGRAM_ENTRY;
profile.stack = DB_PROGRAM_STACK;
profile.image_max = DB_ELF_IMAGE_MAX;          /* 131072 */
profile.initial_gpr[15] = DB_PROGRAM_STACK;
profile.initial_sr = UINT32_C(0x400000f0);
profile.initial_vbr = 0U;
profile.initial_fpscr = UINT32_C(0x00040000);  /* RN, DN=1 */
profile.initial_pr = DB_PROGRAM_EXIT;
```

### Pattern 2: Reuse the program machine flags for the ELF profile
**What:** In `db_create`, set `machine->program` for both the program and ELF ids, and add a separate `machine->elf` marker used only for the FPSCR/capacity/reserved differences.
**Why:** `db_decode_init` already chooses `DB_ROW_PROGRAM` when `program` is set, which supplies the program/scene integer rows, `RTS`, and the existing PR/return path; `resolve_memory` already supplies CCR/serial/alias for `program`. No `src/db_cpu.c` change is needed. `[VERIFIED: src/db_cpu.c:627-641, 654-668]`
**Risk:** The ELF profile then inherits program-profile serial/CCR/alias behaviour; its `unsupported` string must say so. It does *not* expose P4 system registers or the cable port (those require `machine->scene` / `machine->video`).

### Pattern 3: Same-profile flat/ELF load equality
**What:** Load `guest.bin` with `db_load` and load `guest.elf` through `dbelf_flatten` + `db_load` into two machines created with `DB_ELF_PROFILE_ID`; compare a deterministic hash of `db_snapshot` fields plus the loaded RAM span.
**Why:** The profiles then differ only in which path produced the bytes; equality proves the flatten matches `objcopy` for the admitted guest and that the two-call contract is stable.

### Anti-Patterns to Avoid
- **Adding an ELF branch that restructures the scene/program/diagnostic branches:** `tests/test_holly_metadata.py` extracts the three profile strings with exact regexes (`PROFILE_PATTERNS`, lines 91-95) and compares their SHA-256 to `holly_literals.json`. Insert a separate `else if` for ELF before the final `else`; do not reformat the existing branches. `[VERIFIED: tests/test_holly_metadata.py:91-95, 519-525]`
- **Allocating `scene_image` at `DB_SCENE_IMAGE_MAX`:** a 128 KiB load would overwrite the retained-image buffer. Allocate at `profile.image_max`.
- **Bumping `DB_API_REVISION` without updating hard-coded consumers:** the installed consumer, host consumer, API suite and float pins fail at build/run time.
- **Recording a Core-size sentence from memory:** `test_core_bound.py` compares the public sentence to the live `tracked_core_lines()` total and the header revision. `[VERIFIED: tests/test_core_bound.py:60-68, 104-120]`

## Don't Hand-Roll

| Problem | Don't Build | Use Instead | Why |
|---------|-------------|-------------|-----|
| Installed/relocated consumer journey | A new package-install harness | `tests/test_outside_consumers.py` pattern (`cmake --install`, prefix rename, configure/relocate) | Already exercises exactly the package contract, stale metadata and foreign archive controls. `[VERIFIED: tests/test_outside_consumers.py:27-175]` |
| ELF flattening | Another parser or objcopy wrapper | `dbelf_flatten` | Phase 25 loader is bounded, reason-attributed and already installed. `[VERIFIED: loader/dreamblast_elf.h:46-57]` |
| Fixture synthesis | A committed ELF/flat binary | `tests/elf_loader_cases.h` builders + byte mutations | Rights posture and no-committed-binary rule. `[VERIFIED: tests/elf_loader_cases.h:5-9]` |
| Ledger pin | A new suite or check | Extend `test_elf_loader_metadata.py` and append one `LEDGER_PINS` element | Locked decision: one ledger pin, no separate check. |
| Core line measurement | A new bound checker | `tools/linux_portable.py:tracked_core_lines()` and `test_core_bound.py` | Live total and stage records already exist. `[VERIFIED: tools/linux_portable.py:214-228]` |

**Key insight:** Phase 26 is mostly wiring an already-correct loader to a new profile and proving it through existing harness patterns. Every new mechanism is a new failure surface.

## Implementation Answers (research focus questions)

### 1. Profile and boot state with the current struct shape

`db_profile` today has `id`, `work_unit`, `unsupported`, `ram_base`, `ram_size`, `entry`, `stack`, `mailbox`, `max_budget`, `initial_gpr[16]`, `little_endian`, `vram_base`, `vram_size`, `image_max`, `initial_t` — verbatim:

```c
typedef struct db_profile {
    const char *id;
    const char *work_unit;
    const char *unsupported;
    uint32_t ram_base, ram_size, entry, stack, mailbox, max_budget;
    uint32_t initial_gpr[16];
    uint32_t little_endian;
    uint32_t vram_base, vram_size, image_max, initial_t;
} db_profile;
```

`[VERIFIED: include/dreamblast/dreamblast.h:63-71]`

So PC/SP/GPRs are expressed by `entry`, `stack` and `initial_gpr`; `initial_t` exists; `image_max` exists. Missing for the locked declaration are SR, VBR, FPSCR and PR. Recommendation: add `uint32_t initial_sr, initial_vbr, initial_fpscr, initial_pr;` to `db_profile` and set them in every branch of `db_get_profile`. The alternative is internal constants keyed by `machine->elf`, which is smaller but makes the profile declaration invisible to adopters.

`initialize` currently hard-codes the values (`[VERIFIED: src/dreamblast.c:247-256]`):

```c
machine->state.t = 0U;
machine->sr = DB_SR_INITIAL & ~UINT32_C(1);
machine->pr = machine->program != 0U ? DB_PROGRAM_EXIT : 0U;
...
machine->ssr = machine->spc = machine->sgr = machine->vbr = machine->gbr = 0U;
...
machine->fpscr = DB_FPSCR_INITIAL;
```

Change these to read `machine->boot_t`, `machine->boot_sr`, `machine->boot_pr`, `machine->boot_vbr`, `machine->boot_fpscr`, with `boot_*` copied from the profile in `db_create` before `initialize`. Existing profiles get their current values, so behaviour is unchanged. `DB_FPSCR_INITIAL` is `0x00040001` (`[VERIFIED: src/db_internal.h:28]`); add `DB_ELF_FPSCR_INITIAL 0x00040000`.

`db_create` sets the machine flags (`[VERIFIED: src/dreamblast.c:323-325]`):

```c
machine->video = strcmp(profile.id, DB_VIDEO_PROFILE_ID) == 0 ? 1U : 0U;
machine->scene = machine->video != 0U || strcmp(profile.id, DB_SCENE_PROFILE_ID) == 0 ? 1U : 0U;
machine->program = strcmp(profile.id, DB_PROGRAM_PROFILE_ID) == 0 ? 1U : 0U;
```

Recommendation: add `machine->elf = strcmp(profile.id, DB_ELF_PROFILE_ID) == 0 ? 1U : 0U;` and make `program` true for `DB_PROGRAM_PROFILE_ID || machine->elf`. Set `machine->boot_*` from the profile immediately after. Do not add `elf` to `large_ram()` if `program` is already true for ELF; keeping `large_ram` untouched reduces the diff and preserves the existing 16 MiB RAM path. `[VERIFIED: src/db_internal.h:147-149]`

### 2. Exact loader limits and entry choice

The loader's `dbelf_limits` is `{ram_base, ram_size, image_max}` (`[VERIFIED: loader/dreamblast_elf.h:28-32]`). For the ELF profile:

| Field | Value | Why |
|-------|-------|-----|
| `ram_base` | `0x8C000000` (`DB_SCENE_RAM_BASE`) | The loader's reserved rule is `[ram_base, ram_base + 0x4000)`; this gives `[0x8C000000, 0x8C004000)`. `[VERIFIED: loader/dreamblast_elf.c:12, 149-159]` |
| `ram_size` | `0x01000000` (`DB_SCENE_RAM_SIZE`) | 16 MiB direct-load RAM, same as program/scene. `[VERIFIED: include/dreamblast/dreamblast.h:14-15]` |
| `image_max` | `0x00020000` (131072) | The 128 KiB window `0x8C010000-0x8C030000`; the flattened span must fit. `[CITED: .planning/research/V08-ELF-SEMANTICS.md]` |

The entry is **not** `profile.entry`; the loader returns `dbelf_image.entry` (the ELF `e_entry`) and the consumer must pass `info.entry` to `db_load`. `profile.entry` remains the nominal standard-layout start (`0x8C010000`) and is metadata only. This matches `db_load`'s signature (`[VERIFIED: include/dreamblast/dreamblast.h:124-125]`). The loader already enforces the entry rule (even, inside a file-backed `PF_X` PT_LOAD). `[VERIFIED: loader/dreamblast_elf.c:187-199]`

### 3. 128 KiB retained image, reserved region, and `db_load`

- `image_capacity` currently returns `DB_SCENE_IMAGE_MAX` (65536) for every large-RAM machine (`[VERIFIED: src/dreamblast.c:48-50]`). Add `size_t image_capacity;` (or `image_max`) to `db_machine`, set it in `db_create` from `profile.image_max` for large-RAM profiles and `DB_RAM_SIZE` otherwise, and make `image_capacity()` return it. Allocate `scene_image` with `calloc(1U, profile.image_max)` for large-RAM profiles. This is the "retained image sized from the profile" contract.
- `db_load` validates `length <= image_capacity`, span containment and entry inside the span (`[VERIFIED: src/dreamblast.c:360-364]`). With the ELF capacity at 131072, a 128 KiB image loads; the same image under the program/scene profile is refused. `db_reset` replays `image_length` bytes, so the larger retained image replays without change. `[VERIFIED: src/dreamblast.c:378-386]`
- The reserved region is already enforced by the loader on segments (`DBELF_RESERVED_REGION`), not by `db_load`. `[VERIFIED: loader/dreamblast_elf.c:156-159]` Recommendation: add an ELF-only guard at the mutation site so a direct `db_load` cannot place a span in `[ram_base, ram_base+0x4000)`:
  ```c
  if (machine->elf != 0U && address < ram_base(machine) + UINT32_C(0x4000))
      return DB_INVALID_ARGUMENT; /* span_contains already proves address >= ram_base */
  ```
  This preserves scene/program behaviour and makes BOOT-02 hold at the single mutation site. It is a small, testable addition; the alternative is to rely solely on the loader and document that `db_load` is reachable directly.
- The standard layout's `.bss` at `0x8C020000` (compiled.ld) can yield a span above 64 KiB. The admitted toolchain guest's `.bss` is empty (`manifest.json` records 172 bytes with `bss_start == bss_end == 0x8C020000`), so the phase synthesizes a 65,664-byte span (`0x10080`) with an unwritten tail at `0x8C020000` to exercise the 128 KiB profile. `[CITED: .planning/research/V08-ELF-SEMANTICS.md]` `compiled.ld` asserts `__bss_end <= 0x8c030000`, so the 128 KiB window and the standard layout agree. The compiled guest's completion mailbox at `0x8C030000` is just past the window and is runtime state, not retained image.

### 4. Stub ledger schema and enforcement

Recommended file: `tests/fixtures/sh4/elf_stub_literals.json`, schema 1, modeled on `system_literals.json` but with the required per-row fields:

```json
{
  "schema": 1,
  "sources": {
    "A": {"document": "R01UH0456EJ0702", "number": "R01UH0456EJ0702", "revision": "Rev. 7.02", "role": "primary"},
    "C": {"document": "pvr.html", "revision": "page last modified 2001-04-25", "role": "community"},
    "K": {"document": "video.c", "revision": "9cb0ce9eb1da814d55d7a069c77188daee61be72", "role": "KOS"},
    "E": {"document": "Flycast reios.cpp", "role": "emulator corroboration"},
    "S": {"document": "project declaration", "role": "declaration"}
  },
  "grades": {"M": "manual", "C": "community", "E": "emulator corroboration", "K": "KOS/dcload", "S": "declaration"},
  "rows": [
    {
      "id": "p4-tra",
      "address": "0xFF000020",
      "width": 32,
      "access": "rw",
      "behaviour": "32-bit store keeps the written value; 32-bit load returns it; other widths fault",
      "profiles": ["scene", "video"],
      "citation": {
        "document": "R01UH0456EJ0702", "number": "R01UH0456EJ0702", "revision": "Rev. 7.02",
        "section": "5", "table": "Table 5.1", "page": "149",
        "second_reader": {"document": "ADCS 7182230F", "section": null, "table": null, "page": "not consulted; recorded reason"}
      },
      "grade": "M",
      "test": "system_state:suite_system_p4_roundtrip_words"
    }
  ]
}
```

Required row set (17 minimum) and reachability under the recommended program-like ELF profile:

| Id | Address | Width | Access | Declared current behaviour | Profiles reachable | Grade | Test source |
|----|---------|-------|--------|----------------------------|--------------------|-------|-------------|
| p4-tra | `0xFF000020` | 32 | rw | store/load the written value | scene, video | M | `system_state` |
| p4-expevt | `0xFF000024` | 32 | rw | store/load the written value | scene, video | M | `system_state` |
| p4-intevt | `0xFF000028` | 32 | rw | store/load the written value | scene, video | M | `system_state` |
| tstr | `0xFFD80004` | 8 | rw | synthetic TMU start bit | scene, video | M | `timer_state` |
| tcor0 | `0xFFD80008` | 32 | rw | synthetic TMU reload | scene, video | M | `timer_state` |
| tcnt0 | `0xFFD8000C` | 32 | rw | synthetic TMU counter | scene, video | M | `timer_state` |
| tcr0 | `0xFFD80010` | 16 | rw | synthetic TMU control | scene, video | M | `timer_state` |
| ipra | `0xFFD00004` | 16 | rw | TMU0 priority nibble | scene, video | M | `timer_state` |
| ccr | `0xFF00001C` | 32 | w | store `0x090D` only from the uncached alias; no read | program, ELF, video | M | `serial_capture` |
| cable-long | `0xFF80002C` | 32 | rw | store accepted; load returns the last value, 0 after reset | video | C | `holly_state` |
| cable-word | `0xFF800030` | 16 | r | load returns 0; stores refused | video | C | `holly_state` |
| sysinfo | `0x8C0000B0` | 32 | r | word is zero after load/reset; a call faults at 0 | all large-RAM | S | `elf_loader_state` |
| romfont | `0x8C0000B4` | 32 | r | word is zero | all large-RAM | S | `elf_loader_state` |
| flashrom | `0x8C0000B8` | 32 | r | word is zero | all large-RAM | S | `elf_loader_state` |
| gd-misc | `0x8C0000BC` | 32 | r | word is zero | all large-RAM | S | `elf_loader_state` |
| gd2 | `0x8C0000C0` | 32 | r | word is zero | all large-RAM | S | `elf_loader_state` |
| menu | `0x8C0000E0` | 32 | r | word is zero | all large-RAM | S | `elf_loader_state` |

Key reachability findings:
- P4 system registers require `machine->scene` in `resolve_memory` (`[VERIFIED: src/dreamblast.c:145-151]`). The recommended ELF profile is program-like (`scene = 0`), so P4 rows are reachable under scene/video only; the ELF profile faults. The ledger must record this rather than imply ELF reachability.
- CCR requires `program` or `video` (`[VERIFIED: src/dreamblast.c:173-180]`), so the ELF profile (program flag) reaches it.
- Cable requires `video` (`[VERIFIED: src/dreamblast.c:159-171]`), so only the video profile reaches it.
- The six syscall slots are plain RAM inside `[0x8C000000, 0x8C004000)`; they are zero because load/reset zero RAM, and the loader refuses segments there, so an ELF image cannot pre-fill them. `[VERIFIED: src/dreamblast.c:233, 366-369; loader/dreamblast_elf.c:156-159]`

Enforcement (`elf_loader_provenance`, no new suite):
- Load and strict-parse the ledger; require schema 1 and exact row keys.
- Require non-empty `id`, `address`, `width` in {8,16,32}, `access` in {r,w,rw}, `behaviour`, `grade` in {M,C,E,K,S}, and `citation.document`.
- Require `citation` to carry `document`, `number`, `revision`, `section`, `table`, `page` keys (nulls allowed) and either a `second_reader` or a recorded reason, mirroring `system_literals.json`'s `second_source` / `second_source_reason` pattern. `[VERIFIED: tests/fixtures/sh4/timer_literals.json (tstr-address-width)]`
- Require each `test` to be `"<suite>:<label>"`; the suite must be in `tests/required-suites.json`, and the label must appear exactly once in that suite's tracked source (fixed map for `system_state`, `timer_state`, `serial_capture`, `holly_state`, `elf_loader_state`). This makes "row without a citation or test fails" mechanically true.
- Require row ids to be unique and the row count to equal a pinned constant (e.g., `STUB_LEDGER_ROWS = 17`), and pin the file's raw SHA-256 (`STUB_LEDGER_SHA256`). That is the single ledger pin. The alternative is to put the row count and digest in the provenance PASS line and add it to `required-controls.json` + `LEDGER_PINS`; either way, one pin element.
- Negative controls: drop `citation`, drop `test`, change an unknown suite/label, duplicate an id, change a grade to an invalid token; each must raise.

### 5. Consumer lane mechanics

- Add `tests/consumer/elf.c` and an `elf-consumer` target in `tests/consumer/CMakeLists.txt`: `target_link_libraries(elf-consumer PRIVATE Dreamblast::Core Dreamblast::elf)`, strict flags, and the expected build-id definition. Extend the package containment loop to check both `Dreamblast::Core` and `Dreamblast::elf` include dirs/archives against the expected prefix (the file currently checks only Core; `[VERIFIED: tests/consumer/CMakeLists.txt:14-29]`).
- The consumer accepts `(guest.elf, guest.bin, lengths?, mode)`. Read both bounded files; create two `DB_ELF_PROFILE_ID` machines; load `guest.bin` into one and `dbelf_flatten(guest.elf, limits, out, cap, &info)` + `db_load` into the other; hash `db_snapshot` fields plus the loaded RAM span; print `PASS: elf_consumer flat=<hex> elf=<hex> equal=1`. Use `db_get_profile` to derive `dbelf_limits`.
- Malformed mode: read a mutated file, capture a snapshot and RAM hash from a loaded machine first, call `dbelf_flatten`, require `DBELF_REFUSED` with `bad_magic` or `bad_phdr_table`, then re-snapshot/re-hash and require equality; print `PASS: elf_consumer malformed <reason> state=unchanged`.
- New Python harness `tests/test_elf_consumers.py`, registered as `elf_consumer_contract`: copy `tests/consumer`, install the build to a temporary prefix, configure/build the installed consumer, then copy the prefix, hide the original and configure/build the relocated consumer (reuse the `test_outside_consumers.py` pattern). Read `build-phase9/guest/manifest.json`, verify `artifacts.guest.elf`/`guest.bin` hashes, derive both paths, run both consumers on the positive and two malformed inputs, compare the installed and relocated positive lines byte-for-byte, and assert both malformed reasons and `state=unchanged`. Generate malformed bytes in a temp dir: zero byte 0 for bad magic; truncate to `e_phoff + 16` (52 + 16 = 68) for a truncated program-header table (still ≥ 52 so the header parses, then `bad_phdr_table`).
- The admitted `guest.elf` is 804 bytes with one `PT_LOAD` at `0x8C010000`, filesz=memsz=0xac (`[VERIFIED: local `sh-elf-readelf` on build-phase9/guest/guest.elf, 2026-12-09]`); flattening it yields the same 172 bytes as `objcopy`. This guarantees the equality is not vacuously comparing different guests.
- Register in `CMakeLists.txt` inside the `if(DREAMBLAST_TIER STREQUAL "full")` block, using `_db_compiled_manifest`/`_db_guest_scratch`, e.g.:
  ```cmake
  add_test(NAME elf_consumer_contract COMMAND ${Python3_EXECUTABLE} -I
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_elf_consumers.py
    ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR} "$<CONFIG>"
    "${CMAKE_C_COMPILER}" "${_db_compiled_manifest}")
  set_tests_properties(elf_consumer_contract PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE
    DEPENDS "compiled_guest_admission")
  ```

### 6. Inventory mechanics to 78 = 56 + 22

Phase 25 already registered four portable suites; the inventory is 77 (`required` length, `expected_portable` 56, `expected_local` 21). `[VERIFIED: tests/test_scene_qualification.py:321-329]` Add `elf_consumer_contract` in one commit series:
1. `CMakeLists.txt`: `add_test(NAME elf_consumer_contract ...)` + timeout/serial/dependency.
2. `tests/required-suites.json`: add to `required` and `local_toolchain`.
3. `tests/test_scene_qualification.py`: add to `expected` and `expected_local`; change `len(expected_local)` 21→22; keep `len(expected_portable)` 56; total 78.
4. `tests/required-controls.json`: add the suite's PASS/CONTROL lines and change the `tier_contract` line to `PASS: tier_contract portable=56 local_toolchain=22 controls=31/31 rejected configure=portable:56 full:78` (today it is portable=56 local=21 full=77; `[VERIFIED: tests/required-controls.json:626]`).
5. `tools/verification.py` `LEDGER_PINS`: append one element with the new raw-ledger digest, entry count and reason; the last element today is count 631 (`[VERIFIED: tools/verification.py:722-724]`). Phase 27 re-pins at freeze.
6. `docs/verification.md`: change the inventory sentence to `The current required inventory contains 78 suites: 56 portable and 22 local-toolchain.` (today 77/56/21; `[VERIFIED: docs/verification.md:571]`).

### 7. Rights posture

No ELF or flat binary is committed. The only toolchain ELF is `build-phase9/guest/guest.elf` in ignored scratch (`/build*/` is ignored; `[VERIFIED: .gitignore:1 and git check-ignore]`). The consumer harness reads it, verifies its SHA-256 against `manifest.json` (`tools/compiled_artifact.py` already records `artifacts` for `guest.elf`/`guest.bin`; `[VERIFIED: tools/compiled_artifact.py:313-317]`), and discards it. The portable fixture remains the Phase 25 synthesized bytes in `tests/elf_loader_cases.h`; malformed inputs are byte mutations at test time. The existing provenance scan refuses any tracked `.elf`/`.bin`/`.o`/etc. or any tracked file with ELF magic (`[VERIFIED: tests/test_elf_loader_metadata.py:27-30, 130-137]`).

### 8. Revision-8 coordinated edits (discovered scope)

Bumping `DB_API_REVISION` to 8 breaks these hard-coded revision-7 consumers; all must change in Phase 26 or the portable gate fails:

| File | Current | Required |
|------|---------|----------|
| `include/dreamblast/dreamblast.h` | `DB_API_REVISION UINT32_C(7)` | 8 |
| `tests/test_api.c:135` | `DB_API_REVISION == 7U` | 8 |
| `tests/consumer/main.c:5-6` | `_Static_assert(DB_API_REVISION==7U, ...)` | 8 |
| `tests/host-consumer/CMakeLists.txt:13` | `STREQUAL "7"` | "8" |
| `tests/host-consumer/scene_contract.c:12` | `_Static_assert(DB_API_REVISION == 7U, ...)` | 8 |
| `tests/host-consumer/scene_contract.c:116` | JSON literal `"api_revision":7` | `DB_API_REVISION` or 8 |
| `tools/macos/SceneHost.m:27` | `_Static_assert(DB_API_REVISION == 7U, ...)` | 8 |
| `tests/fixtures/sh4/float_pins.json` | `api.revision: 7`, header SHA | 8 + new header SHA |
| `tests/test_float_pins.py:439` | replacement to `UINT32_C(8)` | `pins['api']['revision'] + 1` (otherwise the control becomes a no-op after the bump) |
| `docs/verification.md:1111-1112` | Core sentence "3,003 ... revision is 7." | live Core total and revision 8 (machine-checked by `core_bound`) |

Also re-run `core_bound` after the Core edits to get the live total; the sentence must state it. `[VERIFIED: tests/test_core_bound.py:60-68, 104-120]` The `holly_literals.json` profile-string hashes do not change if the scene/program/diagnostic strings and branch text are unchanged; inserting an ELF `else if` before the final `else` preserves the regexes. `[VERIFIED: tests/test_holly_metadata.py:91-95, 519-525]`

## Common Pitfalls

### Pitfall 1: Retained-image buffer under-allocation
**What goes wrong:** `db_create` still allocates `DB_SCENE_IMAGE_MAX` (65536) but the profile reports 131072; `db_load` accepts 128 KiB and `memcpy` overflows.
**Why it happens:** `image_capacity()` and the allocation are separate constants today. `[VERIFIED: src/dreamblast.c:48-50, 328]`
**How to avoid:** one machine field set from `profile.image_max`; use it for allocation, `db_load` and `db_reset` zeroing.
**Warning signs:** ASan reports a heap overflow on the 128 KiB row; `db_load` of 65536 succeeds but 65538 fails.

### Pitfall 2: The 128 KiB test passes only under the loader
**What goes wrong:** The loader accepts a span above 64 KiB in Phase 25 tests, but `db_load` under the profile still refuses it because the profile capacity was not raised.
**Why it happens:** Phase 25's suite uses a hard-coded `dbelf_limits` (`suite_limits` image_max 0x20000), not `db_get_profile`. `[VERIFIED: tests/test_elf_loader_state.c:31-32]`
**How to avoid:** add a row that derives limits from `db_get_profile(DB_ELF_PROFILE_ID)` and loads the span; assert the program/scene profile still refuses.
**Warning signs:** the loader row is green, the profile row is red.

### Pitfall 3: Revision bump breaks portable suites before the new work
**What goes wrong:** `api_contract`, `installed_consumer`, `host_driver_contract`, `float_pins`, `core_bound` fail on the first build after the header change.
**Why it happens:** hard-coded revision 7 in consumers/pins and the docs sentence. See the revision-8 table.
**How to avoid:** change all listed files in the same commit series; recompute the float-pins header digest; update the docs Core sentence with the live total.
**Warning signs:** static-assert failures at compile time; `core_bound` "states API revision 7, the header defines 8".

### Pitfall 4: Restructuring `db_get_profile` breaks the Holly provenance hashes
**What goes wrong:** `test_holly_metadata.py` cannot find the scene/program/diagnostic `profile.unsupported` strings or their hashes differ.
**Why it happens:** `PROFILE_PATTERNS` are exact regexes over the branch text. `[VERIFIED: tests/test_holly_metadata.py:91-95]`
**How to avoid:** insert an isolated `else if (strcmp(profile.id, DB_ELF_PROFILE_ID) == 0) { ... }` before the final `else`; leave the existing branch text and strings untouched.
**Warning signs:** "profile string not found in the source" or "profile string digest differs".

### Pitfall 5: Consumer equality compared across different profiles
**What goes wrong:** The flat path uses the scene/program profile and the ELF path the ELF profile; FPSCR/SR/device map differ and the hash never matches.
**Why it happens:** "existing flat-binary path" is ambiguous.
**How to avoid:** load both `guest.bin` and the flattened `guest.elf` into `DB_ELF_PROFILE_ID` machines; compare state plus the loaded RAM span. Record the interpretation in the disposition table.
**Warning signs:** equality fails only on `fpscr`/device-map fields; the guest's scene devices are unavailable under the ELF profile.

### Pitfall 6: Malformed-path check is vacuous
**What goes wrong:** The consumer calls `dbelf_flatten` on an unloaded machine; "machine untouched" is trivially true.
**Why it happens:** The loader never touches a machine.
**How to avoid:** load the valid flat image first; capture `db_inspect` + RAM hash; then call the malformed flatten; compare.
**Warning signs:** the malformed row passes even if `dbelf_flatten` is fed the valid file.

### Pitfall 7: Ledger test ids that do not resolve
**What goes wrong:** A row cites a suite that does not exercise it, or a label that does not exist.
**Why it happens:** Free-text `test` fields.
**How to avoid:** `suite:label` with a fixed suite→source map and exact-once label checks in `elf_loader_provenance`.
**Warning signs:** a ledger row's label appears zero or multiple times.

### Pitfall 8: Public artifacts carry planning vocabulary
**What goes wrong:** `evidence_contract` fails on the new ledger, consumer source, docs or tests.
**Why it happens:** Copying requirement IDs or `.planning` paths into public files.
**How to avoid:** descriptive names only in public artifacts; keep ids in `.planning`. `[VERIFIED: tests/test_evidence_contract.py:43-50]`
**Warning signs:** `evidence_contract` reports a public-file hit.

### Pitfall 9: Committed toolchain ELF
**What goes wrong:** The consumer test writes `guest.elf` into a tracked path or someone `git add`s `build-phase9` content.
**Why it happens:** Scratch path confusion.
**How to avoid:** read from `build-phase9/guest/guest.elf`; write only to `tempfile` dirs; keep the no-committed-binary scan green.
**Warning signs:** `scan_committed_binaries` fails with "committed ELF image".

## Code Examples

### Profile branch shape (safe insertion)
```c
/* Source: src/dreamblast.c:265-312 shape; ELF branch inserted before the final else. */
const int elf = strcmp(profile_id, DB_ELF_PROFILE_ID) == 0;
if (strcmp(profile_id, DB_PROFILE_ID) != 0 &&
    strcmp(profile_id, DB_SCENE_PROFILE_ID) != 0 &&
    strcmp(profile_id, DB_PROGRAM_PROFILE_ID) != 0 && !video && !elf) return DB_UNSUPPORTED;
...
} else if (strcmp(profile.id, DB_PROGRAM_PROFILE_ID) == 0) {
    profile.unsupported = "...program...";
    ...
} else if (strcmp(profile.id, DB_ELF_PROFILE_ID) == 0) {
    /* Declared direct-load ELF boot state; no device-behaviour change. */
    profile.unsupported = "...";
    profile.ram_base = DB_SCENE_RAM_BASE;
    profile.ram_size = DB_SCENE_RAM_SIZE;
    profile.entry = DB_PROGRAM_ENTRY;
    profile.stack = DB_PROGRAM_STACK;
    profile.image_max = DB_ELF_IMAGE_MAX;
    profile.initial_gpr[15] = DB_PROGRAM_STACK;
    profile.initial_sr = UINT32_C(0x400000f0);
    profile.initial_vbr = 0U;
    profile.initial_fpscr = UINT32_C(0x00040000);
    profile.initial_pr = DB_PROGRAM_EXIT;
} else {
    /* diagnostic, unchanged */
}
```

### `db_create` flags and capacity
```c
/* Source: src/dreamblast.c:314-345 shape. */
machine->elf = strcmp(profile.id, DB_ELF_PROFILE_ID) == 0 ? 1U : 0U;
machine->program = (strcmp(profile.id, DB_PROGRAM_PROFILE_ID) == 0 || machine->elf != 0U) ? 1U : 0U;
machine->boot_sr = profile.initial_sr;
machine->boot_vbr = profile.initial_vbr;
machine->boot_fpscr = profile.initial_fpscr;
machine->boot_pr = profile.initial_pr;
machine->boot_t = profile.initial_t;
machine->image_capacity = large_ram(machine) ? (size_t)profile.image_max : (size_t)DB_RAM_SIZE;
...
machine->scene_image = calloc(1U, machine->image_capacity);
```

### Consumer equality (host)
```c
/* Source: Phase 25 dbelf_flatten contract + src/dreamblast.c db_load. */
db_profile profile;
dbelf_limits limits;
dbelf_image info;
uint8_t flat[DB_ELF_IMAGE_MAX];
uint8_t elf_image[DB_ELF_IMAGE_MAX];
db_machine *flat_machine = NULL, *elf_machine = NULL;

if (db_get_profile(DB_ELF_PROFILE_ID, &profile) != DB_OK) return fail("profile");
limits.ram_base = profile.ram_base;
limits.ram_size = profile.ram_size;
limits.image_max = profile.image_max;
if (dbelf_flatten(elf, elf_len, &limits, elf_image, sizeof(elf_image), &info) != DBELF_OK)
    return fail(dbelf_reason_name(info.reason));
if (db_create(DB_ELF_PROFILE_ID, &flat_machine) != DB_OK ||
    db_create(DB_ELF_PROFILE_ID, &elf_machine) != DB_OK) return fail("create");
if (db_load(flat_machine, flat, flat_len, profile.entry, profile.entry) != DB_OK ||
    db_load(elf_machine, elf_image, info.length, info.load_address, info.entry) != DB_OK)
    return fail("load");
/* hash snapshot fields + loaded RAM span, compare */
```

### Ledger row validation shape
```python
# Source: tests/test_elf_loader_metadata.py:98-121 pattern.
keys = {'id','address','width','access','behaviour','profiles','citation','grade','test'}
for row in rows:
    if set(row) != keys: raise ProvenanceError('ledger row keys differ')
    if row['width'] not in (8,16,32): raise ProvenanceError('ledger width')
    if row['access'] not in ('r','w','rw'): raise ProvenanceError('ledger access')
    if row['grade'] not in ('M','C','E','K','S'): raise ProvenanceError('ledger grade')
    if not row['citation'].get('document') or not row['test']:
        raise ProvenanceError('ledger row lacks a citation or test')
    suite, _, label = row['test'].partition(':')
    if suite not in required_suites or source_text(suite).count(label) != 1:
        raise ProvenanceError('ledger test id does not resolve')
```

## State of the Art

| Old Approach | Current Approach | When Changed | Impact |
|--------------|------------------|--------------|--------|
| Program profile re-used for loaded programs (64 KiB image, FPSCR RZ) | New `dreamcast-direct-load-elf` profile (128 KiB, FPSCR RN, PR exit) | v0.8 Phase 26 | A toolchain ELF with non-empty `.bss` in the standard layout can load; compiled `-m4-single-only` code sees the ABI default rounding. `[CITED: .planning/research/V08-ELF-SEMANTICS.md]` |
| Device stand-ins undocumented as a set | `elf_stub_literals.json` with per-row citation, grade and test id | v0.8 Phase 26 | Every P4/syscall/cable stand-in is attributable; current behaviour only. |
| `objcopy` only for the project guest | `dbelf_flatten` + `db_load` in the consumer; `objcopy` retained for the outside serial example | v0.8 | Project guest uses the bounded loader; admitted outside evidence is not re-qualified. |

**Deprecated/outdated:**
- The 64 KiB cap as the only large-RAM image capacity: the ELF profile is 128 KiB; scene/program stay 64 KiB.
- The revision-7 assertions and pins throughout the SDK: revision 8 is required by the additive profile id.

## Assumptions Log

| # | Claim | Section | Risk if Wrong |
|---|-------|---------|---------------|
| A1 | The ELF profile should reuse the program machine flags (program-like) rather than scene/video flags. | Implementation answers 1–4 | If the owner expects P4/cable reachability or a runnable scene guest under the ELF profile, more Core/device work is needed; the ledger reachability table changes. |
| A2 | "Existing flat-binary path" means `db_load` of the same admitted `guest.bin` under the ELF profile, not the scene-profile compiled-guest run. | Implementation answer 5 | A different comparison basis changes the equality claim and may require excluding profile state. |
| A3 | Add four boot fields to `db_profile` rather than keep internal constants. | Implementation answer 1 | If the planner keeps constants, the public profile cannot report SR/VBR/FPSCR/PR; tests must use the private header. |
| A4 | The ledger requires 17 rows (8 P4 + CCR + 2 cable + 6 syscall slots). | Implementation answer 4 | A different row set changes the pinned count/pin; the requirement allows adding rows. |
| A5 | Ledger test ids resolve as `suite:label` with a fixed suite→source map. | Implementation answer 4 | A weaker `test` check still satisfies "non-empty" but not "exercised"; a stricter one may need markers in more suites. |
| A6 | Adding an ELF-only reserved-region guard in `db_load` is acceptable. | Implementation answer 3 | If omitted, a direct caller can load into `[0x8C000000,0x8C004000)`; the loader still refuses segments there. |
| A7 | The `unsupported` string can mirror the program profile's (including `FPU`) per the established documented-limit precedent. | Implementation answer 1 | A false public claim if the string is read as support; the planner must choose and document it. |
| A8 | Core grows by roughly 20–40 lines; no stop change is needed. | Inventory/validation | A larger change still fits under 3,500, but the recorded total changes. |

## Open Questions (RESOLVED)

1. **Does the ELF profile expose P4/cable stand-ins?**
   - What we know: P4 requires `scene`; cable requires `video`; the recommended ELF profile is program-like. `[VERIFIED: src/dreamblast.c:145-171]`
   - What's unclear: whether the ledger's purpose is to document the emulator's stand-ins across profiles (recommended) or only the ELF profile's reachable set.
   - Recommendation: document profile reachability per row; do not enable device behaviour in v0.8.

2. **Which exact `unsupported` string does the ELF profile declare?**
   - What we know: it is public text and may include `FPU` per the scene-profile precedent. `[VERIFIED: docs/verification.md:1105-1109]`
   - What's unclear: whether the phase claims float support or only declares the FPSCR boot value.
   - Recommendation: mirror the program string, keep `FPU` as a documented limit, and add the ELF boot-state wording; record the choice.

3. **Should the ELF profile's `db_load` guard the reserved region?**
   - What we know: the loader refuses segments there; `db_load` does not. `[VERIFIED: loader/dreamblast_elf.c:156-159; src/dreamblast.c:360-364]`
   - Recommendation: add the ELF-only guard for defense in depth; it is a few lines and preserves other profiles.

4. **What is the exact Core line total after the edits?**
   - What we know: 3,003 today; stop 3,500. `[VERIFIED: tools/linux_portable.py:214-228]`
   - Recommendation: measure after the Core edits and record it in `docs/verification.md` and the phase line-check record.

## Environment Availability

| Dependency | Required By | Available | Version | Fallback |
|------------|------------|-----------|---------|----------|
| CMake | Build/test | ✓ | 4.4.3 (min 3.26) | — |
| Python | Provenance/consumer/inventory suites | ✓ | 3.15.2 (min 3.9) | — |
| C17 compiler | Core/suites | ✓ | Apple clang 21.0.0 | GCC in the Linux lane |
| CTest | Canonical runner | ✓ | 4.4.3 | — |
| git | Provenance/no-binary scan | ✓ | 2.41.0 | — |
| Ninja | Build generator | ✓ | 1.13.2 | Unix Makefiles |
| SH-4 toolchain | Consumer lane, `guest.elf` | ✓ | GCC 16.2.0, Binutils 2.47 | None for the local tier; the suite is macOS-only |
| Docker | Phase 27 Linux lane | ✓ | 29.5.2 | Phase 27 decision |

**Missing dependencies with no fallback:** None for Phase 26. The retained toolchain and admitted scratch are present.
**Missing dependencies with fallback:** None blocking; the Linux portable lane does not run the local consumer suite.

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
| BOOT-01 | Profile boot state and documented deviations | unit (C) + provenance | `ctest --test-dir build -R '^elf_loader_state$'` | ❌ Wave 0 (extend existing suite) |
| BOOT-02 | 128 KiB retained image; reserved region refusal; `.bss` span loads | unit (C) + provenance | `ctest --test-dir build -R '^elf_loader_state$'` and `-R '^elf_loader_provenance$'` | ❌ Wave 0 |
| BOOT-03 | API revision 8; other profiles unchanged | unit (C) + full gate | `ctest --test-dir build -R '^(api_contract|installed_consumer|host_driver_contract|float_pins|core_bound)$'` | ⚠️ Existing files need revision edits |
| BOOT-04 | `rts` → `DB_STOP_PROGRAM_RETURN`; reset/load state; double-load equality | unit (C) | `ctest --test-dir build -R '^elf_loader_state$'` | ❌ Wave 0 |
| STUB-01 | Ledger rows, citations, grades, test ids, pin | provenance | `ctest --test-dir build -R '^elf_loader_provenance$'` | ❌ Wave 0 |
| STUB-02 | Current behaviour only; no device changes | provenance + regressions | `ctest --test-dir build -R '^(elf_loader_provenance|system_state|serial_capture|holly_state)$'` | ⚠️ Existing regressions |
| CONS-01 | Installed/relocated ELF load equals flat load | integration (local) | `ctest --test-dir build -R '^elf_consumer_contract$'` | ❌ Wave 0 |
| CONS-02 | Malformed reason; machine/RAM unchanged | integration (local) | `ctest --test-dir build -R '^elf_consumer_contract$'` | ❌ Wave 0 |
| CONS-03 | Synthesized fixtures; no committed binary | provenance | `ctest --test-dir build -R '^elf_loader_provenance$'` | ✅ Existing scan, extend |
| CONS-04 | Outside serial example keeps `objcopy`; disposition recorded | regression + planning doc | `ctest --test-dir build -R '^(outside_program_run|outside_program_consumers)$'` | ✅ Existing |

### Sampling Rate
- **Per task commit:** the focused suite(s) for the file touched (`elf_loader_state`, `elf_loader_provenance`, `elf_consumer_contract`, or the revision-affected suites).
- **Per wave merge:** `sh scripts/check.sh -DDREAMBLAST_TIER=portable` (all revision/inventory suites and the loader suites are portable).
- **Phase gate:** `sh scripts/check.sh` (full tier) plus the Clang ASan/UBSan portable check; run serially and in the background, per the owner preference.
- **Consumer lane:** local tier only; run `elf_consumer_contract` after `compiled_guest_admission` and `installed_consumer`.

### Wave 0 Gaps
- [ ] `include/dreamblast/dreamblast.h` — `DB_ELF_PROFILE_ID`, `DB_ELF_IMAGE_MAX`, `DB_API_REVISION` 8, boot fields.
- [ ] `src/db_internal.h` / `src/dreamblast.c` — machine boot fields, image capacity, ELF profile branch, `initialize` boot values, optional reserved guard.
- [ ] `tests/test_elf_loader_state.c` — ELF-profile boot/128 KiB/return/double-load/reserved rows (include `src` for private state).
- [ ] `tests/fixtures/sh4/elf_stub_literals.json` — 17-row ledger.
- [ ] `tests/test_elf_loader_metadata.py` — ledger validation, test-id resolution, pin, negative controls.
- [ ] `tests/consumer/elf.c` + `tests/consumer/CMakeLists.txt` — installed/relocated ELF consumer and elf-target containment.
- [ ] `tests/test_elf_consumers.py` — `elf_consumer_contract` harness.
- [ ] Revision-8 edits: `tests/test_api.c`, `tests/consumer/main.c`, `tests/host-consumer/CMakeLists.txt`, `tests/host-consumer/scene_contract.c`, `tools/macos/SceneHost.m`, `tests/fixtures/sh4/float_pins.json`, `tests/test_float_pins.py`, `docs/verification.md`.
- [ ] Inventory edits: `CMakeLists.txt`, `tests/required-suites.json`, `tests/test_scene_qualification.py`, `tests/required-controls.json`, `tools/verification.py` `LEDGER_PINS`, `docs/verification.md`.
- [ ] Disposition table entry for the `objcopy`/ELF divergence.
- [ ] Framework install: none.

## Security Domain

> `security_enforcement` is `true`, ASVS level 1. `[VERIFIED: .planning/config.json]`

### Applicable ASVS Categories
| ASVS Category | Applies | Standard Control |
|---------------|---------|-----------------|
| V2 Authentication | no | — |
| V3 Session Management | no | — |
| V4 Access Control | no | — |
| V5 Input Validation | yes | Existing `dbelf_flatten` `uint64_t` difference-form bounds, two-pass plan/commit, explicit LE reads; profile limits drive the window. `[VERIFIED: loader/dreamblast_elf.c:72-237]` |
| V6 Cryptography | no | — |

### Known Threat Patterns for this stack
| Pattern | STRIDE | Standard Mitigation |
|---------|--------|---------------------|
| 128 KiB capacity mismatch / heap overflow | Tampering | One machine capacity from `profile.image_max`; allocate and validate with the same value. |
| Segment in the loader-owned region | Tampering | Loader `RESERVED_REGION`; optional ELF-only `db_load` guard. |
| Boot-state drift (FPSCR/SR/PR) | Tampering / repudiation | Profile-carried boot fields; `initialize` on load/reset; private-state assertions. |
| Ledger citation/test fabrication | Repudiation | Provenance schema, exact-once test labels, pinned digest/row count, negative controls. |
| Committed toolchain binary | Information disclosure / rights | Ignored scratch, manifest hash, tracked-binary scan. |
| Malformed ELF changes machine state | Tampering | `dbelf_flatten` is pure; consumer compares snapshot/RAM before and after. |

## Sources

### Primary (HIGH confidence)
- `include/dreamblast/dreamblast.h:8-38` — profile ids, RAM/window constants, `DB_PROGRAM_EXIT`, `DB_API_REVISION`. Verbatim: `#define DB_PROGRAM_PROFILE_ID "dreamcast-direct-load-program"`, `#define DB_SCENE_RAM_BASE UINT32_C(0x8c000000)`, `#define DB_SCENE_RAM_SIZE UINT32_C(0x01000000)`, `#define DB_SCENE_IMAGE_MAX UINT32_C(65536)`, `#define DB_PROGRAM_IMAGE_MAX UINT32_C(65536)`, `#define DB_PROGRAM_EXIT UINT32_C(0xfffffff0)`, `#define DB_API_REVISION UINT32_C(7)`.
- `include/dreamblast/dreamblast.h:63-71` — `db_profile` fields. Verbatim: `uint32_t ram_base, ram_size, entry, stack, mailbox, max_budget;`, `uint32_t initial_gpr[16];`, `uint32_t little_endian;`, `uint32_t vram_base, vram_size, image_max, initial_t;`.
- `src/db_internal.h:19,28` — `DB_SR_INITIAL UINT32_C(0x400000f0)`, `DB_FPSCR_INITIAL UINT32_C(0x00040001)`.
- `src/db_internal.h:67-113` — `struct db_machine` fields (`scene`, `program`, `image_length`, `image_address`, `image_entry`, `sr`, `vbr`, `fpscr`, `pr`, `t`, `image_*`).
- `src/db_internal.h:138-168` — `span_contains`, `large_ram`, `ram_base`, `ram_size`, `alias_view`.
- `src/dreamblast.c:48-50` — `image_capacity`. Verbatim: `return large_ram(machine) ? (size_t)DB_SCENE_IMAGE_MAX : (size_t)DB_RAM_SIZE;`.
- `src/dreamblast.c:206-263` — `initialize`. Verbatim: `machine->state.t = 0U;`, `machine->sr = DB_SR_INITIAL & ~UINT32_C(1);`, `machine->pr = machine->program != 0U ? DB_PROGRAM_EXIT : 0U;`, `machine->ssr = machine->spc = machine->sgr = machine->vbr = machine->gbr = 0U;`, `machine->fpscr = DB_FPSCR_INITIAL;`.
- `src/dreamblast.c:265-312` — `db_get_profile` branch structure and profile strings.
- `src/dreamblast.c:314-347` — `db_create` flags and `scene_image` allocation. Verbatim: `machine->program = strcmp(profile.id, DB_PROGRAM_PROFILE_ID) == 0 ? 1U : 0U;`, `machine->scene_image = calloc(1U, DB_SCENE_IMAGE_MAX);`.
- `src/dreamblast.c:358-386` — `db_load`/`db_reset`. Verbatim: `length > image_capacity(machine) || !span_contains(address, length, ram_base(machine), ram_size(machine)) || entry < address || (uint64_t)(entry - address) >= (uint64_t)length) return DB_INVALID_ARGUMENT;`.
- `src/db_cpu.c:627-641, 654-668` — decode profile selection and `DB_STOP_PROGRAM_RETURN`; RTS row at line 505.
- `src/dreamblast.c:145-180` — `resolve_memory` P4/CCR/serial/cable gates.
- `loader/dreamblast_elf.h:13-57` — status/reason/limits/image/flatten contract.
- `loader/dreamblast_elf.c:12, 72-237` — parser/flattener; reserved rule. Verbatim: `const uint64_t reserved_end = (uint64_t)limits->ram_base + DBELF_RESERVED_SIZE;`.
- `tests/elf_loader_cases.h:5-30, 84-120` — synthesized ELF builders and constants.
- `tests/test_elf_loader_state.c:31-32, 340-446` — suite limits (128 KiB) and the load/reset/equality group.
- `tests/test_elf_loader_metadata.py:18-35, 98-137` — provenance constants and no-committed-binary scan.
- `tests/test_outside_consumers.py:27-175` — installed/relocated package pattern.
- `tools/compiled_artifact.py:27-34, 285-320` — toolchain flags, `guest.elf`/`guest.bin`, manifest artifact hashes.
- `tests/required-suites.json` — schema 2 inventory (77 today).
- `tests/test_scene_qualification.py:301-329` — expected sets and `56`/`21` assertions.
- `tests/required-controls.json:626` — tier-contract line (56/21/77).
- `tools/verification.py:584-724` — `LEDGER_PINS`; last element count 631.
- `docs/verification.md:571` — inventory sentence (77/56/21); `:1111-1112` — Core sentence (3,003/revision 7).
- `tests/test_core_bound.py:60-68, 104-120` — public sentence checks.
- `tests/test_holly_metadata.py:91-95, 519-525` — profile-string regexes and hashes.
- `tests/consumer/main.c:5-6` — revision-7 static asserts.
- `tests/host-consumer/CMakeLists.txt:13` and `scene_contract.c:12,116` — revision-7 package checks.
- `tools/macos/SceneHost.m:27` — revision-7 static assert.
- `tests/fixtures/sh4/float_pins.json` — `api.revision 7` and header SHA.
- `tests/test_float_pins.py:439` — control that hard-codes revision 8.
- `.planning/config.json` — `nyquist_validation` true, `security_enforcement` true.
- `.planning/phases/26-elf-boot-profile-stub-ledger-and-consumer-lane/26-CONTEXT.md` — locked decisions.
- `.planning/research/V08-GAME-PLAN.md`, `V08-ELF-SEMANTICS.md`, `V08-ELF-SECURITY.md`, `V08-ELF-API-PLACEMENT.md`, `V08-ELF-VERIFICATION.md` — binding owner decisions and resolved contradictions.
- `.planning/phases/25-bounded-elf32-parser-and-flatten/25-CONTEXT.md`, `25-RESEARCH.md` — the loader contract this phase consumes.
- Local probe: `build-phase9/prefix/bin/sh-elf-readelf -h -l build-phase9/guest/guest.elf` — ELF32 LE, `ET_EXEC`, `EM_SH`, `e_flags 0x11`, entry `0x8c010000`, one `PT_LOAD` filesz=memsz=0xac.

### Secondary (MEDIUM confidence)
- `.planning/research/V08-ELF-SEMANTICS.md` — SH-4 reset values, the FPSCR RN rationale, the standard-layout `.bss` arithmetic, dcload/KOS/BIOS-slot background.
- `.planning/research/V08-ELF-VERIFICATION.md` — tier/cost/rights and the five-suite inventory recommendation.

### Tertiary (LOW confidence)
- None. No external web source was fetched this session; external hardware facts are cited from the project reports above and were not re-derived here.

## Metadata

**Confidence breakdown:**
- Standard stack: HIGH — read the build files and toolchain probes.
- Architecture/profile mechanics: HIGH — read `db_get_profile`, `db_create`, `initialize`, `db_load`, `db_reset`, `db_decode_init` and `resolve_memory`.
- Stub ledger schema and reachability: HIGH for the code gates; MEDIUM for the exact citation page/grade of each row (the P4/timer pages come from existing fixtures; cable/syscall grades are project-report citations).
- Consumer lane: HIGH for the package/consumer pattern and `guest.elf` contents; MEDIUM for the exact "existing flat-binary path" interpretation.
- Inventory/revision edits: HIGH — every file and current value was read this session.
- Core line delta: MEDIUM — no prototype was built.

**Research date:** 2026-12-09
**Valid until:** 2026-01-08 (30 days; the repo is stable and the phase is self-contained)
