# Adversarial Synthesis: Next Milestone Choice

**Checked:** 2026-11-10  
**Inputs:** `NEXT-CPU-DEVICE.md`, `NEXT-HOMEBREW-ADOPTER.md`, `NEXT-VERIFICATION-DELIVERY.md`  
**Confidence:** MEDIUM; toolchain feasibility and clean-build cost are unproven.

## Verdict

Keep a source-built C guest as the recommended outcome, but make toolchain feasibility the first hard milestone gate. Replace the automatic assembly-only fallback with an explicit stop-and-rescope boundary. The local host has no SH-4 cross-toolchain, Clang has no SH target, and the current host OS is beyond KallistiOS’ documented macOS test range; the upstream builder also describes prerequisites and potentially lengthy builds. The source-build route is therefore a hypothesis, not a ready implementation plan.

Assembly alone cannot satisfy a source-built C homebrew goal: it risks reproducing the v0.2 hand-authored fixture with new packaging. If the gate fails, retain its evidence and ask the owner to choose a different milestone. Timing/device work is a fair alternative, but it must not start automatically under the failed homebrew selection.

## First gate and milestone boundary

Make Phase 9 a bounded feasibility tracer before the interactive guest work:

1. Identify one reproducible `sh-elf` toolchain route with exact source/revision, GCC/Binutils versions, host prerequisites and license/provenance. Do not assume a prebuilt binary is trustworthy or redistributable.
2. Build one original, freestanding C function with a bounded loop/branch and a guest-visible input-dependent RGB565 write. Flatten a static image within the existing 64 KiB cap; record the link map, entry/memory range, unresolved symbols, toolchain output and artifact digest.
3. Disassemble the output and show that the tested path comes from compiled C. It need not introduce a new SH-4 opcode: requiring an opcode absent from the current fixture would quietly expand the scope into CPU implementation. Require every emitted/executed opcode to be supported and reject unsupported output explicitly. Do not embed or wrap the old hand-listed machine words.
4. Run that exact artifact through the installed/relocated public API consumer with independent neutral/pressed pixel expectations, bounded guest progress, and wrong-result, missing-output, bad-identity, unsupported-opcode and timeout controls.

**Pass:** proceed with the source-built guest journey under that exact toolchain and format. **Fail:** stop before broader guest/device work; report the concrete platform, build, licensing or opcode blocker and return for milestone rescope. Do not make assembly the silent substitute. A KOS-linked ELF/runtime requirement is also a separate scope change, not a gate fix.

## Keep the verification surface proportional

The first tracer needs the new source-to-binary and installed-API proof. It does not need new audio behavior, a general ELF loader, or a second foreground/native-host qualification if those seams remain unchanged. Reuse the recorded v0.2 native drawing and Audio Queue callback evidence as regression baseline; recheck only affected seams if guest delivery changes host code. Preserve the existing stop against retrying the stalled CUA service. The new guest can use the already-tested RGB565 path; keep PCM as existing regression evidence rather than a new tracer requirement.

Do not impose a novel-instruction criterion just to make the C demonstration look more substantial. Require traceable compiled C control/data flow, actual execution of its compiler output, and independent semantics. The intended proof is source compilation and use of the existing Core API, not expansion of the guest ISA.

Measure the clean and repeated toolchain/build path at the gate before deciding whether it belongs in recurring CI. Do not estimate its cost from the existing 5.56/9.35-second portable checks, add speculative caches, or infer hosted timing. No toolchain build duration has been recorded.

## Timing-first comparison

Timing-first has stronger long-term accuracy value but also lacks a verified common timebase. A useful guest-visible TMU event requires an identified SH-4 variant and divisors, selected instruction costs, timer behavior, interrupt/exception delivery and an independent timing oracle. Renesas’ CPU-family manual is useful primary input but does not alone establish the Dreamcast CPU-to-PVR/AICA schedule. A retired-instruction-to-cycles conversion would be an unsupported shortcut. If the owner later selects timing, first scope a single sourced guest-visible event with explicit limits; do not advertise a general scheduler.

The homebrew gate is more falsifiable and can reuse the established scene/API path, but it earns that advantage only if a real C compiler route works. That is why it is the recommendation with a hard first-phase gate, not an unconditional promise.

## Source evidence reused

- [`NEXT-HOMEBREW-ADOPTER.md`](NEXT-HOMEBREW-ADOPTER.md) — local toolchain absence, host-version gap, KOS example/runtime mismatch and proposed C tracer.
- [`NEXT-CPU-DEVICE.md`](NEXT-CPU-DEVICE.md) — present timing-unit separation and the scheduler’s missing common clock contract.
- [`NEXT-VERIFICATION-DELIVERY.md`](NEXT-VERIFICATION-DELIVERY.md) — current public API, exact-image controls, rights boundary and measured existing check costs.
- [KallistiOS toolchain-builder documentation](https://github.com/KallistiOS/KallistiOS/blob/38aeee7e9b4e9ad764c4f82a287edee8d228b355/utils/kos-chain/README.md) — `sh-elf` components, host prerequisites and documented platform support.
