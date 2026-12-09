---
phase: 22-holly-tracer
fixed_at: 2026-12-05T00:00:00Z
review_path: .planning/phases/22-holly-tracer/22-REVIEW.md
iteration: 1
findings_in_scope: 4
fixed: 2
skipped: 2
status: partial
---

# Phase 22: Code Review Fix Report

**Source review:** .planning/phases/22-holly-tracer/22-REVIEW.md
**Verification:** main checkout (no worktree), Release build in build-p22.

## Fixed Issues

### WR-01: db_read_memory had no explicit refusal for DB_MEMORY_HOLLY

**Files modified:** `src/dreamblast.c`
**Commit:** 8be1265
**Applied fix:** the existing SYSTEM refusal now also refuses DB_MEMORY_HOLLY, as an in-place edit of one line.
The Core stays at 2,938 lines, so docs/verification.md and 22-LINE-CHECKS.md are unchanged. Host refusal with
the buffer unchanged is already asserted by the holly_state observer row (reads of ISTNRM and SPG_STATUS), so
no test was added. Flagged as a logic change: requires human verification.

### IN-02: Planning identifiers in public test comments

**Files modified:** `tests/test_holly_state.c`
**Commit:** ad388ff
**Applied fix:** "Phase 22 Holly suite" became "Holly suite" and the four "Plan 22-0x groups" banners became
"Groups". No other public file carries these identifiers. holly.json pins the table arrays, not the suite text,
so no pin changed.

## Skipped Issues

### WR-02: Core-size guard stop raised to 3,500

**File:** `tests/test_core_bound.py`
**Reason:** declined. 3,500 is the roadmap's own milestone stop, chosen by the owner. The stricter 3,117 phase
stop is still enforced in record mode.

### IN-01: TMU0 path repeats the interrupt entry inline

**File:** `src/db_cpu.c`
**Reason:** declined. The inline TMU entry statement is pinned by mutation anchors in float_pins.json, so
changing it would break the pins.

## Checks

model, provenance (all), core_bound (2,938 lines), float_pins, evidence_contract, tier_contract and holly_state
all passed.

---

_Fixer: Claude (gsd-code-fixer)_
