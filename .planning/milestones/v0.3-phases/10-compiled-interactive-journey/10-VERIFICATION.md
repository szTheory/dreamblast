---
phase: 10-compiled-interactive-journey
verified: 2026-11-11T02:16:50Z
status: passed
score: 4/4 must-haves verified
behavior_unverified: 0
overrides_applied: 0
decision_coverage:
  honored: 7
  total: 7
  not_honored: []
covered_files:
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-01-PLAN.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-01-SUMMARY.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-02-PLAN.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-02-SUMMARY.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-ARCHIVE-EVIDENCE.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-CONTEXT.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-GUEST-DECISION.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-HOST-DECISION.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-NATIVE-REVIEW.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-REVIEW.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-SDK-REVIEW.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-SECURITY.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-UI-REVIEW.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-UI-SPEC.md"
  - ".planning/milestones/v0.3-phases/10-compiled-interactive-journey/10-VALIDATION.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-EVIDENCE.md"
  - "CMakeLists.txt"
  - "build-phase10/archive-link.json"
  - "build-phase10/guest/guest.bin"
  - "build-phase10/guest/guest.dis"
  - "build-phase10/guest/manifest.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/native-missing-output.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/native-positive.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/native-suppress-input.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/native-wrong-pixel.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/production_background_smoke.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/report.json"
  - "build-phase10/native/runs/c90f0503ef784609b30088214bda5a44/native-missing-output.json"
  - "build-phase10/native/runs/c90f0503ef784609b30088214bda5a44/native-positive.json"
  - "build-phase10/native/runs/c90f0503ef784609b30088214bda5a44/native-suppress-input.json"
  - "build-phase10/native/runs/c90f0503ef784609b30088214bda5a44/native-wrong-pixel.json"
  - "build-phase10/native/runs/c90f0503ef784609b30088214bda5a44/production_background_smoke.json"
  - "build-phase10/native/runs/c90f0503ef784609b30088214bda5a44/report.json"
  - "build-phase11/qualification.json"
  - "build-phase9-core/evidence/check.json"
  - "build-phase9-core/evidence/compiled-controls.json"
  - "build-phase9-core/evidence/ctest.xml"
  - "build-phase9-core/evidence/interactive-controls.json"
  - "build-phase9-core/host-check/runs/075de7dbfb484ed4855eb611fdf9e29d/installed-native-result.json"
  - "build-phase9-core/host-check/runs/075de7dbfb484ed4855eb611fdf9e29d/report.json"
  - "build-phase9-core/host-check/runs/075de7dbfb484ed4855eb611fdf9e29d/scene-qualification.json"
  - "build-phase9-core/host-check/runs/bad572691c774877b2c17125f497f5d8/report.json"
  - "build-phase9-core/host-check/runs/bad572691c774877b2c17125f497f5d8/scene-qualification.json"
  - "build-phase9-sanitized/evidence/check.json"
  - "build-phase9-sanitized/evidence/compiled-controls.json"
  - "build-phase9-sanitized/evidence/ctest.xml"
  - "build-phase9-sanitized/evidence/interactive-controls.json"
  - "docs/compiled-guest.md"
  - "src/dreamblast.c"
  - "tests/consumer/CMakeLists.txt"
  - "tests/consumer/interactive.c"
  - "tests/fixtures/sh4/compiled_interactive.c"
  - "tests/fixtures/sh4/compiled_interactive.json"
  - "tests/required-suites.json"
  - "tests/test_compiled_cpu.c"
  - "tests/test_host_check.py"
  - "tests/test_interactive_guest.py"
  - "tests/test_interactive_host.py"
  - "tests/test_package.py"
  - "tools/check.py"
  - "tools/check_host.py"
  - "tools/check_interactive_host.py"
  - "tools/compiled_artifact.py"
  - "tools/interactive_guest.py"
  - "tools/macos/CMakeLists.txt"
  - "tools/macos/SceneHost.h"
  - "tools/macos/SceneHost.m"
  - "tools/macos/interactive_selftest.m"
covered_digest: "v4:sha256:2dfc3c319a0221478e064e4f2fc019ec353911c4018c0f4af42867c47847a2a6"
---

# Phase 10: Compiled Interactive Journey Verification Report

