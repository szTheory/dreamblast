---
phase: 21-compiled-float-guest-debt-and-closeout
reviewed: 2026-12-05T00:00:00Z
depth: standard
files_reviewed: 22
files_reviewed_list:
  - tools/float_guest.py
  - tests/consumer/float.c
  - tests/fixtures/sh4/compiled_float.c
  - tests/fixtures/sh4/compiled_float.json
  - tests/fixtures/sh4/float_literals.json
  - tests/test_float_guest.py
  - tools/check.py
  - tools/verification.py
  - tools/linux_portable.py
  - tools/throughput.py
  - tools/check_paced_host.py
  - tools/float_sweep.py
  - tests/mutation_lane.py
  - tests/test_float_mutation_lane.py
  - tests/test_float_breadth_pins.py
  - tests/test_core_bound.py
  - tests/test_tier_contract.py
  - tests/test_harness.py
  - tests/test_linux_portable.py
  - tests/required-suites.json
  - tests/required-controls.json
  - docs/compiled-guest.md
  - docs/verification.md
  - README.md
findings:
  critical: 0
  warning: 9
  info: 6
  total: 15
  necessity: 0
status: issues_found
---

# Phase 21: Code Review Report

**Reviewed:** 2026-12-05
**Depth:** standard
**Files Reviewed:** 24 (several test and fixture files read through their diffs)
**Status:** issues_found

## Summary

Verified directly with git and probes:

- Core freeze holds. `git diff 2c2a565dfcadc4509a750e5ecc3717c85d676c97 HEAD -- src include` is empty, `git ls-files src include | xargs cat | wc -l` is 2767, and `git diff --quiet f747044f7d288b82e22e87d041c3a6c43581a8c6 HEAD -- . ':!.planning'` exits 0 with an empty `git status --porcelain -- . ':!.planning'`. So the FINAL-REF and clean-tree commands recorded for the product files are sound as written.
- `python3 -I tests/test_float_guest.py --group provenance` prints `controls=25`, which equals the ledger line and the last `LEDGER_PINS` element. The ledger has 477 entries (442 + 32 linux controls and their PASS line + 1 throughput line + 1 tier line). The 32 linux CONTROL lines I counted match `PASS linux portable controls: 32`.
- Public files carry no planning paths or requirement/decision IDs. The float docs say agreement with an emulator-generated subset and an author-derived model, not hardware accuracy.
- The two-invocation merge cannot drop, double-count or silently reorder a suite. Each part is validated against its own group, the merge preserves part order, and the merged file is validated again against the full tier. Timeouts are per invocation. No BLOCKER was found.

The findings below are about weak assertions that let a degraded guest, consumer or doc claim pass, one unpinned-image regression in the Linux tool, and doc statements that outrun the evidence.

## Open issue analysis: in-container 180 s tests bound

Cause (confirmed in `tools/check.py:61`): `stage(..., timeout=180)` is the default for every stage. The container route runs the portable tier as one `ctest` invocation. Run 1 needed 154.7 s for 45 suites. Run 2 has 47 suites, so it hit 180 s. The mislabel `invalid_runtime_evidence` appears because `check.py` deletes the JUnit first (`prepare_junit`) and the timed-out `ctest` never writes it. The container script then returns a check.json that has no JUnit, and `_run` converts that to `unavailable`.

Minimal safe fix, container route only:

1. In `tools/verification.py` add `tests_timeout_from_environment(environ)`. Read `DREAMBLAST_TESTS_TIMEOUT_SECONDS`; if it is unset return 180; require `re.fullmatch(r'[0-9]{1,4}', text)` and `180 <= value <= 900`; otherwise raise ValueError. This mirrors `delivery_wait_from_environment`.
2. In `tools/check.py` use it only for the `tests`, `tests-portable` and `tests-local` stages (`timeout=tests_timeout`). Leave configure, build and inventory at 180. Write the effective value into the report as `report['tests_timeout_seconds']`, so a raised bound is visible in the evidence.
3. In `_CONTAINER_SCRIPT` (`tools/linux_portable.py:499`) add `export DREAMBLAST_TESTS_TIMEOUT_SECONDS=600` before `scripts/check.sh`. Raise the outer `bounded_process(..., 1200, ...)` at line ~811 to 1500, so the outer bound stays above the sum of the inner stage bounds.
4. In `linux_portable._check_identity`, require `tests_timeout_seconds` to be absent or at most 900, so a record cannot carry an arbitrary bound.
5. Optional but worthwhile: when check.json is present but JUnit is absent, record `unavailable` with `reason_code` `container_timeout` or the check's `failure_stage`, instead of `invalid_runtime_evidence`.

