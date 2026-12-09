---
phase: 06-interactive-guest-journey
verified: 2026-11-10T20:44:25Z
status: passed
score: 8/8 truths verified
covered_files:
  - .planning/milestones/v0.2-phases/06-interactive-guest-journey/06-01-PLAN.md
  - .planning/milestones/v0.2-phases/06-interactive-guest-journey/06-01-SUMMARY.md
  - .planning/milestones/v0.2-phases/06-interactive-guest-journey/06-02-PLAN.md
  - .planning/milestones/v0.2-phases/06-interactive-guest-journey/06-02-SUMMARY.md
  - .planning/milestones/v0.2-phases/06-interactive-guest-journey/06-PHASE8-REGRESSION-2026-11-10.md
  - CMakeLists.txt
  - README.md
  - docs/verification.md
  - include/dreamblast/dreamblast.h
  - src/dreamblast.c
  - tests/consumer/main.c
  - tests/fixtures/sh4/interactive.json
  - tests/required-suites.json
  - tests/test_api.c
  - tests/test_audio_counter.c
  - tests/test_harness.py
  - tests/test_host_check.py
  - tests/test_interactive_devices.c
  - tests/test_interactive_fixture.py
  - tests/test_measure.py
  - tests/test_scene_qualification.py
  - tools/check.py
  - tools/check_host.py
  - tools/encode_interactive_fixture.py
  - tools/verification.py
covered_digest: "v4:sha256:c05d9446730b87c50c7f059848dfcc1a0d37e02d2ba4aeea1b827793067e26d4"
behavior_unverified: 0
overrides_applied: 0
decision_coverage:
  honored: 7
  total: 10
  not_honored:
    - id: D-03
      text: >-
        Caller-owned audio is interleaved signed PCM16 little-endian, left/right,
        44100 sample frames/second, at most 4096 frames per call. Metadata
        identifies format, rate, channels, counts and sample position. Preflight
        arguments, capacity, configuration and counter limits before any
        mutation. Zero frames advance nothing; define zero-count metadata. CPU
        runs never advance audio; audio calls retire no instructions or change
        VRAM. Replay ordered operations deterministically. Host pacing is
        presentation policy, not cycles, VBlank or hardware synchronization.
      category: Interface, ownership and time
    - id: D-04
      text: >-
        Support exactly one final port A/unit 0 GETCOND descriptor: words
        0x80000001, physical receive address, 0x01002009, 0x01000000. Neutral
        response: 08 00 20 03 00 00 00 01 ff ff 00 00 80 80 80 80. A alone
        changes byte 8 to fb; right trigger precedes left. Implement the selected
        MDSTAR/MDTSEL/MDEN/MDST aligned 32-bit registers. Physical DMA RAM
        0x0c000000 maps bounded offsets into existing P1 RAM. Require table and
        receive 32-byte alignment, complete 16-byte spans, supported
        enable/software trigger and non-overlap. Copy the request locally,
        preflight everything, then commit response/status atomically. Completion
        is an immediate profile approximation, not hardware latency or IRQ.
        Unsupported packets/flags/commands/functions/ports/ranges stop the
        faulting guest store before partial RAM/device mutation, with an explicit
        reason and address.
      category: Selected real device paths
    - id: D-05
      text: >-
        Add scene-only 2 MiB sound RAM at 0xa0800000 and selected slot-0 AICA
        registers at 0xa0700000. Samples come only from guest sound RAM/registers.
        Support PCM16, unity pitch, center pan, direct send full gain or
        zero/mute, master 15 and zero TL in both disputed locations. Manufacturer
        filter-through is Q=4, FLV0..4=0x1fff; fixed AR=31, D1R=D2R=0, KRS=15,
        LPSLNK=DL=0, RR=31. Exact fields are in PHASE6-AICA-DECISION.md.
        Nonzero attenuation is excluded because manual and software sources
        disagree on its location. Other slots, formats, pitch, filters,
        envelopes, LFO and DSP explicitly stop/refuse.
      category: Selected real device paths
---

# Phase 6: Interactive Guest Journey Verification Report

**Phase Goal:** As a scene developer, I want to drive guest graphics and PCM through logical controller input, so that I can replay an original interactive scene with independently checked device output.
**Verified:** 2026-11-10T20:44:25Z
**Status:** passed
**Re-verification:** No — initial verification

## Goal Achievement

### Observable Truths

