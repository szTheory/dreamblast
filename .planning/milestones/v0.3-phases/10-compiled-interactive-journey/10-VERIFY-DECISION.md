# Phase 10 Verification, Rights, and Adopter Decision

**Recommendation:** build one new original, freestanding, asset-free C guest for the continuing interactive journey. Preserve Phase 9's reviewed 172-byte tracer and its manifest/image digest as an unchanged feasibility regression. Phase 10 extends the guest journey; it does not reopen that gate.

## Minimum independently falsifiable proof

- **Adopter path:** reproduce the pinned workspace-local toolchain recipe, compile the guest, inspect its map/disassembly and run the resulting flat image through the installed/relocated public SDK. The guest owns the state and framebuffer writes; the host supplies logical input and checks literal, source-derived states.
- **Repeated input:** use at least neutral → pressed → released input across distinct bounded `db_run` calls, with guest progress/workpoints and expected copied pixels checked after each transition. Prove a wrong expected state fails. Hashes/work counts alone are not semantic proof.
- **Reset and isolation:** reset one machine and reproduce its initial input/frame/work trace. Interleave two machines with different inputs; verify each retains its own progress and frame.
- **Refused load:** attempt a representative invalid/out-of-range guest load after a valid session; check machine state and caller-owned output/metadata canaries stay unchanged, then continue the original session successfully. Keep API-contract semantics as the oracle.
- **CPU scope:** prefer compiler output using already-supported behavior. Record an explicit no-new-integer-behavior result if true; for every new required instruction, cite public primary semantics and add independent positive and negative execution controls. Unsupported execution must stop explicitly.
- **Negative paths:** reuse the Phase 9 admission, identity, timeout and harness controls. Add only new semantic/refusal controls needed for this guest; do not clone its complete 12-case matrix.

## Exact artifact, rights, and native-host proof

- Build/admit the Phase 10 guest once and pass that exact image to both the installed SDK consumer and native host path. Bind source and recipe/toolchain identity, linker script/map, flags, image digest/length, profile/load/entry/BSS/work bounds, oracle, and linked-runtime inventory. Confirm zero unresolved symbols and `runtime_objects: []` unless a separately admitted dependency becomes necessary.
- Record provenance and local-use/redistribution status per guest code, build/flatten recipe, toolchain inputs, generated image, and oracle. Use original guest logic and no assets or protected SDK/content. Local verification does not grant redistribution rights.
- Adapt the existing native-host journey to consume the admitted image and the same guest-specific expectations. Prove native responder/event input → Maple guest polling → guest-owned framebuffer → production draw, plus native reset behavior. A headless framebuffer pass alone does not prove host drawing or responder integration.
- Keep existing audio evidence in regression scope because Phase 10 does not change audio. It proves the unchanged audio path only; do not imply the new guest generates or audibly produces sound. Preserve unavailable OS capture/audibility observations as unavailable, not passes; no manual foreground availability is assumed.
- The current host check pins a 484-byte hand-authored scene and fixed workpoints. Treat its size/checkpoints as fixture-specific hidden contracts: feed this guest's admitted size/digest and independently derived checkpoints through a narrow explicit contract, not copied old constants or a generalized guest framework. Keep the Phase 9 172-byte pin separate and unchanged.

## Cost and adversarial review

- Reuse the Phase 9 compiler, flat-image route, strict admission pattern, and public API. Do not add a general ELF loader, runtime, assets, timing model, audio feature, or emulator dependency for this journey.
- Phase 9 reports measurable repeated source-tree I/O in substitution refusal. It is a cheap metadata-first optimization candidate, but does not block Phase 10: do not alter or requalify it now. Record guest build, SDK contract, native check, Release/sanitizer, and workflow wait costs separately; Phase 11 should measure the critical path, assess metadata-first rejection, then decide recurring CI placement.
- Adversarial checks that could change the test/scope: Does input change state only because the guest re-reads Maple on each call? Is the same digest proven inside both consumers? Can reset/isolation/refused-load positives still pass if the guest or native harness silently reuses stale frames? Does an altered oracle fail? If not, the evidence is coupled or stale and the acceptance test needs repair.
- Existing evidence: [Phase 9 rights decision](../09-compiled-c-feasibility-tracer/09-VERIFY-RIGHTS-DECISION.md), [Phase 9 verification](../09-compiled-c-feasibility-tracer/09-VERIFICATION.md), [compiled guest driver](../../../tools/compiled_artifact.py), [native host check](../../../tools/check_host.py), and [Phase 10 HOME criteria](../../ROADMAP.md).
