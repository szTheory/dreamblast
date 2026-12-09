---
phase: 06
status: validated
nyquist_compliant: true
wave_0_complete: true
---
# Phase 6 validation strategy

Implementation and independent review are complete. Wave 0 produced real RED
then GREEN through the guest/device/API path. Final Release and isolated Debug
ASan/UBSan checks passed all twelve required suites, including the private audio
counter boundary probe added at review. See 06-REVIEW-FIXES.md for the reproduced
diagnostic-profile fault regression and its verified fix. No routine manual UAT
is required. Discovery
reuses current source-pinned decision artifacts and existing C17/Python seams;
no new dependency or repeated broad research is needed.

| Requirement | Independent automated evidence | Failure condition | Tasks |
|---|---|---|---|
| INPUT-01 | Literal neutral/A/asymmetric-axis/trigger GETCOND bytes through the exact physical DMA transaction; hostile request sentinels | Wrong function/byte order, host bypass, partial response/status or input visible before poll | 06-01.1, 06-01.3, 06-02.1 |
| AUDIO-01 | Guest sound RAM and exact slot-0 tuple yield literal one-shot/forward-loop stereo vectors, mute and silence | Host tone, wrong sample/end/wrap, invalid tuple accepted, nonzero TL silently interpreted | 06-01.1, 06-01.3, 06-02.1 |
| TIME-01 | Ordered input/work/snapshot/audio replay on reset and a second instance; split/zero/maximum audio calls | Conflated units, nondeterminism, overshoot or another operation unexpectedly advancing | 06-01.1, 06-01.3, 06-02.1 |
| API-04 | Copied buffers, two instances/destruction orders, reset/replacement refusal, capacity/counter/null/profile controls and valid-record revision controls | Caller/machine state changes on refusal, borrowed lifetime, uncleared reset or stale revision accepted | 06-01.2, 06-01.3, 06-02.2 |
| GUEST-02 | Actual generated guest reaches Maple → branch → VRAM/direct-send; independent input/pixel/sample cause mutations plus strict separate admission | Fabricated output, missing cause accepted, mutation hidden by unrelated sentinel, ambiguous rights/provenance | 06-01.1, 06-02.1, 06-02.2 |

## Commands and required evidence

All commands run at the repository root. Existing working verification commands
are inherited for the canonical checks. New suite paths are created and registered
by the same tasks that first invoke them; their current baseline is absent.

| Task | Automated command | Evidence and fails_when |
|---|---|---|
| 06-01.1 | `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON && cmake --build build --config Release && ctest --test-dir build -C Release -R '^interactive_devices$' --output-on-failure --no-tests=error` | RED before device path, GREEN after real guest output; fails on wrong/missing packet, pixel or PCM cause |
| 06-01.2 | `sh scripts/check.sh` | Actual revision-5 benchmark/harness/installed consumer with otherwise valid stale 4/3, boolean and foreign controls; fails if any control passes incorrectly |
| 06-01.3 | `cmake --build build --config Release && ctest --test-dir build -C Release -R '^(interactive_devices\|scene_framebuffer\|api_contract\|cpu_diagnostics\|cpu_provenance)$' --output-on-failure --no-tests=error` | Exact refusal sentinels, literal edges, independent-unit replay/reset/isolation and retained behavior; fails on partial mutation or semantic mismatch |
| 06-02.1 | `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON && cmake --build build --config Release && ctest --test-dir build -C Release -R '^(interactive_devices\|interactive_provenance\|scene_framebuffer\|scene_provenance\|cpu_provenance\|guest_semantics)$' --output-on-failure --no-tests=error` | Exact separate source/recipe/binary/data/oracle/rights admission and actual generated binary; fails on unsafe read/parser or masked causal mutation |
| 06-02.2 | `sh scripts/check.sh && DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` | Sequential Release and isolated Debug Clang ASan/UBSan, fresh exact-source/artifact JUnit and instrumented diagnostic consumer; fails on missing/stale/skipped required evidence |

Retain required suites guest_semantics, api_contract, cpu_diagnostics,
scene_framebuffer, cpu_provenance, scene_provenance, installed_consumer,
harness_contract and measurement_contract. Add interactive_devices in 06-01.1
and interactive_provenance in 06-02.1. Review added audio_counter_boundary;
all twelve are required and passed in both final profiles.
CTest subprocesses retain explicit bounded timeouts; the canonical build/check
can exceed a minute without creating another approval gate. No count/grep-only
acceptance gate is used.

## Dependency and ownership graph

| Node | Needs | Creates | Checkpoint | Order |
|---|---|---|---|---|
| 06-01.1 | Existing scene bus/API/fixture patterns | Additive API, guest/device tracer and native required suite | none | Wave 1, first |
| 06-01.2 | Revision-5 header/output | Coherent actual validators and diagnostic consumer controls | none | After 06-01.1 |
| 06-01.3 | Real guest/device path | Full bounded refusal/replay/lifecycle evidence | none | After 06-01.2 |
| 06-02.1 | Final original arrays, native fixture CLI and API | Separate exact admission, encoder, manifest and required suite | none | Wave 2, depends on 06-01 |
| 06-02.2 | Complete semantic/admission suites | Delivered public contract and fresh two-profile evidence | none | After 06-02.1 |

