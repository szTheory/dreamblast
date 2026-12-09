---
phase: 14-compiled-paced-journey-and-closeout
fixed_at: 2026-11-25T14:59:16Z
review_path: .planning/phases/14-compiled-paced-journey-and-closeout/14-REVIEW.md
iteration: 1
findings_in_scope: 10
fixed: 10
skipped: 0
status: all_fixed
frozen_commit: 499f4f466f8ab834cb3530c44df4bd3bdde57a19
---

# Phase 14: Code Review Fix Report

**Fixed at:** 2026-11-25T14:59:16Z
**Source review:** `.planning/phases/14-compiled-paced-journey-and-closeout/14-REVIEW.md`
**Iteration:** 1
**Branch:** `gsd/phase-14-compiled-paced-journey-and-closeout` (no switch, no merge; `.planning/config.json` and `.planning/state.json` were never staged)
**Working copy:** the main checkout (`workflow.use_worktrees` is false); all verification below ran in the main checkout and in one fresh clone.

**Summary:**
- Findings in scope: 10 (the seven warnings plus the three cheap Info items named in the request: IN-05, IN-06, IN-03)
- Fixed: 10
- Skipped: 0
- Also fixed because trivial and adjacent: IN-02 (part), IN-04, IN-08, IN-09, IN-10, IN-11, IN-12, and the ledger-coverage wording of IN-01
- Not fixed: IN-07 (robustness only, unreachable for the pinned image), the rest of IN-01 (adding the remaining suites to the ledger) and the rest of IN-02 (name-based `discard_stale` match)

**Core untouched.** `src/dreamblast.c` and the header were not edited. Core insertions against f7c0729: **323** (323 in `src/dreamblast.c`, 0 in the header, 9 deleted) of the 1,200 bound; total lines **1,317** (1,173 + 144). Every hash-pinned set guard printed nothing (`GUARDS-OK`, Phase 13 baseline `8e26b7f`).

**Re-freeze.** Evidence was re-frozen at commit **`499f4f466f8ab834cb3530c44df4bd3bdde57a19`** (`docs(14): record the own-window flag as the authorisation and the measured cost after the review fixes`). The 14-04 closeout digests are superseded by the table below; see also the appended section of `14-04-SUMMARY.md`.

## Fixed Issues

### WR-01: AND and SHLD tests never observe R4-R15 or system registers

**Files modified:** `tests/test_paced_state.c`, `tests/test_paced_metadata.py`, `tests/required-controls.json`
**Commit:** `65b6760`
**Applied fix:** Every executed row now starts from a 16-word marker prefix (`MOV #imm,Rn` for R0-R14, distinct non-zero values 0xFFFFFF90 to 0xFFFFFF9E, plus a NOP to keep pool loads four-byte aligned) and ends in a four-word `STC.L SR/VBR/SSR/SPC,@-R15` tail, so the readback costs no general register. The rows compare all sixteen registers, T, the program counter and the four stored system registers with literals; the high-register and delay-slot guests were re-laid out the same way. The provenance group's second statement now applies each rule to the whole register file, derives the markers from the prefix words and checks the literal marker table against them (one new counted control, 14 in total). Ten clobber mutants joined the mutation lane. The ledger lines for the changed word and control counts (`words=62`, `controls=14/14`, cross-assembly `words=62`) were updated in the same commit.
**Verification:** Tier 2 build and run of `paced_state`; all 10 reviewer survivors and 8 further clobber, T and delay-slot mutants killed (below); cross-assembly of the 62 words with the pinned `sh-elf-as` passes; canonical Release check passed with the new lines.

### WR-02: Weakening the paced decode suite is undetected; the printed check counts are never compared

**Files modified:** `tests/test_paced_state.c`, `tests/test_paced_metadata.py`, `tests/required-controls.json`
**Commit:** `7a20445`
**Applied fix:** The compound `CHECK(a && b && ...)` calls of the row runners and the refusal helper became one check per condition, so deleting any single assertion changes a count. The four `GROUP ... pass checks=N` lines and the final PASS line of `paced_state` (literals 753, neighbours 822, diagnostic 139, slot 93) are ledger entries for both tiers (five entries). Mutants `and-clears-t`, `shld-sets-t`, `shld-clears-t` and two delay-slot mutants (`and-in-slot-clobbers-r0`, `shld-in-slot-ignored`) joined the lane, which now kills 25 of 25.
**Verification:** A scratch experiment deleted the T check, the pc check of the slot rows and the pending-branch check; each printed a different group count (729, 90, 729 instead of 753, 93, 753). Canonical Release check passed.

