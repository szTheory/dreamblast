---
phase: 15-third-party-judge
verified: 2026-12-01T21:40:00Z
status: passed
score: 5/5 roadmap success criteria verified (9/9 independent hazard checks held)
covered_files:
  - .planning/phases/15-third-party-judge/15-01-PLAN.md
  - .planning/phases/15-third-party-judge/15-01-SUMMARY.md
  - .planning/phases/15-third-party-judge/15-02-PLAN.md
  - .planning/phases/15-third-party-judge/15-02-SUMMARY.md
  - .planning/phases/15-third-party-judge/15-03-PLAN.md
  - .planning/phases/15-third-party-judge/15-03-SUMMARY.md
  - .planning/phases/15-third-party-judge/15-04-PLAN.md
  - .planning/phases/15-third-party-judge/15-04-SUMMARY.md
  - .planning/phases/15-third-party-judge/15-05-PLAN.md
  - .planning/phases/15-third-party-judge/15-05-SUMMARY.md
  - .planning/phases/15-third-party-judge/15-06-PLAN.md
  - .planning/phases/15-third-party-judge/15-06-SUMMARY.md
  - .planning/phases/15-third-party-judge/15-07-PLAN.md
  - .planning/phases/15-third-party-judge/15-07-SUMMARY.md
  - src/db_cpu.c
  - src/db_internal.h
  - src/dreamblast.c
  - tests/fixtures/sh4/vector_ledger.json
  - tests/fixtures/sh4/vector_manifest.json
  - tests/required-controls.json
  - tests/test_vectors.py
  - tests/vector_judge.c
  - tools/vectors.py
  - tools/verification.py
covered_digest: "v4:sha256:3f4da5e305f0d48e980fd260eeb201f04e75fbf7a003957c74e8e5d6ababe912"
behavior_unverified: 0
overrides_applied: 0
---

# Phase 15: Third-Party Judge Verification Report

**Phase Goal:** As a developer relying on the Core, I want to check its integer instructions against hash-pinned third-party vectors, so that I can trust behavior that does not rest only on this project's own expected values.
**Verified:** 2026-12-01
**Status:** passed (with warnings, below)
**Re-verification:** No, initial verification

## Honest framing

A vector pass here means the Core agrees with an admitted subset (14,038 of 24,000) of an emulator-generated corpus. It is not hardware accuracy. 9,962 vectors (41.5%) are excluded under seven ledgered rules, mostly where the Core refuses or does not model a case (privileged-in-user 4,769; unaligned-data 3,991). Native lanes were not run in this phase and remain stale.

## Goal Achievement: ROADMAP success criteria

