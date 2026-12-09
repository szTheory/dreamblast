# Phase 19 regression record

Plans 19-08, 19-10 and 19-12 append their own sections below.

## Tracer Core change (plan 19-05) - 2026-12-05

Commands run, in the background, serially, headless:

1. `ctest --test-dir build -R '^(timer_mutation_lane|paced_mutation_lane|serial_mutation_lane)$'`: 3 of 3 passed (every anchor exactly once).
2. `scripts/check.sh` (full tier): 53 of 53 suites passed, 47 s wall time; evidence validated fresh in build/evidence/check.json. The first full run had one red suite, scene_qualification_contract, whose literal inventory did not yet list the fpu_state suite added in plan 19-03; the pin was repaired (not a stale retained record) and the second full run was green.
3. Integer lane: `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build/db-vector-judge` prints `PASS: integer_vectors files=151 admitted=57897 excluded=17603 unjudged=1 controls=3/3 rejected`; the SHA-256 of its full output equals the baseline in build-vectors/integer-judge.sha256 (captured before any Core edit). Integer manifest, ledger, src and include are byte-identical to HEAD.
4. `tests/test_evidence_contract.py --group public`: passed.

Pins restored from the predictions in float_pins.json (never read back from the Core): 158 rows, 30802 scene words, 54168 program words, 14865 diagnostic words.

Retained records refreshed: none. No retained consumer or run record went stale; no record was edited by hand.

REGRESSION CHECK tracer: PASSED

## Moves Core change (plan 19-08) - 2026-12-05

Commands run, in the background, serially, headless:

1. `ctest --test-dir build -R '^(timer_mutation_lane|paced_mutation_lane|serial_mutation_lane)$'`: 3 of 3 passed (every anchor exactly once), 9 s.
2. `scripts/check.sh` (full tier), first run: 53 of 54 suites passed, 50 s. The one red suite, scene_qualification_contract, failed on its literal inventory: the numeric Core-bound suite added to the required list in plan 19-06 was never added to that test's expected sets (a pin left from plan 19-06, not a Core effect). The pin was repaired in tests/test_scene_qualification.py (core_bound added to the full and portable sets, portable count 39 to 40).
3. `scripts/check.sh` (full tier), second run: 54 of 54 suites passed, 47 s wall time (46.9 s in the evidence); evidence validated fresh in build/evidence/check.json, outcome passed.
4. Integer lane: `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build/db-vector-judge` prints `PASS: integer_vectors files=151 admitted=57897 excluded=17603 unjudged=1 controls=3/3 rejected`; the SHA-256 of its full output equals the baseline in build-vectors/integer-judge.sha256.
5. `tests/test_evidence_contract.py --group public`: passed. `tests/test_float_pins.py --group all --stage moves`: passed (20 rows, 6 controls). include/ and tools/sh4-toolchain.json unchanged.

Pins set from the predictions in float_pins.json (never read back from the Core): 165 rows, 32084 scene words, 55450 program words, 14865 diagnostic words.

Suite count: 54 (full tier). Total elapsed for the sweep: lanes 9 s, first check 50 s, second check 47 s.

Retained records refreshed: none. No retained consumer or run record went stale; no record was edited by hand.

REGRESSION CHECK moves: PASSED

## Transfers Core change (plan 19-10) - 2026-12-05

Commands run, in the background, serially, headless:

1. `ctest --test-dir build -R '^(timer_mutation_lane|paced_mutation_lane|serial_mutation_lane)$'`: 3 of 3 passed (every anchor exactly once), 8 s.
2. `scripts/check.sh` (full tier), first run: 53 of 54 suites passed. The red suite, system_state, failed on its list of undecoded neighbour words: five of the words (LDS Rm,FPUL, STS FPUL,Rn, STS FPSCR,Rn, STS.L FPUL,@-Rn and STS.L FPSCR,@-Rn) are now decoded rows, which is the intended effect of this stage and not a Core defect. The five words left that list in tests/test_system_state.c (LDS Rm,FPSCR stays: the zeroed register fails the FPSCR screen, so the word still stops as unsupported).
3. `scripts/check.sh`, second run: 53 of 54; system_provenance failed because the retained system fixture held the word count and digest of that list, the five neighbour literals, the literals file digest and the reviewed policy pin. Repaired as stale records (not edited to match a Core defect): the five neighbour entries were removed from tests/fixtures/sh4/system_literals.json, and the word count (59 to 54), the list digest, the literals digest in tests/fixtures/sh4/system.json and the reviewed pin in tests/test_system_metadata.py were recomputed with that suite's own digest functions.
4. `scripts/check.sh`, third run: 54 of 54 suites passed, 46 s wall time; evidence validated fresh in build/evidence/check.json, outcome passed.
5. Integer lane: `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build/db-vector-judge`: the SHA-256 of its output equals build-vectors/integer-judge.sha256.
6. `tests/test_evidence_contract.py --group public`: passed. `tests/test_float_pins.py --group all --stage transfers`: passed (20 rows, 6 controls). include/ and tools/sh4-toolchain.json unchanged.

