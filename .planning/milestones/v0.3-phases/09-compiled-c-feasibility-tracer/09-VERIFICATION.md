---
phase: 09-compiled-c-feasibility-tracer
verified: 2026-11-10T23:59:50Z
status: passed
score: 4/4 must-haves verified
behavior_unverified: 0
overrides_applied: 0
decision_coverage:
  honored: 7
  total: 7
  not_honored: []
covered_files:
  - ".planning/milestones/v0.3-phases/09-compiled-c-feasibility-tracer/09-01-PLAN.md"
  - ".planning/milestones/v0.3-phases/09-compiled-c-feasibility-tracer/09-01-SUMMARY.md"
  - ".planning/milestones/v0.3-phases/09-compiled-c-feasibility-tracer/09-02-PLAN.md"
  - ".planning/milestones/v0.3-phases/09-compiled-c-feasibility-tracer/09-02-SUMMARY.md"
  - ".planning/milestones/v0.3-phases/09-compiled-c-feasibility-tracer/09-REVIEW.md"
  - ".planning/milestones/v0.3-phases/09-compiled-c-feasibility-tracer/09-SECURITY.md"
  - ".planning/milestones/v0.3-phases/09-compiled-c-feasibility-tracer/09-VALIDATION.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-EVIDENCE.md"
  - "CMakeLists.txt"
  - "build-phase11/qualification.json"
  - "build-phase9-core/evidence/check.json"
  - "build-phase9-core/evidence/compiled-controls.json"
  - "build-phase9-core/evidence/ctest.xml"
  - "build-phase9-core/evidence/interactive-controls.json"
  - "build-phase9-sanitized/evidence/check.json"
  - "build-phase9-sanitized/evidence/compiled-controls.json"
  - "build-phase9-sanitized/evidence/ctest.xml"
  - "build-phase9-sanitized/evidence/interactive-controls.json"
  - "build-phase9/guest/guest.bin"
  - "build-phase9/guest/manifest.json"
  - "docs/compiled-guest.md"
  - "include/dreamblast/dreamblast.h"
  - "scripts/build-guest.sh"
  - "scripts/check-compiled-guest.sh"
  - "scripts/check.sh"
  - "src/dreamblast.c"
  - "tests/consumer/CMakeLists.txt"
  - "tests/consumer/compiled.c"
  - "tests/consumer/interactive.c"
  - "tests/fixtures/sh4/compiled.c"
  - "tests/fixtures/sh4/compiled.json"
  - "tests/fixtures/sh4/compiled.ld"
  - "tests/fixtures/sh4/compiled_interactive.c"
  - "tests/fixtures/sh4/compiled_interactive.json"
  - "tests/required-suites.json"
  - "tests/test_api.c"
  - "tests/test_compiled_cpu.c"
  - "tests/test_compiled_guest.py"
  - "tests/test_cpu.c"
  - "tests/test_interactive_guest.py"
  - "tests/test_interactive_host.py"
  - "tests/test_package.py"
  - "tests/test_scene_qualification.py"
  - "tools/check.py"
  - "tools/check_host.py"
  - "tools/check_interactive_host.py"
  - "tools/compiled_artifact.py"
  - "tools/compiled_guest.py"
  - "tools/interactive_guest.py"
  - "tools/macos/CMakeLists.txt"
  - "tools/macos/SceneHost.h"
  - "tools/macos/SceneHost.m"
  - "tools/macos/interactive_selftest.m"
  - "tools/sh4-toolchain.json"
covered_digest: "v4:sha256:34a68a6ed30e36c2b50eb391f0e05749afb7af75eb7cdffc2d1031ef94e19fc2"
---

# Phase 9: Compiled C Feasibility Tracer Verification

**Phase Goal:** Reproduce and execute original compiled C control/data flow with independently checked input-dependent pixels through the installed and relocated SDK.
**Status:** passed — the feasibility gate is achieved.

## User Flow Coverage

| Step | Expected | Evidence | Status |
|---|---|---|---|
| Reproduce toolchain | Pinned local C-only SH-4 tools build within declared bounds | `tools/sh4-toolchain.json`; `build-phase9/bootstrap.json`; `build-phase9/toolchain-attestation.json` | VERIFIED |
| Build original tracer | C loop/branch produces an audited flat image within the scene cap | `build-phase9/guest/manifest.json`; map, disassembly, symbols and sections are retained | VERIFIED |
| Run through SDK | Installed and relocated consumers observe neutral/A-dependent full-frame pixels | `build-phase9/compiled-positive.json`; both report 1,280 retired instructions for each input | VERIFIED |
| Establish feasibility | Distinct negative controls reject bad expectations, artifacts, identities, instructions and harness outcomes | `build-phase9/compiled-controls.json`; required inventory is complete | VERIFIED |

## Observable Truths

| # | Truth | Status | Evidence |
|---|---|---|---|
| 1 | Pinned workspace-local compiler recipe, prerequisites, limits and measured cost are reproducible without system installation or a Core runtime dependency. | VERIFIED | Successful Binutils 2.47/GCC 16.2.0 attestation; the single capped bootstrap record includes its earlier bounded attempts, 1,940.11 seconds cumulative elapsed, two-job commands and 2,689,176,410-byte final scratch observation. |
| 2 | Original freestanding C compiles to an audited image with bounded layout, disassembly/map, zero unresolved symbols and explicit runtime provenance. | VERIFIED | The exact 172-byte image is pinned in the guest manifest; the linker script and build audit enforce entry/image/BSS bounds and `runtime_objects: []`. |
| 3 | Exact compiled output runs in installed and relocated SDK consumers; real Maple input changes independently expected pixels. | VERIFIED | Fresh `verify-positive` passed both consumers against image SHA-256 `4af23063…998b87`; neutral and A cases each completed at 1,280 retired instructions. Consumer reads the Maple response and compares every copied framebuffer pixel to literals. |
| 4 | Wrong semantics, missing output/artifact, identity mismatch, unsupported execution and timeout/harness failures fail distinctly; material route blockers stop. | VERIFIED | Fresh `verify-controls` passed the complete 12-case inventory. Wrong pixels return `semantic_mismatch`, executed `0xffff` returns `unsupported_instruction`, and missing artifact, timeout, harness, stale metadata and foreign archive have separate observed results. |

