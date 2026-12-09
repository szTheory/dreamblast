# Next Milestone: Verification and Delivery Recommendation

**Research date:** 2026-11-10  
**Scope:** Source-built rights-cleared homebrew journey vs. timed device/scheduler slice  
**Confidence:** MEDIUM (current upstream project pages and primary specifications; exact KOS/toolchain revision and Dreamcast timing contract still need phase-level confirmation)

## Verdict

Recommend the homebrew journey as the next milestone, with a deliberately small first tracer: build an original freestanding SH-4 C guest, load its bounded flat image through the existing direct-load scene profile, and run it through the existing public API and automated native-host seams. Treat the name “homebrew” narrowly here: this proves source-to-guest execution and the host journey, not KallistiOS application/ELF compatibility, firmware boot, retail software, or hardware timing.

Defer the timed device slice to a later milestone. Current `db_run` budgets retired instructions and the scene profile explicitly lists cycles/timing as unsupported. A guest-visible timer interrupt needs selected instruction cycle costs, a bounded event clock, the correct SH-4 variant/divisors, timer registers, and interrupt/exception delivery. Renesas provides a primary TMU and clock reference, but that is more foundational CPU/device work with less immediate adopter value than a source-built guest through an already-qualified scene path. Keep the scheduler as a separate qualification step toward broader Dreamcast accuracy.

If the intended milestone must run an ordinary KOS-linked ELF, stop and re-scope that requirement explicitly: KOS runtime startup, image/segment loading, and assumed device services exceed this minimal tracer.

## Comparison

| Lens | Source-built guest journey | Timed device/scheduler slice |
|---|---|---|
| Adopter value | Demonstrates that original C source can produce an interactive guest on the current native host. Builds on the established input, RGB565, PCM and reset path. | Improves timing foundations but may not change what a user can run or observe without a larger bootable guest. |
| Feasibility | Bounded if the guest is freestanding, uses the supported instruction subset and links to a known RAM span. The current API already loads a contiguous byte image. | Material new CPU/device behavior: cycle accounting, event ordering, TMU and interrupt delivery. No cycles/timing contract exists yet. |
| Verification | Independent literals can check a source-built guest’s progress, input response, pixels and PCM; existing host self-test seams can check actual drawing and callback consumption without sight/listening. | A narrow TMU acceptance can be falsifiable, but it needs a separately derived timing/interrupt oracle and negative controls for wrong cycle cost, divisor, deadline and missing IRQ. |
| Rights/security | Original source and no external art/audio keep content rights simple. Pin the cross-toolchain and exact inputs. Avoid a general untrusted ELF parser in the first tracer. | No new guest media rights, but a new device implementation adds evidence and input/register-state obligations. |
| Performance/delivery | Adds a build-time cross-toolchain step; no new runtime dependency is needed. No KOS toolchain build cost is recorded, so its CI impact is unknown. | Adds CPU/device work to the core and likely expands cycle-related regression coverage. No performance impact has been measured. |

## Minimum first tracer and falsifiable acceptance

1. **Source and build identity:** Keep the guest source original and asset-free. Pin and record the KOS toolchain-builder revision plus exact `sh-elf` GCC/Binutils versions, target flags, linker script, host build prerequisites, and hashes of produced inputs. KOS documents building Binutils, GCC and Newlib for `sh-elf`; its ARM AICA toolchain is optional unless custom sound drivers are compiled. Check current host-platform instructions when selecting the toolchain version.
2. **Constrained load format:** Link one static, non-relocatable image at a declared address within the existing scene RAM/image cap, then produce a flat binary. Require a valid entry point, no unresolved symbols/dynamic relocations, and a documented memory/BSS range. Use the existing `db_load` contract; do not add general ELF loading for this tracer. The ELF ABI’s segment rules show why a future general loader needs more than copying file bytes: `PT_LOAD` distinguishes file size from memory size and requires zero-filled memory tails, among other structural constraints.
3. **Independent guest oracle:** Through a clean public-API instance, run bounded guest work with fixed logical input. Assert guest progress and literal neutral/pressed framebuffer pixels plus the supported PCM sample sequence/count. Expectations must come from source arithmetic and published register/encoding references, never from the emulator’s output. Include wrong-pixel/sample, no-input-response, blank/missing-output, bad fixture identity, unsupported-opcode and timeout controls; each must fail under its own reason.
4. **Automated native journey:** Feed the exact same admitted artifact to installed and relocated consumers and the existing native self-test path. Require the actual responder/drawing path and real Audio Queue callback to report expected, artifact-bound semantics. No captured-window pixels or audible-output claim is required; unavailable observations remain unavailable, not passing evidence.
5. **Exact admission:** Record source revision/hash, toolchain/version/flags, link and flatten commands, image digest/size, profile, load/entry/BSS bounds, independent expected-result derivation and rights for guest source, generated binary, linked runtime objects, and any assets. Keep the no-external-assets invariant. Missing identity, changed source/toolchain/artifact, malformed metadata, out-of-range spans, timeout or harness failure must reject qualification.

