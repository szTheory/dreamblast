# Amendment: flush rule decision (2026-12-05, orchestrator)

Evidence: 20-EVIDENCE.md (manual worked example, FMUL H'00FFF000 * H'3F000800, round to nearest, DN=1, result H'00800000) and 20-CENSUS.md section 2 (corpus agrees with all three variants on 404 of 404 comparable records; zero records separate them).

Decision (within phase scope; the roadmap states the manual-cited literal stands where the corpus is silent): adopt the `grid` rule as the Core flush rule for all arithmetic forms: round on the denormal grid (multiples of 2^-149), then flush a result that is still denormal. Only `grid` reproduces the manual's worked example; `after` and `before` do not. FLUSH-RULE changes from OPEN to DECIDED-BY-MANUAL-EXAMPLE, with the evidence limit stated in the docs: one worked example, no corpus separation.

How it lands:
- 20-03: the manual example and edge literals are written for all three variants; the expected Core value is the `grid` value; the model default for expected values used by Core tests is `grid`. Corpus predictions are unchanged (variants do not separate any record).
- 20-04 gate record states this decision and the Phase 19 `after` default is superseded.
- Core change: lands in 20-10 inside the shared round-and-pack helper extraction (one tail for mul, add, div, sqrt, fmac), with the existing Phase 19 mul/add tests repinned in the same plan and the manual example literal turning from red to green there. Until 20-10 the edge literal group `flush-grid` is registered as pending (expected-red, named in the pin test) and must not be counted as passed.
- 20-14 mutants: keep flush-before-rounding; add a `flush-after-rounding` mutant killed by the manual-example literal.
- Docs (20-16) state the rule, its single-example evidence, and that hardware agreement is unproven.
