---
phase: "28"
slug: "visible-result-native-scene-host-and-pvr-test-card"
status: verified
threats_open: 0
asvs_level: 1
created: "2026-12-10"
---

# Phase 28 — Security

> Per-phase security contract: threat register, accepted risks, and audit trail.

---

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Native journey -> qualification record | The driver writes `scene-qualification.json`; a malformed or stale record must not become a passed claim. | Pass/fail evidence and hashes |
| Own-window capture -> pixel claim | Screen capture is optional and may be unavailable; an unavailable or foreign capture must never be a pass. | Screenshot pixels (not committed) |
| Owner observation -> evidence | The owner's report is a dated observation; it must not be merged into the automated qualification. | Human observation text |
| Frozen spec -> oracle | The spec is the oracle's only input; a malformed or oversized spec must be refused before output. | Pattern JSON |
| Oracle -> expected frame | The oracle must not read the guest, its binary or the manifest, or the comparison becomes self-consistency. | 153,600-byte frame |
| Guest source -> encoder | The source is authored text; the encoder must bound it, accept only the reviewed case set and exact word grammar. | C word listing |
| Manifest -> provenance suite | The manifest is untrusted data; it must be strict-parsed, fully validated and pinned before its identity is trusted. | Manifest JSON |
| Git history -> freeze order | The spec's adding commit must precede the guest source's adding commit; a missing `.git` must be visible, not silently accepted. | Commit ancestry |
| Oracle file -> C harness | The oracle is untrusted input; the harness must bound it and require exactly 153,600 bytes before comparing. | Frame bytes |
| Guest mutant -> named reason | Each negative control must fail for its own distinct reason; a shared or wrong reason would hide the defect. | Control output lines |
| Inventory arrays -> tier contract | The policy arrays, the hard-coded qualification sets and the CTest registration must agree. | Suite inventory |
| Control ledger -> ledger pin | The ledger is the control inventory; its raw bytes and entry count must match the last pin. | Ledger bytes |
| Guest binary -> host load | The host accepts one exact byte count and SHA-256; a substituted or truncated image must be refused. | 284-byte guest image |
| Native report -> driver | The selftest's JSON is untrusted; the driver must bound it, reject unknown/missing keys and treat `unavailable` as a non-pass. | JSON report |
| Host source edit -> native record | The shared source edit changes host-source hashes; the old record must not be presented as current. | Source manifest digests |
| Own-window capture -> information disclosure | Capture is optional, own-window only, never requested, and `unavailable` with a reason. | Screenshot pixels (not committed) |

---

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|
| T-28-01 | Repudiation | `28-OWNER-OBSERVATION.md` and the VIS-01 record | high | mitigate | The verify re-reads the newest `scene-qualification.json` and calls `validate_scene_qualification`; the owner entry is a separate dated status, never a suite result. | closed |
| T-28-02 | Information Disclosure | Own-window capture | medium | mitigate | The driver preflights Screen Recording, never requests it, captures only the owned window by PID/window identity, and records `unavailable` with an admitted reason. | closed |
| T-28-03 | Tampering | `tools/test_card_oracle.py` expected-frame independence | high | mitigate | The oracle opens only the spec and output; the provenance suite scans its source for guest/manifest/binary references and 64-hex digests, and the spec's adding commit must precede the guest's (fail-closed when git history is unavailable). | closed |
| T-28-04 | Denial of Service | Malformed/oversized pattern spec | medium | mitigate | A 1 MiB bounded read, strict duplicate-key and non-finite refusal, exact schema/shape validation and no output write until validation succeeds. | closed |
| T-28-05 | Tampering | Guest source, encoder and manifest identity | high | mitigate | The encoder accepts only the reviewed case set and exact `UINT16_C` grammar; the provenance suite pins the reviewed manifest digest and recomputes every source/encoder/case/spec/oracle digest. | closed |
| T-28-06 | Denial of Service | Unbounded guest source or manifest | medium | mitigate | The encoder's 1 MiB source bound and 32,768-word bound; the suite's bounded read, duplicate-key and non-finite refusal; no output on refusal. | closed |
| T-28-07 | Repudiation | Named negative controls and the full-frame proof | high | mitigate | The harness checks descriptor/stride/offset/source_revision/bytes/retired in order; the contract suite asserts each exact reason, requires `fill-truncated` for truncation and `pixel-mismatch` for a wrong pixel, and compares the raw dump to the oracle. | closed |
| T-28-08 | Tampering | Inventory and control-ledger drift | high | mitigate | The policy arrays, hard-coded sets, CTest registration, docs sentence and `tier_contract` line move in one commit; `validate_ledger_pin` re-hashes the raw ledger and checks its entry count; the portable tier executes exactly 58 suites. | closed |
| T-28-09 | Repudiation | Host-source hash change and the committed native record | high | mitigate | Pre-edit and post-edit host-source manifest digests are recorded; the stale-native paragraph names the test-card change and FINAL REF; the old record is not presented as current. | closed |
| T-28-10 | Information Disclosure | Own-window capture in the testcard selftest | medium | mitigate | Preflight Screen Recording without requesting it; record `unavailable` with an admitted reason; the driver validates the reason and never treats capture as a pass. | closed |
| T-28-11 | Tampering | Guest identity substitution in the host load | high | mitigate | The CMake trio validates the exact even byte count and SHA-256; the post-build script re-hashes the source and bundled `guest.bin`; `db_load_guest` rejects a wrong length/extra byte/digest; the driver verifies the bundled guest before and after the run. | closed |
| T-28-SC | Tampering | npm/pip/cargo installs | low | accept | No package is installed in this phase; the existing C17/CMake/Python-stdlib and AppKit/CoreGraphics/AudioToolbox stack is used. | closed (accepted) |

*Status: open · closed · open — below high threshold (non-blocking)*
*Severity: critical > high > medium > low — only open threats at or above workflow.security_block_on count toward threats_open*
*Disposition: mitigate (implementation required) · accept (documented risk) · transfer (third-party)*

---

## Accepted Risks Log

| Risk ID | Threat Ref | Rationale | Accepted By | Date |
|---------|------------|-----------|-------------|------|
| AR-28-01 | T-28-SC | No package is installed in this phase; the package-legitimacy gate adds no install checkpoint. | project owner (standing posture) | 2026-12-10 |

*Accepted risks do not resurface in future audit runs.*

---

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-12-10 | 12 | 12 | 0 | gsd-autonomous (ASVS L1, register authored at plan time) |

---

## Sign-Off

- [x] All threats have a disposition (mitigate / accept / transfer)
- [x] Accepted risks documented in Accepted Risks Log
- [x] `threats_open: 0` confirmed
- [x] `status: verified` set in frontmatter

**Approval:** verified 2026-12-10
