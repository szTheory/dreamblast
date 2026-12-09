---
phase: "13"
slug: tmu0-timer-interrupt
status: verified
threats_open: 0
asvs_level: 1
created: "2026-11-23"
---

# Phase 13 — Security

> Per-phase security contract. Audited at ASVS level 1, block_on high, by checking every declared mitigation at file and line against the Phase 13 branch, with the mutation lane, the sanitizer builds of the two timer C suites and the recorded red run re-executed.

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Guest code to Core | Untrusted guest stores program TMU0/IPRA and drive interrupt entry | Register values, widths, addresses |
| Host observer to Core | `db_read_memory` must never reach the guest-only P4 system kind | Host read requests |
| Test lane to local toolchain | The mutation lane compiles scratch copies of the Core | Source text, compiler children |
| Fixtures to Core | Literals, provenance and baseline JSON are trusted evidence | Digests, expected values |

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|
| T-13-01 | Tampering | db_read_memory, P4 system kind | high | mitigate | `allow_system=0` plus the explicit system-kind refusal; 48-case observer probe with canary; lane asserts the refusal appears exactly once | closed |
| T-13-02 | Tampering | timer arithmetic (TCOR, retired near UINT64_MAX) | medium | mitigate | uint64 span arithmetic, saturating disarm, bounded budget; probe saturation group; ASan/UBSan runs | closed |
| T-13-03 | Tampering | guest register values and widths | medium | mitigate | Mask to access width, validate TSTR/TCR before mutation, commit pre-decrement only after a successful write; whole-struct atomic probe | closed |
| T-13-04 | Denial of service | interrupt re-entry loop | low | accept | Entry sets BL and acceptance needs BL clear, so every entry is followed by a retired instruction or a fetch fault; the loop stays bounded by the budget | closed (accepted) |
| T-13-05 | Repudiation | literals and red run | medium | mitigate | Literals commit is a strict ancestor of the first timer Core commit; red run reproduced byte for byte; recorded Core digest is provenance only | closed |
| T-13-06 | Information disclosure | literals file, suite, consumer | low | mitigate | Manual cited by document, revision, section and page; identifier gate finds no private or planning references | closed |
| T-13-07 | Elevation of privilege | P4 resolver | high | mitigate | Exact address, width and length, scene profile only; neighbour table must equal the pre-timer baseline | closed |
| T-13-08 | Tampering | refusal and state atomicity | medium | mitigate | Validate before mutate; refusals compared twice by whole-struct probe; lane mutants killed in their named groups | closed |
| T-13-09 | Tampering | mutation lane children | medium | mitigate | Temporary directory, list arguments, per-child timeouts, 1 MiB output bound, process-group kill, bounded reads, no network | closed |
| T-13-10 | Tampering | timer.json and literals | medium | mitigate | Strict JSON, reviewed pin, 13 counted controls | closed |
| T-13-11 | Repudiation | lane and cross-assembly evidence | medium | mitigate | Missing tool fails; survivors fail; counts pinned; JUnit validation rejects skipped or empty evidence | closed |
| T-13-12 | Information disclosure | docs section and public artifacts | low | mitigate | Identifier gate clean over all Phase 13 public files | closed |
| T-13-SC | Tampering | package installs | high | mitigate | No manifest, lockfile or fetch added; standard-library imports only | closed |

## Accepted Risks Log

| Risk ID | Threat Ref | Rationale | Accepted By | Date |
|---------|------------|-----------|-------------|------|
| AR-13-01 | T-13-04 | Interrupt re-entry cannot loop without retiring an instruction because entry sets BL and acceptance requires BL clear; the run is bounded by the budget. Verified in code by the auditor. | Plan threat model, applied under the project's standing autonomy policy | 2026-11-23 |

## Advisories (non-blocking, not counted in threats_open)

- The explicit observer refusal is redundant with `allow_system=0` and guarded only by the lane's exact-once text assertion; if the lane is skipped the guard is gone.
- The post-review literal for the freeze instant was added after the Core existed; it is labelled a declared model choice, and the ordering guarantee covers the original 75 literals.
- `docs/verification.md` still carries an older private planning path and an older criterion identifier in Phase 12 text (outside this phase); a documentation cleanup is queued for Phase 14.

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-11-23 | 13 | 13 | 0 | gsd-security-auditor (orchestrator-written) |

## Sign-Off

- [x] All threats have a disposition (mitigate / accept / transfer)
- [x] Accepted risks documented in Accepted Risks Log
- [x] `threats_open: 0` confirmed
- [x] `status: verified` set in frontmatter

**Approval:** verified 2026-11-23
