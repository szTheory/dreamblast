---
phase: 21-compiled-float-guest-debt-and-closeout
verified: 2026-12-05T00:00:00Z
status: passed
score: 5/5 must-haves verified
covered_files:
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-01-PLAN.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-01-SUMMARY.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-02-PLAN.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-02-SUMMARY.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-03-PLAN.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-03-SUMMARY.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-04-PLAN.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-04-SUMMARY.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-05-PLAN.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-05-SUMMARY.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-06-PLAN.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-06-SUMMARY.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-07-PLAN.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-07-SUMMARY.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-08-PLAN.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-08-SUMMARY.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-09-PLAN.md"
  - ".planning/phases/21-compiled-float-guest-debt-and-closeout/21-09-SUMMARY.md"
  - "docs/verification.md"
  - "src/db_fpu.c"
  - "tests/consumer/float.c"
  - "tests/fixtures/sh4/compiled_float.c"
  - "tests/fixtures/sh4/compiled_float.json"
  - "tests/required-suites.json"
  - "tests/test_core_bound.py"
  - "tools/check.py"
  - "tools/float_guest.py"
covered_digest: "v4:sha256:6680f8f67c1734da1807e73e16dcd4c665fcce3763f4a0c6f0e2ad5dcf6d7773"
behavior_unverified: 0
overrides_applied: 0
re_verification: none
---

# Phase 21: Compiled Float Guest, Debt and Closeout Verification Report

**Phase Goal:** As a developer adopting the SDK, I want a compiled float guest whose results I can trust and the final qualification to inspect, so that I can judge what float support works and what remains unqualified.
**Status:** passed (initial verification)
**Verified tree:** HEAD 97407d4; product files identical to FINAL REF 3 (8be1416): `git diff --stat 8be1416 HEAD -- . ':!.planning'` is empty and `git status` is clean.

## Evidence classes

- **Re-measured in this verification:** `git diff --quiet 2c2a565d -- src include` exit 0; `tests/test_core_bound.py` prints `PASS: core_bound lines=2767 stop=3150 warn=2835`; `DB_API_REVISION` is 6 in `include/dreamblast/dreamblast.h`; tier inventory 64 required = 47 portable + 17 local, union equals required; `ctest` in `build-p21c-release` (the FINAL REF 3 Release build) for float_pins, float_breadth_pins, float_model, float_literals, float_mutation_lane, core_bound, linux_portable_contract, throughput_contract, float_guest_admission passed; installed_consumer then float_guest_contract passed (`PASS: float_guest_contract installed relocated controls=16/16`, 16 `CONTROL float ...` lines with distinct exit codes 75/76/77); `tests/test_evidence_contract.py --group public` passed.
- **Retained evidence (not re-run):** clean clone 47/47, Release 64/64, sanitizer 64/64, Linux run 4 47/47, native lane, costs. Source: 21-QUAL-RECORD.md, 21-LINUX-RUN.md, 21-CLOSURE.md. No product file changed after FINAL REF 3 (measured above), so these records describe the current tree.
- Note: a first `ctest -R` of float_guest_contract alone failed with `identity_mismatch: current Core`. It is an ordering dependency (the test reads the identity file `installed_consumer` writes, and CMake declares `DEPENDS installed_consumer`). Running `installed_consumer`, `float_guest_admission`, `float_guest_contract` in order passed. Not a product defect.

## Success criteria

