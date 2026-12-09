---
phase: "17"
slug: "integer-breadth"
status: validated
nyquist_compliant: true
wave_0_complete: true
created: "2026-12-03"
---

# Phase 17 — Validation Strategy

> Draft from [17-RESEARCH.md](17-RESEARCH.md), mapped to the executable plans below. The plan checker passed; runtime evidence was collected by Plans 17-01 to 17-11 and audited below.

---

## Test Infrastructure

| Property | Value |
|----------|-------|
| **Framework** | CTest over C executables and standard-library Python |
| **Config file** | `CMakeLists.txt`, `tests/required-suites.json`, `tests/required-controls.json` |
| **Quick run command** | `cmake --build build-p17-02-2 --target db-vector-judge db-serial-capture && ctest --test-dir build-p17-02-2 --output-on-failure --no-tests=error -R '^serial_capture$' && ctest --test-dir build-p17-02-2 --output-on-failure --no-tests=error -R '^vector_contract$'` |
| **Full suite command** | `DREAMBLAST_BUILD_DIR=build-p17-11-2-release sh scripts/check.sh`, then serially `DREAMBLAST_BUILD_DIR=build-p17-11-2-san sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON` |
| **Portable command** | `DREAMBLAST_BUILD_DIR=build-p17-01-2-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable` |
| **Vector lane** | `python3 -I tools/vectors.py judge --harness build-p17-02-2/db-vector-judge` uses only the existing pinned corpus and verifies its input hashes. Any authorized fetch is separate setup. |
| **Estimated runtime** | ~30 s Release, ~50 s sanitizer based on Phase 16; remeasure in Phase 17 |

Hazard: always set `DREAMBLAST_BUILD_DIR` to a task-owned `build-p17*` path. Release and sanitizer runs share compiled-guest state; never run them concurrently. Launch automated checks in the background.

---

## Sampling Rate

- **After each task that changes code or test registration:** build the portable target and run the directly affected CTest/Python contracts.
- **Before advancing to the next family:** complete that family's vector/oracle/unsupported evidence, profile-refusal controls, and targeted checks.
- **After B1:** run the portable and vector contracts and project remaining Core growth from measured B1 additions.
- **After Core-touching batches:** run one Release full check at the end of each plan; run sanitizer checks after memory/profile-sensitive work and at phase close.
- **Before phase verification:** run final Release, sanitizer, and vector checks serially, with all reports bound to the same source identity.
- **Max feedback latency:** 90 seconds for focused checks; longer canonical checks run in the background.

---

## Per-Requirement Verification Map

| Requirement | Observable signal | Automated check | Negative control | Status |
|-------------|-------------------|-----------------|------------------|--------|
| INT-01 | The frozen 109-form inventory is complete; each implemented form is admitted only in the program profile and passes its evidence route; diagnostic and scene refusals remain. | Tasks 17-01-1, 17-02-1 through 17-10-3; final reconciliation in 17-11-1/17-11-2. | Deliberately missing/extra inventory row; direct program/scene/diagnostic refusal controls; wrong vector state or access. | ✅ green |
| INT-02 | Each no/poor-vector form has a prewritten manual oracle or tested unsupported stop; owner-selected cache/MMU forms stay unsupported. | Prepared evidence and family tests in 17-02-1 through 17-10-2; closeout in 17-11-1/17-11-2. | Change an oracle expectation, omit a stop, use a wrong profile, or allow a store-queue PREF access; each must fail. | ✅ green |
| INT-03 | Counts reconcile admitted + excluded to each manifest total; unsupported forms are separate and no candidate is unjudged. | Offline `tools/vectors.py judge` and `breadth --breadth-evidence` in 17-11-1/17-11-2. | Wrong address/width/value/write/order; wrong count; missing/unused rule; deleted form; nonzero unjudged count. | ✅ green |

### Batch gates

| Batch | Plan and task IDs | Observable signal | Required focused negatives | Status |
|-------|------------------|-------------------|---------------------------|--------|
| B1 calls/memory | Plan 17-02, tasks 17-02-1 through 17-02-3 | Address, width, ordered bus operations, pre/post updates and refusals match the independent record. | Wrong access address/width/value, partial mutation, alias boundary and postincrement/predecrement order. | ✅ green |
| B2 compare/T | Plan 17-03, tasks 17-03-1 through 17-03-3 | Compare, T flag and branch results match vectors or prewritten manual values. | Boundary values, T behavior, delay-slot refusal and prior-profile refusal. | ✅ green |
| B3 ALU | Plan 17-04, tasks 17-04-1 through 17-04-3 | Register and flag results match vectors or prewritten manual values. | Signedness, T/Q/M edges and prior-profile refusal. | ✅ green |
| B4 shifts | Plan 17-05, tasks 17-05-1 through 17-05-3 | Result width, sign extension and affected flags are correct. | Zero/boundary counts, wrong result/flag and prior-profile refusal. | ✅ green |
| B5 multiply | Plan 17-06, tasks 17-06-1 through 17-06-3 | Multiply results and MACH/MACL state match independent expectations. | Signed/unsigned edges, half-register update, reset and profile refusal. | ✅ green |
| B6 MAC transfers | Plan 17-07, tasks 17-07-1 through 17-07-3 | Every effective access and result is checked, or each no-oracle form has a tested stop. | Wrong access order/address/value, write mismatch, or missing unsupported stop. | ✅ green |
| B7 GBR | Plan 17-08, tasks 17-08-1 through 17-08-3 | Explicit program allowlist and ordered byte-access behavior are counted. | Wrong read/write order, width, address, result, or diagnostic/scene refusal. | ✅ green |
| B8 other transfers | Plan 17-09, tasks 17-09-1 through 17-09-3 | Transfer behavior and explicit register-class refusals are counted per profile. | Wrong register/width, state mutation on refusal, or diagnostic/scene admission. | ✅ green |
| B9 hints/hard cases | Plan 17-10, tasks 17-10-1 through 17-10-3 | PREF RAM no-op and all explicit unsupported stops are reported. | Store-queue PREF access, missing unsupported stop, wrong profile or mutation on refusal. | ✅ green |

