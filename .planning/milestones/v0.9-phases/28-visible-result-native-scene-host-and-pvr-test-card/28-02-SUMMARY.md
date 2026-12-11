---
phase: 28-visible-result-native-scene-host-and-pvr-test-card
plan: 02
subsystem: native-evidence
tags: [pvr, test-card, rgb565, oracle, frozen-spec, provenance, python-stdlib]

# Dependency graph
requires:
  - phase: 28-visible-result-native-scene-host-and-pvr-test-card
    provides: the phase context and research that lock the card geometry, palette words and sentinel
provides:
  - frozen `tests/fixtures/sh4/test_card_pattern.json` (schema 1, 320x240 RGB565 LE, 640-byte stride, 153,600 bytes, eight 30-row bars, sentinel `(319,239)=0x7e57`)
  - independent `tools/test_card_oracle.py` that emits the exact 153,600-byte expected frame from the spec alone
  - spec SHA-256 `215583e7…b69613` and oracle output SHA-256 `2b74b7d8…433c7e` for the Plan 28-03 admission manifest
affects: [28-03, 28-05]

actuals:
  tokens: 1583
  tasks: 2
  commits: 2
  plan_head_before: 4fe671eca9f60e9e5855b0407e0341b569f27c3e
  plan_head_after: 4efe95ab27b7e22e257c5b23dc13d8ff93f0cb63

tech-stack:
  added: []
  patterns:
    - freeze the pattern spec and its expected-frame generator before any guest source, so the spec's adding commit can be an ancestor of the guest's
    - keep the oracle standard-library only and open only the spec and the output path; reject duplicate keys, non-finite numbers, oversized input and wrong shapes before writing anything

key-files:
  created:
    - tests/fixtures/sh4/test_card_pattern.json
    - tools/test_card_oracle.py
  modified: []

key-decisions:
  - "The frozen spec is a strict JSON object with schema 1, the exact 320x240 RGB565 LE mode, vram_offset 0, eight bars of 30 rows in the locked white/yellow/cyan/green/magenta/red/blue/black order, and the sentinel `(319,239)=0x7e57` marked written_last."
  - "The oracle is a pure function of the spec: `build_frame` repeats each bar's little-endian word across its 30 rows and replaces the sentinel pixel last; it never reads the guest, its binary or any manifest."
  - "Validation requires integer (non-boolean) schema, mode and row fields in addition to the listed checks, so a `true` schema or `30.0` rows cannot pass as the declared values."

patterns-established:
  - "Frozen-spec-first evidence: commit the pattern spec and oracle before the guest, record both digests, and let the later provenance suite pin them."
  - "Bounded oracle CLI: 1 MiB read, duplicate-key and non-finite refusal, exact-shape validation, and no output directory or file until validation succeeds."

requirements-completed: [VIS-03]

coverage:
  - id: D1
    description: "The frozen spec strict-parses with the exact mode, eight locked bars of 30 rows and the sentinel `(319,239)=0x7e57`; the oracle emits exactly 153,600 bytes with the correct bar words and sentinel."
    requirement: VIS-03
    verification:
      - kind: unit
        ref: "python3 -I tools/test_card_oracle.py --spec tests/fixtures/sh4/test_card_pattern.json --output /tmp/p28-test-card-oracle.bin"
        status: pass
      - kind: unit
        ref: "struct/byte assertions over the 153,600-byte frame: bar words at rows 0/30/210 and sentinel at offset 153,598"
        status: pass
    human_judgment: false
  - id: D2
    description: "The oracle refuses missing, malformed, duplicate-key, non-finite, oversized and wrong-shape specs with a non-zero exit and no output, and its source contains no guest source, manifest, guest-binary or 64-hex digest reference."
    requirement: VIS-03
    verification:
      - kind: unit
        ref: "21 malformed-input controls plus a missing-path control, each exit non-zero with no output file"
        status: pass
      - kind: unit
        ref: "oracle source scan for guest source/manifest/binary strings and 64-hex digests"
        status: pass
    human_judgment: false