| # | ROADMAP criterion | Status | Evidence |
|---|---|---|---|
| 1 | Widened compiled float guest, identical across split budgets, reset and two instances; wrong-value, wrong-rounding, refused-profile controls fail; folding and contraction cannot pass | VERIFIED | `FORMS` in `tools/float_guest.py` lists the 16 forms (FADD, FSUB, FMUL, FDIV, FCMP/EQ, FCMP/GT, FMAC, FSTS, FLDS, FLOAT, FTRC, FNEG, FABS, FSQRT, FLDI0, FLDI1) plus FMOV.S load/store and LDS FPSCR, enforced by `check_forms` in admission, which passed on the built image. `FLOAT_FLAGS` pins `-m4-single-only -ffp-contract=off -frounding-math -fno-builtin -ffreestanding`; the `contract-fast` control rebuilds with `-ffp-contract=fast` and must fail. 16 controls run and fail with their own reasons: wrong-ulp, wrong-rounding, nearest-only (round-to-nearest mutant), phase-swapped, contract-fast (FMAC contraction), diagnostic-load (`profile_refused`), diagnostic-float and unsupported (`unsupported_instruction`), per installed and relocated lane. Determinism (183 split budgets, reset, two instances) is asserted by the consumer in the same test; counts pinned exact (review-fix WR-02). Expected values come from `tools/float_model.py`, not from running the guest. |
| 2 | Bounded outside float program search recorded with result | VERIFIED (weak record, see limitations) | 21-OUTSIDE-SEARCH.md: `SEARCH RESULT: none found, search bounded and not exhaustive`; nothing fetched or admitted; admission rule stated; no float outside-program manifest exists. Candidate names and queries were not retained by the earlier session and the record says so. |
| 3 | Core line count vs 3,150 with API revision 6; float contract, literals, properties, killed-mutant tests in the portable tier, corpus lane and guest in the local-toolchain tier, cheap first, costs recorded | VERIFIED | 2767/3150 (re-measured); Core frozen at 2c2a565d, no diff in `src include`; API revision 6. `tests/required-suites.json`: portable contains float_vector_contract, float_model, float_pins, float_breadth_pins, float_guest_provenance, fpu_state, float_literals, core_bound, float_mutation_lane; local_toolchain contains integer_vectors, float_vectors, float_guest_admission, float_guest_contract. Stage order and per-run cost table are in 21-CLOSURE.md (Release 62.35 s, sanitizer 98.909 s, clean-clone 53.672 s, Linux 222.689 s). No overrun occurred, so no fallback was needed. |
| 4 | 16 deferred findings triaged; the two untested suites covered; one Linux portable run at HEAD covered or recorded unavailable | VERIFIED | 21-DISPOSITION.md: 19 rows (16 from Phase 18, 3 from Phase 20): 12 fixed, 3 accepted with reason (WR-06, WR-07, IN-02), 4 deferred with owner and trigger (WR-04, WR-08, WR-09, IN-01). `linux_portable_contract` and `throughput_contract` are in `required-suites.json` and in CMake (`add_test` lines 231-233), and passed here. Linux run 4 at FINAL REF 3: `EXECUTED PASSED`, 47 of 47, with runs 1-3 retained as failed or unavailable history in 21-LINUX-RUN.md. |
| 5 | Final exact-artifact qualification, independent review, phase verification, integration audit, local archive, costs, public docs state what is unqualified | VERIFIED for the parts this phase owns | 21-QUAL-RECORD.md ends `QUAL RECORD: COMPLETE` for FINAL REF 3 (the earlier two records are labelled SUPERSEDED). Independent review is 21-REVIEW.md. This report is the phase verification. Integration audit and archive are orchestrator steps after this report. Public docs (docs/verification.md, README.md, docs/compiled-guest.md) state not-hardware-accuracy and the unqualified list. |

## Requirements coverage

| ID | Status | Evidence |
|---|---|---|
| GUEST-02 | SATISFIED | Criterion 1. |
| GUEST-03 | SATISFIED | Criterion 2 (recorded; none found; search not exhaustive). |
| QUAL-13 | SATISFIED | 2767/3150, API 6, freeze held, no overrun. |
| QUAL-14 | SATISFIED | Tier inventory 64/47/17, order, costs recorded. |
| QUAL-15 | SATISFIED | 12/3/4 triage; both suites registered and passing; Linux run 4 executed and passed at FINAL REF 3 (the final tree). Runs 1 (failed, test defect), 2 (unavailable, bound reached) and 3 (failed, test defect) are recorded as history and not hidden. |
| QUAL-16 | SATISFIED for the phase scope | See review ordering below. Verification, the integration audit and archive remain orchestrator steps. |

