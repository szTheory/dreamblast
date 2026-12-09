---
phase: "09"
slug: "compiled-c-feasibility-tracer"
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-11-10"
---

# Phase 9 — Validation Strategy

## Test Infrastructure

| Property | Value |
|---|---|
| Framework | Existing CMake/CTest, strict C17 and isolated Python standard library |
| Config file | CMakeLists.txt; tests/required-suites.json |
| Quick run command | `python3 -I tools/compiled_guest.py verify-positive --scratch build-phase9 --timeout 60` (created by 09-01 Task 1) |
| Full suite command | `sh scripts/check.sh` plus the configured Debug sanitizer variant for affected behavior |
| Runtime | Existing portable checks take seconds in historical records; toolchain/guest cost unmeasured |

## Sampling Rate

- Each task runs its declared automated check after the last relevant change.
- First end-to-end tracer executes real compiled C through the installed SDK
  before expansion; helper tests alone cannot satisfy feasibility.
- Each plan wave checks affected regression seams. Final phase verification uses
  fresh retained source/artifact evidence; avoid unchanged repeated full builds.
- Toolchain feedback is bounded to two jobs, 12 GiB scratch and 90 minutes total;
  keep independent process logs/progress while it runs. These limits are not a
  promised duration or an implicit renewed attempt.

## Per-Task Verification Map

| Task | Behavior | Requirement | Automated command | State | Threat refs |
|---|---|---|---|---|---|
| 09-01 Task 1 | Real pinned compiler, original C flat-image audit and installed/relocated neutral/A pixels | BUILD-01, BUILD-02, TRAC-01 | `python3 -I tools/compiled_guest.py verify-positive --scratch build-phase9 --timeout 60` | green; completed Wave 0: driver/consumer/artifacts created by task; real bootstrap is a bounded action | T-09-01 through T-09-04 |
| 09-01 Task 2 | Archive/path/resource bounds and actual timeout/descendant cleanup | BUILD-01 | `python3 -I tests/test_compiled_guest.py --group toolchain` | green; completed Wave 0: test group created by task | T-09-01 through T-09-03 |
| 09-02 Task 1 | Strict metadata/image admission and all actual reason-specific controls | BUILD-02, TRAC-01, TRAC-02 | `python3 -I tests/test_compiled_guest.py --group admission && python3 -I tools/compiled_guest.py verify-controls --scratch build-phase9 --timeout 60` | green; completed Wave 0: test group/control action created by task; requires 09-01 positive artifacts | T-09-05 through T-09-08 |
| 09-02 Task 2 | Required canonical compiled inventory and fresh Release/sanitizer evidence | TRAC-01, TRAC-02 | `ctest --test-dir build-phase9-sanitized -C Debug -R '^(compiled_guest_admission\|compiled_toolchain_contract\|compiled_guest_contract)$' --output-on-failure --no-tests=error --timeout 60` | green; completed Wave 0: registrations/configured build created by task | T-09-06 through T-09-08 |

Full required checks are `sh scripts/check.sh -DCMAKE_BUILD_TYPE=Release
-DDREAMBLAST_COMPILED_MANIFEST=build-phase9/guest/manifest.json` and
`DREAMBLAST_BUILD_DIR=build-phase9-sanitized sh scripts/check.sh
-DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON
-DDREAMBLAST_COMPILED_MANIFEST=build-phase9/guest/manifest.json`. The new manifest
option is resolved from the checkout root. These checks reuse exact qualified
tools/artifacts; they never renew or implicitly run the source-toolchain build.

## Wave 0 Requirements

- Add meaningful toolchain recipe/manifest tests with controlled bounded inputs.
- Add the compiled C source/link recipe and an independent installed consumer.
- Add exact fixture/admission and actual failing-child controls; bind concrete
  commands in plans. No new testing framework or dependency is required.

## Manual-Only Verifications

None. All selected Phase 9 behaviors have automated verification. Native
foreground/audio is unchanged and belongs to affected Phase 10 seams, not this gate.

## Validation Sign-Off

- [x] Every planned task has an automated command or explicit Wave 0 dependency.
- [x] No three consecutive tasks omit useful automated feedback.
- [x] Real compiled guest and meaningful negative controls executed.
- [x] All required evidence is present and fresh; unavailable is never passed.
- [x] Task map and final nyquist_compliant state refreshed after verification.

**Approval:** verified automatically within selected scope, 2026-11-10.

## Executed coverage audit

All four task rows above are green: their commands exist and executed, and all
four phase requirements have positive/negative automated evidence. Final Release
and Debug ASan/UBSan records each execute 18 required suites. The independent
verifier reran admission, serial tool attestation and positive/negative compiled
checks. No missing or manual-only criterion remains. Source-built toolchain
setup is an explicit bounded action with retained terminal evidence; repeated
fast checks do not rebuild it. Current attestation is not retrospective evidence
of original tool bytes. RSS/hardware/native foreground observations were not
required here and are not promoted to passes.

## Validation Audit 2026-11-11

| Metric | Count |
|---|---|
| Gaps found | 0 |
| Resolved | 0 |
| Escalated | 0 |