| # | Truth | Status | Evidence |
|---:|---|---|---|
| 1 | Logical controller state reaches guest code only through the supported port A/unit 0 Maple GETCOND transaction; malformed requests stop before partial mutation. | ✓ VERIFIED | src/dreamblast.c copies input in db_submit_input, validates the exact descriptor and both aligned disjoint 16-byte spans in maple_start, then commits the literal 16-byte response and MDST together. tests/test_interactive_devices.c checks neutral, A, asymmetric axes/triggers, unsupported requests, fault address, unchanged state, and zero retirement. |
| 2 | The original guest changes a full RGB565 framebuffer and slot 0 PCM16 output in response to input, with independent cause controls. | ✓ VERIFIED | The explicit-word guest uses the returned A bit in its TST branch, writes a 16×16 tile through guest stores, and toggles AICA direct send. The test checks every pixel and literal stereo bytes. interactive_provenance executes the regenerated binary; changed input, pixel and waveform causes fail at their named semantic checks, matching expected-value controls pass, and removing the poll proves submission alone does not create the output. |
| 3 | Ordered input, bounded CPU work, framebuffer snapshot and bounded PCM operations replay deterministically with separate units and no console clock/VBlank claim. | ✓ VERIFIED | tests/test_interactive_devices.c checks fixed work waypoints, repeat results across two instances, split and zero-frame audio metadata, and unchanged CPU snapshot across audio calls. README.md and docs/verification.md state the separate operation units and timing limits. |
| 4 | Two instances preserve copied ownership; reset restores the accepted guest and clears device/input/sample/output state; rejected replacement and capacity refusal preserve postconditions. | ✓ VERIFIED | The native suite zeroes the caller's load buffer and mutates submitted input after each call, compares two independent instances, resets each, checks cleared RAM/VRAM/AICA/Maple/sample state, and verifies refused load/audio/framebuffer output sentinels. audio_counter_boundary checks atomic sample-counter overflow and zero/reset edges. |
| 5 | Revision 5 adds the interactive API while preserving prior public layouts, diagnostic semantics, and actual consumer validation. | ✓ VERIFIED | include/dreamblast/dreamblast.h adds the input/audio records and declarations without extending existing snapshot/result records. DB_API_REVISION is 5; tools/verification.py, macro-generated benchmark/runner, tests and installed diagnostic consumer agree. api_contract covers the final diagnostic-profile fault-classification regression. |
| 6 | A separate original fixture is admitted using exact bounded source, recipe, binary, data, oracle provenance, and item-level rights. | ✓ VERIFIED | tools/encode_interactive_fixture.py reads at most 1 MiB + 1 before parsing and bounds words/image size. tests/test_interactive_fixture.py rejects duplicate/non-finite/incorrect records, identity/rights changes, malformed/oversized source and binary, and CLI refusal without output. The manifest records local-use authorization separately from pending redistribution. |
| 7 | The actual generated binary and all retained/new required checks are bound to the current source and tested artifacts in Release and isolated sanitizer configurations. | ✓ VERIFIED | Both build/evidence/check.json records say passed and contain all 12 required suites. Their JUnit has exactly the required names, zero failures/skips, and all 34 verification-source hashes plus five tested artifact/source hashes recompute to the current tree. Debug is AppleClang with ASan/UBSan enabled; installed_consumer ran in both profiles. |
| 8 | Public documentation describes the delivered revision-5 behavior, ownership/refusal/reset rules, narrow device scope and remaining limits accurately. | ✓ VERIFIED | README.md and docs/verification.md describe copied input, narrow Maple and PCM paths, independent work/sample/snapshot units, the 4096-frame contract, refusal/reset semantics, and explicit exclusions for hardware timing, general devices, host presentation and redistribution permission. |

**Score:** 8/8 truths verified (0 present, behavior-unverified)

Roadmap criteria mapping: SC1→truth 1; SC2→truth 2; SC3→truth 3; SC4→truth 4. All five Phase 6 requirements are covered below.

### Required Artifacts

