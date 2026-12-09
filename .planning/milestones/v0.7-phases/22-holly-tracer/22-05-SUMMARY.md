---
phase: 22-holly-tracer
plan: "05"
subsystem: core
tags: [holly, spg, vblank, video-profile, interrupt, tracer]
requires:
  - phase: 22-holly-tracer
    provides: literal table, schedule model, stop rule gate PASSED, example write log (22-01 to 22-04)
provides:
  - src/db_holly.c, the private Holly interrupt status and declared SPG schedule unit
  - the private video profile id (scene plus Holly), guest side only
  - tests/test_holly_state.c group tracer with a recorded red run committed before any src edit
  - p22-tracer line check, Core total 2,938
affects: [22-06, 22-07, 22-08, 22-09, 22-10]
actuals:
  tokens: 9500
  tasks: 2
  commits: 2
plan_head_before: 57057f3d8bf402942a0a7824032858ec18f0551f
plan_head_after: 27514170d98bdca53390a098822d997f4a0a5def
key-files:
  created:
    - src/db_holly.c
    - tests/test_holly_state.c
  modified:
    - src/db_internal.h
    - src/dreamblast.c
    - src/db_cpu.c
    - CMakeLists.txt
    - tests/test_timer_probe.c
    - tests/test_system_probe.c
    - tests/test_audio_counter.c
    - tests/fixtures/sh4/holly_literals.json
    - tests/test_holly_metadata.py
    - docs/verification.md
    - .planning/phases/22-holly-tracer/22-LINE-CHECKS.md
key-decisions:
  - "Holly state is one nested private struct db_holly in db_machine; the public header and every public struct are untouched, the API revision stays 6."
  - "The guest stores FB_R_CTRL (5, clock-double bit clear) first and writes SPG_LOAD last; the Core has no refusal tied to that bit, so no guest ordering constraint arose."
  - "Stray bits are refused on both SPG_VBLANK_INT and SPG_LOAD (bits outside 9..0 and 25..16) while the SPG is not running; a LOAD checks both programmed lines against its vcount, a VBLANK_INT written before the LOAD is accepted."
requirements-completed: []
status: complete
---

# Phase 22 Plan 05: Holly tracer Summary

One unmasked level-6 vblank now travels profile, register window, declared SPG schedule, ISTNRM latch, level selection and the existing exception entry to a counting RAM handler through the public API, and the host cannot read any Holly register.

## Tracer result

Nine calls of 1,000,000 retired instructions on the private video profile: the RAM counter reads **0, 1, 1, 1, 2, 2, 2, 2, 3** after calls 1 to 9, exactly the hand-derived table (events at retired 1,652,462, 4,989,129 and 8,325,795; nearest call-boundary margin 10,867). The handler recorded INTEVT H'320 at its first entry. The twin with the IML6 NRM data halfword patched to zero counts 0 on every call (bit 4 and bit 3 are latched, never delivered). `db_read_memory` of ISTNRM and SPG_STATUS returns a non-OK status and leaves the buffer unchanged. `GROUP tracer pass checks=103`, also clean under address and undefined-behaviour sanitizers.

## Tasks

| Task | Commit | Result |
|---|---|---|
| 1. Tracer group, red run recorded | 13c975b | Red run: exit 1, first line `FAIL group=tracer row=create ... db_create(SUITE_VIDEO_PROFILE...)`; `git diff` of src and include empty at that commit; red_run block linted by holly_provenance |
| 2. Core wiring | 2751417 | Tracer group green; provenance gate, model and table groups pass; float pins (45 anchors) pass; 22 regression ctest entries pass; header diff empty |

## Core line total

Measured 2,938 total (src plus include, `src/db_holly.c` added to the index first) against the 3,117 stop rule: +171, inside the +250 target (3,017). `LINE CHECK p22-tracer: WITHIN total=2938 limit=3117` is recorded and validated with `--live`; the one public sentence in docs/verification.md states 2,938 in the same commit. No limit constant changed. No WARN.

