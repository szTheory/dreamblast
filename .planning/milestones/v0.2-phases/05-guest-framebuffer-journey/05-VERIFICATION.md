---
phase: 05-guest-framebuffer-journey
verified: 2026-11-10T20:44:25Z
status: passed
score: 10/10 must-haves verified
covered_files:
  - .planning/milestones/v0.2-phases/05-guest-framebuffer-journey/05-01-PLAN.md
  - .planning/milestones/v0.2-phases/05-guest-framebuffer-journey/05-01-SUMMARY.md
  - .planning/milestones/v0.2-phases/05-guest-framebuffer-journey/05-02-PLAN.md
  - .planning/milestones/v0.2-phases/05-guest-framebuffer-journey/05-02-SUMMARY.md
  - .planning/milestones/v0.2-phases/05-guest-framebuffer-journey/05-PHASE8-REGRESSION-2026-11-10.md
  - CMakeLists.txt
  - README.md
  - docs/verification.md
  - include/dreamblast/dreamblast.h
  - src/dreamblast.c
  - tests/consumer/main.c
  - tests/fixtures/sh4/scene_framebuffer.json
  - tests/required-suites.json
  - tests/test_harness.py
  - tests/test_host_check.py
  - tests/test_measure.py
  - tests/test_scene_fixture.py
  - tests/test_scene_framebuffer.c
  - tests/test_scene_qualification.py
  - tools/check.py
  - tools/check_host.py
  - tools/encode_scene_fixture.py
  - tools/measure.py
  - tools/verification.py
covered_digest: "v4:sha256:7a32bc48ca0ef4d99fca290412a489cc19089007aa88b96eff297b95f13ebc09"
behavior_unverified: 0
overrides_applied: 0
re_verification:
  previous_status: gaps_found
  previous_score: 8/10
  gaps_closed:
    - "The scene encoder enforces a 1 MiB source read bound before decoding or parsing."
    - "Fixture admission rejects duplicate JSON keys at every nesting level, non-finite values, and non-object roots."
  gaps_remaining: []
  regressions: []
decision_coverage:
  honored: 7
  total: 7
  not_honored: []
---

# Phase 5: Guest Framebuffer Journey Verification Report

**Phase Goal:** As a core consumer, I want to snapshot an original guest-written framebuffer through the public API, so that I can inspect bounded scene graphics independently of host presentation.
**Verified:** 2026-11-10T20:44:25Z
**Status:** passed
**Re-verification:** Yes — after gap closure

## User Flow Coverage

User story: “As a core consumer, I want to snapshot an original guest-written framebuffer through the public API, so that I can inspect bounded scene graphics independently of host presentation.” The canonical user-story validator accepted this goal.

| Step | Expected | Evidence | Status |
|---|---|---|---|
| Generate and admit the original guest | The standard-library recipe reads bounded input, rejects ambiguous metadata and emits the pinned binary | `scene_provenance` verifies the 1 MiB + 1 bounded-read probe for both readers, the oversized CLI path produces no output, and duplicate/nested-rights/non-finite/non-object JSON is rejected | ✓ |
| Run the guest | Guest code fills and selects two separate VRAM pages through public calls | `scene_framebuffer` and generated `--fixture` path execute `db_create`/`db_load`/`db_run`; both 320×240 pages pass literal RGB565 full-frame checks | ✓ |
| Copy and inspect snapshots | Caller-owned buffers receive explicit dimensions, stride, format, offset, source revision and retired work | `db_copy_framebuffer` metadata and buffer ownership checks; refusals preserve caller sentinels and machine state | ✓ |
| Observe the outcome independently of presentation | The consumer can inspect raw guest graphics without a host renderer or display clock | The oracle reads copied RGB565 bytes; API/docs explicitly disclaim VBlank and timed scanout | ✓ |

The path exercises raw guest RAM→VRAM/PVR writes→caller-owned snapshots. It does not manufacture pixels in a host renderer or advance a fake display clock. There is no manual visual UAT for this headless native API slice.

## Goal Achievement

### Observable Truths

