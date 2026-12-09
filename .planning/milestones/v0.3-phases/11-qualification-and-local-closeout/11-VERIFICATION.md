---
phase: 11-qualification-and-local-closeout
verified: 2026-11-11T03:54:36Z
status: passed
score: 5/5 roadmap truths verified
behavior_unverified: 0
overrides_applied: 0
covered_files:
  - ".github/workflows/check.yml"
  - ".planning/milestones/v0.3-MILESTONE-AUDIT.md"
  - ".planning/milestones/v0.3-REQUIREMENTS.md"
  - ".planning/milestones/v0.3-ROADMAP.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-01-PLAN.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-01-SUMMARY.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-ADMISSION-DECISION.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-ARCHIVE-DECISION.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-CLOSEOUT.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-CONTEXT.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-DELIVERY-DECISION.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-EVIDENCE.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-FOCUS-DIAGNOSIS.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-PATTERNS.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-PLAN-CHECK.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-RESEARCH.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-REVIEW.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-SECURITY-DECISION.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-SECURITY.md"
  - ".planning/milestones/v0.3-phases/11-qualification-and-local-closeout/11-VALIDATION.md"
  - ".planning/v0.3-INTEGRATION.md"
  - "CMakeLists.txt"
  - "README.md"
  - "build-phase10/guest/guest.bin"
  - "build-phase10/guest/manifest.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/native-missing-output.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/native-positive.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/native-suppress-input.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/native-wrong-pixel.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/production_background_smoke.json"
  - "build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/report.json"
  - "build-phase11/archive-byte-check.json"
  - "build-phase11/attestation-after.json"
  - "build-phase11/attestation-before.json"
  - "build-phase11/guest-build-measurements.json"
  - "build-phase11/qualification.json"
  - "build-phase9-core/evidence/check.json"
  - "build-phase9-core/evidence/compiled-controls.json"
  - "build-phase9-core/evidence/ctest.xml"
  - "build-phase9-core/evidence/interactive-controls.json"
  - "build-phase9-core/host-check/runs/bad572691c774877b2c17125f497f5d8/report.json"
  - "build-phase9-core/host-check/runs/bad572691c774877b2c17125f497f5d8/scene-qualification.json"
  - "build-phase9-sanitized/evidence/check.json"
  - "build-phase9-sanitized/evidence/compiled-controls.json"
  - "build-phase9-sanitized/evidence/ctest.xml"
  - "build-phase9-sanitized/evidence/interactive-controls.json"
  - "build-phase9/guest/guest.bin"
  - "build-phase9/guest/manifest.json"
  - "docs/compiled-guest.md"
  - "docs/verification.md"
  - "scripts/check.sh"
  - "tests/required-suites.json"
  - "tests/test_compiled_guest.py"
  - "tests/test_compiled_qualification.py"
  - "tests/test_host_check.py"
  - "tests/test_scene_qualification.py"
  - "tools/check_host.py"
  - "tools/check_interactive_host.py"
  - "tools/compiled_artifact.py"
  - "tools/interactive_guest.py"
  - "tools/macos/host_selftest.m"
  - "tools/measure.py"
  - "tools/qualify_compiled.py"
  - "tools/verification.py"
covered_digest: "v4:sha256:58d42a94565d27c71da8e29f94502367a76dee1ee5d6624b4902e3ba021ba3d0"
gaps: []
---

# Phase 11: Qualification and Local Closeout Verification

**Phase Goal:** A developer can reproduce and inspect trustworthy exact-artifact evidence for the compiled journey, its limits and a locally completed milestone.
**User story:** As a developer adopting the SDK, I want to reproduce the exact compiled guest and inspect its qualification, so that I can judge its supported behavior and remaining limits. MVP story validation succeeds.
**Verified:** 2026-11-11T03:54:36Z
**Status:** `passed` — runtime qualification and the required local lifecycle are verified.

## Goal Achievement

