---
phase: 22-holly-tracer
plan: "02"
subsystem: testing
tags: [spg, schedule-model, provenance, hand-derived-literals]
requires:
  - phase: 22-holly-tracer
    provides: the Holly and SPG literal table and the holly_provenance suite (plan 22-01)
provides:
  - tools/spg_model.py, a closed-form integer-only SPG event, STATUS, IRL and acknowledge model
  - tests/test_holly_model.py, 60 hand-derived literals, a pinned eight-frame event table and 7 named controls
  - provenance group model (9 controls) and 9 appended ledger lines with one appended pin
affects: [22-05, 22-06, 22-07]
actuals:
  tokens: 14000
  tasks: 2
  commits: 2
plan_head_before: 0e7e05b08d13e5b83d834a2c49d523165679e559
plan_head_after: 00f0569dd607295a28897740f864d8a3c28e8704
key-files:
  created:
    - tools/spg_model.py
    - tests/test_holly_model.py
  modified:
    - tests/test_holly_metadata.py
    - tests/required-controls.json
    - tools/verification.py
key-decisions:
  - "The model returns offsets from the anchor; absolute() adds the caller's anchor using the table's anchor offset, which is what the anchor-offset-zero control exercises."
  - "The pinned eight-frame digest was fixed only after the hand-derived frames 0 to 2 and frame 7 matched and an independent exact-fraction recomputation of all 32 rows agreed."
status: complete
---

# Phase 22 Plan 02: Independent SPG schedule model Summary

A second, closed-form calculation of the vblank schedule now exists and is pinned before any Core edit. It reads only the clock, wrap and anchor rows of the literal table, uses integers only, and runs inside the registered holly_provenance suite. No file under src or include changed.

## Tasks

| Task | Commit | Result |
|---|---|---|
| 1. Model and hand-derived self-test | 96dd8b5 | `PASS: holly_model literals=60 controls=7`; imports json and pathlib only; no real-number or math token |
| 2. Provenance model group, ledger lines, pin | 00f0569 | `GROUP model pass controls=9` and `GROUP table pass` in one run; ledger 509 entries, new pin 7d94aee0...; ledger, public, tier and core_bound checks pass |

## What was built

- **Model.** split_load, split_vint, frame and line pixels, event_offset as a negated floor division ceiling, events over any number of frames, absolute, status_line, irl_level, intevt_for and ist_clear (bits 3 and 4 only). A Constants object with replace() lets controls pass altered clock, wrap and anchor values.
- **Literals.** Twelve event offsets for pairs A (in 260, out 21) and B (in 520, out 21) over frames 0 to 2, each with its pixel multiplication, times-200 and divide-by-27 remainder written by hand; STATUS at the first line boundary (6,355 gives line 0, 6,356 gives line 1) and at the frame wrap (3,336,666 gives 524, 3,336,667 gives 0); line change equals event offset for both event lines; the 499-line and 239-line distances as pixel counts, with the retired distance for 499 lines being 3,171,422 or 3,171,423 depending on the ceiling; IRL, INTEVT and clear cases; the symmetric pair.
- **Pin.** SHA-256 of the sorted compact JSON of [pair, frame, bit, offset] rows for pairs A and B over eight frames is a literal in the test (d5823273...).
- **Controls.** wrap-no-extra, floor-not-ceiling, swapped-fields, swapped-bits, anchor-offset-zero, table-hash-perturbed, symmetric-trap (each refused for its own reason), plus planted-table-wrap-changed and planted-model-import in the provenance model group.

## Deviations from Plan

None that change scope. The self-test's run() takes an optional parsed table so the provenance suite can plant a changed wrap row; events() takes an optional offset function so the floor control can swap only the rounding.

## Known Stubs

None.

## Threat Flags

None. Standard library only, no network, no new file access beyond reading the one table.

## Self-Check: PASSED

- tools/spg_model.py and tests/test_holly_model.py exist; commits 96dd8b5 and 00f0569 are ancestors of HEAD.
- `git diff --quiet ff992ec -- src include` is clean; core_bound reports 2,767 lines.