### WR-03: Native `wrong-pixel` control passes for any draw failure

**Files modified:** `tools/macos/paced/paced_selftest.m`
**Commit:** `c02abc5`
**Applied fix:** The self-test matches the same cached bitmap against the true and the flipped expectation (`drawTrueOK` and `drawOK`) and reports `WRONG_EXPECTED_PIXEL` only when the true expectation passes and the flipped one fails; anything else is `UNEXPECTED_CONTROL_RESULT`. The report schema is unchanged.
**Verification:** Background native controls (3 of 3) and positive journey passed with the new code. A scratch mutant that makes every draw match fail (`db_draw_matches` returning NO) is now refused by the driver (`native control did not report its exact semantic failure: WRONG_EXPECTED_PIXEL`); the working tree was restored with `git checkout`. The sibling suppress-input control keeps its `!drawOK` form (not part of this finding).

### WR-04: Seventeen qualifier refusal paths have no control

**Files modified:** `tests/test_paced_host.py`, `tools/qualify_paced.py`, `tests/required-controls.json`
**Commit:** `1c38953`
**Applied fix:** 26 new counted qualifier controls (34 in total), one for each of the 17 removed `require`s and path (schema, outcome, configuration, identity, run id, executed list fewer and repeated, artifacts, paced block inventory and image/manifest binding, evidence-copy digest, admission binding, seven cases, repeated case name, positive on another Core, no-tick exit code, control reason, the own-window status for no run, unavailable preflight, stale record and forged record) and the `main()` removal of an earlier record on a refusal, an unreadable-evidence failure and an unforeseen exception. Each asserts the exact code and the detail naming the field. `main()` now also discards the earlier record before an unforeseen exception propagates (the unforeseen-failure part of IN-02); a no-op dictionary spread is gone.
**Verification:** 22 reviewer qualifier mutants plus one of my own (`discard_stale` on the OSError path) are all killed.

### WR-05: `check.py` post-test evidence wiring has no committed test

**Files modified:** `tests/test_harness.py`
**Commit:** `70d4039`
**Applied fix:** `harness_contract` drives `tools/check.py` `main` end to end on a synthetic build directory for both tiers. The commands, the guest tools and the CTest output are host doubles; the policy, the ledger and every validator are the real ones. A portable run carries the controls block and no guest key and never asks for guest admission; a full run carries the controls block and the `paced_guest` block. Refusals at their stage: missing ledger line (portable, full, full-only suite), missing output cap, missing paced record, wrong no-tick exit code, dropped paced case, and a consulted tier-evidence validator.
**Verification:** All 7 reviewer wiring mutants are killed by `harness_contract`.

### WR-06: `validate_tier_evidence` does not require paced guest evidence

**Files modified:** `tools/verification.py`, `tests/test_tier_contract.py`
**Commit:** `1a2142f`
**Applied fix:** `GUEST_EVIDENCE_KEYS` lists `paced_guest`; the refusal names every missing key. The tier contract's fixture carries `paced_guest`, and new counted controls cover a full report missing each key in turn and none at all, an `executed` list of the right length with a swapped or repeated name and a list with one name twice, and the split `-D DREAMBLAST_TIER=...` argument form (12 controls).
**Verification:** The three reviewer tier mutants and `tier-split-dash-D-off` are killed.

### WR-07: The ledger's exact whole-line rule and three validator rules have no control

**Files modified:** `tests/test_evidence_contract.py`, `tests/required-controls.json`
**Commit:** `5500a52`
**Applied fix:** Eight counted controls (16 in total): a control line extended or preceded by text, an entry without the full tier, a tier named twice, two lines in one entry, a suite reported but not run, a raised passed cap with a low failed cap, and a cap lowered after it was raised; assertions that the portable tier applies only its own entries and that the last `set()` decides.
**Verification:** All 15 ledger and output-cap mutants are killed. The `PASS: evidence_contract` ledger line moved to `ledger-controls=16/16`.