| # | Roadmap truth | Status | Evidence |
|---|---|---|---|
| 1 | Exact source/toolchain/flags/recipe/image/profile/expectation identity and separate local-use/redistribution admission; strict bounded metadata refusal. | ✓ VERIFIED | The actual `build-phase11/qualification.json` passes over both admitted guests. It binds the 172-byte tracer and 216-byte continuing guest to separate manifest/image hashes, records no runtime/assets and no redistribution authorization. The retained qualification controls exercise malformed, stale, missing and substituted evidence refusal. |
| 2 | Release and sanitizer canonical checks execute guest positives, meaningful negatives and affected API/package regressions; required evidence is complete and non-skipped. | ✓ VERIFIED | The current Release and Debug ASan/UBSan records each list all 22 required suites and bind nonempty JUnit plus configuration-specific compiled and interactive controls. Installed/relocated positives pass; named wrong-pixel, unsupported-instruction and harness/artifact controls retain their expected failure reasons. |
| 3 | Fresh exact-artifact installed/relocated and affected native results expose supported behavior, units and limits. | ✓ VERIFIED | Both SDK guest control sets are bound to current manifests/Core identity. The current old native/audio report `bad572691c774877b2c17125f497f5d8` and compiled-native report `87c0a72aecf442ab91a0432e1e7f6334` pass; the compiled-native report has a positive and three reason-specific control children. Hosted CI, physical capture, audibility, hardware timing, KOS/general runtime and retail software remain explicitly unqualified. |
| 4 | Measured clean/repeated guest-build and canonical-check costs justify CI placement and demonstrated duplicate-work removal without reducing coverage. | ✓ VERIFIED | `build-phase11/guest-build-measurements.json` records two absent-output and two repeated-output builds per guest; current Release and sanitizer checks take 36.155 s and 36.217 s. The paired attestation measurements record 9.094848 s before versus 0.003152 s after metadata-first rejection while preserving full positive/content checks. The decision retains installed/relocated and sanitizer coverage, removes only demonstrated duplicate Release work, and adds no speculative infrastructure. |
| 5 | Independent review, verification, integration audit and actual local milestone archive/cleanup are tied to the exact tested artifact, with publication limits retained. | ✓ VERIFIED | Independent source/security review is clean, all three phase reports pass, the integration audit covers all five flows with zero warnings, and the archived milestone audit closes all 12 requirements. The 54-file archive, local annotated tag and cleanup are confirmed in the pre-archive byte record and current Git state. |

**Score:** 5/5 roadmap truths verified; 0 behavior-unverified.

## Required Artifacts and Wiring

| Artifact | Status | Evidence |
|---|---|---|
| `tools/qualify_compiled.py` | ✓ VERIFIED | The actual output aggregates both admissions, current canonical/JUnit controls, and the old/new native raw lanes. Its bounded reads reject links/traversal, duplicate JSON keys, nonfinite/oversized metadata and unknown evidence. |
| `tests/test_compiled_qualification.py` | ✓ VERIFIED | Current 22-suite Release and sanitizer records include the registered `compiled_qualification_contract`; the source contains full-bundle and corruption/refusal cases. |
| `11-EVIDENCE.md` | ✓ VERIFIED | Exact hashes, immutable run paths, raw lane timings, guest-build samples and attestation before/after measurements are present. |
| `11-CLOSEOUT.md` | ✓ VERIFIED | Records the passed phase verification, completed audit, archive/tag/cleanup and final fingerprint seal. |

The generic key-link query returned three false negatives because the qualifier
loads validators dynamically. Manual source tracing confirms the real edges:
`qualify_compiled.py` loads and calls the existing guest admissions,
canonical/JUnit validators, old-host scene validator and compiled-native
validator on the recorded files. It returns the checked result and writes only
the owned aggregate output. The current admitted raw records bind their actual
image, Core, run, PID and executable inputs. No rendered data-flow applies.

