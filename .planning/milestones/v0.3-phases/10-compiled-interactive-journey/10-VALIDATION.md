---
phase: "10"
slug: compiled-interactive-journey
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-11-11"
---

# Phase 10 — Validation Strategy

## Infrastructure

Existing strict C17/CMake/CTest and isolated stdlib Python; native AppKit/System
framework test uses the installed SDK. No new test framework. Qualified GNU
tools are reused, never bootstrapped by a test. Planner binds concrete new
commands/task map before execution; canonical checks remain `sh scripts/check.sh`
and its configured Debug sanitizer variant.

## Required behavioral coverage

| Requirement | Independent automated observation |
|---|---|
| HOME-01 | Repeated neutral→A→release guest polls/visible pixels across bounded calls, guest-owned checkpoint/state, wrong-result refusal |
| HOME-02 | Reset replay, interleaved two-machine isolation, refused load preserves state/output and original session continues |
| HOME-03 | Actual disassembly/unsupported execution; independent sourced literals only if new integer behavior is required; otherwise explicit no-new-ISA record |
| HOME-04 | Same admitted image in installed native lane; actual responder/input→Maple/pixels→production draw/reset with useful changed-seam negative control |

## Sampling and bounds

- First vertical source-to-installed/relocated SDK tracer before native expansion.
- Per-task concrete automated command after relevant edits; canonical Release and
  sanitizer regressions before independent verification. Keep each child bounded.
- Owner affirmatively confirmed Mac availability for the bounded native test.
  Own-window preflight is still required; preflight failure is unavailable,
  never pass. Continue headless/source/build work independently.
- Preserve old scene/audio/Phase 9 tracer regression; fresh affected checks and a
  dated verifier-owned fingerprint refresh handle shared source changes.
- No routine visual/listening UAT, CUA retry, privacy change or capture permission.

## Wave 0

New original guest/link/oracle, distinct lifecycle consumer/artifact lane and
compiled native semantic test are created by the phase tasks. Reuse Phase 9
admission/process/package primitives; do not clone its full negative matrix.
Planner supplies actual commands/paths and marks each required observation green
only after execution. SDK proof alone cannot satisfy HOME-04.

## Executable task map

All commands assume the repository root. New test paths below are created by the
named task before execution; none is being claimed as passing at planning time.
The toolchain root is the existing qualified `build-phase9`; the separate
`build-phase10` directory holds the new artifact. No command bootstraps GNU.

| Task | Requirement | Automated feedback | Status |
|---|---|---|---|
| 10-01.1 | HOME-01, HOME-03 | `python3 -I tools/interactive_guest.py build --scratch build-phase10 --toolchain build-phase9 --timeout 60` then `verify-positive` with the same options | Green: actual C build and current installed/relocated raw controls |
| 10-01.2 | HOME-01, HOME-02 | Rebuild the guest admission record, `python3 -I tests/test_interactive_guest.py --manifest build-phase10/guest/manifest.json`, then `python3 -I tools/interactive_guest.py verify-controls --scratch build-phase10 --toolchain build-phase9 --timeout 60` | Green: admission, lifecycle, exact semantic controls and outside-file sentinels |
| 10-01.3 | HOME-03 and regressions | `sh scripts/check.sh`; `DREAMBLAST_BUILD_DIR=build-sanitize sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` | Green: both current canonical/JUnit profiles; verifier owns Phase 9 regression note |
| 10-02.1 | HOME-04 | `python3 -I tools/check_interactive_host.py verify-positive --scratch build-phase10 --toolchain build-phase9 --timeout 60` | Green: final c90f native own-window event/poll/provider/production-draw/reset |
| 10-02.2 | HOME-04 | `python3 -I tests/test_interactive_host.py`; `python3 -I tools/check_interactive_host.py verify-controls --scratch build-phase10 --toolchain build-phase9 --timeout 60` | Green: portable marker/type/process controls and all three real native negatives |
| 10-02.3 | HOME-04 and regressions | Both canonical commands above; `python3 -I tools/check_host.py --stage all --build-dir build`; compiled-native `verify-controls` above | Green: current Release/SAN plus old075de native/UI/audio and newc90f controls |

Each compiler/consumer/native child has a finite timeout, finite guest work/poll
limits and bounded streams. Aggregate canonical checks may exceed one minute;
that is not a new permission gate. Commands are grounded in existing
`scripts/check.sh`, CMake/CTest/package paths and the new paths expressly created
by the plans. Existing sanitizer and native syntax was read from current driver
code and `docs/verification.md`. No text-count gate is used as semantic proof.

## Dependency and ownership map

Wave 1 is Plan 10-01, then Wave 2 is Plan 10-02. Plan 02 consumes the exact Plan
01 admission/image and lifecycle oracle. Shared root CMake/required suites/docs
force sequential execution; no same-wave source ownership overlaps. Both plans
lead with a runnable tracer, then expand working behavior. Actual emitted integer
forms determine Core edits; if none are needed, evidence must explicitly say so.

