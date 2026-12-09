---
phase: 20-float-breadth-and-judge
reviewed: 2026-12-05T00:00:00Z
depth: standard
files_reviewed: 21
files_reviewed_list:
  - src/db_fpu.c
  - src/db_cpu.c
  - src/db_internal.h
  - tests/test_float_literals.c
  - tests/test_fpu_state.c
  - tests/vector_judge.c
  - tests/mutation_lane.py
  - tests/test_float_mutation_lane.py
  - tests/test_float_breadth_pins.py
  - tests/test_float_vectors.py
  - tools/float_model.py
  - tools/float_census.py
  - tools/float_sweep.py
  - tools/vectors.py
  - tools/verification.py
  - tests/serial_capture.c
  - tests/test_system_probe.c
  - tests/test_core_bound.py
  - README.md
  - docs/compiled-guest.md
  - docs/verification.md
findings:
  critical: 0
  warning: 3
  info: 5
  total: 8
  necessity: 0
status: issues_found
---

# Phase 20: Code Review Report

**Reviewed:** 2026-12-05
**Depth:** standard
**Files Reviewed:** 21
**Status:** issues_found

## Summary

The Core arithmetic and the FPU-disable path held up under independent probing. No BLOCKER-class defect was found. The findings are in the verification tooling and in coverage claims.

Probes run (throwaway drivers in the session scratchpad, nothing written to the repository):

- `src/db_cpu.c` was `#include`d into a driver. `execute_fpu` was called directly with edge-biased random operands. Operands were signed zeros, denormals, min/max normals, NaN (quiet and signalling payloads), infinities, near-cancelling FMAC triples and large exponent gaps. All FPSCR rounding modes 0/1, FR bank 0/1 and random flag bits were used.
- The forms covered were FADD, FSUB, FMUL, FDIV, FSQRT, FMAC, FLOAT, FTRC, FCMP/EQ, FCMP/GT, FABS and FNEG.
- Results were compared with `tools/float_model.py` using the `grid` flush variant. 240,000 cases over four seeds gave 0 mismatches. This goes through the real wrapper code (NaN screening, flush, bank view, register selection), not only the `db_fpu.c` functions.
- Hand analysis of `round_pack` found no unreachable-precision case. The `drop >= 64` branch cannot hide a round-up, because the largest `drop` that still needs rounding is 62 in FMAC and 49 in FMUL. Sticky handling in FMAC subtraction (`x - y - sticky`) and in `fpu_add`'s OR-sticky is sound for gaps up to 63 and for gaps of 64 or more.
- FD gate: a driver ran every 16-bit word in the scene and the program profile with SR.FD=1. Exactly 4223 words took EXPEVT H'800 with SPC at the word: the 4095 F-prefix words except H'FFFD, plus 8 families x 16 register fields of LDS/STS/LDS.L/STS.L of FPUL and FPSCR. No other word was affected. The decode rows for the new forms are disjoint (counts 640/272/256 match masks) and swallow no word (FIPR, FTRV, FSRRA, FCNVSD, FCNVDS and FSCA still have no row).
- The literals suite was built and run: `PASS: float_literals groups=17 literals=8306`, matching the documentation. The suite counts in `required-suites.json` (62/45/17) and the ledger arithmetic (1,922 + 22,578 = 24,500) match README and the verification guide.

Remaining concerns: a path-handling bug in a generator tool, an inverted guard in the ledger check, a vacuous sweep class with a false doc claim, and thin FD coverage in the mutation lane.

## Warnings

### WR-01: `float_census.py --write-breadth` reads ROOT-relative and writes CWD-relative

**File:** `tools/float_census.py:1070-1077` (and `write_json` at `:1033`, `--write-predictions` and `--report-out` at `:1066-1067` and `:1105`)
**Issue:** For `--write-breadth FILE` the existing predictions are read from `ROOT / target` when `target` is relative. The merged result is then written with `write_json(target, existing)`, which resolves against the current directory. Run from any directory other than the repository root, the committed fixture is left unchanged and a stray full copy of the predictions is written into the working directory. The tool prints `PASS` either way. `--check` resolves ROOT-relative, so the two modes disagree about where a relative path points. The write is also a plain `write_text`, not the temp-and-rename pattern the sibling tools use for committed artifacts.
**Fix:**
```python
target = Path(arguments.write_breadth)
target = target if target.is_absolute() else ROOT / target
existing = vectors.strict_json(target)
...
write_json(target, existing)
```
Apply the same normalisation to `--write-predictions` and `--report-out`, or reject relative paths for all three.

### WR-02: Inverted `breadth_names is None` guard in `check_float_ledger`

**File:** `tools/vectors.py:2407-2413`
**Issue:** The comment says "Phase 19 files may admit nothing ...; a breadth file may not". The condition is `item['admitted'] == 0 and (breadth_names is None or item['name'] in breadth_names)`. With a `breadth` key present, the logic is right. With no `breadth` key (`breadth_names is None`), the `or` makes every zero-admitted judged file fail, including the Phase 19 files the comment says are allowed. For any predictions without the key, such as the legacy and synthetic predictions that the test group builds, the check rejects exactly what it documents as legal. It currently passes only because no synthetic fixture has an all-excluded judged file. The next fixture that models an FPSCR load with every record excluded gets a spurious `judged_without_records`.
**Fix:**
```python
breadth_names = ({item['name'] for item in predictions['breadth']['files']}
                 if 'breadth' in predictions else set())
for item in ledger['judged']:
    if item['admitted'] == 0 and item['name'] in breadth_names:
        raise VectorRefusal(...)
```