| # | Truth | Status | Evidence |
|---:|---|---|---|
| 1 | A caller executes the original two-page guest in a separate bounded scene profile while the 256-byte diagnostic retains its behavior. | ✓ VERIFIED | `db_get_profile` exposes the scene RAM/VRAM/image limits and initialized state; `scene_framebuffer`, `api_contract`, and the existing diagnostic suites pass. |
| 2 | Independently expected 320×240 RGB565 bytes come from guest stores to the PVR-selected VRAM page; changing one guest pixel changes exactly that pixel. | ✓ VERIFIED | The guest writes both pages and sentinels; full buffers are checked against literal values. The built-in mutation comparison finds exactly one changed pixel. |
| 3 | Snapshots copy into caller storage and report source writes and retired work without advancing the machine or claiming a display clock. | ✓ VERIFIED | Tests check descriptor values, post-copy machine state, equal-value source writes, repeated snapshots and zero-work behavior. Header and README describe raw observations only. |
| 4 | Unsupported access, absent display, insufficient capacity and guest faults preserve documented state/output postconditions. | ✓ VERIFIED | Scene tests fill caller buffers and metadata with sentinels, then check disabled/unsupported/range/capacity refusals and faulting stores/loads for unchanged outputs and machine state. Reset/replacement and two-instance isolation cases also pass. |
| 5 | Diagnostic runner, benchmark, harness and installed consumer agree on experimental API revision 4 and reject obsolete protocol records. | ✓ VERIFIED | Release and sanitizer `measurement_contract`, `harness_contract`, and `installed_consumer` suites pass; source and report validators use the revision-4 policy. |
| 6 | A developer regenerates the exact original scene guest with a bounded standard-library encoder and executes it against the real public snapshot oracle. | ✓ VERIFIED | Both the file reader and encoder reader request at most 1 MiB + 1 bytes, reject oversize input before decode/parse, and the CLI creates no output on refusal; the valid generated guest still passes the public oracle. |
| 7 | Missing or altered source, recipe, encoding, independent expectation, or rights metadata refuses fixture admission. | ✓ VERIFIED | Strict parsing rejects duplicate keys at all nesting levels, non-finite values, and non-object roots; duplicate top-level and nested rights controls preserve the last-wins object but are refused. Existing digest, recipe, expectation and rights tampering remains covered. |
| 8 | One canonical check requires both real scene semantics and exact fixture admission alongside all original diagnostic suites. | ✓ VERIFIED | `tests/required-suites.json` requires all nine suites, including `scene_framebuffer` and `scene_provenance`; both canonical runs executed all nine. |
| 9 | Release and isolated Clang Debug ASan/UBSan checks establish local behavior without claiming hardware timing, hosted CI or redistribution permission. | ✓ VERIFIED | Both current-tree checks passed; sanitizer build flags reached the exported installed target and its consumer passed. No hardware/hosted/redistribution claim is made. |
| 10 | Public documentation states the exact scene/API revision-4 contract and reproducible check recipe. | ✓ VERIFIED | README and verification guide document limits, snapshot ownership/refusals, source revision/work semantics, fixture recipe, rights boundary, and no hardware timing claim. |

**Score:** 10/10 truths verified (0 present, behavior-unverified)

Roadmap success criteria mapping: SC1→truth 1; SC2→truth 2; SC3→truths 3–4; SC4→truths 6–7. All four roadmap criteria are now verified.

### Required Artifacts