The independent verifier owns the dated Phase 9 regression note and fingerprint
refresh after affected shared edits. Executors supply fresh evidence without
reopening settled discussion/research. Required native unavailability blocks
HOME-04 and cannot be replaced by SDK or mocked-driver results.

## Multi-source coverage audit

| Source | Item | Plan/task | Status |
|---|---|---|---|
| GOAL | Original compiled interactive C through SDK/native, bounded lifecycle | 10-01.1/2, 10-02.1/2 | COVERED |
| REQ | HOME-01 repeated guest-owned interaction | 10-01.1/2, 10-02.1 | COVERED |
| REQ | HOME-02 reset/isolation/refused-load preservation | 10-01.2 | COVERED |
| REQ | HOME-03 actual sourced integer scope or explicit none | 10-01.1/3 | COVERED |
| REQ | HOME-04 exact admitted installed native input/draw/reset | 10-02.1/2/3 | COVERED |
| RESEARCH | Additive bounded helper reuse; separate source/image/consumer; no GNU rebuild | 10-01.1/2 | COVERED |
| RESEARCH | Strict source/recipe/tools/image/runtime/rights admission | 10-01.1/2, 10-02.1/2 | COVERED |
| RESEARCH | Completed-poll synchronization and independent literal pixels | 10-01.1/2, 10-02.1/2 | COVERED |
| RESEARCH | Exact reset replay, two-instance interleaving, refusal plus continuation | 10-01.2 | COVERED |
| RESEARCH | Separate native descriptor/targets, production responder/draw/reset, old audio regression | 10-02.1/3 | COVERED |
| RESEARCH | Own-window finite preflight, attributable bounded launch, capture/privacy/CUA stops | 10-02.1/2/3 | COVERED |
| RESEARCH | Useful changed-seam negatives without copying full old matrix | 10-01.2, 10-02.2 | COVERED |
| RESEARCH | Fresh canonical configurations, measured costs, affected Phase 9 regression/fingerprint handoff | 10-01.3, 10-02.3 | COVERED |
| RESEARCH | Correct BT primary-source comment citation | 10-01.3 | COVERED |
| CONTEXT | D-10-01 original fixture, qualified tools and retained Phase 9 tracer | 10-01.1 | COVERED |
| CONTEXT | D-10-02 continuing real Maple tile/checkpoint | 10-01.1/2, 10-02.1 | COVERED |
| CONTEXT | D-10-03 independent lifecycle and actual integer scope | 10-01.2/3 | COVERED |
| CONTEXT | D-10-04 separate admitted compiled native lane | 10-02.1/3 | COVERED |
| CONTEXT | D-10-05 inherited UI and bounded fixture-specific pacing | 10-02.1/3 | COVERED |
| CONTEXT | D-10-06 confirmed availability, runtime own-window preflight and retained stops | 10-02.1/2/3 | COVERED |
| CONTEXT | D-10-07 exact artifact evidence/negatives/rights/authority | 10-01.1/2/3, 10-02.1/2/3 | COVERED |

Deferred general runtime/ELF/FPU/device/timing/audio/public-release work and Phase
11 recurring-CI placement are excluded as the source decisions require. No
source item is missing from the plan set. This coverage is planning coverage;
execution and independent verification still determine fulfillment.

## Sign-off

- [x] All tasks have automated feedback and meaningful independent expectations.
- [x] Exact same admitted image reaches SDK and native positive paths.
- [x] Lifecycle and changed-seam negative controls execute for their own reason.
- [x] Required unavailable observations remain unavailable; no substituted pass.
- [x] Final validation map/nyquist state refreshed from current evidence.

## Executed sign-off — 2026-11-11 UTC

All six tasks have executed independent feedback; no test scaffold is pending.
Final Release/SAN each execute 21 required suites with current source/artifact
maps and JUnit; total37.574/43.043seconds. Old native run075de7dbfb484ed4855eb611fdf9e29d
passes full UI/audio in61.456seconds including Release; final compiled-native
run c90f0503ef784609b30088214bda5a44 passes all controls in9.867seconds. Actual
profile directories are build-phase9-core and build-phase9-sanitized to preserve
one Release archive and avoid a duplicate canonical run inside the old driver.

Independent SDK/native reviews are clean; UI21/24 retains only unmeasured full
window/capture/audibility limits. No human judgment is substituted for a required
observation. All work/time/output bounds remain active, bootstrap was not renewed,
and the independent phase verifier still owns the final goal/requirement gate.

Independent goal verification subsequently passed4/4 with no unverified behavior
or overrides; the Phase 9 affected-regression follow-up also passes.
