---
phase: 29-claim-table-debt-and-exact-artifact-closeout
plan: "03"
recorded: 2026-12-10
---

# Phase 29 closure record

Written by plan 29-03. Every number below was read from a command run in this plan or copied from
`29-QUAL-RECORD.md` and the retained evidence it names. Agreement is with an emulator-generated
subset and an author-derived model, never hardware accuracy. Measured, inferred and unknown items
are labelled.

CLOSURE: QUALIFIED AT FINAL REF 25e9f4a9632c214eb69eaba42e543ba1467edd5d

Basis for that verdict: the four qualification runs at FINAL REF passed or were disposed of as
recorded. Run 1 passed the 80-suite Release canonical check with its native scene record bound to
the same run id and canonical check (`SCENE OUTCOME: passed`); Run 2 passed the sanitizer full
check at the owner-authorized 240 s bound (`BUDGET: SANITIZER WITHIN 240`); Run 3 passed the native
test-card lane; Run 4 executed the Linux portable lane with its one failure being the already-
deferred `LINUX2-holly_mutation_lane` translated-tier bound, recorded with its named reason and the
owner's deferred decision (project owner; trigger a native amd64 runner or a measured per-test
bound change). The product-only identity pair and both freeze diffs held before and after every
run (`PAIR before=ok after=ok`). No Linux pass is claimed.

The owner authorized raising the sanitizer tests-stage bound to a measured value. The clean
measurement recorded 198.172 s for the 58-suite `tests-portable` stage; 198.172 x 1.20 = 237.806,
and the smallest whole 30 s value at or above it is 240 s. `TESTS_TIMEOUT_DEFAULT` is 240 s at
FINAL REF. The earlier failed measurement at 268.706 s (an `installed_consumer` internal 25 s
subprocess timeout under host load 37.78) is kept as history in `29-QUAL-RECORD.md`. The Linux
container bound stays 600 s and is unchanged.

## Core and loader freeze

Core frozen at `6788b58b6701fc3583a2add92d53e703192ab667`: 3047 lines, stop 3500, warning 3150,
API revision 8. Loader frozen at `9918bb9741f3dc3b0ff64fcf753cd7fb83e2a9f9`: 333 lines, stop 350,
warning 315, DBELF API revision 1. Both freeze diffs are empty at FINAL REF and after every run.
No `src/`, `include/` or `loader/` file changed in this plan. The host-source digest is
`c9f727b29bd627b1f1af572d9044ad5d14c2882410424e440e3fcaa1d43ba2f4` after the owner-authorized
`tools/verification.py` change (the prior digest was
`e413172a9dd735bd66cd7dce21e57bf2a06aa1e23033f14e75455e4e088dad51`); the refreshed `29-FREEZE.md`
is the authority.

## Inventory and test-card suites

The inventory is 80 = 58 + 22 (58 portable, 22 local-toolchain). The two test-card suites are
`pvr_test_card_provenance` (15 control-ledger entries) and `pvr_test_card_contract` (10 entries),
both in the portable and full tiers. `CORE_LIMIT` stays 3150 in `tools/linux_portable.py`.

## Run table

| Run | Lane | Outcome | Suites | Total seconds | Bound | Evidence hashes |
|---|---|---|---|---|---|---|
| 1 | Release canonical + native scene | passed | 80 (58 + 22) | 108.956 | 240 | check.json `9a3914c025532a8c26412e57ab345a912aaaf15ae2ab95a6a6b4c66920716025`; JUnit `b1fda8dee59268faa06e89d82c5c7f4b919f2d569411bb54aa01149cc3373326` |
| 2 | Clang sanitizer full (Debug) | passed | 80 (58 + 22) | 344.229 | 240 | check.json `8e3c1a769c42fa975e0a000da668ce97a7c44815b0596f5ffd835842c3cb6a47`; JUnit `72263a8a95db54a41250ea601b0ce9e9b787e18dac498beadc26c7efb2e73f88` |
| 3 | Native AppKit test-card | passed | 3 modes | 2.026 | 60 | report `1e37e2c2a6bc34d8e46f5c40cabaeaa08daf89bcc4b6ee831305f83e1a8c419d` |
| 4 | Linux portable (amd64 translated) | executed, 1 deferred failure | 58 | 458.751 elapsed | 600 | check.json `556554620838ef5815e2bf6c212feb9ad8008a1e210bb48c2884d5042a733bac`; JUnit `9cab9593e35d3fbe98dd6134a4720ebd4b184041127ff598adc12cf2fb098479`; record `3b811e6e2984b8b85a351b7f16c4d5b1b1dbedaa3f315d245cbeb19003df6890` |