### Exact plan mappings

The checks below reference the task's `<automated>` commands and their adjacent observable failure signals. The plan named in the second column holds the threat register for that slice.

| Gate | Plan | Task IDs | Automated check |
|---|---|---|---|
| INT-01 live form set and initial budget | [17-01](17-01-PLAN.md) | 17-01-1 | Offline `verify`, `breadth --breadth-stage pre-b1` and targeted `vector_contract` |
| INT-01 access and fetch contract | [17-01](17-01-PLAN.md) | 17-01-2 | Targeted `vector_contract` plus unchanged 63-file offline `judge` |
| INT-01 B1 and measured budget | [17-02](17-02-PLAN.md) | 17-02-1, 17-02-2, 17-02-3 | Targeted CTest, tracer/full `breadth` stage, offline `judge`, measured budget gate, serial full pair |
| INT-01 B2 | [17-03](17-03-PLAN.md) | 17-03-1, 17-03-2, 17-03-3 | Prepared/live B2 census, targeted CTest, offline `judge`, full Release |
| INT-01 B3 | [17-04](17-04-PLAN.md) | 17-04-1, 17-04-2, 17-04-3 | Prepared/live B3 census, targeted CTest, offline `judge`, full Release |
| INT-01 B4 | [17-05](17-05-PLAN.md) | 17-05-1, 17-05-2, 17-05-3 | Prepared/live B4 census, targeted CTest, offline `judge`, full Release |
| INT-01 B5 | [17-06](17-06-PLAN.md) | 17-06-1, 17-06-2, 17-06-3 | Prepared/live B5 census, targeted CTest, offline `judge`, full Release |
| INT-01 and INT-02 B6 | [17-07](17-07-PLAN.md) | 17-07-1, 17-07-2, 17-07-3 | Prepared/live B6 census, targeted CTest, offline `judge`, serial full pair |
| INT-01 and INT-02 B7 | [17-08](17-08-PLAN.md) | 17-08-1, 17-08-2, 17-08-3 | Prepared/live B7 census, targeted read/write controls, offline `judge`, serial full pair |
| INT-01 and INT-02 B8 and inherited stops | [17-09](17-09-PLAN.md) | 17-09-1, 17-09-2, 17-09-3 | Prepared/live B8 census, targeted CTest for refused encodings, offline `judge`, serial full pair |
| INT-02 B9 and manual oracle | [17-10](17-10-PLAN.md) | 17-10-1, 17-10-2, 17-10-3 | Prepared/live B9 census, targeted CTest for PREF and unsupported cases, offline `judge`, serial full pair |
| INT-03 final count and fresh exact-source checks | [17-11](17-11-PLAN.md) | 17-11-1, 17-11-2 | Offline `judge`, `breadth --breadth-evidence`, targeted count negatives and serial full pair |

---

## Wave 0 Requirements

- [x] Task 17-01-1 freezes and records the live 109-form decoder/pattern census, evidence routes and pre-B1 budget gate.
- [x] Task 17-01-2 proves the ordered access comparator and synthetic controls before any multi-access form.
- [x] Task 17-02-1 adds the first direct per-profile refusal controls; each later family task extends them for its new forms.
- [x] Task 17-01-1 verifies the pinned corpus offline; verification never fetches.

Existing CTest, Python, Release/sanitizer and vector-lane infrastructure is in place; Wave 0 closes only the Phase 17-specific gaps above.

---

## Manual-Only Verifications

None planned. Manual reading of cited SH7750 operation text is research evidence; runtime acceptance should be automated. No hardware behavior is inferred from emulator-vector agreement.

---

## Validation Audit results (2026-12-04)

| Requirement | Status | Evidence at HEAD |
|---|---|---|
| INT-01 | COVERED | Release and sanitizer checks pass 50 of 50 suites each, including `vector_contract`, `serial_capture` groups b1 to b9 and `integer_vectors` (151 files, 57,897 admitted, 17,603 excluded, 0 unjudged). |
| INT-02 | COVERED | Manual oracles and the 18 tested-unsupported stops are ledgered controls in the same suites; `vectors.py verify` passes 167 files. |
| INT-03 | COVERED | `python3 -I tools/vectors.py breadth --breadth-stage B9 --breadth-evidence 17-EVIDENCE.md --require-breadth-final` passes (109 candidates, 167 files, 0 unresolved, Core 2,294 lines). The two fingerprint lines that drifted after the Phase 18 ledger pin were regenerated during the v0.5 audit. |

No gaps were found, so no tests were generated and no implementation files changed. The final-breadth gate is not part of `check.sh`; rerun it after any ledger pin change.

---

## Validation Sign-Off

- [x] All tasks have `<automated>` verify or explicit Wave 0 dependencies
- [x] Sampling continuity: no 3 consecutive tasks without automated verify
- [x] Wave 0 covers all MISSING references
- [x] No watch-mode flags
- [x] Feedback latency < 90 s for focused checks
- [x] `nyquist_compliant: true` set only after the validation audit

**Plan review:** passed after revision on 2026-12-03. **Runtime evidence:** collected; audited 2026-12-04 against the HEAD checks.

## Validation Audit 2026-12-05

| Metric | Count |
|---|---|
| Gaps found | 0 |
| Resolved | 0 |
| Escalated | 0 |