Does it keep "fresh executed evidence"? Yes. The bound limits wall time only. Every suite must still run and pass: `validate_junit` still demands exactly the portable names, with no skips or failures. The ref check, the bundle, the clean clone inside the container and the portable-tier-only identity check are unchanged. Only a slower machine is tolerated. The host default stays 180 s, so the host tier does not silently relax.

Process consequence: `21-QUAL-RECORD.md` says any product-file change after FINAL REF invalidates the evidence and needs a new final reference and a full rerun. `tools/check.py` and `tools/linux_portable.py` are product files, so the fix means a new FINAL REF, a re-run of the clean-clone check and a new Linux run on the new ref. Do not describe the fix as evidence-neutral.

## Warnings

### WR-01: Linux image rebuild re-resolves a mutable tag and overwrites the approved identity

**File:** `tools/linux_portable.py:410-421, 436-472`
**Issue:** Before this phase a recorded image that no longer existed was a hard refusal. Now `_prepare_image(rebuild=True)` treats "no such image" as a cache miss and calls `_build_image`. That pulls `ubuntu:24.04`, a mutable tag, re-records `base_digest`/`base_id` and overwrites `image.json`. The previously approved base digest is silently replaced with whatever the tag resolves to today. The approved-digest checks in `_verify_recorded_image` then pass against the new record. Rebuild is on by default; only `--no-rebuild` avoids it. The branch is also found by substring: `'no such image' in str(error).lower()`.
**Fix:** On a rebuild after a cache miss, pull `identity['base_digest']` (`ubuntu@sha256:...`) instead of `BASE_REF`, and require the inspected `RepoDigests` to contain that digest. Refuse if it differs. Allow tag re-resolution only when no `image.json` exists. Make the default `--no-rebuild` and require an explicit `--rebuild`.

### WR-02: Determinism floors are far below the real counts, so a gutted consumer still passes

**File:** `tools/float_guest.py:582`, `tests/consumer/float.c:171-215`
**Issue:** `DETERMINISM` accepts `checks >= 100` for split, `>= 1` for reset and `>= 1` for two-instance. The consumer produces exactly 183, 3 and 3 (see `build-phase19/float-controls.json`). A consumer that dropped two of the three reset checks, or half the splits, would still satisfy `validate_determinism` and `check.py`. The docs state "183 splits" and "both ... runs", which the validator does not enforce.
**Fix:** Pin exact counts (`{'split': 183, 'reset': 3, 'two-instance': 3}`), or derive the split count from the retired total. Add controls with `checks` one below the expected value.

### WR-03: Consumer only requires one status-register load, but its split boundaries and docs claim "every" one

**File:** `tests/consumer/float.c:130-148`, `docs/compiled-guest.md` (split description)
**Issue:** `make_baseline` detects `LDS Rm,FPSCR` by reading the instruction word at `at.pc` before each single step. It then requires only `status_load_count >= 1U`. The guest has exactly three (`rounding_phases` is 3). If detection under-counted, for example from a `pc` value that is not the next instruction inside a delay slot, the "one either side of every status register load" claim would fail silently and no check would notice. `MAX_STATUS_LOADS` is also an unexplained cap of 16.
**Fix:** Require `status_load_count == 3U` (a named constant that the Python side checks against `oracle['rounding_phases']`), and fail otherwise. Also assert that the load addresses seen are distinct and ascending.

### WR-04: `memcmp` over `db_snapshot` compares trailing struct padding

