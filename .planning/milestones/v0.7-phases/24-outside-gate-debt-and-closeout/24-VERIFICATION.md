---
phase: 24-outside-gate-debt-and-closeout
verified: 2026-12-05T00:00:00Z
status: passed
score: 5/5 must-haves verified (criterion 4 verified by the letter of the roadmap; owner accepted it on 2026-12-05)
covered_files:
  - .planning/phases/24-outside-gate-debt-and-closeout/24-01-PLAN.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-01-SUMMARY.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-02-PLAN.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-02-SUMMARY.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-03-PLAN.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-03-SUMMARY.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-04-PLAN.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-04-SUMMARY.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-05-PLAN.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-05-SUMMARY.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-06-PLAN.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-06-SUMMARY.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-07-PLAN.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-07-SUMMARY.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-08-PLAN.md
  - .planning/phases/24-outside-gate-debt-and-closeout/24-08-SUMMARY.md
  - README.md
  - docs/verification.md
  - src/db_cpu.c
  - src/db_internal.h
  - src/dreamblast.c
  - tests/test_outside_video.py
  - tools/outside_video.py
covered_digest: "v4:sha256:61fcef727158fd26afbde7dbb1282c01d8de83936109525b3791ec9030fe6b23"
behavior_unverified: 0
human_verification:
  - test: "Decide whether Linux run 2 (51 of 52, holly_mutation_lane timed out at 60 s under amd64 translation) satisfies QUAL-19"
    expected: "Owner accepts the deferred row LINUX2-holly_mutation_lane, or authorises a measured per-test bound change (CMake edit, new FINAL REF, full rerun)"
    why_human: "Whether an executed-but-failed run counts as 'covered' is a scope judgement, not a code fact"
  - test: "Decide on the 1.8 percent (3.189 s) sanitizer tests-stage margin on the 180 s bound"
    expected: "Owner accepts, or authorises a measured bound change (new FINAL REF, full rerun)"
    why_human: "Attempt 1 at the same ref failed on this bound; the pass is thin and load dependent"
---

# Phase 24: Outside Gate, Debt and Closeout Verification Report

**Phase Goal:** run the public-domain `video.s` if it can be, report the Core bound, check tiers and carried debt, and leave a final qualification to inspect.
**Status:** human_needed. No blocker found; two owner decisions remain. QUAL-20 is not marked here (the orchestrator marks it after the integration audit).
**Re-verification:** No, initial.

## Success criteria

| # | Criterion | Status | Evidence checked in the repository |
|---|---|---|---|
| 1 | OUT-01: real `video.s` under the video profile, declared stand-in font, cable and PREF rules, independent model | VERIFIED | `24-OUTSIDE-GATE.md`: pins, red run (`unsupported-opcode` at the first program-only form) before any Core edit, one red-first Core commit 618f5d4 (+47), judged run `PASS: outside_video_run ... vram=27c12cd447c7 reset=equal controls=2/2`, 13 of 13 mutants killed. I re-ran `tests/test_outside_video.py`: `PASS: outside_video_model groups=6 controls=6/6 rejected`. Rights: `git ls-files` has no font, binary, image or `video.s`; README and docs say the font is an original stand-in and not the Sega ROM font; the source is pinned by URL and hash only. Claim wording in docs says declared rules, an author-derived model, and not hardware, not VGA or BIOS fidelity. |
| 2 | Line report against 3,500 stop and 90 percent warning; API revision | VERIFIED | `python3 -I tests/test_core_bound.py` gives `PASS: core_bound lines=3003 stop=3500 warn=3150`. `git ls-files src include \| xargs wc -l` totals 3003 (176, 1400, 210, 103, 215, 899). `DB_API_REVISION` is 7 in the header; `git diff 0eae4d0 -- include` is empty (revision 7 is the Phase 23 additive change, no revision 8). `24-LINE-RECORD.md` stages p24-gate, p24-freeze and p24-final are WITHIN, with a live re-validation at FINAL REF. Core touched in this phase only by 618f5d4 (3 files, +55/-8). |
| 3 | Tiers and measured costs in public docs match the records | VERIFIED | `tests/test_tier_contract.py`: `PASS: tier_contract portable=52 local_toolchain=21 controls=31/31 rejected configure=portable:52 full:73`. `test_evidence_contract.py --group public`: pass, 4 controls. `docs/verification.md` "Check costs" carries 84.632, 165.710, 283.374 and 102.258, which appear in `24-COST-RECORD.md`; the guide marks them as measured on an earlier tree, and the exact-artifact figures (99.256 s Release, 287.856 s sanitizer) are in `24-QUAL-RECORD.md` and `24-CLOSURE.md`. Stage order configure, build, inventory, tests-portable, tests-local, evidence is shown in the reports. The delivery wait is recorded as not measured. |
| 4 | Debt triage with owners and reasons; Linux portable run at the final ref | VERIFIED by the letter, owner acceptance requested | `24-DISPOSITION.md`: 15 rows, every row has one disposition (1 fixed, 9 accepted with reason, 5 deferred with an owner and a trigger); P19-IN-04 stays deferred, as the hard gate requires. Linux run 1 was UNAVAILABLE (container_timeout, host load), run 2 at 13f2315 EXECUTED: 52 suites, 51 passed, `holly_mutation_lane` timed out at 60.038 s against a 60 s CTest bound (14.486 s native in three other runs). The failure is classified (platform difference under amd64 translation, inferred not isolated) and dispositioned (`LINUX2-holly_mutation_lane`, deferred). **My judgement:** the criterion text says "covered or recorded unavailable (a missing run keeps QUAL-19 open)". The run is not missing, and the one failure is classified and dispositioned, so the criterion is met by its wording and the requirement's mark is defensible. It is not a Linux pass. The portable tier on Linux did not fully pass at the final ref, the Holly mutation lane has never been shown to finish under translation without a bound, and the run was not retried. I would not call this "covered" in the sense of green, and I recommend the owner decide explicitly (see below) rather than treat QUAL-19 as closed by default. The public docs make no Linux pass claim: they say no Linux run is claimed for this state, and a Linux result "passing or not" is outside the statement. |
| 5 | Final exact-artifact qualification; review done; docs state what remains unqualified | VERIFIED (QUAL-20 itself left to the orchestrator) | FINAL REF 13f2315 is pinned. `git diff 13f2315 HEAD -- . ':!.planning'` is empty and `git status --porcelain` shows only `.planning/STATE.md` and `state.json`. `git diff 618f5d4 -- src include` is empty (Core frozen, 3,003 lines). The run table (`24-QUAL-RECORD.md`): clean clone portable 52/52 passed; Release full 52+21 passed; sanitizer attempt 1 FAILED at the 180 s bound (41 of 52) and was recorded, attempt 2 passed 52+21 with a 3.189 s margin; integer judge hash and float closure passed; video guest identity equal for installed and relocated (Release identity), sanitizer differs as expected; Linux 51/52; native paced lane ran last in the background, passed positive, 3 of 3 controls and qualification, own-window unavailable. Each run carries the product-only identity pair before and after, and evidence file hashes. Review: `24-REVIEW.md` (8 warnings, 6 info), `24-REVIEW-FIX.md` fixed 12 and declined 2 (both need Core edits) and includes a scoped re-review of the fix range. Public docs list the older native lanes, own-window key delivery, native arm64 Linux, hosted CI and LaunchServices as unqualified. I did not re-run Release, sanitizer, Linux or native lanes (instructed), so their results are taken from the records, with the cheap portable checks above re-run live. |

