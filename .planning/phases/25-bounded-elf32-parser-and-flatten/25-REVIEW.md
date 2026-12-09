---
phase: 25-bounded-elf32-parser-and-flatten
reviewed: 2026-12-09T14:30:00Z
depth: standard
files_reviewed: 17
files_reviewed_list:
  - loader/dreamblast_elf.h
  - loader/dreamblast_elf.c
  - tests/elf_loader_cases.h
  - tests/test_elf_loader_state.c
  - tests/elf_loader_mutant_harness.c
  - tests/fixtures/sh4/elf_mutants.json
  - tests/test_elf_mutation_lane.py
  - tests/test_elf_loader_metadata.py
  - tests/test_loader_bound.py
  - CMakeLists.txt
  - tests/required-suites.json
  - tests/required-controls.json
  - tests/test_scene_qualification.py
  - tests/test_measure.py
  - tools/verification.py
  - docs/compiled-guest.md
  - docs/verification.md
findings:
  critical: 0
  warning: 2
  info: 6
  total: 8
status: issues_found
---

# Phase 25: Code Review Report

**Reviewed:** 2026-12-09T14:30:00Z
**Depth:** standard
**Files Reviewed:** 17
**Status:** issues_found

## Summary

The bounded ELF32 loader (`loader/dreamblast_elf.c`) is a genuinely careful untrusted-input parser. Every arithmetic bound is written in `uint64_t` difference form (`phoff`/`table_bytes`, `offset`/`filesz`, `vaddr`/`memsz`, `span = max_end - min_start`), all decoding is explicit little-endian byte shifts with no struct cast, the plan is fully validated before the single `memset`/`memcpy` commit, and every refusal path leaves `out` and the success fields of `info` untouched. I could not construct an over-read, wrap, or write-before-accept situation. The locked CONTEXT/RESEARCH decisions (call shape, 25-member reason enum, offset semantics, 56+21=77 inventory, 350/315 bound, the e_flags/P1/align/overlap/entry/span/reserved policies, section-header non-trust) are honored, and the coordinated inventory edits are internally consistent: `required-suites.json` (77 = 56 + 21), the hard-coded sets in `test_scene_qualification.py`, the `tier_contract` ledger line, the last `LEDGER_PINS` digest/count (verified: 631 entries and matching SHA-256), and the inventory sentence in `docs/verification.md` all agree.

I ran the suites to corroborate the static read: all four registered ELF CTest suites pass (`elf_loader_state`, `elf_loader_provenance`, `elf_loader_bound`, `elf_mutation_lane`), the mutation lane kills 14/14 mutants with 8/8 self-controls, and the provenance scan confirms 25 reasons / 26 refusal rows / 10 positive rows / 14 mutants. No correctness or security defect was found in the parser.

The findings below are test-and-evidence gaps where a documented refusal/rounding contract is exercised only weakly (or not at all), so a future regression in a guarded rule would not be caught. None are blockers.

## Narrative Findings (AI reviewer)

### Warnings

#### WR-01: Odd `p_entry` refusal is never asserted; the sweeps mask it

**File:** `tests/test_elf_loader_state.c:282-283, 299-300` (with `loader/dreamblast_elf.c:188-189`)
**Issue:** `dbelf_flatten` documents and implements a dedicated refusal for an odd entry address (`ODD_ADDRESS_OR_LENGTH` at `DBELF_E_ENTRY_OFFSET`), but no table row pins it. The only odd-entry input is produced incidentally by the header-byte sweep setting byte 24 to `0x01`/`0xff`, and that loop asserts only `status == DBELF_OK || status == DBELF_REFUSED`. If the entry-even check at `dreamblast_elf.c:188-189` were removed, the odd entry `0x8c010001` still falls inside the executable segment's file bytes, so the loader would return `DBELF_OK` — and the sweep assertion would accept it. The refusal row that covers `ODD_ADDRESS_OR_LENGTH` (`elf_case_patch_odd_vaddr`) patches the segment `p_vaddr`/`p_paddr`, not the entry, so it does not exercise this branch.
**Fix:** Add a refusal row patching the entry field (offset 24) to `0x8c010001` with expected `DBELF_ODD_ADDRESS_OR_LENGTH` at offset 24:
```c
static const elf_patch elf_case_patch_odd_entry[] = {{24U, 4U, UINT32_C(0x8c010001)}};
/* in elf_case_refusal_rows (a re-used reason: ODD_ADDRESS_OR_LENGTH) */
{"odd-entry", "odd_address_or_length", DBELF_ODD_ADDRESS_OR_LENGTH, 24U,
 0U, 0U, 0U, elf_case_patch_odd_entry, 1U},
```
and (optionally) a mutant in `elf_mutants.json` targeting that branch.

#### WR-02: Even-length rounding for an odd span has no positive coverage

**File:** `loader/dreamblast_elf.c:215`, `tests/elf_loader_cases.h:398-419`
**Issue:** The header contract states "length is a byte count, rounded up to an even number," and the implementation relies on this (`length = ((size_t)span + 1U) & ~(size_t)1U`) so the result is acceptable to `db_load`, which requires an even length. Every positive row has an even `p_memsz` (24 or 48), so every `span` is even and the rounding expression is a no-op in all tests. No row exercises an odd `p_memsz` (e.g. 23 or 25), so a regression that returned `span` directly would produce an odd `length` for a legal odd-size segment and only surface later as a `db_load` rejection — with no test catching it at the loader boundary.
**Fix:** Add a positive row whose `p_filesz == p_memsz` is odd (e.g. patch `filesz` and `memsz` to 23) and assert `info.length == 24`, plus the zero pad byte at offset 0x17. The existing `odd-filesz` row sets only `p_filesz=23` with `p_memsz=24`; it does not produce an odd span.

