---
phase: 22-holly-tracer
plan: "01"
subsystem: testing
tags: [holly, spg, provenance, literal-table, core-bound]
requires:
  - phase: 21-integer-breadth-closeout
    provides: frozen Core at 2,767 lines, the timer literal table and the evidence ledger
provides:
  - Core bound moved to a 3,500 stop with a 3,150 warning, new stages p22-gate, p22-tracer, p22-final
  - tests/fixtures/sh4/holly_literals.json, the one Holly and SPG literal table (60 rows)
  - holly_provenance, a registered portable suite with 14 counted planted-wrong controls
affects: [22-02, 22-03, 22-04, 22-05, 22-07]
actuals:
  tokens: 27000
  tasks: 3
  commits: 3
plan_head_before: 088ab4fa430994ed8eca4a828de43d34ea905ac8
plan_head_after: 463e7df7c29ed86ddbe5e860e6a4a992541409b2
key-files:
  created:
    - tests/fixtures/sh4/holly_literals.json
    - tests/test_holly_metadata.py
    - .planning/phases/22-holly-tracer/22-LINE-CHECKS.md
  modified:
    - tests/test_core_bound.py
    - docs/verification.md
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/required-controls.json
    - tools/verification.py
    - tests/test_scene_qualification.py
key-decisions:
  - "Legacy stage tables stay frozen on 3,150 and 2,835; the new constants STOP22 and WARN22 drive the default mode, the public sentence and the new stages."
  - "The out-of-slice conflict rows are graded declared and name the stop test they become; naming differences that leave the address undisputed stay in the slice as a note."
status: complete
---

# Phase 22 Plan 01: Holly literal table and Core bound Summary

The Core bound is now 3,500 with a 3,150 warning, one graded Holly and SPG literal table with sources, lineages and derivations exists before any Core edit, and its provenance suite is a registered portable suite. No file under src or include changed.

## Tasks

| Task | Commit | Result |
|---|---|---|
| 1. Bound 3,500 / 3,150 and phase stages | 05990d5 | `PASS: core_bound lines=2767 stop=3500 warn=3150`; p22-gate line recorded and validated with --live |
| 2. Literal table and provenance group | 7f2d45f | 60 rows, 14 planted controls refused each for its own reason |
| 3. Register holly_provenance | 463e7df | inventory 65 suites (48 portable, 17 local-toolchain), ledger pin appended (500 entries) |

## What was built

- **Bound.** STOP22 3500, WARN22 3150, HOLLY_BASE 2767, HOLLY_STOP_RULE 350; stages p22-gate (2767), p22-tracer and p22-final (3117) use the integer rule with no projection. Counted controls cover 3501 refused, 3500 and 3151 warned, 3150 not warned, gate at 2767 and 2768, tracer at 3117 and 3118, a wrong limit and a stale total. The single public sentence in docs/verification.md states 3,500 and 3,150; the later float-evidence prose is dated as the figure when that work closed.
- **Linux portable limit constant.** `CORE_LIMIT` in tools/linux_portable.py and its test stay unchanged (the Core is still 2,767); the Linux portable record owns that constant. No plan in this phase raises it or any other line limit.
- **Table.** 60 rows: 10 addresses, 8 bit and field rows, 5 semantics, 11 delivery, 13 clock and schedule, 7 guest words, 1 symmetric control, 5 conflicts. Each row has id, derived name, subject, grade, source keys, one locator per key, value, in_slice, conflict, stop_test, reuses and a note with the by-hand derivation. The claim sentence, the three not-claimed phrases, the independence limit and the lineage definition (A: C N L K, B: M F W X, V: R, itself declared) sit in the header.
- **Re-reads.** On 2026-12-05 I re-read, at the pinned revisions, KallistiOS asic.h, video.c, video.h and pvr_regs.h, NetBSD sysasic.c and pvr.c, Linux irq.c and sysasic.h, and the Comstedt PowerVR page. Locators carry line numbers. The Comstedt register diagrams are images, so bit positions on that page come from the recorded ledger, while the NetBSD shifts and the KallistiOS field writes are re-read. R and the four emulator keys M F W X are marked `ledger-only` (emulator source is deliberately not read).
- **Provenance table group.** Strict JSON loader, exact header and row field sets, grade and lineage rules, emulator keys never alone, bit 3 and bit 4 rows need keys from both lineages, conflict rows leave the slice, asymmetric line pairs with hexadecimal decode check, aligned addresses inside the two register windows, reused timer ids, forbidden phrases only inside not_claimed, and a pinned list of 60 required names. `--group provenance` runs every group that exists; later plans add groups.
- **Registration.** ctest name holly_provenance in CMake (listed under a fresh portable configure), required-suites.json (required and portable only), scene qualification sets, inventory sentence, 14 control lines and the tier contract PASS line in the ledger, and one appended LEDGER_PINS element (digest 8e80c161..., 500 entries).

## Deviations from Plan

None that change scope. Small choices inside the plan's discretion:

- **Row field set** adds `stop_test` (null unless out of slice), `reuses` (empty unless the row reuses a timer row) and an optional `control_only` flag, so the field set is fixed for every row.
- **Naming conflict rows** (ISTEXT and ISTERR name difference) stay in the slice with the difference recorded in the note, because the lint requires an in-slice row to have no conflict and the address is not in dispute.
- **Delivery pin rows** (level 6, 4, 2) are graded community-2+ rather than vendor: the register-group-to-pin link is community-sourced and the weaker link sets the grade; the pin-to-level and INTEVT link is cited to the manual.
- Added an extra lint check (a row outside the pinned required list is refused) and a hexadecimal-to-line-pair decode check; both are beyond the plan list.

## Findings for later plans

- Bit 3 and bit 4 rest on KallistiOS names (re-read) plus the NetBSD and Comstedt field names, with the emulator keys ledger-only. This is the owner-ruled reading (KallistiOS plus at least one emulator, independence unproven). The association of bit 3 with the low field is read from KallistiOS naming together with the line values it writes; no source states it in one sentence apart from the emulators. Plan 22-03 should judge exactly this.
- KallistiOS video.c writes the VGA vblank-in line as 260 shifted left by one (520), and its mode table holds 21 and 260; the distance rows (499 and 239 lines) are graded community-1 on that single lineage.
- guest-fb-r-ctrl-store is 0x00000005 (clock-double bit clear). The design note in the research record says a later Core refusal of SPG_LOAD while that bit is clear is possible; the table claims no meaning for the word, so plan 22-05 must decide whether the guest stores it before or after SPG_LOAD or relax that refusal.

## Known Stubs

None.

## Threat Flags

None. No network endpoint, auth path or trust-boundary file access was added; the source reads fetched third-party text to the scratchpad only and no text was copied into the repository.

## Self-Check: PASSED

- tests/fixtures/sh4/holly_literals.json, tests/test_holly_metadata.py, 22-LINE-CHECKS.md exist.
- Commits 05990d5, 7f2d45f, 463e7df are ancestors of HEAD.
- `git diff --quiet 088ab4f -- src include` is clean (the plan names ff992ec, an ancestor with identical src and include).