Plan-specific checks also pass: bounded strict manifest/image/source/tool/rights admission; nonempty required observations; and mandatory current Release and Debug ASan/UBSan evidence. Retained `build-phase9-core/evidence/check.json` and `build-phase9-sanitized/evidence/check.json` each report `outcome: passed` with 18 executed required suites. Each configuration's controls are bound to its own exact Core identity and the same manifest/image digest.

## Key Links and Data Flow

Manual tracing confirms the links despite false negatives from the path-based link query: the lock is loaded and validated by the tool driver; the actual guest source and linker script feed the compiler/linker command; CTest passes the admitted manifest to the installed/relocated package journey; the consumer calls the public `db_create`, `db_load`, `db_submit_input`, `db_run` and `db_copy_framebuffer` API implemented by the Core. The consumer tests/maple device path produces response bytes, the guest branches and writes VRAM, and the framebuffer copy supplies the compared pixels. `tests/test_compiled_guest.py` imports the real driver/admission code; `tests/test_package.py` builds and executes the CMake `compiled-consumer`; `tools/check.py` validates the CTest inventory from `tests/required-suites.json` and checks retained controls. `compiled_guest_contract` invokes the driver through CTest.

## Independent Checks and Requirements

- Passed: `python3 -I tests/test_compiled_guest.py --group admission`.
- Passed: `python3 -I tools/compiled_guest.py attest-tools --scratch build-phase9`.
- Passed: `python3 -I tools/compiled_guest.py verify-positive --scratch build-phase9 --timeout 60`.
- Passed: `python3 -I tools/compiled_guest.py verify-controls --scratch build-phase9 --timeout 60`.
- BUILD-01, BUILD-02, TRAC-01 and TRAC-02 are satisfied. Decision coverage is 7/7; no requirement mapped to Phase 9 is orphaned.
- No debt markers, disabled requirement tests, or phase-declared/conventional probe scripts were found. No human-only observation is required for this headless phase.

## Limits

The original bootstrap record predates executable hashes; the current attestation verifies retained source/configuration and successful build products but is not retroactive binary identity evidence. RSS was unavailable, and the recorded scratch value is a final observation, not a claimed instantaneous peak. The result qualifies this bounded local SH-4 C tracer only; it does not establish KOS/game compatibility, retail-hardware accuracy, timing, physical pixels or audibility. Redistribution remains unauthorized pending the owner decision.

No gaps or deferred Phase 9 items remain. The pending requirement checkboxes are intentionally not treated as implementation evidence or as a gap; this report supplies the independent verification.

---

_Verified: 2026-11-10T23:59:50Z_  
_Verifier: gsd-verifier_

## Affected regression follow-up — 2026-11-11

Phase 10 changed the shared scene-profile CPU/Core and package-check paths. The
current Phase 10 canonical Release and Debug sanitizer checks retain and pass
the Phase 9 compiled-guest controls on their respective exact Core identities.
Both `build-phase9-core/evidence/compiled-controls.json` and
`build-phase9-sanitized/evidence/compiled-controls.json` contain the full 12
observation inventory: installed/relocated positives, wrong-pixel and
unsupported-instruction controls, plus the existing identity, artifact, timeout
and harness controls. The 21-suite current CTest/JUnit runs each report zero
failures, disabled or skipped cases; source maps were compared against the
checkout.

The original Phase 9 C fixture, oracle, linker, public consumer and generated
172-byte image remain bound to the same source digests and image SHA-256
`4af23063b51d23b4c88049e29d4a226460f814550990cdb2cd7f532fad998b87`. Its
positive and negative controls still pass after the additive scene-only
`MOV.L Rm,@-Rn` implementation. The existing compiled toolchain is reused; no
bootstrap or deadline was renewed. The initial toolchain report still predates
executable hashes, so this regression note does not claim retrospective binary
identity proof or revise the original measurement limitations above.

The original Phase 9 truths remain satisfied. This follow-up is affected-source
regression evidence, not a new toolchain qualification or a replacement for the
original Phase 9 verification.

## Affected regression follow-up — 2026-11-11 (Phase 11)

The final Phase 11 qualification reuses the Phase 9 tracer image and both
configuration-specific control records. Release and Debug ASan/UBSan each
executed the exact 22-suite required inventory with 22 JUnit cases, zero
failures and zero skips. All 67 source digests recorded by each canonical check
match the current checkout. Both configurations retain the full 12-case tracer
inventory: installed/relocated positives and the named wrong-pixel,
unsupported-instruction, stale-metadata, foreign-archive, missing-artifact,
missing-output, timeout and harness controls.

The admitted 172-byte image remains SHA-256
`4af23063b51d23b4c88049e29d4a226460f814550990cdb2cd7f532fad998b87`, bound to
the same manifest and current source/tool/recipe identities. The Phase 11
qualifier independently passed over these actual records. No guest, native
child or toolchain bootstrap was rerun for this regression note; the original
bootstrap-hash limitation above remains unchanged.
