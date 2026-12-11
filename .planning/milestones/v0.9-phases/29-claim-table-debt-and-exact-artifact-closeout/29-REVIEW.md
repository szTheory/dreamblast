---
phase: 29-claim-table-debt-and-exact-artifact-closeout
reviewed: 2026-12-10T21:58:00Z
depth: standard
files_reviewed: 18
files_reviewed_list:
  - CMakeLists.txt
  - docs/verification.md
  - tests/fixtures/sh4/pvr_test_card.json
  - tests/fixtures/sh4/test_card_pattern.json
  - tests/required-controls.json
  - tests/required-suites.json
  - tests/test_pvr_test_card.c
  - tests/test_pvr_test_card_contract.py
  - tests/test_pvr_test_card_fixture.py
  - tests/test_scene_qualification.py
  - tools/check_test_card_host.py
  - tools/encode_pvr_test_card.py
  - tools/macos/CMakeLists.txt
  - tools/macos/SceneHost.h
  - tools/macos/SceneHost.m
  - tools/macos/testcard_selftest.m
  - tools/test_card_oracle.py
  - tools/verification.py
findings:
  critical: 1
  warning: 2
  info: 6
  total: 9
  necessity: 0
status: issues_found
---

# Phase 29: Code Review Report

**Reviewed:** 2026-12-10T21:58:00Z
**Depth:** standard
**Files Reviewed:** 18
**Status:** issues_found

## Summary

This is the independent closeout review of the product diff since the v0.8 tag
(`459cc5a09756dd093b208a956a53eb6be67dd98b`). The mechanical invariants hold:
the required inventory is exactly 80 suites = 58 portable + 22 local-toolchain
(disjoint, union covers the full list); the last `LEDGER_PINS` element
`049ef58f…b75c` equals the raw `tests/required-controls.json` bytes and the live
661 entries; both test-card suites are registered with a shared 60-second
timeout; all six Phase 28 Info fixes are present and their negative assertions
fire (verified by running `tests/test_pvr_test_card_fixture.py` and
`tests/test_scene_qualification.py`); every claim-table row names a suite in the
canonical portable inventory; and there is no `src/`, `include/` or `loader/`
change, the public API revision is 8, and no remote branch or `v0.9` tag exists.
The STATE archive preserves every moved section and every old debt row (the old
Blockers/Concerns and Accumulated Context sections are byte-identical in the
archive).

The defects are in the public claim wording and in a few evidence-pinning and
dead-code details. One public overclaim must be fixed before the milestone
closes: the claim table says display is corroboration, while the native lane
launches only the self-test, never draws, records capture as unavailable, and
its own driver report states that no physical display pixels were measured. Two
claim-table statements are also inaccurate: retired work is checked after, not
before, the byte comparison, and "the scene profile is unchanged" is not proven
by the named suites (it is a diff fact).

`necessity` was assessed using the standard rubric; no finding met the evidence
rule for an impossible-state guard, already-defended-elsewhere, cargo-culted
pattern, phantom requirement or generality-without-instantiation, so none is
recorded.

## Critical Issues

### CR-01: Public overclaim — "Display is corroboration from the separate background native lane"

**File:** `docs/verification.md:1297`
**Severity:** Critical (BLOCKER)
**Issue:** The new claim table's first row says "Display is corroboration from
the separate background native lane, never a canonical or pixel proof." The
native lane launches only `dreamblast-testcard-selftest`
(`tools/check_test_card_host.py:208, 348-360`); that self-test sets
`backgroundSmoke` and orders its window front, but it never draws through the
production `drawRect` path — it reads the provider `CGImage` directly and always
records capture as `unavailable` (`tools/macos/testcard_selftest.m:69-76,
250-252`). The driver's own report limitation says "No window capture or
physical display pixels were measured"
(`tools/check_test_card_host.py:459`), and the Phase 28 Limits paragraph says
"Window capture is unavailable on this host and is recorded as such, never as a
pass" (`docs/verification.md:1275`). The sentence also contradicts the preceding
clause in the same cell ("Does not prove that any display shows it"). This is a
positive display/scan-out claim in the public closeout artifact, which the
milestone explicitly forbids.
**Fix:** Delete the sentence, or reword it to what the lane proves, e.g.
"The separate background native lane corroborates only that a visible own
window holds the admitted image; it captures no display pixels."

## Warnings

### WR-01: Claim table row 1 — retired work is checked after the byte comparison, and "admitted" values are not admitted by the named suite

**File:** `docs/verification.md:1297`
**Severity:** Warning
**Issue:** Two accuracy problems in the same row.
(a) The row says the descriptor reports "stride, offset, format, source
revision and retired work before any byte is compared." In
`tests/test_pvr_test_card.c:117-167`, `descriptor_reason` checks shape, stride,
offset and source revision before the pixel loop but checks `retired` at lines
160-165, after the full 153,600-byte comparison. The harness comment at lines
113-116 documents the same order ("every byte, then retired").
(b) The row calls the source revision and retired work "the admitted ones" but
names only `pvr_test_card_contract` as the proving test. That suite reads
`tests/fixtures/sh4/pvr_test_card.json` directly and uses its `work` and
`source_revision` to build the expected descriptor line
(`tests/test_pvr_test_card_contract.py:82-95`); it does not re-admit the
manifest (the deferred IN-01). The admission is proven by
`pvr_test_card_provenance`.
**Fix:** Reword to "...reports the admitted stride, offset, format and source
revision before any byte is compared, then the admitted retired work after the
full byte comparison", and name both `pvr_test_card_provenance` and
`pvr_test_card_contract` as the proving tests.

