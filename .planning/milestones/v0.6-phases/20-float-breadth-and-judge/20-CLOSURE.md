# Phase 20 Closure Record

Written by plan 20-16. Every number below was read from a command run in this plan or copied from a record that ends in a PASSED verdict line. Agreement is with an emulator-generated subset of vectors, never hardware accuracy.

## Requirement evidence

| Requirement | Plan | Artifact | Command | Observed result |
|---|---|---|---|---|
| FPU-01 arithmetic and conversion forms (13 added forms in scene and program profiles, refused by the diagnostic profile) | 20-06, 20-10, 20-12 | src/db_fpu.c, src/db_cpu.c | `ctest --test-dir build -j1` (fpu_state, float_literals, float_vectors) | 62 of 62 passed; `PASS: fpu_state ...`; float lane judges all 49 files |
| FPU-03 rounding, denormal and NaN rules (reset H'00040001, mask H'003FFFFF, nearest even and toward zero, flush, canonical NaN, FMAC rounded once, FTRC saturation) | 20-01, 20-03, 20-10, 20-12 | model, literals | `python3 -I tests/test_float_model.py`; `db-float-literals --group rounding` / `denormal` / `nan` / `convert` / `fmac` / `flush-grid` | `PASS: float_model literals=498 controls=14`; groups pass with literals 36, 40, 42, 44, 84, 8 |
| FPU-05 literals written before code, FD exception entry state | 20-03, 20-04, 20-05 | 20-EVIDENCE.md, literal group fd-exception | `db-float-literals --group fd-exception`; gate record 20-GATE.md rows 6 and 7 | `PASS: float_literals groups=1 literals=32`; gate record written before any Core edit |
| FPU-06 determinism and source rule | 20-15 | determinism group, source group | `db-float-literals --group determinism` (Release and sanitizer); `python3 -I tests/test_float_breadth_pins.py --group all --stage auto` | `PASS: float_literals groups=1 literals=92` in both; `PASS: float_breadth_pins rows=8 words=16 literals=195 sweep=3802 anchors=21 source=5 controls=28`; `DETERMINISM CHECK: PASSED` |
| FVEC-02 lane judging with ledger | 20-02, 20-07, 20-11, 20-13 | vector lane, ledger | `python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build/db-vector-judge` | `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`; contract `controls=30` |
| FVEC-03 own literals and sweep | 20-03, 20-04 | float_literals, float_breadth_pins | `build/db-float-literals`; `python3 -I tests/test_float_pins.py --group all --stage auto` | `PASS: float_literals groups=17 literals=8306`; `PASS: float_pins rows=20 anchors=45 words=6 source=5 api=2 controls=36` |
| FVEC-04 named mutants | 20-09, 20-14, 20-15 | float mutation lane | `ctest --test-dir build -R '^float_mutation_lane$' -V` | `PASS: float_mutation_lane baseline=pass killed=21/21 self-controls=7/7` |
| FVEC-05 documentation and open items | 20-16 | README.md, docs/verification.md, docs/compiled-guest.md | `python3 -I tests/test_evidence_contract.py --group public` and the whole contract; grep for stale refusal text | `GROUP public pass controls=3`; whole contract exit 0; stale text count 0 (was 2) |

## Success criteria

| ROADMAP criterion | Command | Result |
|---|---|---|
| 1. Sixteen single-precision forms execute in scene and program profiles on the manual model; the diagnostic profile refuses them | `ctest --test-dir build -j1`; `scripts/check.sh` | 62 of 62 passed (50 s and 52 s); fpu_state and float_literals pass in Release and sanitizer builds |
| 2. SR.FD set raises the FPU-disable exception at H'800 (H'820 in a slot) with the documented entry state | `db-float-literals --group fd-exception` | `PASS: float_literals groups=1 literals=32`; determinism FD edges pass |
| 3. Every executed form compared or ledgered with pre-written rules and pinned counts | float lane judge command above | 49 files, admitted 1922, excluded 22578 (fd-set 12047, reserved-rm 6173, dn-clear 3099, fpscr-write-refused 125, unaligned-data 1105, ftrc-disagree 6, nan-pattern 23), failed 0, pending 0, refused 0; 6 refused-form pins and 11 double-precision files hash-pinned or excluded by name, never counted as passed |
| 4. Own literals pass; mutation lane kills each named mutant by its group; a one-ulp-wrong value fails | literals, mutation lane commands above | literals 8306 in 17 groups; 21 of 21 mutants killed; 7 of 7 self-controls |
| 5. Identical state across split budgets, reset and interleaved instances; no global state or host float mode; counts reported as agreement with an emulator-generated subset | determinism group; source group; docs | determinism 92 literals pass; source baseline clean; docs state the agreement sentence |

Other final checks: `LINE CHECK p20-final: WITHIN total=2767 limit=3050` validated live (`verdict=WITHIN`), default stop 3150 and warning 2835 not reached; `REGRESSION CHECK final: PASSED`; integer judge hash equal to the baseline; `git diff --quiet HEAD -- src include` holds; public headers, tools/float_guest.py, tools/sh4-toolchain.json, tests/fixtures/sh4/compiled_float.* and float_pins.json are byte-identical to the Phase 19 state.

## Open items

None blocks the claim. Each has its default, reason and documentation place (docs/verification.md, section on single-precision float state, "Open items").

1. Flush rule. Default: round on the denormal grid, then flush a still-denormal result, adopted from the manual's one worked example (FMUL H'00FFF000 by H'3F000800). The manual text and the corpus do not separate the variants (404 of 404 comparable records agree with all three); both other orders exist as mutants. Hardware agreement is unproven.
2. Cause and flag bits. Default: arithmetic never sets or clears them, a known deviation from the manual that the corpus cannot separate. Float exception traps and enable bits are not modelled.
3. 8-byte pair alignment. Default: required, resting on the lane's exclusion rule; the extracted manual text states only 4n longword alignment and does not tie a pair move to a quadword access.
4. Status-register loads. Default: modelled; LDS FPSCR and LDS.L FPSCR have no admitted corpus record (all excluded), so the evidence is hand-derived literals.
5. FTRC of a NaN gives H'80000000 per the manual; the six FTRC positive-saturation records are ledgered under ftrc-disagree (FTRC file records #206, #210, #359, #399, #402, #470) and 23 NaN-pattern records (22 FSQRT, 1 FMAC at #336) are ledgered, none rewritten.
6. A pair store to a device window (PVR, Maple, AICA) is refused with a store fault, a Core policy.
7. Integer-contract note: a not-taken BT/S is modelled as an ordinary instruction without a delay slot, so the FD slot case applies to taken delayed branches; a known divergence from the manual's slot wording, integer behavior unchanged.

Stop-rule outcomes of the line checks: p20-final WITHIN 2767 of 3050; no STOP at any stage (p20-c total 2767; 3150 and 2835 never reached).

## Deviations

- The mutant lane holds 21 mutants (plan 20-14 listed 19; the flush amendment added one and plan 20-15 one more); pin counts follow.
- Plan 20-15 could not express the denormal-flush change in the determinism program (the Core refuses an FPSCR without DN); the program changes the rounding mode only.
- The requirement checkboxes for FPU-01, FPU-03, FPU-05, FVEC-02 and FVEC-03 were marked early (plan 20-03); this closure shows the evidence now holds for them.
- This plan: none otherwise.

## Verdict

PHASE 20 CLOSURE VERDICT: PASSED
