# Phase 11 Implementation Research

Current local evidence is sufficient; no new dependency, version or hardware
claim is being researched. See 11-DELIVERY-DECISION.md, 11-ADMISSION-DECISION.md
and 11-SECURITY-DECISION.md for independent relevant lenses and adversarial pass.
Phase 10 verification remains the execution gate; this is advance planning.

## Architecture

Reuse bounded/strict/sha/admit from compiled_artifact.py and interactive_guest.py.
Canonical check.json already binds each configuration's Core/artifacts, JUnit and
both raw control records. tools/verification.py validates required inventory and
JUnit; tools/measure.py supplies current source/artifact hashes. The old native
validator is tools/check_host.py::validate_scene_qualification. The compiled
native worker exports validate_native_report and writes native/latest-run.txt
and per-run report/child JSON under build-phase10. Its final schema must be read
before implementation; do not invent passed evidence while it is being fixed.

Add one small read-only aggregator and focused corruption controls. It validates
current artifacts/identities, not labels alone, and never spawns native/guest
execution. Exact evidence must reject missing/stale/mixed configuration and raw
reports, unknown/duplicate inventory, wrong negative reason, changed artifact and
unavailable-as-pass. Keep unavailable optional capture and audibility separate.
Register useful portable validator tests in the canonical required inventory;
real final qualification is explicit after executed gates exist.

## Measured efficiency

The original completed toolchain took 1940.11 seconds; no renewal. Qualified-tool
guest builds took 0.281/0.297 seconds for absent/repeated outputs before the shared
safety refactor; repeat the measurement with final sources and state scope. The
old attestation loops Binutils metadata+full tree then GCC metadata+full tree.
Measure a malformed GCC extraction-record rejection before/after changing to
cheap metadata for both components first. Preserve full positive tree/product
checks, actual source-content substitution rejection and all original controls.
Use old native --stage all as the final Release canonical run because that
command already invokes the canonical gate; do not precede it with an identical
Release run. Sanitizer remains a distinct required run. No speculative caches,
new concurrency, dependencies, hosted provisioning or source bootstrap.

## Validation Architecture

Start with a real exact-evidence tracer after Phase 10 passes; missing evidence
must fail. Expand targeted raw-report/identity/negative corruption controls.
Use two profiles sequentially because admission tests temporarily mutate shared
fixture records. Freeze source before canonical and native runs. Record fresh
source-bound Release/sanitizer and both native lanes; then aggregate and run
independent review/phase verification and integration audit. Later shared edits
use fresh affected regressions, dated notes and verifier-owned fingerprints for
Phases 9/10; no repeated settled planning. Final local archive/cleanup is carried
by the already authorized milestone lifecycle, not an unselected next scope.

## Observed installed archive metadata

See11-ARCHIVE-DECISION.md and Phase10/10-ARCHIVE-EVIDENCE.md. A bare static
archive and its actually tested installed copy differ only in the first BSD
symbol-index date written by generated macOS ranlib install. Record both exact
hashes and validate the strict known date-field-only pairwise relation; do not
pretend hashes equal, rewrite archives or ignore arbitrary headers/objects. Test
invalid/unknown header, malformed date, changed length and every non-date mutation.
This refines Task1's actual Release archive link without expanding emulation scope.

## Reproduction correction during implementation

The compiled-native helper depended on a historical old-host report solely to
locate its unchanged 484-byte companion resource. It now uses the existing
bounded source encoder in its owned run and checks the literal image digest.
The portable complete-native fixture executes this encoder. Fresh old-native
qualification remains independently bound to build-phase9-core/host-check.
This removes an accidental historical prerequisite without changing guest or
AppKit code, authority, or adding another native run.