## Probe and Anti-Pattern Checks

No phase-declared/conventional probe is required. The scan found no unreferenced
debt markers, placeholder implementations or stubs. The only empty-list match is
the explicit non-macOS process-enumeration guard in `tools/check_host.py`, not a
qualification result path.

## Requirements Coverage

| Requirement | Status | Evidence |
|---|---|---|
| QUAL-01 | ✓ SATISFIED | Both actual admissions and strict current-source/image identities pass; rights, empty runtime/assets, and malformed/missing/substitution refusals are recorded. |
| QUAL-02 | ✓ SATISFIED | Release and Debug sanitizer each execute all 22 required suites with nonempty JUnit and current guest-control evidence. |
| QUAL-03 | ✓ SATISFIED | Current installed/relocated SDK and old/new native results bind exact images/Core/executables and preserve unsupported/unavailable limits. |
| QUAL-04 | ✓ SATISFIED | Measured delivery/CI placement, independent review, final phase verification, 12/12 milestone audit and actual local archive/tag/cleanup are recorded. |

## Retained Evidence and Limits

- No suite, app or semantic child was rerun during this verification. I inspected retained raw reports and source maps.
- Archive hashes are distinct; the admitted installed/built relation is the strict BSD symbol-index timestamp-only byte transformation. Hashes are not claimed equal.
- Original bootstrap evidence predates executable hashes; current attestation is not retrospective proof of original tool binaries. Guest builds are reproducibility evidence, not adversarial workspace authentication.
- No hosted run, protected content, publication, next milestone, physical display capture, audibility, retail boot, general ELF/KOS, broad SH-4, or hardware timing claim is made.
- The earlier runtime-only handoff recorded lifecycle work as pending. The final seal below supersedes that intermediate state without changing the runtime evidence or qualification limits.

## Behavioral Spot-Checks

| Behavior | Retained raw evidence | Result |
|---|---|---|
| Tracer and interactive guests through installed/relocated SDK | `build-phase9-core/evidence/compiled-controls.json`, `interactive-controls.json`, plus sanitizer counterparts | Both positives pass; wrong-pixel and unsupported controls fail as expected in each configuration. |
| Existing scene and audio native regression | `build-phase9-core/host-check/runs/bad572691c774877b2c17125f497f5d8/report.json` and its scene record | Current host responder/draw/reset/audio callback path and reason-specific negatives pass; capture remains unavailable. |
| Compiled native positive and negative seams | `build-phase10/native/runs/87c0a72aecf442ab91a0432e1e7f6334/report.json` and its four raw children | Positive input/draw/reset and production background smoke pass; suppressed input, wrong pixel and missing output fail for their declared reasons. |

## Final Local Lifecycle Seal

The verifier independently confirmed main is at `5e35524` after tested
checkpoint `65e432d`, with archive-safety commit `8080a85` preceding active
requirements removal. The annotated local `v0.3` tag targets the cleanup commit;
it remains unpublished. The archive contains the exact 54 paths recorded in
`build-phase11/archive-byte-check.json`; all 54 recorded hashes independently
match Git blobs from the pre-archive commit. Post-archive phase verification,
summary and closeout edits are deliberate metadata updates.

The only worktree is on main, active phase directories are empty, the merged
`agent-phase09-01` branch is absent, and other local branches remain. Qualified
tools, images, SDK/native builds and raw records are still present. No source or
runtime artifact changed during local closeout. The audit confirms 12/12
requirements, 3/3 completed phases, 5/5 wired flows, zero warnings, blockers,
overrides, debt or unresolved in-scope unknowns, and Nyquist compliance across
all phases. No hosted/public release or next milestone is claimed.

## Human Verification

None. The accepted scope requires automated evidence; physical capture and audible playback remain explicitly unmeasured and are not in-scope pass criteria.

---

_Verified: 2026-11-11T03:54:36Z_
_Verifier: the agent (gsd-verifier)._