duration: 2min
completed: 2026-12-10
status: complete
---

# Phase 28 Plan 02: Frozen Pattern Spec and Independent Oracle Summary

**Frozen eight-bar RGB565 pattern spec plus a standard-library oracle that emits the exact 153,600-byte expected frame, including the `(319,239)=0x7e57` sentinel**

## Performance

- **Duration:** 2 min
- **Started:** 2026-12-10T18:09:04Z
- **Completed:** 2026-12-10T18:10:34Z
- **Tasks:** 2
- **Files modified:** 2 (created)

## Accomplishments

- Froze `tests/fixtures/sh4/test_card_pattern.json` as strict JSON: schema 1, `rights`, 320×240 RGB565 little-endian, 640-byte stride, 153,600 bytes, `vram_offset` 0, eight bars of exactly 30 rows in the locked order, and the sentinel `(319,239)=0x7e57` written last.
- Authored `tools/test_card_oracle.py` using only the Python standard library; it reads only the spec, validates it strictly, and emits exactly 153,600 bytes with 640-byte rows and the sentinel at offset 153,598.
- Verified the eight 30-row spans and the sentinel bytes directly against the emitted frame.
- Hardened the CLI so a missing, malformed, duplicate-key, non-finite, oversized, non-object or wrong-shape spec exits non-zero and writes no output file; the output directory and file are created only after validation succeeds.
- Ran 21 malformed-input controls plus a missing-path control; all were refused with no output.
- Confirmed the oracle source contains no guest source path, no admission-manifest path, no guest-binary name and no 64-hex digest, keeping the expected frame independent of the guest.

## Recorded Freeze Identity (for Plan 28-03)

| Artifact | SHA-256 |
|----------|---------|
| `tests/fixtures/sh4/test_card_pattern.json` | `215583e75f6052162eecd8452fba3f1c5da77ace81739ab1430a375fa5b69613` |
| Oracle output frame (153,600 bytes) | `2b74b7d8c318ca7fef8a4692e9df1e56de7086ea8db0cff2f06fab55a4433c7e` |

## Task Commits

Each task was committed atomically:

1. **Task 1: Freeze the pattern spec and emit the full oracle frame end-to-end** — `fc20602` (feat)
2. **Task 2: Harden the oracle's input validation and independence, and record the freeze identity** — `4efe95a` (fix)

**Plan metadata:** committed with the SUMMARY (docs: complete plan)

## Files Created/Modified

- `tests/fixtures/sh4/test_card_pattern.json` — frozen eight-bar pattern spec with the exact mode, bar words, rows and sentinel.
- `tools/test_card_oracle.py` — bounded strict parser, `validate_spec`, `build_frame`, and a `--spec`/`--output` CLI that prints the output path, byte count and SHA-256.

## Decisions Made

- Kept the palette words from the research (`0xffff`, `0xffe0`, `0x07ff`, `0x07e0`, `0xf81f`, `0xf800`, `0x001f`, `0x0000`) so the later guest and probe table can agree with the spec.
- Added integer (non-boolean) type checks for schema, mode and row fields; this closes the `true == 1` and `30.0 == 30` gaps without changing the valid spec.
- Left the row-sum check in place as a defensive invariant even though eight bars of 30 rows make it unreachable by construction.

## Deviations from Plan

None - plan executed exactly as written.

## Issues Encountered

None.

## User Setup Required

None - no external service configuration required.

## Next Phase Readiness

- The spec and oracle now exist and are committed before any guest source, so Plan 28-03 can prove the spec's adding commit is an ancestor of the guest's adding commit.
- The two recorded digests are ready for the Plan 28-03 admission manifest (`pattern spec path + SHA-256`, expected-frame SHA-256 as a secondary identity).
- No Core, loader, API, scene fixture or scene provenance file was touched.

---

*Phase: 28-visible-result-native-scene-host-and-pvr-test-card*
*Completed: 2026-12-10*

## Self-Check: PASSED