Stage seconds: Run 1 configure 0.353, build 0.775, inventory 0.013, tests-portable 88.875,
tests-local 18.213, evidence 0.300; Run 2 configure 0.351, build 0.667, inventory 0.011,
tests-portable 198.552, tests-local 143.882, evidence 0.292; Run 4 configure 3.408, build 70.661,
inventory 0.112, tests 380.675, container 458.751 (check total 455.016).

## Native records

Run 1 scene record:
`build-p29-journey/host-check/runs/0e536fe35bbd434aa450363382cb3bd3/scene-qualification.json`
(SHA-256 `00ce5a1126ee686bd9e98a4031b6b8319bc8fed527abc520cd69a91f2071cb4d`), bound to canonical
run id `dbcd893592ca4ef39d37840a56ec958f`, `SCENE OUTCOME: passed`, window visible 1. The host
report SHA-256 is `6b1822771fd2da512adde4d4ee2fe001e548a0defdef9433fb40bc97faef6bf8`. Capture is
unavailable at both checkpoints (`screen_capture_access_denied`); it is a recorded non-pass, never
pixel proof.

Run 3 report:
`build-p29-testcard/testcard-host-check/runs/f464d90062cd448fbfbb024f2fa7086d/report.json`,
`NATIVE TEST-CARD: passed`, provider frame SHA-256
`2b74b7d8c318ca7fef8a4692e9df1e56de7086ea8db0cff2f06fab55a4433c7e` (equals the oracle), length
153,600, reset generation 1. Capture is unavailable by the same admitted reason; no capture is
presented as pixel proof.

## Linux record

`build-p18/plan29-final-ref2/final.json` validates with `check-record` at FINAL REF: status
`executed`, `check_outcome` `failed`, 58 testcases, 1 failure (`holly_mutation_lane`, `Timeout`
after 60.0269 s at CTest `TIMEOUT 60`). The image is
`sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f`; the source bundle is
6,610,484 bytes, SHA-256 `6366bb93e7b101741ea685b57d229b9084e1120321f5126231c4225bbf66f9db`.
Both test-card suites pass in the portable JUnit (`pvr_test_card_provenance` 1.49433 s,
`pvr_test_card_contract` 0.855274 s). The failure is the deferred `LINUX2-holly_mutation_lane`
platform difference; no CTest `TIMEOUT`, bound or `CORE_LIMIT` was edited. This is not a pass and
is not claimed as one.

## Costs (measured, no estimate)

Delivery wait was not measured: no `DREAMBLAST_DELIVERY_WAIT_SECONDS` value was supplied to any
run. The sanitizer `tests-portable` stage is 198.552 s of the 240 s bound (margin 41.448 s); the
two test-card suites add 1.151 s of JUnit time. The five slowest Release suites were
`holly_mutation_lane` 16.142 s, `measurement_contract` 11.634 s, `installed_consumer` 9.033 s,
`float_mutation_lane` 5.722 s and `serial_mutation_lane` 4.621 s. The five slowest sanitizer
suites were `video_guest_contract` 97.831 s, `installed_consumer` 50.206 s, `holly_state` 47.624 s,
`integer_vectors` 15.324 s and `holly_mutation_lane` 14.964 s.

## Debt counts

