# Phase 20 regression record

Each Core-changing plan appends one dated section below. Sections are measured by the plan that owns them.

## Recorded red runs

Command (run in the background, headless, on the unchanged Core: `git diff --quiet HEAD -- src include` held before the run): `cc -std=c17 -O1 -Wall -Wextra -Wpedantic -Iinclude -Isrc -Ibuild/generated/Release tests/test_float_literals.c src/*.c -o <scratch>/dbfl && <scratch>/dbfl --group fd-exception`

2026-12-05, plan 20-05, first failing line (the suite exited 1 with this the only stderr line):

```
FAIL group=fd-exception case=fd-plain-fadd profile=scene line=213: result.stop == DB_STOP_BUDGET
```

RED RUN fd-exception: FAIL group=fd-exception - the build is clean (no warning); the first case stops because the unchanged Core refuses an FPU word with SR.FD set as an unsupported opcode instead of taking the exception, which is the behavior under test (not a build or harness error).

## FD Core change (plan 20-05) - 2026-12-05

Commands run, in the background, headless, serially:

1. Direct build and run of the literals suite with the lane's compile flags: `fd-exception` group and the whole suite print `PASS: float_literals groups=1 literals=32` (scene and program profiles, handler-observed values plus private-field cross-check), under 1 s. This is the green run that follows the red run above.
2. `cmake --build build` then `ctest --test-dir build -R '^(fpu_state|system_state_probe|timer_mutation_lane|paced_mutation_lane|serial_mutation_lane|float_pins|float_breadth_pins|core_bound|evidence_contract)$'`: 9 of 9 passed, 9 s (every anchor exactly once in the three mutation lanes: timer 2.2 s, paced 2.3 s, serial 3.6 s).
3. Integer lane: `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build/db-vector-judge | sha256sum | diff - build-vectors/integer-judge.sha256` printed nothing (equal), 1 s.
4. Float lane: `python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build/db-vector-judge` prints `PASS: float_vectors files=36 admitted=1121 excluded=16879 pending=0 refused=13 controls=5/5 rejected`, equal to the pre-written prediction (FD=1 records stay excluded by rule; no new form decodes), under 1 s.
5. `scripts/check.sh` (full tier): 60 of 60 suites passed, 50 s wall time (48.5 s of tests); evidence validated fresh in build/evidence/check.json. No suite needed a repair beyond the pins below.
6. `python3 -I tests/test_evidence_contract.py --group public`: passed (170 public files scanned). `python3 -I tests/test_float_breadth_pins.py --group all --stage none`: passed with the flush-grid group still printed as PENDING. `git diff --quiet HEAD -- include`: no public header change.
7. Core line total: `python3 -I tests/test_core_bound.py` prints `PASS: core_bound lines=2593 stop=3150 warn=2835`; the record 20-LINE-RECORD.md holds `LINE CHECK p20-fd: WITHIN total=2593 limit=2820` and validates with `--record ... --stage p20-fd --live`.

