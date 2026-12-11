---
phase: 29-claim-table-debt-and-exact-artifact-closeout
plan: "03"
recorded: 2026-12-10
---

# Phase 29 qualification record (VER-08, QUAL-25, QUAL-26)

This record fixes the exact v0.9 artifact and records the four FINAL REF qualification runs. It is a
planning record only; no product file is changed.

FINAL REF: 25e9f4a9632c214eb69eaba42e543ba1467edd5d

FINAL REF is the commit that applies the owner-authorized tests-stage bound change
(`TESTS_TIMEOUT_DEFAULT = 240`) on top of the independent review (`29-REVIEW.md`) and its committed
fix pass (`29-REVIEW-FIX.md`, commit `b60f96f`, with the review record commit `03cf325`). The
product tree is clean at this commit and the Core and loader freeze diffs are empty (see the rules
below). The only changes after the product tree are planning records; planning commits after FINAL
REF are allowed.

## Preconditions checked before FINAL REF

- `29-REVIEW.md` exists and records nine findings.
- `29-REVIEW-FIX.md` exists and carries a `## Scoped re-review` heading; all nine findings are
  dispositioned and the scoped re-review addresses each.
- `29-DISPOSITION.md` exists with the disposition table and the review scope.
- Public text: `python3 -I tests/test_evidence_contract.py --group public` passes
  (`PUBLIC-FILES scanned=220`, `GROUP public pass controls=4`).
- Claim table: `docs/verification.md` carries the `### Claim table` subsection with the three-column
  header `| Proves | Does not prove | Proving test |`.
- Inventory: `tests/required-suites.json` is 80 = 58 + 22 and the last `LEDGER_PINS` element matches the
  raw `tests/required-controls.json` bytes and entry count (`267abffb2dd7`, 661 entries).
- Owner-authorized bound change: `TESTS_TIMEOUT_DEFAULT = 240` at FINAL REF, measured at 198.172 s
  for the 58-suite sanitizer `tests-portable` stage plus 20 percent headroom (see the measurement
  section). The harness, tier-contract and Linux portable tests and the `docs/verification.md`
  policy text were updated in the same commit; no control-ledger line changed, so the pin is
  unchanged.
- Product tree clean: `git status --porcelain -- . ':!.planning'` is empty.
- Core freeze: `git diff --quiet 6788b58b6701fc3583a2add92d53e703192ab667 HEAD -- src include` is empty
  and `git status --porcelain -- src include` is empty.
- Loader freeze: `git diff --quiet 9918bb9741f3dc3b0ff64fcf753cd7fb83e2a9f9 HEAD -- loader` is empty and
  `git status --porcelain -- loader` is empty.
- Host source: `HOST SOURCE SHA256: c9f727b29bd627b1f1af572d9044ad5d14c2882410424e440e3fcaa1d43ba2f4`
  matches the live `HOST_INPUTS` digest in `29-FREEZE.md`.

## Rules

Identity is measured over product files only (everything outside the planning directory): the
product-only identity pair `git diff --quiet "$REF" HEAD -- . ':!.planning'` plus an empty
`git status --porcelain -- . ':!.planning'`, and the two freeze diffs above
(`git diff --quiet <CORE FREEZE COMMIT> HEAD -- src include` and
`git diff --quiet <LOADER FREEZE COMMIT> HEAD -- loader`). All of them are checked before and after
every run and recorded as `PAIR before=ok after=ok` on its own line. Planning commits after FINAL REF
are allowed; any product change after FINAL REF invalidates this evidence and needs a new reference and
a full rerun. Every run was started in the background, one at a time, and waited on; no check, build,
container or lane of this project ran beside another, and no window was activated and no focus was
taken.

The sanitizer lane uses the default 240 s bound: `DREAMBLAST_TESTS_TIMEOUT_SECONDS` is unset. The
native test-card child bound is 60 s and the Linux container tests bound is 600 s. The 240 s default
is the owner-authorized change measured at 198.172 s (see the measurement section); the Linux
container bound stays separate and unchanged.

## Totals at FINAL REF

CORE TOTAL: 3047
CORE STOP: 3500
CORE WARN: 3150
LOADER TOTAL: 333
LOADER STOP: 350
LOADER WARN: 315
API REVISION: 8

Inventory: 80 = 58 + 22 (58 portable, 22 local-toolchain). `CORE_LIMIT` stays 3150 in
`tools/linux_portable.py`.

## Measurement at the raised tests-stage bound (owner decision)

The owner raised the sanitizer tests-stage bound to a measured value rather than accepting the
180 s timeout recorded in RUN 2. Two measurements were run at the unchanged product tree
(`03cf3253723024409c7a965c8a86fd7c3ee40a0b`), before any bound change, with the bound overridden
only for the measurement. The first attempt is kept as history; the second is the measurement the
chosen value rests on.