## Design as built

- `src/db_holly.c` (102 lines): nine-word address map, `spg_time` (anchor plus the ceiling of pixels times 200 over 27 in uint64_t, disarms at overflow), `spg_line` closed form, level selection from ISTNRM against the three masks, a refresh that keeps wake at 0 while a status bit is also unmasked, a catch-up loop that advances one frame per absorbed or latched event, read, write with validate-before-mutate refusals, reset.
- Core insertion: a Holly block ahead of the unchanged TMU block. It fires TMU0 first when due, then Holly, accepts only with no delayed branch, BL clear, level above IMASK and level at least the TMU0 candidate (`tmu_level` in dreamblast.c); the entry goes through a separately worded static helper, so the three anchored TMU statements are byte-identical and occur exactly once.
- Profile: `db_get_profile` takes the private id, the scene, program and diagnostic `unsupported` strings are unchanged (baseline digests pass); the video string drops the Holly interrupt-controller, vblank and plain TMU0-interrupt tokens and adds the eight new declared tokens. `db_create` sets scene and video; Holly words resolve only for the video profile, only with allow_system, so the host observer refuses them.
- Probes: `db_holly.c` is in `DREAMBLAST_CORE_SOURCES` and in the three textual-include probes.

## Deviations from Plan

**1. [Rule 3 - Blocking] Red-run command needed the generated header directory**
- **Found during:** Task 1. `src/dreamblast.c` includes the generated build header, so the plan's command fails to compile without `-Ibuild-p22/generated/Release`.
- **Fix:** configured the ignored build-p22 directory once and added that include directory; recorded in the red_run command. The recorded failure is unchanged in kind (the video id refused by `db_create`).

**2. [Rule 1 - Bug] Handler decode form**
- **Found during:** Task 2 first green attempt. `cmp/eq` is not decoded in the scene profile, so the handler's first-entry test stopped with an unsupported opcode.
- **Fix:** the handler tests the pre-increment counter with `tst r1,r1` (a scene row) before the add, then branches with `bf`. Only guest words changed; expectations and the layout are unchanged. The committed red run came from the earlier guest text, so its printed line number (200) is one less than the final file's; the failure and its meaning are the same.
- **Files modified:** tests/test_holly_state.c. **Commit:** 2751417.

**3. [Rule 2 - Missing critical] LOAD value validated like VBLANK_INT**
- A SPG_LOAD value with bits outside 9..0 and 25..16 is refused as well (the plan lists the stray-bit rule for SPG_VBLANK_INT only), so a bounded guest value cannot silently truncate. Plan 22-06's negative rows do not use such a value.

**4. holly_write helper factored as spg_accept** (one static helper keeps the refusal table in one place); not a scope change.

**Total deviations:** 4 (1 blocking build fix, 1 guest bug, 1 added validation, 1 refactor). **Impact:** none on scope or on the owner-approved insertion design.

## Decisions for later plans

- FB_R_CTRL is stored as 5 before SPG_LOAD and the Core has no refusal tied to the clock-double bit; if a later plan adds one, the guest order or the refusal must be decided then.
- `video.s` (22-04) never writes SPG_LOAD or SPG_VBLANK_INT, so it is not a counter for this path; the tracer guest is original.
- Suite not yet registered in the build; plan 22-06 adds the ctest entry, inventory, controls ledger and counts.

## Known Stubs

None.

## Threat Flags

None beyond the plan's register: the nine words are refused for the host observer, writes validate before mutating (T-22-13), arithmetic disarms at 64-bit overflow (T-22-15), and the catch-up loop is bounded by the per-call budget (T-22-12).

## Self-Check: PASSED

- src/db_holly.c, tests/test_holly_state.c, this SUMMARY exist; commits 13c975b and 2751417 are ancestors of HEAD.
- Red-run commit precedes the first src edit; `git diff --quiet ff992ec -- include` clean (API revision 6).
- Deletion check on the Core commit: none.
