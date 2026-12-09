# Phase 15 phase record

Closing record taken on the final tree: `src/` and `include/` equal commit `135786ec97cb403bc2abfa741753a28a93b195eb` (`git diff --exit-code` against it over both directories is empty), the commit named in `15-SWEEP-RESULT.md` on which the sweep and the throughput record were taken. Nothing under `src/` or `include/` changed in plan 15-07.

## The five success criteria

| # | Criterion | Command | Observed on the final tree |
|---|---|---|---|
| 1 | Core in a private CPU unit, table dispatch, test-only memory seam, header unchanged, every suite and mutation lane as before, baseline recorded first | `DREAMBLAST_BUILD_DIR=build-p15 sh scripts/check.sh`; `DREAMBLAST_BUILD_DIR=build-p15-san sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON` | Release: 44 of 44 suites passed, 46.0 s total; sanitizer: 44 of 44, 65.0 s. Old Core against table Core: 538,050,560 cases, 0 differing lines, widened-row control differs (`15-SWEEP-RESULT.md`). Throughput baseline `15-THROUGHPUT-BASELINE.json` taken before the first dispatch change; no measured loss afterwards (`15-THROUGHPUT-AFTER-TABLE.json`) |
| 2 | One local lane fetches pinned integer vectors, checks each file by hash, compares every executed integer form or lists it excluded under a rule with citation and pinned count, unjudged listed separately, no vector data committed | `DREAMBLAST_BUILD_DIR=build-p15 sh scripts/check-vectors.sh`; `python3 -I tools/vectors.py judge --harness build-p15-san/db-vector-judge` | Both runs: `PASS: integer_vectors files=48 admitted=14038 excluded=9962 unjudged=0 controls=3/3 rejected`, no `FAIL file=` line. `git status` shows no corpus file; the corpus lives in the ignored `build-vectors/` |
| 3 | The lane rejects a wrong register, a missing access and an extra access, each for its own named reason | same two runs | `CONTROL wrong_register rejected`, `CONTROL missing_access rejected`, `CONTROL extra_access rejected` in both runs |
| 4 | Removing or changing a required control fails against the pinned ledger; the pin precedes the split; later controls enter only by recorded update | `DREAMBLAST_BUILD_DIR=build-p15-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` (suite `evidence_contract`) | 33 of 33 portable suites passed, 46.4 s. Pin history has six elements, the last with count 133 (below) |
| 5 | A prose-only edit leaves executed evidence current, shown both ways; public-text checks run on current text; every Sega developer document and Yamaha manual link audited | `python3 -I tools/measure.py --build-dir build-p15 --config Release --samples 1 --output build-p15/measurement.json` run with one blank line appended to `README.md` | The run succeeded on the passing Release evidence with the edited README; `README.md` was restored afterwards and `git status` is clean. 16 fixed control lines in `measurement_contract` cover prose edits, `.DS_Store`, nine stale classes and the four acceptance paths. `15-LINK-AUDIT.md` has 10 rows (the universe recomputed at its recorded base commit), no tracked file outside `.planning/` links either vendor host, and the MAME link is pinned |

## Suite counts

Full tier 44 suites (33 portable, 11 local-toolchain); portable tier 33. The measurement tool wrote its record after the README edit, and the same blank line produced no failure of the public-text gate.

## Ledger pin history

| Element | Entries | Reason |
|---|---|---|
| 1 | 42 | ledger as released at the v0.4 tag |
| 2 | 86 | timer and paced mutant result lines and the pin control lines, before any Core edit |
| 3 | 110 | vector suite control lines |
| 4 | 113 | Core source list control lines |
| 5 | 117 | decode table check lines |
| 6 | 133 | prose identity and public text control lines (this plan; 117 plus 16) |

## Corpus rights basis

Owner decision of 2026-12-01: the corpus is used fetch-only and hash-pinned. The user fetches each file from the pinned public commit, every file is checked by size and SHA-256 against a manifest in the repository, and no corpus data is stored in or redistributed by this repository. Rights are not inferred from the upstream top-level licence. The research caveat stands: a permissive top-level notice does not settle every file.

## Vector totals

Files 48; vectors 24,000; admitted 14,038; excluded 9,962; unjudged 0. Excluded by rule: privileged-in-user 4,769; unaligned-data 3,991; trapa-no-entry 500; enters-user-mode 384; unaligned-fetch 251; rte-slot-old-bank 65; self-branch 2 (sum 9,962).

## Core line count

`wc -l src/*.c src/*.h include/dreamblast/*.h`: **1,519** total. Against 1,317 at the v0.4 tag (plus 202), under the 1,567 phase warning (48 below it) and the 2,517 stop (998 below it). The 250-line phase warning is not reached.

## Durations, wait time and host load

| Step | Seconds | One-minute load average at the end |
|---|---|---|
| Release full check | 46 | 25.4 |
| Sanitizer full check | 65 | 20.9 |
| Portable check | 46 | 21.8 |
| Vector lane, both harnesses | 1 and 6 | 22 to 27 |
| Measurement after the README edit | under 1 | 27 |

The portable check at the first task took 28.7 s of test time (about 46 s with the build); the four suites the plan asked to be timed: `measurement_contract` 4.8 s (limit 60), `tier_contract` 1.3 s (limit 120), `host_driver_contract` 3.9 s (limit 45), `compiled_qualification_contract` 1.7 s (limit 45). Wait for the serial chain of the final checks was about 164 s in total. The load average on the shared machine was 9 at the start and 21 to 27 during the runs; a number of other jobs ran concurrently, so these are indicative elapsed times, not a performance claim.

## Limits

- Native lanes were not run in this phase and remain stale; no native or physical evidence is claimed.
- A vector pass is agreement with an admitted subset of an emulator-generated corpus. It is not hardware accuracy.
- The throughput comparison closes at the end of the milestone (Phase 18), not here.
- Parallel portable tests were not adopted in this phase.
- The replacement sources for the Maple and audio values are community or emulator sources, lower grade than the manufacturer documents and not fully independent of them; the total-level location at offset 0x20 is labelled as a gap in public text and no check changed for it.