### Info

#### IN-01: Non-power-of-two `p_align` rejection is unexercised with its own reason

**File:** `loader/dreamblast_elf.c:68-70,145-146`; `tests/elf_loader_cases.h:274-327`
**Issue:** `align_accepted` refuses a non-power-of-two nonzero alignment as `UNSUPPORTED_SEGMENT`, but the only `UNSUPPORTED_SEGMENT` row uses a `PT_DYNAMIC` program header (`elf_case_patch_dynamic`). No row sets `p_align` (byte offset 80) to a non-power-of-two value such as 3. The phdr byte sweep can produce `align=0xff`, but it asserts only OK-or-REFUSED, so the specific predicate is unpinned. (Impact is bounded: `p_align` is otherwise unused by the loader, so wrongly accepting it would not change the flattened bytes.)
**Fix:** Add a row patching offset 80 to 3 expecting `DBELF_UNSUPPORTED_SEGMENT` at record 52.

#### IN-02: Control ledger has no entries for the four new ELF suites

**File:** `tests/required-controls.json:626` (no `elf_loader_*`/`elf_mutation_lane` entries)
**Issue:** Every peer mutation/provenance lane (timer, paced, holly, serial, float, vector) has its `PASS:`/`MUTANT`/`SELF-CONTROL` lines pinned in the control ledger, so a suite that silently stops printing its evidence is caught at the CTest level. The four new ELF suites print `PASS:` lines (`elf_loader_state`, `PASS: elf_loader_provenance ...`, `PASS: loader_bound ...`, `PASS: elf_mutation_lane ...`) but none are pinned. The RESEARCH explicitly scoped Phase 25 to "only the `tier_contract` line changes," so this is consistent with the plan and the new suites self-assert their counts internally; it remains a weaker evidence posture than peer lanes.
**Fix (if desired beyond plan scope):** Append ledger entries for the ELF suites' stable `PASS`/`SELF-CONTROL` lines and a new `LEDGER_PINS` element, matching the peer-lane pattern.

#### IN-03: Harness PASS line hard-codes `cases=14U`

**File:** `tests/elf_loader_mutant_harness.c:236-239`
**Issue:** `main` prints `PASS: elf_mutation_lane_harness groups=%zu cases=%u` with a literal `14U`, but the harness has 8 groups and this "14" does not correspond to any counted quantity (it mirrors the mutant count). If groups are added the number silently goes stale. The lane matches only the `PASS: elf_mutation_lane_harness` prefix, so it is cosmetic today.
**Fix:** Print a computed count (e.g. a running case counter) or drop the `cases=` field.

#### IN-04: Provenance suite and mutation lane disagree on permitted mutant statuses

**File:** `tests/test_elf_loader_metadata.py:109` vs `tests/test_elf_mutation_lane.py:71,169-172`
**Issue:** `mutant_rows` requires every row's `status == 'existing-code'`, while the lane explicitly supports `pending-core` and `dropped` statuses (counting them and printing `PENDING`/`DROPPED`). `EXPECTED_PENDING`/`EXPECTED_DROPPED` are both 0 today so there is no active conflict, but if a `pending-core` row were added the lane would accept it while provenance would reject the fixture. This is a latent schema inconsistency across the two suites that jointly govern `elf_mutants.json`.
**Fix:** Relax `mutant_rows` to whitelist the same three statuses and only exact-once/anchor-check `existing-code` rows, or make the lane reject non-`existing-code` rows too.

#### IN-05: `DBELF_SEG_SLOTS` guard is unreachable in correct code

**File:** `loader/dreamblast_elf.c:11,161-162`
**Issue:** `phnum` is already bounded to `<= DBELF_PH_MAX` (16) at line 106, and only `PT_LOAD` records are stored, so `plan.segments` can never exceed 16 — the `plan.segments >= DBELF_SEG_SLOTS` (24) check cannot fire. The comment at lines 8-10 documents this as deliberate spare capacity so a bound-off-by-one mutant stays in-bounds; it is defense-in-depth for the mutation lane, not reachable from real input.
**Fix:** None required; flagged so a reader does not mistake the guard for live input protection. If the spare-slot rationale ever changes, update the comment and the guard together.

#### IN-06: `measure_core()` mutates process working directory

**File:** `tests/test_loader_bound.py:67-72`
**Issue:** `measure_core` calls `os.chdir(ROOT)` as a side effect before `runpy.run_path(...)`. All other path uses in the module are absolute or pass `cwd=ROOT` explicitly, so this is harmless today, but a library-style function changing global cwd is fragile if call order changes or the module is reused.
**Fix:** Drop the `os.chdir` if `tools/linux_portable.py` resolves paths from `__file__` (it derives its own root), or save/restore cwd with `contextlib.chdir`/`os.chdir(previous)`.

---

_Reviewed: 2026-12-09T14:30:00Z_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
