---
phase: 03
status: validated
nyquist_compliant: true
wave_0_complete: true
---
# Phase 3 validation

Canonical command: `sh scripts/check.sh`, inherited verbatim from Phase 2.
Planning baseline: all four current required suites pass; installed_consumer,
reset and build identity are absent. This records existing behavior, not Phase 3
implementation success. Wave 0 is embedded in the tracer: register the new
required test, observe missing package/API behavior fail, then implement it.
Every behavior expansion starts with its corresponding failing assertions.

| Task | Requirement | Automated | Fails when | Threat ref |
|---|---|---|---|---|
| Installed tracer | API-01, PKG-01 | sh scripts/check.sh | Missing/disabled suite, wrong revision/ID, absent export/header, consumer link/run error or wrong mailbox | T-03-03/04 |
| Lifecycle expansion | API-01, API-02 | sh scripts/check.sh | Buffer alias, cross-instance change, refusal changes state/output/reset image, wrong reset entry/bytes/pending state or failed surviving guest | T-03-01/02 |
| Relocation/identity | PKG-01 | sh scripts/check.sh | Imported path escapes selected prefix, hidden original is used, stale config has wrong rejection, foreign archive does not link then reject exactly | T-03-03/04 |

Consumer compilation uses only installed public includes and Dreamblast::Core.
Every case copies consumer C/CMake files into fresh temporary source/build dirs.
Capture expected ID from selected build metadata before discovery, disable user
and system package registries, pin discovery, inspect real imported paths, then
repeat lifecycle checks after copying the prefix and hiding the original.
CTest bounds installed_consumer at 60 seconds; subprocesses have shorter bounded
timeouts. Missing tools, unexpected failures, signals and timeouts fail the check.

Lifecycle assertions compare fields and every RAM byte, avoiding structure padding.
Cases cover NULL/unloaded reset, copied load input, separate snapshots/RAM buffers,
interleaved distinct guest results, bounded work, malformed loads and unchanged
output sentinels, successful non-default replacement followed by refused replacement,
reset from guest writes/pending branch, repeated semantic work, and both destruction
orders. Never dereference a destroyed handle. Native pointer validity/serialization
remain documented caller obligations, not properties inferred from malformed pointers.

Exact package controls:

- Stale pinned ID: configure returns nonzero with `Dreamblast package identity mismatch`.
  Unrelated discovery/compiler errors do not qualify.
- Foreign archive: leave matching package/header metadata intact; same-length mutate
  embedded ID in a disposable archive, assert replacements and unchanged file length.
  Configure and link succeed, then consumer exits 73 with `Dreamblast runtime identity mismatch`
  before guest work. Link errors, missing mutation or other runtime failure do not qualify.
- Correct fresh and relocated packages pass independently; negative controls alone
  cannot establish package usability.

## Source coverage audit

| Source | Item | Plan/task | Status |
|---|---|---|---|
| GOAL | Embed installed core to manage isolated diagnostic instances | 03-01 all | COVERED |
| REQ | API-01 two-instance lifecycle/inspection/ownership/bounds | tracer + lifecycle | COVERED |
| REQ | API-02 exact load/reset refusal and preserved active session | lifecycle | COVERED |
| REQ | PKG-01 independent install/relocation/stale/foreign identity | tracer + relocation | COVERED |
| CONTEXT | D-01 copied consumer, installed target, hidden original, path checks | tracer + relocation | COVERED |
| CONTEXT | D-02 owned accepted reset image/address/entry, NULL/unloaded refusal | lifecycle | COVERED |
| CONTEXT | D-03 isolation, copied outputs, refused continuation/reset/destruction | lifecycle | COVERED |
| CONTEXT | D-04 experimental revision 3, actual content/config build ID, pinned expectation | tracer + relocation | COVERED |
| CONTEXT | D-05 named stale configure and equal-size foreign runtime rejection | relocation | COVERED |
| CONTEXT | D-06 built-in CMake helpers, no dependency/global install, regressions | all | COVERED |
| RESEARCH | Minimum CMake 3.26 helpers, relocatable interfaces, no find_dependency | tracer | COVERED |
| RESEARCH | Reset preflight/no post-preflight allocation; preserve accepted metadata | lifecycle | COVERED |
| RESEARCH | Header/core/compiler/target/effective flags/config ID; source-triggered reconfigure | tracer | COVERED |
| RESEARCH | Independent expected ID, registries off, imported path containment | tracer + relocation | COVERED |
| RESEARCH | Fresh/temp/relocated consumer, exact negatives and bounded subprocesses | all | COVERED |

No unplanned in-scope source items. Publication, license/visibility, stable ABI,
authentication, retail reset, protected content, hardware and later-phase CI/performance
qualification remain outside this phase. No manual-only gate or external setup is needed.
Execution must replace this draft status with actual evidence after review/verification.

## Actual evidence

Canonical check passed full native/installed journeys and exact stale/foreign
controls; verbose package run observed all four distinct outcomes. No manual-only
verification exists in this headless scope. See SUMMARY for timings/limits.
