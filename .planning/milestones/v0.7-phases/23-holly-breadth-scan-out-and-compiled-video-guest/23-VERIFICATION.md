---
phase: 23-holly-breadth-scan-out-and-compiled-video-guest
verified: 2026-12-05T00:00:00Z
status: passed
score: 5/5 must-haves verified
covered_files:
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-01-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-01-SUMMARY.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-02-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-02-SUMMARY.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-03-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-03-SUMMARY.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-04-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-04-SUMMARY.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-05-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-05-SUMMARY.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-06-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-06-SUMMARY.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-07-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-07-SUMMARY.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-08-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-08-SUMMARY.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-09-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-09-SUMMARY.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-10-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-10-SUMMARY.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-11-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-11-SUMMARY.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-12-PLAN.md
  - .planning/phases/23-holly-breadth-scan-out-and-compiled-video-guest/23-12-SUMMARY.md
  - docs/verification.md
  - include/dreamblast/dreamblast.h
  - src/db_holly.c
  - src/dreamblast.c
  - tests/consumer/video.c
  - tests/test_holly_mutation_lane.py
  - tests/test_holly_state.c
  - tools/video_guest.py
covered_digest: "v4:sha256:3fb557da1767e8db0c8e97d716157248e6761c0c9973902107e3f67fc11140d0"
behavior_unverified: 0
overrides_applied: 0
---

# Phase 23: Holly Breadth, Scan-Out and Compiled Video Guest Verification Report

**Phase Goal:** every access outside the modelled Holly and SPG slice stops cleanly, interrupt and line state are deterministic, and an original compiled C video guest counts frames through the installed SDK.
**Status:** passed. **Re-verification:** No.

## Observable Truths

| # | Truth (ROADMAP success criterion) | Status | Evidence |
|---|---|---|---|
| 1 | Refusal table and SPG_STATUS | VERIFIED | `src/db_holly.c` `holly_write`/`spg_accept` refuse HBlank-class and mask bits outside 3,4, ISTEXT/ISTERR (read as 0, writes refused), STATUS writes, non-progressive LOAD (vcount must be 524), bit 23 clear before LOAD, different LOAD or VBLANK_INT while running; `write_bus` refuses clock-bit change while running. Sub-word/unaligned: `translate` requires width 4 for Holly words. `spg_line` masks to 10 bits (bits 10+ zero). `holly_state` stops group 1,108 checks passed; independent model `tools/spg_model.py` (holly_model PASS literals=63 controls=8). |
| 2 | Determinism and TMU-before-SPG | VERIFIED | `holly_state` determinism group (split at event-1/event/event+1, reset, two interleaved instances, TMU-before-SPG from observed entry instants at three level relations); `holly_state_probe` passed; order documented in `docs/verification.md` ("Order at a shared boundary"). Frame guest across the 1 M budget: guest/split groups pass. |
| 3 | Scan-out named formats | VERIFIED | `frame_rows[]` in `src/dreamblast.c` holds 320x240 RGB565 and 640x480 RGB555 rows, video profile matches either, scene profile only the first; bit 23 masked. scanout group (14 cases, independent decoder, swap cross controls) passed. Interlace/SOF2/borders/alias window stay stops (rows in stops table, no matching frame row). |
| 4 | Compiled C video guest, installed and relocated | VERIFIED | `video_guest_admission` 12/12 and `video_guest_contract` (10 controls, installed and relocated) passed on my re-run (local toolchain build). Controls include wrong-expected-value, unsupported-profile, wrong-divisor, wrong-band. TMU0 cross-check is a one percent band around the model frame length, independent of the declared ratio. |
| 5 | Superset profile, API additive, mutant lane | VERIFIED | `db_get_profile` adds the video profile on top of scene; scene/program/diagnostic refusal rows in profiles group unchanged; `db_reset` calls `holly_reset` and keeps the profile. `DB_API_REVISION` is 7 (`api_contract` passed); `git diff 96bedb7 HEAD -- src include` is empty. `holly_mutation_lane` passed (32/32 killed, 8/8 self-controls; ROADMAP said about 22, retained 32 exceeds it). |

## Re-run checks (background, Release build-p23 and build-p23-local)

holly_mutation_lane, holly_state, holly_state_probe, holly_provenance, evidence_contract, core_bound, api_contract, tier_contract: all passed. holly_model (63 literals, 8 controls), holly_metadata, video_guest_admission, video_guest_contract: passed. Core is 2,956 lines (limit 3,150, stop 3,500). I did not re-run the full `scripts/check.sh`; the executors' Release and ASan+UBSan exit-0 results are carried as reported, not measured by me.

## Requirements Coverage

HOLLY-03, SPG-02, SPG-03, VID-01, VID-02, VID-03, VER-02: all SATISFIED. Each is marked `[x]` and "Complete" in `.planning/REQUIREMENTS.md`; evidence above and in 23-12-SUMMARY supports each. No orphaned requirements.

## Known limits (recorded, not gaps)

- Evidence is community-grade shared lineage plus the Renesas manual; no hardware measurement. Not upgraded.
- FB_W_CTRL and the K bit for the VGA row are declared, not sourced.
- The reset postcondition is a declared simplification.
- The TMU0 cross-check does not detect a one-instruction change of the load-to-store distance; admission pins it from the disassembly rather than the consumer.
- The Phase 22 full check pre-dated its review fix (repaired in 888126a); the fresh Phase 23 check re-established the baseline.
- Native-host evidence hashing SceneHost.m is stale until final milestone qualification.
- IN-01 (redundant `running == 0` conjunct at `src/db_holly.c:81`) declined; harmless.
- `holly_literals.json` still carries two older frame-rate mentions (a negated `not_claimed` entry and a source anchor); the new scan covers only the video fixtures. Open for an owner decision.

## Anti-patterns

No TBD/FIXME/XXX debt markers evaluated as blockers; no stubs found in `src/db_holly.c`. Gaps: none. Human verification: none required (all automated).

_Verifier: Claude (gsd-verifier)_

## Fingerprint refresh note (2026-12-05)

This report was written before Phase 24 plans changed files it covers. The `covered_digest` was refreshed on 2026-12-05 against the retained final evidence of Phase 24 (FINAL REF 13f2315). No fresh verifier run took place, no test, lane or build was re-run for this note, and the verdict and score are unchanged.

**Covered files that changed after this report** (as listed by `verification.status`):
- `docs/verification.md`, `tests/test_holly_mutation_lane.py`, `tests/test_holly_state.c`: the Phase 24 outside gate (13 added mutants, 45 total), review fixes and public counts.
- `src/dreamblast.c`: the single Phase 24 Core commit 618f5d4 (video profile only).

**Figures quoted in this report that are now historical, not regressions:**
- Figures quoted in this report that changed: Core size 2,956 is now 3,003 lines; the Holly mutation lane 32/32 is now 45/45; the suite inventory 71 is now 73 (52 portable, 21 local-toolchain).
- API revision 7 is unchanged.

The final evidence is `24-VERIFICATION.md` and `24-CLOSURE.md` in the Phase 24 directory.
