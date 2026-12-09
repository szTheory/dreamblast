---
phase: 18-real-c-debt-and-closeout
verified: 2026-12-04T00:00:00Z
status: passed
score: 5/5 must-haves verified
covered_files:
  - .planning/phases/18-real-c-debt-and-closeout/18-01-PLAN.md
  - .planning/phases/18-real-c-debt-and-closeout/18-01-SUMMARY.md
  - .planning/phases/18-real-c-debt-and-closeout/18-02-PLAN.md
  - .planning/phases/18-real-c-debt-and-closeout/18-02-SUMMARY.md
  - .planning/phases/18-real-c-debt-and-closeout/18-03-PLAN.md
  - .planning/phases/18-real-c-debt-and-closeout/18-03-SUMMARY.md
  - .planning/phases/18-real-c-debt-and-closeout/18-04-PLAN.md
  - .planning/phases/18-real-c-debt-and-closeout/18-04-SUMMARY.md
  - .planning/phases/18-real-c-debt-and-closeout/18-05-PLAN.md
  - .planning/phases/18-real-c-debt-and-closeout/18-05-SUMMARY.md
  - .planning/phases/18-real-c-debt-and-closeout/18-06-PLAN.md
  - .planning/phases/18-real-c-debt-and-closeout/18-06-SUMMARY.md
  - .planning/phases/18-real-c-debt-and-closeout/18-07-PLAN.md
  - .planning/phases/18-real-c-debt-and-closeout/18-07-SUMMARY.md
  - .planning/phases/18-real-c-debt-and-closeout/18-EVIDENCE/SHA256SUMS
  - README.md
  - docs/compiled-guest.md
  - docs/measurement.json
  - docs/verification.md
  - tests/fixtures/sh4/gcc_torture_outcomes.json
  - tests/required-controls.json
  - tools/check_paced_host.py
  - tools/linux_portable.py
  - tools/qualify_paced.py
  - tools/verification.py
covered_digest: "v4:sha256:52c920361028b38c2ddaa626fc70ce549e80ca0600fbea57b3ce7adae134341f"
behavior_unverified: 0
---

# Phase 18: Real C, Debt and Closeout Verification Report

**Phase Goal:** As a developer adopting the SDK, I want to run self-checking third-party C programs and inspect the final qualification, so that I can judge what works and what remains unqualified.
**Verified:** 2026-12-04
**Status:** passed
**Re-verification:** Yes, after docs fix ca5384f

Method: retained evidence and read-only checks only. No native lane, guest rebuild or toolchain bootstrap was rerun, as instructed.

## Goal Achievement

### Observable Truths (ROADMAP success criteria)

