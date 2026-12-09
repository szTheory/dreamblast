---
phase: "15"
slug: "third-party-judge"
status: verified
# threats_open = count of OPEN threats at or above workflow.security_block_on severity (the blocking gate)
threats_open: 0
asvs_level: 1
created: "2026-12-01"
---

# Phase 15 — Security

> Per-phase security contract: threat register, accepted risks, and audit trail.
> Audit depth: ASVS level 1 presence checks by read, grep and git over the cited files (no build or run by the auditor).

---

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Network to local corpus | Hash-pinned HTTPS fetch of third-party test vectors into an ignored directory | Binary vector files (untrusted until hashed) |
| Local corpus to C reader | The judge harness parses downloaded binary records | Fixed-size binary records |
| Test seam to Core | Private bus pointer in the library, NULL by default | Memory accesses from test code |
| Evidence identity | Source list, ledger pin and public-text gate decide whether recorded evidence is current | Digests and control lines |
| Public text | Source, tests, tools and docs are scanned; planning records are not published | Paths, identifiers, citations |

---

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|
| T-15-01 | Tampering | tests/required-controls.json | high | mitigate | Raw-byte SHA-256 and count pinned in code, enforced before use, with a wiring control | closed |
| T-15-02 | Repudiation | unarchived v0.4 records | high | mitigate | Copy and digest before any run; stop on a prefix mismatch | closed |
| T-15-03 | Information disclosure | committed records and lane output | medium | mitigate | Digest-only record, stripped scratch prefix, grep gates | closed |
| T-15-04 | Denial of service | throughput runner children | low | mitigate | 120 s timeout per child and bounded reads | closed |
| T-15-05 | Tampering | altered download or local file | high | mitigate | Per-file SHA-256 pin, hash before atomic rename, re-hash before judging | closed |
| T-15-06 | Denial of service | oversized or truncated response | medium | mitigate | 394001-byte read cap and 20 s timeout | closed |
| T-15-07 | Elevation of privilege | file name from a manifest or the bootstrap listing | high | mitigate | Name refusal before any path use (ASCII, no separators or leading dot), strict pattern for manifest names, fixed directory, no-follow opens, nothing downloaded is executed or extracted | closed |
| T-15-08 | Elevation of privilege | C record reader | high | mitigate | Exact file size and every header checked before indexing; sanitizer run over all files | closed |
| T-15-09 | Information disclosure | logs and records | medium | mitigate | Values off by default, no value or home path committed, public scan | closed |
| T-15-10 | Tampering | db_bus pointer in the shipped library | medium | mitigate | Private uninstalled header, NULL default, no public setter; equivalence proven by lanes here and the sweep in 15-06 | closed |
| T-15-11 | Tampering | vector ledger counts and rules | high | mitigate | Count equality, unused and unknown rule refusals, coverage check, review of any ledger commit | closed |
| T-15-12 | Spoofing | portable result presented as judgement | medium | mitigate | Separate suite names and tiers; missing corpus fails; no skip code | closed |
| T-15-13 | Information disclosure | synthetic records and control lines | medium | mitigate | Project-authored values; control lines carry labels only | closed |
| T-15-14 | Denial of service | hanging harness child | low | mitigate | Child timeout in the runner and CTest TIMEOUT | closed |
| T-15-15 | Tampering | Core source lists and build identity | high | mitigate | One derived list, equality control with CMake, one-byte identity control per file, all three pinned in the ledger | closed |
| T-15-16 | Tampering | guest rebuild output | high | mitigate | Reviewed image size and digest refusal in each builder; preserved copies from step zero | closed |
| T-15-17 | Information disclosure | split record | low | mitigate | Digests and relative paths only | closed |
| T-15-18 | Tampering | dispatch rewrite changing behavior | high | mitigate | Exhaustive sweep with negative control, mutants, dormant record, guests, vector lane and ledgered table checks pinned in the same commit | closed |
| T-15-19 | Elevation of privilege | decode index and row lookup | high | mitigate | 65536-entry index covers every 16-bit word, row index bounded by the static assert, sanitizer sweep through both full checks | closed |
| T-15-20 | Denial of service | 64 KiB per instance | low | accept | Small beside the 26 MiB scene instance | closed |
| T-15-21 | Spoofing | claims edited after evidence was produced | medium | mitigate | Public-text checks re-run on current text at every acceptance path; review reads the final text | closed |
| T-15-22 | Tampering | file excluded from identity | high | mitigate | Only two named prose files and .DS_Store are excluded; stale controls for every other class | closed |
| T-15-23 | Repudiation | replaced citations overstating support | medium | mitigate | Pinned commits, grade labels, gap labels and an audit row per URL | closed |
| T-15-24 | Information disclosure | records and docs | medium | mitigate | Public scan, relative paths only | closed |
| T-15-25 | Tampering | moved CPU code changing behavior | high | mitigate | Unchanged mutant results and first failing lines, both full checks, dormant record, recorded guests and the vector lane | closed |
| T-15-26 | Tampering | consumer-record source list lagging the new unit | medium | mitigate | Build identity covers both files and is checked on the same records; gap written into the split record and closed by the derived list in 15-05 | closed |
| T-15-SC | Tampering | supply chain (dependencies, toolchain) | high | mitigate | No dependency or manifest files added; no package fetch in build, tools or scripts; toolchain recipe unchanged and never rebuilt | closed |

*Status: open · closed · open — below high threshold (non-blocking)*
*Severity: critical > high > medium > low — only open threats at or above workflow.security_block_on count toward threats_open*
*Disposition: mitigate (implementation required) · accept (documented risk) · transfer (third-party)*

T-15-24 note: the auditor found two absolute workspace paths in a tracked planning record (the code-review fix report); they were replaced with relative paths before this record was written, and the threat is closed.

---

## Accepted Risks Log

| Risk ID | Threat Ref | Rationale | Accepted By | Date |
|---------|------------|-----------|-------------|------|
| AR-15-01 | T-15-20 | 64 KiB per-instance decode index is small beside the 26 MiB scene instance (recorded in the row-table plan and its summary) | plan decision | 2026-12-01 |

*Accepted risks do not resurface in future audit runs.*

---

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-12-01 | 27 | 27 | 0 | gsd-security-auditor (ASVS 1) |

---

## Sign-Off

- [x] All threats have a disposition (mitigate / accept / transfer)
- [x] Accepted risks documented in Accepted Risks Log
- [x] `threats_open: 0` confirmed
- [x] `status: verified` set in frontmatter

**Approval:** verified 2026-12-01
