---
phase: 28-visible-result-native-scene-host-and-pvr-test-card
plan: 03
subsystem: native-evidence
tags: [pvr, test-card, sh4, word-listing, rgb565, provenance, python-stdlib, cmake]

# Dependency graph
requires:
  - phase: 28-visible-result-native-scene-host-and-pvr-test-card
    provides: the frozen eight-bar pattern spec and the independent oracle (28-02), and the existing scene profile
provides:
  - original 142-word SH-4 test card writing eight 30-row RGB565 bars, the (319,239)=0x7e57 sentinel and the four framebuffer registers with FB_CFG_1 last
  - complete portable harness with descriptor-first ordering, oracle/dump/wrong-stride CLI and six named mutants
  - bounded standard-library encoder and admission manifest pinning source, encoder, spec, oracle, work 153641 and source_revision 38405
  - provenance suite with a reviewed manifest digest and four independence guards
  - the exact PASS and twelve CONTROL lines for the Plan 28-04 inventory pin
affects: [28-04, 28-05]

actuals:
  tokens: 13575
  tasks: 3
  commits: 3
  plan_head_before: 8e70d443691faf2f6fa0dd250ffd2a89a07fa657
  plan_head_after: ba18074

tech-stack:
  added: []
  patterns:
    - derive the workpoint and source revision from the final word listing, then assert both in the harness and the manifest
    - order the descriptor checks shape, stride, vram_offset, source_revision, bytes, retired so a black-bar truncation cannot hide
    - pin the reviewed manifest canonical digest and prove independence by scanning the oracle and agreeing the literal probes both ways

key-files:
  created:
    - tests/test_pvr_test_card.c
    - tools/encode_pvr_test_card.py
    - tests/fixtures/sh4/pvr_test_card.json
    - tests/test_pvr_test_card_fixture.py
  modified:
    - CMakeLists.txt

key-decisions:
  - "The card is a 142-word listing; eight bars of three literal loads and a four-instruction 4800-store loop retire 8*(3+4*4800)=153624 instructions, and the sentinel (3), register stores (12) and BRA/NOP park (2) make CASE_WORK 153641."
  - "Every VRAM/PVR store increments source_revision: 38400 long stores, one word sentinel store and four register stores make 38405, so a shortened fill is visible even where the expected bytes are zero."
  - "The literal pool starts at byte 148 after one unreachable padding word, so every MOV.L @(disp,PC) displacement is a multiple of four and the pool is 4-byte aligned."
  - "The provenance suite prints the canonical lowercase duplicate-key and non-finite control text while still asserting the parser's own error, so the twelve recorded lines match the plan verbatim."

patterns-established:
  - "Descriptor-first full-frame proof: shape, stride, vram_offset and source_revision precede the byte compare, so a truncated black bar is reported as fill-truncated rather than a silent match."
  - "Final-source admission: prove the complete harness end-to-end before the manifest pins the whole-file digest, and re-run the positive journey after any source correction."

requirements-completed: [VIS-02]

coverage:
  - id: D1
    description: "The original word listing writes the declared eight-bar 320x240 RGB565 frame into scene VRAM and sets FB_CFG_2=9, FB_SIZE=0x0013bc9f, FB_ADDR=0 and FB_CFG_1=5 last; the copied frame equals the independent oracle byte-for-byte and the descriptor reports vram_offset 0 and source_revision 38405."
    requirement: VIS-02
    verification:
      - kind: unit
        ref: "build-p28/db-pvr-testcard --fixture /tmp/p28-test-card.bin --oracle /tmp/p28-test-card-oracle.bin --dump /tmp/p28-test-card-dump.bin"
        status: pass
      - kind: unit
        ref: "byte compare of the raw dump against the 153600-byte oracle plus descriptor width=320 height=240 stride=640 format=1 valid=1 length=153600 vram_offset=0x00000000 source_revision=38405 retired=153641"
        status: pass
    human_judgment: false
  - id: D2
    description: "The manifest admits the exact source, encoder, recipe, case, spec, oracle and rights posture against a pinned canonical digest, rejects every mutated field and malformed JSON, and enforces the four independence guards."
    requirement: VIS-02
    verification:
      - kind: unit
        ref: "python3 -I tests/test_pvr_test_card_fixture.py /bin/true"
        status: pass
      - kind: unit
        ref: "twelve named CONTROL refusals plus the PASS line"
        status: pass
    human_judgment: false

duration: 11min
completed: 2026-12-10
status: complete
---

# Phase 28 Plan 03: Original Test Card, Encoder, Manifest and Provenance Summary

**Original 142-word SH-4 test card writing eight RGB565 bars plus the 0x7e57 sentinel and four framebuffer registers, proved byte-for-byte against the frozen oracle and admitted by a pinned provenance suite**

## Performance

- **Duration:** 11 min
- **Started:** 2026-12-10T18:11:54Z
- **Completed:** 2026-12-10T18:22:46Z
- **Tasks:** 3
- **Files modified:** 5 (4 created, 1 modified)

## Accomplishments

