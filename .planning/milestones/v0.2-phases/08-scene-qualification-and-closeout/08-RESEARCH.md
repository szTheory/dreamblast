# Phase 8 implementation research synthesis

Research was completed by three independent discussion specialists and synthesized
against delivered code. Read all three canonical PHASE8 decision notes listed in
08-CONTEXT.md; they provide alternatives, footguns, implementation seams and primary
references. No new broad hardware or emulator survey is needed.

## Selected implementation

Extend check_host.py plus the existing independent scene consumer/native smoke.
The first tracer must emit and validate a scene record from real public API replay
and real native callback/drawing, using separate operation units and exact artifacts.
Add failing-only input/output controls through production seams, GUI-free record
refusal controls, and recurring required CTest coverage. Then add native-only
nonprompting own-window capture, self-process RSS and separate monotonic timing,
without changing the Core API or adding third-party dependencies. Finish the gated
CI definition, evidence/limits and exact tested local closeout record.

## Primary-source checks

The qualification note checks Apple's CGPreflightScreenCaptureAccess and current
ScreenCaptureKit single-frame/window-filter APIs, including macOS14 availability.
The orchestrator independently reopened those current Apple reference pages and
GitHub workflow syntax/permissions; JavaScript reference pages expose markdown/data
routes and installed SDK declarations provide compile-time verification. Capture
must be optional, bounded and permission-aware. Do not use deprecated image capture
as a permission workaround. ScreenCaptureKit is a system framework of the private
macOS consumer only, never a Core export dependency.

The CI note checks current official manual-input booleans, minimum token permissions,
macOS VM limits and artifact behavior. No upload action is selected. Existing full
checkout SHA remains pinned; no remote operation is authorized. Current local
canonical checks are roughly10seconds; native aggregate roughly18–21seconds;
these are observations, not performance guarantees or hosted measurements.

The measurement note checks Python monotonic differences, Apple XNU native peak
RSS byte units and Linux KiB distinction. LibFuturo current header and contract
hashes match prior evidence; no adopter fit is invented and no sibling change is
needed. The selected measure is actual native RUSAGE_SELF, not open's child RSS.

## Validation architecture

Keep all existing12required suites. Add portable host-driver and qualification
schema/negative tests only where independently useful. Native command remains
python3 -I tools/check_host.py --stage all --build-dir build; instrumented package
lane reuses a freshly checked isolated Debug core. Fresh source/artifact checks
must include new recipes, workflow and verifier/measurement sources. Optional
capture cannot mask missing required native/guest evidence. Tests of unavailable
and executed_fail must prove those statuses are not promoted to pass.

Retained Phase7 final source-bound reports demonstrate current architecture; any
source changes require fresh final runs. Reuse proven identity-only builds and
record nested timing clearly rather than adding duplicate setup. No machine or
fixture feature expansion is needed. Phase5–7 fingerprints are verifier-owned
and refreshed only after retained criteria are tied to fresh current evidence.