The cheapest no-new-toolchain alternative is the existing Python standard-library word-listing encoder. It can continue to test guest semantics, but does not prove C-source compilation or a homebrew developer journey; present it only as a fallback if the build-time toolchain cannot be pinned and reproduced.

## Rights, security, and delivery notes

KallistiOS upstream describes itself as independently developed and publishes a BSD-like KOS License. That license requires attribution in binary distributions, and the repository warns that included components can use other licenses. If the milestone links KOS runtime code, inspect the exact pinned files/objects and their license terms; do not infer generated-binary redistribution permission from the top-level license or a successful build. Do not include firmware, commercial software, protected SDK material, or unreviewed KOS example assets. The owner’s open publication/license decisions remain separate from local test admission.

The first tracer can use the KOS-provided cross-toolchain as a development dependency without linking KOS libraries into the guest. If a future phase accepts caller-supplied ELF, treat it as bounded untrusted input: cap bytes before parsing, use checked arithmetic for headers/tables/segments, enforce machine/type/address/overlap/entry policy, cap memory, reject unsupported relocations, and preserve the current machine atomically on failure. Exact fixture identity is not a substitute for a safe general loader.

The recorded v0.2 canonical check took 5.56 seconds in Release and 9.35 seconds in Debug/sanitizer; these are existing local records, not hosted CI timings. No cross-toolchain build duration or incremental delivery cost is recorded. Measure the first clean and repeated guest build and inspect duplicate setup before adding a recurring CI gate. Keep the current required portable gate and optional native-host gate separate; do not infer hosted qualification from local evidence.

## Research sources

- [KallistiOS upstream README](https://github.com/KallistiOS/KallistiOS/blob/master/README.md) — independent SDK, toolchain components, platform support and license pointers.
- [KallistiOS toolchain builder documentation](https://github.com/KallistiOS/KallistiOS/blob/master/utils/kos-chain/README.md) — `sh-elf` target and toolchain requirements.
- [KallistiOS KOS License](https://github.com/KallistiOS/KallistiOS/blob/master/doc/license/LICENSE.KOS) — source and binary attribution terms; included components may differ.
- [ELF Generic ABI: Program Header](https://refspecs.linuxfoundation.org/elf/gabi4%2B/ch5.pheader.html) — loadable segment semantics and size/alignment fields.
- [Renesas SH7750/SH7750S/SH7750R hardware manual, Rev. 7.02](https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware) — TMU, interrupt sources and clock configuration. This CPU-family manual does not by itself establish the Dreamcast SoC/device timing contract.

## Local evidence reused

- `.planning/PROJECT.md` — current experimental API revision5, two direct-load profiles, scene capabilities and explicit timing/retail limits.
- `src/dreamblast.c`, `include/dreamblast/dreamblast.h` — bounded contiguous `db_load`, retired-instruction `db_run`, copied scene outputs and device controls.
- `.planning/milestones/v0.2-phases/08-scene-qualification-and-closeout/08-VERIFICATION.md` and `08-EVIDENCE.md` — 14 portable suites, independent semantic negatives, actual native drawing/audio seams, exact artifact identity, and recorded local check costs.
- `tests/fixtures/sh4/interactive.json` — precedent for fixture hashes, explicit toolchain status, rights status, profile preconditions and independently derived expectations.
- `.planning/AUTONOMY.md`, `LESSONS.md`, `RETROSPECTIVE.md` — no human visual/listening UAT when useful OS seams exist; keep checks independent, preserve blocked CUA stop, and track delivery waits/build costs separately.
