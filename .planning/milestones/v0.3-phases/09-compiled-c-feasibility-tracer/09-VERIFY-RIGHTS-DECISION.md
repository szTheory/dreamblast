# Phase 9 Verification and Rights Decision

**Scope:** BUILD-01, BUILD-02, TRAC-01, TRAC-02  
**Decision:** One compiled guest artifact, exercised by the existing installed/relocated package journey; stop at the toolchain/compiled-C feasibility gate if admission fails.

## Phase boundary

Phase 9 proves an original freestanding C source compiles into executed SH-4 control/data flow and produces independently expected input-dependent pixels through installed and relocated consumers. It does not qualify KOS, ELF loading, broad ABI/runtime behavior, timing, new audio, or the native foreground host. Assembly may initialize the guest, but it cannot replace compiled C. The toolchain must build in a declared workspace-local location with stated prerequisites and predeclared time/disk bounds; do not modify system toolchains or install system-wide.

The local machine has no SH-4 toolchain, and upstream KOS documentation does not list the current macOS version among its tested hosts. Therefore the first deliverable is feasibility evidence, not an assumed successful guest. Pass only after a reproducible toolchain build and actual compiled-C execution. If the route exceeds the predeclared resource bounds, needs broad CPU/runtime/device work, or cannot satisfy rights admission, preserve the failed evidence and stop for owner rescoping. Do not silently fall back to assembly, a prebuilt binary of unknown provenance, or a timing slice.

## Exact guest admission

Bind one source-to-image chain: original guest C and any minimal startup assembly; toolchain source/revision and host prerequisite versions; GCC, Binutils and target flags; linker script/map and flatten command; compiler/linker/runtime object identities; flat image bytes and digest; profile, load, entry, RAM/BSS bounds; and independent expected-result derivation. Keep the image within the existing 64 KiB scene cap. Require static output, a valid in-profile entry, no unresolved symbols or dynamic relocations, and inspect every linked helper/runtime object. Any linked `libgcc`, Newlib, KOS or other runtime must have its exact source/version, object contribution and license recorded; if none is linked, record that explicitly. Do not include KOS startup or libraries in this phase.

Treat all admitted input and metadata as bounded data. Cap source, lock/manifest and flat-image bytes before decoding, hashing or parsing; reject non-regular files, duplicate/ambiguous metadata, extra JSON data, invalid UTF-8, oversized images, out-of-range memory spans, stale digests and unsupported schemas. Use a narrowly defined manifest format and checked arithmetic. The consumer loads only the exact admitted flat image through the existing bounded `db_load` API; this phase does not parse arbitrary ELF or expose a general file loader.

Rights status is per item, not inherited from a toolchain’s top-level license. The guest, startup, build/flatten scripts, toolchain source/archives, any linked runtime objects, generated flat image, and independent expectation data each need provenance plus local-use and redistribution status. Use original guest logic and no artwork, font, waveform, firmware, retail software or protected SDK material. Local test admission does not authorize public redistribution; retain the current owner-held publication/license boundary.

## Verification placement and independent controls

Extend the existing canonical installed-package test path so one independently built consumer runs the **same exact compiled image** after a clean install and after relocation with the original prefix hidden. Keep the present lifecycle/identity checks in that package journey; do not add a parallel install matrix or replay the compiled guest once in-tree and again through a second package harness. The current generic `tests/test_package.py` covers installation, relocation, stale metadata and foreign archives but its guest is the diagnostic mailbox; the current scene consumer in `tools/check_host.py` uses the 484-byte hand-authored scene image and is coupled to optional native-host qualification. Phase 9 must change the package consumer input/expectation to the compiled tracer rather than mistaking either existing guest for this requirement.

The compiled guest’s expected pixels must be literal/source-derived and independent of emulator output. Require a bounded positive path with neutral and changed input, progress/work bounds, output validity and exact image identity. Use a compact set of real controls, each with a distinct failure reason:

| Control | Boundary exercised | Expected refusal |
|---|---|---|
| Wrong expected pixel | The compiled image’s semantic oracle | Test fails for semantic mismatch; it cannot pass from image hash alone. |
| Missing image or missing fresh frame | Package input or guest output | Report missing artifact/output distinctly from a wrong pixel. |
| Changed image digest or foreign identity | Admission/package identity | Refuse before reporting a successful guest run. Reuse the existing stale/foreign SDK controls for Core identity; add only the guest-artifact identity check. |
| Unsupported opcode on an executed path | Core guest execution | Stop explicitly as unsupported; do not classify it as a timeout or expected output. |
| Timeout/harness failure | Existing child-process/check harness | Reuse `test_harness.py` / `test_host_check.py` controls and the canonical check’s fail-closed status; do not clone generic process-timeout tests. |

Run the required canonical Release and sanitizer profiles once each. Reuse existing package lifecycle, Core refusal, bounded input, harness-failure and evidence-inventory guards. Add a focused admission/guest case to the existing required suite only where the compiled artifact creates a new boundary; do not duplicate the full v0.2 native/scene negative-control matrix. The v0.2 AppKit draw and Audio Queue callback evidence remains the regression baseline. Phase 9 changes no native host or audio seam, so no foreground rerun, CUA call, capture request, listening observation or new audio callback requirement is warranted. Phase 10 owns fresh native-host evidence for affected seams.

## Cost and gate record

Before a substantial toolchain build, the Phase 9 plan must state the exact allowed workspace path, host prerequisites, process time bound and disk/output bound using measured available capacity and the pinned build recipe. Do not invent durations from the prior 5.56/9.35-second Core checks or impose an ungrounded universal limit. Record clean toolchain build, clean guest build, no-op/repeated guest build and canonical Release/sanitizer check costs as separate measurements. Use those measurements to decide whether toolchain bootstrap belongs in every canonical check; keep one build per check and remove only measured duplicate work. No toolchain build cost is known yet.

## Evidence reviewed

- `.planning/REQUIREMENTS.md` and `.planning/ROADMAP.md`: Phase 9 gate, selected acceptance and explicit exclusions.
- `tests/test_package.py`: current independent install/relocation flow and stale/foreign package controls; currently exercises the diagnostic mailbox guest.
- `tools/check_host.py` and `tests/host-consumer/scene_contract.c`: existing scene replay consumer, exact 484-byte fixture admission, installed/relocated scene coverage and optional native-host driver.
- `tests/required-suites.json`, `CMakeLists.txt`, `tests/test_harness.py`, `tests/test_scene_qualification.py`: canonical suite inventory, timeout/harness controls, and existing semantic/record false-green guards.
- `.planning/research/NEXT-ADVERSARIAL.md` and `.planning/research/NEXT-HOMEBREW-ADOPTER.md`: hard feasibility stop, local toolchain absence, no assembly substitute, no new audio/foreground obligation.
