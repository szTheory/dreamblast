---
phase: "17"
slug: "integer-breadth"
status: verified
threats_open: 0
asvs_level: 1
created: "2026-12-04"
---

# Phase 17 — Security

> Per-phase security contract: threat register, accepted risks, and audit trail.

---

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Pinned vector corpus | Third-party instruction vectors fetched by hash from a pinned commit into an ignored build directory | Untrusted JSON records, manifest, digests |
| Judge harness | C judge reads bounded vector records and compares ordered bus accesses | Register and memory state, access lists |
| Decoder profiles | Program-profile rows must not leak into scene or diagnostic profiles | Instruction words |
| Evidence ledger | Result ledger, control ledger pin and generated breadth evidence | Counts, names, digests |

---

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|
| T-17-01 | Tampering | Vector manifest and files | high | mitigate | Strict capped JSON, pinned repository, commit, sizes and digests, no-follow hashing (`tools/vectors.py`); negatives in `tests/test_vectors.py` | closed |
| T-17-02 | Tampering | Judge record bounds and ordered operations | high | mitigate | Bounded record reads, access caps, ordered fetch and access comparison with reject controls (`tests/vector_judge.c`) | closed |
| T-17-03 | Repudiation | Frozen breadth inventory | medium | mitigate | Inventory validation and identity with missing, extra, overlap and identity negatives | closed |
| T-17-04, 07, 10, 13, 16, 19, 22, 25, 28 | Elevation of privilege | B1 to B9 program-profile masks | high | mitigate | Profile-bit row selection, 65,536-word decode-set walk against an independent allowlist, older-profile refusal controls that leave the machine unchanged | closed |
| T-17-05, 20, 23, 26, 29 | Tampering | B1, B6, B7, B8, B9 memory access | high | mitigate | All accesses through checked helpers that fault without mutation; PREF refuses the store-queue window; fault, ordering and boundary controls | closed |
| T-17-06, 09, 12, 15, 18, 21, 24, 27, 30 | Repudiation | Per-family ledger binding | medium | mitigate | Result ledger binding, count-drift checks and prepared-table negatives | closed |
| T-17-08, 11, 14, 17 | Tampering | B2 to B5 judge | high | mitigate | Register and unmodelled-state comparison, typed failure reasons, per-family census validation | closed |
| T-17-31 | Repudiation | Breadth evidence report | medium | mitigate | Rendered evidence bound to counts and routes; drift, duplicate and unresolved candidates rejected | closed |
| T-17-32 | Tampering | Required controls ledger | medium | mitigate | Ledger byte digest and entry count checked against the last pin (`tools/verification.py`) | closed |
| T-17-SC | Tampering | Dependency supply chain (all 11 plans) | high | mitigate | Python standard library only, no fetch in CMake, no dependency manifest, corpus stored outside the repo | closed |

*Status: open · closed · open — below block_on threshold (non-blocking)*

---

## Accepted Risks Log

No accepted risks.

---

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-12-04 | 34 | 34 | 0 | gsd-security-auditor (retroactive, at milestone audit) |

---

## Notes

- The TAS.B tests cover an unreadable byte but have no separate store-fault case after a successful read. The store helper returns without mutation and T is committed last, so the mitigation is present. Recorded as a possible extra control.

---

## Sign-Off

- [x] All threats have a disposition (mitigate / accept / transfer)
- [x] Accepted risks documented in Accepted Risks Log
- [x] `threats_open: 0` confirmed
- [x] `status: verified` set in frontmatter

**Approval:** verified 2026-12-04
