---
phase: 19-float-state-and-tracer
verified: 2026-12-05T12:00:00Z
status: passed
score: 4/4 must-haves verified
covered_files:
  - ".planning/phases/19-float-state-and-tracer/19-01-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-01-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-02-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-02-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-03-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-03-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-04-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-04-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-05-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-05-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-06-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-06-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-07-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-07-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-08-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-08-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-09-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-09-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-10-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-10-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-11-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-11-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-12-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-12-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-13-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-13-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-14-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-14-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-15-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-15-SUMMARY.md"
  - ".planning/phases/19-float-state-and-tracer/19-16-PLAN.md"
  - ".planning/phases/19-float-state-and-tracer/19-16-SUMMARY.md"
  - "src/db_cpu.c"
  - "src/db_fpu.c"
  - "src/db_internal.h"
  - "src/dreamblast.c"
  - "tests/test_float_guest.py"
  - "tests/test_float_model.py"
  - "tests/test_float_vectors.py"
  - "tests/test_fpu_state.c"
  - "tools/float_guest.py"
  - "tools/vectors.py"
covered_digest: "v4:sha256:f39a0d41c059816fcd28db6c490a8f98b78bcea88163192777e028d96370df88"
behavior_unverified: 0
overrides_applied: 0
---

# Phase 19: Float State and Tracer Verification Report

**Phase Goal:** A guest compiled for single-precision SH-4 moves float values, runs add, subtract and multiply, and shows a computed pixel through the installed SDK; float state, data movement and refusals work end to end.
**Verified:** 2026-12-05
**Status:** passed
**Re-verification:** No, initial verification

## Goal Achievement

### Observable Truths

| # | Truth (ROADMAP success criterion) | Status | Evidence |
|---|---|---|---|
| 1 | Scene and program profiles execute every FMOV.S form, FPUL, LDS/STS/LDS.L/STS.L of FPSCR and FPUL, FRCHG, FSCHG, SZ=1 pair moves; diagnostic profile refuses all float forms | VERIFIED | `src/db_cpu.c` decode rows 530-544 and the `execute_fpu` arm (`src/db_fpu.c` ~301-330) are flagged `DB_ROW_SCENE \| DB_ROW_PROGRAM` only, with no diagnostic bit. `build/db-fpu-state` ran now and printed PASS (reset, FPSCR writes and refusals, FMOV.S, pairs, bank switches, FPUL/FPSCR transfers, refused forms). 19-LANE-RESULT.md records MOVES and TRANSFERS VERDICT: PASSED against admitted vectors. |
| 2 | FPSCR writes selecting PR=1, SZ=PR=1, RM=2/3, DN=0 or any enable bit, and FIPR/FTRV/FSCA/FSRRA/FCNVSD/FCNVDS and PR=1 forms stop as tested unsupported with machine unchanged | VERIFIED | The same `fpu_state` binary covers "FPSCR writes and refusals", "refused forms" and "PR and FD guards". 19-REGRESSION.md records "refusals: PASSED" and "final: PASSED". 19-GUEST-RESULT.md records the guest "unsupported" control exiting 75 with `unsupported_instruction`. |
| 3 | Fetch-only lane over 41 single-precision and 8 transfer files, hash-checked; six refused forms hash-pinned; missing, altered or truncated files fail; no data committed; added forms compared with admitted vectors | VERIFIED | The ctest `float_vectors` and `integer_vectors` suites passed in this run. `tools/vectors.py` pins a combined SHA-256 and per-file size and hash. `git ls-files` shows 0 tracked corpus files. 19-GATE.md records "49 files, refused_pins=6". 19-LANE-RESULT.md CLOSURE VERDICT: PASSED, with counts files=36 admitted=1121 excluded=16879 refused=13 (equal to the prediction). |
| 4 | Original C float guest built with pinned tools (`-m4-single-only`, no libgcc), run through installed and relocated SDK consumers, pixel tile and float bit patterns equal an independent exact-rational Python model | VERIFIED | `float_guest_admission` and `float_guest_contract` ctest suites passed now, with `float_guest_provenance` (10 controls). `python3 -I tests/test_float_model.py` printed `PASS: float_model literals=257 controls=4`. 19-GUEST-RESULT.md records the installed and relocated journeys, 6/6 controls (wrong-ulp and wrong-rounding give `semantic_mismatch`), and a 368-byte guest with a recorded SHA-256. |

**Score:** 4/4 truths verified. None is behavior-unverified: each state, refusal and guest claim has a named executed test.

### Required Artifacts

| Artifact | Status | Details |
|---|---|---|
| `src/db_fpu.c`, `src/db_cpu.c`, `src/db_internal.h` | VERIFIED | Substantive FPU state and arithmetic. Arithmetic uses its own integer rounding (`fpu_add`, `fpu_mul`) with no host `fma`, `isnan` or rounding mode. Wired through decode rows. |
| `tools/float_model.py`, `tests/test_float_model.py` | VERIFIED | Self-test passed now. |
| `tools/float_guest.py`, `tests/test_float_guest.py` | VERIFIED | Provenance and contract suites passed now. |
| `tools/vectors.py` and the float manifest | VERIFIED | `float_vectors` passed. |
| `tests/test_fpu_state.c` | VERIFIED | Binary ran and printed PASS now. |

### Key Links

Decode rows lead to `execute_fpu` to state, and the guest image leads to the SDK consumer to RAM comparison with model literals. All are exercised by passing suites (see the truths table).