| Artifact | Expected | Status | Details |
|---|---|---|---|
| include/dreamblast/dreamblast.h | Additive revision-5 input and bounded PCM API | ✓ VERIFIED | Exists, declares substantive public contracts, and is used by core, tests, benchmark/runner, and installed consumer. |
| src/dreamblast.c | Scene-only Maple and AICA paths with lifecycle and bounded guest execution | ✓ VERIFIED | Exists with concrete validation, preflight/commit, guest-memory routing, audio production, reset, and copied image logic; public calls and tests exercise it. |
| tests/test_interactive_devices.c | Original guest and independent device/output/refusal tests | ✓ VERIFIED | Exists, contains literal packet/full-frame/sample expectations and boundary cases, is built as interactive_devices, and passes in both current reports. |
| tools/encode_interactive_fixture.py | Bounded original-word fixture encoder | ✓ VERIFIED | Exists, has strict CLI/source/case limits, and the admission suite invokes the actual encoder CLI. |
| tests/fixtures/sh4/interactive.json | Exact fixture identity, data, oracle and rights record | ✓ VERIFIED | Exists and is parsed against exact source/encoder/binary/data/expectation fields by the active provenance suite. |
| tests/test_interactive_fixture.py | Strict admission and generated-binary causal tests | ✓ VERIFIED | Exists, uses the actual CLI and native --fixture runner, checks named negative reasons and matching positive controls, and passes in both reports. |
| CMakeLists.txt and tests/required-suites.json | Build and retain all required regression suites | ✓ VERIFIED | CTest registers the interactive and counter-boundary suites; the exact required inventory contains 12 names, all present and run. |
| docs/verification.md | Reproducible checks and accurate limits | ✓ VERIFIED | Exists and records the two local profiles, supported behavior and qualification boundaries. |

### Key Link Verification

| From | To | Via | Status | Details |
|---|---|---|---|---|
| db_submit_input | guest GETCOND response in scene RAM | copied input and atomic MDST store | ✓ WIRED | db_submit_input copies only validated logical state; the guest's MDST store reaches maple_start, which validates the descriptor and writes the response. |
| original guest A-button branch | guest VRAM and AICA direct-send state | guest instructions and source-checked TST | ✓ WIRED | The explicit word listing reaches the descriptor, reads the response, branches on A, then writes tile pixels and direct-send state; the public-API test checks both input paths. |
| db_advance_audio | caller PCM and sample metadata | validated guest RAM/register tuple | ✓ WIRED | The call reads only the selected scene sound RAM/register state, encodes PCM16_LE into caller storage, and returns independent sample-frame metadata. |
| interactive manifest and encoder | native --fixture journey | strict admission, actual regeneration, semantic oracle | ✓ WIRED | The provenance test reads the manifest/source/encoder, invokes the real encoder, hashes the generated binary, then runs that binary through the native public-API fixture path. |
| scripts/check.sh | all required suites | required inventory and fresh JUnit/source/artifact validation | ✓ WIRED | scripts/check.sh invokes tools/check.py; it validates tests/required-suites.json, executed JUnit, current build identity and recursive source/artifact hashes. |

The generic key-link query could not evaluate the plans' descriptive from/to entries as file paths, so these links were traced manually through the named functions, actual test calls, CTest registration and fresh JUnit evidence.

### Data-Flow Trace

| Source | Flow | Real output | Status |
|---|---|---|---|
| copied input state | db_submit_input → exact Maple MDST transaction → guest response RAM → guest branch | Literal neutral/A/asymmetric response bytes and input-dependent guest path | ✓ FLOWING |
| original guest words | SH-4 stores → scene VRAM/PVR state → db_copy_framebuffer caller buffer | Full 320×240 RGB565 image with independently checked tile and background | ✓ FLOWING |
| guest AICA writes | sound RAM + selected slot-0 registers → db_advance_audio caller buffer | Literal interleaved stereo PCM16_LE samples and sample positions | ✓ FLOWING |

### Behavioral Spot-Checks

| Behavior | Evidence command/run | Result | Status |
|---|---|---|---|
| Canonical Release behavior, retained regressions and fixture controls | Recorded sh scripts/check.sh; build/evidence/ctest.xml | 12 required suites ran once each, zero failures/skips; generated-binary input/pixel/sample mutations and positive controls ran under interactive_provenance | ✓ PASS |
| Isolated Debug ASan/UBSan behavior and installed diagnostic consumer | Recorded DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON; build-sanitize/evidence/ctest.xml | 12 required suites ran once each, zero failures/skips; core/test compile flags include address and undefined-behavior sanitizers | ✓ PASS |

These existing canonical runs are reused; their exact source/artifact bindings and JUnit were verified against the current tree, so no duplicate build/test lane was needed.

### Probe Execution

