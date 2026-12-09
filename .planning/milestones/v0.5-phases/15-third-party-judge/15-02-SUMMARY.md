---
phase: 15-third-party-judge
plan: "02"
subsystem: verification
tags: [vector-lane, sha256-pin, bus-seam, exclusion-ledger, stop-gate]

requires:
  - phase: 15-01
    provides: control ledger pin, mutant baseline, throughput baseline
provides:
  - hash-pinned vector lane (fetch, verify, census, judge) and manifest of 167 integer files
  - ledger of seven first-match exclusion rules with manual citations and per-file counts for 48 forms
  - private db_internal.h with a NULL-by-default bus seam on the unsplit Core
  - db-vector-judge harness (bounded reader, predicates, census, judge)
  - SSR load fix (manual-derived literal, then the Core change) and 15-STOP-GATE.md with outcome PASSED
affects: [15-03, 15-04, 15-05, 15-06, 15-07]

actuals:
  tokens: 60000
  tasks: 3
  commits: 7

plan_head_before: eef2846019e42c26d8beca051ff0f9a790e33a88
plan_head_after: 38a18e3371e895b392bd7c82b57dfa246442bd5c
commits: 7

tech-stack:
  added: []
  patterns:
    - "Rules and counts committed from inputs only, before the Core runs a vector"
    - "Bus seam: alignment and privilege above, RAM and map below; write values masked to the access width"

key-files:
  created:
    - tools/vectors.py
    - scripts/check-vectors.sh
    - tests/fixtures/sh4/vector_manifest.json
    - tests/fixtures/sh4/vector_ledger.json
    - tests/vector_judge.c
    - src/db_internal.h
    - .planning/phases/15-third-party-judge/15-STOP-GATE.md
  modified:
    - src/dreamblast.c
    - CMakeLists.txt
    - tests/test_timer_metadata.py
    - tests/test_paced_metadata.py

key-decisions:
  - "Fourth lane action census (read-only, no network) so rules and counts are fixed from inputs first"
  - "Rights basis is a fixed project-authored sentence in the manifest; no rights inferred from the upstream notice"
  - "Stopped at the pre-written SSR gate with no Core edit and no rule from a Core result; resolved by the recorded decision: LDC and LDC.L to SSR store the source word unchanged (manual section 9.50), literals written and shown failing first"

requirements-completed: []

coverage:
  - id: D1
    description: "One local command fetches the 167 pinned integer files into ignored build-vectors/ and verifies each by raw size and SHA-256; the manifest was written only after the 233 downloads matched the locked combined digest"
    requirement: "JUDGE-01"
    verification:
      - kind: other
        ref: "python3 -I tools/vectors.py fetch --bootstrap (PASS: vectors bootstrap files=167 of 233)"
        status: pass
      - kind: other
        ref: "python3 -I tools/vectors.py verify (PASS: vectors verify files=167)"
        status: pass
    human_judgment: false
  - id: D2
    description: "Absent or empty corpus, zero-byte, short, long and changed files are refused with named reasons; a refused install leaves no file at a final name"
    requirement: "JUDGE-01"
    verification:
      - kind: other
        ref: "scratch checks of check_file and install_verified on a cloned corpus (missing_corpus, truncated_file, altered_file, missing_file)"
        status: pass
    human_judgment: false
  - id: D3
    description: "Exclusion rules, citations and per-file admitted and excluded counts for all 48 decoded forms were committed from inputs before the Core ran a vector; census enforces the ledger and the census-derived unjudged list"
    requirement: "JUDGE-02"
    verification:
      - kind: integration
        ref: "python3 -I tools/vectors.py census (PASS: vectors census files=48; unjudged_mismatch and count_drift refused on scratch ledgers)"
        status: pass
    human_judgment: false
  - id: D4
    description: "Shipped library with a NULL bus keeps existing behavior: portable check passes, all 35 mutant result and first failing lines unchanged, public header and guest recipes equal the v0.4 tag"
    requirement: "JUDGE-03"
    verification:
      - kind: integration
        ref: "DREAMBLAST_BUILD_DIR=build-p15-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable"
        status: pass
      - kind: integration
        ref: "grep -E '^(MUTANT|FIRST-FAILURE) ' build-p15-portable/evidence/ctest.xml | diff - 15-MUTANT-BASELINE.txt"
        status: pass
    human_judgment: false
  - id: D5
    description: "Admitted vectors of the 48 decoded forms agree with the Core in registers and every memory access"
    requirement: "JUDGE-02"
    verification:
      - kind: integration
        ref: "python3 -I tools/vectors.py judge --harness <portable, Release and sanitizer harness> (PASS: vectors judge files=48, 14,038 admitted vectors, every file failed=0)"
        status: pass
    human_judgment: false

duration: about 3h plus about 1h for the SSR resolution
completed: 2026-12-01
status: complete
---

# Phase 15 Plan 02: Stop Gate Summary

**Hash-pinned vector lane, manual-cited exclusion ledger and a NULL-by-default bus seam on the unsplit Core; all 48 decoded forms agree with every one of the 14,038 admitted vectors and the gate is PASSED after the SSR load decision.**

The plan is complete. The gate first stopped at the pre-written SSR rule; the recorded decision (`15-DECISION-SSR.md`) was applied and Task 3 ran: both full checks and the lane under the portable, Release and sanitizer harnesses pass. See `15-STOP-GATE.md`.

## Accomplishments

