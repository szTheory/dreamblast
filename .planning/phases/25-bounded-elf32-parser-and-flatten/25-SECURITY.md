---
phase: "25"
slug: "bounded-elf32-parser-and-flatten"
status: verified
threats_open: 0
asvs_level: 1
created: "2026-12-09"
---

# Phase 25 — Security

> Per-phase security contract: threat register, accepted risks, and audit trail.

---

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Untrusted ELF bytes | Host hands a borrowed buffer to `dbelf_flatten`; no path, no I/O, no allocation | ELF32 header, program-header table and segment bytes |
| Flattened image | `dbelf_flatten` writes caller-owned `out` only after full acceptance | Flat SH-4 image, load address, entry, segment count, length |
| Machine mutation | `db_load` re-validates the flattened span and owns the copied image | Load address, entry, byte length |
| Counted-tree identity | `loader/` is outside `core-inputs.txt`, `core_source_paths()` and `tracked_core_lines()` | Core and loader line totals recorded side by side |

---

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|
| T-25-01 | Tampering | `dbelf_flatten` phdr file-bounds check | critical | mitigate | `p_offset <= elf_length` then `p_filesz <= elf_length - p_offset` in `uint64_t`; refuse `SEGMENT_FILE_BOUNDS` | closed |
| T-25-02 | DoS | `dbelf_flatten` span cap | high | mitigate | span `max_end - min_start <= limits->image_max` computed in `uint64_t` before any zero-fill | closed |
| T-25-03 | Information disclosure / DoS | `dbelf_flatten` header field reads | medium | mitigate | explicit `le16`/`le32` byte shifts; no struct-cast of header bytes | closed |
| T-25-04 | Tampering | `dbelf_flatten` commit | high | mitigate | plan-then-commit: write `out` only after every check passes; canary `out` in tests | closed |
| T-25-05 | Tampering | `dbelf_flatten` header parse | medium | mitigate | never read `e_shoff`/`e_shnum`/`e_shentsize`/`e_shstrndx`; stripped positive row loads | closed |
| T-25-06 | Tampering | `dbelf_flatten` address model | high | mitigate | accept only P1 inside `[ram_base, ram_base+ram_size)` with `p_vaddr == p_paddr`; refuse P2/P4/BIOS and the reserved `[ram_base, ram_base+0x4000)` | closed |
| T-25-07 | Tampering | `dbelf_flatten` segment scan | medium | mitigate | pairwise `[vaddr, vaddr+memsz)` overlap including BSS tails; adjacency passes | closed |
| T-25-08 | Code execution of zeros | `dbelf_flatten` entry rule | high | mitigate | entry inside a file-backed `PF_X` `PT_LOAD` with `p_filesz > 0`, not BSS | closed |
| T-25-09 | Tampering | `dbelf_flatten` flags check | medium | mitigate | accept machine class `e_flags & 0x1f` in {9,0xc,0x10,0x11,0x12}; refuse `EF_SH_PIC`/`EF_SH_FDPIC` | closed |
| T-25-10 | Tampering | `dbelf_flatten` segment policy | medium | mitigate | refuse `PT_DYNAMIC`/`PT_INTERP`/`PT_TLS`; ignore other non-`PT_LOAD` | closed |
| T-25-SC (25-01) | Tampering | npm/pip/cargo installs | high | mitigate | package-legitimacy gate — Phase 25 installs no package; the table is empty and no install task exists | closed |
| T-25-11 | Tampering | `dbelf_flatten` phdr file-bounds check | critical | mitigate | refusal rows pin `p_offset`/`p_filesz` wrap and `filesz = length - offset + 1` → `SEGMENT_FILE_BOUNDS` | closed |
| T-25-12 | DoS | `dbelf_flatten` span cap | high | mitigate | exact-capacity and cap-plus-one rows pin `SPAN_TOO_LARGE` before zero-fill | closed |
| T-25-13 | Information disclosure / DoS | `dbelf_flatten` header field reads | medium | mitigate | header/phdr byte sweeps exercise explicit-read paths with no over-read or crash | closed |
| T-25-14 | Tampering | `dbelf_flatten` commit | high | mitigate | every refusal row canaries `out` with `0xA5` and asserts it unchanged | closed |
| T-25-15 | Tampering | `dbelf_flatten` header parse | medium | mitigate | garbage-section-header positive row proves `e_shoff`/`e_shnum`/`e_shentsize`/`e_shstrndx` are never trusted | closed |
| T-25-16 | Tampering | `dbelf_flatten` address model | high | mitigate | rows pin P2/P4/physical/BIOS and reserved-region refusals and `p_vaddr != p_paddr` | closed |
| T-25-17 | Tampering | `dbelf_flatten` segment scan | medium | mitigate | file-bytes, BSS-tail and identical overlap rows plus an adjacent-row positive | closed |
| T-25-18 | Code execution of zeros | `dbelf_flatten` entry rule | high | mitigate | entry-before/after/in-BSS/non-exec rows pin `ENTRY_OUTSIDE`; entry-in-second-segment positive passes | closed |
| T-25-19 | Tampering | `dbelf_flatten` flags check | medium | mitigate | rows pin PIC/FDPIC and non-machine-class refusals and the accepted `{9,0xc,0x10,0x11,0x12}` class | closed |
| T-25-20 | Tampering | `dbelf_flatten` segment policy | medium | mitigate | non-power-of-two `p_align` refusal row plus the phdr-byte sweep's `p_type` (segment-type) behavior | closed |
| T-25-SC (25-02) | Tampering | npm/pip/cargo installs | high | mitigate | package-legitimacy gate — Phase 25 installs no package | closed |
| T-25-21 | Tampering | `dbelf_flatten` phdr file-bounds check | critical | mitigate | state suite + mutation lane pin the difference-form check | closed |
| T-25-22 | DoS | `dbelf_flatten` span cap | high | mitigate | span-cap rows and `memsz-cap-dropped` mutant gate the zero-fill cap | closed |
| T-25-23 | Information disclosure / DoS | `dbelf_flatten` header field reads | medium | mitigate | provenance no-struct-cast scan plus header/phdr sweeps | closed |
| T-25-24 | Tampering | `dbelf_flatten` commit | high | mitigate | output-canary refusal rows and `write-before-validate` mutant | closed |
| T-25-25 | Tampering | `dbelf_flatten` header parse | medium | mitigate | garbage-section-header positive row plus `section-headers-trusted` mutant | closed |
| T-25-26 | Tampering | `dbelf_flatten` address model | high | mitigate | alias refusal rows and address mutants | closed |
| T-25-27 | Tampering | `dbelf_flatten` segment scan | medium | mitigate | overlap rows and mutants | closed |
| T-25-28 | Code execution of zeros | `dbelf_flatten` entry rule | high | mitigate | entry rows and mutants | closed |
| T-25-29 | Tampering | `dbelf_flatten` flags check | medium | mitigate | flags refusal rows | closed |
| T-25-30 | Tampering | `dbelf_flatten` segment policy | medium | mitigate | `PT_DYNAMIC` row and non-`PT_LOAD` sweep behavior | closed |
| T-25-SC (25-03) | Tampering | npm/pip/cargo installs | high | mitigate | package-legitimacy gate — Phase 25 installs no package | closed |
| T-25-31 | Tampering | `dbelf_flatten` phdr file-bounds check | critical | mitigate | `sum-instead-of-difference` mutant is killed by the arithmetic group | closed |
| T-25-32 | DoS | `dbelf_flatten` span cap | high | mitigate | `memsz-cap-dropped` mutant is killed by the capacity group | closed |
| T-25-33 | Information disclosure / DoS | `dbelf_flatten` header field reads | medium | mitigate | `section-headers-trusted` mutant is killed by the header group | closed |
| T-25-34 | Tampering | `dbelf_flatten` commit | high | mitigate | `write-before-validate` mutant is killed by the segment group | closed |
| T-25-35 | Tampering | `dbelf_flatten` header parse | medium | mitigate | `phnum-bound-off-by-one` / `phoff-eq-length-accepted` mutants killed by the table group | closed |
| T-25-36 | Tampering | `dbelf_flatten` address model | high | mitigate | `vaddr-paddr-mismatch-accepted` / `odd-address-allowed` mutants killed by the address group | closed |
| T-25-37 | Tampering | `dbelf_flatten` segment scan | medium | mitigate | `overlap-dropped` / `bss-tail-overlap-allowed` mutants killed by the overlap group | closed |
| T-25-38 | Code execution of zeros | `dbelf_flatten` entry rule | high | mitigate | `entry-in-bss-accepted` / `entry-exec-dropped` mutants killed by the entry group | closed |
| T-25-39 | Tampering | `dbelf_flatten` flags check | medium | mitigate | the flags guard is exercised by the state suite's refusal rows | closed |
| T-25-40 | Tampering | `dbelf_flatten` segment policy | medium | mitigate | `filesz-gt-memsz-dropped` / `reason-offset-wrong` mutants killed by the segment group | closed |
| T-25-SC (25-04) | Tampering | npm/pip/cargo installs | high | mitigate | package-legitimacy gate — Phase 25 installs no package; the lane's isolation control forbids package tools | closed |

*Status: open · closed · open — below high threshold (non-blocking)*
*Severity: critical > high > medium > low — only open threats at or above workflow.security_block_on count toward threats_open*
*Disposition: mitigate (implementation required) · accept (documented risk) · transfer (third-party)*

---

## Accepted Risks Log

| Risk ID | Threat Ref | Rationale | Accepted By | Date |
|---------|------------|-----------|-------------|------|

No accepted risks.

---

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-12-09 | 44 | 44 | 0 | gsd-security-auditor |

---

## Sign-Off

- [x] All threats have a disposition (mitigate / accept / transfer)
- [x] Accepted risks documented in Accepted Risks Log
- [x] `threats_open: 0` confirmed
- [x] `status: verified` set in frontmatter

**Approval:** verified 2026-12-09
