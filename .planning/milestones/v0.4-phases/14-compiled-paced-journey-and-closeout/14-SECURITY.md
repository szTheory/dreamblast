---
phase: "14"
slug: compiled-paced-journey-and-closeout
status: verified
threats_open: 0
asvs_level: 1
created: "2026-11-25"
---

# Phase 14 — Security

> Per-phase security contract. Audited at ASVS level 1, block_on high, by checking every declared mitigation at file and line against the Phase 14 branch (diff against the merged Phase 13 baseline). No GUI was launched and no tests were run by the auditor.

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Guest code to Core | The paced guest and its decodes run as untrusted guest instructions | Instruction words, register values |
| Evidence to qualification | Check, native and qualifier records decide what may be called qualified | JSON records, digests, tier labels |
| Local toolchain and children | Guest build, mutation lane and native driver spawn bounded children | Source text, compiler and app processes |
| Native host lane | Background-only app launch; own-window input needs owner authority | App bundles, window state |
| Public documentation | README and verification docs are public and self-contained | Prose, identifiers |

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|
| T-14-01 | Spoofing | tier inventory and evidence | high | mitigate | Tier inventory must equal the selected tier; portable, empty or skipped runs are refused by every downstream reader | closed |
| T-14-02 | Tampering | DREAMBLAST_TIER cache | medium | mitigate | Tier forced on every configure, conflicts and stale cache refused | closed |
| T-14-03 | Repudiation | schema-2 policy | medium | mitigate | Partition validated; pin sets updated in the same commit | closed |
| T-14-04 | Elevation of privilege | hosted workflow | low | mitigate | Only the check line changed; read-only permissions unchanged | closed |
| T-14-05 | Tampering | paced guest admission | high | mitigate | Exact digests, empty undefined symbols, reachable-word scan, re-run by every consumer | closed |
| T-14-06 | Elevation of privilege | new Core decodes | high | mitigate | Scene-gated, no failure path after mutation, neighbour and diagnostic refusal tests, gate-removal mutants | closed |
| T-14-07 | Denial of service | paced polling | medium | mitigate | 16,384-instruction window, named timeout exit, child timeouts | closed |
| T-14-08 | Tampering | paced mutation lane | medium | mitigate | List arguments, timeouts, temporary directory, anchors apply exactly once, baseline first | closed |
| T-14-09 | Information disclosure | public artifacts | low | mitigate | Evidence contract scans public files with counted controls | closed |
| T-14-10 | Tampering | native image descriptor | high | mitigate | Descriptor, size and digest checks at build and verify | closed |
| T-14-11 | Elevation of privilege | native own-window path | high | mitigate | Own-window runs only with an explicit authorised flag; background mode never activates or takes focus | closed |
| T-14-12 | Spoofing | paced qualifier | high | mitigate | Stale or mismatched records refused; stale qualification removed on refusal | closed |
| T-14-13 | Denial of service | native driver children | medium | mitigate | Bounded children, 1 MiB output cap, timeouts, process-group kill | closed |
| T-14-14 | Repudiation | paced controls | medium | mitigate | Exact eight-case set re-admitted with unchanged digests | closed |
| T-14-15 | Repudiation | control ledger | high | mitigate | Output cap raised and validated; truncation refused; each ledger line matched exactly once | closed |
| T-14-16 | Tampering | ledger file | medium | mitigate | Exact keys, duplicate refusal, tier and suite validation | closed |
| T-14-17 | Information disclosure | docs scrub | medium | mitigate | Public-file scan with three counted controls | closed |
| T-14-18 | Spoofing | closeout claims | high | mitigate | Source frozen; only passed claims recorded; own-window and old lanes not claimed | closed |
| T-14-19 | Elevation of privilege | foreground authority | medium | mitigate | Owner answered background-only; no CTest suite reaches the own-window path | closed |
| T-14-SC | Tampering | package installs | high | mitigate | No manifests, lockfiles or installs added | closed |

## Accepted Risks Log

No accepted risks.

## Advisories (non-blocking, not counted in threats_open)

- Native run directories are only partly bounded: pruning runs after a passed or unavailable verify, so repeated failed runs or `build` calls can accumulate under the ignored native runs directory until the next success. Follow-up: prune on every exit path or cap retained failed runs.
- `validate_tier_evidence` lists only the two older guest-evidence keys; the paced block is enforced by the check driver and the paced qualifier instead. Defence-in-depth follow-up.
- `qualify_paced` can leave an older qualification record when argument parsing rejects an out-of-range timeout before the stale-record cleanup.
- Native children inherit standard input from the parent (bounded output and time); this predates the phase.

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-11-25 | 20 | 20 | 0 | gsd-security-auditor (orchestrator-written) |

## Sign-Off

- [x] All threats have a disposition (mitigate / accept / transfer)
- [x] Accepted risks documented in Accepted Risks Log
- [x] `threats_open: 0` confirmed
- [x] `status: verified` set in frontmatter

**Approval:** verified 2026-11-25
