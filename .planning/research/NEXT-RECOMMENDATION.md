# Next milestone recommendation: Compiled Homebrew

**Date:** 2026-11-10  
**State:** Owner selected recommendation 1 on 2026-11-10: v0.3 Compiled Homebrew.
Requirements and roadmap validation precede the requested autonomous execution.

## Recommended outcome

Select **v0.3 Compiled Homebrew**: build an original, asset-free freestanding C
guest for SH-4, then run its compiler-produced input-dependent scene through the
existing direct-load profile, installed/relocated C SDK and native host. Keep
portable C17 in the Core. Use minimal assembly only for startup where necessary;
compiled C must own the tested control/data flow. No KOS runtime, general ELF
loader, firmware/disc boot or cycle-accuracy claim is included.

This is a source-to-execution compatibility step beyond the current hand-listed
instruction fixture. A rewritten assembly fixture, C array of old opcodes or
successful toolchain build alone does not satisfy it.

## Independent decision fan-out

| Question / lenses | Saved finding | Result |
|---|---|---|
| CPU/device, graphics, input/audio prerequisites and timing alternative | [CPU/device comparison](NEXT-CPU-DEVICE.md) | Existing scene devices offer a bounded target; a common device clock and interrupt path remain unqualified. |
| Adopter value, native API/host, source build and dependency feasibility | [Homebrew/adopter comparison](NEXT-HOMEBREW-ADOPTER.md) | Original C has useful developer value; no local SH-4 toolchain was found. KOS hello needs unsupported runtime/startup services. |
| Security/rights, independent verification, performance and delivery | [Verification/delivery comparison](NEXT-VERIFICATION-DELIVERY.md) | Use bounded flat images, original source, artifact-level admission and independent semantic negatives. Toolchain cost is unknown. |
| Adversarial synthesis | [Adversarial findings](NEXT-ADVERSARIAL.md) | Make the toolchain tracer a hard first gate. Remove automatic assembly fallback and novel-opcode/audio/foreground requirements. |

The four reports contain direct primary-source links and distinguish observations
from recommendations and unknowns. These specialist findings are research, not
independent implementation verification. The final adversarial decisions above
supersede the earlier assembly fallback, novel-opcode requirement and mandatory
new PCM/foreground checks proposed in individual reports.

## Proposed delivery shape

1. **Phase 9 — Compiled C feasibility tracer.** Qualify a pinned SH-4 build-tool
   route with provenance, prerequisites and measured cost. Build one original C
   loop/branch with input-dependent pixel semantics, retain link/disassembly and
   unresolved-symbol evidence, flatten within the existing 64 KiB cap, and execute
   it through an installed consumer with literal independent expectations and
   meaningful rejection controls. Keep all setup local to the workspace; no system
   installation, paid service, new Core runtime dependency or publication is
   implied. Choose concrete resource bounds before a substantial build. If the
   platform, toolchain, rights or required CPU/runtime behavior makes this route
   materially larger, stop and return for scope selection; do not substitute
   assembly or start timing work automatically.
2. **Phase 10 — Compiled interactive journey.** Complete a small original C scene
   with guest-polled input, visible state changes, bounded continuation and reset
   through the same public SDK/host. Implement only narrowly justified integer
   CPU support required by the admitted guest, with sourced semantics; broad
   runtime, FPU, exception or device expansion requires rescoping. No new opcode
   is required merely to demonstrate novelty. Preserve existing audio regression
   behavior without adding audio features to this milestone.
3. **Phase 11 — Qualification and local closeout.** Bind source/toolchain/recipe,
   raw image and installed/relocated consumer results to the exact artifact.
   Exercise positive semantics and wrong-result/missing-output/identity/unsupported
   instruction/timeout controls at useful seams. Recheck changed host behavior
   through available automated seams; unchanged v0.2 evidence remains a baseline,
   never fresh qualification of the new guest. Measure clean/repeated guest builds
   and canonical checks before deciding recurring CI placement. Complete required
   reviews, audit, local archive and cleanup under the selected scope.

The roadmap and atomic requirements are not created until scope is selected.
The phase list is provisional and must pass the installed roadmap validation.

## Alternatives and consequences

| Scope | Advantage | Material cost / limit |
|---|---|---|
| **Compiled Homebrew — recommended** | First original C-to-SH-4-to-SDK/host journey using qualified scene seams. | Missing cross-toolchain; build cost and emitted ISA remain unproven. First gate may require a scope decision. |
| **One timed guest-visible device event** | Direct progress toward hardware scheduling and interrupt foundations. | Requires a sourced time unit, selected timing behavior, device/exception support and independent timing expectations; does not itself add a source-built guest journey. |
| **KOS-linked example compatibility** | Stronger established-SDK compatibility value. | Startup, runtime, ELF/section semantics and device services exceed the bounded scene route. Do not select as a fixture swap. |

## Acceptance and authority boundaries

Require compiled C execution and independent semantic guest progress; reproducible
source/build/image admission; bounded untrusted metadata and load spans; fresh
installed/relocated API evidence; appropriate native integration evidence for
affected behavior; canonical Release/sanitizer regressions and independent review.
Missing or unavailable observations never become passes. Keep instructions,
samples and host time separate. Source-built guest support does not imply general
C/KOS/software compatibility, retail timing, physical display pixels or audibility.

Original source and no external assets minimize content review. Record exact
compiler/linker/runtime inclusion and local-use/redistribution status; project
license, visibility, publication, protected/owner-held content, physical tests,
hosted spending, sibling edits and stalled computer-use retry stops stay intact.

## Delivery observation

Research used three independent specialist handoffs and one targeted adversarial
follow-up. Research waiting took minutes, while no build ran; no precise total
elapsed cost is claimed. The useful uncertainty is now the toolchain tracer, not
another broad research cycle. Reuse these reports for roadmap/phase discussion.

**Next actor:** orchestrator creates and validates requirements/roadmap, then
continues the requested autonomous lifecycle within the selected scope and
existing authority boundaries. No repeated scope acknowledgment is needed.