### WR-02: Claim table row 4 — "the scene profile is unchanged" is not proven by the named suites

**File:** `docs/verification.md:1300`
**Severity:** Warning
**Issue:** The row attributes "The scene profile is unchanged" to
`scene_framebuffer`, `core_bound` and `elf_loader_bound`.
`scene_framebuffer` checks the live profile fields against the live header
constants and exercises the scene subset
(`tests/test_scene_framebuffer.c:841-851`); it does not compare against a prior
revision. `core_bound` measures Core lines and checks the public sentence/API
revision; `elf_loader_bound` measures the loader. None proves the scene profile
is unchanged relative to the diff base. The actual proof is the empty `src/`,
`include/` and `loader/` diff since `459cc5a`.
**Fix:** Reword the clause to "the scene framebuffer/profile behavior and public
header fields are unchanged (no `src/`, `include/` or `loader/` change in this
milestone)" and cite the diff together with the three suites, or move the
"unchanged" clause out of the test-proven column.

## Info

### IN-01: Two portable-suite control lines are pinned full-tier only

**File:** `tests/required-controls.json:653-654`
**Severity:** Info
**Issue:** `probe-coordinates` and `header-profile` are emitted by
`pvr_test_card_provenance`, which is in the portable array, but their ledger
entries are `"tiers": ["full"]`. Every other control in that suite is
`["portable", "full"]`, and the two checks are tier-independent (they do not use
git history or a toolchain). The portable canonical check therefore does not
require these lines. The suite still raises `RuntimeError` if the negative
assertion stops firing, so this is an evidence-strength gap, not a failure.
**Fix:** Change both entries to `"tiers": ["portable", "full"]` and append a new
`LEDGER_PINS` element (new raw digest and entry count) in the same commit.

### IN-02: Dead method `copyProviderFrame:length:`

**File:** `tools/macos/testcard_selftest.m:106-113`
**Severity:** Info
**Issue:** The method is defined but never called. `runPositiveOrWrong` calls
`DBSceneHostCopyProviderFrame` directly at lines 140-141 and 204-205.
**Fix:** Remove the method, or route both call sites through it.

### IN-03: Unused constant `NATIVE_JSON_MAX`

**File:** `tools/check_test_card_host.py:31`
**Severity:** Info
**Issue:** `NATIVE_JSON_MAX = 1024 * 1024` is defined but never referenced; the
driver reads the native report with `common.strict` (65,536-byte bound) at line
376.
**Fix:** Remove the constant, or use it to bound the report read.

### IN-04: Unused local `work` in `run()`

**File:** `tools/check_test_card_host.py:412`
**Severity:** Info
**Issue:** `_build_native` returns `work` and `run()` assigns it, but never uses
it; the value is only needed inside `_build_native` for the CMake configure.
**Fix:** Drop the return value, or assign it to `_`.

### IN-05: STATE archive is described as "verbatim" but adds Phase 29 rows and drops one old Boundaries line

**File:** `.planning/STATE.md:27` (with `.planning/milestones/v0.9-STATE-HISTORY.md:248`)
**Severity:** Info
**Issue:** The new STATE page says the long history is "archived verbatim", but
the archive adds a `| Phase 29 P01 | 140s | 3 tasks | 2 files |` per-plan row
(line 248) and four `- [Phase 29]: ...` decision bullets that are not in the old
STATE. The old `## Boundaries and Stops` line "Original bootstrap completed
within 2 jobs/12 GiB/5400 seconds; no renewal/rebuild." appears in neither the
new STATE nor the archive. The moved sections and every old debt row do survive
(the old Blockers/Concerns, Accumulated Context, Deferred Items and Operator
Next Steps sections are byte-identical), so the stated no-loss property holds;
only the "verbatim" wording and the dropped bootstrap-budget line are
inaccurate.
**Fix:** Reword to "archived with the Phase 29 entries appended", and either
carry the bootstrap-budget line forward into the live Boundaries section or
into the archive.

### IN-06: Review-scope record names README.md as a changed public-text file, but it did not change

**File:** `.planning/phases/29-claim-table-debt-and-exact-artifact-closeout/29-DISPOSITION.md:53`
**Severity:** Info
**Issue:** The disposition says "Claim table and public text:
`docs/verification.md` and `README.md`", but `git diff 459cc5a..HEAD --
README.md` is empty; the Phase 29 product diff touches only
`docs/verification.md` for public text. README.md was read and contains only
disclaimers, so there is no product defect; the scope statement is inaccurate.
**Fix:** Name only `docs/verification.md`, or state that README.md was read and
found unchanged and clean.

---

_Reviewed: 2026-12-10T21:58:00Z_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
