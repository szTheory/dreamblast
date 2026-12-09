# Phase 18 Plan Source Audit

| Source | Item | Planned coverage | Status |
| --- | --- | --- | --- |
| Goal | Run outside C and inspect final qualification and limits | 18-02, 18-03, 18-05 through 18-07 and lifecycle | Covered |
| Requirement | QUAL-05. Pinned, executed, counted and named GCC outcomes | 18-02, 18-03, 18-06 | Covered |
| Requirement | QUAL-06. Same-configuration before/after throughput | 18-04, 18-06 | Covered |
| Requirement | QUAL-08. Consistent public claims and unrun native limits | 18-05, 18-06, 18-07 | Covered |
| Requirement | QUAL-09. Local translated Linux portable result or open | 18-01, 18-06, 18-07 | Covered |
| Requirement | QUAL-12. Exact-artifact verification and local archive | 18-05 through 18-07 and lifecycle | Covered |
| Research | Retained archive and toolchain identity, archive-free synthetic tests, 2,294-line baseline and 2,517-line stop | 18-01 through 18-03, 18-05, 18-06 | Covered |
| Research | Use actual first execution rather than compile/link ceiling | 18-02, 18-03 | Covered |
| Research | Runner revision gap, nine-to-ten-pair change, exact effective flags and obsolete measurement | 18-04, 18-05, 18-06 | Covered |
| Research | Docker availability unknown; owner-approved base/packages replace upstream recommendation to reuse an unrelated image | 18-01, 18-06 | Covered |
| Research | Current docs need reconciliation; use source-bound final checks and refresh prior verifier fingerprints without duplicate suites | 18-05 through 18-07 | Covered |
| Context | D-01. Separate corpus lane at both levels | 18-02, 18-03, 18-06 | Covered |
| Context | D-02. Retained GCC/Binutils and original freestanding startup/link/stubs | 18-01 through 18-03 | Covered |
| Context | D-03. Closed directive and outcome rules | 18-02, 18-03 | Covered |
| Context | D-04. Exact manifest, first-run pass floors and drift refusal | 18-03, 18-06 | Covered |
| Context | D-05. Independent controls, 100-million base and 30-second host budget, repeat split | 18-02, 18-03, 18-06 | Covered |
| Context | D-06. Only project-owned metadata and scoped integration claim | 18-02, 18-03, 18-05 | Covered |
| Context | D-07. Existing three workloads reported separately | 18-04, 18-06 | Covered |
| Context | D-08. Rebuilt baseline, >=10 A/B pairs, >=500M retired per sample, quiet host | 18-04, 18-06 | Covered |
| Context | D-09. Validated revisions 5/6, effective flags and public record | 18-04 through 18-06 | Covered |
| Context | D-10. Approved Ubuntu 24.04/image/architecture and unavailable branch | 18-01, 18-05 through 18-07 | Covered |
| Context | D-11. Public evidence and older native limits | 18-05 through 18-07 | Covered |
| Context | D-12. Current public checks and unchanged identity contract, fresh affected evidence | 18-03, 18-05 through 18-07 | Covered |
| Context | D-13. Core line cap and stop | 18-01, 18-03, 18-05 through 18-07 | Covered |
| Context | D-14. Cheap gates, measured efficiency, repeated validation before changing parallelism | 18-01, 18-05 through 18-07 | Covered |
| Context | D-15. Review, freeze, serial final evidence, background paced last, local lifecycle | 18-05 through 18-07 and lifecycle | Covered |

Gates use one serial plan per wave because the qualification lanes depend on produced artifacts and share local build and guest state. The sanctioned Linux unavailable result remains an open requirement. Code findings that exceed the Core cap or require an excluded behavior return to the orchestrator before final runs. Deferred v0.4 items and other out-of-scope work have no plan tasks.
