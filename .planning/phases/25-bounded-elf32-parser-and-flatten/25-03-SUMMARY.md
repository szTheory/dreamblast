---
phase: 25-bounded-elf32-parser-and-flatten
plan: 03
subsystem: loader
tags: [c17, elf32, untrusted-input, provenance, line-bound, inventory, ctest]

requires:
  - phase: 25-bounded-elf32-parser-and-flatten
    provides: "loader/dreamblast_elf.{h,c}, the 36-row corpus, the sweeps and the loader-only mutation lane"
provides:
  - "tests/test_elf_loader_metadata.py: elf_loader_provenance deriving 25/26/10/14 and scanning for committed binaries, allocation/I/O, mutable globals and struct casts"
  - "tests/test_loader_bound.py: elf_loader_bound with stop 350 / warn 315, three stages and four anti-metric-game controls"
  - "Canonical inventory at 56 portable / 77 required with the four loader suites registered and the tier-contract ledger pin appended"
  - "25-LINE-CHECKS.md: p25-gate, p25-tracer and p25-final loader/Core side-by-side records"
affects: [26, 27]

actuals:
  tokens: 10581
  tasks: 3
  commits: 3
  plan_head_before: a97482b4e6f1d13b8d1d9aff6e9938727fd4e612
  plan_head_after: 379fc64

tech-stack:
  added: []
  patterns:
    - "Counts derived from source text (enum/table/fixture) and compared with the milestone numbers, never hand-listed"
    - "Separate counted loader tree recorded beside the Core total, never as a saving"
    - "Four controls: no-overlap, no-smuggling, no-dodge and no-stale-record"

key-files:
  created:
    - tests/test_elf_loader_metadata.py
    - tests/test_loader_bound.py
    - .planning/phases/25-bounded-elf32-parser-and-flatten/25-LINE-CHECKS.md
  modified:
    - docs/compiled-guest.md
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/test_scene_qualification.py
    - tests/required-controls.json
    - tools/verification.py
    - docs/verification.md
    - tests/test_measure.py

key-decisions:
  - "The provenance suite derives the enum, row and mutant counts from the header/table/fixture and rejects any mismatch with 25/26/10/14"
  - "The loader record carries core_limit=3500 (the live Core stop) and reads the Core total live through tracked_core_lines, so the two totals sit side by side"
  - "All three stages record the same measured loader total (314) and limit 350; only p25-final is validated with --live"
  - "The synthetic source tree in the measurement contract now copies loader/ because dreamblast_elf is a root CMake target"

patterns-established:
  - "A provenance suite that derives totals instead of pinning a hand-written list"
  - "A loader bound whose record format makes the Core split visible on every line"

requirements-completed: [ELF-07]

coverage:
  - id: D1
    description: "The loader provenance suite derives the 25 reason members, 26 refusal rows, 10 positive rows and 14 mutants, and rejects a committed ELF image, allocation/I/O, mutable globals and a struct-cast header read"
    requirement: "ELF-07"
    verification:
      - kind: unit
        ref: "python3 -I tests/test_elf_loader_metadata.py --group provenance"
        status: pass
    human_judgment: false
  - id: D2
    description: "The loader bound measures loader/ with the Core rule against stop 350 / warn 315, records the Core total side by side, enforces the four controls and states the bound in public docs"
    requirement: "ELF-07"
    verification:
      - kind: unit
        ref: "python3 -I tests/test_loader_bound.py"
        status: pass
    human_judgment: false
  - id: D3
    description: "The four loader suites are registered in the canonical inventory at 56 portable / 77 required, the tier-contract ledger line and pin land together, and the p25-final record validates live"
    requirement: "ELF-07"
    verification:
      - kind: unit
        ref: "sh scripts/check.sh -DDREAMBLAST_TIER=portable (56 suites, exit 0)"
        status: pass
      - kind: unit
        ref: "python3 -I tests/test_loader_bound.py --record .planning/phases/25-bounded-elf32-parser-and-flatten/25-LINE-CHECKS.md --stage p25-final --live"
        status: pass
    human_judgment: false

duration: 8min
completed: 2026-12-09
status: complete
---

# Phase 25 Plan 03: Verification Scaffolding and Canonical Inventory Summary

**A derived loader provenance suite, a separate 314-line loader bound with four anti-metric-game controls, and the four loader suites registered in one coordinated commit at 56 portable / 77 required**

## Performance

- **Duration:** 8 min
- **Started:** 2026-12-09T19:08:26Z
- **Completed:** 2026-12-09T19:16:43Z
- **Tasks:** 3
- **Files modified:** 11 (3 created, 8 modified)

