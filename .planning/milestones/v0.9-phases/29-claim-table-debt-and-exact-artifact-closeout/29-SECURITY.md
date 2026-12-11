---
phase: "29"
slug: "claim-table-debt-and-exact-artifact-closeout"
status: verified
threats_open: 0
asvs_level: 1
created: "2026-12-10"
---

# Phase 29 — Security

> Per-phase security contract: threat register, accepted risks, and audit trail.

---

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Claim table -> public reader | The table is public text; an overclaim must not be presented as proved. | Markdown claims and test names |
| Canonical inventory -> claim | Counts, tier partition, CTest registrations and the ledger pin must agree. | Inventory JSON and ledger bytes |
| Ledger edit -> enforced pin | A re-pin must match the raw bytes and entry count. | Control ledger |
| STATE archive -> current state | The short page must keep the current state and the debt rows must survive. | Planning text |
| FINAL REF -> qualification | The identity pair and freeze diffs must hold before and after every run. | Commit SHAs and hashes |
| Qualification evidence -> closure | Retained reports must re-hash to the recorded values. | check.json, JUnit, native and Linux records |
| Closure verdict -> tag | The tag is created only on a QUALIFIED verdict and points at FINAL REF. | Git tag |
| Container/native subprocess -> record | Subprocess results are untrusted; the envelope and executable digest are validated. | JSON reports |

---

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|
| T-29-01 | Information disclosure | `docs/verification.md` claim table | high | mitigate | Every row carries a "Does not prove" cell naming the six non-claims; every proving test is asserted against the canonical portable inventory. | closed |
| T-29-02 | Tampering | Canonical inventory pins | high | mitigate | Counts, tier partition, CTest registrations and the last `LEDGER_PINS` element are re-derived from the live files in one verify. | closed |
| T-29-03 | Repudiation | Public text audit | medium | mitigate | The public group runs on the current files; the audit records the reviewed lines and corrects any positive claim before FINAL REF. | closed |
| T-29-04 | Tampering | Control-ledger re-pin | high | mitigate | The verify re-hashes the edited ledger, asserts the last `LEDGER_PINS` element and runs the evidence-contract ledger group. | closed |
| T-29-05 | Tampering | Six Info fixes | medium | mitigate | Each fix is scoped to its named defect and covered by a focused suite or a non-printed negative assertion; no guest, harness or Core file changes. | closed |
| T-29-06 | Repudiation | STATE archive | medium | mitigate | The archive and the short page are written together; the verify asserts the moved sections and the debt-row survival. | closed |
| T-29-07 | Tampering | FINAL REF identity | high | mitigate | FINAL REF is set on a clean product tree; the product-only identity pair and the two freeze diffs are checked before and after every run. | closed |
| T-29-08 | Tampering | Qualification evidence | high | mitigate | The verify re-reads every retained check.json, JUnit, native report and Linux record and re-hashes each against the record. | closed |
| T-29-09 | Repudiation | Closure verdict and local tag | high | mitigate | The verdict is derived from the recorded runs; the tag is created only on a QUALIFIED verdict and asserted annotated and pointing at FINAL REF, with nothing pushed. | closed |
| T-29-10 | Spoofing | Linux container and native subprocess results | high | mitigate | `check-record` validates the container envelope; the native driver validates the bounded JSON report and the launched executable digest; capture unavailable is a non-pass. | closed |
| T-29-11 | Denial of service | Long sanitizer and native runs | low | mitigate | Runs are serial, background-only and bounded by the check stage bound, the container outer bound and the native driver timeout; no focus is taken. | closed |
| T-29-SC | Tampering | npm/pip/cargo installs | low | accept | No package is installed in this phase; the existing C17/CMake/Python-stdlib stack is used. | closed (accepted) |

*Status: open · closed · open — below high threshold (non-blocking)*
*Severity: critical > high > medium > low — only open threats at or above workflow.security_block_on count toward threats_open*

---

## Accepted Risks Log

| Risk ID | Threat Ref | Rationale | Accepted By | Date |
|---------|------------|-----------|-------------|------|
| AR-29-01 | T-29-SC | No package is installed in this phase; the package-legitimacy gate adds no install checkpoint. | project owner (standing posture) | 2026-12-10 |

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
