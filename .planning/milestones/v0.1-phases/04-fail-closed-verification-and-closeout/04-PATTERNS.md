# Phase 4 implementation patterns

Discovery: supplied current primary-source research and established C17/CMake/
Python standard-library patterns suffice. No new library, package install or
broad research pass is needed. Graph context is disabled; configured agent skills
and project skill directories are absent. Workflow authoring still applies the
github-workflows skill and its live official syntax/version lookup at that task.

| File | Closest pattern | Application |
|---|---|---|
| tools/dreamblast-headless.c | Existing bounded loader/public API/JSON escaping | Extend corroboration metadata and explicit internal failure; preserve existing valid exit semantics. |
| tools/verification.py | Existing Python semantic/inventory assertions | Pure strict report/inventory/JUnit validation; explicit file import works with Python-I. |
| tools/diagnostic_harness.py | tests/test_guest.py subprocess/tempfile journey | Host-only deadlines, output bounds, exact classifications and independent expected identity. |
| tests/test_harness.py | tests/test_guest.py actual negative controls | Distinguish real guest evidence from named controlled child doubles; exercise shared evidence rejection. |
| tools/check.py and scripts/check.sh | Existing canonical CMake/CTest entry | Thin shell shim, preserved args/environment, timed subprocess stages, fresh evidence validation and failure records. |
| tests/required-suites.json | Existing required-name set in scripts/check.sh | Single checked-in inventory, discovery/execution matching and no skipped evidence. |
| CMakeLists.txt | db_strict, CTest registrations, generated configuration identity | Sanitizer interface link options, required bounded suites and configuration-specific generated artifact locations. |
| .github/workflows/check.yml | Canonical local command and supplied official GitHub research | Manual opt-in only, read-only contents, bounded distinct GCC Release/Clang sanitizer cells. |
| tools/dreamblast-benchmark.c | Public API/retirement/pending-state assertions in CPU tests | Correct fixed loop, independent literal invariants, exact work/call metadata; no core clocks. |
| tools/measure.py and tests/test_measure.py | Python subprocess/hash/metadata checks | Real paths and adversarial output checks, process samples/RSS, artifact digests, honest batch-cost estimate. |
| docs/verification.md and docs/libfuturo-fit.md | README qualification limits and research/SOURCES.md | Public self-contained commands/evidence, primary public citations, local hashes without private locators. |

Interfaces: native API stays revision3 unless a concrete source-interface change
requires the existing explicit revision policy. Host report schema is independently
versioned. Existing runner exits0/2/3/4 mean matching budget result, semantic mismatch,
refused request and guest stop; exit5 identifies unexpected internal harness failure.
The host must not trust child self-classification without independent corroboration.
Build metadata supplies expectation before launch; build identity fingerprints
source/configuration, while exact executable/archive SHA-256 binds measured bytes.

Pure validators accept explicit expected values and parsed records; no hidden
environment, network or mutable global state. Harness invokes actual runner with
fixture/budget/expectation, bounds process lifetime/output and records each control.
The canonical driver validates enabled discovery before testing, deletes stale
JUnit, then validates fresh executed cases and stage outcomes even on failure.
Child tests never invoke the whole canonical check recursively.

One plan, one wave, serial tasks: tracer creates real report/host validation;
canonical expansion consumes it and adds fresh timed evidence/sanitizer/CI;
measurement consumes both and produces fixed correct work plus fit/closeout.
Shared CMake/validator/tests/docs sections are intentional within the serial plan.
No parallel lane or second build of the same configuration is required.

Recheck only already inspected LibFuturo header/contract bytes, read-only. Reuse
the session's private locator outside public artifacts; published comparison uses
file names, exact hashes, date, source-observation limits and public evidence links.
Assessment is neither adoption nor route qualification. No owner action is needed
to execute this selected phase; next milestone scope remains the owner boundary.