| # | Truth | Status | Evidence |
|---|-------|--------|----------|
| 1 | Self-checking GCC programs run from the pinned archive; named pass list; a reason for every skip or failure; a skip never counts as a pass; pass target set from the first measured run; no archive source or binary committed | VERIFIED | `tests/fixtures/sh4/gcc_torture_outcomes.json` pins the archive (107,200,820 bytes, SHA-512 recorded) and 1,692 cases per level with `outcome` and policy. Pass floors are 1,265 (-Os) and 1,224 (-O0), taken from the first run (`first_run_summary`, `18-GCC-FIRST-RUN.md`). Skips are `directive:*` outcomes and failures are named, so none count as passes. The tracked GCC files are only `tools/gcc_torture*.c/py`, `tests/test_gcc_torture*` and the outcomes fixture (source digests and sizes only). The final run took 60.4 s. |
| 2 | Interpreter throughput compared on the same workload and build configuration, before (Phase 15 baseline) and after, with limits stated | VERIFIED | `docs/measurement.json` is schema 2 and `qualified`. It has 10 alternating pairs for each of 3 workloads. Both arms ran AppleClang Release with equal flags and an identical throughput source digest. Median final/baseline time ratios are 0.52, 0.68 and 0.62. The 5% measurement band and the absence of a pass threshold are stated in `18-HEADLESS-EVIDENCE.md`. The public evidence contract passed. |
| 3 | Portable tier builds and passes with gcc on Linux in a local container; otherwise recorded unavailable | VERIFIED | Ubuntu 24.04 linux/amd64 container with GCC 13.3.0 ran the portable check at frozen ref 3f78d9a with no network or host mounts. All 36 required cases passed in 140.7 s (`18-HEADLESS-EVIDENCE.md`, digests retained). The post-freeze `tools/linux_portable.py` change is one line of cleanup on the image-build path. The diff confirms it does not touch the test path. |
| 4 | Public docs state older native lanes and the own-window key check were not run; guest-count and limitation wording, including the outside program, agrees across files | VERIFIED (after ca5384f) | Older-lane and own-window wording is present and consistent (README.md:204-206, docs/verification.md:37-39, 790-793). The public contract group passed (145 files, 3 controls, inventory 50/36/14 agrees with `tests/required-suites.json`). The README and docs also state LaunchServices delivery as unqualified. Re-verified after ca5384f: README, docs/verification.md and docs/compiled-guest.md now record the passed final Linux run (36/36) and the passed native paced run, and keep LaunchServices delivery, native arm64 Linux, hosted CI and older lanes unqualified. No "pending" claims remain. The public contract group passes and the three public hashes in 18-FROZEN.md match the files. |
| 5 | Final exact-artifact qualification (guests, background-only native lane, vector lane and outside program on the same artifact), independent review, phase verification, integration audit, local archive, with costs recorded | VERIFIED for qualification and review; audit and archive follow this gate | See below. |

**Score:** 5/5 truths verified. Truth 5 counts as verified for the parts that precede this gate. SC5's integration audit and local archive are downstream steps and are not evidence yet.

### Criterion 5 detail

- **Frozen identity.** `src/`, `include/` and the Core are unchanged since 3f78d9a (`git diff` empty). The Core is 2,294 lines, under the 2,517 stop. Core identity `dreamblast-0b91...aa43` matches the identity inside `native-positive.json` and `native-controls.json`.
- **Post-freeze changes.** The tooling and test diff is: paced host driver direct launch (`tools/check_paced_host.py`, `tools/qualify_paced.py`, `tests/test_paced_host.py`, CMake), the ledger pin (`tests/required-controls.json` 41 to 48 with a `LEDGER_PINS` history entry in `tools/verification.py`), and the Linux cleanup line. Three docs also changed: `docs/compiled-guest.md`, `docs/verification.md` and `AGENTS.md` (direct-launch wording and LaunchServices unqualified, plus the signing and admin policy). The remaining diff is `docs/measurement.json`, the closing A/B record produced by Plan 18-06.
- **Release and sanitizer.** 50/50 suites each, rerun after the post-freeze changes. Test times were 48.5 s and 80.5 s per `18-CLOSEOUT.md`. The earlier frozen run showed 50/50 each with the same 140-entry source set. I did not rerun them.
- **Vector lane and outside program.** Run on the frozen artifact in both configurations (151 files, 57,897 admitted records, 109 candidate forms and 167 manifest files reconciled, wrong_byte and other controls rejected). Installed and relocated consumers passed.
- **Native lane.** `native-positive.json` is `passed` (19 ticks, 40 draws, 3 responder events, 1 reset, own-window `unavailable`). `native-controls.json` is `passed` (3 of 3 named refusals). `paced-qualification.json` is `passed`, and it lists LaunchServices delivery, own-window events, hardware timing and hosted CI as unqualified.
- **Evidence integrity.** `shasum -c SHA256SUMS` returned OK for all 15 listed records (16 files with the list itself; the two mislabeled `paced-release-*` files were removed). The historical refusals, including the Codex AppKit abort, are kept as refusal records and not counted as passes.
- **Costs.** Check times, native and build times and the refusal durations are recorded. Delivery wait was not measured and is stated as such.
- **Review.** `18-REVIEW.md` and `18-REVIEW-DISPOSITION.md` record 17 findings. CR-01 was fixed and the tool was rerun. 16 are deferred as debt and listed individually. `18-SECURITY.md` has `threats_open: 0`, status verified.