| # | Criterion | Status | Evidence (checked independently) |
|---|---|---|---|
| 1 | CPU in a separate private unit, table dispatch, test-only seam, public header unchanged, existing suites, mutation lanes and guests as before in Release and sanitizer; throughput baseline taken before the first dispatch change | VERIFIED | `git diff v0.4 -- include` is empty. `src/db_cpu.c` (504 lines) and `src/db_internal.h` exist; the seam is a NULL-by-default `db_bus` in the private header. Fresh `build-p15` (Release) and `build-p15-san` (Debug, clang) `check.json` both report `outcome: passed`, tier full, and `ctest.xml` shows 44 tests, 0 failures. Evidence ended 16:23 to 16:24, after the last code commit (16:22). All 35 `MUTANT ... killed by group` lines and all 35 `FIRST-FAILURE` lines extracted from both `ctest.xml` files equal `15-MUTANT-BASELINE.txt` (set equality, recomputed). Baseline `15-THROUGHPUT-BASELINE.json` was recorded at commit b66c819, before the first dispatch change (135786e). Old-versus-table sweep record shows 0 differing lines over 538,050,560 cases, with a widened-row control that differs (259 lines). I read that record but did not re-run the sweep. |
| 2 | One local lane fetches and hash-checks pinned vectors, fails on missing, altered or truncated files; every executed form is compared (with every memory access) or ledgered with rule, citation and pinned count; changed count or unused rule fails; unjudged is not an exclusion rule; no vector data committed | VERIFIED | `python3 -I tools/vectors.py verify` printed `PASS: vectors verify files=167`. `judge --harness build-p15/db-vector-judge` printed `PASS: integer_vectors files=48 admitted=14038 excluded=9962 unjudged=0 controls=3/3 rejected`. `tests/test_vectors.py --harness ...` printed `PASS: vector_contract controls=21/21 rejected`, including truncated_file, altered_file, missing_file, missing_corpus, count_drift, unused_rule, unknown_rule, bad_sum, unlisted_word, half_decoded_pattern, unjudged_mismatch, doctored_entry and unsafe_directory. The ledger carries 7 rules with fact and manual citations; its commit (94f5e0f) predates the seam (36684e3). Only metadata is tracked (`vector_manifest.json`: names, sizes, SHA-256; `vector_ledger.json`: rules and counts). The corpus is in ignored `build-vectors/`, and `git status` is clean after the runs. |
| 3 | Lane rejects wrong register, missing access, extra access, each for its own named reason | VERIFIED | `CONTROL wrong_register rejected`, `CONTROL missing_access rejected` and `CONTROL extra_access rejected` printed by both the real-corpus judge run and the contract suite. The suite also checks `access_outranks_register`, that reasons are not conflated, that two runs give the same three reasons, and that corpus files stay byte-identical. |
| 4 | Removing or changing a required control fails against the pinned ledger; the pin precedes the split; later controls enter only by recorded update | VERIFIED | `LEDGER_PINS` in `tools/verification.py` has 7 elements. I hashed `tests/required-controls.json` at each commit that touched it: v0.4 = 42 entries (c2c5030e...), a2386c5 = 86 (d7a4b40b), c35f3cb = 110 (eccd061c), da9b84b = 113 (c2eb42cb), 135786e = 117 (6e33f41c), 1aeb4e4 = 133 (05d110b9), 8f326af = 135 (af75300b). Each matches its pin element in digest and count, and the working tree is 135 entries / af75300b, the enforced last element. The first pin (864f9b7, 14:51) precedes the first Core edit (36684e3, 15:12) and the split (57d6721). `validate_ledger_pin` refuses empty history, malformed digest, non-positive count, missing reason, wrong digest and wrong count. The pin chain has the plan's 42, 86, 110, 113, 117, 133, plus the post-review 135. One cosmetic defect: pin elements 113 and 117 share a source line. |
| 5 | Prose-only edit leaves evidence current, code/test/recipe/admitted-data edits make it stale, both shown; public-text checks run on current text; Sega and Yamaha links audited and no value rests on one | VERIFIED | `verification_source_paths` no longer lists `README.md` or `docs/verification.md` and skips `.DS_Store`. `tests/test_measure.py` prints controls for prose-readme-edit, prose-verification-edit and ds-store-edit staying current, and stale-source, test, tool, cmake-lists, cmake-module, workflow, vector-manifest, vector-ledger and line-ending being refused. `require_public_text` is called on every acceptance path: `check_host.accept_canonical_check` (both host call sites), `check_paced_host`, `measure`, `qualify_compiled` (through the host) and `qualify_paced`. The only remaining direct callers of `validate_current_canonical_check` are tests, plus the one wrapper. QUAL-10: `git grep` for segaretro, manuals.plus, yamaha and the Sega hosts outside `.planning/` returns nothing. I recomputed the audit universe at base commit 1aeb4e4 (9 vendor URLs plus 1 MAME URL, the recorded 10), and `15-LINK-AUDIT.md` has 10 rows. The MAME link is pinned to a commit. The total-level location at offset 0x20 is labelled as a gap in public text. |

## Other required facts, checked

