---
phase: 14-compiled-paced-journey-and-closeout
verified: 2026-11-25T15:25:00Z
status: passed
score: 18/18 must-haves verified
covered_files:
  - .github/workflows/check.yml
  - .planning/phases/14-compiled-paced-journey-and-closeout/14-01-PLAN.md
  - .planning/phases/14-compiled-paced-journey-and-closeout/14-01-SUMMARY.md
  - .planning/phases/14-compiled-paced-journey-and-closeout/14-02-PLAN.md
  - .planning/phases/14-compiled-paced-journey-and-closeout/14-02-SUMMARY.md
  - .planning/phases/14-compiled-paced-journey-and-closeout/14-03-PLAN.md
  - .planning/phases/14-compiled-paced-journey-and-closeout/14-03-SUMMARY.md
  - .planning/phases/14-compiled-paced-journey-and-closeout/14-04-PLAN.md
  - .planning/phases/14-compiled-paced-journey-and-closeout/14-04-SUMMARY.md
  - CMakeLists.txt
  - README.md
  - docs/compiled-guest.md
  - docs/verification.md
  - src/dreamblast.c
  - tests/consumer/CMakeLists.txt
  - tests/consumer/paced.c
  - tests/fixtures/sh4/compiled_paced.c
  - tests/fixtures/sh4/compiled_paced.json
  - tests/fixtures/sh4/compiled_paced.ld
  - tests/fixtures/sh4/paced_literals.json
  - tests/fixtures/sh4/timer.json
  - tests/required-controls.json
  - tests/required-suites.json
  - tests/test_evidence_contract.py
  - tests/test_harness.py
  - tests/test_paced_host.py
  - tests/test_paced_metadata.py
  - tests/test_paced_state.c
  - tests/test_package.py
  - tests/test_scene_qualification.py
  - tests/test_system_state.c
  - tests/test_tier_contract.py
  - tests/test_timer_metadata.py
  - tests/test_timer_state.c
  - tools/check.py
  - tools/check_paced_host.py
  - tools/macos/paced/CMakeLists.txt
  - tools/macos/paced/paced_selftest.m
  - tools/paced_guest.py
  - tools/qualify_paced.py
  - tools/verification.py
covered_digest: "v4:sha256:262cc55905740bc3f473e6520fc6bda519f98e69a8a4b6089e4ad12e7076b2ba"
behavior_unverified: 0
overrides_applied: 0
---

# Phase 14: Compiled Paced Journey and Closeout Verification Report

**Phase Goal:** A developer can build and run an original compiled-C guest paced by the timer interrupt through the SDK and native host, and inspect exact-artifact qualification and a locally completed milestone.
**Verified:** 2026-11-25T15:25:00Z (branch `gsd/phase-14-compiled-paced-journey-and-closeout`, HEAD `8ed13f6`; phase base `48dc07f`; pinned-file baseline `f7c0729`; closeout evidence frozen at `499f4f4`, and `499f4f4..HEAD` touches only two planning documents, so the source verified here is the frozen source)
**Status:** passed, with six Warnings (none blocks a success criterion) and informational items
**Re-verification:** No, initial verification
**Mode:** mvp (user story checked with `user-story.validate`: valid)

SUMMARY.md claims were not trusted. Every verdict below rests on a command I ran or a file I read in this verification.
What I could not verify is labelled **NOT VERIFIED** in the Limits section.

**QUAL-04 is reported as "inputs verified; lifecycle steps pending".** The phase-level inputs (digests, Core size both ways,
measured costs, exact-artifact binding, independent review) are verified. The milestone audit, the local archive and cleanup and the
local v0.4 tag run after this report and do not exist yet. They are not counted as a failure.

## User Flow Coverage

User story: "As a developer adopting the SDK, I want to run and reproduce an original compiled C guest paced by the timer interrupt, so that I can judge the supported interrupt behavior and its remaining limits."

| Step | Expected | Evidence (fresh) | Status |
|------|----------|------------------|--------|
| Build the original guest | The pinned toolchain turns `compiled_paced.c` into the admitted 1,552-byte image | I rebuilt it in scratch with the pinned `sh-elf-gcc`, the manifest's flags and the pinned linker script: 1,552 bytes, SHA-256 `33108bf5d4f32ec16fe8f90b62152f21c981fa1285f117196b84960a51afc64d` equal to the admitted image, `nm -u` empty | ✓ |
| Run it through the installed and relocated SDK | Both consumers pass the whole journey | `JOURNEY paced installed` and `JOURNEY paced relocated` appear exactly once each in the fresh `installed_consumer` output, Release and sanitizer | ✓ |
| Run it through the installed native host without taking focus | Ticks, drawing, responder input and reset | Fresh native positive: `PASS: paced native positive mode=background ticks=19 draws=40 responder=3 resets=1 own-window=unavailable`; record shows `window_key` false, `application_active` false, `queued_events` 0 | ✓ |
| Inspect qualification | Exact-artifact record, with unavailable evidence not counted | `tools/qualify_paced.py` passes on fresh and on frozen evidence; the frozen run reproduces the recorded file byte for byte (sha256 `6edabe9d...`) | ✓ |
| Judge the limits | The synthetic time model, oracle limit and unqualified claims are stated | Phase 14 section of `docs/verification.md`, README, and the qualification record's nine `unqualified` entries | ✓ |

## Goal Achievement

### Observable Truths

R1 to R5 are the ROADMAP Phase 14 success criteria (the contract). P1 to P13 are plan-level truths that do not simply restate one.

