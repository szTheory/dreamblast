---
phase: 27-breadth-debt-and-exact-artifact-closeout
plan: "05"
recorded: 2026-12-10
---

# Phase 27 closure record

Written by plan 27-05. Every number below was read from a command run in this
plan or copied from a record named in the row. Agreement is with an
emulator-generated subset and an author-derived model, never hardware accuracy.
Measured, inferred and unknown items are labelled.

CLOSURE: QUALIFIED AT FINAL REF 459cc5a09756dd093b208a956a53eb6be67dd98b

Basis for that verdict: the three local runs (clean clone portable, Release
full, Clang sanitizer full) passed at FINAL REF with the product-only identity
pair and both freeze diffs holding before and after each run, and the Linux run
executed with its one failure being the already-deferred
`LINUX2-holly_mutation_lane` platform difference, recorded with its named reason
and the owner's deferred decision (project owner; trigger: a native amd64 runner
or a measured per-test bound change). No Linux pass is claimed: the Linux
portable tier passed 55 of 56 and `holly_mutation_lane` timed out at its 60 s
CTest bound under amd64 translation. The verdict means the exact artifact was
qualified by the run table with those results recorded, not that the Linux
portable tier passed 56 of 56. The two failed sanitizer attempts at the 180 s
bound are recorded in `27-QUAL-RECORD.md`, not hidden.

## Core and loader freeze

Core frozen at `6788b58b6701fc3583a2add92d53e703192ab667`: 3047 lines, stop
3500, warning 3150, API revision 8. Loader frozen at
`9918bb9741f3dc3b0ff64fcf753cd7fb83e2a9f9`: 333 lines, stop 350, warning 315,
DBELF API revision 1. `git diff --quiet 6788b58b6701fc3583a2add92d53e703192ab667..459cc5a -- src include`
and `git diff --quiet 9918bb9741f3dc3b0ff64fcf753cd7fb83e2a9f9..459cc5a -- loader`
both exit 0 at FINAL REF and after every run. The eight tracked per-file
SHA-256 values are in `27-QUAL-RECORD.md` and match `27-FREEZE.md`.

The review fix reopened the freeze and changed `loader/`; the refreshed
`27-FREEZE.md` is the authority. The pre-fix breadth record measured a
historical loader 314 total
(`PASS: loader_bound lines=314 stop=350 warn=315 core=3047 core_stop=3500`);
that historical pre-fix loader 314 value is superseded by the live loader 333.

| Stage | Line | Total | Limit |
|---|---|---|---|
| Core at FINAL REF | `PASS: loader_bound lines=333 stop=350 warn=315 core=3047 core_stop=3500` | 3047 | stop 3500, warning 3150 |
| Loader at FINAL REF | same line | 333 | stop 350, warning 315 |

## Inventory and loader derivations

The inventory is 78 = 56 + 22, re-derived from `tests/required-suites.json` and
asserted by `tier_contract` in RUN 2:
`PASS: tier_contract portable=56 local_toolchain=22 controls=31/31 rejected configure=portable:56 full:78`.

The five loader suites are the four portable ones (`elf_loader_state`,
`elf_loader_provenance`, `elf_loader_bound`, `elf_mutation_lane`) plus the local
`elf_consumer_contract`. Derived mechanically from the final `dbelf_reason` enum
and case tables:

- 25 reasons, 26 refusal rows, 10 positive rows, 17 stub rows
  (`PASS: elf_loader_provenance reasons=25 refusal_rows=26 positive_rows=10 mutants=14 stub_rows=17 stub_sha=eea6f77af0b6 stub_controls=12 scans=clean`).
- 14 mutants killed of 14, 8 self-controls
  (`PASS: elf_mutation_lane baseline=pass killed=14/14 self-controls=8/8`).
- 3 sweeps carried by `GROUP sweep pass checks=1409` (header-byte,
  program-header-byte, truncation refusal/valid-prefix).

Consumer equality lines from the Release JUnit:

JOURNEY elf installed: flat and ELF machine states equal

JOURNEY elf relocated: flat and ELF machine states equal

## Linux record

`build-p18/plan27-final/final.json` validates with `check-record` at FINAL REF:
status `executed`, `check_outcome` `failed`, 56 testcases, 55 passed, 1 failed
(`holly_mutation_lane`, `Timeout` after 60.0418 s at CTest `TIMEOUT 60`),
elapsed 334.668 s, image `sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f`,
bundle SHA-256 `789d9847c256683a67c9087eee3b41fc1a0f92b38d5d16d29682cea724993cb3`.
The four portable loader suites pass: `elf_loader_state` 0.0226653 s,
`elf_loader_provenance` 0.159059 s, `elf_loader_bound` 0.192453 s,
`elf_mutation_lane` 8.52065 s. The failure is the deferred
`LINUX2-holly_mutation_lane` platform difference; no CTest `TIMEOUT`, bound or
`CORE_LIMIT` was edited. This is not a pass and is not claimed as one.

