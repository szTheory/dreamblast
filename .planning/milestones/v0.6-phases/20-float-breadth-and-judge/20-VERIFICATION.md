---
phase: 20-float-breadth-and-judge
verified: 2026-12-05T12:00:00Z
status: passed
score: 5/5 must-haves verified
covered_files:
  - ".planning/phases/20-float-breadth-and-judge/20-01-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-01-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-02-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-02-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-03-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-03-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-04-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-04-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-05-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-05-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-06-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-06-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-07-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-07-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-08-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-08-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-09-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-09-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-10-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-10-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-11-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-11-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-12-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-12-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-13-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-13-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-14-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-14-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-15-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-15-SUMMARY.md"
  - ".planning/phases/20-float-breadth-and-judge/20-16-PLAN.md"
  - ".planning/phases/20-float-breadth-and-judge/20-16-SUMMARY.md"
  - "src/db_cpu.c"
  - "src/db_fpu.c"
  - "src/db_internal.h"
  - "tests/fixtures/sh4/vector_float_ledger.json"
  - "tests/test_float_literals.c"
  - "tests/test_float_mutation_lane.py"
  - "tests/test_fpu_state.c"
  - "tools/vectors.py"
covered_digest: "v4:sha256:5d26f546fc72c16900c9110e2d0161521351506948e9bf1d9e6e2bbdf4385667"
behavior_unverified: 0
overrides_applied: 0
---

# Phase 20: Float Breadth and Judge Verification Report

**Phase Goal:** Every executed float form compared bit for bit with third-party vectors or accounted for, hard cases covered by manual-cited literals, trust boundary visible.
**Status:** passed (limitations recorded below, none a gap)
**Re-verification:** No

## Observable Truths (ROADMAP criteria)

| # | Truth | Status | Evidence (measured this session unless noted) |
|---|---|---|---|
| 1 | 16 forms execute in scene/program profiles on the manual model; diagnostic refuses | VERIFIED | src/db_cpu.c rows 576-603 are all DB_ROW_SCENE|DB_ROW_PROGRAM only (no diagnostic bit). ctest fpu_state PASS (includes diagnostic sweep of all 4096 F words). Macros DB_FPSCR_INITIAL 0x00040001, DB_FPSCR_MASK 0x003fffff in src/db_internal.h. float_literals groups=17 literals=8306 PASS. |
| 2 | SR.FD raises H'800 / H'820 in slot with entry state | VERIFIED | src/db_cpu.c 670-685: FD gate, expevt by had_pending, SPC = pc-2 in slot, pending branch dropped, no budget consumed. `db-float-literals --group fd-exception` PASS literals=32. |
| 3 | Every form compared or ledgered; counts pinned | VERIFIED | float_vectors: `PASS files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9`; composition judged=49, refused_form_pins=6, excluded_double_precision=11, total=66. Matches frozen predictions. |
| 4 | Own literals, mutation lane, 1-ulp failure | VERIFIED | float_mutation_lane: `baseline=pass killed=21/21 self-controls=7/7`; 21 MUTANT lines each with FIRST-FAILURE in its own named group (rounding, denormal, fd-exception, nan, ...). |
| 5 | Determinism, no global/host float, honest wording | VERIFIED | determinism group PASS literals=92; float_breadth_pins PASS (source=5); grep of src/db_fpu.c and src/db_cpu.c finds no fma, isnan, fenv, math.h, float/double types; no mutable static data in db_fpu.c. Wording checked by evidence-contract `--group public` PASS. |

Score: 5/5. No behavior-dependent truth left without a behavioral test (FD, determinism, mutants are all test-exercised).

## Requirements Coverage