`29-DISPOSITION.md`: 22 rows - 6 fixed (`IN-03`, `IN-04`, `IN-05`, `IN-09`, `IN-10`, `IN-11`),
2 accepted (`V08-IN-02`, `V08-security-stub-sha`) and 14 deferred, each with an owner and a
trigger. The Linux translated-bound item is the deferred `LINUX2-holly_mutation_lane` row.

## Requirement evidence map

| Requirement | Evidence line | Source | Mark |
|---|---|---|---|
| VER-08 test-card suites join the canonical check with the inventory and control-ledger pins in one commit; 80 = 58 + 22; the sanitizer tests-stage addition is measured at the phase gate | `PASS: tier_contract portable=58 local_toolchain=22 controls=31/31 rejected configure=portable:58 full:80`; 80 testcases in Run 1 and Run 2; both test-card suites in the portable and full JUnit; measurement 198.172 s and bound 240 s | Run 1/Run 2 JUnit, `29-QUAL-RECORD.md` measurement section | marked |
| QUAL-24 claim/over-claim table with proves / does not prove / proving test | `docs/verification.md` claim table, `GROUP public pass controls=4` | `29-QUAL-RECORD.md` preconditions, `docs/verification.md` | marked |
| QUAL-25 carried debt triaged; public-text corrections before FINAL REF; STATE history archived; local tag; nothing published | 22 disposition rows; public group passes; `NOTHING PUBLISHED`; annotated local tag `v0.9` | `29-DISPOSITION.md`, this record, git tag | marked |
| QUAL-26 exact-artifact qualification records FINAL REF, identity pair, Core/loader totals and bounds, inventory, per-configuration hashes, stage seconds, timeout bound and the Linux record; independent review and gates | FINAL REF `25e9f4a9632c214eb69eaba42e543ba1467edd5d`; four RUN sections with `PAIR before=ok after=ok`, hashes, stage seconds and totals; Linux record; review and fix records exist | `29-QUAL-RECORD.md`, `29-REVIEW.md`, `29-REVIEW-FIX.md` | marked for the record; phase verification and integration audit are owed |
| DOC-01 at most two commits per plan; bookkeeping inside the step | one implementation/test commit (`25e9f4a`) and one docs/SUMMARY commit | this plan's commit history | marked |

## Owed lifecycle steps (not claimed by this plan)

Phase verification; the milestone integration audit; the milestone audit; and the milestone close,
which appends the v0.9 entry to `.planning/MILESTONES.md`. The orchestrator runs these. STATE.md
and ROADMAP.md progress are left to the orchestrator's normal update.

## Owner observation

The owner observation is a separate dated observation and may remain `pending owner observation`.
The annotated tag certifies the exact tested artifact and the automated evidence above; it does
not certify a human observation.

## Not claimed

Hardware accuracy and physical hardware; a Linux pass (the portable tier passed 57 of 58 with the
deferred `holly_mutation_lane` timeout); Linux sanitizer or local-toolchain tiers; native arm64
Linux; hosted CI; any remote, hosted CI or release action; LaunchServices delivery; signing and
notarization.

NOTHING PUBLISHED. No remote, hosted CI or release action is taken. The annotated tag `v0.9` is
local only.

## Deviations from the plan

1. The owner authorized raising the sanitizer tests-stage bound to a measured value. The plan's
   literal `TESTS TIMEOUT: 180` assertions are therefore stale; the record uses 240 s and carries
   the clean measurement (198.172 s) plus the failed attempt (268.706 s) as history.
2. The Linux record was written to a fresh scratch `build-p18/plan29-final-ref2/` because the tool
   refuses to overwrite prior evidence. The recorded task image was seeded by copying
   `build-p18/plan29-final/image.json`, so no image was pulled or built and `--network none` was
   used. This is a path deviation, not a lane change.
3. The sanitizer full check was run at the new default 240 s with `DREAMBLAST_TESTS_TIMEOUT_SECONDS`
   unset; no environment override was used for the qualification run.
