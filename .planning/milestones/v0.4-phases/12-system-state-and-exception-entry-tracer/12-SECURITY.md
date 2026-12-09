---
phase: "12"
slug: system-state-and-exception-entry-tracer
status: verified
threats_open: 0
asvs_level: 1
created: "2026-11-23"
---

# Phase 12 — Security

> Per-phase security contract: threat register, accepted risks, and audit trail. Audited at ASVS level 1, block_on high; every mitigation was checked at file and line against the Phase 12 diff.

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Guest code to Core | Untrusted guest instructions drive SR/VBR/P4 state, TRAPA/RTE and post-increment loads | Instruction words, addresses |
| Host observer to Core | `db_read_memory` must never reach the guest-only P4 kind | Host read requests |
| Test fixtures to Core | Dormant record, literals and provenance JSON are trusted evidence | Digests, expected values |
| Local toolchain children | `sh-elf-as` and `sh-elf-objdump` run in the local tier | Generated assembler text, bounded output |

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|
| T-12-01 | Tampering | bus / db_read_memory, P4 kind | high | mitigate | `allow_system=0` from the observer; P4 kind only for exact aligned 32-bit addresses; canary refusal tests | closed |
| T-12-02 | Tampering | LDC SR MD=0, TRAPA BL=1, RTE SSR.MD=0 | medium | mitigate | Refused before any state change; whole-struct probe | closed |
| T-12-03 | Tampering | imm<<2, VBR+0x100 arithmetic | medium | mitigate | uint32_t arithmetic; wrap/outside-RAM end in stable FETCH_FAULT; UBSan lane | closed |
| T-12-04 | DoS | dormant_runner image reads | low | mitigate | Bounded fread and bounded budget parsing | closed |
| T-12-05 | Repudiation | dormant_equivalence.json | medium | mitigate | Recorded Core and header digests match f7c0729; mutation controls | closed |
| T-12-06 | Info disclosure | literals file, consumer, SUMMARY | low | mitigate | Citations by document, revision, section and page only; no private paths | closed |
| T-12-07 | Tampering | new LDC/STC/.L decode masks | high | mitigate | Exact masks; neighbour and exclusion tables in both profiles | closed |
| T-12-08 | Elevation of privilege | P4 via load32/store32 | high | mitigate | Exact address, width and alignment; refusal matrix against the f7c0729 baseline | closed |
| T-12-09 | Tampering | fault paths of post-increment and STC.L forms | medium | mitigate | Validate before commit; probe compares whole struct | closed |
| T-12-10 | Tampering | system.json, literals file | medium | mitigate | Strict JSON, reviewed pin, digest and copy checks, ten mutation controls | closed |
| T-12-11 | DoS | sh-elf-as/objdump children | low | mitigate | 30 s deadline, 1 MiB output bound, process-group kill, CTest timeout | closed |
| T-12-12 | Repudiation | crosscheck evidence | medium | mitigate | Missing tool fails; JUnit validation rejects skipped or empty evidence | closed |
| T-12-13 | Info disclosure | docs/verification.md, system.json | low | mitigate | No private paths or planning references in the Phase 12 diff | closed |
| T-12-SC | Tampering | package installs | high | mitigate | No manifest or lockfile changed; no fetch or install in CMake | closed |

## Accepted Risks Log

No accepted risks.

## Advisories (non-blocking, not counted in threats_open)

- IN-04: `db_read_memory` relies on the single `allow_system=0` literal and has no explicit `DB_MEMORY_SYSTEM` refusal. Low and latent: a regression would crash the existing canary test rather than refuse cleanly. Recommended defense in depth early in Phase 13.
- Pre-existing and out of Phase 12 scope: `docs/verification.md` line 277 cites a private planning path, conflicting with the self-contained public-artifact rule. Phase 14 documentation work owns it.

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-11-23 | 14 | 14 | 0 | gsd-security-auditor (orchestrator-written) |

## Sign-Off

- [x] All threats have a disposition (mitigate / accept / transfer)
- [x] Accepted risks documented in Accepted Risks Log
- [x] `threats_open: 0` confirmed
- [x] `status: verified` set in frontmatter

**Approval:** verified 2026-11-23
