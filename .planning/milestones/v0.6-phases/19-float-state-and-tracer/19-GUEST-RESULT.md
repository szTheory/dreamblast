# Phase 19 Guest Result (plan 19-16)

Closing gate record for the float state and tracer phase, dated 2026-12-05.

## Installed and relocated results

```
JOURNEY float installed: float guest results and four tiles equal the literals pixel by pixel; wrong-ulp and wrong-rounding each failed with semantic_mismatch
JOURNEY float relocated: float guest results and four tiles equal the literals pixel by pixel; wrong-ulp and wrong-rounding each failed with semantic_mismatch
PASS: installed_consumer fresh/relocated lifecycle and both identity controls executed
CONTROL float installed-wrong-ulp reason=semantic_mismatch exit=77
CONTROL float installed-wrong-rounding reason=semantic_mismatch exit=77
CONTROL float installed-unsupported reason=unsupported_instruction exit=75
CONTROL float relocated-wrong-ulp reason=semantic_mismatch exit=77
CONTROL float relocated-wrong-rounding reason=semantic_mismatch exit=77
CONTROL float relocated-unsupported reason=unsupported_instruction exit=75
PASS: float_guest_contract installed relocated controls=6/6
PASS: float_guest provenance controls=10
```

## Artifact identity

- Guest image: 368 bytes, SHA-256 79e9f4b520a8c5c2d305a8cdbcf50c37d0dd30a63f8014706b7ed8be2582cf18 (fixture dreamblast-original-compiled-float-v1, two rounding phases, FPSCR phase values 0x00040000 and 0x00040001).
- Core identity file text (Release build): `dreamblast-a472ce76b1bae7567281e61f8ceb347627737836024b082835c1c1044c8e6bae`.
- API revision 6, header unchanged; tools/sh4-toolchain.json unchanged.
- Measured at commit 0778cd6 (docs) on the tree used for the checks.

## Check timings (background, headless, serial)

| Check | Suites | Wall seconds | ctest seconds | Outcome |
|---|---|---|---|---|
| scripts/check.sh Release | 59 of 59 | 51 | 48.87 | passed |
| scripts/check.sh sanitizer (Debug, clang) | 59 of 59 | 87 | 83.50 | passed |

Suite inventory: 59 suites, 42 portable, 17 local-toolchain (equal to the registry and the docs sentence). The three mutation lanes, the float lane and the integer lane were green. Pinned counts versus predictions: 174 rows, 32708 scene words, 56074 program words, 14865 diagnostic words (unchanged); float lane files=36 admitted=1121 excluded=16879 refused=13 (equal to the prediction); integer judge output hash equal to the baseline file.

## Final line total

LINE CHECK final: WITHIN total=2569 limit=2650 (validated by tests/test_core_bound.py --record, stage final, live). Below the 2,835 warning level.

## Requirements and evidence

| Requirement | Evidence |
|---|---|
| FPU-02 | tests/test_fpu_state.py (registered suite fpu_state) and the Moves and Transfers sections of 19-LANE-RESULT.md |
| FPU-04 | the refusal sweeps (19-REGRESSION.md refusals section), 19-PROBE.md and the FD refusal policy line (FD=1 stops as a Phase 19 policy) |
| FVEC-01 | 19-LANE-RESULT.md, CLOSURE VERDICT: PASSED (agreement with an emulator-generated subset, never hardware accuracy) |
| GUEST-01 | this record, 19-14 and 19-15 summaries, and the six passing controls above |

## CONTEXT decisions honoured

- Single-precision subset only; PR=1, SZ-related double forms and the Phase 20 forms are refused, not approximated.
- Written FPSCR cause and flag bits are left untouched (see CAUSE-CLEAR below).
- No third-party data committed; the lane is fetch-only and local.
- Public API unchanged at revision 6; results read from guest RAM.
- The diagnostic profile refuses every float form; the scene profile unsupported string is unchanged (revision deferred to Phase 21).
- Core stays within the line rule; no toolchain bootstrap.

## Owner-visible open rules and known limits

- FLUSH-RULE: OPEN (19-GATE.md). Flush after rounding is the default; no literal exercises the differing edge. Phase 20 revisits it with the TestFloat reference.
- CAUSE-CLEAR: known deviation (19-GATE.md). The manual clears cause bits at the start of each arithmetic operation; the project keeps written cause and flag bits. The corpus cannot separate the two.
- FD=1 refusal is a Phase 19 policy to be replaced by the FPU-disable exception in Phase 20.
- Pair alignment rule (multiple of 8) rests on the corpus exclusion rule; the manual text was not confirmed offline. Pair stores to the device window are simplified to two checked 4-byte accesses.
- FPSCR loads have no admitted corpus evidence (hand-derived literals only).
- The one-phase rounding fallback is not in use; the guest exercises both rounding modes.
- The scene profile's unsupported description still names the FPU; revising the string is deferred to Phase 21.
- Agreement is with an emulator-generated subset only. No hardware accuracy, float exception behaviour or Phase 20 form is claimed.

GUEST VERDICT: PASSED
