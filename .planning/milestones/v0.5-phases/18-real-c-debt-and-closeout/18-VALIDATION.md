---
phase: "18"
slug: "real-c-debt-and-closeout"
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-12-04"
---

# Phase 18 Validation Strategy

This plan maps each runtime claim to the producer and evidence that can prove it. Runtime evidence was collected by Plans 18-01 to 18-07 and audited below.

## Requirement coverage

| Requirement | Plans | Positive evidence | Refusal, invariant, or limit |
| --- | --- | --- | --- |
| QUAL-05 | 18-02, 18-03, 18-06 | Pinned GCC case through the public SDK, both-level baseline and final outcomes, exact input manifest | Original abort, nonzero exit, trap, fault, unsupported word, budget, stray return and stub controls. Synthetic malformed, timeout, directive and manifest controls. Pass-only repeat at distinct chunk sizes. |
| QUAL-06 | 18-04, 18-06 | Same-host Release comparison with matching effective options and validated separate API revisions. Ten or more 500-million-instruction pairs for each of the three recorded workloads | Wrong arm, effective options, identity, work, workload or count fails validation. Under 5% is below this comparison's measurement band. |
| QUAL-08 | 18-05, 18-06, 18-07 | Current public docs reconcile the admitted workloads, direct-load profile, native observations and build examples | Run the existing public-text check before freeze and on final docs. Record the older native lanes and own-window delivery as unrun/unqualified. |
| QUAL-09 | 18-01, 18-06, 18-07 | Executed portable GCC JUnit and check report from a frozen checkout inside the approved translated Ubuntu image | Wrong ref, target or image, skipped suite and fabricated unavailable-state controls. A real unavailable route keeps the requirement open. |
| QUAL-12 | 18-01, 18-03, 18-04, 18-05, 18-06, 18-07 and lifecycle | Exact-source portable clone, Release and sanitizer reports, vector and outside-program results, GCC manifest, current background paced reports and qualification. Review, verification, audit and archive consume them. | Cheap inputs before long work. Independent review before freeze. Serial full checks. Last native producer. Fresh source, evidence and identities must agree. |

## Execution order and sampling

1. [18-01](18-01-PLAN.md) checks retained input provenance and attempts the approved Linux route before freeze. Its synthetic controls require no Docker daemon.
2. [18-02](18-02-PLAN.md) proves the archive-to-guest path on one case and classifier controls.
3. [18-03](18-03-PLAN.md) records the first fully classified run, verifies both levels and pins the reviewed manifest. The archive-free contract joins the existing portable program suite.
4. [18-04](18-04-PLAN.md) validates compiled options and both API revisions through a pre-freeze trial and synthetic controls.
5. [18-05](18-05-PLAN.md) reconciles docs, proposed fixes and freeze inputs. Independent review resolves material findings before the final checks.
6. [18-06](18-06-PLAN.md) freezes reviewed content, consumes the portable and full Release/sanitizer checks, and records the final matched GCC, Linux and throughput results. It uses vector and outside-program evidence already executed in the two full checks.
7. [18-07](18-07-PLAN.md) runs the current background paced app last, copies each result and qualifies it against the retained builds. Independent verifiers use those records to cover this phase and affected prior criteria before the audit and local archive.

Focused controls run on the changed surface before its heavy producer. Full Release and sanitizer run serially. The A/B comparison runs alone on a quiet host. The final verification and archive use retained reports. Every elapsed cost records its measurement provenance or an explicit not-measured state.

## Validation results (2026-12-04)

| Requirement | Status | Evidence |
| --- | --- | --- |
| QUAL-05 | COVERED | Frozen Release and sanitizer checks, 50 of 50 suites each; GCC corpus record with pass floors, skips, failures and repeat-budget conflicts at both levels (`18-HEADLESS-EVIDENCE.md`, Plan 18-06). |
| QUAL-06 | COVERED | `tools/throughput.py --validate-record docs/measurement.json`: ten alternating 500-million-instruction pairs per workload, no performance threshold claimed. |
| QUAL-08 | COVERED | `tests/test_evidence_contract.py --group public` passes (three refusal controls); public text records the direct-launch scope, unqualified LaunchServices delivery and own-window unavailable. |
| QUAL-09 | COVERED | Approved Linux container route passed all 36 portable cases for the frozen ref (Plan 18-06). |
| QUAL-12 | COVERED | Exact-artifact native positive (19 ticks, 40 draws), controls 3/3 and `qualify_paced.py` pass after refreshed Release and sanitizer checks (50 of 50 each); the control ledger pin now records 48 driver controls. |

No gaps were found, so no tests were generated and no implementation files changed.

## Acceptance

- [x] All focused controls execute and discriminate their named failure.
- [x] The measured GCC baseline and first Linux attempt both precede freeze.
- [x] Public text, evidence paths and source identities pass their respective checks.
- [x] The frozen-runtime gates match their exact configurations and source.
- [x] Native evidence shows the approved background mode and own-window unavailable.
- [x] Required independent phase and milestone validation consumes actual retained evidence.

Routine human observation is unnecessary. Open requirements and genuine blockers remain explicit.

## Validation Audit 2026-12-05

| Metric | Count |
|---|---|
| Gaps found | 0 |
| Resolved | 0 |
| Escalated | 0 |
