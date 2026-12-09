---
phase: "09"
slug: compiled-c-feasibility-tracer
status: verified
threats_open: 0
asvs_level: 1
created: "2026-11-10"
---

# Phase 9 — Security

This audit checks the plan-authored register at ASVS level 1. All mitigations
are present with current tests and independent source review; no accepted risk
or bypass is used. The installed workflow's L1 zero-open-threat short circuit
applies, so a second broad security scan is unnecessary.

## Trust boundaries

Official archive metadata/bytes enter a bounded owned workspace; source builds
create host tools; strict admitted original guest bytes enter the public Core;
independent installed children produce bounded semantic evidence. Local evidence
identifies builds; it is not authentication against a malicious workspace owner
or a process sandbox.

## Threat register

| Threat | Category / component | Severity | Disposition | Mitigation and observed evidence | Status |
|---|---|---|---|---|---|
| T-09-01 | Tampering / toolchain sources | high | mitigate | Official pinned HTTPS checksums before extraction, retained source/configuration/extraction records, current installed-tool/product attestation and pre/post guest-tool hashes. Substitution/path/tree refusal controls; clean independent review. | closed |
| T-09-02 | Denial of service / build children | high | mitigate | Persisted original two-job/12-GiB/5,400-second caps and terminal attempts; deadline-renewal and actual timeout/descendant heartbeat controls. No source-build retry after completion or new window. | closed |
| T-09-03 | Elevation / workspace paths | high | mitigate | Owned ignored contained root, bounded safe archive member/type/path/size checks, internal-link containment and ephemeral-file tolerance. Traversal/external-link/expansion controls pass. | closed |
| T-09-04 | Tampering / guest and Core evidence | high | mitigate | Reviewed original source/image, strict bounds/digests/rights, exact installed Core identities and full-frame literal neutral/A expectations through guest Maple. | closed |
| T-09-05 | Tampering / metadata admission | high | mitigate | Byte caps before parsing, non-regular refusal, duplicate/unknown/type/range/source/tool/rights/runtime inventory controls and pinned flat image. No general ELF parser. | closed |
| T-09-06 | Repudiation / incomplete evidence | high | mitigate | Fresh mandatory inventory/JUnit and exact per-config Core/guest evidence; old output removed before tests, all 12 observations required, source/artifact drift rejected afterward. | closed |
| T-09-07 | Denial of service / consumers | high | mitigate | Streaming output cap, timeouts and owned process-group kill/reap; actual noisy child, timeout/missing-output/startup-failure controls. Marked same-config workspace cleanup. | closed |
| T-09-08 | Spoofing / package selection | high | mitigate | Installed/relocated consumer uses only public SDK, hidden original prefix, exact configure identity and successfully linked foreign archive runtime refusal. | closed |
| T-09-SC | Tampering / package installation | high | mitigate | No npm/pip/cargo or system package install. GNU tools build only from admitted source under the owned ignored root with read-only existing prerequisites; no target runtime linked or redistributed. | closed |

## Accepted risks

None. License/publication, protected content, paid/physical/hosted tests and sibling
changes retain their existing boundaries; they were not accepted or exercised.
Unavailable RSS, physical pixels, audibility and hardware timing are explicit
qualification limits, not security exceptions.

## Audit evidence

Both final canonical profiles execute all 18 required suites. Independent
`09-REVIEW.md` closes its provenance blocker and output/lifecycle warnings;
`09-VERIFICATION.md` independently confirms all four phase criteria. The original
bootstrap predates binary hashes: current attestation verifies retained successful
source/build products and does not invent retrospective executable identity.

- [x] Every planned threat has a mitigation and current source/test evidence.
- [x] No accepted-risk override or suppressed open threat.
- [x] `threats_open: 0`; `status: verified`.

## Security Audit 2026-11-11

| Metric | Count |
|---|---|
| Threats found | 9 |
| Closed | 9 |
| Open | 0 |