## Costs (measured, from the FINAL REF reports; no estimate)

| Run | Suites | Check total | Portable tier | Local-toolchain tier | Five slowest | `tests_timeout_seconds` |
|---|---|---|---|---|---|---|
| Clean-clone portable | 56 | 132.862 s | 117.710 s | n/a | holly_mutation_lane 19.7246, measurement_contract 15.5831, installed_consumer 10.9836, float_mutation_lane 8.7795, serial_mutation_lane 6.32924 | 180 |
| Release full | 78 (56 + 22) | 134.313 s | 96.126 s | 26.572 s | holly_mutation_lane 17.2894, measurement_contract 11.3818, installed_consumer 9.97655, float_mutation_lane 6.86821, video_guest_contract 5.78769 | 180 |
| Sanitizer full (Clang, Debug) | 78 (56 + 22) | 294.665 s | 178.463 s (stage 178.488 s, margin 1.512 s) | 114.701 s | video_guest_contract 81.4723, holly_state 46.2697, installed_consumer 45.4158, holly_mutation_lane 12.4457, integer_vectors 11.534 | 180 |
| Linux container (portable, linux/amd64 translated) | 56 (55 passed, 1 timeout) | 334.668 s elapsed (check 332.082 s) | tests stage 297.370 s | n/a | holly_mutation_lane 60.0418 (timeout), float_mutation_lane 43.3426, installed_consumer 32.2987, paced_mutation_lane 29.4732, measurement_contract 27.2944 | 600 |

Stage seconds at FINAL REF: clean clone configure 1.445, build 13.446,
inventory 0.021, tests 117.796, evidence 0.009; Release configure 1.158, build
9.558, inventory 0.028, tests-portable 96.156, tests-local 26.594, evidence
0.371; sanitizer configure 0.280, build 0.563, inventory 0.009, tests-portable
178.488, tests-local 114.716, evidence 0.219; Linux configure 1.631, build
32.923, inventory 0.080, tests 297.370, container 334.668.

Delivery wait: not measured (no `DREMBLAST_DELIVERY_WAIT_SECONDS` value was
supplied to any run).

The sanitizer stage is thin: 178.488 s of 180 s (1.512 s margin), and two
attempts failed at the bound while another project loaded the host. This is the
same load sensitivity recorded in `27-BUDGET.md`; no bound was changed.

## Debt counts

`27-DISPOSITION.md`: 13 rows — 2 fixed (`docs-stale-counts`,
`p25-final-stale-core`), 2 accepted (`IN-02`, `26-security-stub-sha`), and 9
deferred, each with an owner and a trigger. The Linux translated-bound item is
the deferred `LINUX2-holly_mutation_lane` row.

## Requirement evidence map