**Phase Goal:** A developer can run an original compiled interactive C scene through the same public SDK and native host with predictable bounded execution and lifecycle behavior.
**Verified:** 2026-11-11T02:16:50Z
**Status:** passed
**Re-verification:** No — initial verification

## User Flow Coverage

Roadmap user story: “As a homebrew developer, I want to run my compiled C scene through the SDK and native host, so that I can observe predictable interaction and restart behavior.” The explicit user story validates in MVP mode.

| Step | Expected | Evidence | Status |
|---|---|---|---|
| Build and run the scene through the SDK | Original asset-free C produces a bounded, continuing guest scene through installed and relocated public SDK consumers | `tests/fixtures/sh4/compiled_interactive.c`; `build-phase10/guest/manifest.json`; current Release and sanitizer `interactive-controls.json` | ✓ VERIFIED |
| Press and release A through the native host | Queued Space down/up causes fresh matching guest polls and red then green guest pixels | Current native `native-positive.json`: polls 1/2/3, literal raw/provider/draw samples, exact image identity | ✓ VERIFIED |
| Reset the guest | Reset returns to the neutral first poll and matching retired-work checkpoint | SDK lifecycle reports and native reset replay: poll 1, 1173 retired instructions | ✓ VERIFIED |
| Observe predictable interaction and restart behavior | The same admitted image behaves consistently through SDK and AppKit paths, within explicit bounds | Exact 216-byte image and current source maps are bound to both consumers and native run; strict changed-seam controls pass | ✓ VERIFIED |

## Goal Achievement

| # | Truth | Status | Evidence |
|---|---|---|---|
| 1 | Original compiled C polls guest input and changes guest-owned pixels across repeated bounded calls. | ✓ VERIFIED | The guest source polls Maple on each loop, writes the 16×16 tile and only then publishes completion. The independent consumer checks a newer completed poll plus every frame pixel. Current Release and Debug sanitizer runs each include installed and relocated positives and wrong-pixel/unsupported controls. |
| 2 | Reset replays initial behavior; instances are isolated; refused loads preserve observable session and promised outputs. | ✓ VERIFIED | `tests/consumer/interactive.c` exercises exact reset trace replay, two interleaved machines, rejected load with full RAM/snapshot/frame comparisons, output canaries, and continuation. These cases execute through both current installed and relocated consumers. |
| 3 | Every newly required integer instruction has sourced semantics and independent positive/negative evidence, or no new behavior is explicitly recorded. | ✓ VERIFIED | Actual guest disassembly includes compiler prologue `MOV.L Rm,@-Rn`. `src/dreamblast.c` limits it to the scene profile; `tests/test_compiled_cpu.c` uses independent literal cases for same-register storage, failed-store preservation and diagnostic-profile refusal. The public Renesas manual is cited in the fixture, test and adopter documentation. No broader runtime, FPU, exception, device or timing behavior is claimed. |
| 4 | The same admitted guest runs through the installed native host with automated input, drawing and reset evidence; audio and unavailable OS observations remain correctly scoped. | ✓ VERIFIED | Current native run `c90f0503ef784609b30088214bda5a44` binds the same image, Core and host sources. Its positive child verifies ordinary AppKit Space events, completed polls, raw pixels, image-provider pixels, production `drawRect`, and reset. Suppressed-input, wrong-pixel and missing-output children fail for their named reasons. Old audio evidence is a separate regression. |

**Score:** 4/4 truths verified (0 present, behavior-unverified)

## Required Artifacts

