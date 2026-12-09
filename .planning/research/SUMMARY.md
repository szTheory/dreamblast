# Project Research Summary

**Project:** Dreamblast
**Domain:** Portable Sega Dreamcast emulator
**Researched:** 2026-11-09
**Confidence:** Medium overall; checked source facts are distinguished below.

## Executive Summary

The owner selected the full Dreamcast ambition and portable-C preference, but
explicitly left the first milestone open. The preparation pack's checked cautions
remain supported: CPU semantics need evidence, emulator-generated vectors are
limited oracles, and the currently inspected LibFuturo API has material Dreamcast
gaps. No implementation or fixture qualification has run.

Recommend the native diagnostic foundation described in
[FIRST-MILESTONE.md](FIRST-MILESTONE.md). It gives developers a bounded real guest
and independently consumable core early, with fewer external prerequisites than
homebrew-first or firmware-first. Its principal risk is distance from player
value; a rolling path to input-driven graphics/audio and source-built homebrew
must remain visible. This recommendation is pending owner selection.

## Key Findings

### Recommended Stack

Portable C with an explicit interpreter reference path, CMake/CTest packaging,
authored small diagnostics, and minimal runtime dependencies. C17 is a candidate;
edition and build matrix need implementation evidence. Available local compiler
and build-tool versions are recorded in [STACK.md](STACK.md), not qualified targets.

### Expected Features

The full product needs playable software with coherent CPU, graphics, sound,
input, media/boot and persistence. A first diagnostic can validate execution and
embedding without claiming those capabilities. See [FEATURES.md](FEATURES.md).
Proposed developer differentiation has not been validated with adopters.

### Architecture Approach

One deterministic machine behind a native API; the host owns clocks, files,
presentation and durable writes. Define profiles, bounds, ownership and refusal
postconditions at each real interface. The early
[LibFuturo comparison](ARCHITECTURE.md#libfuturo-fit-early-assessment) finds useful
concepts alongside absent analog, general disc and Dreamcast-specific contracts.
No dependency or adapter is selected.

### Critical Pitfalls

Avoid host-generated diagnostic success, self-derived expected values, assumed
SH-4 host-float equivalence, false hardware-accuracy claims, lossy adapter mappings,
and installed consumers that find the source tree. Require meaningful negative
controls and measure actual CI cost before optimizing it. See
[PITFALLS.md](PITFALLS.md) for prevention and the adversarial scope review.

## Implications for Roadmap

For candidate A: first public guest execution → specified CPU diagnostics →
independent installed embedding/lifecycle → fail-closed verification and closeout.
Each phase delivers an observable extension of the same guest/API journey.
Exact scope, acceptance and exclusions are in [the proposal](FIRST-MILESTONE.md).

Do not populate accepted REQUIREMENTS.md or ROADMAP.md until the owner chooses
the material first-milestone scope. The automatic initialization workflow does
not override that explicit decision boundary. After selection, derive atomic
requirements, map each once, validate coverage and continue autonomous execution.

Later milestones retain the playable goal: input/video/audio, admitted homebrew,
selected media/boot/VMU journeys, then broader accuracy and measured performance.
They require their own scope selection, not automatic execution from this list.

### Research Flags

- Before diagnostic profile/CPU planning: select exact manual sections, applicable
  silicon facts, supported encodings, initialized state and independent expectations.
- Before playable planning: investigate renderer route, event/clock ordering,
  logical analog sampling and AICA behavior against the selected guest.
- Before external fixtures/media: establish component/output rights, source pins,
  recipes, digests, profile prerequisites and independent expected results.
- Before LibFuturo adoption: obtain a reproducible source identity/public contract
  and prove a truthful mapping through an actual consumer. Current local reads
  establish API observations only.

## Confidence Assessment

| Area | Confidence | Practical limit |
|------|------------|-----------------|
| Seed's checked public source claims | High | Bounded reads; no complete hardware audit |
| Current LibFuturo declarations | High for inspected bytes | Local primary source; no upstream URL or runtime qualification |
| Architecture and first route | Medium | Recommendation awaiting selection and implementation |
| Portability/performance | Unmeasured | Tool availability is not a successful build or benchmark |
| Rights/fixtures/compatibility | Unqualified | No external fixture admitted; no guest executed |

## Sources

[SOURCES.md](SOURCES.md) records direct public primary links, immutable repository
pins, exact checked claims, local API hashes and unresolved evidence limits.
No private workspace locator, protected asset, SDK material or copied external
implementation is included in these research artifacts.

---
*Research complete for the first scope recommendation. Ready for roadmap after
owner milestone selection; project initialization remains incomplete.*
