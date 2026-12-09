---
phase: "18"
slug: "real-c-debt-and-closeout"
status: verified
threats_open: 0
asvs_level: 1
created: "2026-12-04"
---

# Phase 18 — Security

> Per-phase security contract: threat register, accepted risks, and audit trail.

---

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Container route | Frozen source enters the Ubuntu image as a Git bundle on stdin; no network, no host mounts, non-root user | Source, check and JUnit reports |
| GCC archive and directives | Retained locked archive and its test directives feed the compiler and guest | Untrusted source text, compile flags, guest images |
| Benchmark records | Paired throughput samples feed a validated public record | Build identity, compile options, timings |
| Native app launch | Direct launch of the bundled paced self-test executable in the background | Process attribution, native report, no OS input |
| Public evidence | Committed text and evidence copies | Digests, counts; no private paths or protected content |

---

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|
| T-18-01 | Tampering | Linux image and source identity (18-01) | medium | mitigate | Pinned base digest, image ID checks, ref check inside the container (`tools/linux_portable.py`) | closed |
| T-18-02 | Information disclosure | Container workspace and credentials (18-01) | high | mitigate | `--network none`, non-root, cap drop, no mounts, bundle on stdin; test asserts no mounts | closed |
| T-18-03 | Denial of service | Docker and check execution (18-01) | medium | mitigate | Bounded process runner with timeouts, size caps and named unavailable reasons | closed |
| T-18-04 | Tampering | GCC archive traversal (18-02) | high | mitigate | Locked archive size and SHA-512, no symlinks, closed member rules, private extraction root (`tools/gcc_torture.py`) | closed |
| T-18-05 | Denial of service | Compiler and guest execution (18-02) | medium | mitigate | Timeouts, output, size and budget bounds on every child process | closed |
| T-18-06 | Tampering | Guest exit and runner protocol (18-02) | medium | mitigate | Strict protocol decode and classifier with stub controls | closed |
| T-18-07 | Elevation of privilege | GCC directive flags (18-03) | high | mitigate | In-house directive parser, closed option sets, no shell evaluation, argv-list execution | closed |
| T-18-08 | Tampering | Corpus drift and false-positive stubs (18-03) | medium | mitigate | Pinned per-case source hashes and outcomes; `check-record` re-run passes 1692/1692 | closed |
| T-18-09 | Information disclosure | Retained GCC content (18-03) | medium | mitigate | Manifest holds hashes and outcomes only; build trees ignored; no tracked compiler content | closed |
| T-18-10 | Tampering | Benchmark substitution (18-04) | medium | mitigate | Record validation of identities, options, binary and source hashes (`tools/throughput.py`) | closed |
| T-18-11 | Information disclosure | Benchmark metadata (18-04) | medium | mitigate | Path normalization and absolute-path refusal; no private paths in public files | closed |
| T-18-12 | Information disclosure | Public wording (18-05) | medium | mitigate | Public-text scan (145 files, 3 refusal controls) passes | closed |
| T-18-13 | Repudiation | Qualification scope drift (18-05) | medium | mitigate | Docs match manifest counts and the suite inventory; unqualified lanes stay listed | closed |
| T-18-14 | Tampering | Stale or conflated evidence (18-06) | high | mitigate | All records bound to the frozen commit; the two post-freeze file changes are the recorded ledger pin | closed |
| T-18-15 | Repudiation | Skipped or misreported lane (18-06) | medium | mitigate | Actual counts, timings and digests retained; failed attempts kept separately | closed |
| T-18-16 | Tampering | Stale native observation (18-07) | high | mitigate | Native records bound to the current check and archive; read-only qualifier passes; `SHA256SUMS` verifies | closed |
| T-18-17 | Information disclosure | Desktop focus and process escape (18-07) | medium | mitigate | Direct background launch, no stdin, own session and process group, bounded output, no foreground fallback | closed |
| T-18-18 | Repudiation | Closeout gaps counted as approved (18-07) | medium | mitigate | LaunchServices delivery, own-window and other lanes stay listed as unqualified | closed |
| T-18-SC | Tampering | Dependency supply chain (18-01 to 18-07) | low | accept | No package-manager installs; image uses distribution packages only | closed |

*Status: open · closed · open — below block_on threshold (non-blocking)*

---

## Accepted Risks Log

| Risk ID | Threat Ref | Rationale | Accepted By | Date |
|---------|------------|-----------|-------------|------|
| AR-18-01 | T-18-SC (all seven plans) | The phase adds no npm, pip or Cargo dependencies; it uses already approved system packages and retained tools | Plan threat models | 2026-12-04 |

---

## Non-blocking observations

- `tools/linux_portable.py` `_prepare_image` cleanup referred to an undefined `buildx_config` (review CR-01); fixed after the review and requalified.
- `docs/verification.md` still describes the earlier 34 passed, 2 failed Linux run as awaiting a fresh run; the frozen-ref run later passed 36 of 36. Reconcile at milestone audit.
- `18-HEADLESS-EVIDENCE.md` prints the Linux source-bundle SHA-256 with one extra hex character.

---

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-12-04 | 25 | 25 | 0 | gsd-security-auditor |

---

## Sign-Off

- [x] All threats have a disposition (mitigate / accept / transfer)
- [x] Accepted risks documented in Accepted Risks Log
- [x] `threats_open: 0` confirmed
- [x] `status: verified` set in frontmatter

**Approval:** verified 2026-12-04
