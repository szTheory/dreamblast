---
phase: 28-visible-result-native-scene-host-and-pvr-test-card
plan: 04
subsystem: native-evidence
tags: [pvr, test-card, oracle, full-frame, negative-controls, inventory, ledger-pin, python-stdlib, cmake]

# Dependency graph
requires:
  - phase: 28-visible-result-native-scene-host-and-pvr-test-card
    provides: the frozen pattern spec and independent oracle (28-02) and the admitted guest, harness and provenance suite (28-03)
provides:
  - portable contract suite that runs the admitted guest to the frozen workpoint and compares every dumped byte to the oracle
  - nine named negative controls with distinct greppable reasons, including fill-truncated caught before bytes
  - both test-card suites registered in CTest and the canonical inventory at 80 = 58 portable + 22 local-toolchain
  - the 23 exact PASS/CONTROL ledger lines and the re-pinned 659-entry control ledger
affects: [28-05, 29-exact-artifact-closeout]

actuals:
  tokens: 6428
  tasks: 3
  commits: 3
  plan_head_before: b6cb5ac063fc1a6ab240f1eebfb6d8774e2698e8
  plan_head_after: f1dbabb5c8e4b16a5e4a88388df9d608dbbdfac8

tech-stack:
  added: []
  patterns:
    - generate the oracle and the admitted guest in a temporary directory, run the built harness, then independently re-compare the dump to the oracle
    - assert descriptor shape, stride, vram_offset and source_revision before any byte compare so a truncated black bar cannot hide
    - register both suites and move every inventory, tier-contract and ledger-pin site in one commit

key-files:
  created:
    - tests/test_pvr_test_card_contract.py
  modified:
    - CMakeLists.txt
    - tests/required-suites.json
    - tests/required-controls.json
    - tools/verification.py
    - tests/test_scene_qualification.py
    - docs/verification.md

key-decisions:
  - "The contract suite reads the workpoint, source revision and vram_offset from the admitted manifest instead of restating them, so the harness descriptor line and the independent dump compare share one identity."
  - "The suite keeps two byte comparisons: the C harness compares against the oracle it was handed, and the Python suite independently compares the written dump to the oracle, so a harness byte-compare defect cannot pass both."
  - "The truncated-fill control is asserted to report fill-truncated and never pixel-mismatch, proving source_revision is checked before bytes; the wrong-pixel control is asserted the other way."
  - "The inventory and control-ledger pins moved in the same commit as the suite registration: 80 = 58 + 22 across the policy, qualification sets, docs and CTest, with one new LEDGER_PINS element for the 659-entry ledger."

patterns-established:
  - "Full-frame portable proof: run the admitted guest once to the frozen workpoint, copy the frame, assert the descriptor including vram_offset and source_revision, then compare every byte to the independent oracle."
  - "Named-control distinction: each negative prints one exact ledgered reason, and the truncation control is proven to be caught by source_revision rather than by a coincidentally matching byte."

requirements-completed: [VIS-03]

coverage:
  - id: D1
    description: "The admitted guest runs to workpoint 153641, the copied frame prints descriptor width=320 height=240 stride=640 format=1 valid=1 length=153600 vram_offset=0x00000000 source_revision=38405 retired=153641, the positive PASS line appears, and the raw dump equals the 153,600-byte oracle byte-for-byte."
    requirement: VIS-03
    verification:
      - kind: unit
        ref: "python3 -I tests/test_pvr_test_card_contract.py build-p28/db-pvr-testcard"
        status: pass
      - kind: unit
        ref: "independent dump-versus-oracle word compare plus the harness replay-zero and repeat-copy checks"
        status: pass
    human_judgment: false
  - id: D2
    description: "Wrong stride, wrong pixel, wrong FB_ADDR, truncated fill, refused tuple, missing output and guest fault each fail with their exact distinct reason; a malformed 153,599-byte oracle reports fixture-identity and the one-byte oracle mutant reports the exact sentinel mismatch."
    requirement: VIS-03
    verification:
      - kind: unit
        ref: "nine CONTROL lines asserted verbatim by the Task 2 verify"
        status: pass
    human_judgment: false
  - id: D3
    description: "Both suites are registered and the portable tier passes 58 suites; the inventory is 80 = 58 + 22 in the policy, qualification sets, docs and CTest, and validate_ledger_pin returns the new last pin with a 659-entry count."
    requirement: VIS-03
    verification:
      - kind: integration
        ref: "sh scripts/check.sh -DDREAMBLAST_TIER=portable"
        status: pass
      - kind: unit
        ref: "ctest --test-dir build-p28 -R pvr_test_card_ --output-on-failure"
        status: pass
    human_judgment: false