| Artifact | Expected | Status | Details |
|---|---|---|---|
| `include/dreamblast/dreamblast.h` | Scene profile and snapshot contract | ✓ VERIFIED | Public profile limits, PVR register constants, revision 4 and caller-owned snapshot descriptor are substantive and used by the implementation/tests. |
| `src/dreamblast.c` | Bounded guest CPU/bus and VRAM/PVR snapshot path | ✓ VERIFIED | Scene-only allocations, bounded map resolution, guest execution, PVR state and `memcpy` to caller storage are wired to public API calls. |
| `tests/test_scene_framebuffer.c` | Independent public-API semantic oracle | ✓ VERIFIED | Exercises original guest, both full frames, literal mutant, budget boundaries, refusals, faults, reset and instance isolation. |
| `CMakeLists.txt` | Scene suites and sanitizer propagation | ✓ VERIFIED | Registers both required scene suites and exports sanitizer options to installed consumers. |
| `tools/encode_scene_fixture.py` | Bounded standard-library encoder | ✓ VERIFIED | A 1 MiB + 1 byte read probe proves the encoder requests only the bounded amount and refuses before decode or output creation. |
| `tests/fixtures/sh4/scene_framebuffer.json` | Exact source, recipe, expectation and rights record | ✓ VERIFIED | Reviewed manifest pins the updated encoder digest while preserving guest case data, binary digest and independent expectations. |
| `tests/test_scene_fixture.py` | Strict admission negatives and generated guest journey | ✓ VERIFIED | Tests duplicate keys at the root and nested rights fields, non-finite/non-object JSON, both bounded readers, oversized CLI refusal, and the real generated-binary path. |
| `tests/required-suites.json` | Required scene and legacy suite inventory | ✓ VERIFIED | All nine required tests are present and enabled. |
| `README.md` | Current public contract | ✓ VERIFIED | Describes revision 4, ownership, profile map, snapshot semantics, recipe and explicit limitations. |

### Key Link Verification

| From | To | Via | Status | Details |
|---|---|---|---|---|
| `tests/test_scene_framebuffer.c` | `src/dreamblast.c` | Public create/load/run/read/inspect/snapshot calls execute guest | ✓ WIRED | The CTest links `Dreamblast::Core`; the actual guest drives VRAM/PVR before the copy. |
| `src/dreamblast.c` | `include/dreamblast/dreamblast.h` | Public profile and snapshot API | ✓ WIRED | Definitions and declarations match; test consumer calls the public functions. |
| `tools/verification.py` | `tools/measure.py` | API revision policy | ✓ WIRED | Both validate current revision and reject stale/foreign records under passing suites. |
| `tools/encode_scene_fixture.py` | `tests/test_scene_framebuffer.c` | Extract named arrays and serialize little-endian | ✓ WIRED | `scene_provenance` regenerates byte-identical guest input. |
| `tests/test_scene_fixture.py` | `tests/fixtures/sh4/scene_framebuffer.json` | Manifest digest, exact recipe and rights admission | ✓ WIRED | Strict JSON parsing now rejects duplicate keys before the pinned record is admitted. |
| `tests/test_scene_fixture.py` | `tests/test_scene_framebuffer.c` | Generated binary passed to actual `--fixture` executable | ✓ WIRED | The provenance test runs the built executable and checks its output. |
| `tests/required-suites.json` | `tools/check.py` | Fresh enabled inventory and executed JUnit validation | ✓ WIRED | Both check records list all nine enabled suites and have no skipped or failed test cases. |

### Data-Flow Trace (Level 4)

| Artifact | Data variable | Source | Produces real data | Status |
|---|---|---|---|---|
| `src/dreamblast.c` | `scene_ram`, `scene_vram`, PVR registers, snapshot destination | Copied guest image; guest CPU stores; selected modeled PVR state | Yes — output is copied from the guest-written VRAM page selected by `FB_ADDR` | ✓ FLOWING |

There is no static framebuffer return or host-generated pixel path. `source_revision` advances for guest VRAM/PVR writes; `retired` counts guest instructions.

### Behavioral Spot-Checks

| Behavior | Command | Result | Status |
|---|---|---|---|
| Canonical Release suites after fix commit | `sh scripts/check.sh` | Current `build/evidence/check.json` says passed; all nine required JUnit tests present, no skips/failures | ✓ PASS |
| Isolated Clang Debug ASan/UBSan suites after fix commit | `DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` | Current sanitizer check record says passed; all nine required JUnit tests present, no skips/failures | ✓ PASS |
| Original and changed generated guest oracle | Included in `scene_provenance` during both canonical runs | Original binary passes both pages; wrong expectation and changed pixel fail at the expected mismatch; separate literal `0x7e57` expectation passes | ✓ PASS |
| Snapshot refusal, fault, reset and isolation postconditions | Included in `scene_framebuffer` during both canonical runs | Sentinel outputs, machine state, copied image, reset state and separate instances satisfy assertions | ✓ PASS |