| Requirement | Evidence line | Source | Mark |
|---|---|---|---|
| VER-04 five suites join the canonical check (78 = 56 + 22) with the six coordinated edits and a ledger pin; refusal rows, sweeps and mutants derived mechanically | `PASS: tier_contract portable=56 local_toolchain=22 controls=31/31 rejected configure=portable:56 full:78`; `PASS: elf_loader_provenance reasons=25 refusal_rows=26 positive_rows=10 mutants=14 stub_rows=17 stub_sha=eea6f77af0b6 stub_controls=12 scans=clean`; `PASS: elf_mutation_lane baseline=pass killed=14/14 self-controls=8/8`; `GROUP sweep pass checks=1409`; ledger pin `8db5dfb7d8281abdcb53de24f1b41b53de55b2cc035213296dc87e20c2d9c5a3` for 636 entries | 27-BREADTH.md, RUN 2 JUnit, 27-QUAL-RECORD.md | marked |
| VER-07 sanitizer addition measured at `p25-gate`; 180 s kept only if the addition fits; Linux includes the four portable loader suites and keeps `CORE_LIMIT` 3150 | RUN 3 passed at 180 s with tests-portable 178.488 s (margin 1.512 s); `27-BUDGET.md` records the four loader suites adding 1.293 s (target ≤ 2 s); RUN 4 JUnit includes `elf_loader_state`, `elf_loader_provenance`, `elf_loader_bound`, `elf_mutation_lane`; `CORE_LIMIT` stays 3150 with Core 3047/3150 in the Linux preflight | 27-BUDGET.md, 27-QUAL-RECORD.md RUN 3 and RUN 4 | marked |
| QUAL-21 carried debt triaged; public-text corrections fixed before FINAL REF; every deferred item keeps a trigger and owner | 13 disposition rows (2 fixed, 2 accepted, 9 deferred with owner and trigger); `GROUP public pass controls=4` before FINAL REF; `lists 56 now` in README.md and docs/verification.md; Core 3,047 and loader 333 sentences current | 27-DISPOSITION.md, 27-QUAL-RECORD.md preconditions | marked |
| QUAL-22 final exact-artifact qualification records FINAL REF, identity pair, Core and loader freeze hashes, totals and bounds, inventory/rows/sweeps/mutants, per-configuration check.json and JUnit hashes, stage seconds, timeout bound, consumer equality lines and the Linux record; runs serial and background-only | FINAL REF `459cc5a09756dd093b208a956a53eb6be67dd98b`; four RUN sections with PAIR before=ok after=ok, hashes, run ids, stage seconds and totals; consumer equality lines; Linux record | 27-QUAL-RECORD.md | marked |
| QUAL-23 independent review, phase verification, integration audit and local archive pass; milestone tagged locally; nothing published; check and delivery-wait costs recorded | independent review `27-REVIEW.md` and fix pass `27-REVIEW-FIX.md` complete; annotated local tag `v0.8` on FINAL REF created by this task; costs recorded above; delivery wait not measured; phase verification, integration audit and local archive are owed orchestrator steps | 27-REVIEW.md, 27-REVIEW-FIX.md, this record, git tag `v0.8` | marked for review, tag and costs; phase verification, integration audit and local archive are owed |

## Owed lifecycle steps (not claimed by this plan)

Phase verification; the milestone integration audit; the milestone close, which
appends the v0.8 entry to `.planning/MILESTONES.md` (this task itself creates the
annotated local tag, not the MILESTONES.md entry); local archive; and state and
roadmap progress. STATE.md and ROADMAP.md are left to the orchestrator's normal
progress update.

## Not claimed

Hardware accuracy and physical hardware; the Linux portable tier passed 56 of 56
(it passed 55 of 56); Linux sanitizer or local-toolchain tiers; native arm64
Linux; hosted CI; any remote, hosted CI or release action; LaunchServices
delivery; signing and notarization.

NOTHING PUBLISHED. No remote, hosted CI or release action is taken. The
annotated tag `v0.8` is local only.

## Deviations from the plan

1. The Linux run command in the plan did not seed the scratch image identity.
   The scratch was seeded from `build-p18/linux/image.json` exactly as
   `27-BUDGET.md` did, so the tool used the recorded task image with
   `--network none` and pulled or built nothing. No product file changed.
2. The Linux run executed (status `executed`) rather than `unavailable`. Its one
   failure is the already-deferred `LINUX2-holly_mutation_lane` platform
   difference. The verdict treats the recorded deferred owner decision as the
   named-reason disposition the rule intends, and this record states the
   distinction rather than hiding it; no Linux pass is claimed. If the owner
   requires a literal `unavailable` status, the closure reopens without
   rerunning the local qualification.
3. Two sanitizer attempts failed at the fixed 180 s bound while another project
   loaded the host; the third passed after the one-minute load average fell to
   4.47. No bound was changed and no product file changed. The attempts are
   recorded in `27-QUAL-RECORD.md`.
4. The plan's run-4 command line omitted the image seed and the plan's verdict
   rule did not cover the anticipated executed-failed Linux run; both are
   recorded above. No other deviation.

## Owner decisions

OWNER DECISION NEEDED (optional reopen): the Linux portable tier passed 55 of
56; `holly_mutation_lane` exceeds its 60 s CTest bound under amd64 translation
(native Release 17.2894 s in RUN 2). The deferred disposition stands
(`LINUX2-holly_mutation_lane`, owner project owner, trigger a native amd64
runner or a measured per-test bound change). Choose: accept the deferred row
(no Linux pass claimed), or authorise a measured per-test bound change for the
translated tier, which is a CMake edit, a new FINAL REF and a full rerun.

OWNER DECISION NEEDED (optional reopen): the sanitizer full check passes with a
1.512 s margin on the 180 s tests-stage bound and failed twice at this ref on a
loaded host. Choose: accept, or authorise a measured bound change (new FINAL REF
and full rerun). No change was made.

OWNER DECISION RECORDED BY 27-DISPOSITION.md: the Linux translated-bound row is
deferred with owner project owner and the trigger above; QUAL-21 stays closed.