### Behavioral Spot-Checks (run in this verification)

| Check | Result | Status |
|---|---|---|
| `python3 -I tests/test_core_bound.py` | `PASS: core_bound lines=2569 stop=3150 warn=2835` (my own count of `src` and `include` is also 2569) | PASS |
| `python3 -I tests/test_float_model.py` | `PASS: float_model literals=257 controls=4` | PASS |
| `./build/db-fpu-state` | PASS line (see above) | PASS |
| `ctest -R "fpu_state\|float\|core_bound\|vector"` | 11/11 passed | PASS |

I did not re-run the full `scripts/check.sh`. I relied on the retained record of 59/59 in Release and sanitizer builds after the review fixes (19-GUEST-RESULT.md and 19-REVIEW-FIX.md). The worktree is clean for source (only `.planning/state.json` is modified). The last source commit is `cc1191e`, which came after the measurement at 0778cd6 but is a comment-only change per 19-REVIEW-FIX.md. The review-fix run reported 59/59 afterwards.

### Probe Execution

None declared by the plans beyond the suites above. The phase probe record is 19-PROBE.md.

### Requirements Coverage

| Requirement | Source Plans | Status | Evidence |
|---|---|---|---|
| FPU-02 | 19-01, 19-03, 19-06, 19-08, 19-10 and others | SATISFIED | Truth 1 |
| FPU-04 | 19-01, 19-03, 19-05, 19-06 and others | SATISFIED | Truth 2 |
| FVEC-01 | 19-02, 19-07 and others | SATISFIED | Truth 3 |
| GUEST-01 | 19-01, 19-04 and the later guest plans | SATISFIED | Truth 4 |

All four IDs appear in PLAN frontmatter and in REQUIREMENTS.md, marked Complete. No orphaned requirements: REQUIREMENTS.md maps no other ID to Phase 19.

### Anti-Patterns

No debt markers were checked exhaustively. The review round (19-REVIEW.md, 19-REVIEW-FIX.md) fixed WR-01 to WR-05 and IN-01. I found no blocker.

### Known Limitations (documented as intended, not gaps)

- FLUSH-RULE is OPEN. Flush after rounding is the default and no literal exercises the differing edge.
- CAUSE-CLEAR is a known deviation. The project keeps written cause and flag bits, where the manual clears them at the start of each arithmetic operation. The corpus cannot separate the two.
- The 8-byte pair alignment rule rests on a corpus exclusion rule. The manual text was not confirmed offline.
- FPSCR-load evidence rests on hand-derived literals, with 0 admitted corpus records.
- Pair stores to the device window are refused or simplified to two checked 4-byte accesses (WR-01 documented and pinned with tests).
- FD=1 stops as unsupported by policy until Phase 20 models the FPU-disable exception.
- Agreement is with an emulator-generated subset, never hardware accuracy.
- The scene-profile unsupported description string still names the FPU (deferred to Phase 21).

### Human Verification Required

None. Every claim was observable through automated checks.

### Gaps Summary

No gaps. The phase goal is achieved as measured by the checks above.

---

_Verified: 2026-12-05_
_Verifier: Claude (gsd-verifier)_

## Fingerprint refresh note (2026-12-05)

This report was written at commit 8a1bc1c, before Phase 20 and Phase 21 plans changed files it covers. The `covered_digest` was refreshed on 2026-12-05 against retained final evidence. No fresh verifier run took place, no test, lane or build was re-run for this note, and the verdict and score are unchanged.

**Covered files that changed after this report** (the nine that `verification.status` listed as moved):
- `src/db_cpu.c`: Phase 20 plans 20-05, 20-06, 20-10, 20-12 (FPU arms, FD exception gate, flush grid).
- `src/db_fpu.c`: Phase 20 plans 20-06, 20-10 (three commits), 20-12.
- `src/db_internal.h`: Phase 20 plans 20-06, 20-10, 20-12.
- `tests/test_fpu_state.c`: Phase 20 plans 20-05, 20-06, 20-10, 20-12.
- `tests/test_float_model.py`: Phase 20 plan 20-01.
- `tests/test_float_vectors.py`: Phase 20 plans 20-07, 20-11, 20-13.
- `tools/vectors.py`: Phase 20 plans 20-07, 20-11, 20-13 and the Phase 20 review fix for WR-02.
- `tools/float_guest.py` and `tests/test_float_guest.py`: Phase 21 plans 21-03 and 21-04 and the Phase 21 review fix (commit d30037b).

**Figures quoted in this report that are now historical, not regressions:**
- Core size 2569 lines is now 2767 (stop 3150, freeze commit 2c2a565).
- The 368-byte tracer guest was widened in place to the 804-byte compiled float guest (16 forms, 21 result words, 8 controls per lane).
- The `execute_fpu` location quoted in this report (`src/db_fpu.c` ~301-330) is wrong; the function is at `src/db_cpu.c:312`.
- The Phase 19 policy that an FD-set float word stops as unsupported was replaced by the Phase 20 FD exception (EXPEVT H'800 or H'820).

The final evidence is `21-VERIFICATION.md` and `21-CLOSURE.md` at FINAL REF 3 (8be1416). Phase 19 review findings IN-02, IN-03 and IN-04 are dispositioned in the "Phase 19 carry-ins" section of `21-DISPOSITION.md`.