**File:** `tests/consumer/float.c:112, 178`
**Issue:** `db_snapshot` is 92 bytes of members in a 96-byte struct (`uint64_t retired` forces 8-byte alignment). `db_inspect` does `*out = machine->state` (`src/dreamblast.c:357`). Padding after a struct assignment is unspecified in C. `README.md` records that this exact defect class already produced a false failure in an earlier test and needed a field-wise correction. The consumer memsets `observation` first, but a whole-struct copy is free to overwrite the padding. It passes today by luck of the codegen on two compilers.
**Fix:** Replace both `memcmp(&a->state,&b->state,sizeof(...))` calls with a `snapshot_equal()` that compares `gpr`, `pc`, `loaded`, `retired`, `pending_branch`, `branch_target` and `t` field by field.

### WR-05: Merged-JUnit `suite_order` is derived from the merge, so the order check is tautological

**File:** `tools/check.py:170-173`, `tools/verification.py:validate_suite_order`
**Issue:** `report['suite_order']` is `list(report['test_seconds'])`, which comes from `merge_junit(parts)` in the order the code chose. `validate_suite_order` can therefore never fail for a full-tier run through this driver. The real ordering guarantee is the two sequential `stage()` calls. The validator does not look at `report['stages']`.
**Fix:** Also require in `validate_tier_evidence` that the `stages` list holds `tests-portable` before `tests-local` for tier full, and a single `tests` stage for tier portable, each with `exit_code == 0`. Otherwise reword the docs to say the order is by construction.

### WR-06: Public docs promise a Linux result that the final run did not produce and cite evidence that is not public

**File:** `docs/verification.md:37-48`, `README.md:215-224`
**Issue:** Both say the corrected lane's Linux result "is taken on the final source as the last qualification step and is recorded in the qualification evidence." The qualification record shows the final-source run was UNAVAILABLE (`invalid_runtime_evidence`, tests stage reached the 180 s bound). "The qualification evidence" is a private planning artifact and is not reachable from a public file, which breaks the self-contained rule. The public text also omits that the final run was unavailable, so a reader could infer a pending success.
**Fix:** State in the public docs, in plain terms, that a second portable run on the final source did not complete because the check's fixed 180 s test-stage bound was reached in the translated container, and that no passing Linux result exists for the final source. Drop the pointer to the qualification evidence.

### WR-07: Doc counts contradict each other and the current inventory

**File:** `docs/verification.md:37-46`, `README.md:218`
**Issue:** "all 45 tests of the current portable inventory" appears in the same document that states 47 portable suites. "All 21 mutated Core copies compile warning-free with GCC 13.3" sits next to "29 named float mutants." The eight mutants added in this phase (`fd-slot-spc` ... `fmac-sticky-unit`) were never compiled with GCC 13 (the offline check in the Linux note covered only the 21 old ones, with `-fsyntax-only`). The claim therefore does not cover the lane that would run on Linux.
**Fix:** Say "the 45 tests of the portable inventory at that time" and "21 of the 29 mutated copies" (or compile all 29 with GCC 13.3 offline and say so).

### WR-08: The GCC-warning regression control inspects only the start of each replacement

**File:** `tests/test_linux_portable.py:308-318`
**Issue:** `guarded_then_more.match(row[2])` is anchored at the start of the replacement text only. It misses a guarded statement followed by a second statement later in a multi-line replacement. It also ignores the Core text that follows the anchor on the same line. The real gate is compiling under GCC 13, which has not been done for the 8 new mutants (see WR-07).
**Fix:** Run the regex per line (`re.M`, `finditer`), include the line remainder after the anchor, and compile all mutants with `-Wall -Wextra -Wmisleading-indentation` under GCC where it is available.

### WR-09: The compile-time float-literal scan does not see integer constants converted to float

