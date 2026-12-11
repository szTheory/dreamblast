---
phase: 29-claim-table-debt-and-exact-artifact-closeout
fixed_at: 2026-12-10T22:10:00Z
review_path: .planning/phases/29-claim-table-debt-and-exact-artifact-closeout/29-REVIEW.md
iteration: 1
findings_in_scope: 9
fixed: 9
skipped: 0
status: all_fixed
---

# Phase 29: Code Review Fix Report

**Fixed at:** 2026-12-10
**Source review:** `.planning/phases/29-claim-table-debt-and-exact-artifact-closeout/29-REVIEW.md`

## Fixed Issues

### CR-01: Public overclaim that the native lane corroborates display

**Files modified:** `docs/verification.md`
**Applied fix:** The first claim-table row now says the separate background native lane "corroborates only that a visible own window holds the admitted image; it captures no display pixels and is never a canonical or pixel proof." It no longer claims display corroboration.

### WR-01: Retired-work ordering and missing provenance suite

**Files modified:** `docs/verification.md`
**Applied fix:** The row now states the descriptor/stride/offset/source revision are checked before the byte comparison and the retired workpoint after it, and names both `pvr_test_card_contract` and `pvr_test_card_provenance`.

### WR-02: "Scene profile unchanged" attributed to the wrong tests

**Files modified:** `docs/verification.md`
**Applied fix:** The fourth row now claims "no file under `src/`, `include/` or `loader/` changed" and cites `core_bound`, `elf_loader_bound` and the empty diff at FINAL REF.

### IN-01: Portable controls pinned full-only

**Files modified:** `tests/required-controls.json`, `tools/verification.py`
**Applied fix:** The probe-coordinate and header-profile controls moved to `["portable","full"]`; a new `LEDGER_PINS` element pins the 661-entry ledger (`267abffb…`).

### IN-02: Dead `copyProviderFrame:length:` method

**Files modified:** `tools/macos/testcard_selftest.m`
**Applied fix:** Removed the unused method; the direct `DBSceneHostCopyProviderFrame` calls remain.

### IN-03: Unused `NATIVE_JSON_MAX`

**Files modified:** `tools/check_test_card_host.py`
**Applied fix:** Removed the constant.

### IN-04: Unused `work` local

**Files modified:** `tools/check_test_card_host.py`
**Applied fix:** Renamed the unused unpack target to `_work`.

### IN-05: STATE archive called "verbatim"

**Files modified:** `.planning/STATE.md`, `.planning/milestones/v0.9-STATE-HISTORY.md`
**Applied fix:** STATE.md now says "archived" rather than "verbatim"; the historical bootstrap boundary line is preserved in the archive.

### IN-06: README named as a changed public-text file

**Files modified:** `.planning/phases/29-claim-table-debt-and-exact-artifact-closeout/29-DISPOSITION.md`
**Applied fix:** The review scope now names `docs/verification.md` and records README as read and clean.

## Verification

- `validate_ledger_pin` → `267abffb2dd7`, 661 entries.
- `tests/test_pvr_test_card_fixture.py` → PASS.
- `tests/test_pvr_test_card_contract.py` → PASS, nine controls.
- `tests/test_scene_qualification.py` → 22 tests OK.
- `tests/test_evidence_contract.py` → ledger 16/16, public 4/4, public-files clean.

## Scoped re-review

The nine findings were re-read against the edited sources after the fixes. CR-01's overclaim is gone; both claim-accuracy warnings now name the correct suites and ordering; the two portable controls are required by the canonical portable check; the dead code and unused symbols are removed; the archive wording and README scope are corrected. No new critical or warning finding was introduced by the fixes. The only remaining review items are the six Info findings that were out of the fix scope; they are recorded in the disposition ledger and deferred with triggers in `29-DISPOSITION.md`.