Pins set from the predictions in float_pins.json (never read back from the Core): 174 rows, 32708 scene words, 56074 program words, 14865 diagnostic words.

Retained records refreshed: the system fixture and its literals file as described in item 3, by recomputing their digests; no other retained consumer or run record went stale.

REGRESSION CHECK transfers: PASSED

## Refusals Core change (plan 19-12) - 2026-12-05

Commands run, in the background, serially, headless:

1. `ctest --test-dir build -R '^(fpu_state|system_state_probe|serial_capture|float_pins|timer_mutation_lane|paced_mutation_lane|serial_mutation_lane|vector_contract|core_bound)$'`: 9 of 9 passed (every anchor exactly once in the three mutation lanes), 11 s. Before the guard the state suite stopped at the PR=1 row sweep and the system probe at the SR.FD row (the recorded red run).
2. `scripts/check.sh` (full tier): 54 of 54 suites passed, 50 s wall time; evidence validated fresh in build/evidence/check.json, outcome passed. No suite needed a repair.
3. Float lane: `python3 -I tools/vectors.py judge --lane float --corpus build-vectors/sh4 --harness build/db-vector-judge` prints `PASS: float_vectors files=36 admitted=1121 excluded=16879 pending=0 refused=13 controls=5/5 rejected`, the counts of the transfers stage; the guard changed no judged count.
4. Integer lane: the SHA-256 of the judge output (626c4dd0c9e7c5a41069f01e0596bca4f9994088379e880e5a81beff14a47303) equals build-vectors/integer-judge.sha256.
5. `tests/test_evidence_contract.py --group public`: passed. `tests/test_float_pins.py --group all --stage auto`: `PASS: float_pins rows=20 anchors=45 words=6 source=5 api=2 controls=35`. `git diff --quiet HEAD -- include` and tools/sh4-toolchain.json unchanged (API revision 6, header digest pinned).

Pins: unchanged decode counts (174 rows, 32708 scene words, 56074 program words, 14865 diagnostic words); the guard adds no row.

Retained records refreshed: none. No retained consumer or run record went stale; no record was edited by hand. The installed and relocated guest contracts ran inside the check.

REGRESSION CHECK refusals: PASSED

## Final sweep (plan 19-16, 2026-12-05)

1. `scripts/check.sh` Release (background, headless): 59 of 59 suites passed, 51 s wall time (ctest 48.87 s); fresh executed evidence validated, outcome passed. Includes the three mutation lanes (timer, paced, serial), the installed and relocated float guest contracts and the float and integer vector suites.
2. Sanitizer check (Debug, clang, sanitizers on, isolated build directory, same background mode): 59 of 59 passed, 87 s wall time (ctest 83.50 s); outcome passed.
3. Float lane: `PASS: float_vectors files=36 admitted=1121 excluded=16879 pending=0 refused=13 controls=5/5 rejected`, equal to the prediction.
4. Integer lane: judge output SHA-256 626c4dd0c9e7c5a41069f01e0596bca4f9994088379e880e5a81beff14a47303 equals build-vectors/integer-judge.sha256.
5. `tests/test_float_pins.py --group all --stage transfers`: `PASS: float_pins rows=20 anchors=45 words=6 source=5 api=2 controls=35`. Pins unchanged: 174 rows, 32708 scene words, 56074 program words, 14865 diagnostic words.
6. `git diff --quiet HEAD -- tools/sh4-toolchain.json include src`: clean (API revision 6, header unchanged). `tests/test_evidence_contract.py --group public`: passed; inventory sentence 59 suites, 42 portable, 17 local-toolchain, equal to the registry.

REGRESSION CHECK final: PASSED
