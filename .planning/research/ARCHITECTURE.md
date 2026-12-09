# Architecture Research

**Researched:** 2026-11-09
**Confidence:** Medium; proposed boundaries await implementation evidence.

## System Overview

Host requests → native instance API → deterministic machine → bounded results.
The machine contains CPU state, address space, event scheduling and devices as
they are implemented. The host supplies content, logical input, externally
injected time and media data; it presents raw output and owns durable writes.
One execution path serves the runner, installed consumers and future adapters.

## Component Responsibilities

| Boundary | Proposed responsibility | Contract to establish |
|----------|-------------------------|-----------------------|
| Instance/profile | Own one machine and selected capabilities | Create/destroy, isolation, exact initialized boot state, versioned behavior |
| Loader | Preflight and copy admitted content | Bounds, alignment, entry/ranges, replacement and refusal postconditions |
| SH-4 | Explicit integer, control-flow, memory and later FPU semantics | Supported subset, delay-slot state, faults; never silently execute an unknown opcode |
| Scheduler/devices | Order guest events on defined time | Budget, atomicity/overshoot, interrupts/DMA; retired instructions are not hardware cycles |
| Input/output | Sample logical device state and expose raw output | Identity/topology, analog ranges, sampling, ownership, output validity/capacity |
| Media/persistence | Model guest device behavior and copied bytes | Request/completion, identity, reset/eject/swap and import/export; host durability stays separate |
| Runner/package | Consume only the public contract | Semantic status, bounded failure, install/relocation identity and evidence |

For the diagnostic candidate, expose only implemented capabilities. An instruction
retirement budget is a possible initial work unit; its relationship to clock time
must remain undeclared. Record any pending delayed branch if execution can stop
between branch and slot, or define/test an explicit atomic overshoot rule.
Do not freeze a general media or A/V API to make an empty interface look complete.

## LibFuturo Fit: Early Assessment

The current local header and shared contract were read independently. Their
identity and public-reproducibility limit are recorded in [SOURCES.md](SOURCES.md).

| Dreamblast need | Current observed contract | Consequence/proposal |
|----------------|---------------------------|----------------------|
| Instance isolation, host-owned spans and bounded execution | Corresponding concepts exist | Reuse the design lesson; adoption still needs actual consumer proof |
| Named Dreamcast behavior | No Dreamcast dispatcher/profile | Cannot claim an existing supported route |
| Analog pads and Maple topology | `lf_input` is a button mask | General Dreamcast input cannot map without losing information |
| Disc sectors, completion, eject/swap | Load accepts one contiguous span | A disc is not represented by relabeling that span |
| Fine Dreamcast time | Synthetic steps, frames, NES-specific clock | Do not map Dreamcast ticks to the NES clock; frame-only mapping needs separately defined limits |
| Video/audio cadence and formats | Caller-owned buffers with enumerated formats | Potentially useful, but actual scanout/audio behavior needs consumer measurements |
| Per-VMU storage and future snapshots | Profile-defined media and optional snapshots | Need distinct topology, identities and exact-build recovery evidence |

Recommendation: build a truthful native API and retain this gap map. A narrow
diagnostic adapter could be considered later if it serves a real consumer and
declares its exclusions. A compile-only adapter would prove neither Dreamcast
fit nor a playable route. No LibFuturo changes, dependency or adapter are selected.

## Build Order and Integration

Prefer an authored guest through the public API before broad instruction coverage;
grow the supported profile with semantic diagnostics. Then exercise the same
machine from an independent installed/relocated consumer. Each later playable
slice must join guest execution, input and real device outputs coherently.

CPU FPU/exception details, rendering strategy and clock relationships require
specific evidence before their implementations. See [primary checks](SOURCES.md).
KOS driver interfaces identify useful seams; they do not specify the whole console.