| Artifact | Expected | Status | Details |
|---|---|---|---|
| `tests/fixtures/sh4/compiled_interactive.c` | Original continuing guest | ✓ VERIFIED | Asset-free freestanding loop polls Maple, writes the framebuffer and publishes a bounded completion mailbox. Compiled image is 216 bytes. |
| `tests/fixtures/sh4/compiled_interactive.json` | Strict image/oracle/rights record | ✓ VERIFIED | Pins sources, image/layout, independent pixel expectations, work bound and local-only rights. |
| `tests/consumer/interactive.c` | Public API semantics and lifecycle oracle | ✓ VERIFIED | Uses public Core API; checks full frame, state, reset, isolation, refusal, canaries and continuation. |
| `tools/interactive_guest.py` | Bounded build/admission/consumer driver | ✓ VERIFIED | Reuses Phase 9 primitives; exact source/tool/image hashes are checked before and after execution. |
| `tests/test_interactive_guest.py` | Admission/report boundary controls | ✓ VERIFIED | Active required suite tests strict input boundaries, false/missing reports and bounded child failures. |
| `tools/macos/interactive_selftest.m` | Native event/draw/reset semantics | ✓ VERIFIED | Uses ordinary queued responder events and independent literal raw/provider/production-draw expectations after own-window preflight. |
| `tools/check_interactive_host.py` | Exact installed native runner | ✓ VERIFIED | Admits the manifest, pins the image/Core/executable and retains bounded raw child reports. |
| `tests/test_interactive_host.py` | Native report/process contract tests | ✓ VERIFIED | Required portable controls reject incomplete, substituted and unavailable-as-pass records. |
| `tools/macos/CMakeLists.txt` | Separate compiled host targets | ✓ VERIFIED | Builds production and self-test targets against installed `Dreamblast::Core`; checks actual image bytes and both bundled copies. |

## Key Link Verification

| From | To | Via | Status | Details |
|---|---|---|---|---|
| `tools/interactive_guest.py` | `tools/compiled_artifact.py` | bounded tool, build and execution helpers | ✓ WIRED | Driver imports and calls shared helpers; current manifest and tool identities validate. |
| `tests/consumer/interactive.c` | `Dreamblast::Core` | installed public API | ✓ WIRED | `tests/consumer/CMakeLists.txt` links `interactive-consumer` to imported Core; consumer calls `db_create/load/submit_input/run/read_memory/copy_framebuffer/reset`. |
| Fixture JSON | `build-phase10/guest/manifest.json` | exact source/image admission | ✓ WIRED | The driver checks the reviewed fixture before build and binds its source and image fields into the generated strict manifest. |
| `tools/check_interactive_host.py` | `tools/interactive_guest.py` | successful admission before native build | ✓ WIRED | Runner uses the admitted image size and digest as the CMake lane descriptor; the native report matches that manifest and image. |
| `tools/macos/interactive_selftest.m` | `tools/macos/SceneHost.m` | queued events, guest update, copy and production drawing/reset APIs | ✓ WIRED | CMake compiles both into the self-test target; the self-test calls exported `DBSceneHost*` functions defined by `SceneHost.m`. |
| `tools/macos/CMakeLists.txt` | `Dreamblast::Core` | exact installed SDK package | ✓ WIRED | CMake verifies imported include/archive paths are contained in the expected installed prefix and links both native targets to Core. |

The generic path-reference key-link query produced false negatives for indirect CMake/C interfaces. Manual source and build-target tracing confirms these edges; this is not a wiring gap.

## Data-Flow Trace (Level 4)

| Artifact | Data variable | Source | Produces real data | Status |
|---|---|---|---|---|
| Compiled guest → SDK consumer | Maple sample, completion mailbox, VRAM pixels | Original compiled C reads the guest device response and writes guest RAM/VRAM; `db_copy_framebuffer` copies the machine output | Yes; full-frame literals and newly completed polls are checked | ✓ FLOWING |
| Installed native host → production canvas | Guest frame, AppKit events, copied image | `db_submit_input`/bounded `db_run`/`db_copy_framebuffer`; copied RGB565 image feeds provider and production canvas drawing | Yes; raw, provider and draw-path pixels are recorded for each native state | ✓ FLOWING |

## Behavioral Spot-Checks

Checks below reuse the final retained execution records; no full suite, GUI app or native run was launched again during verification.

| Behavior | Command/evidence | Result | Status |
|---|---|---|---|
| Installed and relocated compiled guest, lifecycle, wrong-pixel and unsupported controls | `build-phase9-core/evidence/interactive-controls.json`; matching sanitizer report | Both positive consumers passed; wrong pixels and unsupported instruction failed with their exact expected reasons | ✓ PASS |
| Current Release and Debug sanitizer regressions | `build-phase9-core/evidence/check.json` and `ctest.xml`; `build-phase9-sanitized/evidence/check.json` and `ctest.xml` | Each current source map matches the checkout; 21 required suites executed, 0 failures, 0 disabled and 0 skipped. Total time 37.574 s / 43.043 s. | ✓ PASS |
| Native compiled positive and three changed-seam controls | `python3 -I tools/check_interactive_host.py verify-controls --scratch build-phase10 --toolchain build-phase9 --timeout 60`; retained run `c90f0503ef784609b30088214bda5a44` | Positive and production background smoke passed; suppressed-input, wrong-pixel and missing-output controls failed for exact expected reasons. Total time 9.867 s. | ✓ PASS |
| Existing host/UI/audio regression | `build-phase9-core/host-check/runs/075de7dbfb484ed4855eb611fdf9e29d/report.json` and linked `scene-qualification.json` | Old 484-byte lane passed focus, drawing, layout, reset, audio callback/PCM-consumption and close checks. Capture/physical pixels and audibility remain unavailable. | ✓ PASS |