No standalone scripts/*/tests/probe-*.sh are present or declared. The bounded-read probes are implemented in interactive_provenance and passed in both canonical runs; the private audio counter boundary test also ran in both.

### Requirements Coverage

| Requirement | Source Plan | Description | Status | Evidence |
|---|---|---|---|---|
| INPUT-01 | 06-01, 06-02 | Exact supported Maple GETCOND input with safe malformed-request postconditions | ✓ SATISFIED | Literal response bytes, asymmetric input, atomic refusal and actual guest poll/branch controls pass. |
| AUDIO-01 | 06-01, 06-02 | Guest AICA RAM/registers produce bounded PCM16 with explicit unsupported modes | ✓ SATISFIED | Literal one-shot/loop/stereo vectors, guest waveform mutation, mute/silence and unsupported tuple refusals pass. |
| TIME-01 | 06-01, 06-02 | Independent work, snapshot and audio sample units with deterministic ordered replay | ✓ SATISFIED | Fixed guest workpoints and repeated two-instance result comparisons; audio calls preserve CPU snapshot and zero/split calls preserve sample semantics. |
| API-04 | 06-01, 06-02 | Copied ownership, two-instance isolation, reset, replacement and refusal guarantees | ✓ SATISFIED | Input/load copy checks, two machines, full reset state, bad replacement and capacity/counter sentinels pass. |
| GUEST-02 | 06-01, 06-02 | Original admitted interactive guest causally changes real VRAM and AICA output | ✓ SATISFIED | Actual regenerated binary runs the same public path; each cause mutation fails at its intended independent semantic oracle and corresponding positive controls pass. |

No requirement owned by Phase 6 is orphaned. The phase has no probe-based migration step, external integration, or user-facing host interaction.

### Test Quality Audit

| Test File | Linked Requirements | Active | Skipped | Circular | Assertion Level | Verdict |
|---|---|---:|---:|---|---|---|
| tests/test_interactive_devices.c | INPUT-01, AUDIO-01, TIME-01, API-04, GUEST-02 | Yes | 0 | No; literal packet/pixel/sample values are independent | Behavioral/value | PASS |
| tests/test_interactive_fixture.py | INPUT-01, AUDIO-01, GUEST-02 | Yes | 0 | No; the encoder writes candidate binaries, not expected emulator outputs | Behavioral/value | PASS |
| tests/test_audio_counter.c and tests/test_api.c | AUDIO-01, API-04 | Yes | 0 | No; direct boundary/refusal assertions | Behavioral/value | PASS |
| tests/test_harness.py and tests/test_measure.py | API-04 | Yes | 0 | No; otherwise-valid actual records are mutated against strict validators | Behavioral/value | PASS |

No disabled requirement tests, circular expected-output generators, or insufficient assertion-only controls were found. All listed suites are in the current required inventory and executed reports.

### Decision Coverage

The non-blocking coverage helper reports 7/10 decisions and flags D-03, D-04 and D-05 as not found. Manual source and test review verifies those details in the public audio contract and independent-unit tests, exact Maple descriptor/packet/refusal path, and the implemented narrow AICA tuple/sample vectors. This is a heuristic coverage warning, not a missing behavior.

### Anti-Patterns Found

None. No unresolved debt markers, placeholder implementations, empty behavior stubs, or disabled linked tests were found.

### Human Verification Required

None. This headless core/API phase has automated, value-level and multi-step guest evidence for every criterion. Hardware timing, host presentation and physical-device behavior are outside the phase and remain explicitly unqualified.

### Gaps Summary

No Phase 6 goal or requirement gaps remain. The delivered scope is the original direct-load scene subset: one Maple port A/unit 0 GETCOND transaction, selected slot-0 PCM16 output, guest-generated pixels/audio, and separate CPU work, snapshot and audio-sample operations. Retail boot, general Maple/AICA, hardware timing/VBlank, host playback/window behavior, redistribution and publication remain unqualified or outside this phase.

---

_Verified: 2026-11-10T08:41:08Z_
_Verifier: the agent (gsd-verifier)_

## Phase 7 Retained Regression — 2026-11-10T18:11:46Z

Phase 7 updated the shared README and verification guide. Its current Release
and Debug ASan/UBSan reports each pass all 12 required suites and retain matching
source hashes. They exercise Phase 6 logical input, PCM generation, separate
timing units, reset, and causal-fixture criteria. Phase 7 changed no core or
guest fixture inputs. The verifier-owned fingerprint now includes the current
shared documentation; this note does not change Phase 6's original score or
verification timestamp.