### Measurement attempt 1 (failed, kept as history)

MEASUREMENT COMMAND: DREAMBLAST_BUILD_DIR=build-p29-san-measure DREAMBLAST_TESTS_TIMEOUT_SECONDS=900 CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON

MEASUREMENT RUN ID: b51341c35bbb490dbd91940b2ca0acd7

MEASURED TESTS-PORTABLE: 268.706 s (58 suites executed; the stage row records exit_code 8)

MEASUREMENT OUTCOME: failed — `installed_consumer` exceeded its own 25 s subprocess bound
(the `video-consumer` child ran 30.834 s) and the stage returned 8. This is a real test failure,
not a tests-stage timeout: the stage row has a non-zero exit code and `ctest-portable.xml` carries
the failing case.

MEASUREMENT JUNIT: build-p29-san-measure/evidence/ctest-portable.xml (58 testcases, 1 failure)

JUNIT SHA256: 14e55bfe40d95ee6765f5f6079d76ac90d50d14b4f739b226ccbc5b47ff1ace6

CHECK.JSON SHA256: acd24db4ecef06190a838d52dab6e9a43676956bcf8c8c1a56095903e2efc2c4

The failure was load-sensitive and not the tests-stage bound: the host load average was 37.78
from other projects' builds, the same suite took 12.686 s in the Release run, and the sanitizer
stage was uniformly slower (`holly_state` 3.486 s Release to 54.323 s sanitized). The owner
authorized a retry on a quiet host rather than a change to the suite's internal 25 s bound.

### Measurement attempt 2 (clean; the chosen value)

MEASUREMENT COMMAND: DREAMBLAST_BUILD_DIR=build-p29-san-measure2 DREAMBLAST_TESTS_TIMEOUT_SECONDS=900 CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON

MEASUREMENT RUN ID: 8be9e7d458674e47ae434c76a1eb5be5

MEASURED TESTS-PORTABLE: 198.172 s (58 suites, passed)

MEASURED TESTS-LOCAL: 153.577 s (22 suites, passed)

MEASURED TOTAL: 358.610 s

MEASUREMENT OUTCOME: passed

CHECK.JSON SHA256: 2591d195b70e3ab37ccf78ae037a41d0ea79453d790ac5759fc6141de3c5f681

JUNIT SHA256: 144b55c38ecbb8a21a367c5ed2bd59e2bdcaf20d12332bf0f6063bb1e196eb42

HEADROOM ARITHMETIC: 198.172 s x 1.20 = 237.806 s; the smallest whole 30 s value at or above it is 240 s.

CHOSEN TESTS_TIMEOUT_DEFAULT: 240 s (at or above the measured stage plus 20 percent headroom,
below the 900 s cap). It is applied by FINAL REF `25e9f4a9632c214eb69eaba42e543ba1467edd5d`.

RUN 1: Release canonical check plus the existing native scene journey (80-suite full tier)

COMMAND: python3 -I tools/check_host.py --stage all --build-dir build-p29-journey

EXIT: 0

PASS LINE: none printed by this command; the package driver captured the canonical check's stdout and the retained evidence/check.json records outcome "passed"; the driver printed `HOST_REPORT: build-p29-journey/host-check/runs/0e536fe35bbd434aa450363382cb3bd3/report.json`

OUTCOME: passed

TIER: full

CONFIGURATION: Release

SUITES: portable=58 local=22 total=80

SECONDS: 108.956

RUN ID: dbcd893592ca4ef39d37840a56ec958f

BUILD IDENTITY: dreamblast-572d530009b3e736238bb7d9a1ca1e0cf32e0c83b14ba8443966430baf76636d

TESTS TIMEOUT: 240

STAGE configure: 0.353
STAGE build: 0.775
STAGE inventory: 0.013
STAGE tests-portable: 88.875
STAGE tests-local: 18.213
STAGE evidence: 0.300

CHECK.JSON SHA256: 9a3914c025532a8c26412e57ab345a912aaaf15ae2ab95a6a6b4c66920716025

JUNIT SHA256: b1fda8dee59268faa06e89d82c5c7f4b919f2d569411bb54aa01149cc3373326

PAIR before=ok after=ok

Native scene journey (the current run's own record, never an earlier run's):

SCENE QUALIFICATION: build-p29-journey/host-check/runs/0e536fe35bbd434aa450363382cb3bd3/scene-qualification.json

SCENE OUTCOME: passed

SCENE WINDOW VISIBLE: 1

SCENE RUN ID: 0e536fe35bbd434aa450363382cb3bd3