## Honest-claims audit

- `grep` for hardware-accurate, cycle-accurate, 59.94 and real frame rate in README.md and docs: only negations ("not cycle-accurate", "Any real frame rate" under not-claimed). The 59.94 and 60 Hz strings in the Holly literal fixture are the recorded accepted rows (negated or quoted source anchors), pinned by `test_holly_metadata.py`.
- No Linux pass is claimed. Closure explicitly says "does not mean the Linux portable tier passed 52 of 52".
- Closure and qualification records label measured, inferred and unknown items, and name both non-clean results (sanitizer attempt 1 and Linux run 2).

## Gaps

None blocking. No FAILED truth, no stub, no Core change after the freeze, no public-file change after FINAL REF.

## Items needing owner attention

1. **Deferred `holly_mutation_lane` Linux bound.** The lane needs more than 60 s under amd64 translation (inferred 4 to 8 times native). Accept the deferred row (trigger: a native amd64 runner) or authorise a measured per-test bound change, which means a CMake edit, a new FINAL REF and a full rerun. Until then QUAL-19 rests on "executed, classified, dispositioned", not on a green Linux tier.
2. **Sanitizer stage margin of 1.8 percent.** The 180 s tests-stage bound passed at 176.811 s on attempt 2 after waiting for a quiet host, and attempt 1 failed at the same ref. The earlier tree had about 8 percent. A future loaded run can fail this check. Accept, or authorise a measured bound change.
3. Minor, not blocking: the `src/db_internal.h` header comment on `alias_view` understates the pinned data-alias behaviour (declared in docs and tests; fix needs a Core edit, deferred to the project owner); `docs/verification.md` cost figures are explicitly historical and the exact-artifact figures live only in planning records; ROADMAP.md still shows Phase 24 plans unchecked and 0/TBD, and QUAL-20 is Pending (orchestrator steps).

## Owed to the orchestrator

Integration audit, QUAL-20 marking, refresh of the stale Phase 22 and 23 verification fingerprints, ROADMAP and STATE progress, local archive.

---

_Verified: 2026-12-05_
_Verifier: Claude (gsd-verifier)_

## Owner decisions (2026-12-05)

- Linux run 2: the owner accepted the deferred `holly_mutation_lane` translated-tier bound overrun (trigger: a native amd64 runner or a measured per-test bound change). QUAL-19 stays closed on the executed-and-dispositioned rule. No Linux pass is claimed.
- Sanitizer tests-stage margin (1.8 percent): the owner accepted it as recorded; the 180 s bound is unchanged.
