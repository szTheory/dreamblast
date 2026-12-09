---
phase: 13-tmu0-timer-interrupt
fixed_at: 2026-11-24T03:30:00Z
review_path: .planning/phases/13-tmu0-timer-interrupt/13-REVIEW.md
iteration: 1
findings_in_scope: 9
fixed: 9
skipped: 0
status: all_fixed
---

# Phase 13: Code Review Fix Report

**Fixed at:** 2026-11-24T03:30:00Z
**Source review:** .planning/phases/13-tmu0-timer-interrupt/13-REVIEW.md
**Iteration:** 1

**Summary:**
- Findings in scope: 9 (WR-01 to WR-05, IN-04, IN-06, plus the two conditional items IN-02 and IN-05)
- Fixed: 9 (IN-02 and IN-05 in part, as the scope allowed; see Residual)
- Skipped: 0

All fixes are test, probe, fixture, metadata or documentation changes. **The Core was not edited**
(`src/dreamblast.c` and the public header are byte-identical to the reviewed HEAD, and the API revision
stays 5). No hash-pinned file was touched.

**Core budget (unchanged):** 311 inserted lines over `src/` and the header since f7c0729 (bound 1,200);
`src/dreamblast.c` 1,161 lines plus the header 144 lines gives 1,305 lines in total.
Measured with `git diff f7c0729 HEAD --numstat -- src include` and `wc -l`.

**Where verification ran:** in the main checkout on the branch `gsd/phase-13-tmu0-timer-interrupt`
(`workflow.use_worktrees` is false, so no worktree was created), with the gitignored build directory
`build-fix13`. The mutation re-runs used a scratch copy outside the repository.

## Fixed Issues

### WR-01: A stopped timer can be armed and fire, and nothing detects it

**Files modified:** `tests/test_timer_state.c`, `tests/test_timer_probe.c`, `tests/test_timer_metadata.py`, `tests/fixtures/sh4/timer.json`
**Commit:** 04cf031
**Applied fix:** The stopped-timer guest (`suite_timer_stopped_words`, group `stopped`) gained three blocks with
literal, hand-derived expectations: a masked request left asserted across a STR0 clear and an idle period past
the stale event (TCNT0 stays 1), a TPSC change with STR0 clear and TCNT0 = TCOR0 = 2 (TCR0 stays 0x0001, TCNT0 2)
and a TCNT0 = 0 write with STR0 clear (TCR0 and TCNT0 stay 0). The probe checks four structural invariants after
every single step of the three-entry guest and of a new compact stopped-timer guest (`probe_timer_stopped_words`,
probe group `stopped`): an armed event needs STR0, no armed event lies in the past, `tmu_wake` equals its
definition, TCR0 holds only supported bits (808 invariant steps). Provenance now decodes both probe guests and the
local cross-assembly check assembles them with `sh-elf-as` (14 guests, 2,144 words, all equal).
The third item of the suggested fix (a new lane mutant and a raised cap) was not applied: the lane keeps its cap
of 10 mutants as instructed. The three mutants it named are killed by the suite and the probe (see Mutation re-run).

### WR-02: A TCOR write while STR0 is clear is never shown to leave TCNT alone

**Files modified:** `tests/test_timer_state.c`, `tests/fixtures/sh4/timer.json`, `tests/test_timer_metadata.py`
**Commit:** f722947
**Applied fix:** New guest `suite_timer_stopped_words` (group `stopped`, first block) writes TCNT0 = 5 and then
TCOR0 = 9 with STR0 clear and reads both back; the expected rows are 5 and 9. `w-tcor-loads-tcnt` is killed in
group `stopped` (row `tcnt_kept`).

### WR-03: IPRA is stored as written but only bits 15:12 are ever written or read back