SCENE CANONICAL RUN ID: dbcd893592ca4ef39d37840a56ec958f (equals this run's check.json run id)

SCENE SHA256: 00ce5a1126ee686bd9e98a4031b6b8319bc8fed527abc520cd69a91f2071cb4d

HOST REPORT: build-p29-journey/host-check/runs/0e536fe35bbd434aa450363382cb3bd3/report.json

HOST REPORT SHA256: 6b1822771fd2da512adde4d4ee2fe001e548a0defdef9433fb40bc97faef6bf8

CAPTURE neutral: unavailable (reason screen_capture_access_denied)

CAPTURE pressed: unavailable (reason screen_capture_access_denied)

The scene record validates with `validate_scene_qualification(record, 0e536fe35bbd434aa450363382cb3bd3, run_dir)` with no errors, and its `canonical_check.run_id` equals this run's check.json run id. The dated VIS-01 record is refreshed against the current 80-suite inventory by this run. Capture is a recorded non-pass, never pixel proof.

RUN 2: Clang sanitizer full check at the default 240 s bound (Debug, AddressSanitizer and UndefinedBehaviorSanitizer)

COMMAND: DREAMBLAST_BUILD_DIR=build-p29-san CTEST_PARALLEL_LEVEL=1 sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON (DREAMBLAST_TESTS_TIMEOUT_SECONDS unset)

EXIT: 0

PASS LINE: PASS: fresh executed evidence validated; timings in build-local evidence/check.json

OUTCOME: passed

TIER: full

CONFIGURATION: Debug

SUITES: portable=58 local=22 total=80

SECONDS: 344.229

RUN ID: a31c23be4c7f4632b1aff3e875ddd274

BUILD IDENTITY: dreamblast-527253391d2bf994f205f1bb25b74bc479728a7493824436649f5ad5fd179b43

TESTS TIMEOUT: 240

STAGE configure: 0.351
STAGE build: 0.667
STAGE inventory: 0.011
STAGE tests-portable: 198.552
STAGE tests-local: 143.882
STAGE evidence: 0.292

CHECK.JSON SHA256: 8e3c1a769c42fa975e0a000da668ce97a7c44815b0596f5ffd835842c3cb6a47

JUNIT SHA256: 72263a8a95db54a41250ea601b0ce9e9b787e18dac498beadc26c7efb2e73f88

PAIR before=ok after=ok

BUDGET: SANITIZER WITHIN 240

SETTLED TESTS TIMEOUT: 240

The sanitizer tests-portable stage passed all 58 suites in 198.552 s against the 240 s bound, a margin of 41.448 s. The tests-local stage passed all 22 suites in 143.882 s. The JUnit carries 80 testcases including both test-card suites (`pvr_test_card_provenance` 0.291581 s, `pvr_test_card_contract` 0.859579 s); the two test-card suites add 1.151 s of JUnit time. The clean measurement recorded 198.172 s for the same stage, and this run records 198.552 s, both within the bound. No bound was changed after FINAL REF.

RUN 3: Native AppKit test-card lane (positive and both negative modes)

COMMAND: python3 -I tools/check_test_card_host.py --stage all --build-dir build-p29-testcard

EXIT: 0

PASS LINE: PASS: testcard native lane passed build-p29-testcard/testcard-host-check/runs/f464d90062cd448fbfbb024f2fa7086d/report.json (the driver prints the workspace absolute path; recorded here relative)

NATIVE TEST-CARD: passed

OUTCOME: passed

TIER: n/a (native lane)

CONFIGURATION: Release

SUITES: n/a (native lane; modes positive, wrong-pixel and missing-output executed)

SECONDS: 2.026

RUN ID: f464d90062cd448fbfbb024f2fa7086d

BUILD IDENTITY: dreamblast-572d530009b3e736238bb7d9a1ca1e0cf32e0c83b14ba8443966430baf76636d

TESTS TIMEOUT: 60

STAGE guest_encode: 0.022
STAGE oracle_generate: 0.026
STAGE core_configure: 0.366
STAGE core_build: 0.125
STAGE install_sdk: 0.037
STAGE native_configure: 0.068
STAGE native_build: 0.438
STAGE native-positive: 0.386
STAGE native-wrong-pixel: 0.278
STAGE native-missing-output: 0.272

CHECK.JSON SHA256: none (native lane; the bounded report below is the evidence)

JUNIT SHA256: none (native lane)

REPORT SHA256: 1e37e2c2a6bc34d8e46f5c40cabaeaa08daf89bcc4b6ee831305f83e1a8c419d

HOST SOURCE SHA256: c9f727b29bd627b1f1af572d9044ad5d14c2882410424e440e3fcaa1d43ba2f4 (matches 29-FREEZE.md)

PAIR before=ok after=ok

Positive child: `status=passed`, provider frame SHA-256 `2b74b7d8c318ca7fef8a4692e9df1e56de7086ea8db0cff2f06fab55a4433c7e` (equals the oracle), provider frame length 153,600, `reset_generation=1`, `snapshot_source_revision=38405`, window visible. Both negative modes report their exact semantic failure (`WRONG_EXPECTED_PIXEL` and `MISSING_OUTPUT`).

CAPTURE neutral: unavailable (reason screen_capture_access_denied)

CAPTURE pressed: unavailable (reason screen_capture_access_denied)

The lane's own report records the limitation "No window capture or physical display pixels were measured." Capture unavailable is a recorded non-pass, never pixel proof.

RUN 4: Linux portable lane at FINAL REF (linux/amd64 translated container)

COMMAND: python3 -I tools/linux_portable.py run --ref 25e9f4a9632c214eb69eaba42e543ba1467edd5d --scratch build-p18/plan29-final-ref2 --record build-p18/plan29-final-ref2/final.json

The scratch carried the recorded task image `sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f` (seeded by copying `build-p18/plan29-final/image.json`), so no image was pulled or built and the run used `--network none`. A fresh scratch was used because the tool refuses to overwrite the prior FINAL REF evidence in `build-p18/plan29-final/`; this is a recorded deviation from the plan's literal path, not a change to the lane.

EXIT: 1

PASS LINE: none; check_outcome failed with one testcase failure (`holly_mutation_lane` Timeout after 60.0269 s at CTest `TIMEOUT 60`)

OUTCOME: failed (executed; the single failure is the known deferred translated-tier bound)

TIER: portable

CONFIGURATION: container (linux/amd64 translated on the approved arm64 host)

SUITES: portable=58 local=0 total=58

SECONDS: 458.751

RUN ID: 0e17dcd62dca4670b33c4414a7b1e2d2

BUILD IDENTITY: sha256:77aa10b83dc0a710f480f8b5c6db12332c35b118fd32bd44ac5ed9f10e7aa65f

CHECK BUILD IDENTITY: dreamblast-fa3e12c3981595b8dec69ba758a4683284669deb7b7eafc24d9882c808f5c668

TESTS TIMEOUT: 600

STAGE configure: 3.408
STAGE build: 70.661
STAGE inventory: 0.112
STAGE tests: 380.675
STAGE container: 458.751

CHECK.JSON SHA256: 556554620838ef5815e2bf6c212feb9ad8008a1e210bb48c2884d5042a733bac

JUNIT SHA256: 9cab9593e35d3fbe98dd6134a4720ebd4b184041127ff598adc12cf2fb098479

RECORD SHA256: 3b811e6e2984b8b85a351b7f16c4d5b1b1dbedaa3f315d245cbeb19003df6890

PAIR before=ok after=ok

LINUX STATUS: executed

LINUX RECORD: build-p18/plan29-final-ref2/final.json

LINUX REASON: not applicable (the record is executed, not unavailable)

LINUX CHECK-RECORD: `python3 -I tools/linux_portable.py check-record --record build-p18/plan29-final-ref2/final.json --ref 25e9f4a9632c214eb69eaba42e543ba1467edd5d` exits 0 with `{"check_outcome": "failed", "junit": {"errors": 0, "failures": 1, "skipped": 0, "tests": 58}, "status": "executed"}`

The JUnit carries 58 testcases, exactly the 58-name `portable` array, including both test-card suites (`pvr_test_card_provenance` 1.49433 s, `pvr_test_card_contract` 0.855274 s). The single failure is the known deferred platform difference `LINUX2-holly_mutation_lane`: the amd64-translated container runs the lane past its 60 s CTest bound (native Release `holly_mutation_lane` 14.964 s in the sanitizer run). It is not a Core or test defect; no CTest `TIMEOUT`, no bound and no `CORE_LIMIT` was edited. `CORE_LIMIT` stays 3150, the container tests bound stays 600 s and the outer bound stays 1500 s. This run does not claim a Linux pass.

FAILURE REASON: LINUX2-holly_mutation_lane (translated-tier 60 s CTest bound; deferred, owner project owner, trigger a native amd64 runner or a measured per-test bound change)

Image tools: gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0, cmake 3.28.3, Python 3.12.3. Source bundle 6,610,484 bytes, SHA-256 `6366bb93e7b101741ea685b57d229b9084e1120321f5126231c4225bbf66f9db`. The check total was 455.016 s.

## Costs and inventory at FINAL REF

Delivery wait was not measured: no `DREAMBLAST_DELIVERY_WAIT_SECONDS` value was supplied to any run.

The sanitizer run recorded `BUDGET: SANITIZER WITHIN 240` and `SETTLED TESTS TIMEOUT: 240`; the
measured stage is 198.172 s (clean measurement) and 198.552 s (qualification run), both within the
240 s bound. The two test-card suites add 1.151 s of JUnit time in the sanitizer run. The
owner-authorized bound change is the only product change after the review; no Core or loader file
changed.

