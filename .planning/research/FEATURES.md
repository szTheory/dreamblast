# Feature Research

**Domain:** Dreamcast emulation
**Researched:** 2026-11-09
**Confidence:** Medium; developer benefit is proposed, not user-validated.

## Feature Landscape

The eventual player product requires coherent CPU, graphics, sound, controls,
boot/media and persistence behavior. That is a large system goal. It does not
make every subsystem a requirement of the first diagnostic milestone.

| Capability | User/developer value | Complexity | Initial proposal |
|------------|----------------------|------------|------------------|
| Deterministic bounded guest execution | Reproduce program failures without hidden host timing | High | Diagnostic milestone candidate |
| Public native C API and installed package | Embed and test the core independently | Medium | Diagnostic milestone candidate |
| Honest profiles and supported-operation reporting | Know which programs and paths are meaningful to try | Medium | Required direction; exact profile follows selected scope |
| Input-driven video and audible output | First useful interactive software | Very high | Next selected playable milestone, or larger homebrew-first alternative |
| Disc and firmware boot | Real software loading and drive behavior | Very high | Distinct later qualification, or firmware-first alternative |
| VMU saves and restart | Continue a user's session | High | Qualify per-device identity and host durability when selected |
| Broad compatibility and performance | Play more software at usable speed | Very high | Rolling goal; fixture corpus and measured workloads first |

## Differentiation hypotheses

An inspectable portable core, precise ownership/time/error contracts, semantic
diagnostics and independently consumable packaging could serve emulator and
homebrew developers. No interview or market validation established this demand.
[Flycast](https://github.com/flyinghead/flycast) already demonstrates an active
Dreamcast-emulator ecosystem; Dreamblast must offer concrete value as it grows.

## Feature Dependencies

Bounded authored guest → specified CPU/memory behavior → native embedding proof
→ input/video/audio integration → admitted source-built homebrew → selected
boot/media/VMU journeys → broader accuracy and measured performance. This is a
proposed learning order, not a claim that subsystems can be integrated in isolation.

Analog controls, media replacement, VMU LCD, VMU persistent storage and standalone
VMU execution have separate semantics. They must not be silently bundled under
one vague controller, disc, or save-state checkbox.

## Anti-features and scope traps

| Shortcut | Consequence | Better evidence |
|----------|-------------|-----------------|
| Call a mailbox diagnostic playable Dreamcast support | Users infer 3D/audio/disc compatibility | Name the direct-load profile and publish exclusions |
| Adopt a button-only adapter as general controller support | Lose sticks/triggers and topology | Preserve native logical controls and test a real consumer mapping |
| Import an example repository as a licensed fixture corpus | Embedded assets/binaries may have different rights | Exact source, recipe, terms and digest per admitted artifact |
| Expand automatically into arcade systems | Different firmware, I/O and hardware enter scope | Require a separately selected system profile |

## Sources

[SOURCES.md](SOURCES.md) links the SDK's controller/drive/audio/graphics contracts,
the current emulator landscape, and the limitations of CPU vectors. Feature
priority and milestone order here are recommendations.