**Files modified:** `tests/test_timer_state.c`, `tests/fixtures/sh4/timer.json`, `tests/test_timer_metadata.py`
**Commit:** 102441d
**Applied fix:** `check_drive` now compares mailbox word 10 (the IPRA read-back) with the second IPRA value of
every drive row; a new matrix row writes level 8 then level 1 (0x1000) before the underflow at 64 with IMASK 7 and
expects no entry and a read-back of 0x1000 (a merged 0x9000 would enter); `group_refusals` reads IPRA back through
`MOV.W` after stores of 0x1234, 0x0FF1 and 0xFFFF (0x00001234, 0x00000FF1, 0xFFFFFFFF). The matrix count check moved
from 20 to 21 rows.

### WR-04: The freeze instant of a STR0 stop and of a TPSC change is not pinned at a tick edge

**Files modified:** `tests/test_timer_state.c`, `tests/fixtures/sh4/timer_literals.json`, `tests/fixtures/sh4/timer.json`, `tests/test_timer_metadata.py`
**Commit:** 3587ef7
**Applied fix:** New guest `suite_timer_freeze_words` (group `freeze`): four blocks with TCOR0 = TCNT0 = 3 at /4 clear
STR0 or write TPSC /16 at anchor + 32 (a tick edge, expected 1) and at anchor + 31 (expected 2), reading TCNT0 at
once. The expectation is `N - floor((index - anchor) / 16)` at the write's own retired index. A new declared-model
literal `freeze-instant` (kind S, with the manual's silence stated) records the rule, and the literals digest moved.

### WR-05: TCNT0 = 0 or TCOR0 = 0 (a one-tick period) is never exercised

**Files modified:** `tests/test_timer_state.c`, `tests/test_timer_probe.c`, `tests/fixtures/sh4/timer.json`, `tests/test_timer_metadata.py`
**Commit:** 0259fcb
**Applied fix:** New group `zero-count` runs four drive rows with TCNT0 = TCOR0 = 0 at /4 and UNIE clear: no UNF at
anchor + 14, UNF set and kept at anchor + 18, a UNF cleared at anchor + 48 still clear at anchor + 56 (period is
not shorter than 16) and set again at anchor + 65 (period is not longer). The probe's saturation group arms a zero
count and checks `event == anchor + 16` and the exact-fit boundary at UINT64_MAX.

### IN-02: The hot-path wake cache has no behavioural pin

**Files modified:** `tests/test_timer_probe.c` (same commit as WR-01)
**Commit:** 04cf031
**Applied fix:** The `tmu_wake == definition` invariant checked after every step kills `fire-no-refresh`,
`refresh-wake-or` and `refresh-wake-unf-only`. See Residual for `run-fire-no-gate`.

### IN-04: An orphaned comment in `group_refusals` claims coverage the group does not have

**Files modified:** `tests/test_timer_state.c`
**Commit:** 3644a74
**Applied fix:** Deleted the comment. The in-flight refusal case is covered by the probe's atomic group, which the
probe header already states.

### IN-05: Printed counts are never compared, and one lane mutant id names a behaviour it does not implement

**Files modified:** `tests/test_timer_metadata.py`
**Commit:** fe8ef3a
**Applied fix:** Only the trivial part, as scoped: the lane mutant `unf-not-coalesced` is renamed
`unf-set-blocks-fire` (still killed in group `coalesce`; the lane still reports 10 of 10).

### IN-06: `docs/verification.md` carries Phase 12 statements that Phase 13 made stale

**Files modified:** `docs/verification.md`
**Commit:** 3506646
**Applied fix:** The Phase 12 P4-window, unsupported-token and not-qualified paragraphs now say they describe the
state at the end of Phase 12 and point to the Phase 13 section (the scene string lost `interrupts` and `TMU`, the
window holds eight private registers, the timer was qualified in Phase 13). "Owned by Phase 14" was replaced by
neutral wording in both sections, and a short paragraph lists the boundary behaviour now pinned. No finding,
decision or requirement identifier and no private path was added (scanned).

## Mutation re-run (scratch harness, outside the repository)

The reviewer's `mutate.py` and `mutate2.py` were re-run unchanged over a copy of the committed Core and the
committed suites (193 single-edit mutants, the nine-program portable C battery).

| Measure | Review | After the fixes |
|---------|--------|-----------------|
| Survivors in the first batch (148) | 22 | 13 |
| Survivors in the second batch (45) | 14 | 6 |
| Total survivors (193) | 36 | **19** |
| Real-gap mutants that survive (WR-01 to WR-05) | 14 | **0** |
| Wake-cache mutants that survive (IN-02) | 4 | 1 |

All 14 real-gap mutants are now killed: `fire-no-armed-gate`, `w-tcr-rearm-stopped` and `w-tcnt-no-str0-gate` (group
`stopped` and the probe), `w-tcor-loads-tcnt` (group `stopped`), the five IPRA mutants (group `accept-matrix`), the
four freeze-instant mutants (group `freeze`) and `arm-tcor0-special` (group `zero-count` and the probe). The 19
survivors are the reviewer's own non-gap classes: IN-01 unreachable or redundant guards (7: `resolve-length-eq-width`,
`count-divisor-clamp`, `count-ge-to-gt`, `count-le-to-lt`, `req-no-unf`, `ent-no-md`, `rd-tstr`), equivalent rewrites
(7: `sysreg-tcor-width1`, `fire-rearm-now`, `fire-eq`, `ent-keep-pending`, `rd-tcnt-uses-event`, `rd-ipra-extended`,
`fire-set-unf-after-arm`), no-op harness edits (2: `count-anchor-plus`, `read-tcr-zero-ext-lost`), survive-by-design
(2: `obs-refusal-removed`, `obs-allow-system`) and `run-fire-no-gate` (IN-02, performance-only).

