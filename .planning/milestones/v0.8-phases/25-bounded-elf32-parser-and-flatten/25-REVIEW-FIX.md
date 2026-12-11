---
phase: 25-bounded-elf32-parser-and-flatten
fixed_at: 2026-12-09T19:41:40Z
review_path: .planning/phases/25-bounded-elf32-parser-and-flatten/25-REVIEW.md
iteration: 1
findings_in_scope: 2
fixed: 2
skipped: 0
status: all_fixed
---

# Phase 25: Code Review Fix Report

**Fixed at:** 2026-12-09T19:41:40Z
**Source review:** `.planning/phases/25-bounded-elf32-parser-and-flatten/25-REVIEW.md`
**Iteration:** 1

**Summary:**
- Findings in scope: 2
- Fixed: 2
- Skipped: 0

The locked corpus counts are unchanged: 26 refusal rows, 10 positive rows (36
rows total), 3 sweeps, 25 reasons and 14 mutants. Both findings are asserted by
folding the new cases into existing rows rather than adding rows.

## Fixed Issues

### WR-01: Odd `p_entry` refusal is never asserted; the sweeps mask it

**Files modified:** `tests/elf_loader_cases.h`, `tests/test_elf_loader_state.c`
**Commit:** eadaa3e
**Applied fix:** Kept the existing `odd-address` refusal row (segment `p_vaddr`/`p_paddr` case) and folded the entry-field case into it. Added the `elf_case_patch_odd_entry` patch (`e_entry` at offset 24 to `0x8c010001`) and, inside `group_refusals`, a second case on the `odd-address` row that rebuilds the valid image with that patch and asserts `DBELF_REFUSED` with `DBELF_ODD_ADDRESS_OR_LENGTH` at offset 24, the reason name, and an untouched canary. The odd entry is inside the executable segment's file bytes, so the header-byte sweep cannot substitute for this assertion. Refusal-row count stays 26.

### WR-02: Even-length rounding for an odd span has no positive coverage

**Files modified:** `tests/elf_loader_cases.h`, `tests/test_elf_loader_state.c`
**Commit:** eadaa3e
**Applied fix:** Folded the odd-span case into the existing `odd-filesz` positive row by patching both `p_filesz` and `p_memsz` to 23, so the span is odd. The positives group now asserts `info.length == 24` (the round-up at `loader/dreamblast_elf.c:215`) in addition to the existing byte checks, with `out[0x17]` still the zero pad byte. A regression returning the raw odd span fails the row length assertion. Positive-row count stays 10.

## Verification

- Fixes were applied and verified in the main checkout (`workflow.use_worktrees=false`), not a separate worktree.
- Negative coverage proof: two scratch copies of `loader/dreamblast_elf.c` built with this suite.
  - Removing the entry-even check -> `FAIL group=refusals case=odd-entry ... entry_status == DBELF_REFUSED`.
  - Replacing the even-length round-up with `length = span` -> `FAIL group=positives case=odd-filesz ... info.length == row->length`.
  Both folded assertions therefore still catch their regressions.
- Focused suites, final state:
  - `./build/db-elf-loader-state` -> `PASS: elf_loader_state groups=5 checks=1744`
  - `python3 -I tests/test_elf_loader_metadata.py --group provenance` -> `PASS: elf_loader_provenance reasons=25 refusal_rows=26 positive_rows=10 mutants=14 scans=clean`
  - `python3 -I tests/test_elf_mutation_lane.py --cc cc --loader loader` -> `PASS: elf_mutation_lane baseline=pass killed=14/14 self-controls=8/8`
- Portable canonical check: `sh scripts/check.sh -DDREAMBLAST_TIER=portable` -> `100% tests passed out of 56`, exit 0.
- The 14-mutant lane and its 8 self-controls were left intact; the mutation fixture was not modified. All derived counts remain mechanically consistent (`25 reasons`, `26 refusal rows`, `10 positive rows`, `14 mutants`).
- Note: the initial per-finding commits 9eb13c7 and e3b3036 added rows and briefly raised the derived counts to 27/11. Commit eadaa3e folds both cases into the existing rows and restores the locked 26/10 counts; it is the authoritative fix state.

## Skipped Issues

None.

---

_Fixed: 2026-12-09T19:41:40Z_
_Fixer: Claude (gsd-code-fixer)_
_Iteration: 1_
