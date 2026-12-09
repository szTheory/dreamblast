---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
plan: "12"
subsystem: verification
tags: [final-check, sanitizer, docs, requirements, line-bound]
status: complete
requirements-completed: [HOLLY-03, SPG-02, SPG-03, VID-01, VID-02, VID-03, VER-02]
commits: 4
plan_head_before: fe91f7e74971365a5d50d39686b9e687013c7410
plan_head_after: 96bedb7
actuals:
  tokens: 40000
  tasks: 3
  commits: 4
key-files:
  modified:
    - docs/verification.md
    - README.md
    - tests/required-controls.json
    - tools/verification.py
    - .planning/REQUIREMENTS.md
    - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-LINE-CHECKS.md
decisions:
  - "Ledger lines follow what the suites print: float lane back to 29/29, Holly encoding crosscheck at 29 guests and 1,180 words; a new pin element records the same bytes."
completed: 2026-12-05
---

# Phase 23 Plan 12: Final checks, public docs and requirements Summary

The Release check and the Debug ASan+UBSan check both pass serially on the final tree, the Core is unchanged at 2,956 lines (limit 3,150, header revision 7), the Holly docs section states what the phase tested, and the seven phase requirements are marked complete.

## Checks (measured, background, serial)

| Check | Result | Wall time | Suites |
|---|---|---|---|
| `DREAMBLAST_BUILD_DIR=build-p23-final sh scripts/check.sh` (first run) | exit 1: control ledger (see deviation 1) | about 108 s | 51 portable and 20 local-toolchain passed |
| same, after the fix and docs | exit 0 | 115 s (portable 93.8 s of tests, local-toolchain 18.7 s) | 51 portable, 20 local-toolchain, all passed |
| `DREAMBLAST_BUILD_DIR=build-p23-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` | exit 0, no sanitizer report | 113 s (portable 86.4 s, local-toolchain 16.8 s) | 51 portable, 20 local-toolchain |

Slowest suite in the final Release run: `holly_mutation_lane` 13.9 s. The sanitizer run started only after the Release run ended; the mutant lane never ran concurrently with either.

## Line bound

`LINE CHECK p23-final: WITHIN total=2956 limit=3150`, validated with `--live`. `git diff --quiet fe91f7e... -- src include` exits 0 (no Core edit after BASE p23-12). The docs bound sentence states 2,956 against a stop of 3,500 and a warning at 3,150, revision 7. No limit was raised. API revision: 7, unchanged since plan 23-08.

## Docs and README

- `docs/verification.md` Holly section: 68-row literal table (22 community-2+, 4 vendor, 4 community-1, 38 declared), current group counts, SPG_STATUS coverage (18 positions at 858 and 859 columns), the 49-row refusal table with its two stop families (17 unsupported-opcode rows; 18 store-fault and 9 load-fault rows; 5 accepted), determinism and the reset postcondition as a declared simplification, TMU-before-SPG order tested from observed entry instants, the frame-row copy (320x240 RGB565 and 640x480 RGB555, memory observation, declared K bit and write control), the compiled video guest and its four controls, the mutation lane (31 of 31 killed, no pending rows, 8 self-controls), the assembler crosscheck as present (29 guests, 1,180 words), the stale native-host evidence statement. Retired claims removed (scan-out rows not existing, crosscheck deferred, no pixel output). Wording is community-grade shared lineage plus the Renesas manual, no hardware measurement; no frame-rate figure.
- `README.md`: the closing delivered-slices sentence names the video-profile guest and its installed/relocated consumer check; the video limit sentence from plan 23-09 was already accurate.

## Requirements and their evidence

| Requirement | Evidence |
|---|---|
| HOLLY-03 | `holly_state` groups stops (1,086 checks, 49-row table incl. scene/program/diagnostic profile rows) and profiles (136); `holly_state_probe` (atomic 268, hidden-splits 52); `holly_metadata` table gate; mutant lane refusal-logic rows |
| SPG-02 | `holly_state` groups status (322, 18 rows at 858/859 columns, independent model via `tools/spg_model.py`), schedule (516), stops (clock-class refusals) |
| SPG-03 | `holly_state` groups determinism (2,084: split at event-1/event/event+1, reset, two interleaved instances, TMU-before-SPG at three level relations), guest (176), split (81); `holly_state_probe` reset and static groups |
| VID-01 | `holly_state` group scanout (14 cases, independent decoder, cross controls); both named rows ship (23-08 decision keep: projection 2,962 under 3,150, final 2,956); format-flip and scene-accepts-vga mutants killed. The K bit and the 640x480 write control word are declared, not sourced |
| VID-02 | group video-timer (518); `video_guest_admission` (12 controls), `video_guest_contract` (installed and relocated, 8 controls), `tools/video_guest.py`, consumer `tests/consumer/video.c` |
| VID-03 | API revision 7 additive pins (`tests/test_api.c`, float pins, bound sentence), profiles group (scene/program/diagnostic refusal rows unchanged), consumer journey in `test_package.py` |
| VER-02 | `holly_mutation_lane` 31 of 31 killed with 8 of 8 self-controls; `tests/test_video_guest.py` controls; `holly_encoding_crosscheck` 29 guests |

## Deviations from Plan

**1. [Rule 1 - Bug] Control ledger drift found by the first full check.** Found during Task 1. The full check failed in the control ledger step with two stale lines: `float_mutation_lane ... killed=31/31` (commit 653783c in plan 23-09 changed the float lane line instead of adding to the Holly lane; the float lane prints 29/29) and `holly_encoding_crosscheck guests=27 words=1088` (plan 23-10 added two guest arrays; the suite prints guests=29 words=1180). Fix: restored the float line, moved the crosscheck line, appended a ledger pin element for the same bytes (607 entries). Files: `tests/required-controls.json`, `tools/verification.py`. Commit ca785cb. No check was weakened; the ledger now equals the printed output.

**2. [Plan wording] p23-final line.** `test_core_bound.py --record ... --live` validates a line that already exists; it does not write one. The line was appended by hand and then validated live.

**3. Plan verify annotations.** The `[HEAD=0 EXPECT==0 ...]` annotations on the check commands did not match observation for the first Release run (exit 1, not 0); after deviation 1 they matched. The other annotations matched.

## Carried facts

- The timer lane anchor was repaired in 888126a after the Phase 22 review fix; the fresh full check here re-establishes the baseline.
- The video guest's TMU0 mutation guard is sensitive to start-side distances but not to a one-instruction change of the TCNT0 load-to-store distance; admission pins that distance from the disassembly.
- Scene-profile native-host evidence hashing `SceneHost.m` is stale and is re-run at final milestone qualification.
- FB_W_CTRL and the K bit for the VGA row are declared, not sourced; the reset postcondition is a declared simplification; the video guest TMU claim is coherence with the declared model plus a community-nominal band, not a measurement.

## Known Stubs

None.

## Threat Flags

None. T-23-23 and T-23-24 mitigated: evidence contract and the forbidden-phrase search pass over docs and README.

## Orchestrator step

Write the fresh-context phase verification to `.planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-VERIFICATION.md` (not an executor step).

## Self-Check: PASSED

Commits 1e937d3, ca785cb, 8bf1caf and 96bedb7 are ancestors of HEAD; both checks exited 0; p23-final validated live; `git diff --quiet` over src and include against BASE p23-12 exits 0.
