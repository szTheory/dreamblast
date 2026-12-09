# Phase 9: Compiled C Feasibility Tracer - Context

**Gathered:** 2026-11-10  
**Status:** Ready for planning

<domain>
## Phase Boundary

Prove original freestanding compiled C control/data flow and input-dependent
pixels through the installed/relocated SDK. A successful compiler build alone
does not pass. This is BUILD-01, BUILD-02, TRAC-01 and TRAC-02; Phase 10 owns the
continuing interactive/native journey, and Phase 11 owns final qualification.
</domain>

<decisions>
## Implementation Decisions

### Toolchain and resource policy
- **D-09-01:** Use pinned official GNU source archives for workspace-local
  Binutils and a C-only `sh-elf` GCC compiler; no system installation, KOS,
  Newlib, target runtime libraries or new Core dependency. Verify source archive
  identity before extraction; record exact host prerequisite identities.
- **D-09-02:** Bound the combined feasibility toolchain run to two build jobs,
  12 GiB scratch and 90 minutes elapsed; retain logs, elapsed/RSS/storage evidence
  and terminal failure. Investigated routine fixes may remain within these same
  limits. Do not silently renew limits or pivot to another milestone.

### Guest and SDK proof
- **D-09-03:** Compile an original non-returning C entry with integer loop/branch
  behavior and volatile Maple/PVR/VRAM accesses. Minimal startup assembly is
  permitted, but compiled C must own tested logic. Use the existing flat-image
  scene profile/cap and profile-initialized stack/RAM; keep ELF diagnostic-only.
- **D-09-04:** Retain ELF/map/disassembly, actual flags and source/toolchain/image
  digests. Require bounded declared entry/data/BSS ranges and zero unresolved
  symbols; explicitly record no linked runtime or admit every contributed object.
- **D-09-05:** Reuse installed/relocated package isolation and exact Core identity
  machinery. Execute the same compiled image in fresh neutral/A-input consumers
  through `db_submit_input`, real guest Maple GETCOND and framebuffer copying;
  compare independent literal region/background pixels with bounded work.

### Honest rejection and authority
- **D-09-06:** Give wrong expectation, missing artifact/output, identity mismatch,
  unsupported executed instruction and timeout/harness failure distinct failing
  results. Metadata/image ingestion must be bounded and strict; unavailable or
  skipped observations cannot pass. No assembly-only fallback or opcode novelty
  requirement, no new audio or unchanged foreground-host retest in this phase.
- **D-09-07:** Stop for material toolchain/platform/rights or broad CPU/runtime
  expansion blockers. Small evidenced integer additions required by actual
  compiler output are in scope; retain unsupported stops and source semantics.
  Preserve publication/content/spending/sibling/physical-test boundaries and the
  stalled CUA no-retry stop.

### Agent's Discretion
- Exact source/archive pins, target flags, guest region geometry/colors, script
  names and small implementation seams follow verified source/build evidence.
- Official HTTPS-published checksums pinned before extraction are acceptable
  provenance. Add signature evidence only with a verified signing-key identity;
  do not invent a trust root or claim unperformed verification.
- Reuse coherent recommendations automatically under AUTONOMY.md. The owner
  selected scope and requested autonomous continuation after roadmap validation;
  no repeated grey-area acknowledgment is needed inside that scope.
</decisions>

<code_context>
## Existing Code Insights

### Reusable Assets
- `db_load` provides copied bounded flat-image loading and reset-owned image state.
- `db_submit_input` and the implemented Maple GETCOND route provide actual logical
  input; selected PVR/VRAM state yields a copied RGB565 framebuffer.
- `tests/test_package.py`, `tests/consumer` and `tests/host-consumer` establish
  installed/relocated consumers and exact stale/foreign package controls.
- Fixture admission and `tools/check.py`/`tools/verification.py` already distinguish
  semantic failures, timeouts, harness failures and required executed suites.

### Established Patterns
- Portable C17 Core, Python standard-library drivers, strict bounded JSON, explicit
  rights/source identity and independent semantic expectations. No new dependency
  framework is needed.

### Integration Points
- Build-tool/guest recipes and manifests are new; source/Core/consumer changes
  depend on observed compiler output. Preserve prior fixtures and their contracts.
- Existing `build*` ignore rule can contain archives/source/build/prefix outputs;
  confirm containment before writing generated data.
</code_context>

<specifics>
## Specific Ideas

The three Phase 9 specialist reports compare toolchain, guest/API and verification/
rights decisions. Adversarial synthesis: latest GNU releases are candidates until
archive pins and a real build succeed; no broad CPU work may hide toolchain failure.
Reject the researcher's proposed blanket no-fix rule: bounded investigated fixes
are already authorized, while the owner's specific CUA no-retry stop is preserved.
Use no new opcode or audio/foreground novelty requirement merely to enlarge proof.
</specifics>

<deferred>
## Deferred Ideas

Continuing interactive scene/reset/native qualification belongs to Phase 10;
final admission/regression/measurement/audit to Phase 11. KOS/ELF/runtime,
FPU/exceptions/timing, new audio and subsequent milestones remain unselected.
</deferred>