### IN-03: Native run directories (cheap item in scope)

**Files modified:** `tools/check_paced_host.py`, `tests/test_paced_host.py`
**Commit:** `6142751`
**Applied fix:** Pruning runs after every run, failed and build runs included, and keeps this run, the directories `latest.json` names and anything modified within 600 seconds, so a run in flight is not removed by another invocation; a bookkeeping failure marks the record failed instead of raising. The 600-second bound is a chosen default.
**Verification:** Uncounted assertions for young and old directories; mutants `host-prune-hex-check-off`, `host-prune-symlink-off` and the new `host-prune-min-age-off` are killed.

### IN-06: Public wording

**Files modified:** `README.md`, `docs/verification.md`
**Commit:** `bf9a5a4`
**Applied fix:** README: "literal checks derived from the manual and not from the Core source". The control-evidence bullet is split so the paced lane's three controls, the earlier controls and the compiled-lane timeout and harness-error controls are named correctly; the ledger is described as covering the suites it names (the wording part of IN-01).

### IN-05: Dead arithmetic

**Files modified:** `tests/test_paced_metadata.py`
**Commit:** `2baf3a2`
**Applied fix:** `with_image(0x600, 0x01)`; the admission group still passes 8 of 8.

## Also Fixed (not required)

- **IN-04** `1ce63b6`: the paced host contract's temporary directories use the system temporary directory.
- **IN-12 and three native validator survivors** `5d095cc`: the canonical-check binding of a native record is compared against the expectation's value, so a missing key fails closed; controls for the literal controller-word trace, the exit-code map and the own-window summary without authorisation or dispatched events. Driver controls: 41.
- **IN-08, IN-10** `00e6395`: docs name the two handler-length measures and the one-period scope of the source-revision proof.
- **IN-11** `5b03c95`: the portable contract asserts the shared-driver helper names it uses.
- **IN-09** `499f4f4`: the docs state that the `--own-window authorised` argument is the whole authorisation.
- **Flaky control, found by the pre-freeze sanitizer run** `12f30f0`: the timed-out-descendant control read a heartbeat file that could still be empty when the group was killed (it failed once in the pre-freeze sanitizer run and in 3 of about 96 standalone runs under load average 10 to 13; none in 65 runs of the unmodified review commit, so I cannot say whether my temporary-directory change made it more likely). The leader now records the descendant's pid and the control waits for that process to disappear; 0 failures in 60 runs, and the control still fails when the harness kills only the leader.

## Skipped / Not Fixed

- **IN-07** (`reachable_words` ignores BRAF and can raise `IndexError`): robustness only and unreachable for the pinned image; not trivial enough to touch an admission path in this pass.
- **IN-01** (the ledger covers 12 of 42 suites): only the wording was changed; adding the remaining suites' lines was not requested.
- **IN-02** (`discard_stale` matches any `build-phase14` directory by name): only the unforeseen-exception part was fixed.

## Mutation results after the fixes