duration: 9min
completed: 2026-12-10
status: complete
---

# Phase 28 Plan 04: Full-Frame Contract, Named Negatives and Inventory Pins Summary

**The admitted test card is proven byte-for-byte against the frozen oracle on the portable tier, every named negative fails with its own reason, and both suites join the canonical inventory at 80 = 58 + 22 with the control ledger re-pinned**

## Performance

- **Duration:** 9 min
- **Started:** 2026-12-10T18:24:24Z
- **Completed:** 2026-12-10T18:33:00Z
- **Tasks:** 3
- **Files modified:** 7 (1 created, 6 modified)

## Accomplishments

- Added `tests/test_pvr_test_card_contract.py`: it generates the oracle from the frozen spec and the guest from the admitted encoder in a temporary directory, runs the already-built `db-pvr-testcard` with `--fixture`, `--oracle` and `--dump`, asserts the exact descriptor line and the positive PASS line, then independently compares every dumped word to the oracle.
- Read the workpoint (153,641), `source_revision` (38,405) and `vram_offset` (0) from the admitted manifest so the suite and the harness share one identity.
- Exercised all seven required negatives plus the malformed-oracle and one-byte-oracle controls, each printing its exact ledgered `CONTROL` line: wrong pixel, wrong stride, wrong `FB_ADDR`, truncated fill, refused register tuple, missing output, guest fault, `fixture-identity` and the sentinel `pixel-mismatch`.
- Proved the truncation distinction: the truncated-fill control reports `fill-truncated source_revision=38404 expected=38405` and never `pixel-mismatch`, while the wrong-pixel control reports `pixel-mismatch` and never `fill-truncated`.
- Registered both suites in CTest with a 60-second timeout, added them to the required and portable policy arrays, updated the qualification sets, moved the docs sentence, added the 23 exact PASS/CONTROL ledger entries, moved the `tier_contract` line to `portable=58 local_toolchain=22 ... configure=portable:58 full:80`, and appended one `LEDGER_PINS` element for the 659-entry ledger.
- The portable tier passed all 58 suites (79.98 s) and the two focused suites passed in 0.65 s.

## Recorded Lines

The contract suite prints these lines verbatim:

```text
PASS: pvr_test_card_contract; full-frame oracle byte compare, descriptor including vram_offset, eight named negative controls
CONTROL wrong-stride reason=descriptor-stride-mismatch expected=1280 actual=640
CONTROL wrong-pixel reason=pixel-mismatch offset=0x00000000 row=0 column=0 expected=0xffff actual=0x0000
CONTROL wrong-offset reason=descriptor-offset-mismatch expected=0x00000000 actual=0x00000004
CONTROL truncated-fill reason=fill-truncated source_revision=38404 expected=38405
CONTROL refused-tuple reason=register-tuple-refused status=2
CONTROL missing-output reason=no-output status=5
CONTROL guest-fault reason=guest-fault stop=3 address=0xa5000001
CONTROL malformed-fixture reason=fixture-identity expected=153600 actual=153599
CONTROL oracle-mutant reason=pixel-mismatch offset=0x000257fe row=239 column=319 expected=0x7e56 actual=0x7e57
```

The harness positive run prints:

```text
descriptor width=320 height=240 stride=640 format=1 valid=1 length=153600 vram_offset=0x00000000 source_revision=38405 retired=153641
PASS: original test card writes the declared RGB565 frame and four framebuffer registers
```

The tier contract now prints:

```text
PASS: tier_contract portable=58 local_toolchain=22 controls=31/31 rejected configure=portable:58 full:80
```

## Task Commits

Each task was committed atomically:

1. **Task 1: Run the admitted card end-to-end and compare every byte to the oracle** - `e4d4b50` (test)
2. **Task 2: Exercise the named negative controls and assert their distinct reasons** - `5590178` (test)
3. **Task 3: Register both suites and move the inventory and control-ledger pins in one commit** - `f1dbabb` (test)

**Plan metadata:** committed with the SUMMARY (docs: complete plan)

## Files Created/Modified

- `tests/test_pvr_test_card_contract.py` — oracle/guest generation, `run_harness`/`control` helpers, the descriptor-first positive journey, the independent dump compare, and the nine named controls.
- `CMakeLists.txt` — `pvr_test_card_provenance` and `pvr_test_card_contract` `add_test` entries with a shared 60-second timeout; the `db-pvr-testcard` target itself was not touched.
- `tests/required-suites.json` — both names in `required` and `portable`; 80 required, 58 portable, 22 local-toolchain.
- `tests/test_scene_qualification.py` — both names in the expected and portable sets; counts moved to 80/58/22.
- `tests/required-controls.json` — 23 new entries (provenance PASS + 12 controls, contract PASS + 9 controls) and the updated `tier_contract` line.
- `tools/verification.py` — one appended `LEDGER_PINS` element (digest `cb5e4b74…`, 659 entries).
- `docs/verification.md` — the inventory sentence now says 80 suites: 58 portable and 22 local-toolchain.

## Decisions Made

- Read the workpoint, source revision and `vram_offset` from the manifest rather than hard-coding them in the suite, keeping one identity shared with the harness.
- Kept the harness byte compare and the suite's independent dump compare as two separate checks, so neither can mask a defect in the other.
- Asserted the truncation distinction both ways: `fill-truncated` must not appear as `pixel-mismatch`, and `pixel-mismatch` must not appear as `fill-truncated`.
- Moved all inventory, tier-contract and ledger-pin sites in the Task 3 commit, as the phase context's "costly" reversibility requires.

## Deviations from Plan

None - plan executed exactly as written. The admitted source (`tests/test_pvr_test_card.c`), the manifest and the provenance suite were not edited; the harness's `--oracle`, `--dump`, `--wrong-stride` and seven mutant flags all behaved as Plan 28-03 documented.

## Issues Encountered

- The mandated PASS line says "eight named negative controls" while the suite exposes nine `CONTROL` lines (seven required negatives plus the malformed-fixture and oracle-mutant controls). The exact mandated line is printed and ledgered; the ninth line is an additional assertion rather than a separate required control.
- No harness defect was exposed, so no manifest digest or `REVIEWED_MANIFEST_SHA256` re-pin was needed.
- `roadmap.update-plan-progress 28` declined with `missing_phase_details` because ROADMAP.md has no phase-level progress row the tool can write; the 28-04 checkbox and the `4/5` plans cell were updated manually.

## Known Stubs

None.

## Threat Flags

None - no new network endpoint, auth path, file-access pattern or trust-boundary schema change was introduced. The suite bounds its subprocesses with timeouts and treats the oracle as exact-length input.

## User Setup Required

None - no external service configuration required.

## Next Phase Readiness

- Plan 28-05 can rely on the portable contract proof and the registered inventory; the two suites are part of the canonical 58-suite portable tier.
- The control ledger is re-pinned at 659 entries; any later ledger change must append a new `LEDGER_PINS` element in the same commit.
- No `src/`, `include/`, `loader/`, scene fixture, scene encoder or interactive guest file was touched.

---

*Phase: 28-visible-result-native-scene-host-and-pvr-test-card*
*Completed: 2026-12-10*

## Self-Check: PASSED
