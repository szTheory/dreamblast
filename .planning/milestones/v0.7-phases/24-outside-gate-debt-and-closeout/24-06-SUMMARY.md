---
phase: 24-outside-gate-debt-and-closeout
plan: "06"
subsystem: public-docs
tags: [docs, qualification, check-costs, native-preflight]
requires: [24-05]
provides:
  - native preflight record (AVAILABLE)
  - video part of "What is and is not qualified" with outside result and non-claims
  - measured check-costs paragraph and swept public counts
key-files:
  created:
    - .planning/phases/24-outside-gate-debt-and-closeout/24-NATIVE-PREFLIGHT.md
  modified:
    - docs/verification.md
    - README.md
decisions:
  - "Public text states the Linux run covers the portable tier only and makes no Linux pass claim; Linux run 1 was UNAVAILABLE (container_timeout from host load)."
  - "No native-observation sentence is written because the preflight is AVAILABLE; FINAL REF must rerun the lane."
metrics:
  tasks_completed: 3 of 3
status: complete
actuals:
  tasks: 3
  commits: 3
start_head: fe34cb41cfa472af8a6ca55c638ae80b584ae0f5
---

# Phase 24 Plan 06: Public video wording, native preflight and measured costs Summary

The guide now has a video part with printed counts, API revision 7, the outside example result and every required non-claim; the check-costs paragraph carries both measured full-tier runs; the native paced lane preflight ran in the background and is AVAILABLE.

START=fe34cb41cfa472af8a6ca55c638ae80b584ae0f5. Commits: d69564f (Task 1), 64e7aca (Task 2), f6ee7b1 (Task 3). `git diff --quiet fe34cb4 -- src include tests tools CMakeLists.txt` exits 0.

## Outcome by task

1. **Task 1 (tracer), d69564f.** NATIVE PREFLIGHT: AVAILABLE. Attempt 1 on the retained Release build failed with `IDENTITY_MISMATCH` (measured: `CMakeLists.txt` hash differs from the canonical check because f405593 moved a test timeout after that check ran). Resolved within limits with one more serial background Release full check in a separate directory (portable 52 suites, local 21, passed), then positive PASS (`ticks=19 draws=40 responder=3 resets=1 own-window=unavailable`) and controls 3/3. No focus taken, no foreground, no administrator action. Not qualification evidence.
2. **Task 2, 64e7aca.** `docs/verification.md` section "What is and is not qualified" split into a float part and a video part: Holly state suite 22 groups (outside 879 checks), lane 45/45 with 8/8 self-controls, model suite 6 groups 6/6 controls, video guest installed and relocated 10/10, admission 12/12, revision 7; the outside paragraph for `OUTSIDE GATE: PASSED` (declared original stand-in font, declared cable-port, cache-control, PREF and register-sequence rules, not the Sega ROM font, no VGA or BIOS fidelity, not Holly or SPG coverage); all non-claims; Linux portable-tier-only scope. README gained the video example paragraph (link, licence-basis sentence, fetch/build/run commands, rights note, pointer to the guide section) and the unqualified-routes sentence. The no-native-observation sentence is absent because the preflight is AVAILABLE (verify checks this match).
3. **Task 3, f6ee7b1.** Check-costs paragraph replaced with the Release run (73 suites, 52 portable 84.632 s, 21 local 15.854 s, five slowest per tier, stage seconds, total 102.258 s) and the sanitizer run (283.374 s total, video_guest_contract 83.733 s, 52 and 21 suites, portable stage margin about 8 percent), serial note, "No delivery wait was measured." Count sweep: Holly mutation count 32 to 45 with the thirteen outside defects named; outside 879 added to the printed groups (equals the Release db-holly-state GROUP lines); inventory sentence already 73/52/21; Core 3,003 sentence already correct. `docs/compiled-guest.md` names no counts and not the outside example, so it is unchanged.

## Gates run (all exit 0)

Task 2 verify, Task 3 verify (cost paragraph, evidence contract, mutant count vs EXPECTED_MUTANTS and ledger, Holly group totals vs the printed binary, public header unchanged), `test_evidence_contract.py --group public`, `test_core_bound.py`, added-line frame-rate scan since 0eae4d0 (empty).

## Deviations from Plan

- **[Rule 3 - Blocking] Stale canonical Release check for the native driver.** The first preflight attempt failed with IDENTITY_MISMATCH because f405593 changed `CMakeLists.txt` after the Release check; fixed by a new serial Release full check into `build-p24-pre` (ignored directory) so the cost record's report stays as measured. Consequence for plan 24-08: the native lane needs a fresh canonical Release check on the final tree.
- Sanitizer cost figures are the third (passing) run recorded by the orchestrator on a quiet host; the public paragraph names the two earlier timeouts and the single raised test bound (30 to 150 s). Mutant concurrency (four workers) is from the printed lane line of 24-COST-RECORD.md.
- The public paragraph says the Core grew by 47 lines for the outside example (measured, from the gate verdict); no planning id or path is in public text.

## Known Stubs

None.

## Threat Flags

None. No src, include, tests, tools or CMakeLists.txt edit; no identifier or private path in public files (public evidence group passes).

## Measured, inferred, unknown

Measured: all counts and costs above, the preflight lines. Inferred: sanitizer slowdown cause (instrumentation). Unknown: Linux final-reference result (run 1 was UNAVAILABLE; no Linux pass is claimed), native result at FINAL REF.

## Self-Check: PASSED

Commits d69564f, 64e7aca, f6ee7b1 exist; 24-NATIVE-PREFLIGHT.md exists; docs and README edits present.