All mutants run in scratch copies outside the repository (reviewer's single-edit method; the harness scripts are in the session scratchpad and are not committed). "Reviewer's mutants" are the ones in the review's tables; "own" are extra mutants I added.

| Area | Reviewer's mutants | Survived before | Survived after | Own extra mutants |
|---|---|---|---|---|
| Core decode vs `paced_state` (clobber class) | 10 | 10 | **0** | 8 (SSR, SPC, T and delay-slot) all killed |
| Core decode, equivalent or out of neighbourhood | 4 | 4 (expected) | 4 (unchanged by design) | |
| `verification.py` tier and policy | 7 | 3 | **0** | 2 (one length check, one guest-key subset) killed |
| `verification.py` ledger and `validate_ctest_custom` | 15 | 8 | **0** | |
| `check.py` tier arguments and cache comparison | 5 | 1 | **0** | |
| `check.py` post-test evidence wiring | 7 | 7 | **0** | 2: controls block removal killed; strict ledger load at the call site **survives** (the ledger path is fixed to the repository file) |
| `qualify_paced.py` | 22 | 17 | **0** | 1 killed |
| `check_paced_host.py` validators | 11 | 3 | **0** | 2 (age bound, fail-open binding) killed |

The committed mutation lane (`paced_mutation_lane`) kills **25 of 25** (was 10 of 10) with 4 of 4 self-controls. The three native pieces (WR-03, flake, pruning) are covered by the background native controls and the contract suites rather than by mutants.

## Closeout evidence on the frozen source

Frozen head `499f4f466f8ab834cb3530c44df4bd3bdde57a19`; freeze check clean before and after; one background script, serial, 2026-11-25 from 14:56:29Z to 14:58:31Z; no GUI launch, key window, screen capture or foreground run; the old 216 and 484-byte lanes and own-window were not run. AppleClang 21.0.0.21000101, arm64 Darwin, CMake 4.4.3, Python 3.14.4.

| Step | Result |
|---|---|
| Release check (`build-p14`) | 42 of 42, tier full, passed (first run `24989cc18b7a437d98fffba856d01b8e`, 26.38 s) |
| Debug sanitizer check (`build-p14-san`) | 42 of 42, tier full, passed |
| Release check again, last | 42 of 42, tier full, passed (the retained consumer records and the native evidence bind to this run) |
| Fresh-clone portable check | 32 of 32, tier portable, passed (31 ledger entries applied) |
| Native background positive | `PASS: paced native positive mode=background ticks=19 draws=40 responder=3 resets=1 own-window=unavailable` |
| Native background controls | `PASS: paced native controls 3/3` (WRONG_EXPECTED_PIXEL, MISSING_OUTPUT, SUPPRESSED_INPUT) |
| Qualifier | `PASS: paced qualification release=b31904f8... sanitizer=3be8aff1... native=60f737e2... own-window=unavailable` |
| Benchmark after-run | written; Core unchanged since the previous after-run, so this is a load comparison only: chunk 1,000,000 median 0.007758 s and chunk 1,000 median 0.007317 s at load 6.8 8.5 9.3, against 0.009569 s and 0.009337 s in the previous after-run at load 7.95; no improvement or regression is claimed |
| Pinned-file guards | `GUARDS-OK`: nothing printed by any `git diff --exit-code` guard; Core 323 inserted lines, 1,317 total |

### Refreshed digests (supersede the 14-04 table)

| Item | Value |
|---|---|
| Branch head (frozen) | `499f4f466f8ab834cb3530c44df4bd3bdde57a19` |
| Release `check.json` run id / sha256 | `b31904f89ade46e2b516e4da030b2f42` / `b8cf7614001766416f27f273dca5ca0c3e6441cb91f8d3aaeb36b70ff744dd0b` |
| Sanitizer `check.json` run id / sha256 | `3be8aff169c844989afd13c095d7b708` / `4e184ab89a6464f1d8b0acae9bb9c11be84af7738087f574cf0285a63d8723ab` |
| Portable (fresh clone) `check.json` run id / sha256 | `e6fb731dea2f49f299aba30c3f32c1b9` / `f36b6392e3c6842a49500850e0367884243a8a55326a3742f5bdd2dfb70a2e24` |
| Release / sanitizer JUnit sha256 | `6387c6b9e53039c9c221cca28e5beefb278cbec2951f3d5ab0ffc0e6229c3437` / `9f5ae05d2ad323bc6365d0688cc4f1ec5aeb8fc3bd2c40768fcad0b39eb258c4` |
| Ledger `tests/required-controls.json` sha256 (42 entries, 31 portable) | `c2c5030e9f21b0328afe0a2220ae6f22a437191d03dd60da0a18636b73c96e9d` |
| Source manifest digest (99 `verification_source:` entries, identical in both configurations) | `4c7edefc792d9135b673a9607c833032db39b7916f23baa7d3df586fd691fb7e` |
| Qualification record `build-phase14/qualification.json` sha256 | `6edabe9dd370041d5cf51391446ade8eddb81500ece9ea1dd07a344a1bc62eff` (status passed, own_window unavailable, four claims, nine unqualified) |
| Native positive run id / record sha256 | `60f737e2b1c241e39d107b9dd52571a1` / `97f67a4f8fa98fdcafb0ee4db6a8cb1aa4151a0b80f7efa5f72f378a81be46f2` |
| Native controls run id / record sha256 | `913321fa3c7845468e4c8f07319e452b` / `102a19b9fdce40472c9d02d68303d58134f9b89a9454c874dfb1df3d22f3a6ef` |
| Paced image sha256 (1,552 bytes) | `33108bf5d4f32ec16fe8f90b62152f21c981fa1285f117196b84960a51afc64d` (unchanged) |
| Paced manifest sha256 | `cb0b75dce649353b05ba66d99c6496a5fe0dc63a9853abd9dac92864ce980094` (unchanged) |
| Paced controls sha256, Release / Debug | `bf9e3c552d47233843da69e091e60c8211fee57c36e93047006b9ab9f09351cd` / `5c42681f94322a8942aa8ef8d9950c243ea13f3172c716a947c0418ddd8284f9` (unchanged) |
| Release / sanitizer build identity | `dreamblast-388e722a760023bac5a488d673383a3fc4de923dff55f72bd05c586db26fa7d8` / `dreamblast-a7f40b8feb8ca173c7ea88588e4b3ea68ca54d7318ff7bc44e3cf96b3ba30155` (unchanged: the Core did not change) |
| Core archive, Release / Debug | `2b36524bf0622a5dab8964eaa494d0fc59d89bc462f63057de733fa2233f8a75` / `d67f4508c9d0f0d19af04a5ddb0d20cc6a4d7803198e9dfc3365a2aaa6b369fc` (unchanged) |

### Measured costs

Load average is the `uptime` figure at the start of the step; the host was shared and busy, so nothing inside roughly 20 percent is a claim.

| Run | Config / tier | Suites | Total s | Stages (seconds) | Load at start |
|---|---|---|---|---|---|
| Pre-freeze (docs numbers) | Release full | 42 | 27.23 | configure 0.36, build 0.43, inventory 0.01, tests 25.96, evidence 0.19 | 8.34 9.34 9.71 |
| Pre-freeze (docs numbers) | sanitizer full | 42 | 36.69 | 0.31, 0.42, 0.01, 35.53, 0.18 | 8.13 9.23 9.66 |
| **Final, frozen** | **Release full (first)** | 42 | 26.38 | not retained | 9.28 9.59 9.75 |
| **Final, frozen** | **sanitizer full** | 42 | **36.15** | configure 0.29, build 0.50, inventory 0.01, tests 34.96, evidence 0.18 | 7.79 9.21 9.60 |
| **Final, frozen** | **Release full (last)** | 42 | **25.57** | 0.29, 0.35, 0.01, 24.54, 0.17 | 7.70 8.98 9.50 |
| **Final, frozen** | **portable (fresh clone, built from scratch)** | 32 | **25.05** | 0.49, 2.69, 0.01, 21.83, 0.00 | 7.85 8.89 9.45 |

Native stages (load 6.66 8.53 9.30): positive build 1.8 s, native 0.9 s, total 2.8 s; controls build 1.8 s, native 1.1 s, total 3.0 s. Qualifier under one second; benchmark 1 s wall. Slowest Release suites: host_driver_contract 3.81 s, installed_consumer 3.54, compiled_toolchain_contract 2.40, interactive_host_driver_contract 1.82, timer_mutation_lane 1.79. The suites touched by this pass in the final Release run: paced_mutation_lane 1.68 s (25 mutants), harness_contract 0.46, tier_contract 1.26, evidence_contract 0.09, paced_host_driver_contract 1.65, paced_state 0.02. Against the 14-04 frozen runs (24.57 s Release, 35.30 s sanitizer, 27.1 s portable) the differences are inside the stated noise.

## Remaining limits

- Own-window key delivery and the old 216-byte and 484-byte native lanes remain not run (owner answer: background only); the qualification record still has no own-window claim.
- The native controls remain software-draw and input observations, not window capture; the suppress-input control still uses a `!drawOK` cause.
- Oracle independence, the synthetic time model, macOS arm64 only and the never-run hosted workflow are unchanged.
- QUAL-04 stays open for the lifecycle steps that follow (phase verification, milestone audit, completion and the local tag).

---

_Fixed: 2026-11-25T14:59:16Z_
_Fixer: Claude (gsd-code-fixer)_
_Iteration: 1_