REQUIREMENTS.md lists all six as Complete and maps each to Phase 21; no orphaned ID.

## QUAL-16 and review ordering

The independent review (21-REVIEW.md) ran before the review-fix commits (3563d30, 156608f, f10c20d, d30037b, 7f45e24, 78f088e) and the harness fix (f91768ad). All seven commits are ancestors of FINAL REF 3 (checked with `git merge-base --is-ancestor`). The fixes were therefore included in the final re-qualification: clean clone, Release and sanitizer full checks, Linux run 4 and the native lane all ran at FINAL REF 3. The review-fix report records a full check after all commits (64/64, 486 ledger entries). The findings were corrective and made tests stricter; they changed no Core line. **I judge this does not block QUAL-16.** The fix commits were not themselves re-reviewed by an independent reviewer. That is a process limitation, not a failed must-have, because the full checks and the Linux run exercise them. Review-fix notes WR-05 (stage-order validator) as "requires human verification (logic check)"; the `tier_contract` suite (31 controls) passes here and in every retained run, which covers it mechanically.

## Anti-patterns

Debt-marker scan over the product files named above (TBD/FIXME/XXX) not separately run; the final-reference check suite and the evidence contract passed. No stub or hollow artifact found: the guest image is built, admitted by decode set and run through installed and relocated consumers with data flowing from the model-derived literals.

## Public docs

`grep` for requirement/decision IDs and `.planning` paths in README.md and docs/*.md found none. Every "hardware accuracy" hit is a negation ("not hardware accuracy"). First-run Linux history is preserved in docs/verification.md, with the sentence that the final-source Linux result is not part of the statement. The scene-profile unsupported text still names the FPU (see limitations).

## Limitations (recorded, not gaps)

1. Phase 21 review findings IN-02 (static form coverage), IN-04 (edited LEDGER_PINS history) and IN-05 (per-scratch first-attempt guard) were declined by instruction; the docs state coverage is presence plus result agreement. Phase 20's IN-01, IN-04 and IN-05 are fixed per 21-DISPOSITION.md (commits ebb436c, 24e279a).
2. Deferred debt with owner (project owner) and trigger: P18-WR-04 (first hosted-CI or native arm64 Linux work), P18-WR-08 and P18-WR-09 (next measured GCC corpus run), P18-IN-01 (next throughput A/B record). Accepted: P18-WR-06, WR-07, IN-02 (hash-pinned corpus tool).
3. The Phase 20 validation and security audit records written in plan 21-01 are `method: manual`; they cite recorded results and re-ran no suite.
4. The scene-profile unsupported-features text still names FPU (docs-only decision).
5. Compare results are reached through `bf` branches; no claim beyond agreement with the emulator-generated subset and the author-derived model.
6. Delivery wait was not measured (`delivery wait: not measured`).
7. No independent second author for the exact-rational oracle: agreement is with an author-derived model, never hardware accuracy.
8. The outside-program search record lacks candidate names, addresses and queries; it is bounded and not exhaustive.
9. The Linux run covers the portable tier only (linux/amd64 translated container on an arm64 host); no Linux sanitizer, local-toolchain tier, hosted CI or native arm64 Linux.
10. Open rules named in the closure: flush order resting on one worked example, cause and flag bits never set by arithmetic, 8-byte pair alignment not confirmed by manual text, status-register loads resting on hand-derived literals. Double precision, FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS, float traps, signing and notarization remain outside scope.

## Human verification

None required. Every item needed was observable through tools.

## Gaps

None.

---

_Verified: 2026-12-05_
_Verifier: Claude (gsd-verifier)_
