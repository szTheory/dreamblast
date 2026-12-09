---
phase: 21-compiled-float-guest-debt-and-closeout
fixed_at: 2026-12-05T00:00:00Z
review_path: .planning/phases/21-compiled-float-guest-debt-and-closeout/21-REVIEW.md
iteration: 1
findings_in_scope: 13
fixed: 13
skipped: 0
status: all_fixed
---

# Phase 21: Code Review Fix Report

**Source review:** 21-REVIEW.md (9 warnings, the open Linux-run issue, IN-01, IN-03, IN-06 in scope; IN-02, IN-04 and IN-05 declined by instruction).
**Verification ran in:** the main checkout (workflow.use_worktrees is false), background, headless.

## Fixed Issues

| Finding | Commit | Notes |
|---|---|---|
| WR-01 | 3563d30 | Default is no pull and no build. `--rebuild` is the explicit opt-in (`--no-rebuild` stays accepted). A rebuild after a cache miss pulls the recorded base digest, requires the pulled content and the local `ubuntu:24.04` tag to equal the recorded digest and base ID, and never rewrites the base fields of image.json. A first build (no record) also needs `--rebuild`. 5 new controls (Linux contract 32 to 37). No pull or build was run. |
| Open issue (tests timeout) | 156608f | `tests_timeout_from_environment` (digits, 180..900, default 180), `stage_timeout` (test stages only), `tests_timeout_seconds` recorded in the report and required by `validate_tier_evidence`. Container script exports 600, outer bound 1500 s (`CONTAINER_BOUND_SECONDS`). `_check_identity` caps the recorded bound. A check report without JUnit now records `container_timeout` (stage timeout) or the check's `failure_stage` instead of the bare invalid-evidence code. 4 new Linux controls (37 to 41), 3 new tier controls (25 to 28), harness wiring assertions. Fixed in a code sense; it is NOT evidence-neutral: `tools/check.py` and `tools/linux_portable.py` are product files, so a new final reference, a clean-clone run and a new Linux run are still required. |
| WR-05 | f10c20d | `validate_test_stages`: tier portable records one `tests` stage, tier full records `tests-portable` before `tests-local`, each once with exit code 0. 3 new tier controls (28 to 31). Status: fixed, requires human verification (logic check). |
| IN-03 | f10c20d | `validate_policy` requires suite names matching `[A-Za-z0-9_]+`; 1 counted control group. |
| WR-02, WR-03, WR-04, WR-09, IN-01, IN-06 | d30037b | One commit because the findings share the consumer, the fixture pins and the provenance suite (same-commit pin rule). WR-02: determinism counts exact (183, 3, 3), controls one below/above. WR-03: consumer requires `STATUS_LOADS` == 3, loads distinct and ascending, constant cross-checked against `rounding_phases`. WR-04: field-by-field `snapshot_equal` replaces both whole-struct `memcmp` calls. WR-09: `float_expressions` scan refuses integer constants in float expressions (3 controls). IN-01: fixture `instruction_evidence` and literals `derivation.max_retired` rewritten for the 16-form image. IN-06: retired count 4710 pinned in the consumer, the oracle and `validate_report`. Float provenance controls 25 to 35. Status: fixed, requires human verification for WR-03 and WR-09 (logic checks). |
| WR-08 | 7f45e24 | The guarded-statement rule is judged per line on the text each mutant really produces (replacement plus the Core text after the anchor), with self-checks for a later line and the else form. Control line and count unchanged. |
| WR-06, WR-07 | 78f088e | Public text says the second portable run on the final source did not complete (180 s test-stage bound reached), that no passing Linux result exists for it, and drops the pointer to non-public evidence. "45 tests of the portable inventory at that time (47 now)". GCC check below. |

### WR-07 GCC 13.3 diagnostic (run, not claimed)

One offline container from the recorded local image (`sha256:77aa10b83dc0...`, `--network none`, `--pull=never`, non-root, all capabilities dropped, no mounts, source tar through stdin) compiled the unmutated Core and all 29 mutated copies of the current lane, every source file, with `-std=c17 -O1 -Wall -Wextra -Wpedantic -Wmisleading-indentation -c`. GCC 13.3.0 (Ubuntu 13.3.0-6ubuntu2~24.04.1). Result: 30 of 30 compiles clean, 0 diagnostics, including the eight mutants added in this phase. (A first attempt without the generated build header was discarded; it is the lane's own generated include.) The compile check does not replace a Linux suite run.

## Skipped Issues (declined by the caller, not in scope)

### IN-02: Form coverage is static

**Reason:** declined by instruction. The docs now say coverage is presence plus result agreement (fixture `instruction_evidence` states it is not a record of executed forms); an executed-opcode set in the consumer was not added.

### IN-04: LEDGER_PINS history was edited

**Reason:** declined by instruction; the reformat is history and must not be redone. Every pin appended here is append-only.

### IN-05: First-attempt guard is per scratch

**Reason:** declined by instruction (documented trade, not changed).

## Counts that changed (all with a same-commit ledger line and pin)

| Printed line | Before | After |
|---|---|---|
| `PASS linux portable controls: N` | 32 | 41 (37 after WR-01, 41 after the timeout commit) |
| `PASS: tier_contract ... controls=N/N` | 25 | 31 (28 after the timeout commit, 31 after WR-05) |
| `PASS: float_guest provenance controls=N` | 25 | 35 |
| Ledger entries | 477 | 486 |

Pins appended (last element): 85955a8f... (482 entries), ad56a627... (486), c83046ae... (486), 027fa50c... (486).

## Verification

Full tier `sh scripts/check.sh` (main checkout, background, headless) after all commits: outcome passed, 64 of 64 suites executed, 486 control ledger entries applied, `tests_timeout_seconds` 180 recorded, stages configure, build, inventory, tests-portable, tests-local, evidence. The float guest was rebuilt first with `tools/float_guest.py build` (local toolchain, no network) because the fixture source hash changed. `tests/test_evidence_contract.py --group public` passed. No docker pull or build was run; the one container used was the offline GCC compile diagnostic above.

---

_Fixer: Claude (gsd-code-fixer)_
_Iteration: 1_
