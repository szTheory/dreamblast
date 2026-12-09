# Phase 7 SDK Consumer and Host Verification Recommendation

**Checked:** 2026-11-10
**Scope:** Phase 7 native scene host and installed SDK evidence.
**Baseline:** Retained source-bound evidence shows all 12 canonical suites pass in Release and isolated Debug ASan/UBSan. Phase 7 selects a local macOS host with system frameworks; the normal C17 core stays portable. This note does not rerun checks or authorize hosted CI.

## Recommendation

Extend the existing package journey into a **fresh relocated scene consumer that builds and runs the native host against the installed package alone**. Use a separate, opt-in macOS host project: install the core to a temporary prefix, relocate it, hide the original, copy the host project to a temporary consumer tree, and build against only the relocated `Dreamblast::Core` package and private Apple frameworks. Stage and verify the exact Phase 6 guest/manifest. Keep its source, 484-byte binary, expected values, digest, and local-only rights pins unchanged.

Give the host evidence a separate identity record: core build ID, relocated archive digest, host source/CMake digests, host compiler/configuration, host executable or app-bundle digest, and fixture digest. Do not fold UI-only source into core build identity. `tools/measure.py` already hashes files recursively under `tools/`, so `tools/macos/` host sources are covered by verification-source hashes. Root `CMakeLists.txt` is included in the core ID; keeping Objective-C/framework setup in a separate host CMake project avoids adding host dependencies to the exported core target and avoids needless root-build changes.

The bounded native self-test should cover four seams:

- **Installed API:** Compile a copied consumer against the relocated package; assert API revision 5, check the scene profile and use public input/framebuffer/audio calls with Phase 6 literal expectations. Verify imported header/archive paths are under the selected prefix and that the exported core target has no host framework dependencies.
- **Responder to guest:** Create the AppKit window and post synthesized key-down/up events through the normal application queue. Run the staged guest at existing neutral and A-pressed workpoints; verify the guest-produced tile and reset/close behavior. Do not call an input helper directly and label it AppKit evidence.
- **Production draw path:** Render the guest snapshot through the same canvas draw method used by the window into a bounded bitmap context; compare tile and background pixels with independent expected colors. This verifies drawing, not actual-window capture.
- **Audio Queue:** Feed guest PCM through the preallocated ring, start a real output queue, and wait with a deadline for system callbacks. Record frames copied, underrun-to-silence frames, enqueue failures and shutdown. Do not invoke the callback directly as the only test; it bypasses queue scheduling. Keep callback code allocation-, lock-, log- and machine-call-free.

Apple documents that `NSApplication` dispatches keyboard events to the matching window/responder hierarchy, so post synthetic events through its queue rather than calling `NSWindow.sendEvent` or a key handler directly. Apple's Audio Queue output callback is called when a buffer is available for reuse after the system acquired its contents; Apple cautions that this does not establish the sound was played. Therefore report buffer callback consumption, not audible playback. CMake 3.26 supports Objective-C, framework linking and `MACOSX_BUNDLE`; keep these in the host project. [Apple event dispatch](https://developer.apple.com/documentation/appkit/nsapplication/sendevent%3A), [Audio Queue callback](https://developer.apple.com/documentation/audiotoolbox/audioqueueoutputcallback), [CMake Objective-C](https://cmake.org/cmake/help/latest/command/enable_language.html), [CMake framework linking](https://cmake.org/cmake/help/latest/command/target_link_libraries.html), [CMake app bundle](https://cmake.org/cmake/help/latest/prop_tgt/MACOSX_BUNDLE.html).

## Options

| Option | Pros | Cons / gaps | Recommendation |
|---|---|---|---|
| Extend only the current C package consumer | Cheap; preserves install, relocation and identity controls. | Current `tests/consumer/main.c` covers diagnostic lifecycle, not revision-5 scene or AppKit consumption. | Retain for SDK lifecycle and stale/foreign controls; add scene checks. |
| Build host in-tree against `dreamblast_core` | Convenient for development. | Source/build fallback can mask broken package exports; does not satisfy `PKG-02`. | Development only. |
| Copy a standalone host consumer and build against relocated package | Proves package export, host linkage and framework boundary together. | Needs staging and labeled configure/build/runtime failures. | **Recommended.** |
| Responder/draw seam + real queue callback self-test | Bounded automated evidence without capture permissions or listener judgment. | Draw-path evidence is not screenshot evidence; callback reuse is not proof of audible output. | **Phase 7 minimum.** |
| Actual window capture and optional audio loopback | Stronger OS presentation evidence. | Depends on desktop/capture/loopback availability; still cannot prove subjective sound quality. | Phase 8; report availability separately. |
| Routine human UAT | Can assess subjective usability/audibility. | Not repeatable and unnecessary for current criteria. | No Phase 7 gate. Ask only if a later claim needs human observation. |

## Existing controls and footguns

`tests/test_package.py` already removes Dreamblast-related environment variables, disables CMake package/root registries, checks that imported paths belong to the chosen prefix, relocates the install, hides the original, rejects stale package metadata at configure time, and proves a foreign archive fails at runtime with the exact identity error. Preserve these controls. Extend the consumer to the scene API and make the host compare `db_build_identity()` with the package-provided expected ID before claiming success. An unrelated compile/link failure must not count as a successful negative control.

- **Fallback:** Copy consumer/host sources out of the source tree, point `Dreamblast_DIR` to the relocated package, validate imported paths and keep the original prefix hidden.
- **Fixture drift:** Re-encode and verify existing guest bytes against the pinned manifest, then use its literal input/pixel/PCM expectations. The guest is locally authorized and redistribution is pending; stage it only in bounded local/temp state.
- **Fake host evidence:** Require actual AppKit event dispatch, the production draw method, and a real Audio Queue callback. Check key-up/no-key, tile/background values, known non-silent samples, underrun silence and orderly close; counters alone can hide silence or stale output.
- **Identity confusion:** Keep host artifact/source identity separate from the core build ID while retaining host sources in recursive verification hashes.
- **Scope creep:** Window capture, loopback, a broad negative-control matrix and hosted macOS CI belong to Phase 8. Keep Phase 7's host check opt-in and measured; do not change the 12-suite portable canonical gate for host-only coverage.

## Phase 7 verification path

1. Verify and stage the immutable Phase 6 guest, manifest and rights record.
2. Install and relocate the core; hide the old prefix; build a copied host consumer against only the relocated package and Apple frameworks.
3. Run a bounded local self-test for revision/profile/identity, neutral and pressed AppKit input through guest-visible output, production drawing, guest PCM through a real Audio Queue callback, reset/close and queue shutdown.
4. Retain exact stale-metadata and foreign-archive failure controls; record timeout or host initialization/build/runtime failure as failure. Emit separate core, host and fixture identities.

This proves installed SDK use and local AppKit/Audio Queue seams. It does not prove hardware accuracy, pixels in an actual-window capture, sound reaching a system mix/device, or human perception.
