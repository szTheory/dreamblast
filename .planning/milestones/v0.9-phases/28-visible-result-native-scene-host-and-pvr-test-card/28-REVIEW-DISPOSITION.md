---
phase: 28
review: 28-REVIEW.md
titles: json
findings:
  - id: CR-01
    severity: critical
    disposition: fixed
    title: "Native reset/replay evidence cannot detect a failed reset"
  - id: CR-02
    severity: critical
    disposition: fixed
    title: "Native positive can pass without the full-frame oracle comparison, then claims it did"
  - id: WR-01
    severity: warning
    disposition: fixed
    title: "verify-positive reports controls it never ran"
  - id: WR-02
    severity: warning
    disposition: fixed
    title: "Native missing-output control is self-declared"
  - id: WR-03
    severity: warning
    disposition: fixed
    title: "Portable tier silently loses the freeze-order control without git"
  - id: WR-04
    severity: warning
    disposition: fixed
    title: "Testcard bundle resource name is not pinned to guest.bin"
  - id: WR-05
    severity: warning
    disposition: fixed
    title: "Mandatory scene-host target configured with the testcard guest"
  - id: WR-06
    severity: warning
    disposition: fixed
    title: "Video-only testcard lane fails if the Audio Queue cannot be created"
  - id: WR-07
    severity: warning
    disposition: fixed
    title: "docs/verification.md has no test-card evidence section"
  - id: WR-08
    severity: warning
    disposition: fixed
    title: "Stale portable inventory count (56 instead of 58)"
  - id: WR-09
    severity: warning
    disposition: fixed
    title: "Driver main prints only JSON, no PASS line"
  - id: WR-10
    severity: warning
    disposition: fixed
    title: "HOST_INPUTS omits executed helper modules"
  - id: WR-11
    severity: warning
    disposition: fixed
    title: "workspace()/mkdir run outside the guarded region"
  - id: WR-12
    severity: warning
    disposition: fixed
    title: "_admit does not verify spec/encoder/oracle digests against the manifest"
  - id: WR-13
    severity: warning
    disposition: fixed
    title: "Unreachable SIZE_MAX bound in guest_to_bytes"
  - id: WR-14
    severity: warning
    disposition: fixed
    title: "Malformed admission manifest raises an uncaught IndexError/AttributeError"
  - id: WR-15
    severity: warning
    disposition: fixed
    title: "The report write in finally escapes as a traceback when the run directory is unavailable"
  - id: IN-01
    severity: info
    disposition: deferred
    title: "Contract suite checks the guest size but not its digest"
  - id: IN-02
    severity: info
    disposition: deferred
    title: "C harness does not verify a supplied --fixture against the admitted image"
  - id: IN-03
    severity: info
    disposition: deferred
    title: "Provenance probe check ignores probe coordinates"
  - id: IN-04
    severity: info
    disposition: deferred
    title: "Scene-qualification inventory guard does not assert the new CTest registrations"
  - id: IN-05
    severity: info
    disposition: deferred
    title: "_manifest_digest duplicates check_host.manifest_digest"
  - id: IN-06
    severity: info
    disposition: deferred
    title: "Non-macOS returns failed (1) rather than unavailable (77)"
  - id: IN-07
    severity: info
    disposition: deferred
    title: "Output-bound inconsistency in the driver report"
  - id: IN-09
    severity: info
    disposition: deferred
    title: "Manifest profile/register values are not cross-checked against the header/Core"
  - id: IN-10
    severity: info
    disposition: deferred
    title: "Unused os import in the native driver"
  - id: IN-11
    severity: info
    disposition: deferred
    title: "Contract PASS line says eight named negative controls while nine run"
  - id: IN-12
    severity: info
    disposition: deferred
    title: "Missing-output control's observable is also satisfied by an early update failure"
open: 0
total: 28
recorded: 2026-12-10T20:05:00.000Z
---

# Phase 28: Code Review Disposition

| Finding | Severity | Disposition | Source |
|---------|----------|-------------|--------|
| CR-01 | critical | fixed | 28-REVIEW-FIX.md iteration 1 (commit 4974b7f) |
| CR-02 | critical | fixed | 28-REVIEW-FIX.md iteration 1 (commit 74364bd) |
| WR-01 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit 7dc42c9) |
| WR-02 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit f4a2347) |
| WR-03 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit 9229395) |
| WR-04 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit a578943) |
| WR-05 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit 3e86b7f) |
| WR-06 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit 020a0e2) |
| WR-07 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit 62e1d73) |
| WR-08 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit 5856513) |
| WR-09 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit 5623835) |
| WR-10 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit 91e97b5) |
| WR-11 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit d2d9fa0) |
| WR-12 | warning | fixed | 28-REVIEW-FIX.md iteration 1 (commit d2c741d) |
| WR-13 | warning | fixed | 28-REVIEW-FIX.md iteration 2 (commit 62bda0f) |
| WR-14 | warning | fixed | 28-REVIEW-FIX.md iteration 2 (commit 90873fb) |
| WR-15 | warning | fixed | 28-REVIEW-FIX.md iteration 3 (commit ff46f75) |
| IN-01 | info | deferred | out of fix scope (Info); Phase 29 debt triage |
| IN-02 | info | deferred | out of fix scope (Info); Phase 29 debt triage |
| IN-03 | info | deferred | out of fix scope (Info); Phase 29 debt triage |
| IN-04 | info | deferred | out of fix scope (Info); Phase 29 debt triage |
| IN-05 | info | deferred | out of fix scope (Info); Phase 29 debt triage |
| IN-06 | info | deferred | out of fix scope (Info); Phase 29 debt triage |
| IN-07 | info | deferred | out of fix scope (Info); Phase 29 debt triage |
| IN-09 | info | deferred | out of fix scope (Info); Phase 29 debt triage |
| IN-10 | info | deferred | out of fix scope (Info); Phase 29 debt triage |
| IN-11 | info | deferred | out of fix scope (Info); Phase 29 debt triage |
| IN-12 | info | deferred | out of fix scope (Info); Phase 29 debt triage |

Dispositions: `open` (recorded, not yet triaged), `fixed`, `skipped`, `deferred`.
All 15 critical/warning findings are fixed; the 11 Info findings are deferred to Phase 29's carried-debt triage.