**Mutation lane:** `timer_mutation_lane` still kills 10 of 10 mutants with 5 of 5 self-controls; the cap of 10 is kept.
The new coverage is not represented in the lane (its mutants were chosen by the original authors); adding
`fire-no-armed-gate` in group `stopped` is a one-line follow-up that needs the cap raised to 11, which was not done
here because the cap was to be kept.

## Verification

- `DREAMBLAST_BUILD_DIR=build-fix13 sh scripts/check.sh`: **passed**, 33 of 33 suites, "PASS: fresh executed evidence
  validated". Ran in the main checkout on the committed HEAD (fe8ef3a) after the last docs edit.
- Timer suites in that run: `timer_state` 0.23 s, `timer_state_probe` 0.07 s, `timer_mutation_lane` 1.93 s,
  `timer_provenance` 0.32 s, `timer_encoding_crosscheck` 0.17 s.
- `test_timer_state.c` and `test_timer_probe.c` also pass under AppleClang ASan and UBSan with
  `-fno-sanitize-recover=undefined -Werror` (direct compile, not the CMake sanitizer profile).
- Provenance: 76 literals, 12 word arrays, 89 expected rows, 13 of 13 controls rejected. Cross-assembly: 14 guests,
  2,144 words equal the `sh-elf-as` output.
- Suite count stays 33 (no entry added to `tests/required-suites.json` or the hard-coded set in
  `tests/test_scene_qualification.py`).
- `timer.json` was re-pinned in the same commit as each table change (`REVIEWED_PIN` regenerated each time).

## Residual and notes

- **IN-02, `run-fire-no-gate`** (always take the slow path) is behaviourally equivalent: it only costs speed, and no
  public or probe observation separates it without a call counter inside the Core. Not covered.
- **IN-05, the printed counts** (`hidden-splits`, `atomic`, `GROUP ... checks`) are still not compared with a reviewed
  number. This is the non-trivial part of the finding and was outside the requested scope.
- **IN-01 and IN-03** were out of scope and are unchanged.
- `docs/verification.md` line 277 still points at a `.planning` evidence path from Phase 8, and the Phase 12 text
  still says "criterion-5 controls". Both predate Phase 13 and are outside this review; they conflict with the rule
  that public artifacts carry no planning paths or criterion identifiers and are worth a separate cleanup.
- The "measured cost" figures in the Phase 13 docs section were not re-measured. The five timer suites now take
  about 2.7 s together against 2.4 s recorded there, and the timer-suite lines in that paragraph are single-run
  figures from a loaded host, so they were left as recorded.

---

_Fixed: 2026-11-24T03:30:00Z_
_Fixer: Claude (gsd-code-fixer)_
_Iteration: 1_