## Accomplishments
- `elf_loader_provenance` derives the 25 `DBELF_` reason members from the public header, the 26 refusal rows and 10 positive rows from the case tables, and the 14 existing-code mutants from the fixture; it then scans every tracked path for a committed ELF image or unlisted binary and the loader source for allocation, I/O, mutable globals and struct-cast/packed header reads. Six controls prove each scan rejects its failure mode.
- `elf_loader_bound` counts the tracked `loader/` tree with the Core newline rule (currently 314 lines) against stop 350 and warning 315, reads the Core total live (3,003), and records `LINE CHECK <stage>: WITHIN loader=N limit=350 core=M core_limit=3500`. The four controls pin no-overlap, no-smuggling, no-dodge and no-stale-record, and the boundary rule accepts 350, refuses 351 and treats an empty tree as an error.
- The canonical inventory is exact in one commit: four `add_test` registrations, four `required`/`portable` entries, the qualification sets at 56 portable, the tier-contract ledger line `portable=56 local_toolchain=21 controls=31/31`, a new ledger pin and the public sentence `77 suites: 56 portable and 21 local-toolchain`.
- `25-LINE-CHECKS.md` records the three stages and validates `p25-final` with `--live`; the full portable canonical check passed all 56 suites in 73.2 s (exit 0).

## Task Commits

Each task was committed atomically:

1. **Task 1: Add the loader provenance suite with derived counts and clean scans** - `d8181fb` (feat)
2. **Task 2: Add the loader line-bound check and correct the public docs** - `cc6027a` (feat)
3. **Task 3: Register the four loader suites and settle the canonical inventory** - `379fc64` (feat)

## Files Created/Modified
- `tests/test_elf_loader_metadata.py` - `--group provenance`: derived 25/26/10/14, binary and loader-source scans, six controls.
- `tests/test_loader_bound.py` - Loader stop/warn, stage table, `--record`/`--live`, four controls and the public sentence check.
- `docs/compiled-guest.md` - Replaced the stale "never passed to a general guest ELF loader" sentence and added the loader bound section.
- `CMakeLists.txt` - Four `add_test` registrations with timeouts (`elf_mutation_lane` serial).
- `tests/required-suites.json` - Four names added to `required` and `portable`.
- `tests/test_scene_qualification.py` - Four names added to `expected`/`expected_portable`; portable count moved to 56.
- `tests/required-controls.json` - `tier_contract` line moved to `portable=56 local_toolchain=21 ... full:77`.
- `tools/verification.py` - One appended `LEDGER_PINS` element (SHA-256 `3d8289c4…e4e74`, 631 entries).
- `docs/verification.md` - Inventory sentence moved to 77 / 56 / 21.
- `25-LINE-CHECKS.md` - Three stage records at loader 314 / Core 3,003.
- `tests/test_measure.py` - Synthetic source tree copies `loader/` (deviation fix).

## Decisions Made
- The provenance suite derives counts and asserts them against 25/26/10/14 rather than listing the names or rows by hand.
- The loader record uses `core_limit=3500` (the live Core stop) while importing `tracked_core_lines()` read-only for the actual Core total.
- All three stages record the same live loader total; the stage table only fixes the limit at 350 so a parser never sees a varying limit.
- The `--live` validation compares both the loader and Core totals, so a stale side-by-side record fails.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] The measurement contract's synthetic configure omitted the loader tree**
- **Found during:** Task 3 (canonical portable check, `measurement_contract`)
- **Issue:** `tests/test_measure.py` copies CMakeLists, `cmake/`, `include/`, `src/` and `tools/` into a temp source tree and configures with `BUILD_TESTING=OFF`. The root `dreamblast_elf` target added in 25-01 reads `loader/dreamblast_elf.c`, so the configure failed and the canonical check could not pass.
- **Fix:** Added `loader` to the copied directory list; the loader is still outside the Core identity inputs.
- **Files modified:** `tests/test_measure.py`
- **Verification:** the measurement contract test passed against the Release targets, identity and core-inputs files, and the full portable check then passed 56/56.
- **Committed in:** `379fc64` (Task 3 commit)

---

**Total deviations:** 1 auto-fixed (1 blocking)
**Impact on plan:** The fix restores the canonical gate the plan requires; it adds no product scope and keeps the loader out of the Core identity.

## Issues Encountered
- The first full portable check failed only at `measurement_contract`; the loader library target had made the test's synthetic copy incomplete. The focused repro (`cmake -S <copy> -B <build> -DBUILD_TESTING=OFF`) named the missing `loader/dreamblast_elf.c` directly. Fixed and re-ran to green.

## Known Stubs
None. Every scan, control, suite and record is exercised; no hand-pinned count stands in for a derived one.

## Threat Flags
None beyond the plan's threat model. The provenance no-struct-cast scan pins T-25-23; the loader bound controls prevent the counted-tree metric game.

## User Setup Required
None - no external service configuration required.

## Next Phase Readiness
- The canonical portable inventory is 56 portable + 21 local = 77; the local `elf_consumer_contract` suite remains for Phase 26.
- Loader source and Core remain disjoint; `loader/` is not in `tracked_core_lines()`, `core-inputs.txt` or the identity inputs.
- The sanitizer/Linux budget measurement and exact-artifact closeout remain in Phase 27.

## Self-Check: PASSED

- `tests/test_elf_loader_metadata.py` FOUND
- `tests/test_loader_bound.py` FOUND
- `25-LINE-CHECKS.md` FOUND
- Commit `d8181fb` FOUND
- Commit `cc6027a` FOUND
- Commit `379fc64` FOUND

---
*Phase: 25-bounded-elf32-parser-and-flatten*
*Completed: 2026-12-09*
