---
phase: 19-float-state-and-tracer
plan: "03"
subsystem: sh4-fpu-core
tags: [sh4, fpu, binary32, fpscr, tracer, core]
requires: ["19-02"]
provides:
  - private float state (fr[32], fpscr, fpul) reset by db_create, db_load and db_reset
  - src/db_fpu.c own pure binary32 add with a rounding-mode argument
  - four pinned tracer decode rows and execute_fpu (LDS FPSCR, FMOV.S load and store, FADD)
  - tests/test_fpu_state.c (ctest fpu_state), registered as one portable required suite
affects: [19-04, 19-05, 19-06, 19-07, 19-08]
tech-stack:
  added: []
  patterns: [literal-first tests, pure unit with rounding mode as argument, refusal before any write]
key-files:
  created:
    - src/db_fpu.c
    - tests/test_fpu_state.c
  modified:
    - src/db_cpu.c
    - src/db_internal.h
    - src/dreamblast.c
    - CMakeLists.txt
    - tests/required-suites.json
    - docs/verification.md
    - tests/test_audio_counter.c
    - tests/test_system_probe.c
    - tests/test_timer_probe.c
key-decisions:
  - "Flush after rounding is used for a result below the minimum normal; the flush-order rule stays OPEN and no literal exercises the differing edge"
  - "FADD refuses (unsupported stop, nothing changed) when already-loaded FPSCR is outside the reachable subset"
  - "A result below the minimum normal is returned as a same-signed zero inside the unit; the wrapper flushes denormal inputs and screens NaN"
requirements-completed: []
duration: 55 min
completed: 2026-12-05
status: complete
commits: 3
plan_head_before: ee250fdcb62c562560ae6610f52b4cb14fe099a2
plan_head_after: 46f39a9d5d17e50580579f7d1c05deb1ab0b1644
actuals:
  tokens: 45000
  tasks: 2
  commits: 3
---

# Phase 19 Plan 03: Float state and tracer Summary

Own C17 binary32 add (round to nearest even and toward zero, DN=1 flush, SH-4 canonical NaN) with FR/FPSCR/FPUL private state, four pinned decode rows and a literal-first suite that drives LDS FPSCR, FMOV.S and FADD end to end through the public API in the scene and program profiles.

## Tasks

| Task | Commit | What |
|---|---|---|
| 1 Tracer | eaa292e | state, db_fpu.c, 4 rows, execute_fpu, fpu_state suite, registration, inventory sentence |
| 2 RED | d95eaa4 | special-value literals, failing on wrong values |
| 2 GREEN | 46f39a9 | zeros, infinities, NaN screening, overflow, flush |

## Red states recorded

- Task 1: the first build of db-fpu-state failed to compile for the right reason: `no member named 'fr' in 'struct db_machine'`, and the same for `fpscr` and `fpul` (the private fields did not exist).
- Task 2: the pre-Core run failed on a wrong value, not a compile error: `overflow-positive (dreamcast-direct-load-scene): stop=0 retired=9 stored=7FFFFFFF expected=7F800000`. The post-Core run passes in both profiles.

## Verification (real runs)

- `ctest -R '^fpu_state$'`: passed (0.02 s), both profiles; the diagnostic profile refuses all four tracer words plus the swapped control word, whole machine unchanged.
- Destination field: 1.0 + 2.0 gives FR0 = H'40400000 with FR1 left at H'40000000; the swapped word H'F100 leaves FR0 at H'3F800000 and writes FR1 (asserted). RN gives H'3F800001 and RZ H'3F800000 for H'3F800000 and H'33C00000.
- Refused FPSCR values (PR, SZ with PR, RM 2, RM 3, DN clear, each of five enable bits) stop DB_STOP_UNSUPPORTED_OPCODE, retired 0, whole-struct memcmp equal, twice in a row.
- 24 special-value rows run in both rounding modes and both operand orders. Extra check (not committed): the Core unit compared against tools/float_model.py on 60,000 random operand pairs (close exponents, extremes): 0 differences.
- `tests/test_float_pins.py --group all --stage tracer`: `PASS: float_pins rows=20 anchors=45 words=6 controls=6`
- `tests/test_tier_contract.py`: `PASS: tier_contract portable=39 local_toolchain=14 ... full:53`
- `tests/test_evidence_contract.py --group public`: `GROUP public pass controls=3`
- `git diff --quiet HEAD -- include`: exit 0; the forbidden host-float token grep over src: no match; `git ls-files src/db_fpu.c`: tracked.
- Core size (tracked src and include): 2,436 lines (was 2,294; stop rule 3,150, warn 2,835).
- Inventory sentence now reads: The current required inventory contains 53 suites: 39 portable and 14 local-toolchain. (equals the computed lengths).

