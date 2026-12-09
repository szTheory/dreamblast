# Phase 10 Implementation Research

**Date:** 2026-11-11. Reuses verified Phase 9 toolchain, semantics and source
references; no repeated ecosystem survey is needed.

## Decision evidence

- [Guest/CPU/API](10-GUEST-DECISION.md): preserve the original tracer and add a
  separate continuing C guest with poll checkpoints and independent lifecycle
  expectations; actual compiler output decides any small additional ISA needs.
- [Native host](10-HOST-DECISION.md): current host pins 484 bytes/SHA and old
  setup/tick/audio expectations; it needs a separate exact-artifact lane.
- [Verification/rights](10-VERIFY-DECISION.md): same image in SDK/host, source-
  derived expectations, no duplicated full matrix or inferred physical output.

## Implementation seams and patterns

Keep original guest/linker/oracle and a distinct installed consumer. A small
additive stdlib module can call qualified-tool/bounded-IO helpers from
`tools/compiled_artifact.py`; no new build framework, source bootstrap or runtime
library is needed. Reuse original flags/link layout and inspect actual output.
Both fixtures retain separate source/image/expectation identity and local rights.

For the native route, reuse `SceneHost.m` with private, validated compiled-guest
size/digest selection and the existing public host interface. Prefer separate
compiled app/self-test targets so old guest/audio checks stay meaningful. The
new native test should exercise ordinary responder events, real Maple-driven
pixels, the production draw path and reset. A bounded own-window active/key
preflight is required before injecting events. Mac availability was affirmatively confirmed in this session.

Current host scheduling counts retired instructions and independently advances
PCM frames. Do not invent console cycles or synchronize devices. The compiled
guest's own checkpoint and literal frame predicates define bounded observations.

## Validation Architecture

First vertical tracer: original continuing C → exact artifact admission → fresh
installed/relocated consumer with neutral/A/release, reset, two instances and
failed-load preservation. Add a wrong-result control and retain existing
unsupported stops/identity/harness regression checks. If no new ISA is needed,
state that explicitly; otherwise add sourced independent literal tests.

Second vertical tracer: that same admitted binary → installed compiled native
lane → actual own-window events → guest Maple/frame → production AppKit draw →
reset. Include meaningful suppress-input/wrong-result or missing-output controls
at the changed seam, without copying unrelated audio/capture matrices. Bind Core,
host executable, manifest/source/toolchain and raw image identities.

Canonical Release/sanitizer checks retain both guest regressions and strict
admission. Reuse the installed/relocated package flow; no implicit GNU rebuild.
After shared source changes, rerun affected Phase 9 criteria and refresh its
verifier-owned fingerprint with a dated regression note. Final recurring CI
placement/cheap metadata-first optimization belongs to measured Phase 11 work.

## Primary-source scope

The [Renesas SH-4 software manual](https://www.renesas.com/en/document/mas/sh-4-software-manual)
remains the instruction reference. The checked contents identify BT as §9.11;
the old test comment's §9.10 is a citation typo, not changed semantics. GNU
target/build evidence and original fixture/device sources remain in Phase 9.
No KOS runtime, protected SDK/media or third-party guest asset is introduced.
