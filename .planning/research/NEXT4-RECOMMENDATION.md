# Next milestone recommendation (v0.4): Timed Interrupts

**Date:** 2026-11-23. **State:** proposal; owner scope selection pending.
Specialist findings: [CPU/device](NEXT4-CPU-DEVICE.md), [boot/media/rights](NEXT4-BOOT-MEDIA.md),
[adopter/graphics](NEXT4-ADOPTER-GRAPHICS.md), [verification/delivery](NEXT4-VERIFICATION-DELIVERY.md).
Each agent fetched primary sources itself; KOS/GitHub facts came through a
summarizing fetcher and must be re-confirmed at phase planning.

## Convergence

- Three of four lenses independently name the same prerequisite: SH-4 system
  state, exception/interrupt entry and a timer. KOS hello, a realistic PVR path
  and ARM7 audio are all hard-blocked on it; a disc/boot loader does not change
  what the guest can do.
- The smallest sourced slice is TMU0 underflow interrupt (SR/SSR/SPC/SGR/VBR,
  RTE, IPRA, INTEVT 0x400 at VBR+0x600) with no Holly/ASIC. Holly vblank is
  deferred: addresses are sourced, ISTNRM bit meanings and SPG programming are not.
- Independent oracle is the weak point. TMU/INTC literals are author-derived from
  the SH7750 manual (cited per literal, written before implementation, with
  negative controls). SingleStepTests/sh4 (MIT data, Reicast-generated, no
  exceptions/timing/MMU) is the only third-party corpus, so it cannot cover this.

## Adversarial findings applied

| Challenge | Result |
|---|---|
| "1 instruction = 1 Iclk" bakes an invented clock into the API | Name it a declared synthetic *profile time model*, never Dreamcast timing; keep instruction budget, snapshot and sample units separate; no API freeze. |
| Author-derived oracle shares the author's reading | Cite manual section per literal, write literals first, require wrong-divisor/masked/BL/IMASK/UNF-not-cleared/delay-slot/budget-split controls. Record this independence limit in the evidence. |
| Interrupt tracer could balloon into a scheduler | Bound to TMU0, one IRQ line, boundary-only delivery; ASIC, SPG, TMU1/2, FPU, MMU, cache excluded. Stop and rescope if >~1,200 C lines. |
| A tracer proves nothing for adopters | Include a compiled-C guest whose animation/input loop is paced by the interrupt through the SDK and native host, as v0.3 did. |
| Vector corpus is cheap breadth | Valuable but rights unresolved (GPL-lineage generator, license open), needs a flat-address profile and FPU for 58/233 files. Keep as optional later lane, fetched by pinned hash, not committed. |
| ELF loader looks small | True, but it adds no new guest behavior; defer until KOS linking is a real goal. |

## Recommended scope: v0.4 Timed Interrupts (3 phases, v0.3 scale)

1. **Phase 12 — System state and exception entry tracer.** SR/SSR/SPC/SGR/VBR,
   LDC/STC, RTE, TRAPA and BL/RB/IMASK semantics through an original guest and
   installed consumer; cited literals; explicit rejection controls.
2. **Phase 13 — TMU0 timer interrupt.** TSTR/TCOR/TCNT/TCR, IPRA level, interrupt
   entry at instruction boundaries, synthetic time model, budget-split continuation
   and reset/isolation; negative controls listed above.
3. **Phase 14 — Compiled paced journey and closeout.** Compiled-C guest paced by
   the timer through SDK/native host, exact-artifact qualification, plus the
   portable/local-toolchain split of `required-suites.json` that the hosted job needs.

Excluded: FPU, MMU/cache, Holly/ASIC/vblank, AICA/ARM7, KOS runtime, ELF/disc/BIOS,
API freeze, LibFuturo adapter, publication. Exit gates stay unqualified claims:
no retail timing, no KOS hello.

## Alternatives

| Scope | Value | Cost / limit |
|---|---|---|
| **Timed Interrupts (recommended)** | Unblocks KOS, PVR and audio paths; adopter-visible paced loop | Author-derived oracle; synthetic clock |
| CPU oracle lane first (vectors + integer, then TMU tracer) | Third-party breadth for integer/delay-slot | No adopter journey; rights and FPU-tolerance decisions; defers timing a phase |
| ELF loader + homebrew-image profile | Small, KOS-link-ready | No new guest capability; synthetic disc says nothing about real boot |
