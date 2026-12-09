---
phase: 04-fail-closed-verification-and-closeout
plan: '01'
subsystem: verification
requirements-completed: [VERIFY-02, CI-01, FIT-01, MEASURE-01]
key-files:
  created: [tools/verification.py, tools/diagnostic_harness.py, tools/check.py, tools/dreamblast-benchmark.c, tools/measure.py, tests/test_harness.py, tests/test_measure.py, tests/required-suites.json, .github/workflows/check.yml, docs/verification.md, docs/libfuturo-fit.md, docs/measurement.json]
  modified: [CMakeLists.txt, scripts/check.sh, tools/dreamblast-headless.c, README.md]
metrics:
  tasks: 3
---
# Reproducible diagnostic evidence and measured limits

## Outcome

The actual guest's semantic outcomes are corroborated by a strict bounded host
harness. Canonical checks require fresh successful executed evidence; missing,
skipped, inconsistent and failed evidence cannot qualify. Local Release and Debug
ASan+UBSan include independently installed and relocated consumers. Fixed correct
public-API work is measured with exact artifact digests and timing/RSS limits.
Current LibFuturo fit and concrete future playable promotion evidence are recorded.

## Task commits

| Task | Commit | Result |
|---|---|---|
| 1 | 1ba496d | Actual guest classes, strict parser and bounded output/deadline controls |
| 2 | 513a8b0 | Fresh evidence driver, timing, sanitizer propagation and opt-in CI |
| 3 | ebbfe1a | Real fixed-work benchmark, report validation, measurements and truthful fit/limits |

## Execution evidence

Final Release canonical check and isolated Debug Clang ASan+UBSan check each exited0
with all required suites present, enabled and successfully executed. Native,
original fixture, CPU provenance, installed/relocated package and exact identity
negative controls remained green. No sanitizer finding occurred.

The measurement RED tracer actually loaded but did not execute the guest and was
rejected for wrong call/work count. After implementation each public run validates
status/requested/retired/cumulative work/stop; the host independently requires exact
final PC/pending branch/registers/RAM/mailbox. Tampered output and missing fields
reject. The final measurement command exited0 after exact artifacts passed checks.
See docs/measurement.json for raw samples, digests, identities and stage durations;
docs/verification.md contains the short interpretation and reproduction commands.
Both shapes perform one million retirements: median process elapsed5.458ms for
one call,5.713ms for1000 calls. Memory was1474560bytes. These include
process overhead, are scheduling-sensitive and say nothing about console speed.

Tests dominated the captured local check; installed_consumer was the longest
suite. Fresh package builds retain distinct coverage. The final Release and sanitizer checks ran sequentially; neither duration is a
hosted CI measurement.
No speculative caching, dependencies or redundant matrix lanes were introduced.

## Deviations and limits

The skill-referenced ci_monitor helper was absent after searching installed paths.
Official current syntax/action ref metadata and local YAML/semantic checks supplied
static workflow validation. The definition remains manual and false by default;
no remote, hosted run, release or publication occurred.

Current official XNU source clarifies Darwin RSS bytes despite an archived manual's
kilobyte claim; Linux primary documentation specifies KiB. The fresh worker owns
one child; unsupported platforms report unavailable memory explicitly. No external
code was copied. Portable plan locators were corrected before execution.

LibFuturo header/contract hashes were unchanged at closeout. Its load resets a
session, but no standalone reset operation is declared. There is no adopted
adapter, Dreamcast profile, analog/disc/fine-clock mapping or qualified route.
Most CPU and all console device/playable/hardware work remain outside this scope.
Next-milestone selection, license, visibility and publication remain owner gates.

## Review corrections

Independent review found malformed JSON inventory shape bypassed terminal failure
persistence, and verification-source changes did not invalidate a prior passing
check for measurement. Actual regression assertions reproduced both missing
behaviors before fixes. The driver now persists inventory failure for non-object
JSON; verification inputs and artifacts are bound before/after checks and compared
again before measurement. A controlled actual measurement CLI refused a changed
test source and then a changed consumer CMake recipe, emitted no report, and
each exact source was restored. The hash set covers all files under source/test/
recipe directories except Python bytecode caches, avoiding suffix-based omissions. Both canonical
profiles passed after fixes; final measurement was regenerated. Independent
bounded rereview and verifier refresh own final gate status.

## Self-Check: PASSED

All required artifacts exist; both final canonical profiles and exact-artifact
measurement passed. Independent review and phase verification gate completion.
