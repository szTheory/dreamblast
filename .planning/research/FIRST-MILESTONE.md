# First Milestone Selection

**Status:** A selected by the owner on 2026-11-09 ("follow ur recs"). The
diagnostic foundation is authorized through implementation, verification and
closeout. B and C remain alternatives, not selected work. **Prepared:** 2026-11-09.

## The Choice

| Route | First useful outcome | Prerequisites / tradeoff | What it does not establish |
|-------|----------------------|--------------------------|----------------------------|
| **A. Native diagnostic foundation — recommended** | A developer builds a portable core, runs an authored SH-4 guest under bounded execution and verifies its semantic record through both a headless runner and an independent installed consumer | Original small guest, explicit initialized direct-load state, bounded supported CPU subset and native API. Earliest feedback with few external dependencies; player value arrives later. | Graphics, sound, media/firmware boot, complete CPU or game compatibility |
| **B. Source-built homebrew first** | A selected rights-cleared homebrew scene responds to controller input and produces video and sound | Everything needed for its runtime plus selected SH-4, graphics, Maple, AICA and scheduling support, pinned cross-toolchain and asset rights. Larger first milestone with more coupled unknowns. | General retail firmware/disc boot or broad compatibility |
| **C. Firmware-first boot** | A specifically authorized firmware/profile reaches a defined boot milestone with observable output | Authorized firmware access, exact profile, substantially wider CPU/device behavior and boot assertions. Tests a real boot boundary early but has external prerequisites. | General game compatibility or a distributable firmware package |

Selected route A is an engineering sequencing choice. The eventual product
remains a full Dreamcast emulator. The owner may choose B or C if the larger first
deliverable is worth delaying the first independently testable result.

## Proposed Scope for A

The first milestone would deliver a clean build, one named diagnostic profile,
project-authored source/encoding recipe, portable interpreter subset, public C
instance/load/reset/bounded-run/inspection boundary, headless semantic runner,
independent installed/relocated consumer, and one canonical automated check.

Guest cases cover specified integer/control flow, a real delayed branch, signed
and unsigned memory access widths and defined fault/unsupported-operation behavior.
The phase plan chooses the exact supported encodings from the guest and primary
instruction evidence. Unsupported instructions, including unimplemented FPU,
must stop explicitly. A diagnostic mailbox is a test protocol, not Dreamcast
hardware. The profile must document registers/RAM, entry/stack, aliases and every
unimplemented device. No claim of cycle accuracy follows from bounded instruction
execution. Exact console silicon applicability is researched before profile facts
are stated; an initialized diagnostic state must not be called original reset.

Two isolated instances and fresh-process runs must produce independent semantic
evidence. Wrong expected values, missing progress, bounded nontermination, guest
faults, malformed loads and harness failures must fail distinctly. Refused loads
must preserve the active session. Output hashes can supplement semantic checks.

LibFuturo is evaluated now and at closeout. This scope does not select an adapter
or upstream modifications. The implementation must preserve a path to future
analog controls, media completion and raw A/V without pretending they exist yet.

## Proposed Phase Structure for A

This selected scope feeds the formal REQUIREMENTS.md and ROADMAP.md; those
project-owned files now govern phase execution.

| Phase | Deliverable | Observable acceptance |
|-------|-------------|-----------------------|
| 1. First public guest execution | Buildable core and headless runner execute an authored mailbox guest through a minimal public API; record profile and fixture provenance | Actual guest writes the expected record within a declared budget; changed guest/result fails; unsupported operation stops explicitly |
| 2. Specified CPU diagnostic behavior | Extend that journey to the selected integer, delayed-control-flow, access-width and fault cases | Independently derived register/memory results match; budget boundaries preserve correct continuation; faults remain distinguishable |
| 3. Independent embedding and lifecycle | Install/export package, relocate it and use an out-of-tree consumer for load/run/reset and two instances | No source-tree fallback; caller data ownership and session isolation hold; rejected replacement preserves continuation; stale/foreign package controls fail |
| 4. Fail-closed verification and closeout | Canonical check, required fast-CI definition, meaningful controls, measured local throughput/cost and final API/LibFuturo review | Required guests and controls actually run; timeout/no-progress/guest/harness failure classifications differ; evidence states exact build/profile/fixture and unsupported capabilities |

Each phase includes its appropriate builds, tests, review, fixes and bounded
retests. Implementation details can change without reopening this whole choice.
The local route can finish before any external publication decision. A hosted CI
definition may be prepared locally; creating/publishing a remote or authorizing
paid service use is a separate boundary. No hosted result may be claimed without
an actual run.

## Rolling Roadmap Toward the Full Goal

After A, propose (and separately select) an authored input-driven scene with real
raw graphics/audio, then admitted source-built homebrew and a usable host; selected
disc/firmware boot and VMU save/restart journeys; then broader CPU/FPU/MMU/cache,
3D/audio/drive/peripheral correctness and measured performance work. Reorder from
new evidence. Each promotion needs a specific fixture, expected behavior and
adopter outcome. Arcade systems remain separate.

## Decision and Resume

**Owner decision:** A selected. No further scope acknowledgment is required.
License, repository visibility, first publication and release channel can remain
open while local work proceeds. Selecting A does not accept LibFuturo adoption,
protected-content acquisition, physical testing, paid resources or another
milestone's execution.

**Agent next:** Record the selection in PROJECT.md, finish requirements and the
validated initial GSD roadmap, then continue `$gsd-autonomous` within that scope.
Preserve current files and settings. Do not restart research that cannot change
the chosen scope or test design.
