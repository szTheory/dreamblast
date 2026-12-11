---
phase: "26"
slug: "elf-boot-profile-stub-ledger-and-consumer-lane"
status: verified
# threats_open = count of OPEN threats at or above workflow.security_block_on severity (the blocking gate)
threats_open: 0
asvs_level: 1
created: "2026-12-09"
---

# Phase 26 — Security

> Per-phase security contract: threat register, accepted risks, and audit trail.

---

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| ELF bytes -> loader | Untrusted ELF32 input crosses into the pure, allocation-free `dbelf_flatten` | Guest image bytes; bounded untrusted |
| Flattened image -> Core | A flattened span and boot state enter `db_load` under the ELF profile | Guest RAM image and entry point |
| Ledger file -> provenance check | The stub ledger is hand-authored and read as untrusted data before its pin is trusted | JSON citation/test rows |
| Suite source -> ledger `suite:label` | A row's "tested" claim must resolve to a real, exact-once label | Test identifiers |
| Consumer binary -> installed/relocated prefixes | The harness runs the consumer from a copied prefix with the original hidden | Machine-state hash output |
| Documentation -> machine check | Public deviation/disposition prose is asserted by `check_elf_docs` | Public documentation text |

---

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|
| T-26-01 | Tampering | Core boot state (`initialize`) | medium | mitigate | Boot fields carried on `db_profile` (`initial_sr/vbr/fpscr/pr`) and copied to `machine->boot_*` once in `db_create`; `initialize` replays them on create, load and reset (`src/dreamblast.c:248-257`, `:354-357`); the state suite asserts the private SR/VBR/FPSCR/PR. | closed |
| T-26-02 | Tampering | 128 KiB retained image (`db_create` allocation + `image_capacity`) | high | mitigate | One `machine->image_capacity` is set from `profile.image_max` in `db_create` (`src/dreamblast.c:359`) and used for the `scene_image` allocation and every `db_load`/`db_reset` capacity check (`:395`, `:405`), so a 131072-byte span can never overflow its buffer. | closed |
| T-26-03 | Tampering | Reserved region (`db_load`) | high | mitigate | An ELF-only guard in `db_load` refuses any span whose address begins below `ram_base + 0x4000` (`src/dreamblast.c:399-400`); the loader also refuses segments there; other profiles are unchanged. | closed |
| T-26-04 | Tampering / Repudiation | API revision change (`DB_API_REVISION` 8) | high | mitigate | `DB_API_REVISION` is 8 (`include/dreamblast/dreamblast.h:40`); every hard-coded revision-7 pin was swept atomically and `api_contract`/`installed_consumer`/`host_driver_contract`/`float_pins`/`core_bound` re-verify it under the full tier. | closed |
| T-26-05 | Repudiation | Stub ledger citation/test pins (`tests/fixtures/sh4/elf_stub_literals.json`, `tests/test_elf_loader_metadata.py`) | medium | mitigate | The provenance group strict-parses the ledger, requires a non-empty `citation.document` and a `suite:label` test on every row, resolves the label exact-once against a fixed suite-to-source map, and pins the raw SHA-256 plus the 17-row count; negative controls prove each check still raises. Live at the v0.8 FINAL REF: `PASS: elf_loader_provenance ... stub_rows=17 stub_sha=eea6f77af0b6 stub_controls=12 scans=clean` (the digest and control count advanced from `4df74e79f0d8`/7 in the phase 27 review fix IN-04). | closed |
| T-26-06 | Tampering | Malformed ELF path (`tests/consumer/elf.c`, `tests/test_elf_consumers.py`) | high | mitigate | `dbelf_flatten` is pure and refuses with a documented reason; the consumer loads the valid flat image first, then snapshots/RAM-hashes before and after the malformed call and asserts byte-identical state. `elf_consumer_contract` passes with both malformed reasons and `state=unchanged`. | closed |
| T-26-07 | Repudiation | Consumer equality claim (`elf_consumer_contract`) | medium | mitigate | The harness verifies the manifest `guest.elf`/`guest.bin` hashes, forces installed and relocated builds with the original prefix hidden, and asserts the two positive PASS lines are byte-identical. `elf_consumer_contract` passes (3.18 s). | closed |
| T-26-08 | Tampering / Repudiation | Inventory drift (78 = 56 + 22) and control-ledger pin (`tests/*.json`, `tools/verification.py`) | medium | mitigate | The six coordinated inventory edits landed together; `validate_ledger_pin` enforces the new last `LEDGER_PINS` element (raw SHA-256 + entry count); `scene_qualification_contract` and `tier_contract` assert 78/56/22 and `full:78`. Verified by the full canonical check: 78 suites, 636 control-ledger entries. | closed |
| T-26-09 | Repudiation | Boot-state deviation and disposition documentation (`docs/compiled-guest.md`, `tests/test_loader_bound.py`) | medium | mitigate | `check_elf_docs` asserts the deviation phrases (`round-to-nearest`, `DN=1`, `program-exit sentinel`) and the `objcopy` disposition row exactly once, with ten negative controls. Verified: `PASS: loader_bound ...`. | closed |
| T-26-SC | Tampering | npm/pip/cargo installs | low | accept | No package is installed in Phase 26; all inputs are repository sources and the already-retained toolchain. The package-legitimacy gate adds no install checkpoint this phase. | closed |

*Status: open · closed · open — below high threshold (non-blocking)*
*Severity: critical > high > medium > low — only open threats at or above workflow.security_block_on count toward threats_open*
*Disposition: mitigate (implementation required) · accept (documented risk) · transfer (third-party)*

---

## Accepted Risks Log

| Risk ID | Threat Ref | Rationale | Accepted By | Date |
|---------|------------|-----------|-------------|------|
| R-26-01 | T-26-SC | No package installation occurs in this phase; the supply-chain surface is unchanged from the retained toolchain. | project owner (phase plan) | 2026-12-09 |

*Accepted risks do not resurface in future audit runs.*

---

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-12-09 | 10 | 10 | 0 | orchestrator (L1 verification, asvs_level 1) |

---

## Sign-Off

- [x] All threats have a disposition (mitigate / accept / transfer)
- [x] Accepted risks documented in Accepted Risks Log
- [x] `threats_open: 0` confirmed
- [x] `status: verified` set in frontmatter

**Approval:** verified 2026-12-09