| #  | Truth | Status | Evidence |
|----|-------|--------|----------|
| R1 | SC1: a developer can build an original compiled-C guest whose visible scene advances only through timer-interrupt handlers, and installed and relocated SDK consumers produce independently derived pixel/state expectations | ✓ VERIFIED | Guest source read: `guest_entry` programs IPRA, TCOR0/TCNT0 `0x100`, TCR0 `0x0020`, TSTR, loads SR, then only polls Maple into `SAMPLED`; every VRAM store is inside `paced_handler` (disassembly of the final image confirms `busy=1` first, 256 stores, `tick`, `busy=0`, `rte`). `tests/consumer/paced.c` holds hand-written tile geometry, colours, mailbox addresses and wait window, models the 16 tiles itself and compares every pixel of every frame; it single-steps one period and requires every `source_revision` change to happen with busy set and to total exactly 256. Fresh: `JOURNEY paced installed` and `JOURNEY paced relocated` once each in Release and sanitizer. `paced_guest.py verify-positive` on the Release identity prints `PASS: timer-paced C installed/relocated journey`. |
| R2 | SC2: the paced guest runs through the installed native host with automated input, drawing and reset evidence; unavailable OS observations remain unavailable and never count as passed | ✓ VERIFIED | I ran `check_paced_host.py verify-positive` and `verify-controls` myself (background modes only). Record `b65a7234...`: `mode` positive, `status` passed, `ticks` 19, `draw_count` 40 (production cached-bitmap path), `responder_calls` 3 (press, release), `reset_count` 1, `window_key` False, `application_active` False, `queued_events` 0, `window_visible` True, `own_window` `{authorised: false, status: unavailable, reason: not-authorised}`, observation `own-window-events` status `unavailable`. `verify-own-window` without authorisation prints `UNAVAILABLE ... reason=not-authorised (nothing was launched)` and exits 77. The qualifier gives `own-window=unavailable` and lists "Own-window operating-system key events" as unqualified. I did not run own-window, nor the old 216-byte and 484-byte lanes, and do not claim them. Mutants that made an unauthorised or event-less own-window record count as passed (`own_window_status`, `qualify_paced.own_window`) were all killed (see Mutation evidence). |
| R3 | SC3: the canonical check executes every new positive and the Phase 12 to 14 negative controls in Release and sanitizer with exact-artifact, current-source identity; empty or skipped required evidence cannot pass | ✓ VERIFIED | Fresh serial runs, both 42 of 42 CTest, 0 failures, 0 skipped, `PASS: fresh executed evidence validated`. The ledger (`tests/required-controls.json`, 42 entries) held in both configurations: system_state 5 controls plus summary, timer_state 8 controls plus summary (wrong vector, wrong expected value, missing output, wrong divisor, masked, blocked, uncleared UNF, split budget), delay-slot, the paced no-tick control, native controls. Every `CONTROL` and `JOURNEY` line appears exactly once as a whole line in the JUnit `system-out`. Timeout: the paced no-tick control (exit 74, `missing_output: no completed tick within 16384 instructions`) and the v0.3 compiled-lane `timeout` and `harness_error` cases that `check.py` still requires by name (`compiled-controls.json`: both `expected_failure`). Identity: Release `dreamblast-388e722a...` and sanitizer `dreamblast-a7f40b8f...` equal the frozen identities; the 99-entry source manifest digest `4c7edefc792d9135b673a9607c833032db39b7916f23baa7d3df586fd691fb7e` is identical in the frozen runs and in my fresh Release and sanitizer runs. Fail-closed: removing the output cap fails the real portable check with `FAIL: controls: control evidence would be truncated`; ledger lines changed, duplicated, missing, padded or tied to an absent suite are refused by `validate_controls` against the real fresh JUnit (6 of 6). |
| R4 | SC4: the inventory separates a portable tier from a local-toolchain tier with tested hosted fast-job prerequisites while the full gate runs every suite; documentation states the oracle independence limit, the synthetic time model and the unqualified claims | ✓ VERIFIED | `tests/required-suites.json` schema 2: 42 required, 32 portable, 10 local. Fresh-clone portable check (clone of HEAD, no `build-phase*` directory): 32 of 32, `tier` portable, no guest evidence keys, 31 ledger entries applied, `PASS: ... tier portable (no compiled or interactive guest evidence)`. Full checks run all 42. `tier_contract` (12 counted controls, real configures `portable:32 full:42`) passes. The workflow passes `-DDREAMBLAST_TIER=portable` once (the only workflow change). Docs: Phase 14 section of `docs/verification.md` states the 16/64/256 synthetic model, the author-derived oracle limit, the unqualified list (hardware timing, Holly/ASIC/VBlank, KOS, retail software, FPU, physical output, SH7091 equivalence, hosted CI) and both tiers' prerequisites. |
| R5 | SC5: a developer can inspect independent review, phase verification, integration audit and the local archive/cleanup tied to the exact tested artifact, with measured check and delivery-wait cost and no unmeasured claims | ✓ VERIFIED (phase-level inputs); lifecycle steps pending | Review: `14-REVIEW.md` and `14-REVIEW-FIX.md` exist (0 Critical, 7 Warning all fixed). Verification: this report. Exact-artifact inputs: I recomputed every frozen digest (table below) and all match. Measured costs: `check.json` `total_seconds` of the frozen runs (25.57 s Release, 36.15 s sanitizer) equal the REVIEW-FIX table; my fresh costs are 27.86 s and 29.45 s (Release), 39.43 s (sanitizer), 27.93 s (portable) at load 6 to 11. Pending, by design: milestone audit, local archive/cleanup, local v0.4 tag. |
| P1 | Tier split end to end (D-14-03): schema 2, CMake option, tier forced on every configure and re-read from the cache, exact-tier inventory, tier recorded in `check.json` | ✓ VERIFIED | `validate_policy`, `select_tier`, `validate_tier_inventory`, `validate_tier_evidence` read; CMake `DREAMBLAST_TIER` (default full, anything else refused, local guests and manifest arguments only in full) read in the diff against `48dc07f`; `check.json` of my fresh Release, sanitizer and portable runs carries `tier`. Fresh clone (no build directory) passes as portable. |
| P2 | `tier_contract` pins the tier controls; hard-coded pin sets updated in every inventory commit | ✓ VERIFIED | `PASS: tier_contract portable=32 local_toolchain=10 controls=12/12 rejected configure=portable:32 full:42` in both configurations. All five commits that change `tests/required-suites.json` (`d7ed7b9`, `6c5e1b1`, `e39c094`, `2d98752`, `807e23c`) also touch `tests/test_scene_qualification.py`. |
| P3 | Carry-forward (D-14-02): a TCOR0 write after whole ticks has its resync row, and the stale-anchor mutant dies | ✓ VERIFIED | I applied the mutant (`tmu_write` index 4 freezes TCNT0 at the write and re-arms from the old anchor) to the Core and ran both suites: the `48dc07f` suite still passes (`GROUP resync pass checks=24`); the HEAD suite fails (`FAIL group=resync row=b6_after_a`) and passes on the real Core (`checks=34`). |
| P4 | Commit ordering (D-14-05): literals and the red run precede the first Core decode commit, and the red run is reproducible | ✓ VERIFIED | `git merge-base --is-ancestor 8a42d80 6be3c08` holds; `6be3c08` is the only commit touching `src/` or the header since `48dc07f`. I compiled the `8a42d80` suite against the `6be3c08^` Core (sha256 prefix `e7d48878`, as recorded): exit 1 with `FAIL group=literals reason=stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C01000A opcode=0xC900`, equal to the recorded `suite_line`; the same suite passes unchanged on the current Core. |
| P5 | The two scene decodes (AND #imm,R0 and SHLD Rm,Rn) are correct, scene-gated and leave the diagnostic profile unchanged | ✓ VERIFIED | Exhaustive sweep in scratch (below): exactly 512 opcodes differ between the `48dc07f` and current Core in the scene profile (256 `0xC9xx`, 256 `0x4nmD`) and 0 in the diagnostic profile; all 1,536 changed cases (3 register seeds) match an independent reference model. 48 verifier-owned Core mutants: 44 killed, 4 survivors explained under W-3. |
| P6 | Hash-pinned files byte-identical against `f7c0729`; API revision 5; header blob unchanged | ✓ VERIFIED | `git diff --exit-code f7c0729 --` over the header, the 15 pinned test/fixture/tool files and the native host inputs: exit 0. `DB_API_REVISION UINT32_C(5)`; header blob `9205901803948a5750d893064dcce2940f92260d` at `f7c0729` and at HEAD. Phase 12 files (`tests/consumer/system.c`, the `system*` fixtures, `test_system_*`) differ from `4a182c2` only by four comment lines of `tests/test_system_state.c`. Phase 13 files differ from `48dc07f` only in the three deliberate resync-row files (`timer.json`, the pin line of `test_timer_metadata.py`, `test_timer_state.c`); `timer_literals.json`, `test_timer_probe.c` and `tests/consumer/timer.c` are identical. |
| P7 | Core size reported under both readings | ✓ VERIFIED (reported, with the stated caveat) | See "Core size, both readings". |
| P8 | The guest is original, freestanding C17, a leaf handler with the vector at +0x600 under linker assertions; `compiled.ld` and v0.3 fixtures untouched | ✓ VERIFIED | Source and `compiled_paced.ld` read (ASSERTs for entry, vector at start+0x600, code and data below it, image and BSS bounds). Disassembly of the retained image: handler uses only R0 to R7, ends `rte`; the trampoline at `0x8C010600` is `mov.l`, `jmp @r0`, `nop`, `nop`, then the handler address. The only `bsr` pattern in the listing is a literal-pool word that the reachable-word scan excludes. Rebuild reproduces the digest (User Flow table). `git diff 48dc07f HEAD` touches no v0.3 fixture or `compiled.ld`. |
| P9 | The six SDK controls and the three native controls each fail with their own named reason | ✓ VERIFIED | SDK (fresh, both configs): `CONTROL paced installed-wrong-pixel reason=semantic_mismatch exit=77`, `...-unsupported reason=unsupported_instruction exit=75`, `...-no-tick reason=missing_output exit=74`, and the same three for relocated; `PASS: paced_guest_contract installed relocated controls=6/6`. Native (fresh): `CONTROL paced-native wrong-pixel reason=WRONG_EXPECTED_PIXEL`, `missing-output reason=MISSING_OUTPUT`, `suppress-input reason=SUPPRESSED_INPUT`; `PASS: paced native controls 3/3`. The wrong-pixel fix is present in source (`drawTrueOK && !drawOK`). |
| P10 | The qualifier binds exact artifacts and refuses portable, stale, mismatched or unavailable-as-passed input | ✓ VERIFIED | `qualify_paced.py` on fresh evidence: `PASS: paced qualification release=b9efc683... sanitizer=927552bc... native=b65a7234... own-window=unavailable`. On the frozen evidence (`build-p14`, `build-p14-san`, restored native records) it rewrites `build-phase14/qualification.json` with sha256 `6edabe9dd370041d5cf51391446ade8eddb81500ece9ea1dd07a344a1bc62eff`, identical to the recorded value. 12 mutants removing each `validate_check`, `validate_block`, `validate_evidence_copy`, `validate_pair`, identity and own-window rule were all killed. |
| P11 | Control ledger and canonical-check wiring fail closed | ✓ VERIFIED | `harness_contract` drives `check.main` end to end; mutants that skip the ledger, the tier-evidence validator, the output cap, drop the no-tick case or change its exit code (5) are all killed; 19 `verification.py` ledger/tier mutants: 18 killed, 1 equivalent. A suite-weakening experiment (delete the T-unchanged assertion) leaves the suite green but changes `GROUP literals pass checks=753`, so the pinned ledger line is missing and the canonical check would fail. Residual gap in W-1. |
| P12 | QUAL-03 public documentation and the identifier gate; no overclaims | ✓ VERIFIED | `evidence_contract` passes (`ledger-controls=16/16 public-controls=3/3 rejected public-files=clean`). My independent scan of every added non-planning line since `48dc07f` for decision, review, requirement, criterion and ADR identifiers, planning paths, home paths and `.planning` finds nothing; `docs/verification.md` no longer has the private path or "criterion-5"; the suite-count sentence says 42 (32 portable, 10 local), the two remaining "33" sentences are explicitly dated to Phase 13. No `TBD`, `FIXME`, `XXX`, `TODO`, `HACK`, `PLACEHOLDER` and no skipped or disabled test was added. No claim of hardware timing, KOS, retail, physical output or SH7091 equivalence was found. |
| P13 | Code review closure: `14-REVIEW.md` findings resolved by `14-REVIEW-FIX.md` | ✓ VERIFIED | See "Code Review Closure". |

**Score:** 18/18 truths verified (0 present, behavior-unverified; 0 overrides).

Every truth that asserts a state transition or a cancellation/cleanup/ordering invariant (interrupt-driven redraw and wrap, reset replay, two-instance
isolation, refused-load recovery, handler busy ordering, timed-out descendant reaping, native run pruning) has a passing behavioural test that I executed, so none is
PRESENT_BEHAVIOR_UNVERIFIED.

### Core size, both readings

| Reading | Quantity | Result |
|---------|----------|--------|
| Inserted lines over `src/` and the header against `f7c0729` (the recorded default, awaiting owner confirmation) | `git diff --numstat f7c0729 HEAD -- src include` = `323 9 src/dreamblast.c`, header 0. Phase 14 added 12 (the two decodes); `311` after Phase 13 | **323 of 1,200**, headroom 877: within the bound |
| Total lines of `src/dreamblast.c` plus the header | `wc -l` = 1,173 + 144 = **1,317** (859 + 144 = 1,003 at `f7c0729`) | **Exceeds 1,200 by 117** |

Stated plainly: the bound passes under the insertion reading and is exceeded under the total-lines reading. The ROADMAP stop text says
"if the exception/timer addition grows beyond roughly 1,200 C lines"; "addition" supports the insertion reading, D-13-14 and D-14-13 record it as the default,
and the owner is to confirm it at milestone closeout. Nothing in the artifacts hides the total-lines figure (SUMMARY, REVIEW-FIX and this report all state both).

### Exact-artifact digests (independently recomputed)

| Item | Recorded in 14-REVIEW-FIX | Recomputed here | Match |
|------|---------------------------|-----------------|-------|
| `build-p14/evidence/check.json` sha256 | `b8cf7614...dd0b` | `b8cf7614001766416f27f273dca5ca0c3e6441cb91f8d3aaeb36b70ff744dd0b` | yes |
| `build-p14-san/evidence/check.json` sha256 | `4e184ab8...23ab` | `4e184ab89a6464f1d8b0acae9bb9c11be84af7738087f574cf0285a63d8723ab` | yes |
| Release / sanitizer JUnit sha256 | `6387c6b9...` / `9f5ae05d...` | `6387c6b9e53039c9...` / `9f5ae05d2ad323bc...` | yes |
| Ledger `tests/required-controls.json` (42 entries, 31 portable) | `c2c5030e...6e9d` | `c2c5030e9f21b0328afe0a2220ae6f22a437191d03dd60da0a18636b73c96e9d`; also in the `controls` block of my fresh Release, sanitizer and portable `check.json` | yes |
| Source manifest digest (99 entries) | `4c7edefc...fb7e` | same, in frozen and in my fresh Release and sanitizer runs | yes |
| Paced image / manifest | `33108bf5...c64d` / `cb0b75dc...0094` | recomputed from `build-phase14/guest` and the scratch rebuild | yes |
| Paced controls, Release / Debug | `bf9e3c55...` / `5c42681f...` | per-configuration evidence copies, and fresh runs | yes |
| Release / sanitizer build identity | `dreamblast-388e722a...` / `dreamblast-a7f40b8f...` | `identity-Release.txt`, `identity-Debug.txt`; fresh runs identical | yes |
| Qualification record sha256 | `6edabe9d...2eff` | `6edabe9dd370041d5cf51391446ade8eddb81500ece9ea1dd07a344a1bc62eff` (rewritten by the qualifier on frozen evidence) | yes |
| Core archive, Release | `2b36524b...8a75` | `34eeda1e...` for my fresh build; the single object member `dreamblast.c.o` has the same SHA-256 (`f19fab36...`) in both archives | member identical |

The archive file digest differs between a frozen and a fresh build directory because of the BSD archive index timestamp, which the earlier lanes document
as `identical-except-BSD-symbol-index-timestamp`; I compared the object member instead and it is byte-identical. This is why the source manifest digest and the build identity,
not the archive file hash, are the reproducible identity.

### Required Artifacts

| Artifact | Expected | Status | Details |
|----------|----------|--------|---------|
| `tests/fixtures/sh4/compiled_paced.c`, `compiled_paced.ld` | Original guest and pinned layout | ✓ VERIFIED | Read; rebuild reproduces the admitted image |
| `tests/fixtures/sh4/paced_literals.json` | Manual-cited literals, probe record, red run, independence limit | ✓ VERIFIED | Two encodings with table and page citations, a second source, `red_run` equal to my reproduction, independence limit stated |
| `tests/test_paced_state.c` | Four groups with counted checks | ✓ VERIFIED | `GROUP literals/neighbours/diagnostic/slot pass checks=753/822/139/93` equal the ledger |
| `src/dreamblast.c` (12 inserted lines) | Two scene-gated decodes | ✓ VERIFIED | Diff read; sweep and mutants above |
| `tools/paced_guest.py`, `tests/fixtures/sh4/compiled_paced.json` | Recipe and admission record with a labelled measured trace | ✓ VERIFIED | `admit` and `verify-positive` pass |
| `tests/consumer/paced.c`, `tests/consumer/CMakeLists.txt`, `tests/test_package.py` | Independent installed and relocated oracle | ✓ VERIFIED | JOURNEY lines once each |
| `tools/macos/paced/*`, `tools/check_paced_host.py` | Native lane from the unmodified shared host source | ✓ VERIFIED | Fresh background positive and controls pass; no activation or `makeKey` call exists outside the own-window path |
| `tools/qualify_paced.py` | Exact-artifact qualifier | ✓ VERIFIED | Fresh and frozen runs pass |
| `tools/verification.py`, `tools/check.py`, `CMakeLists.txt` | Tier, ledger, cap, wiring | ✓ VERIFIED | Mutation evidence below |
| `tests/required-suites.json`, `tests/required-controls.json`, `tests/test_scene_qualification.py` | Inventory (42/32/10) and ledger (42) | ✓ VERIFIED | Fresh runs |
| `tests/test_tier_contract.py`, `test_harness.py`, `test_evidence_contract.py`, `test_paced_metadata.py`, `test_paced_host.py` | Contract suites | ✓ VERIFIED | All pass in four fresh runs; stress below |
| `docs/verification.md`, `docs/compiled-guest.md`, `README.md` | QUAL-03 text | ✓ VERIFIED | Read; two small wording notes under Info |

**Artifacts:** 12/12 verified.

### Key Link Verification

| From | To | Via | Status | Details |
|------|----|-----|--------|---------|
| `tests/test_package.py` | `tests/consumer/paced.c` | installed then relocated prefix, optional third manifest pair | ✓ WIRED | JOURNEY lines once each; `--paced-manifest` only in the full tier |
| `tools/paced_guest.py` | `tools/compiled_artifact.py` | read-only import of shared helpers | ✓ WIRED | Hash-pinned file unchanged against `f7c0729` |
| `tools/check.py` | `tools/paced_guest.py` | `admit` before and after the CTest run; `validate_report` on the positives | ✓ WIRED | `paced_guest` block with manifest, image and controls digests in all full `check.json` |
| `tools/check.py` | `tests/required-controls.json` | `validate_controls` over JUnit `system-out`, per tier | ✓ WIRED | Mutant C1 (skip the call) killed by `harness_contract` |
| `CMakeLists.txt` | `tools/check.py` | `CTestCustom.cmake` raising the output cap, refused if missing | ✓ WIRED | Real portable check with the cap removed: `FAIL: controls: control evidence would be truncated` |
| `tools/qualify_paced.py` | `tools/check_paced_host.py` | read-only import of the native validators | ✓ WIRED | Mutants H6, H7 and Q9 killed |
| `tools/macos/paced/CMakeLists.txt` | `tools/macos/SceneHost.m` | compiled unchanged with the admitted descriptor | ✓ WIRED | Fresh native build; bundled image digest rechecked by the driver; `tools/macos` (non-paced) byte-identical to `f7c0729` |
| `tests/test_paced_metadata.py` | `src/dreamblast.c` | exact-once textual mutants of a temporary Core copy | ✓ WIRED | `killed=25/25 self-controls=4/4` in both configurations |
| `.github/workflows/check.yml` | `tools/check.py` | portable flag in the fast job | ✓ WIRED | One-line change; checked by `tier_contract` |

**Wiring:** 9/9 verified.

### Data-Flow Trace (Level 4)

Guest word to Core to mailbox and framebuffer to checker. The consumer builds its expected frame from its own literals and the controller word it submitted, and its
reason strings come from what it observed: three SDK controls and three native controls return six distinct observed reasons from one code path, which shows the
checkers are driven by observed data. In the native lane a flipped expectation reports `WRONG_EXPECTED_PIXEL` only when the true expectation matches and the flipped one does not.
The qualifier recomputes `artifact_hashes` from the live build directory and compares them with the check, so the binding is to the artifacts as they are now.

### Behavioral Spot-Checks and Fresh Executed Evidence

All runs were in fresh gitignored build directories or in scratch directories outside the repository. The working tree was not modified by them (`git status` shows only the
two pre-existing `.planning/config.json` and `.planning/state.json` changes).

| Behavior | Command | Result | Status |
|----------|---------|--------|--------|
| Release check | `DREAMBLAST_BUILD_DIR=build-verify14 sh scripts/check.sh` (background, serial) | exit 0, 42 of 42, tier full, run `b9efc683...`, 27.86 s (tests 24.38 s), load 7.4 8.3 9.0 | ✓ PASS |
| Sanitizer check | `DREAMBLAST_BUILD_DIR=build-verify14-san sh scripts/check.sh -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang -DDREAMBLAST_SANITIZERS=ON` (serial after Release) | exit 0, 42 of 42, tier full, run `927552bc...`, 39.43 s (tests 36.49 s); cache shows `Debug`, `/usr/bin/clang`, `DREAMBLAST_SANITIZERS=ON`, flags `-fsanitize=address,undefined -fno-sanitize-recover=undefined` | ✓ PASS |
| Fresh-clone portable check | clone of HEAD, no `build-*` directory, `DREAMBLAST_BUILD_DIR=build-verify14-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` | exit 0, 32 of 32, tier portable, run `c7a99643...`, 27.93 s, ledger 31, no guest evidence keys | ✓ PASS |
| Release check again, last | same command as the first | exit 0, 42 of 42, run `6d8047f6...`, 29.45 s; run last so the retained consumer records carry the Release identity; `paced_guest.py verify-positive --identity-file build-verify14/identity-Release.txt` then passes | ✓ PASS |
| Installed and relocated paced journey | JUnit of `installed_consumer`, both configs | `JOURNEY paced installed` and `JOURNEY paced relocated` once each | ✓ PASS |
| Paced SDK controls | JUnit of `paced_guest_contract`, both configs | six exact `CONTROL` lines, `controls=6/6` | ✓ PASS |
| Native background positive | `check_paced_host.py verify-positive --build-dir build-verify14 ...` (background mode only) | `PASS: paced native positive mode=background ticks=19 draws=40 responder=3 resets=1 own-window=unavailable`, 2.9 s | ✓ PASS |
| Native background controls | `check_paced_host.py verify-controls ...` | three distinct reasons, `controls 3/3`, 3.1 s | ✓ PASS |
| Own-window default | `check_paced_host.py verify-own-window ...` | `UNAVAILABLE ... reason=not-authorised (nothing was launched)`, exit 77 | ✓ PASS |
| Qualifier, fresh | `qualify_paced.py --release build-verify14 --sanitizer build-verify14-san` | `PASS ... own-window=unavailable`; four claims, nine unqualified, own-window unavailable | ✓ PASS |
| Qualifier, frozen | `qualify_paced.py --release build-p14 --sanitizer build-p14-san` after restoring the frozen native records | record sha256 identical to the recorded `6edabe9d...` | ✓ PASS |
| Exhaustive opcode sweep | scratch C program, all 65,536 opcodes, 3 register seeds, scene and diagnostic profiles, `48dc07f` Core against HEAD Core (786,432 lines) | 1,536 differing lines, all scene profile: 256 `0xC9xx` and 256 `0x4nmD` opcodes, 0 other, 0 in diagnostic; all 1,536 match a reference model (zero-extended AND with T, other registers and pc+2 as specified; SHLD left for a non-negative control, right by 32 minus the amount for a negative one, amount 0 with a negative control gives 0; 256 positive, 512 negative controls, 16 of them with amount 0) | ✓ PASS |
| Carry-forward mutant | stale-anchor Core against the `48dc07f` and HEAD timer suites | old suite passes (`checks=24`), HEAD suite fails (`row=b6_after_a`) | ✓ PASS |
| Red run reproduction | `8a42d80` suite against `6be3c08^` Core | exit 1, exact recorded line | ✓ PASS |
| Guest rebuild | pinned `sh-elf-gcc` with manifest flags, pinned linker script | 1,552 bytes, digest equal to admitted image | ✓ PASS |
| Flake stress | `tests/test_paced_host.py` standalone | see "Flaky control" | ✓ PASS |
| Debt markers, disabled tests | scan of every added non-planning line | none | ✓ PASS |

**Process note.** I ran the Release and the sanitizer checks serially, as the carried-forward concern requires. The canonical checks overwrite the retained
`build-phase14/consumer-*.json`, `paced-controls.json` and `paced-positive.json` checkpoint, so these files now describe my last Release run
(`6d8047f6...`, the same Release Core identity as the frozen run). The frozen evidence is not affected: the digests above come from the per-configuration copies inside `build-p14` and
`build-p14-san`, which I did not touch. Re-running the native driver prunes superseded run directories, so I copied `build-phase14/native` and
`qualification.json` to scratch before my native runs and restored them afterwards; the restored files are byte-identical to the originals (the restored qualification record
hashes to the recorded value).

### Mutation Evidence

All mutants were applied to copies in scratch, outside the repository. The reviewer's harness scripts are not committed, so I could not replay them verbatim.
I wrote my own sets of the same classes (the reviewer's named survivors are covered by equivalent edits) and added mutants of my own.

| Area | Mutants (valid) | Killed | Survived |
|------|-----------------|--------|----------|
| Core decode vs the committed `paced_state` (operation, immediate width, direction, count mask, sign test, scene gate, decode masks, clobbers of general registers, T, SR, SSR, SPC, VBR, retired, pending branch) | 48 | 44 | 4 (W-3) |
| `tools/verification.py` tier, ledger, output cap (`tier_contract`, `evidence_contract`) | 19 | 18 | 1 (V3, equivalent: the count clause is implied by the disjointness and union checks) |
| `tools/check.py` wiring (`harness_contract`) | 5 | 5 | 0 |
| `tools/qualify_paced.py` (`paced_host_driver_contract`) | 12 | 12 | 0 |
| `tools/check_paced_host.py` native validators and own-window status | 7 | 4 | 3 (H2, H3, H4: W-2) |
| Native run pruning | 4 | 4 | 0 |
| `CMakeLists.txt` tier and output cap | 4 | 3 (K4 by the real check) | 1 (K3: W-2) |
| Ledger file content | 3 | 1 | 2 (L1, L2: W-1) |

## Warnings

### W-1: The control ledger's own content is not pinned; deleting entries passes every suite

**Evidence.** In a scratch copy I removed `timer_state ... CONTROL blocked ...` (L1) and `paced_guest_contract ... installed-no-tick ...` (L2) from `tests/required-controls.json`:
all six portable suites that read it, including `evidence_contract`, `harness_contract`, `tier_contract` and `scene_qualification_contract`, still passed. A canonical check would
also pass, because the check requires only the entries that are listed, and records the ledger digest and entry count in `check.json` without comparing them with a pinned value.
Narrowing an entry's tiers is caught (L3 was killed by `harness_contract`).
**Impact.** The controls themselves are still enforced: `timer_state` asserts its eight `CONTROL` lines itself, and `check.py` requires the paced no-tick case by name. The current ledger
is complete and held in both configurations, so SC3 is met today. What is missing is regression protection for the list itself, the equivalent of the hard-coded sets that
pin `tests/required-suites.json`.
**Suggested fix (small).** Pin the entry count or the (suite, line) set in `tests/test_evidence_contract.py` or in `tests/test_scene_qualification.py` in the same style as the inventory.

### W-2: Three native-record rules and one portable-tier registration rule are not isolated by a committed control

**Evidence.** Single removals of `window_key is not False` (H2), `application_active is not False` (H3) and the background `own_window == unavailable/not-authorised` rule (H4) in
`tools/check_paced_host.py:validate_report` each survive every portable suite: the driver contract flips `window_key` and `application_active` together, and no control sets only one.
Making the `installed_consumer` manifest arguments unconditional in `CMakeLists.txt` (K3) survives `tier_contract`, which compares registered names and not arguments; only a run in a fresh checkout
without the retained guest directories would fail.
**Impact.** The rules are present and correct in the code I read, and the fresh native record shows `window_key` false and `application_active` false, so PACE-02 is met. This is the same class as the review's WR-04.
For K3 the fresh-clone portable check I ran is the guard, but it is a process step and not a retained suite.
**Suggested fix (small).** One control per field in `tests/test_paced_host.py`; one argument assertion for `installed_consumer` in `tests/test_tier_contract.py`.

### W-3: Hidden state around the two decodes is only partly observed (same class as the fixed WR-01)

**Evidence.** After the WR-01 fix the suite reads back R0 to R15, T, pc, SR, VBR, SSR and SPC. Three single-edit clobbers of unobserved state survive `paced_state`: SGR, INTEVT and
TMU `STR0` modified inside the AND arm. A fourth, `machine->vbr = 0U`, survives because VBR is already 0 in those rows (a state-equivalent mutant; `vbr ^= 1U` is killed).
**Impact.** None of these is plausible for a decode that only touches R0 or Rn, and the instruction semantics literal names registers and T, which are all observed. It is residual mutation sensitivity, not a defect.

### W-4: A required suite was flaky before the last fix; it is not flaky now (cause named)

**Suite and control.** `paced_host_driver_contract` (`tests/test_paced_host.py`), control "a timed-out descendant that ignores SIGTERM is killed".
**Cause.** Before commit `12f30f0` the control decided "descendant killed" by reading a heartbeat file the descendant rewrote every 30 ms and demanding a non-empty, unchanged value; under load
the file could still be empty or not yet written when the group was killed. The category was already correct (`TIMEOUT`), so the failure text was
`timed-out descendant survived or the timeout was not named: TIMEOUT`.
**Evidence I gathered.** The pre-fix test file (`12f30f0^`) failed 1 of 112 runs (14 parallel workers, load about 19) with exactly that message, so I reproduced the flake and its cause. The fixed test passed all
430 runs: 70 serial, 120 in 10 parallel workers, 112 in 14 parallel workers and 128 in 16 parallel workers plus 10 niced CPU burners (load average 12 to 19). 0 failures.
**Residual risk (not observed).** The fixed control still needs the leader process to start, spawn the descendant and write its pid within the 1.5 s run timeout; on a far slower or more loaded host the control would fail with
"the descendant pid was never recorded" (a spurious failure, not a leak). I saw it in none of 430 runs. Treat as Info unless it appears in CI.

### W-5: Public documentation does not say the earlier native lanes were not re-run on the v0.4 Core

**Evidence.** The own-window bullet of the Phase 14 section says only that own-window delivery is unavailable. The 216-byte and 484-byte native lanes and `tools/qualify_compiled.py` were not
re-run on the Phase 12 to 14 Core (the owner answered "background only"); their retained records are stale against it. This is written in the planning SUMMARYs and in
untracked scratch (`build-phase14/old-lanes.json`), but the public "Compiled milestone qualification" section still shows the v0.3 qualification commands without a sentence that they were not run for v0.4.
**Impact.** Nothing in the public text claims they pass on the current Core, and I did not claim it either; the gap is an omission that the milestone audit and closeout should close, together with the owner item
("decide whether either needs a separately authorised bounded foreground run before the tag").

### W-6: Native and qualification records live only in ignored scratch and are pruned by the next native run

**Evidence.** `qualification.json` cites `build-phase14/native/runs/<id>/record.json`; `prune_runs` removes superseded run directories older than 600 s on any later `verify-*` call (I protected the frozen
records by copying them first and restoring them after my runs).
**Impact.** The "local archive tied to the exact tested artifact" step must copy `build-phase14/native/runs/60f737e2b1c241e39d107b9dd52571a1/`, `.../913321fa3c7845468e4c8f07319e452b/`,
`build-phase14/qualification.json` and the two `check.json` and JUnit files before any further native invocation, or the cited records will be gone. This is a lifecycle hand-off, not a Phase 14 defect.

## Code Review Closure

`14-REVIEW.md` (status `issues_found`): 0 Critical, 7 Warning, 12 Info. `14-REVIEW-FIX.md` (status `all_fixed`, 10 of 10 in scope fixed, plus eight more trivial items).

| Finding | Verdict by this verification |
|---------|------------------------------|
| WR-01 AND and SHLD tests never observe R4 to R15 or system registers | Fixed and re-proved: readback of R0 to R15, T, pc, SR, VBR, SSR, SPC. My clobber mutants of R4, R7, R9, R14, R15, Rm, T, SR, SSR, SPC, VBR (non-zero), retired and pending branch are all killed; three exotic hidden-state clobbers remain (W-3) |
| WR-02 the printed check counts are never compared | Fixed: five `paced_state` lines in the ledger; deleting the T-unchanged assertion changes `GROUP literals pass checks=753`, which the check would refuse (demonstrated) |
| WR-03 native wrong-pixel control passes for any draw failure | Fixed in source (`drawTrueOK && !drawOK`, else `UNEXPECTED_CONTROL_RESULT`); fresh native controls pass with the three distinct reasons. Not mutant-tested by me (macOS rebuild) |
| WR-04 seventeen qualifier refusal paths have no control | Fixed: 34 qualifier controls; 12 of my qualifier mutants including the reviewer's named classes (outcome, configuration, identity, run id, executed list, artifacts, block binding, evidence-copy digest, `own_window()`, `discard_stale`) all killed |
| WR-05 `check.py` evidence wiring has no committed test | Fixed: `harness_contract` drives `main` for both tiers; my five wiring mutants killed |
| WR-06 `validate_tier_evidence` does not require paced evidence | Fixed: `paced_guest` in `GUEST_EVIDENCE_KEYS`; mutants for portable-with-guest, full-without-guest and the executed-set comparison killed |
| WR-07 ledger exact whole-line rule and three validator rules | Fixed: 16 ledger controls; mutants for substring match, at-least-once, truncation, empty output, both caps, local-suite tier, unknown suite, duplicate, absent suite, tiers include full all killed |
| IN-03, IN-04, IN-05, IN-06, IN-08, IN-09, IN-10, IN-11, IN-12 | Fixed (pruning mutants R1 to R4 killed; docs read) |
| IN-01 (ledger covers 12 of 42 suites), IN-02 (name-based `discard_stale`), IN-07 (`reachable_words` ignores BRAF) | Open Info by the fixer's stated scope; wording of the ledger sentence changed. Not blocking |

**Open Critical: 0. Open review Warning: 0.** The fixes edited tests, tools, the README and docs; the Core and the header were not edited after `6be3c08`.

## Requirements Coverage

| Requirement | Source Plan | Description | Status | Evidence |
|-------------|-------------|-------------|--------|----------|
| PACE-01 | 14-02 | Original compiled-C guest whose scene advances only through timer handlers, independent expectations through installed and relocated consumers | ✓ SATISFIED | R1, P4, P5, P8 |
| PACE-02 | 14-03, 14-04 | Installed native host with automated input, drawing and reset evidence; unavailable OS observations never counted | ✓ SATISFIED | R2, P9, P10; own-window unavailable (not authorised) |
| QUAL-01 | 14-01, 14-02, 14-03, 14-04 | Canonical check runs new positives and Phase 12 to 14 negative controls in Release and sanitizer with exact-artifact identity; empty or skipped evidence cannot pass | ✓ SATISFIED | R3, P2, P11 (W-1 residual) |
| QUAL-02 | 14-01 | Portable tier and local-toolchain tier, tested hosted-job prerequisites, full gate keeps every suite | ✓ SATISFIED | R4, P1, P2 |
| QUAL-03 | 14-04 | Docs state the oracle independence limit, synthetic time model and unqualified claims | ✓ SATISFIED | R4, P12 |
| QUAL-04 | 14-04 | Independent review, phase verification, integration audit and local archive/cleanup preserve the exact artifact; measured costs without unmeasured claims | INPUTS VERIFIED; lifecycle steps pending | R5, digests table, Core size both ways, costs; audit, archive/cleanup and tag pending |

IDs declared across the plans: 14-01 `[QUAL-02, QUAL-01]`, 14-02 `[PACE-01, QUAL-01]`, 14-03 `[PACE-02, QUAL-01]`, 14-04 `[QUAL-01, QUAL-03, QUAL-04, PACE-02]`; union PACE-01, PACE-02, QUAL-01 to QUAL-04.
REQUIREMENTS.md maps exactly those six to Phase 14 (QUAL-04 `Pending`, correctly). **No orphaned requirement; coverage 6/6 accounted for, 5 satisfied, 1 with inputs verified.**

Decision coverage gate (`check.decision-coverage-verify`): 14 of 14 CONTEXT decisions honored, not blocking.

### Test Quality Audit

| Test | Linked Req | Skipped | Circular | Assertion level | Verdict |
|------|-----------|---------|----------|-----------------|---------|
| `paced_state` | PACE-01 | 0 | Literals are manual-cited and committed before the Core edit, red run reproduced; expectations are author-derived (declared) | Value, register-file and system-register readback, counted | Sound; 44 of 48 Core mutants killed, three hidden-state survivors (W-3) |
| `tests/consumer/paced.c` | PACE-01 | 0 | No: tile model and literals are in the consumer, not read from the guest or fixture | Value, every pixel of every compared frame, source-revision ordering | Sound; proves the one stepped period, other periods by frame comparison at completed ticks |
| `paced_mutation_lane`, `paced_provenance`, `paced_encoding_crosscheck` | PACE-01, QUAL-01 | 0 | No (third-party assembler for the cross-check) | Mutation 25 of 25, 14 controls, 62 words | Sound |
| `tier_contract`, `harness_contract`, `evidence_contract` | QUAL-01, QUAL-02, QUAL-03 | 0 | No | Counted controls (12, wiring, 16 plus 3) | Sound; K3 and the ledger-content gap are W-2 and W-1 |
| `paced_host_driver_contract` | PACE-02, QUAL-01 | 0 | No | 41 driver and 34 qualifier controls | Sound; three isolation gaps (W-2); flake fixed (W-4) |

Disabled tests on requirements: 0. Circular patterns: 0 beyond the declared author-derived limit. Insufficient assertions: none that fail a requirement.

### Anti-Patterns Found

None blocking. No `TBD`, `FIXME`, `XXX`, `TODO`, `HACK`, `PLACEHOLDER` or "coming soon" in any added non-planning line and no skipped or disabled test. The one `bsr` pattern in the guest listing is a literal-pool word, not
executed code (the recipe's reachable-word scan excludes it). Identifier-free public artifacts: pass (gate and my own scan).

### Probe Execution

No shell probes (`scripts/*/tests/probe-*.sh`) exist or are declared by the plans. The Core probe of the final image is recorded in `paced_literals.json` (`executed_words` 99, `distinct_words` 77, two undecoded encodings) and its red run reproduces. Step 7c: not applicable.

### Human Verification Required

None required for the phase goal. This matches AUTONOMY.md's zero routine manual UAT. Two owner decisions are carried to milestone closeout and are not verification gaps:

1. Confirm that the Core bound means inserted lines (323 of 1,200) and not total lines (1,317).
2. Decide whether own-window key delivery and the 216-byte and 484-byte native lanes on the v0.4 Core need a separately authorised bounded foreground run before the tag (the owner's recorded answer is "background only", which keeps them unavailable).

## Informational Items

- `docs/compiled-guest.md` calls the paced guest "A second original freestanding C17 guest" while the README (correctly) says third and the interactive guest is already "second" there.
- The native positive run orders a visible, non-key window into existence for about one second (`window_visible` true) without activating the application; this is the background mode as designed and is not an own-window claim.
- The "only inside the handler" source-revision proof covers one stepped period (documented); other periods are checked by frame comparison at completed ticks.
- Bookkeeping not done by this verification: `ROADMAP.md` shows Phase 14 "In Progress" and the phase checkbox open, `STATE.md` still says "Next Actor: Orchestrator: execute plan 14-04", `14-VALIDATION.md` is `status: draft`, `nyquist_compliant: false`. `REQUIREMENTS.md` already marks QUAL-04 pending. `main` is protected by the commit guard, so the orchestrator must fast-forward it from this branch after the lifecycle steps.
- The delivery-wait record (746 s, plan 14-04, authoring included) predates the review-fix round and this verification; the check costs were re-measured after the fixes, the delivery-wait was not. The lifecycle wait for the audit and archive is unmeasured so far.
- `.planning/config.json` and `.planning/state.json` carry pre-existing uncommitted changes that this verification did not touch.
- My fresh build directories `build-verify14`, `build-verify14-san` (gitignored) and scratch files remain; they hold no source of truth.

## Limits of This Verification (labelled NOT VERIFIED)

- **NOT VERIFIED: manual wording and page numbers.** No copy of the SH7750 manual (R01UH0456EJ0702) or of the second-reader document is in the repository and I did not fetch them. I checked the two instructions' semantics against my own knowledge of the SH-4 definitions (zero-extended AND immediate; SHLD amount, direction and the zero-amount rule) and by the exhaustive reference-model comparison, but not the cited table and page numbers. The oracle is author-derived from one manual: the recorded independence limit.
- **NOT VERIFIED: Linux, gcc and the hosted workflow.** The portable tier ran only on macOS arm64 (AppleClang, CMake 4.4.3, Python 3.14). The workflow has never run (no remote).
- **NOT VERIFIED: own-window key delivery, the old 216-byte and 484-byte native lanes, physical pixels, audibility, window capture.** Not run by decision; not claimed.
- **NOT VERIFIED: hardware timing, SH7091 equivalence, KOS, retail software, FPU, Holly/ASIC/VBlank.** The phase claims none and neither do I.
- **Mutant coverage is sampled.** 103 verifier mutants in total (48 Core, 54 tool, CMake, ledger and pruning mutants, and the carry-forward mutant) show sensitivity on the claims above; they do not prove every behaviour is pinned (W-1 to W-3 are the measured exceptions).
- **Reviewer's mutant scripts were not replayed verbatim** (not committed); equivalent classes were re-created.
- **Measured costs are indicative.** The host was shared and loaded (load average 6 to 19 during my runs); nothing inside roughly 20 percent is a claim.

## Gaps Summary

**No gaps found.** All five ROADMAP success criteria and all plan-level truths are verified by fresh executed evidence: two fresh full-tier canonical checks (Release 42 of 42 and sanitizer 42 of 42, run serially), a fresh-clone portable check (32 of 32), a final Release check, fresh native background positive and control runs
(window not key, application not active, 0 queued events, own-window unavailable and not counted), the installed and relocated paced journey lines, six SDK and three native controls with distinct reasons,
a qualifier that reproduces the frozen record byte for byte, an exhaustive 65,536-opcode sweep showing exactly the two intended scene-gated decodes and nothing else, the carry-forward mutant killed only by the new row,
commit ordering and the red run reproduced, every pinned file byte-identical against `f7c0729`, API revision 5, the Core bound under both readings (323 of 1,200 inserted; 1,317 total, which exceeds 1,200 under the total-lines reading and awaits owner confirmation),
and a code review whose seven warnings are resolved and re-proved by mutants. Six Warnings remain (ledger content unpinned, four validator and registration rules not isolated, hidden-state clobbers, a flake that I reproduced before its fix and could not reproduce after it,
a missing public sentence about the older native lanes, and the scratch-only native records that the archive must copy). None blocks a success criterion. QUAL-04 is reported as inputs verified; the milestone audit, local archive and cleanup and the local v0.4 tag are the pending lifecycle steps.

---

_Verified: 2026-11-25T15:25:00Z_
_Verifier: Claude (gsd-verifier)_
