---
phase: "27"
slug: "breadth-debt-and-exact-artifact-closeout"
status: verified
# threats_open = count of OPEN threats at or above workflow.security_block_on severity (the blocking gate)
threats_open: 0
asvs_level: 1
created: "2026-12-10"
---

# Phase 27 — Security

> Per-phase security contract for the v0.8 closeout.

---

## Trust Boundaries

| Boundary | Description | Data Crossing |
|----------|-------------|---------------|
| Live runs -> breadth record | Quoted PASS lines and `check.json` are re-derived before the record is trusted | Test evidence |
| Ledger file -> pin check | The control ledger is re-hashed and its entry count checked | JSON control ledger |
| Linux record -> closure | The Linux result record is validated for ref, image identity, tool identities, hashes and counters | Evidence JSON |
| Product tree -> freeze record | Every tracked `src`/`include`/`loader` file is SHA-256 pinned | Source bytes |
| Records -> public docs | Public prose counts are re-derived and scanned for forbidden vocabulary | Public documentation |

---

## Threat Register

| Threat ID | Category | Component | Severity | Disposition | Mitigation | Status |
|-----------|----------|-----------|----------|-------------|------------|--------|
| T-27-01 | Repudiation | `27-BREADTH.md` breadth claims | medium | mitigate | Every quoted PASS line is re-derived by a live command; `check.json` must show `passed`, `full` and the exact 78-name executed set. | closed |
| T-27-02 | Tampering | Inventory and ledger pin | medium | mitigate | `validate_ledger_pin` re-hashes the ledger (636 entries, `8db5dfb7…c5a3`); registration commits carry all six coordinated files. | closed |
| T-27-03 | Tampering | `27-BUDGET.md` sanitizer and Linux measurements | medium | mitigate | The verify re-reads `check.json`, JUnit suite times and the Linux record; the bound is asserted at 180 and the source default checked. | closed |
| T-27-04 | Spoofing | Linux result record | high | mitigate | `check-record` validates ref, image identity, tool identities, evidence hashes, executed inventory and JUnit counters; an unavailable record must name its reason code. | closed |
| T-27-05 | Denial of service | Long sanitizer and container runs | low | mitigate | Runs are serial, background and bounded by the 180 s stage bound and the container's 1500 s outer bound. | closed |
| T-27-06 | Repudiation | `27-DISPOSITION.md` debt triage | medium | mitigate | The verify asserts every required id is present and every deferred row has a non-empty owner and trigger. | closed |
| T-27-07 | Tampering | Public prose counts | medium | mitigate | The evidence-contract public group re-derives the inventory sentence and scans for forbidden vocabulary; the verify asserts the 56 count directly. | closed |
| T-27-08 | Tampering | Core/loader freeze identity | high | mitigate | The freeze record pins the last product commit and a SHA-256 for every tracked `src`/`include`/`loader` file; the verify re-hashes live files and diffs the freeze commits. | closed |
| T-27-09 | Repudiation | Stale `p25-final` record | medium | mitigate | The record was refreshed to the live total and validated by `test_loader_bound.py --live`, which refuses a stale total. | closed |
| T-27-10 | Tampering | FINAL REF evidence record | high | mitigate | The verify re-reads all check.json copies and the Linux record, asserts tier/configuration/suite sets and the settled bound, re-hashes each retained evidence file, and checks the consumer equality and PAIR lines. | closed |
| T-27-11 | Repudiation | Closure verdict and local tag | high | mitigate | The verdict is derived from the recorded runs; the tag is created only on QUALIFIED and asserted annotated and pointing at FINAL REF, with nothing pushed. | closed |
| T-27-12 | Information disclosure | Public records | low | mitigate | The closure and qualification records stay under `.planning`; public counts were corrected in 27-03 and the public group passed before FINAL REF. | closed |
| T-27-SC | Tampering | npm/pip/cargo installs | low | accept | No package is installed in this phase; the package-legitimacy gate adds no install checkpoint. | closed |

*Status: open · closed*
*Severity: critical > high > medium > low — only open threats at or above workflow.security_block_on count toward threats_open*

---

## Accepted Risks Log

| Risk ID | Threat Ref | Rationale | Accepted By | Date |
|---------|------------|-----------|-------------|------|
| R-27-01 | T-27-SC | No package installation occurs in this phase; the supply-chain surface is unchanged. | project owner (phase plan) | 2026-12-10 |

---

## Security Audit Trail

| Audit Date | Threats Total | Closed | Open | Run By |
|------------|---------------|--------|------|--------|
| 2026-12-10 | 13 | 13 | 0 | orchestrator (L1 verification, asvs_level 1) |

---

## Sign-Off

- [x] All threats have a disposition (mitigate / accept / transfer)
- [x] Accepted risks documented in Accepted Risks Log
- [x] `threats_open: 0` confirmed
- [x] `status: verified` set in frontmatter

**Approval:** verified 2026-12-10