## Probe Execution

No phase-declared `probe-*.sh` files or probe-based success criteria were found. Step 7c is not applicable.

## Requirements Coverage

| Requirement | Source plan | Description | Status | Evidence |
|---|---|---|---|---|
| HOME-01 | 10-01, 10-02 | Compiled guest polls input and changes visible guest-owned state over bounded calls | ✓ SATISFIED | Current installed/relocated SDK and native full-pixel semantic controls. |
| HOME-02 | 10-01 | Reset replay, two-instance isolation, refused-load preservation and continuation | ✓ SATISFIED | Independent lifecycle consumer and retained Release/sanitizer execution reports. |
| HOME-03 | 10-01 | Sourced positive/negative evidence for required integer CPU behavior with explicit unsupported stops | ✓ SATISFIED | Compiler disassembly, public manual citation, literal instruction tests and unsupported controls. |
| HOME-04 | 10-02 | Same admitted guest through installed native input/drawing/reset; old audio is regression only | ✓ SATISFIED | Current native positive/control report plus separate old native/audio lane report. |

All four roadmap-mapped Phase 10 requirements appear in plan frontmatter; none is orphaned. Context decision coverage is 7/7.

## Anti-Patterns Found

| File | Line | Pattern | Severity | Impact |
|---|---|---|---|---|
| — | — | None | — | No unreferenced debt markers, placeholders or empty implementations found. The `return []` in `tools/check_host.py` is an explicit non-macOS process-enumeration guard, not guest output or a stub. No linked requirement tests are skipped. |

## Human Verification Required

None. The accepted UI contract requires automated semantic checks and no routine human UAT. Full-window capture, physical display pixels and audible playback remain explicitly unmeasured and are not used as passing evidence.

## Gaps Summary

No gaps. The exact compiled C artifact is installed and relocated through the public SDK and separately admitted native bundle; repeated input, lifecycle, source-limited CPU behavior, and native event/draw/reset semantics all have current behavioral evidence. The installed SDK archive hash differs from the bare Release archive hash because `ranlib` updates three bytes inside the BSD symbol-index timestamp at `[24,36)`: both files are 12,416 bytes, and direct byte comparison confirmed every other byte is identical. This is not literal hash equality; both exact hashes remain separately bound to the native evidence.

### Decision Coverage

All trackable CONTEXT.md decisions are honored by shipped artifacts (7/7).

---

_Verified: 2026-11-11T02:16:50Z_  
_Verifier: the agent (gsd-verifier)_

## Affected regression follow-up — 2026-11-11 (Phase 11)

The final Phase 11 qualifier revalidated the same 216-byte guest and current
Release Core against the retained compiled-native run
`87c0a72aecf442ab91a0432e1e7f6334`. Its Core, guest and host source maps all
match the checkout. The positive raw child records queued input, completed
polls, reset replay, and seven literal points for the raw frame, image provider
and production AppKit draw path. Suppressed input, wrong pixel and missing
output controls remain reason-specific expected failures. Production default
background smoke also passes.

The affected Release and Debug ASan/UBSan checks each execute all 22 required
suites with nonempty JUnit and no failures or skips; their 67 source-map entries
match current files. The fresh old-native lane
`bad572691c774877b2c17125f497f5d8` separately preserves scene, reset, drawing and
Audio Queue callback/PCM-consumption regressions for the older 484-byte guest.
The phase-level aggregate binds both native lanes to their actual Core, image,
run, PID and executable evidence. This follow-up reused retained runtime
records; no app or semantic child was relaunched. Physical capture and audible
output remain unmeasured as stated above.