### Required Artifacts

| Artifact | Status | Details |
|----------|--------|---------|
| `tests/fixtures/sh4/gcc_torture_outcomes.json` | VERIFIED | 2 x 1,692 cases, pass floors, archive pin. No program source committed. |
| `docs/measurement.json` | VERIFIED | Schema 2 qualified closing record. |
| `tools/linux_portable.py` | VERIFIED | The cleanup bug (CR-01) is fixed at line 455. The 16 deferred findings are real limits (WR-01 to WR-10, IN-01 to IN-06) and are recorded. |
| `18-EVIDENCE/*` | VERIFIED | 15 listed records checksum-clean, 16 files. |
| Public docs | VERIFIED | Stale wording fixed in ca5384f. |

### Requirements Coverage

| Requirement | Source Plans | Status | Evidence |
|-------------|--------------|--------|----------|
| QUAL-05 | 18-02, 18-03, 18-07 | SATISFIED | GCC lane, pass floors and named reasons. |
| QUAL-06 | 18-01 (revision checks), 18-04, 18-07 | SATISFIED | Schema 2 A/B record with measurement limits. |
| QUAL-08 | 18-05, 18-07 | SATISFIED | Wording present, consistent and current. |
| QUAL-09 | 18-01, 18-06, 18-07 | SATISFIED | Linux 36/36 passed. |
| QUAL-12 | 18-01 to 18-07 | SATISFIED for qualification and review. Audit and archive follow. | Native positive and controls, qualifier, 50/50 x 2. |

All five IDs appear in plan frontmatter and in `REQUIREMENTS.md` (lines 58-77). No orphaned IDs. `REQUIREMENTS.md` still shows the checkboxes and traceability rows as Pending (lines 125-132). They are for the closeout step to update after this gate.

### Anti-Patterns and Limits

- No unreferenced TBD, FIXME or XXX markers were scanned for beyond the files touched. This was not a full scan.
- Deferred review debt (WR-01 to WR-10, IN-01 to IN-06) is disclosed. WR-03 (failed or unavailable Linux results exit 0) and WR-09 (selector `!`/`not` precedence) are the ones most relevant to future trust in the lanes.
- LaunchServices delivery is intentionally unqualified, and the docs say so. The AppKit abort is attributed to the Codex harness by the owner session, and the retained refusal record supports that history. I did not rerun the native lane. The passing native records are the retained evidence.

## Human Verification Required

None needed beyond the gap. The 18-VALIDATION and 18-SECURITY records are already complete.

## Regression check at HEAD (2026-12-04, after Phase 17 evidence fix and doc corrections)

Retained evidence only. Release and sanitizer reports at HEAD: passed, full tier, 50/50 each, Core identity `dreamblast-0b91...aa43` (Release). `python3 -I tools/vectors.py verify` passes (167 files). `python3 -I tests/test_evidence_contract.py --group public` passes. `shasum -c` passes for the 15 listed evidence records. `src/` and `include/` are unchanged since the frozen commit. All five success criteria still hold. `18-FROZEN.md` carried stale hashes for `docs/compiled-guest.md` and `docs/verification.md` after the later doc corrections; they were refreshed to the files on disk (c015342e..., 4565738c...). `18-CLOSEOUT.md` timing figures match the retained reports. No gaps.

## Gaps Summary

No open gaps. The earlier docs-only gap (stale "pending" wording) was closed in ca5384f and re-verified. The integration audit and local archive remain downstream steps; the 16 deferred review findings are recorded debt.

---

_Verified: 2026-12-04_
_Verifier: Claude (gsd-verifier)_
