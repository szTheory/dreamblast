---
phase: 04
status: validated
nyquist_compliant: true
wave_0_complete: true
---
# Phase 4 validation

Canonical command inherited from Phase3: `sh scripts/check.sh`.
Baseline evidence: existing check discovers five required suites, but does not
validate fresh executed JUnit or persist stage timings. Native runner lacks
host-corroboration metadata; host classification and fixed-work measurement are absent.
This is planning evidence, not a claim that Phase4 implementation passed.

Wave0 is embedded in the tracer: write a failing real-runner harness assertion,
register harness_contract, then add strict structured reports and host validation.
Every new behavior gets observable positive and adversarial cases before implementation.
No fixture download, external service, physical hardware or manual gate is needed.

| Task | Requirement | Automated | Fails when | Threat ref |
|---|---|---|---|---|
| Real guest/host tracer | VERIFY-02 | sh scripts/check.sh | Actual case/control absent; wrong expected verdict; missing/malformed/foreign/inconsistent record; unexpected crash substitutes for guest result | T-04-01/02 |
| Canonical/CI expansion | VERIFY-02, CI-01 | sh scripts/check.sh; isolated Debug ASan+UBSan canonical command from plan | Missing/disabled/skipped/error/failed/duplicate/empty/stale evidence; CTest0 without required cases; sanitized installed consumer fails | T-04-03/05 |
| Measurement/closeout expansion | MEASURE-01, FIT-01 | Both canonical profiles; python3 -I tools/measure.py --build-dir build --config Release --output build/measurement.json | Wrong actual work/state/calls, false identity, missing required data, mismatched artifact hash, absent fit comparison or unsupported closeout claim | T-04-04/06 |

Required real-core controls: matching42, wrong expected value, changed guest,
before-store missing output, bounded BRA/NOP no semantic progress, unsupported FPU,
malformed image/refused budget. Required explicit host doubles: timeout, empty
output, malformed/inconsistent JSON, foreign build identity, internal nonzero
failure and missing executable. Each case must record its expected and observed
classification. Doubles prove host handling, not emulation correctness.

Inventory/JUnit samples must execute shared validators with correct enabled and
successful evidence, then missing registration/case, disabled, skipped, failed,
error, empty, duplicate and malformed variants. File-level checks reject stale or
missing JUnit after removal/recreation. A CTest success code cannot override these.
Keep child deadlines below parent suite deadlines; unexpected timeouts fail.

Measurement uses literal BRA -2/NOP bytes and fixed1000000 retired instructions
with one large call versus1000x1000. Both even totals must end at the original PC,
clear pending branch/target, preserve initial GPRs and leave the mailbox zero.
Tests run both real paths, then reject tampered work/state/identity reports.
Peak RSS includes platform/unit/source metadata or an explicit unavailable reason.
Process startup is included in elapsed measurements; per-call normalization and
batch-difference estimates are not pure API latency. Archive/executable digests
bind exact measured bytes separately from declared source/config identity.

## Source coverage audit

| Source | Item | Plan/task | Status |
|---|---|---|---|
| GOAL | Reproduce diagnostic evidence to judge failures and measured limits | 04-01 all | COVERED |
| REQ | VERIFY-02 distinct guest/host failures and controls actually run | tracer + canonical | COVERED |
| REQ | CI-01 canonical check and distinct compiler/sanitizer definition, honest hosted status | canonical | COVERED |
| REQ | FIT-01 early/current contract versus delivered API and truthful adoption limits | closeout | COVERED |
| REQ | MEASURE-01 exact-artifact throughput/check cost and playable promotion evidence | measurement/closeout | COVERED |
| CONTEXT | D-01 real core classes and explicit timeout/protocol doubles | tracer | COVERED |
| CONTEXT | D-02 expected/budget/profile/API/build identity and exit/report consistency | tracer | COVERED |
| CONTEXT | D-03 canonical shell entry, stage durations, fresh no-skip JUnit and negative samples | canonical | COVERED |
| CONTEXT | D-04 local Release/sanitizers, manual explicit-opt-in CI, no dispatch | canonical + final verification | COVERED |
| CONTEXT | D-05 fixed correct work, elapsed/call/memory and exact artifact identity | measurement | COVERED |
| CONTEXT | D-06 bounded current LibFuturo fit and full-goal/playable closeout, owner milestone boundary | closeout | COVERED |
| RESEARCH | Pure shared validators under Python-I; CTest3.26-supported JSON/JUnit | tracer + canonical | COVERED |
| RESEARCH | Actual mailbox/loop/FPU/refusal cases versus explicitly controlled host failures | tracer | COVERED |
| RESEARCH | Fresh inventory/execution matching and rejection of missing/disabled/skipped/failed/empty evidence | canonical | COVERED |
| RESEARCH | Sanitizer compile/link instrumentation propagates to installed consumers | canonical | COVERED |
| RESEARCH | Workflow manual gate/read-only permissions/bounded two-cell matrix | canonical | COVERED |
| RESEARCH | Known loop state invariants, fixed work, process startup limits and RSS availability | measurement | COVERED |
| RESEARCH | Exact identity, package critical-path diagnosis and no speculative cache/dependency | canonical + measurement | COVERED |
| RESEARCH | Unchanged local contract hashes/gaps, no adoption or console/hardware/hosted claims | closeout | COVERED |

No unplanned in-scope source items. Stable ABI, hardware/cycle qualification,
console/playable support, publication and later milestone execution are excluded
by the selected milestone and remain explicit closeout limits.
Execution must replace draft status with actual fresh evidence after review.

## Plan-check refinement

Independent checker found no blocker; output bound/test needed specificity.
Task1 now caps combined stdout/stderr at65536bytes, terminates/reaps owned process
group on overflow, and requires a65537+byte controlled-child negative.


## Executed reconciliation

All three tasks are green in both final local Release and isolated Debug Clang
ASan+UBSan canonical checks. Seven required enabled suites produced fresh executed
JUnit with no skips, failures or errors. Real-core outcomes and bounded doubles
exercise the distinct failure classes; synthetic evidence controls reject false
greens. The measurement tracer first failed on an actual zero-work stub, then both
batch shapes passed exact final state/work/call checks after bounded execution.
Wrong state/count/identity/schema and absent duration/memory records reject.
Final fixed-work samples are in docs/measurement.json; docs/verification.md records
values, exact-artifact reproduction, platform/unit limits and local critical path.
CI is statically checked, manual opt-in only and not dispatched. No human-only
in-scope check, missing dependency, package install or external content remains.
Independent review and verifier assess this reconciliation before phase close.


Review regression controls additionally reproduce malformed top-level inventory
JSON in the actual driver under explicit host command doubles and require a
persisted failed inventory-stage record. Source-hash controls change verifier
input and reject stale passing checks; an actual measurement CLI also refused a
changed test source before restoration. Final sequential Release/sanitizer checks
passed, and exact-source-bound measurements were regenerated after these fixes.
