# Pitfalls Research and Adversarial Pass

**Researched:** 2026-11-09
**Confidence:** High for evidence limitations; medium for proposed remedies.

| Failure mode / early warning | Practical consequence | Prevention and candidate phase |
|--------------------------------|-----------------------|--------------------------------|
| Diagnostic output comes from a host shortcut | A green result proves no guest execution | Phase 1: guest-written semantic record; perturb instruction/result and require failure |
| Branch-slot, access width or signed arithmetic follows host accidents | Programs fail away from the happy path | CPU diagnostics: explicit unsigned arithmetic, endian/width/alignment tests and sourced expectations |
| Host floats become SH-4 floats without a model | Rounding, NaNs, denormals or exceptions differ | Before FPU support: derive policy and tests from selected manufacturer evidence; no fast-math assumption |
| Reicast-generated vectors are called hardware truth | Shared bugs appear validated | Admit only with rights/provenance, label differential evidence; authored specification cases remain separate |
| Same executable checks itself against its own output | Repeatable wrong behavior passes | Independent expected values; wrong-result and missing-record controls |
| A timeout is treated as guest failure or success | Harness failure disappears in compatibility counts | Harness phase: distinct timeout, guest-fault, no-progress and harness-error results; no skip-to-green |
| Failed load/reset changes the old session unexpectedly | Callers lose valid state after malformed input | Native API phase: preflight bounds and exact refusal/continuation tests |
| Installed consumer finds the source tree or stale package | Packaging appears correct only on a developer machine | Package phase: fresh consumer, relocation, identity checks and foreign-install negative controls |
| Instruction budgets are advertised as cycle accuracy | Device timing and host throughput are confused | First profile: name work units, bound overshoot; qualify cycles separately |
| Adapter fit is inferred from compilation | Analog/media semantics silently disappear | Early architecture review plus final consumer-oriented fit report; no route claim without execution |
| Expensive CI repeats identical setup/builds | Slow feedback without new failure coverage | Measure required-job critical path after actual runs; retain distinct compiler, sanitizer and packaging coverage |

## Challenge to the recommended diagnostic route

The largest risk is completing a technically tidy CPU toy that never becomes a
useful Dreamcast emulator. Mitigate it with a bounded first milestone, explicit
non-compatibility language and a rolling next outcome: an admitted input-driven
scene with real video and sound. Do not keep adding CPU-vector volume instead of
crossing the next device boundary. Milestone closeout must name the next playable
promotion evidence; executing that next milestone still needs scope selection.

The homebrew-first route reduces this product-distance risk but introduces many
simultaneous unknowns: guest runtime, toolchain, device startup and artifact rights.
Firmware-first tests an authentic boot boundary early but additionally depends on
authorized firmware and a much broader CPU/device surface. Neither is inherently
wrong; the tradeoff is the first useful deliverable and the dependencies required
to obtain trustworthy feedback.

## Rights and security

No third-party fixture is admitted. Each future fixture needs exact revision,
recipe/toolchain, digest, boot/profile prerequisites, independent expected-result
source, and rights for code, assets and generated output. Project license and
publication remain owner decisions. Original local diagnostics avoid acquiring
protected material; redistribution stays gated on documented permission.

At actual parser/import boundaries, bound extents/counts, overflow, allocation and
paths. Meaningful sanitizer and malformed-input checks belong alongside those
interfaces. A C API is not a sandbox for an invalid caller pointer.

## Sources

[SOURCES.md](SOURCES.md) records the manufacturer FPU/exception evidence, vector
generator limitations and current API observations underlying these risks. The
test design and adversarial tradeoffs are recommendations, not measured results.
