---
phase: 03-independent-embedding-and-lifecycle
plan: '01'
subsystem: native-package
tags: [cmake, installed-consumer, reset, ownership]
requirements-completed: [API-01, API-02, PKG-01]
key-files:
  created: [cmake/DreamblastConfig.cmake.in, tests/consumer/CMakeLists.txt, tests/consumer/main.c, tests/test_package.py]
  modified: [CMakeLists.txt, src/dreamblast.c, include/dreamblast/dreamblast.h, tests/test_api.c, scripts/check.sh, README.md]
metrics:
  tasks: 3
  local-test-seconds: 10.33
---
# Phase3 independent embedding

## Outcome

Static SDK installs public headers/archive and a relocatable exported Dreamblast::Core.
A copied independent consumer validates selected source/config identity before
running the full two-instance lifecycle. Original and relocated installations pass,
with the original prefix hidden during relocation. Reset restores the instance's
last accepted copied image/load/entry and initialized state without allocation.
The experimental native source API is revision3; no stable ABI/public release.

## Task commits

| Task | Commit | Result |
|------|--------|--------|
| 1 | 12ffc67 | Isolated install, native/config identity, real copied consumer |
| 2 | 9a31cfd | Copied-image reset, native and installed two-instance lifecycle |
| 3 | See branch test(03-01) relocation commit | Relocation and exact stale/foreign controls |

## Execution evidence

Canonical command sh scripts/check.sh passed all required suites after implementation.
Installed journey initially rejected absent identity/package metadata; reset test
rejected the stub before copied-image restoration was implemented.

The independent consumer verifies copied source/output lifetime, exact refusal
continuation, interleaved results42/43, resetting after writes and pending branches,
non-default load/entry and survival in both destruction orders. Native tests also
reset an image whose entry skips its first instruction, obtaining independent22,
and prove failed replacement does not replace the retained reset image.

Verbose installed_consumer reported separate installed and relocated journeys,
exact stale configure refusal, and foreign-archive control: it successfully linked
then exited73 with only Dreamblast runtime identity mismatch before guest work.
Each configure/build uses fresh copied consumer sources and isolated paths.

Most recent full CTest wall time10.33s; the separately observed package journey
was5.80s. These are local scheduling-sensitive harness observations, not emulator
throughput. A generated identity header was unnecessarily rewritten on configure;
using file(CONFIGURE) now preserves timestamps for identical content. A subsequent
configure/build showed all targets up-to-date without recompiling core or relinking.

## Deviations and limits

One plan-file-count warning accepted: the package/API/consumer tracer must cross
those files to prove a real installation. No scope/cost authority changed.
A source-edit script syntax error was corrected before tests could pass; no
partial candidate was committed. No new dependencies or global installation.

Build identity covers declared source/compiler/target/strict flags/configuration,
not authentication or archive identity. This is local macOS arm64 evidence; other
platforms and hosted CI are unqualified. Console reset/full hardware remain absent.
Independent review and phase verification still gate completion.

## Self-Check: PASSED

Implementation commits and required artifacts exist; canonical tests and exact
package controls passed. Separate reviewer/verifier remain completion owners.