| Check | Status | Evidence |
|---|---|---|
| `src/` and `include/` equal core-commit 135786ec97cb403bc2abfa741753a28a93b195eb; line count under 2,517 | VERIFIED | `git diff --stat 135786e -- src include` is empty, and no commit after 135786e touches either. `wc -l src/*.c src/*.h include/dreamblast/*.h` = 1,519 (504 + 734 + 137 + 144). That is 998 under the stop and 48 under the 1,567 phase warning. |
| Guest recipe files changed only in the one planned recipe commit | VERIFIED | `compiled_artifact.py`, `interactive_guest.py`, `paced_guest.py` and `check_interactive_host.py` have a single post-v0.4 commit, da9b84b. `check_host.py` also has 1aeb4e4 (15-07), which only adds the public-text gate wrapper and does not touch the source lists. The recipe-file count is five if `check_host.py` is counted; the second edit is a gate, not a recipe change. `tools/compiled_guest.py` and `sh4-toolchain.json` are untouched. |
| SSR load change is the only Core behavior change and was manual-derived with literals written before the Core edit | VERIFIED | a10dbc3 (15:18, test and literal files only, derived from manual section 9.50) precedes 38a18e3 (15:19, two lines in `src/dreamblast.c`). The record says the updated suite failed against the unchanged Core first (`reason=mismatch:ldcl_ssr`). 36684e3 (seam) and 57d6721 (split) are structural. 135786e (table dispatch) is held to byte-identical output over 538M cases. |
| No downloaded corpus data, program source or binary committed | VERIFIED | `git ls-files` shows no corpus, `.bin`, `.elf` or `build*` entries. The two fixture JSONs are metadata only. |
| No personal absolute paths or requirement identifiers in public files | VERIFIED | `git grep` outside `.planning/` for `/Users/`, `/private/tmp`, `/home/` and requirement ID patterns returned nothing. |
| JUDGE-04 reject controls and JUDGE-02 count/rule/coverage enforcement fail on tampering | VERIFIED | The 21 counted controls above, run directly. `EXPECTED_CONTROLS = 21` makes removing a control call change the count. |

## Requirements Coverage

| Requirement | Source plans | Status | Evidence |
|---|---|---|---|
| JUDGE-01 | 15-02, 15-04 | SATISFIED | verify and judge lane, 167-file manifest, hash checks and fail-closed controls |
| JUDGE-02 | 15-02, 15-03, 15-06 | SATISFIED | 48 forms, 14,038 admitted, 9,962 excluded under 7 ledgered rules, `unjudged=0`, counts and rules enforced |
| JUDGE-03 | 15-01, 15-04, 15-05, 15-06 | SATISFIED in code | split, table dispatch, and the full Release and sanitizer checks (44/44) hold. Tracking is stale: see warnings. |
| JUDGE-04 | 15-02, 15-03, 15-04 | SATISFIED | three named reject controls |
| QUAL-07 | 15-01, 15-03, 15-05, 15-06 | SATISFIED | 7-element pin history verified against git |
| QUAL-10 | 15-05 | SATISFIED in code | audit table matches the recomputed universe and no vendor link remains. Tracking is stale. |
| QUAL-11 | 15-05 | SATISFIED in code | identity excludes prose, gates on current text. Tracking is stale. |

All seven phase IDs appear in plan frontmatter and in REQUIREMENTS.md. I found no orphaned IDs.

## Warnings and caveats (not blockers)

