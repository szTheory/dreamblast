# Phase 10: Compiled Interactive Journey - Context

**Gathered:** 2026-11-11  
**Status:** Ready for planning

<domain>
## Phase Boundary

HOME-01 through HOME-04: a separate original compiled C guest with repeated
input/state/pixel behavior, deterministic lifecycle and the same admitted image
through the installed native host. Phase 9's 172-byte tracer remains unchanged.
No KOS/runtime/ELF, FPU, exception, device/timing or new-audio expansion.
</domain>

<decisions>
## Implementation Decisions

### Guest and lifecycle
- **D-10-01:** Add a separate original freestanding interactive C fixture and
  fixed linker/admission/oracle record. Reuse qualified toolchain and common
  bounded helpers; do not replace Phase 9's source/image/consumer or renew its
  bootstrap window. No new opcode is required for novelty.
- **D-10-02:** A simple continuing scene is sufficient: guest polls real Maple,
  draws a 16×16 input-selected tile at (64,64), and publishes a monotonically
  changing guest poll/completion checkpoint. Neutral/pressed/released changes
  occur across bounded calls. Checkpoint and pixel predicates must prevent a
  host input change mid-iteration from passing on stale/partial guest state.
- **D-10-03:** Installed/relocated independent consumers check literal pixels,
  progress, reset replay, interleaved two-instance isolation and refused-load
  state/output preservation followed by successful continuation. Add only
  observed, narrowly sourced integer semantics if actual compiler output needs
  them; otherwise explicitly record no new Core behavior.

### Native host and interface
- **D-10-04:** Preserve the old 484-byte native fixture/audio lane. Add a
  separately identified compiled-guest host/self-test lane with exact bounded
  image size/digest derived from strict successful admission. Reuse production
  AppKit window/responder/drawing/reset paths and system frameworks; no duplicate
  app framework or unreviewed raw-file acceptance.
- **D-10-05:** Reuse existing controls/layout/copy/focus semantics. Guest pixels
  are content. Keep pacing a bounded host instruction policy; old 496/1101
  workpoints are fixture-specific and may be reused only with actual compiled
  guest evidence. No audio waveform or capture observation from the old fixture
  may qualify the new guest.
- **D-10-06:** Native event injection requires the test's own visible, active,
  key window. The owner affirmatively confirmed Mac availability for the bounded native
  check in this session. Continue independent source/SDK/planning work until the
  lane is ready, then run the authorized check. Failed bounded foreground preflight stops
  before events; no CUA retry, privacy changes or routine human sight/listening.

### Evidence and authority
- **D-10-07:** Bind SDK/native positives and useful new semantic negatives to the
  exact same admitted source/tool/recipe/image. Reuse Phase 9 identity/parser/
  harness controls instead of cloning their full matrix. Required unavailable
  observations remain unavailable. Preserve original/local-only rights and all
  publication/spending/content/sibling/hardware boundaries.

### Agent's Discretion
- Coherent reversible recommendations within selected scope apply automatically.
- Prefer a small additive guest module reusing Phase 9 bounded helpers and tool
  attestation over a general profile/framework refactor. Native lane may bind the
  admitted fixture via validated build-time constants rather than an untrusted
  caller-supplied digest. Document the exact selection and why.
- Correct the nonsemantic BT section citation (§9.11, not §9.10) while retaining
  test behavior. Fresh affected regressions and verifier-owned Phase 9 fingerprint
  refresh handle shared source changes; do not reopen settled phase discussion.
</decisions>

<code_context>
## Existing Code Insights

- `tools/compiled_artifact.py` supplies bounded reads, strict JSON, process limits,
  SHA identities and qualified tools. Reuse its primitives without mutating its
  original fixture globals or replacing its consumer.
- `tests/test_package.py` and the consumer CMake project supply exact installed/
  relocated identity and retained per-configuration observations.
- `SceneHost.m` currently pins 484 bytes/hash and fixed setup/tick budgets.
  `host_selftest.m` embeds old work/sample expectations; keep that lane intact.
- Existing AppKit responder/canvas/reset observations and production drawing are
  reusable. `tools/check_host.py` demonstrates attributable bounded app launching
  and honest unavailable foreground/capture outcomes.
</code_context>

<specifics>
## Specific Ideas and Adversarial Synthesis

Independent guest, host and verification decision files identify the relevant
seams. A fixture swap is insufficient: current host identity/work/audio constants
would reject or misqualify it. Conversely, a broad generic host/loader rewrite
adds no value. Keep a separate admitted lane and reuse actual production paths.
Do not let a single button/pixel helper or headless proof stand in for real
AppKit event/draw/reset evidence. Keep first substantive implementation artifacts
small and early; avoid Phase 9's oversized executor/report handoffs.
</specifics>

<deferred>
## Deferred Ideas

General games/KOS/runtime/ELF, new devices/FPU/timing/audio and public releases.
Final measured CI placement and whole-milestone qualification are Phase 11.
</deferred>