CMakeLists.txt and tests/required-suites.json are shared across plans, so the
plans are sequential. Existing core files remain owned by 06-01. No artificial
module split or same-wave file conflict is introduced. Individual tasks modify
at most five files. Estimates use calibration factor 1 with zero samples and
derived low confidence: 65000 and 35000 raw/calibrated tokens respectively.

## Multi-source coverage audit

| Source | Item | Plan/task | Status |
|---|---|---|---|
| GOAL | Replay original logical-input-driven guest graphics and PCM with independent device output | 06-01.1, 06-01.3, 06-02.1 | COVERED |
| GOAL | Four roadmap success criteria: bounded Maple, actual output/causality, separate replay units, lifecycle/refusal | 06-01.1–3, 06-02.1 | COVERED |
| REQ | INPUT-01 | 06-01.1, 06-01.3, 06-02.1 | COVERED |
| REQ | AUDIO-01 | 06-01.1, 06-01.3, 06-02.1 | COVERED |
| REQ | TIME-01 | 06-01.1, 06-01.3, 06-02.1 | COVERED |
| REQ | API-04 | 06-01.2–3, 06-02.2 | COVERED |
| REQ | GUEST-02 | 06-01.1, 06-02.1–2 | COVERED |
| RESEARCH | Pinned exact Maple request/function/response, source corrections and atomic physical-span preflight | 06-01.1, 06-01.3 | COVERED |
| RESEARCH | Manufacturer unity/filter-through tuple, zero TL in both candidate locations, half-open one-shot/loop and explicit limits | 06-01.1, 06-01.3 | COVERED |
| RESEARCH | Independent literal packet/pixel/sample oracles and real generated-binary causal controls | 06-01.1, 06-02.1 | COVERED |
| RESEARCH | Separate work/input/snapshot/sample operations; reset/ownership/replay/refusal | 06-01.1, 06-01.3 | COVERED |
| RESEARCH | Strict bounded exact provenance/rights, no dependency, preserve prior pins | 06-02.1 | COVERED |
| RESEARCH | Existing core bus/lifecycle seams and identity coverage for every actual input | 06-01.1, 06-02.1 | COVERED |
| RESEARCH | Actual strict revision-5 validator/benchmark/consumer policy and stale-record controls | 06-01.2 | COVERED |
| RESEARCH | Required retained/new suites, isolated sanitizer propagation and fresh prior-scene regression | 06-02.2 | COVERED |
| CONTEXT | D-01 additive API, unchanged layouts, coherent revision 5 | 06-01.1–2, 06-02.2 | COVERED |
| CONTEXT | D-02 copied logical buttons/U8 axes and next-poll visibility | 06-01.1, 06-01.3 | COVERED |
| CONTEXT | D-03 bounded caller PCM, preflight/zero/counts and independent units | 06-01.1, 06-01.3 | COVERED |
| CONTEXT | D-04 exact bounded atomic Maple path and explicit guest stop | 06-01.1, 06-01.3 | COVERED |
| CONTEXT | D-05 scene sound RAM and exact selected slot-0 tuple/refusals | 06-01.1, 06-01.3 | COVERED |
| CONTEXT | D-06 half-open one-shot/loop, key-on and active direct-send policy | 06-01.1, 06-01.3 | COVERED |
| CONTEXT | D-07 original guest, TST and causal literal oracles | 06-01.1, 06-02.1 | COVERED |
| CONTEXT | D-08 reset, copied buffers, isolation, refused replacement and replay | 06-01.3, 06-02.1 | COVERED |
| CONTEXT | D-09 separate bounded admission and exact item rights; old pins preserved | 06-02.1 | COVERED |
| CONTEXT | D-10 RED tracer, required suites, sequential profiles and retained regression refresh | 06-01.1, 06-02.1–2 | COVERED |

Deferred host/installed scene consumer, later E2E/CI/measurement, full devices,
hardware timing, retail boot, 3D and publication are excluded source items.
There are no missing in-phase source items and no new owner setup/approval task.

## Security and independent handoff

Threat registers are in the plans: unique T-06-01 through T-06-12, plus the
shared reserved T-06-SC supply-chain row. Each mitigation maps to executable
semantic, hostile-input, capacity, identity or admission controls above.
No dependency/package install is planned.

The independent reviewer checks source and causal expectations; the verifier
reconciles fresh results with all five requirements and all retained affected
Phase 5 criteria. The verifier adds the dated retained-regression note and
refreshes its owned Phase 5 fingerprints for shared-file changes, preserving
settled discussion. Failed/missing retained evidence remains a real gap.
Hardware timing and full-device accuracy stay unqualified. Implementation and
verification actors act next after the independent plan check; no owner action
is needed within the selected scope.


## Closeout coverage reconciliation — 2026-11-10

The independent verification and retained-regression records confirm every selected
requirement has an executable behavioral test in the fresh fourteen-suite profiles
and applicable real-native journey. No missing, partial or manual-only requirement
was found. The validation lifecycle label is reconciled to validated for the
milestone scanner; test/implementation content and prior evidence are unchanged.

## Validation Audit 2026-11-10

| Metric | Count |
|---|---|
| Gaps found | 0 |
| Resolved | 0 |
| Escalated | 0 |