- **Fetch and verify.** `tools/vectors.py` has `fetch`, `verify`, `census` and `judge`; only `fetch` uses the network (HTTPS, 20 s timeout, 394001-byte read cap, `vector-fetch/1` as the only identifying header, hash check before an atomic rename). The one-time `--bootstrap` downloaded all 233 files and matched the locked combined digest (`9f498d4f...b253`) before giving any file a final name or writing the manifest. The manifest lists the 167 integer files with sizes and SHA-256 values and a fixed `rights_basis` sentence. Names must match `[01a-z]{16}_sz[01]_pr[01].json.bin` and nothing else.
- **Format metadata confirmed on the fetched files** and committed as reader constants: record size field H'314, state blocks H'11C with ids 1 and 2, cycles block H'BC with ids 3 and 4, opcodes block H'1C with id 4. The layout read through a summarising fetcher in research was exact.
- **Ledger.** Seven first-match rules, each with a manual citation (SH-4 Software Manual REJ09B0318-0600 Rev. 6.00 sections read directly: 5.6.2 (6), (7), (9), 9.6, 9.50, 9.79, 9.92, 9.100, 2.2.2, 2.2.4; the project's already recorded SH7750 manual sections where it had them). None was dropped for a zero count; the census-derived unjudged list is empty; 0 PC-relative literals exceed 32 bits. Total admitted 14,038 of 24,000 over 48 files.
- **Seam.** `src/db_internal.h` (private, uninstalled) holds the machine layout, `DB_MEMORY_BUS` and `db_bus`; the six access sites go through `guest_fetch`, `guest_resolve`, `guest_read`, `guest_write`, `guest_literal`. With a NULL bus behavior is identical (portable check passes, 35 mutant lines and 35 first-failure lines equal the baseline, public header and the five recipe files equal v0.4). Core lines in `src/` and `include/`: 1,385 (v0.4: 1,317).
- **Harness.** `db-vector-judge` reads exactly 394,000 bytes in 500 records of 788, checks every header before indexing, classifies by first-match predicate over inputs only, and in judge mode sets private state, answers fetch and data accesses from the record, runs 4 instructions and reports the first failing reason in the fixed order. Failures print file, index, reason and field only.

## The stop and its resolution

All 253 admitted `LDC Rm,SSR` vectors and all 48 admitted `LDC.L @Rm+,SSR` vectors first disagreed in field `ssr` and nowhere else: the corpus stores the source unmasked and the Core masked SSR (the model choice `ssr-masked-on-ldc`). The manual operation lines (REJ09B0318-0600 Rev. 6.00 section 9.50, pages 313-314) read `SSR=R[m]` and `SSR=Read_Long(R[m])` with no mask, so no citable rule could exclude them. The decision (`15-DECISION-SSR.md`): store the source unmasked. Applied in order: manual-derived literals (the old literal replaced by `ssr-ldc-operation` and `ssr-load-stored-unmasked`, which states that hardware reserved-bit readback is not documented) with digest pins updated, shown failing (`forms reason=mismatch:ldcl_ssr observed=0x700083F3`), then the two-line Core change, then every check. No rule, count or vector changed; RTE, SPC, VBR, SR loads and the public header are untouched. Core is 1,385 lines (limit 2,517, phase warning 1,567).

## Task Commits

1. **Task 1: corpus admitted, rules and counts fixed from inputs** - `94f5e0f` (feat)
2. **Task 2: seam and judge mode (stopped on ldc-ssr, 2 of 3 first-cut forms pass)** - `36684e3` (feat)
3. **Task 3 (stopped, then resolved)** - stop recorded `b5f3e61` and `ee2f8f3`; decision `22840ad`; literals `a10dbc3` (test); Core change `38a18e3` (fix); gate record and this summary (docs)

## Deviations from Plan

### Auto-fixed Issues

None needed beyond the plan's own text. Choices where the plan left room:

- Name pattern fitted to the observed names after a listing-only fetch (`fetch --bootstrap --list-only`, added so the pattern is fitted before any download). It prints only file names.
- Census gained `--print` (no ledger comparison) so the ledger could be assembled from census output by a scratch script kept outside the repository.
- A field `combined_files` (233) was added to the manifest beside the locked digest so the 167-entry file list and the 233-file digest are not confused.
- Task 2 was committed although the three first-cut forms did not all pass: the seam, harness and lane are valid under any owner decision, and the failing form is recorded in the gate record.

**Total deviations:** 0 auto-fixed rules; 4 recorded choices above.

## Issues Encountered

- The two SSR files disagreed (resolved above). Nothing else disagreed.
- The SH-4 Software Manual download URL on the vendor site serves the PDF directly; it was read in a scratch directory outside the repository, with a generic user agent.

## Known Stubs

None.

## Threat Flags

None beyond the plan's register: the new network surface is the bounded, hash-pinned `fetch` action; the C reader checks the exact file size and every header before indexing.

## Verification results

Census 48 files; judge 48 files, 14,038 admitted vectors, all agree, on the portable, Release and sanitizer harnesses; portable check, full Release check and full sanitizer check pass (42 of 42 tests each for the full checks); all 35 mutant result lines and 35 first-failure lines equal `15-MUTANT-BASELINE.txt` under all three builds; `git diff v0.4 -- include` is empty. Not run: native lane, toolchain bootstrap, guest rebuild (not part of this plan). Suite registration is plan 15-03.

## Self-Check: PASSED

- Created files exist: `tools/vectors.py`, `scripts/check-vectors.sh`, `tests/vector_judge.c`, `src/db_internal.h`, both fixtures, `15-STOP-GATE.md`.
- Commits `94f5e0f`, `36684e3`, `b5f3e61` are ancestors of HEAD.
- Nothing is tracked under `build-vectors/`; the public text scan passes.
- Commits `a10dbc3` and `38a18e3` are ancestors of HEAD.

---
*Phase: 15-third-party-judge*
*Completed: 2026-12-01*