- Authored the original 142-word listing: eight bars in the locked order, each loading a duplicated RGB565 word, its VRAM start and 4800 into R1/R0/R2 and running `MOV.L R1,@R0; ADD #4,R0; DT R2; BF`; then the sentinel `0x7e57` at `(319,239)` with `MOV.W`; then `FB_CFG_2`, `FB_SIZE`, `FB_ADDR` and `FB_CFG_1` last; then a `BRA ./NOP` park.
- Derived `CASE_WORK` 153,641 and `source_revision` 38,405 from the final listing and re-asserted both in the harness, the manifest and the provenance suite.
- Built the complete harness with the descriptor-first order shape, stride, `vram_offset`, `source_revision`, bytes, retired; the positive run copies 153,600 bytes and its raw dump equals the oracle byte-for-byte.
- Exercised every named control: wrong pixel, wrong address, truncated fill, refused tuple, missing output, guest fault and wrong stride each report their distinct reason.
- Added the bounded standard-library encoder and the admission manifest pinning the source, encoder, spec, oracle, register tuple, workpoint, `vram_offset` 0 and the rights posture.
- Added the provenance suite with a pinned reviewed manifest digest, twelve malformed/mutated refusals and four independence guards (oracle source scan, guest digest scan, literal probes both ways, spec-before-guest ancestry).

## Recorded Lines for Plan 28-04

The provenance suite prints these lines verbatim:

```text
PASS: pvr_test_card_provenance; exact source/encoder/recipe/case/spec/rights admission, independence guards and malformed-input refusals
CONTROL source-digest refused: test card source digest mismatch
CONTROL encoder-digest refused: test card encoder digest mismatch
CONTROL case-digest refused: case digest mismatch: case_pvr_test_card_words
CONTROL rights refused: test card rights policy changed
CONTROL spec-digest refused: pattern spec digest mismatch
CONTROL expectation refused: independent test card expectation changed
CONTROL oracle-reference refused: oracle source names the guest source
CONTROL guest-digest-literal refused: guest source contains a 64-hex digest
CONTROL literal-probe refused: palette word missing from the C probe table
CONTROL freeze-order refused: spec commit does not precede the guest commit
CONTROL duplicate-key refused: duplicate manifest key: schema
CONTROL non-finite refused: non-finite manifest number: NaN
```

The harness prints:

```text
descriptor width=320 height=240 stride=640 format=1 valid=1 length=153600 vram_offset=0x00000000 source_revision=38405 retired=153641
PASS: original test card writes the declared RGB565 frame and four framebuffer registers
```

## Task Commits

Each task was committed atomically:

1. **Task 1: Author the complete card harness and the CMake target** - `853bcd8` (feat)
2. **Task 2: Add the bounded encoder, prove the harness end-to-end and author the manifest** - `a5ee32e` (feat)
3. **Task 3: Add the provenance suite with the reviewed pin and independence guards** - `ba18074` (test)

**Plan metadata:** committed with the SUMMARY (docs: complete plan)

## Files Created/Modified

- `tests/test_pvr_test_card.c` — 142-word original listing, `CASE_WORK`/`CASE_SOURCE_REVISION`, probe table, descriptor ordering, oracle/dump/wrong-stride CLI and six mutants.
- `CMakeLists.txt` — the `db-pvr-testcard` target with `dreamblast_core` and `db_strict`; no `add_test` (Plan 28-04 owns the registrations).
- `tools/encode_pvr_test_card.py` — bounded stdlib encoder for the single reviewed case name.
- `tests/fixtures/sh4/pvr_test_card.json` — admission manifest mirroring `scene_framebuffer.json`'s shape.
- `tests/test_pvr_test_card_fixture.py` — strict admission, pinned digest, twelve controls and four independence guards.

## Decisions Made

- Fixed the literal pool at byte 148 behind one unreachable padding word so every PC-relative displacement is a multiple of four and the pool is aligned.
- Ran the positive journey end-to-end before authoring the manifest, so the pinned source digest is the final one.
- Kept the sentinel write after all eight fills and `FB_CFG_1` last, matching the frozen spec and the declared register row.

## Deviations from Plan

None - plan executed exactly as written. One plan-text inconsistency: Task 3's action asked for the guest source, CMake target, encoder and manifest to be committed together with the provenance suite, but Tasks 1 and 2 already committed those files atomically per the task commit protocol. The ancestry guard still sees the guest source's adding commit (`853bcd8`), so the intended guarantee holds.

## Issues Encountered

- The first structural verify rejected the listing because the array's trailing comma produced an empty token; removed the trailing comma and the verify passed.
- The first oracle read reused the 65,536-byte fixture bound; the oracle path now uses its own exact 153,600-byte bounded read and reports `fixture-identity` on any other length.

## User Setup Required

None - no external service configuration required.

## Next Phase Readiness

- Plan 28-04 can register `db-pvr-testcard`, the provenance suite and the contract suite and add the recorded PASS/CONTROL lines to the inventory and ledger pins.
- The guest source, manifest and provenance suite are final; any later edit to them is a coordinated re-pin of `REVIEWED_MANIFEST_SHA256`.
- No `src/`, `include/`, `loader/`, scene fixture, scene encoder or interactive guest file was touched.

---

*Phase: 28-visible-result-native-scene-host-and-pvr-test-card*
*Completed: 2026-12-10*

## Self-Check: PASSED