Stale pins repaired, from the manual entry state and not from a Core read-back (the Phase 19 policy that SR.FD stops unsupported was stale by design of this plan): tests/test_fpu_state.c (test_fd_policy now checks EXPEVT H'800, SPC, SSR, SGR, MD RB BL, bank exchange and no other change for every pinned row word, then clearing FD restores execution; its header comment), tests/test_system_probe.c (the fadd-sr-fd1 refusal row removed and the parallel FPSCR initializer shortened so the PR=1 entry still lines up), and the three public docs (docs/verification.md, docs/compiled-guest.md, README.md) now state the exception behavior with the refused-form list kept.

Pins unchanged: 174 rows, 32708 scene words, 56074 program words, 14865 diagnostic words (the FD check adds no decode row).

Retained records refreshed: none. No retained consumer or run record went stale; no record was edited by hand.

REGRESSION CHECK fd: PASSED

## Batch A red runs (plan 20-06) - 2026-12-05

Command (run headless on the unchanged Core: `git diff --quiet HEAD -- src include` held before the runs; the build printed no warning): `cc -std=c17 -O1 -Wall -Wextra -Wpedantic -Iinclude -Isrc -Ibuild/generated/Release tests/test_float_literals.c src/*.c -o <scratch>/dbfl && <scratch>/dbfl --group <group>`

Each group exited 1 with its first stderr line `FAIL group=<group> ...` at the first batch A word: the unchanged Core refuses the new word with an unsupported stop, so the run does not retire it (the failed check is `result.stop == DB_STOP_BUDGET && result.retired == 1U`). That is the behavior under test, not a build or harness error.

```
RED RUN rounding: FAIL group=rounding case=rounding-float-7fffffff-rn profile=scene
RED RUN denormal: FAIL group=denormal case=denormal-fcmp-eq-denormal-equals-zero profile=scene
RED RUN nan: FAIL group=nan case=nan-ftrc-canonical-nan profile=scene
RED RUN convert: FAIL group=convert case=convert-ftrc-largest-in-range profile=scene
RED RUN compare: FAIL group=compare case=compare-eq-equal profile=scene
RED RUN bits: FAIL group=bits case=bits-fsts-copies-nan-pattern profile=scene
RED RUN fpscr: FAIL group=fpscr case=fpscr-fcmp-eq-stale-bits profile=scene
RED RUN refusals: FAIL group=refusals case=refusals-fsts-executes profile=scene
RED RUN sweep-a: FAIL group=sweep-a case=sweep-record profile=scene
```

Passing by design on the unchanged Core (they pin existing behavior; the group stops at its first new-form literal, so the later ones are exercised after the Core change): the FADD, FSUB and FMUL literals inside the rounding, denormal and nan groups, and, inside the refusals group, the checks of the diagnostic profile, of PR=1 and of the four arithmetic forms under unreachable FPSCR states, which precede its first executing form (the refused-form words are checked after it). The `flush-grid` group stays pending: it is not in the suite and not counted.

## Batch A Core change (plan 20-06) - 2026-12-05

Commands run in the background, headless, serially.

1. Direct build and run of the literals suite with the lane's compile flags (no warning): the groups fd-exception, rounding, denormal, nan, convert, compare, bits, fpscr, refusals and sweep-a each print `PASS: float_literals groups=1 ...` (literals 32, 20, 22, 24, 44, 36, 30, 20, 107, 2700); the whole suite prints `PASS: float_literals groups=10 literals=3035` in 0.1 s. This is the green run that follows the red runs above; the sweep group covers 1350 records of the six sweepable forms in both profiles.
2. `cmake --build build`, then `ctest --test-dir build -R '^(fpu_state|system_state_probe|system_state|serial_capture|float_pins|float_breadth_pins|timer_mutation_lane|paced_mutation_lane|serial_mutation_lane|vector_contract|core_bound)$'`: 11 of 11 passed, 11.2 s (mutation lanes: timer 2.25 s, paced 2.43 s, serial 3.84 s; every anchor exactly once).
3. Integer judge: `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build/db-vector-judge | sha256sum | diff - build-vectors/integer-judge.sha256` printed nothing (equal).
4. Float lane: the 36 judged files print admitted counts totalling 1121 with failed=0 each, equal to the prediction (batch A forms are not judged yet). The lane is red by design with `FAIL: unjudged_mismatch: 640 decoded word(s) have no judged form, first f004 f005 f00d`; plan 20-07 judges them.
5. `scripts/check.sh` (full tier): 59 of 60 suites passed in 49.2 s; the one failure is float_vectors, the designed red above. No other suite needed a repair beyond the pins below.
6. `python3 -I tests/test_float_breadth_pins.py --group all --stage auto`: passed at stage a (rows, words, 176 literals, sweep 3802, controls 12, flush-grid still printed as PENDING). `python3 -I tests/test_float_pins.py --group all --stage auto`: `PASS: float_pins rows=20 anchors=45 words=6 source=5 api=2 controls=36`. `python3 -I tests/test_evidence_contract.py --group public`: passed. `git diff --quiet HEAD -- include`: no public header change.
7. Core line total: 2673, see 20-LINE-RECORD.md (measured WITHIN against 2885; the formal p20-a record is plan 20-08's).

Pins repaired from float_breadth_pins.json and the pinned masks, never from a Core read-back: tests/test_system_probe.c (179 rows, scene 33348 words, diagnostic 14865 unchanged), tests/serial_capture.c (program 56714, scene 33348, diagnostic 14865, and a new `float-breadth-a` group naming the five rows: 640 words in program and scene, none in diagnostic), tests/test_fpu_state.c (a `breadth_rows` array of the five pinned rows in the row sweeps, the non-row F word count derived as 4096 - 2562 - 640 = 894), tests/test_float_pins.py (reads the breadth pin file, treats its rows as pinned in split_core, accepts the cumulative counts 179, 181 and 182 as the transfers stage plus the landed batch, with one new control that fails when a breadth row is missing; float_pins.json is unchanged). No other stale decode pin was found.

REGRESSION CHECK a: PASSED (all suites green except the designed float_vectors red)

## Batch A sweep (plan 20-08) - 2026-12-05

Run in the background, headless, serially, with no Core edit (`git diff --quiet HEAD -- src include` held).

| Item | Command | Outcome | Time |
|---|---|---|---|
| Mutation lanes | `ctest --test-dir build -R '^(timer_mutation_lane\|paced_mutation_lane\|serial_mutation_lane)$'` | 3 of 3 passed (baseline passes, every anchor exactly once): timer 2.23 s, paced 2.34 s, serial 3.63 s | 8 s |
| Integer judge hash | `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build/db-vector-judge \| sha256sum \| diff - build-vectors/integer-judge.sha256` | no difference | 1 s |
| Float lane | `python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build/db-vector-judge` | `PASS: float_vectors files=46 admitted=1752 excluded=21248 pending=0 refused=3 controls=7/7 rejected`, equal to the stage A line of 20-CENSUS.md | 1 s |
| Full tier | `scripts/check.sh` (serial Release configuration, includes float_breadth_pins, float_literals, core_bound and the evidence contracts) | 61 of 61 suites passed, fresh evidence validated | 50 s (49.2 s of tests) |
| Sanitizer configuration | fresh build directory in the scratch area, `cmake -DDREAMBLAST_SANITIZERS=ON -DCMAKE_BUILD_TYPE=Debug`, build, then `ctest -R '^(float_literals\|fpu_state\|float_pins\|float_breadth_pins)$'` | 4 of 4 passed, no address or undefined-behavior report | 5 s build, 3 s run |
| Control ledger of the float lane | float_vector_contract, float_vectors and float_literals run through ctest with junit output, compared with `control_ledger_errors(..., 'full')` | no error (the empty list was printed); float_literals has no ledger entry by design | 1 s |
| Public hygiene | `python3 -I tests/test_evidence_contract.py --group public` | passed | under 1 s |
| Suite count | registry | 61 suites: 44 portable and 17 local-toolchain; float_literals passes through ctest in 0.1 s | |

No pin needed repair. No Core file changed in this plan.

REGRESSION CHECK a: PASSED

## Early mutants (plan 20-09) - 2026-12-05

Float mutation lane (tests/test_float_mutation_lane.py, shared machinery in tests/mutation_lane.py), run with the literals suite alone: each mutant is an exact-once edit of a scratch copy of the Core, judged by `--group <g>` and required to fail first with `FAIL group=<g>`. No Core file changed in this plan. The pending `flush-grid` literals are not a kill group.

| Mutant | Group | First failing line |
|---|---|---|
| rn-for-rz | rounding | `FAIL group=rounding case=rounding-fadd-1-plus-three-quarter-ulp-rz profile=scene line=582: machine->fr[i] == expected[i]` |
| dn-ignored | denormal | `FAIL group=denormal case=denormal-fcmp-eq-denormal-equals-zero profile=scene line=586: machine->state.t == ((l->flags & LIT_OUT_T) != 0U ? l->t_out : (l->flags & LIT_IN_T) != 0U ? l->t_in : 1U)` |
| fd-ignored | fd-exception | `FAIL group=fd-exception case=fd-plain-fadd profile=scene line=225: machine->state.pc == HANDLER + 2U` |
| host-nan-pattern | nan | `FAIL group=nan case=nan-fadd-nan-source-gives-canonical profile=scene line=582: machine->fr[i] == expected[i]` |
| fd-slot-expevt | fd-exception | `FAIL group=fd-exception case=fd-slot-fadd-after-taken-branch profile=scene line=226: machine->expevt == c->expevt` |
| float-rm-ignored | rounding | `FAIL group=rounding case=rounding-float-7fffffff-rz profile=scene line=582: machine->fr[i] == expected[i]` |
| ftrc-denormal-unflushed | denormal | `FAIL group=denormal case=denormal-ftrc-denormal-is-zero profile=scene line=585: machine->fpul == ((l->flags & LIT_OUT_FPUL) != 0U ? l->fpul_out : (l->flags & LIT_IN_FPUL) != 0U ? l->fpul_in : SENTINEL_FPUL)` |
| ftrc-nan-default | nan | `FAIL group=nan case=nan-ftrc-canonical-nan profile=scene line=585: machine->fpul == ((l->flags & LIT_OUT_FPUL) != 0U ? l->fpul_out : (l->flags & LIT_IN_FPUL) != 0U ? l->fpul_in : SENTINEL_FPUL)` |
| ftrc-sat-off-by-one | convert | `FAIL group=convert case=convert-ftrc-positive-overflow profile=scene line=585: machine->fpul == ((l->flags & LIT_OUT_FPUL) != 0U ? l->fpul_out : (l->flags & LIT_IN_FPUL) != 0U ? l->fpul_in : SENTINEL_FPUL)` |
| fcmp-gt-as-ge | compare | `FAIL group=compare case=compare-gt-equal-operands profile=scene line=586: machine->state.t == ((l->flags & LIT_OUT_T) != 0U ? l->t_out : (l->flags & LIT_IN_T) != 0U ? l->t_in : 1U)` |
| fneg-noop | bits | `FAIL group=bits case=bits-fneg-one profile=scene line=582: machine->fr[i] == expected[i]` |
| form-sets-flag | fpscr | `FAIL group=fpscr case=fpscr-ftrc-overflow-stale-bits profile=scene line=583: machine->fpscr == l->fpscr` |

Findings: (1) the FTRC denormal mutant cannot sit in the conversion helper, because the wrapper flushes the operand before it arrives (an equivalent mutant, survived); the anchor is the wrapper's flush expression. (2) The fpscr group runs with every flag bit already set (FPSCR H'0007F07D), so a form that only ORs a flag bit is invisible there; the mutant rewrites the flag field to the single inexact flag, which the group kills, and a pure set is caught by the other groups (clear flags, whole-value FPSCR compare). Both lane compiles are warning free (asserted).

Lane PASS line: `PASS: float_mutation_lane baseline=pass killed=12/12 self-controls=7/7`

Lane check (run in the background, headless, serially; no Core edit, `git diff --quiet HEAD -- src include` held, the three older lane scripts byte-identical):

| Item | Command | Outcome | Time |
|---|---|---|---|
| Targeted ctest | `ctest --test-dir build -R '^(float_mutation_lane\|float_literals\|float_breadth_pins\|timer_mutation_lane\|paced_mutation_lane\|serial_mutation_lane\|tier_contract\|scene_qualification_contract\|evidence_contract)$'` | 9 of 9 passed (float_mutation_lane 1.94 s, timer 2.06 s, paced 2.16 s, serial 3.37 s) | 11.2 s |
| Ledger comparison | `control_ledger_errors(junit, ledger restricted to float_mutation_lane, 'full')` over 20 entries | printed `[]` (no error) | 1 s |
| Full tier | `scripts/check.sh` | 62 of 62 suites passed, fresh evidence validated | 49 s (47.8 s of tests) |
| Public hygiene | `python3 -I tests/test_evidence_contract.py --group public` | passed | under 1 s |

The ledger holds the lane's 20 lines (one PASS, twelve MUTANT, seven SELF-CONTROL) unconditionally with the pin appended (409 entries). Suite count: 62 suites, 45 portable and 17 local-toolchain.

LANE CHECK early: PASSED

## Batch B red runs (plan 20-10) - 2026-12-05

Batch B literals and the sweep-b group were written into tests/test_float_literals.c before any Core edit (`git diff --quiet HEAD -- src include` held). Built warning free with `cc -std=c17 -O1 -Wall -Wextra -Wpedantic` and run in the background, one group at a time, on the unchanged Core. The two stop groups fail at the first FDIV or FSQRT word (the Core refuses an undecoded word, so the run stops before one instruction retires); the flush-grid group fails on the stored value of the manual worked example (the Core flushes it to zero, the manual example gives H'00800000).

RED RUN div: FAIL group=div case=div-six-over-two profile=scene (stop was not the budget stop at the first FDIV word)
RED RUN sqrt: FAIL group=sqrt case=sqrt-four-rn profile=scene (stop was not the budget stop at the first FSQRT word)
RED RUN sweep-b: FAIL group=sweep-b case=sweep-b-record profile=scene (stop was not the budget stop at the first FDIV record)
RED RUN flush-grid: FAIL group=flush-grid case=flush-grid-manual-example-fmul profile=scene (register value differs: the Core returns zero, the manual example gives H'00800000)
RED RUN rounding: FAIL group=rounding case=rounding-fdiv-1-3-rn profile=scene
RED RUN denormal: FAIL group=denormal case=denormal-fdiv-by-denormal-is-division-by-zero profile=scene
RED RUN nan: FAIL group=nan case=nan-fdiv-zero-over-zero profile=scene
RED RUN fpscr: FAIL group=fpscr case=fpscr-fdiv-by-zero-stale-bits profile=scene

The refusals and sweep-a groups pass unchanged (refusals now also names the FDIV and FSQRT words: an undecoded word is refused today, and stays refused in the diagnostic profile and under a PR or unreachable FPSCR after the rows land). The float_literals suite and the float mutation lane baseline are red from this commit until the Core change of the same plan, by design.

## Batch B Core change (plan 20-10) - 2026-12-05

Run in the background, headless, serially. Commits in order: 25bf103 literals and red runs, f2503d7 extraction, 8ae1e33 grid rule, 7d50884 FDIV and FSQRT, then the pin and anchor repairs.

**Extraction without behavior change (f2503d7).** The tails of fpu_add, fpu_mul and fpu_from_int were replaced by one internal round_pack that still flushed after rounding. Evidence: an edge-heavy differential run of the previous and the new db_fpu.c over 35,220,960 outputs (FADD, FMUL and FLOAT, both rounding modes, tiny, near-minimum-normal, huge and random operands) printed the identical FNV hash `80b160d299ce998e` for both; the Phase 19 suites (fpu_state, system_state_probe, serial_capture, float_pins, float_breadth_pins) passed on the rebuilt tree; the float lane judge printed the stage A counts (`files=46 admitted=1752 excluded=21248`, no failed record) and the integer judge hash was equal. The Core went from 2673 to 2651 lines.

**Grid flush rule (8ae1e33).** round_pack now rounds on the denormal grid below 2^-126 and then flushes a still-denormal result (sign kept). A sum is exact on the grid, so adds are unchanged; a 300,000 case multiply and add run against the exact-rational model with the grid reading found no mismatch.

**flush-grid red to green.**

| Entry | Before (Core with the open default) | After |
|---|---|---|
| flush-grid-manual-example-fmul | RED RUN flush-grid: FAIL group=flush-grid case=flush-grid-manual-example-fmul profile=scene (zero instead of H'00800000) | green at 8ae1e33 |
| flush-grid-edge-fmul-negative | red behind the first | green at 8ae1e33 |
| flush-grid-edge-fdiv | not decoded (unsupported stop) | green at 7d50884 |
| flush-grid-edge-fmac | pending: batch C form, the entry keeps its marker and stays out of the count | |

After the group passed, the three entries of batches A and B lost their pending marker in tests/fixtures/sh4/float_breadth_literals.json (the readings stay in the entry), the pin test counts them (literals 176 to 179) and refuses a marker on a landed batch (new control `pending_landed`; the pending-unmarked control now removes the readings of a flush-grid entry). Phase 19 multiply tests: no stored expected value encoded the open default (the edge was deliberately absent); tests/test_fpu_state.c now holds the two grid edge cases (nearest and toward zero) and its comments state the decided rule.

**FDIV and FSQRT (7d50884).** Two rows appended in the pinned order (scene and program profiles), the diagnostic profile refuses both words. 200,000 random FDIV and FSQRT cases (underflow and overflow regions included) agree with the exact-rational model; the sweep-b group (1284 records per profile) passes.

**Pins repaired from float_breadth_pins.json (stage b), never from a Core read-back.** tests/test_system_probe.c: 181 rows, scene 33620 words (diagnostic 14865 unchanged). tests/serial_capture.c: program 56986, scene 33620, diagnostic 14865, and a new `float-breadth-b` group naming the two rows (272 words in program and scene, none in diagnostic). tests/test_fpu_state.c: `breadth_rows` holds seven rows, the non-row F word count is 4096 - 2562 - 640 - 272 = 622, the comment states the arithmetic. tests/test_float_pins.py needed no edit (it already accepts the cumulative count 181).

**Anchors.** None of the twelve mutant anchors sat in the extracted tails (they are in db_cpu.c and the conversion helper), so all twelve still match exactly once with unchanged digests. The one anchor the extraction stranded was the lane's two-matches self-control (`if (exponent < 1) return sign`); it is re-chosen as the overflow return of the shared helper, which occurs exactly twice (`return sign | (rounding == 0U ? UINT32_C(0x7f800000) : UINT32_C(0x7f7fffff));`). The lane group list also names the four new groups. `PASS: float_mutation_lane baseline=pass killed=12/12 self-controls=7/7` (2.07 s through ctest); the older lanes pass unchanged (timer 2.09 s, paced 2.25 s, serial 3.51 s), their scripts untouched.

| Item | Command | Outcome |
|---|---|---|
| Targeted ctest | `ctest --test-dir build` (62 suites) | 61 of 62 passed; the one red is float_vectors, by design (`unjudged_mismatch: 272 decoded word(s) have no judged form, first f003 f013 f023`), judged in plan 20-11 |
| Float lane counts | `tools/vectors.py judge --lane float --closure ...` FILE lines summed | files=46 admitted=1752 excluded=21248 failed=0, equal to the stage A prediction; no corpus record separates the flush variants |
| Integer judge hash | judge output piped to sha256sum and diffed with the stored baseline | equal |
| Pin test | `python3 -I tests/test_float_breadth_pins.py --group all --stage auto` | `PASS: float_breadth_pins rows=8 words=16 literals=179 sweep=3802 anchors=12 controls=17` with one pending entry (fmac) |
| Rows at stage b | `--group rows --stage b` | passed |
| Sanitizer configuration | scratch build with address and undefined-behavior sanitizers, float_literals, fpu_state, float_pins, float_breadth_pins, system_state_probe, serial_capture | 6 of 6 passed, no report |
| Public hygiene | `python3 -I tests/test_evidence_contract.py --group public` | passed |
| Public headers | `git diff --quiet HEAD -- include` | held |
| Full tier | `scripts/check.sh` | 61 of 62 suites passed in 51.7 s; the one failure is float_vectors, by design |

Line total by commit (newline count of tracked files under src and include): 2673 before the plan, 2651 after the extraction (-22), 2653 after the grid rule (+2), 2714 after FDIV and FSQRT (+61); batch B total +41 against the revised projection of about 93.

REGRESSION CHECK b-core: PASSED (all suites green except the designed float_vectors red)

## Batch B sweep (plan 20-11) - 2026-12-05

Run in the background, headless, serially, with no Core edit (`git diff --quiet HEAD -- src include` held).

| Item | Command | Outcome | Time |
|---|---|---|---|
| Mutation lanes | `ctest --test-dir build -R '^(timer_mutation_lane\|paced_mutation_lane\|serial_mutation_lane)$'` | 3 of 3 passed (baseline passes, every anchor exactly once): total 7.8 s | 8 s |
| Float mutation lane | `ctest --test-dir build -R '^float_mutation_lane$'` | `PASS: float_mutation_lane baseline=pass killed=12/12 self-controls=7/7` | 2 s |
| Integer judge hash | `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build/db-vector-judge \| sha256sum \| diff - build-vectors/integer-judge.sha256` | no difference | 1 s |
| Float lane | `python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build/db-vector-judge` | `PASS: float_vectors files=48 admitted=1865 excluded=22135 pending=0 refused=1 controls=8/8 rejected`, equal to the stage A+B line of 20-CENSUS.md | under 1 s |
| Full tier | `scripts/check.sh` | 62 of 62 suites passed (float_vectors green again, 0.30 s; float_vector_contract controls=28), fresh evidence validated | 49 s (48.0 s of tests) |
| Sanitizer configuration | fresh scratch build, `-DDREAMBLAST_SANITIZERS=ON -DCMAKE_BUILD_TYPE=Debug`, then `ctest -R '^(float_literals\|fpu_state\|float_pins\|float_breadth_pins)$'` | 4 of 4 passed, no address or undefined-behavior report | 7 s including build, 3.0 s run |
| Control ledger of the float lane | float_vector_contract and float_vectors through ctest with junit output, compared with `control_ledger_errors(..., 'full')` | empty list; evidence and tier contracts pass | 2 s |
| Public hygiene | `python3 -I tests/test_evidence_contract.py --group public` | `GROUP public pass controls=3` | under 1 s |

No pin needed repair. No Core file changed in this plan.

REGRESSION CHECK b: PASSED

## Batch C red runs (plan 20-12) - 2026-12-05

Batch C literals and the sweep-c group were written into tests/test_float_literals.c before any Core edit (`git diff --quiet HEAD -- src include` held). The 23 batch C cases of tests/fixtures/sh4/float_breadth_literals.json are transcribed, plus 24 boundary cases named fmac-model-* whose expected values come from the exact-rational model of tools/float_model.py (grid flush reading), never from a Core run. Built warning free with `cc -std=c17 -O1 -Wall -Wextra -Wpedantic` and run in the background, one group at a time, on the unchanged Core. Each group fails at the first FMAC word: the Core refuses the undecoded word, so the run stops before one instruction retires.

RED RUN fmac: FAIL group=fmac case=fmac-double-rounding-rn profile=scene (stop was not the budget stop at the first FMAC word)
RED RUN sweep-c: FAIL group=sweep-c case=sweep-c-record profile=scene (stop was not the budget stop at the first FMAC record)
RED RUN flush-grid: FAIL group=flush-grid case=flush-grid-edge-fmac profile=scene (stop was not the budget stop at the FMAC word)
RED RUN denormal: FAIL group=denormal case=denormal-fmac-denormal-multiplier-flushed profile=scene
RED RUN nan: FAIL group=nan case=nan-fmac-nan-source profile=scene
RED RUN fpscr: FAIL group=fpscr case=fpscr-fmac-stale-bits profile=scene

The rounding group has no batch C case in the fixture and passes unchanged; the refusals group now also names the FMAC word and its swapped-register control (undecoded today, refused in the diagnostic profile and under a PR or unreachable FPSCR after the row lands) and passes, as do div, sqrt, sweep-a and sweep-b. The flush-grid edge entry for FMAC stays marked pending in the fixture until the group passes in plan 20-12 Task 2. The float_literals suite and the float mutation lane baseline are red from this commit until the Core change of the same plan, by design.

## Batch C Core change (plan 20-12) - 2026-12-05

Run in the background, headless, serially. Commits in order: d94aece literals and red runs, 2c2a565 FMAC (one function, one row), then the pin and anchor repairs.

**FMAC (2c2a565).** `fpu_fmac` forms the exact 48-bit product, places it and the addend with their top bits at bit 60 of one 64-bit word (no bit is lost for any gap up to 13 places; beyond that the smaller operand's lost bits are a sticky indicator, and a subtraction takes one unit off the word that the sticky indicator restores), adds or subtracts by magnitude, and hands the result to the shared round_pack tail, so there is exactly one rounding. The wrapper screens NaN sources (canonical NaN) and flushes the three operands under DN before the call; no cause or flag bit is written. The row `0xF00F / 0xF00E` is appended in the pinned order (scene and program profiles); the diagnostic profile refuses the word.

**Agreement with the model.** 398,336 random cases (edge-heavy operands, exponent gaps from 0 to about 90 on both sides, near-cancellation, both rounding modes, zeros and infinities, NaN and denormal sources excluded because the wrapper handles them) compared with `fmac(..., 'grid')` of tools/float_model.py: `cases=398336 mismatches=0`. The sweep-c group (1168 generated records per profile) and the 47 batch C literals pass in both profiles.

**Red to green.**

| Entry | Before (unchanged Core) | After |
|---|---|---|
| fmac group (double-rounding H'28800000 against the two-rounding H'00000000, operand roles, swapped-register control, sticky, cancellation, specials, overflow, 24 model cases) | RED RUN fmac: FAIL group=fmac case=fmac-double-rounding-rn profile=scene | green at 2c2a565 |
| sweep-c | RED RUN sweep-c: FAIL group=sweep-c case=sweep-c-record profile=scene | green at 2c2a565 |
| flush-grid-edge-fmac (fused sum is the manual-example tie, grid H'00800000, after and before H'00000000) | RED RUN flush-grid: FAIL group=flush-grid case=flush-grid-edge-fmac profile=scene | green at 2c2a565 |
| denormal, nan, fpscr batch C cases | one FAIL line each | green at 2c2a565 |

After the flush-grid group passed, the pending marker of `flush-grid-edge-fmac` was removed from tests/fixtures/sh4/float_breadth_literals.json (readings kept in the entry); the pin test counts it (literals 179 to 180) and prints its PENDING line only when an entry is still pending.

**Pins repaired from float_breadth_pins.json (stage c), never from a Core read-back.** tests/test_system_probe.c: 182 rows, scene 33876 words (diagnostic 14865 unchanged). tests/serial_capture.c: program 57242, scene 33876, diagnostic 14865, and a new `float-breadth-c` group naming the one row (256 words in program and scene, none in diagnostic). tests/test_fpu_state.c: `breadth_rows` holds eight rows, the non-row F word count is 4096 - 2562 - 640 - 272 - 256 = 366, the comment states the arithmetic. tests/test_float_pins.py needed no edit (it already accepts the cumulative count 182).

**Anchors.** New code was added, nothing edited: all twelve mutant anchors still match exactly once with unchanged digests; the lane group list gained `fmac` and `sweep-c`. `PASS: float_mutation_lane baseline=pass killed=12/12 self-controls=7/7` (2.28 s through ctest); the older lanes pass unchanged (timer 2.25 s, paced 2.42 s, serial 3.66 s), their scripts untouched.

| Item | Command | Outcome |
|---|---|---|
| Full ctest | `ctest --test-dir build` (62 suites) | 61 of 62 passed in 51.9 s; the one red is float_vectors, by design (`unjudged_mismatch: 256 decoded word(s) have no judged form, first f00e f01e f02e`), judged in plan 20-13 |
| Float lane counts | `tools/vectors.py judge --lane float --closure ...` FILE lines summed | files=48 admitted=1865 excluded=22135 failed=0, equal to the stage A and B counts; no corpus record is judged as FMAC yet |
| Integer judge hash | judge output piped to sha256sum and diffed with the stored baseline | equal |
| Pin test | `python3 -I tests/test_float_breadth_pins.py --group all --stage auto` | `PASS: float_breadth_pins rows=8 words=16 literals=180 sweep=3802 anchors=12 controls=17`, no pending entry |
| Rows at stage c | `--group rows --stage c` | passed |
| Sanitizer configuration | scratch build with address and undefined-behavior sanitizers, float_literals, fpu_state, float_pins, float_breadth_pins, system_state_probe, serial_capture | 6 of 6 passed (5.9 s), no report |
| Public hygiene | `python3 -I tests/test_evidence_contract.py --group public` | `GROUP public pass controls=3` |
| Public headers | `git diff --quiet HEAD -- include` | held |

Line total (newline count of tracked files under src and include): 2714 before the plan, 2767 after FMAC (+53: src/db_fpu.c +44, src/db_cpu.c +7, src/db_internal.h +2); see 20-LINE-RECORD.md.

REGRESSION CHECK c-core: PASSED (all suites green except the designed float_vectors red)

## Batch C sweep (plan 20-13) - 2026-12-05

Run in the background, headless, serially, with no Core edit (`git diff --quiet HEAD -- src include` held).

| Item | Command | Outcome | Time |
|---|---|---|---|
| Mutation lanes | `ctest --test-dir build -R '^(timer_mutation_lane\|paced_mutation_lane\|serial_mutation_lane)$'` | 3 of 3 passed | 8 s |
| Float mutation lane | `ctest --test-dir build -R '^float_mutation_lane$'` | `PASS: float_mutation_lane baseline=pass killed=12/12 self-controls=7/7` | 2 s |
| Integer judge hash | `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build/db-vector-judge \| sha256 \| diff - build-vectors/integer-judge.sha256` | no difference | 1 s |
| Float lane | `python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build/db-vector-judge` | `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`, equal to the final line of 20-CENSUS.md | under 1 s |
| Full tier | `scripts/check.sh` | 62 of 62 suites passed (float_vectors green, float_vector_contract controls=30), fresh evidence validated | 49 s (48.5 s of tests) |
| Sanitizer configuration | fresh scratch build, `-DDREAMBLAST_SANITIZERS=ON -DCMAKE_BUILD_TYPE=Debug`, then `ctest -R '^(float_literals\|fpu_state\|float_pins\|float_breadth_pins)$'` | 4 of 4 passed, no address or undefined-behavior report | 2 s build, 3.4 s run |
| Control ledger of the float lane | float_vector_contract and float_vectors through ctest with junit output, compared with `control_ledger_errors(..., 'full')` | empty list; evidence and tier contracts pass | 2 s |
| Public hygiene | `python3 -I tests/test_evidence_contract.py --group public` | `GROUP public pass controls=3` | under 1 s |

No pin needed repair. No Core file changed in this plan.

REGRESSION CHECK c: PASSED

## Full mutant set (plan 20-14) - 2026-12-05

Run in the background, headless, serially (lane with four workers), no Core edit (`git diff --quiet HEAD -- src include` held). Precondition `REGRESSION CHECK c: PASSED` present.

**Count.** The plan lists seven new mutants (19 in total); the flush amendment adds an eighth, `flush-after-rounding`, so the lane holds 20 mutants and 28 control-ledger entries (one PASS, twenty MUTANT, seven SELF-CONTROL). The ledger pin holds 422 entries.

**Group of the two flush mutants.** The edge literals and the manual worked example live in the group `flush-grid` of the literals suite, not in `denormal`; both flush mutants are killed there (first failure `flush-grid-manual-example-fmul`), and the ledger lines read `killed by group flush-grid`.

**Red run for the clear-flag literals (written before the mutant was judged).** With the mutant `form-sets-flag` changed to a plain `fpscr |= H'4` and the literals suite of the previous commit, the lane ended `MUTANT form-sets-flag survived by group fpscr` (the fpscr group ran with every flag bit already set). After the thirteen clear-flag literals (FPSCR H'00040000, every new arithmetic, convert, compare and bit form once) were added: `MUTANT form-sets-flag killed by group fpscr`, first failure `fpscr-ftrc-clear-flags`. A second separator was needed for `fsqrt-rm-ignored`, which survived until `sqrt-five-rn` and `sqrt-five-rz` were added to the group sqrt (the earlier sqrt literals gave the same value in both rounding modes).

| Mutant | Group | First failing line |
|---|---|---|
| rn-for-rz | rounding | FAIL group=rounding case=rounding-fadd-1-plus-three-quarter-ulp-rz profile=scene line=709 |
| dn-ignored | denormal | FAIL group=denormal case=denormal-fcmp-eq-denormal-equals-zero profile=scene line=713 |
| fd-ignored | fd-exception | FAIL group=fd-exception case=fd-plain-fadd profile=scene line=226 |
| host-nan-pattern | nan | FAIL group=nan case=nan-fadd-nan-source-gives-canonical profile=scene line=709 |
| fd-slot-expevt | fd-exception | FAIL group=fd-exception case=fd-slot-fadd-after-taken-branch profile=scene line=227 |
| float-rm-ignored | rounding | FAIL group=rounding case=rounding-float-7fffffff-rz profile=scene line=709 |
| ftrc-denormal-unflushed | denormal | FAIL group=denormal case=denormal-ftrc-denormal-is-zero profile=scene line=712 |
| ftrc-nan-default | nan | FAIL group=nan case=nan-ftrc-canonical-nan profile=scene line=712 |
| ftrc-sat-off-by-one | convert | FAIL group=convert case=convert-ftrc-positive-overflow profile=scene line=712 |
| fcmp-gt-as-ge | compare | FAIL group=compare case=compare-gt-equal-operands profile=scene line=713 |
| fneg-noop | bits | FAIL group=bits case=bits-fneg-one profile=scene line=709 |
| form-sets-flag (plain or-assignment) | fpscr | FAIL group=fpscr case=fpscr-ftrc-clear-flags profile=scene line=710 |
| fmac-two-roundings | fmac | FAIL group=fmac case=fmac-double-rounding-rn profile=scene line=709 |
| fmac-addend-dropped | fmac | FAIL group=fmac case=fmac-double-rounding-rn profile=scene line=709 |
| fsqrt-rm-ignored | sqrt | FAIL group=sqrt case=sqrt-five-rz profile=scene line=709 |
| fsqrt-negzero-as-positive | sqrt | FAIL group=sqrt case=sqrt-minus-zero profile=scene line=709 |
| fdiv-zero-divisor-sign | div | FAIL group=div case=div-one-over-minus-zero profile=scene line=709 |
| fdiv-rm-ignored | div | FAIL group=div case=div-overflow-rz profile=scene line=709 |
| flush-before-rounding | flush-grid | FAIL group=flush-grid case=flush-grid-manual-example-fmul profile=scene line=709 |
| flush-after-rounding | flush-grid | FAIL group=flush-grid case=flush-grid-manual-example-fmul profile=scene line=709 |

Group coverage (killers per group): fd-exception 2, rounding 2, denormal 2, nan 2, convert 1, compare 1, bits 1, fpscr 1, div 2, sqrt 2, fmac 2, flush-grid 2. The groups convert, compare, bits and fpscr have one killer each: the plan's design table gives each of them one cheap per-form mutant, and the other bug classes of those groups are caught by the vector lane and the sweep groups; recorded reason, no further mutant added (adding one would change the pinned count).

| Item | Command | Outcome | Time |
|---|---|---|---|
| Lane | `python3 -I tests/test_float_mutation_lane.py ...` | `PASS: float_mutation_lane baseline=pass killed=20/20 self-controls=7/7` | 2.8 s through ctest (3 runs: 2.76, 2.80, 2.78 s); ctest TIMEOUT stays 180 (twice the measured time rounds up to 60, below the current value) |
| Pins | `python3 -I tests/test_float_breadth_pins.py --group all --stage auto` | `PASS: float_breadth_pins rows=8 words=16 literals=195 sweep=3802 anchors=20 controls=17` | under 1 s |
| Anchors | `--group anchors` | `PASS: float_breadth_pins group=anchors anchors=20 controls=4` | under 1 s |
| Nine suites | ctest float_mutation_lane, float_literals, float_breadth_pins, timer_mutation_lane, paced_mutation_lane, serial_mutation_lane, tier_contract, scene_qualification_contract, evidence_contract | 9 of 9 passed (older lane scripts byte-identical) | 12 s |
| Ledger comparison | `control_ledger_errors` against the real lane output, 28 entries | `[]` | under 1 s |
| Public hygiene | `python3 -I tests/test_evidence_contract.py --group public` | `GROUP public pass controls=3` | under 1 s |
| Full tier | `scripts/check.sh` | 62 of 62 passed, fresh evidence validated | 51 s (49.2 s of tests) |

LANE CHECK full: PASSED

## Determinism and source (plan 20-15) - 2026-12-05

No Core edit (`git diff --quiet HEAD -- src include` held before and after every run; Core line count unchanged, no regression sweep needed). Precondition `LANE CHECK full: PASSED` held.

**Determinism group.** One program per profile, 92 literals of the group across both profiles (`PASS: float_literals groups=1 literals=92`). The program runs all 13 breadth forms, FADD/FSUB/FMUL, the FMOV loads and stores, LDS/STS and the .L forms of FPUL and FPSCR, FRCHG with work in the other bank, a delayed branch with FADD in its slot, three FPSCR loads (nearest, toward zero, nearest) and an SR.FD fault. The scene profile sets SR.FD with LDC and its handler clears the saved SR and returns with RTE (the faulting FADD runs again); the program profile has neither LDC nor RTE, so the host sets SR.FD at a fixed retired count that every schedule includes as a boundary, and its handler is a loop. A first run that passes was expected (the property holds); the first run did fail twice for the group's own reasons before it was green: the program asked for an FPSCR without DN (the Core refuses it, so the plan's denormal-flush change cannot be expressed; the three loads change the rounding mode only, DN stays set) and a form-presence control found the missing STS FPSCR word.

| Equality | Schedules (both programs, both profiles) | Outcome |
|---|---|---|
| split runs | first run 1, 3, 7, N-1, then the rest; steps of 1, 3 and 7; FD edges (first run ends exactly before the faulting word, exactly after the handler's first word, single steps around the fault) | 10 schedules each equal to the single run of N |
| reset | reset after a full run, after half a run, reset and load the same image again | each equal to a fresh run |
| two instances | slices (5,11), (11,5), (1,7) alternating; instance B starts toward zero with its table in another order; mid-point compare at round 3 against each instance's own single-instance run at the count it has retired, final compare against its own reference | equal; the two references differ (control) |

Every comparison is of named fields (general registers, pc, retired, pending branch, T, SR, SSR, SPC, SGR, VBR, GBR, MACH, MACL, PR, EXPEVT, INTEVT, TRA, the register bank, both float banks, FPSCR, FPUL, the TMU fields and the first 0x600 bytes of RAM) and returns the first differing field name. Controls: one bit of fr[3], FPSCR, the retired count, SPC, a general register, a bank register and FPUL each reported with the exact field name, one bit of a RAM byte reported as `memory[0x5..]`, an unchanged copy reported equal, a schedule one instruction short reported different. Each call also requires the machine to retire exactly its budget and to report the sum so far, which is what the lane mutant breaks.

**Red demonstration (scratch copy, never in the repository).** A copy of src/ with `static unsigned leak_counter; if (++leak_counter % 97U == 0U) rounding ^= 1U;` added to `fpu_add` fails the group: `FAIL group=determinism case=determinism-reset-and-reload profile=program line=1384: the states differ in fr[0]`.

**Source group.**
```
source baseline clean
PASS: float_breadth_pins group=source source=5 constants=4 controls=11
PASS: float_breadth_pins rows=8 words=16 literals=195 sweep=3802 anchors=21 source=5 controls=28
```
The token list and the Core file listing are loaded by path from tests/test_float_pins.py. Controls: a token in code, in a comment, as a library header include, as a rounding-environment word (four), then three that must fail (`unsigned counter;`, `static unsigned counter = 0U;`, a function-local `static unsigned counter;`) and four that must pass (a `static const` table, a static function definition, a prototype, a struct member). Beyond the controls the scan was checked on the real files: a mutable file-scope object appended to each Core source and a function-local static planted at the top of one function of each Core source (and the internal header) were all rejected with the right file and line. The baseline accepts 4 constant object definitions and no mutable one, so the Core holds no state shared between instances.

**Mutant decision.** `fd-entry-consumes-budget` is expressible as an exact-once edit: the line `machine->state.pc = enter_exception(machine, had_pending != 0U ? pc - 2U : pc, DB_VECTOR_GENERAL);` of the FPU-disable path occurs once and gets `++result.retired;` after it. The lane is now 21 mutants (20 from plan 20-14 plus this one): `PASS: float_mutation_lane baseline=pass killed=21/21 self-controls=7/7`, `anchors=21`, 29 ledger entries, pin count 422 to 423 (reason `added the float mutation lane determinism mutant line`). First failing line: `FAIL group=determinism case=determinism-program profile=scene line=1128: result.cumulative_retired == (uint64_t)r->done + chunk`.

| Item | Command | Outcome | Time |
|---|---|---|---|
| Determinism, Release flags | `cc -std=c17 -O1 -Wall -Wextra -Wpedantic ... tests/test_float_literals.c src/*.c` then `--group determinism` | no warning, `PASS: float_literals groups=1 literals=92` | under 1 s |
| Five suites | `ctest -R '^(float_mutation_lane\|float_literals\|float_breadth_pins\|fpu_state\|float_pins)$'` | 5 of 5 passed (lane 3.40 s, literals 0.20 s, fpu_state 0.26 s, float_pins 0.16 s, float_breadth_pins 0.20 s) | 4.2 s; ctest TIMEOUT of the lane stays 180 |
| Ledger comparison | `control_ledger_errors` against the real lane output, 29 entries | `[]` | under 1 s |
| Sanitizer (address and undefined behavior) | fresh scratch build with `-DDREAMBLAST_SANITIZERS=ON -DCMAKE_BUILD_TYPE=Debug`, float_literals (all groups), fpu_state, float_pins, float_breadth_pins, and `db-float-literals --group determinism` | 4 of 4 passed, determinism `PASS: float_literals groups=1 literals=92`, no report | 3 s build, 4 s run |
| Public hygiene | `python3 -I tests/test_evidence_contract.py --group public` | `GROUP public pass controls=3` | under 1 s |
| Full tier | `scripts/check.sh` | 62 of 62 passed, fresh evidence validated | 51 s (49.5 s of tests) |

DETERMINISM CHECK: PASSED

## Final sweep (plan 20-16) - 2026-12-05

Run in the background, headless, serially; precondition `DETERMINISM CHECK: PASSED` held. No Core edit: `git diff --quiet HEAD -- src include` held before and after; the only edits of this plan are README.md, docs/verification.md and docs/compiled-guest.md (public hygiene passes) and the planning records.

| Item | Command | Outcome | Time |
|---|---|---|---|
| Old mutation lanes | `ctest --test-dir build -R '^(timer_mutation_lane\|paced_mutation_lane\|serial_mutation_lane)$'` | 3 of 3 passed | 8 s |
| Float mutation lane | `ctest --test-dir build -R '^float_mutation_lane$' -V` | `PASS: float_mutation_lane baseline=pass killed=21/21 self-controls=7/7` | 3.4 s |
| Integer judge hash | `python3 -I tools/vectors.py judge --corpus build-vectors/sh4 --harness build/db-vector-judge`, sha256 compared with build-vectors/integer-judge.sha256 | equal | 1 s |
| Float lane | `python3 -I tools/vectors.py judge --lane float --closure --corpus build-vectors/sh4 --harness build/db-vector-judge` | `PASS: float_vectors files=49 admitted=1922 excluded=22578 pending=0 refused=0 controls=9/9 rejected`, equal to the final line of 20-CENSUS.md | under 1 s |
| Breadth pins | `python3 -I tests/test_float_breadth_pins.py --group all --stage auto` | `PASS: float_breadth_pins rows=8 words=16 literals=195 sweep=3802 anchors=21 source=5 controls=28` | under 1 s |
| Float pins | `python3 -I tests/test_float_pins.py --group all --stage auto` | `PASS: float_pins rows=20 anchors=45 words=6 source=5 api=2 controls=36` | under 1 s |
| Serial Release, whole inventory | `ctest --test-dir build -j1` (Release, tier full) | 62 of 62 passed | 50 s (49.8 s of tests) |
| Full tier | `scripts/check.sh` | 62 of 62 passed, fresh evidence validated | 52 s (50.2 s of tests) |
| Sanitizer (address and undefined behavior) | fresh scratch build, `-DDREAMBLAST_SANITIZERS=ON -DCMAKE_BUILD_TYPE=Debug`, `ctest -j1 -R '^(float_literals\|fpu_state\|float_pins\|float_breadth_pins\|float_model)$'`, then `db-float-literals --group determinism` | 5 of 5 passed, determinism `PASS: float_literals groups=1 literals=92`, no report | 2 s build, 3.6 s run |
| Public hygiene | `python3 -I tests/test_evidence_contract.py --group public` and the whole contract | `GROUP public pass controls=3`; whole contract exit 0 | under 1 s |
| Tier and scene contracts | `python3 -I tests/test_tier_contract.py`, `python3 -I tests/test_scene_qualification.py` | both exit 0 (inventory 62: 45 portable, 17 local-toolchain) | under 1 s |
| Stale refusal text | grep of the three public docs for "square root, multiply-accumulate" across line breaks | 0 (was 2 at the start of this plan) | under 1 s |
| Frozen files | `git diff --quiet 80690cb HEAD -- include tools/float_guest.py tools/sh4-toolchain.json tests/fixtures/sh4/compiled_float.c tests/fixtures/sh4/compiled_float.json tests/fixtures/sh4/compiled_float.ld tests/fixtures/sh4/float_pins.json` (80690cb is the last Phase 19 commit) | identical; public headers and the recipe-hashed files are byte-identical to the Phase 19 state | under 1 s |

The final line check is recorded in 20-LINE-RECORD.md (`LINE CHECK p20-final: WITHIN total=2767 limit=3050`, validated live). No pin needed repair.

REGRESSION CHECK final: PASSED