| ID | Status | Evidence |
|---|---|---|
| FPU-01 | SATISFIED | rows + fpu_state + vector lane. Marked early at 20-03; evidence now supports it (13 added forms decode in scene/program, refused in diagnostic). |
| FPU-03 | SATISFIED | model test (498 literals) and literal groups pass |
| FPU-05 | SATISFIED | fd-exception group, gate record |
| FPU-06 | SATISFIED | determinism group, source group |
| FVEC-02 | SATISFIED | lane totals above. Marked early at 20-03; now supported by the 49-file closure judgement. |
| FVEC-03 | SATISFIED | 8306 literals in 17 groups; marked early, now supported |
| FVEC-04 | SATISFIED | 21/21 mutants |
| FVEC-05 | SATISFIED | public evidence group PASS; wording says agreement with an emulator-generated subset |

No orphaned requirements: all 8 IDs appear in ROADMAP and REQUIREMENTS.md (traceability table maps each to Phase 20).

## Other checks (measured)

- `ctest -R 'float|fpu'`: 11/11 passed. `python3 -I tests/test_core_bound.py`: `PASS core_bound lines=2767 stop=3150 warn=2835`.
- API revision: DB_API_REVISION = 6. `git diff 80690cb HEAD -- include` is empty (public headers unchanged since Phase 19 end). Forbidden files (tools/float_guest.py, tools/sh4-toolchain.json, compiled_float fixtures) show no diff against 80690cb.
- Last full scripts/check.sh 62/62 is retained evidence from the fixer, not re-run here.

## Known limitations (documented as intended, not gaps)

Flush rule adopted from one manual worked example (corpus cannot separate variants); cause/flag bits not set by arithmetic; 8-byte pair alignment unconfirmed (manual states 4n); LDS FPSCR on hand-derived literals (no admitted corpus record); pair store to device refused as Core policy; FTRC of NaN = H'80000000 per manual with 6 FTRC records ledgered ftrc-disagree; not-taken BT/S modelled without a delay slot; RTE-slot SR restore evaluated by the FD gate (IN-02, documented as open item); agreement is with an emulator-generated subset, not hardware accuracy.

## Unfixed review findings (20-REVIEW.md)

- IN-01 (mutation lane judges by group, few FD mutants): weakens retained-lane strength for SPC, slot pending-clear, BL, fd_row clause, FFFD exclusion, FCMP/EQ, FDIV overflow, FMAC sticky. The roadmap requires the named mutants (all five named classes are present and killed); the extras are a strength improvement. Does not block the goal. Recommend a follow-up.
- IN-04 (determinism ssr != 0 weak assertion): expevt and SPC checks carry the proof. Does not block.
- IN-05 (float_sweep --check unbounded read): dev tool only. Does not block.

## Gaps

None.

## Human verification

None required.

_Verifier: Claude (gsd-verifier)_

## Fingerprint refresh note (2026-12-05)

This report was written at commit 8186843, before Phase 21 plans changed files it covers. The `covered_digest` was refreshed on 2026-12-05 against retained final evidence. No fresh verifier run took place, no test, lane or build was re-run for this note, and the verdict and score are unchanged.

**Covered files that changed after this report** (the four that `verification.status` listed as moved):
- `tests/test_float_literals.c`: Phase 21 plan 21-02 (Core bound closing stages, exact SSR literal).
- `tests/test_float_mutation_lane.py`: Phase 21 plans 21-01 (GCC-clean mutant replacements) and 21-02 (seven more case-checked mutants, delay-slot saved-address mutant, case-id assertion).
- `20-01-SUMMARY.md` and `20-03-SUMMARY.md`: Phase 21 plan 21-01 (frontmatter and record corrections).

**Figures quoted in this report that are now historical, not regressions:**
- Core size 2569 lines is now 2767 (stop 3150, freeze commit 2c2a565).
- The 368-byte tracer guest is now the 804-byte compiled float guest.
- The 21 of 21 mutant count is now 29 of 29 with 8 of 8 self-controls.
- Phase 20 review findings IN-01, IN-04 and IN-05, quoted here as unfixed, were fixed by plan 21-02.

The final evidence is `21-VERIFICATION.md` and `21-CLOSURE.md` at FINAL REF 3 (8be1416).