Both `build/evidence/check.json` and `build-sanitize/evidence/check.json` report `outcome: passed`. Their JUnit files each contain the exact nine required test names and zero skipped/failed cases. All 34 source/artifact hashes in each record recomputed against current files with no mismatches; the 29 shared verification-source hashes match between profiles. Updated hashes are `tools/encode_scene_fixture.py` `6fc8c75eb755d9d1efa932bccaf565c355463ad1456b9be3333cc6b95415d117`, `tests/test_scene_fixture.py` `ac743abd2824250636ce3c9a9dfc73a111eaa32a18cabbd7bbcd2ebb1610bceb`, and the manifest `f7792c1ba7885ec7a94e3f06a1c5e363f1cdd658356d222b19f35f59cb6dcd79`. The guest source, generated-binary digest and independent pixel expectations remain unchanged.

Sanitizer evidence: CMake selected Debug with AppleClang via the requested `clang` driver and sanitizers ON. Compile/link flags include AddressSanitizer and UndefinedBehaviorSanitizer; the exported installed target carries the same sanitizer compile/link flags, and `installed_consumer` passed.

### Probe Execution

Not applicable. This phase is a core API and fixture-provenance slice; no probe-based success criterion or phase-declared probe is used.

### Requirements Coverage

| Requirement | Source Plan | Description | Status | Evidence |
|---|---|---|---|---|
| PROFILE-02 | 05-01 | Separate bounded scene profile, explicit RAM/VRAM/PVR subset, resource cap and initialized state; old diagnostic remains valid | ✓ SATISFIED | Profile constants and tests cover the separate 16 MiB RAM/8 MiB VRAM/64 KiB image limits and diagnostic compatibility. The four modeled PVR registers are explicit public constants. |
| CPU-04 | 05-01 | Sourced literal loads, DT/T, conditional loops, budget continuation and atomic faults | ✓ SATISFIED | `scene_framebuffer` exercises literals at aligned bases, DT/T, BF, budget splits, illegal slots, and faulting instruction postconditions. |
| VIDEO-01 | 05-01, 05-02 | Guest-written two-page RGB565 frames with independent expectations and pixel mutation | ✓ SATISFIED | Full literal frame oracle, distinct page offsets and one-pixel mutation pass through the public snapshot API. |
| API-03 | 05-01, 05-02 | Bounded caller-owned snapshots and honest refusal behavior | ✓ SATISFIED | Descriptor, ownership, range/mode/capacity/disabled-output refusals, unchanged state/output and reset/isolation checks pass. |
| RIGHTS-02 | 05-02 | Original source, bounded recipe, digests, independent oracle and separate use/redistribution statuses | ✓ SATISFIED | The reviewed manifest records item-level local-use and redistribution states; strict duplicate-key/non-finite/non-object rejection, exact pins and bounded source-read controls pass. |

All five Phase 5 requirement IDs appear in plan frontmatter and map to Phase 5 in REQUIREMENTS.md; no orphaned Phase 5 requirement was found.

### Test Quality Audit

| Test File | Linked Requirements | Active | Skipped | Circular | Assertion Level | Verdict |
|---|---|---:|---:|---|---|---|
| `tests/test_scene_framebuffer.c` | PROFILE-02, CPU-04, VIDEO-01, API-03 | Yes | 0 | No; literal expectations and original word list are separate from runtime output | Behavioral/value | PASS |
| `tests/test_scene_fixture.py` | RIGHTS-02, VIDEO-01, CPU-04 | Yes | 0 | No; oracle values are pinned independently; writes are temporary generated/mutant binaries | Behavioral/value | PASS; strict JSON and bounded-read controls execute |
| `tests/test_api.c`, `tests/test_cpu.c`, `tests/test_guest.py`, `tests/test_package.py`, `tests/test_harness.py`, `tests/test_measure.py`, `tests/consumer/main.c` | PROFILE-02, CPU-04, API-03 and revision-4 compatibility | Yes | 0 | No relevant generated expected outputs | Behavioral/value | PASS; all corresponding canonical suites passed |