### WR-03: FSQRT "near the minimum normal" sweep class is vacuous and its documentation is false

**File:** `tools/float_sweep.py:29-33`, `:49` (`'FSQRT': (24, 24, 16)`), `:146-147`
**Issue:** The docstring says the third operand class places operands "so the result lands near the minimum normal" for FDIV, FSQRT and FMAC. For FSQRT the generator draws exponents 1..3 (inputs of about 2^-126..2^-124) and takes the square root. The result is about 2^-63, which is nowhere near 2^-126. A square root of a normal operand cannot be denormal, since the smallest result is 2^-63. So the 16 x 2 FSQRT records of this class (and the committed include rows for them) add no flush-grid coverage. They are a copy of the general class, while the documentation and `RANDOM_COUNTS` claim otherwise. The suite counts the rows as literals (`literal_count`), which inflates the 8,306 figure in `docs/verification.md`.
**Fix:** Drop the class for FSQRT (`'FSQRT': (24, 24, 0)`) and regenerate the include, or state that the class only exercises tiny normal operands. Either way, correct the docstring and the literal count in the verification guide. The FSQRT flush rule is not reachable from normal operands. The FSQRT denormal-operand flush is covered separately by the `denormal` group.

## Info

### IN-01: Mutation lane judges kills by group only, and has no mutant for most of the FD semantics

**File:** `tests/test_float_mutation_lane.py:45-109`, `tests/mutation_lane.py:99-105`
**Issue:** A mutant counts as killed when the named group's first failing line starts with `FAIL group=<g>`. The failing literal is printed but never asserted, so a mutant can be "killed" by an unrelated incidental failure in that group (for example a crash path) and still count as killed for the named rule. The 21 mutants also cover FD only three ways (gate ignored, slot EXPEVT, budget consumption). There is no mutant for `pc - 2U` (SPC in a slot), for dropping `pending_branch = 0`, for the `DB_SR_BL` branch, for the `0xfffd` exclusion, for the LDS/STS families (`fd_row` clause), for FCMP/EQ, for FDIV overflow, or for FMAC sticky and cancellation. The literals probably do catch these. The lane's stated purpose is to show that the literals alone can fail for each guarded rule, and for these rules it does not.
**Fix:** Add the missing FD mutants (SPC, slot pending-branch clear, BL stop, the `fd_row` clause, the FFFD exclusion) and FMAC sticky/FDIV overflow mutants. Optionally record the expected first-failing case id per mutant in the table and assert it.

### IN-02: FD gate evaluates the restored SR in an RTE delay slot

**File:** `src/db_cpu.c:200-204` (RTE sets SR at the branch), `:665-684` (FD gate)
**Issue:** The RTE arm restores SR immediately ("the slot runs under them"). The new FD gate therefore tests the restored SR.FD for a float word in the slot of an RTE, not the SR in force during the slot. On the manual's model the slot runs before the restore. A handler that clears FD in SSR and returns with `RTE; <float word>` would fault again here. The determinism handler avoids this by using a non-float slot word. The behaviour is also not listed among the open items in `docs/verification.md`. If the exception is taken, SPC and SSR are overwritten with the RTE address and the restored SR, and the handler's original return target is lost.
**Fix:** Document the divergence in the open items, or evaluate the gate against the pre-restore SR when `had_pending` was set by RTE.

### IN-03: Public files carry planning-phase and decision identifiers

**File:** `tests/test_core_bound.py:8-10,28-33`, `tools/vectors.py:591-593`
**Issue:** The project rule says public files must not name requirement IDs or planning paths. `test_core_bound.py` names "Phase 20 stages (p20-fd, p20-a, ...)" in its docstring and stage identifiers. `tools/vectors.py` (outside this diff, in the same files-in-scope list) carries decision identifiers `D-04` and `D-06` in public strings. These are planning labels rather than requirement IDs, so this is borderline.
**Fix:** Rename the stages to neutral names (for example `float-fd`, `float-a`) and drop the `D-xx` prefixes from the public strings, or accept them as non-requirement labels and say so.

### IN-04: Determinism group ssr assertion is weak

**File:** `tests/test_float_literals.c` (`run_determinism`, `CHECK(reference[v]->ssr != 0U)`)
**Issue:** The check that the exception was really taken uses `ssr != 0U`, while `expevt == 0x800` and the SPC check carry the actual proof. A reset-leaked or stale SSR also satisfies it. It is not wrong, but it is a control that cannot fail for the reason it is written for.
**Fix:** Compare against the expected SSR value (the SR before the fault, per profile) as the exception cases do.

### IN-05: `float_sweep.py --check` reads its input unbounded

**File:** `tools/float_sweep.py:211-213`
**Issue:** The module is documented as a bounded tool (256 KiB limit asserted on the generated and committed bytes), but `Path(options.check).read_bytes()` loads an arbitrarily large file before the size assertion in `check_bytes` runs. This is only a dev check against a fixture path, so impact is low.
**Fix:** Read at most `MAX_BYTES + 1` bytes and fail if the limit is exceeded, as `tests/mutation_lane.py::bounded` does.

---

_Reviewed: 2026-12-05_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