## Expected red until plan 19-05 (full ctest: 8 of 53 fail)

- system_state_probe: row count assertion (`TABLE_ROW_COUNT == 154U`), now 158
- serial_capture: decode-set counts (53384 program words, 30018 scene words), now 54168 and 30802
- vector_contract, integer_vectors: `unlisted_word: 768 decoded word(s) match no pattern, first f000 f008 f00a` (float words in the integer lane coverage)
- serial_mutation_lane: pins on Core source text
- harness_contract (`foreign build identity`), measurement_contract (`wrong benchmark identity/schema/API`), scene_qualification_contract: build/source identity pins that move with any Core source change. I did not run these at the previous commit to prove they were green before; the reasons shown are identity mismatches that this change causes.

This plan alone is not a safe stopping point; plan 19-05 follows at once, and plan 19-07 must report TRACER VERDICT: PASSED before the tracer counts as complete.

## Gate verdict lines (verbatim, from the gate record read before editing the Core)

- `GATE VERDICT: PASSED`
- `FLUSH-RULE: OPEN`

No tracer verdict is produced by this plan (plan 19-07).

## Census decisions applied

- BANK-MAP: the private array holds physical banks (bank 0 then bank 1); the register view XORs the index with 16 when FPSCR.FR is set. The corpus naming (fp1 is the front view for either FR value) is a harness mapping for the judge in plans 19-07 and later, not a Core layout; a test pins FR=1 landing in physical entries 16 to 31.
- Pair access (8-byte one access, address multiple of 8) belongs to plan 19-08; nothing here uses pairs.
- FLUSH-RULE is OPEN: no literal covers the edge where the two variants differ; the test file says so in one comment.
- CAUSE-CLEAR: arithmetic never touches cause or flag bits (the recorded deviation from the manual's clear-at-start); a valid FPSCR with cause and flag bits reads back exactly.

## Deviations from Plan

### Auto-fixed Issues

**1. [Rule 3 - Blocking] Source-including probes needed the new unit**
- **Found during:** Task 1 full build
- **Issue:** tests/test_audio_counter.c, tests/test_system_probe.c and tests/test_timer_probe.c include the Core sources directly; the new unit left an undefined link symbol and broke the whole build.
- **Fix:** one added include line for src/db_fpu.c in each; no other edit to those files (their pins stay for plan 19-05).
- **Files modified:** the three files above
- **Commit:** eaa292e

**2. [Rule 2 - Missing safety] FADD refuses a loaded FPSCR outside the reachable subset**
- **Found during:** Task 1 (research pitfall: initial vector state is written directly)
- **Fix:** execute_fpu returns the unsupported refusal for FADD when PR, DN, enable or RM are outside the subset, so a wrong mode is never computed with DN=1 rules. Not reachable through public calls.
- **Commit:** eaa292e

**3. [Placement] Denormal-result flush lives in the unit**
- The plan placed the result flush in the wrapper. A result below the minimum normal after 24-bit rounding is returned as a same-signed zero by `fpu_add`, because the unit rounds with an unbounded exponent and a denormal encoding could not carry that value. The wrapper flushes denormal inputs and screens NaN as planned. Behaviour equals the model's "after" variant.

None otherwise; no public header change, API revision 6, tools/sh4-toolchain.json untouched, no third-party source.

## Known Stubs

None.

## Threat Flags

None. Mitigations present: FPSCR refusal before any write (T-19-08), load and store fault paths reused (T-19-09), no globals or host float (T-19-10), include/ unchanged (T-19-11), destination-field proof and swapped control (T-19-41).

## Self-Check: PASSED

Files found: src/db_fpu.c, tests/test_fpu_state.c. Commits found in HEAD: eaa292e, d95eaa4, 46f39a9.