**File:** `tests/test_float_guest.py:38-60` (`FLOAT_TOKEN`, `scan_source`)
**Issue:** The rule "the only float literals are 0.0f and 1.0f" only matches tokens with a decimal point or exponent. An edit such as `op[4] / 2` or `float k = 3;` introduces a constant operand that GCC converts and may strength-reduce (a divide by a power of two becomes a multiply under some flags), and the scan does not refuse it. The guest's no-folding discipline, which the docs claim ("Operands are read from volatile image data"), is not fully enforced. The provenance suite has no control for it.
**Fix:** Refuse any decimal or hex integer literal other than the address and shift constants the guest needs, or check that every arithmetic operand in the `ROUNDED_FORMS` body and the entry expressions is an `op[...]` access. Add a control with `op[4] / 2`.

## Info

### IN-01: Fixture and literals text still describe the first guest

**File:** `tests/fixtures/sh4/compiled_float.json` (`instruction_evidence`), `tests/fixtures/sh4/float_literals.json` (`derivation.max_retired`)
**Issue:** `instruction_evidence` says the observed forms are LDS FPSCR, FMOV.S, FADD, FSUB and FMUL. The image now holds 16 forms, so the claim is stale and also unchecked. `derivation.max_retired` still reasons from "216 instructions (listing offsets 0x000 to 0x1b0)" and "about 4700". The actual retired count (4710) matches, but the derivation was written for the old image.
**Fix:** Regenerate both texts from the current listing, or state the evidence list as generated by the form-coverage check.

### IN-02: Form coverage is static and counts a form once anywhere in reachable code

**File:** `tools/float_guest.py:374-378`, `paced_guest.reachable_words`
**Issue:** `check_forms` proves a word class is present in statically reachable code, not that it executes. A form could sit under a branch that never runs on the volatile data and still satisfy the check. In practice the 21 result rows and the compare bits catch missing execution for 14 of the forms. FLDS/FSTS are the weak case: the round-trip result equals its input operand, so a plain `fmov` would produce the same bits (the static check is what forces the transfer-register words to exist). Document that coverage is presence plus result agreement, not executed-form coverage.
**Fix:** Optional: have the consumer record the executed opcode set while single-stepping (it already reads `op` per step in `make_baseline`) and require every `FORMS` class in that set.

### IN-03: `-R` regex built from unescaped names

**File:** `tools/check.py:167`
**Issue:** `'^('+'|'.join(group)+')$'` assumes suite names are plain identifiers. `validate_policy` accepts any non-empty string, so a name containing a regex metacharacter would change the selection. The per-part `validate_junit` makes this fail closed, so the effect is a confusing failure, not a pass.
**Fix:** Have `validate_policy` require `re.fullmatch(r'[A-Za-z0-9_]+', name)`.

### IN-04: `LEDGER_PINS` history was edited

**File:** `tools/verification.py:524-526`
**Issue:** The comment says an earlier element must never be edited. The diff reformats the `c2eb42...` and `6e33f4...` entries (one line became two). No digest or count changed, so it is harmless, but it breaks the stated rule and would defeat a line-based history check.
**Fix:** Leave the reformat out, or note it in the pin comment.

### IN-05: First-attempt guard is now per scratch

**File:** `tools/linux_portable.py:768-772`
**Issue:** The "first attempt already recorded" rule used a tracked preflight path. It now reads `scratch/preflight.md`, so a fresh scratch directory can record another `first.json`. This is the intended trade for not writing a tracked file, but the documented rule that the first run's failed result stays on record is no longer enforced by the tool.
**Fix:** Document it in the tool help, or keep a hash of the first record in the scratch root and refuse a second `first.json` anywhere under `build-p18`.

### IN-06: `retired` in the positive report is not compared with the baseline count

**File:** `tools/float_guest.py:574`, `tests/consumer/float.c:275-292`
**Issue:** The positive journey reports `retired` but `validate_report` only checks `0 < retired <= 16384`. The determinism modes derive the exact `retired_total`. A drift in the guest's path length that stays below the bound is invisible in the positive journey.
**Fix:** Pin the retired count in the fixture oracle (4710) and compare it exactly, or have the checks tool cross-check the positive and split reports.

---

_Reviewed: 2026-12-05_
_Reviewer: Claude (gsd-code-reviewer)_
_Depth: standard_
