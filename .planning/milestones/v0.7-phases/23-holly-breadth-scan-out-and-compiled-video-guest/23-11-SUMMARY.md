---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
plan: "11"
subsystem: video-guest
tags: [tmu0, holly, compiled-guest, consumer, video, controls]
requirements: [VID-02, VER-02]
status: complete
commits: 3
plan_head_before: 85e0f11
plan_head_after: c2db09c3f20061cc31b74fa2e5a0e157f0150257
actuals:
  tokens: 16000
  tasks: 3
  commits: 3
key-files:
  created:
    - tests/fixtures/sh4/video_literals.json
    - tests/test_video_guest.py
  modified:
    - tests/consumer/video.c
    - tools/video_guest.py
    - tests/fixtures/sh4/compiled_video.json
    - tests/test_package.py
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/required-controls.json
    - tools/verification.py
    - tests/fixtures/sh4/holly.json
    - tests/test_holly_metadata.py
    - tests/test_scene_qualification.py
    - docs/verification.md
    - docs/compiled-guest.md
decisions:
  - "The unsupported-profile control asserts stop kind DB_STOP_STORE_FAULT, fault address 0xA05F6930 and the pc of the store in the admitted disassembly; the plan's 0xA05F80CC was stale (the scene profile accepts the display-register stores, the level-6 mask store is the first it refuses)."
  - "The consumer receives distances, divisor and band as arguments from the manifest and the literal file instead of hard-coding them, so the controls can vary the band without a second binary."
---

# Phase 23 Plan 11: Video guest oracles and controls Summary

The compiled video guest now has three independent oracles (C pixel model, Python frame digest, exact TMU0 divisor relation with a community-nominal band), four controls that fail with their own exit codes in both lanes, and two registered local-toolchain suites. The Core is unchanged (`git diff d46c3eb -- src include` and the paced recipe are empty; core stays 2,956 lines).

## What was built

- **Task 1 (a54b2a7):** `tests/fixtures/sh4/video_literals.json` (timer divisor row tied to the TPSC 0 timer literal; band row 3,305,785 to 3,361,345 as arithmetic over a nominal instruction count and a nominal divisor window, tagged declared-simplification, labelled community-nominal, not measured). The consumer bisects budgets on fresh instances (each call at most DB_MAX_BUDGET) for the marker store and each TCNT0 slot store, subtracts the pinned distances, and requires exact equality with the divisor relation (exit 85) and each load-instant difference inside the band (exit 84). `video_guest.py` copies divisor and band into fixture and manifest `timing` fields; admission refuses any difference from the literal file.
- **Task 2 (same commit):** a pure-Python frame model pins the SHA-256 of the frame of count 3 (`7d814205...ffcd34`); `verify-positive` hashes the consumer-written frame in each lane against it. `verify-controls` runs the four controls in both lanes. Tasks 1 and 2 landed in one commit because both edit the same lines of the consumer and tool.
- **Task 3 (c2db09c):** `tests/test_video_guest.py` (admission group, 12 counted controls), `video_guest_admission` and `video_guest_contract` in CMake, `required-suites.json`, `required-controls.json` (8 CONTROL lines + 2 PASS lines), `holly.json` tiers, one new LEDGER_PINS element (607 entries), the inventory sentence (71 suites: 51 portable, 20 local-toolchain) and a `docs/compiled-guest.md` section.

## Controls (both lanes, code and reason prefix asserted)

| Control | Exit | Reason prefix |
|---|---|---|
| wrong-value (one expected pixel literal changed) | 81 | semantic_mismatch |
| unsupported-profile (same image, scene profile) | 82 | guest_failure, `stop=DB_STOP_STORE_FAULT fault=a05f6930 pc=8c010024` |
| no-tick (SR word patched to 0x400000F0) | 83 | missing_output |
| wrong-band (625-line-scaled band 3,935,458 to 4,001,601) | 84 | band_mismatch |

Installed and relocated lanes each print four `CONTROL video ...` lines; `PASS: video_guest_contract installed relocated controls=8/8`.

## Measured results

- Exact timer relation holds in both lanes: TSTR store index 37 (equals the pinned distance), TCNT0 load indexes 1,652,476 / 4,989,144 / 8,325,810, stored counters 4294864018 / 4294655476 / 4294446935, all equal to the relation at their load instants.
- Per-frame differences 3,336,668 and 3,336,666 (average 3,336,667; the Core implements 3,336,666 or 3,336,667 per frame, the entry follows its event by one or two spin-loop instructions), both inside the band.
- Frame digest equal to the Python model in both lanes; lane frames identical.
- verify-positive with a core build: 12.6 s; verify-controls: 3.7 s; video_guest_admission 0.95 s; video_guest_contract 4.2 s (timeout 30 s). Bisection cost is small (a few seconds).
- Portable ctest (Release, build-p23): 51 of 51 passed. Local-tier selection (build-p23-local, Release, full tier): installed_consumer, holly_provenance, harness_contract, scene_qualification_contract, tier_contract, evidence_contract, throughput_contract, video_guest_admission, video_guest_contract all passed (9 of 9).

## Deviations from Plan

**1. [Rule 1 - Bug] Stale fault address.** The plan named 0xA05F80CC as the first non-scene store. Measured: the scene profile accepts the display-register stores; the first refused store is the level-6 mask register 0xA05F6930 at pc 0x8c010024, confirmed from the admitted disassembly (the tool now derives the pc from the disassembly). The orchestrator had flagged this number as possibly stale.

**2. [Scope] Argument-passing design.** Distances, divisor and band reach the consumer as command-line arguments (from `consumer_args` in the tool), and `tests/test_package.py` was modified to pass them in the journey. The report schema gained `tstr_index`, `load_indexes`, `counters`, `differences`, and the tool re-checks the relation and band from the report independently.

**3. [Limit of the check] Off-by-one sensitivity.** A pinned distance changed by one instruction fails the consumer only on the start side (tstr_index and tstr_to_marker give exit 85). A one-instruction change of `tcnt_load_to_store` does not fail the consumer with three samples (the divisor of 16 makes the stored counter insensitive unless a load instant sits on a divisor boundary); that distance is pinned by admission from the admitted disassembly and the admission control `changed-pinned-distance` refuses a change. The plan's mutation guard on verify-positive is therefore met for the start-side distances, not for the load-to-store distance.

**4. [Scope] Plan verify annotations.** The `[HEAD=...]` annotations were not exercised as such; the plan's commands were run (admit, verify-positive, verify-controls, the local-tier ctest selection, the BASE diff check) and passed. `verify-positive` prints an `OBSERVED` line per lane with the instants, counters and differences. The JOURNEY video lines come from test_package.py and are not part of the required ledger; the plan's gates did not rely on them.

## Known Stubs

None.

## Threat Flags

None. The patched control images are refused or detected as designed (T-23-21); the relation uses exact instants and the timer divisor only, and the band is labelled community-nominal (T-23-22).

## Self-Check: PASSED

Commits a54b2a7 and c2db09c (and base d46c3eb) exist; tests/fixtures/sh4/video_literals.json and tests/test_video_guest.py exist; git diff against BASE p23-11 over src, include and the paced recipe is empty.