No disabled-test annotation or circular expected-value generator was found in the linked tests. The independent oracle is manually derived from the original word list and cited SH-4/KallistiOS references; it does not capture emulator output. New admission negatives exercise duplicate root/nested-rights keys, non-finite and non-object JSON, bounded reads in both readers, and oversized CLI refusal without output.

### Decision Coverage

All 7 trackable CONTEXT.md decisions are honored by shipped artifacts. This is a non-blocking coverage note; it does not change the gate status.

### Advisory (New Scope, Unevidenced)

None. Re-verification found no new-scope advisory item.

### Anti-Patterns Found

No debt markers, TODO/placeholder stubs, empty implementations, or console-log-only implementations were found in the phase implementation files. The two actionable admission-boundary issues are recorded as blockers above rather than inferred from a grep pattern.

### Human Verification Required

None. The delivered flow is a headless native API with automated guest execution and raw-buffer assertions; no user-facing visual or real-time behavior is included in this phase.

### Gaps Summary

The two earlier admission gaps are closed. The encoder reads at most 1 MiB + 1 bytes before decoding and refuses oversized inputs without creating output. The fixture test rejects duplicate JSON keys at all levels, including nested rights, as well as non-finite values and non-object roots. The updated encoder digest is consciously pinned in the reviewed manifest; the guest words and independent oracles did not change.

All four roadmap criteria and five Phase 5 requirements are satisfied. Redistribution remains explicitly not authorized pending an owner decision; this is the admitted local-use status, not a distribution permission claim. No further user action is needed for this verification gate.

---

_Verified: 2026-11-10T05:55:52Z_
_Verifier: the agent (gsd-verifier)_

## Phase 6 Retained Regression — 2026-11-10T08:41:08Z

Phase 6 changed shared API, core, consumer, build, and verification files. Fresh
canonical evidence was produced after the final Phase 6 source and boundary-test
fixes. Release and isolated Debug ASan/UBSan each ran all 12 required suites with
zero failures or skips. The 34 recorded verification-source hashes and five
tested artifact/source hashes in each report match the current files.

The affected Phase 5 criteria remain satisfied:

| Phase 5 criterion | Retained evidence |
|---|---|
| Separate scene profile and original diagnostic behavior | Release and sanitizer JUnit: api_contract, cpu_diagnostics, guest_semantics, installed_consumer. The new diagnostic device-range regression checks preserve the old generic load/store faults. |
| Guest writes selected two-page RGB565 snapshots | Release and sanitizer JUnit: scene_framebuffer; original scene fixture and independent full-frame expectations remain unchanged. |
| Caller-owned snapshot metadata and refusal postconditions | Release and sanitizer JUnit: scene_framebuffer and api_contract; capacity, no-output, reset, and isolation assertions remain active. |
| Exact source, recipe, fixture admission, and rights status | Release and sanitizer JUnit: scene_provenance and cpu_provenance; Phase 5 manifest, encoder, guest words, and expectations remain unchanged. |

This retained regression refreshes the verifier-owned coverage digest only; it
does not reopen Phase 5 planning or change its original verification timestamp,
score, or status. Hardware timing and display presentation remain unqualified.

## Phase 7 Retained Regression — 2026-11-10T18:11:46Z

Phase 7 updated the shared README and verification guide. Its current Release
and Debug ASan/UBSan reports each pass all 12 required suites and retain matching
source hashes. They exercise Phase 5 profile/CPU behavior, guest framebuffer and
API postconditions, and fixture admission. Phase 7 changed no core or guest
fixture inputs. The verifier-owned fingerprint now includes the current shared
documentation; this note does not change Phase 5's original score or verification
timestamp.