1. **Requirement and roadmap tracking is stale.** `REQUIREMENTS.md` still shows JUDGE-03, QUAL-10 and QUAL-11 unchecked and "Pending" in the traceability table. `ROADMAP.md` still shows the Phase 15 checkbox as `[ ]` and the progress table is likely behind. The evidence supports closing all three. The orchestrator should update these at phase close.
2. **Autonomous SSR decision.** `15-DECISION-SSR.md` was made by the orchestrator under standing authorization. It retires the earlier declared model choice `ssr-masked-on-ldc`. What SSR reserved bits read back as on hardware is stated as unknown. The owner can overturn it by reverting one Core commit and the literal update. This is a recorded recommendation and not hardware evidence.
3. **Vector pass is not hardware accuracy.** The corpus is emulator-generated, and the repository's rights basis is fetch-only and hash-pinned by owner decision. The exclusions are real coverage gaps: for example trapa-no-entry (500) and rte-slot-old-bank (65) record places where the corpus and manual disagree with the Core, or where the Core does not model the behavior.
4. **Replacement sources for QUAL-10 are lower grade.** The Maple and audio values now rest on KallistiOS, Flycast and MAME at pinned commits. These are community or emulator sources, not independent of the vendor documents. The audit says so.
5. **Not independently re-run.** I did not re-run `scripts/check.sh`, the old-versus-table sweep, the throughput comparison or the native lanes. For those I relied on fresh `check.json` and `ctest.xml` records (recomputed mutant lines and test counts) and the recorded sweep results. The throughput comparison closes in Phase 18, not here.
6. **Cosmetic.** Two pin tuples share a line in `tools/verification.py`.

## Human verification

None required. The advisory items above (warning 2, owner ratification of the SSR decision) are not blocking.

---

_Verified: 2026-12-01_
_Verifier: Claude (gsd-verifier)_

## Phase 18 regression check (2026-12-04)

Re-checked at HEAD from retained evidence only (no native lane, guest rebuild or full check rerun). Evidence: the Release and sanitizer reports `build-p18-final-release` and `build-p18-final-san` (both `check.json` passed, tier full, 50/50 tests, 0 failures, 0 skipped), `python3 -I tools/vectors.py verify` (`PASS: vectors verify files=167`) and `python3 -I tests/test_evidence_contract.py --group public` (pass, 3 controls).

**Criteria that still hold at HEAD**
- SC1 (private CPU unit, table dispatch, seam, existing suites): holds. `integer_vectors`, `vector_contract`, `serial_capture` and the mutation suites pass in both configurations. All 35 `MUTANT ... killed by group` and all 35 `FIRST-FAILURE` baseline lines from `15-MUTANT-BASELINE.txt` are still present in both `ctest.xml` files; 10 more mutant lines were added by later phases. The throughput baseline is the Phase 15 record, and Phase 18 compared against it (`docs/measurement.json`, schema 2).
- SC2 and SC3 (hash-pinned vector lane, ledgered exclusions, named reject controls): hold. The manifest still verifies at 167 files and the final reports show `integer_vectors` and `vector_contract` passing with `wrong_register`, `missing_access` and `extra_access` rejected.
- SC4 (control pin chain): holds. `LEDGER_PINS` now has 39 elements and the last pin is 344 entries; each later entry is a recorded update with a reason, and the Phase 15 pins remain the first seven.
- SC5 (prose edits stay current, public-text checks, link audit): holds. The public evidence contract group passes at HEAD.

**Superseded by Phase 17 or 18 (not regressions)**
- Judged scope: this report counts 48 judged files, 14,038 admitted and 9,962 excluded under 7 rules. At HEAD the ledger has 151 judged files and 8 rules. The final run judged 57,897 admitted and 17,603 excluded records, with a 16-file input-only census kept apart (4,006 admitted, 3,994 excluded). Phase 16 raised it to 63 forms before Phase 17.
- Required-control count: 135 entries (digest af75300b...) is now 344 entries (digest 4a7c2b67... at the Phase 18 freeze, then eb0e2ab4... after the paced driver pin moved from 41 to 48 controls).
- Tests: 44 tests are now 50 in the full tier.
- Core and API: `src/` was 1,519 lines and is now 2,294 (stop 2,517). `include/` is no longer unchanged from v0.4. API revision is 6, changed by Phase 16 for the program profile and serial capture.
- Native lanes: not run in this phase. Phase 18 ran only the background paced lane; the older interactive and scene/audio lanes remain unrun.

No criterion of this phase fails at HEAD. The report's status stays `passed`.
