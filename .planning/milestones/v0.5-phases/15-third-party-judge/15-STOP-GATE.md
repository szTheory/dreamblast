# Phase 15 stop gate record

**Outcome: PASSED.** All 48 decoded integer forms agree with every admitted vector, including every memory
access: 14,038 admitted vectors of 24,000, none disagreeing. The one earlier stop (the two SSR load forms, `ldc-ssr`
and `ldc-l-ssr`, which disagreed in field `ssr` only) was resolved by the recorded decision in
`15-DECISION-SSR.md`: those loads now store the source word unchanged, as the manual operation text reads. No
exclusion rule was created, no pinned file or vector count changed and no vector was withdrawn.

Phase 16 may start only after the remaining Phase 15 plans and the suites they register pass. Plan 15-03 may start.

## How the stop was resolved

1. The expectation was rewritten first, from the manual operation lines (SH-4 Software Manual REJ09B0318-0600
   Rev. 6.00 section 9.50, pages 313-314: `SSR=R[m]`, `SSR=Read_Long(R[m])`; the SR forms carry the 0x700083F3
   mask), replacing the model-choice literal. The literal says plainly that what SSR reserved bits read back as on
   hardware is not documented there. Digest pins that cover the literal file and two suite tables were updated in
   the same commit (the system fixture digests and its reviewed pin, with the earlier value noted in the test).
2. Against the unchanged Core the updated suite failed: `tests/test_system_state.c:1091: forms
   reason=mismatch:ldcl_ssr observed=0x700083F3`.
3. Only then the Core changed: the two SSR stores no longer apply the SR mask (two lines in `src/dreamblast.c`).
   SR loads, RTE, SPC, VBR and every other form are untouched. The verification note in `docs/verification.md`
   was updated to say the same.
4. The suite, census, the 48-file judge lane, the portable check and both full checks were rerun (below).

## What was done

- Fetch and verify: all 233 files of the pinned commit were downloaded through `tools/vectors.py fetch --bootstrap`
  and matched the locked combined digest before any file was given its final name or any manifest was written.
  The manifest lists the 167 integer files (175 files not starting with 1111, less the 8 FPUL and FPSCR
  transfer encodings). `verify` prints `PASS: vectors verify files=167`; an absent directory fails with
  `missing_corpus`; a zero-byte file, one byte fewer, one byte more and one changed byte fail as
  `truncated_file`, `truncated_file`, `altered_file` and `altered_file`; a download with wrong bytes leaves no
  file at a final name.
- Rules, citations and counts (`tests/fixtures/sh4/vector_ledger.json`) were committed (commit `94f5e0f`) before
  `src/db_internal.h` existed and before the Core ran any vector.
- Seam (commit `36684e3`): private `src/db_internal.h` with `db_bus` and a NULL-by-default `bus` pointer; six
  access sites routed through `guest_fetch`, `guest_resolve`, `guest_read`, `guest_write` and `guest_literal`;
  alignment and privilege checks stay above the seam. The public header equals the v0.4 tag, no guest recipe
  file changed, and all 35 mutant result lines and 35 first failing lines equal `15-MUTANT-BASELINE.txt`.
  The portable check passes with the seam.

## Planning decisions recorded

1. The lane has a fourth action, `census`, beside the locked `fetch`, `verify` and `judge`. It is read-only,
   makes no network use and exists because the locked order requires rules, citations and counts to be fixed
   from inputs before the Core first runs a vector. It is not a second source of truth: `judge` enforces the
   same counts.
2. Rights basis: corpus use is fetch-only under the owner's 2026-12-01 decision, with hash-pinned files. The
   research caveat stands: a permissive top-level repository notice does not settle every file, and the
   generator's lineage is a legal question this phase does not decide. No rights are inferred from the
   top-level licence, nothing from the corpus is committed, and no downloaded content is recorded in this
   record, the manifest or the ledger. The manifest carries a fixed, project-authored `rights_basis` sentence.

## Combined digest check at bootstrap

Matched the locked value (233 files). No other integrity check was used.

## Rule precedence (first match, over opcode and initial state only)

1. `trapa-no-entry`
2. `privileged-in-user`
3. `enters-user-mode`
4. `rte-slot-old-bank`
5. `unaligned-fetch`
6. `unaligned-data`
7. `self-branch`

Candidates dropped for a zero census count: none. Unjudged forms (a decoded form with no vector file in the
manifest): none. PC-relative literals whose address exceeds 32 bits: 0 records. Each rule carries a manual
citation (SH-4 Software Manual REJ09B0318-0600 Rev. 6.00, plus R01UH0456EJ0702 Rev. 7.02 where the project
already cited it) in the ledger.

## Per-file result

Counts are input counts from the committed ledger; the last column is the judge result of the admitted vectors.
Total of admitted vectors over the 48 files: 14,038 of 24,000; all 14,038 agree (`failed=0` in every file).
This is not a count of vectors tested against hardware.

| # | File pattern | Form | Admitted | Excluded by rule | Result |
|---|---|---|---|---|---|
| 1 | 1110nnnniiiiiiii_sz0_pr0 | mov-imm | 500 | none | agrees |
| 2 | 0111nnnniiiiiiii_sz0_pr0 | add-imm | 500 | none | agrees |
| 3 | 0110nnnnmmmm0011_sz0_pr0 | mov | 500 | none | agrees |
| 4 | 0011nnnnmmmm1100_sz0_pr0 | add | 500 | none | agrees |
| 5 | 0010nnnnmmmm1000_sz0_pr0 | tst | 500 | none | agrees |
| 6 | 11001000iiiiiiii_sz0_pr0 | tst-imm | 500 | none | agrees |
| 7 | 11001001iiiiiiii_sz0_pr0 | and-imm | 500 | none | agrees |
| 8 | 0100nnnnmmmm1101_sz0_pr0 | shld | 500 | none | agrees |
| 9 | 0010nnnnmmmm0000_sz0_pr0 | mov-b-store | 500 | none | agrees |
| 10 | 0010nnnnmmmm0001_sz0_pr0 | mov-w-store | 252 | unaligned-data 248 | agrees |
| 11 | 0010nnnnmmmm0010_sz0_pr0 | mov-l-store | 122 | unaligned-data 378 | agrees |
| 12 | 0001nnnnmmmmdddd_sz0_pr0 | mov-l-store-disp | 117 | unaligned-data 383 | agrees |
| 13 | 0010nnnnmmmm0110_sz0_pr0 | mov-l-store-predec | 119 | unaligned-data 381 | agrees |
| 14 | 0110nnnnmmmm0000_sz0_pr0 | mov-b-load | 500 | none | agrees |
| 15 | 0110nnnnmmmm0001_sz0_pr0 | mov-w-load | 241 | unaligned-data 259 | agrees |
| 16 | 0110nnnnmmmm0010_sz0_pr0 | mov-l-load | 128 | unaligned-data 372 | agrees |
| 17 | 0110nnnnmmmm0110_sz0_pr0 | mov-l-load-postinc | 138 | unaligned-data 362 | agrees |
| 18 | 0110nnnnmmmm1100_sz0_pr0 | extu-b | 500 | none | agrees |
| 19 | 0110nnnnmmmm1101_sz0_pr0 | extu-w | 500 | none | agrees |
| 20 | 1001nnnndddddddd_sz0_pr0 | mov-w-pcrel | 500 | none | agrees |
| 21 | 1101nnnndddddddd_sz0_pr0 | mov-l-pcrel | 500 | none | agrees |
| 22 | 0100nnnn00010000_sz0_pr0 | dt | 500 | none | agrees |
| 23 | 10001011dddddddd_sz0_pr0 | bf | 500 | none | agrees |
| 24 | 10001001dddddddd_sz0_pr0 | bt | 500 | none | agrees |
| 25 | 10001111dddddddd_sz0_pr0 | bf-s | 498 | self-branch 2 | agrees |
| 26 | 1010dddddddddddd_sz0_pr0 | bra | 500 | none | agrees |
| 27 | 0100mmmm00101011_sz0_pr0 | jmp | 249 | unaligned-fetch 251 | agrees |
| 28 | 0000000000001001_sz0_pr0 | nop | 500 | none | agrees |
| 29 | 0100mmmm00001110_sz0_pr0 | ldc-sr | 111 | privileged-in-user 260, enters-user-mode 129 | agrees |
| 30 | 0100mmmm00101110_sz0_pr0 | ldc-vbr | 249 | privileged-in-user 251 | agrees |
| 31 | 0100mmmm00111110_sz0_pr0 | ldc-ssr | 253 | privileged-in-user 247 | agrees |
| 32 | 0100mmmm01001110_sz0_pr0 | ldc-spc | 243 | privileged-in-user 257 | agrees |
| 33 | 0100mmmm00000111_sz0_pr0 | ldc-l-sr | 29 | privileged-in-user 242, enters-user-mode 127, unaligned-data 102 | agrees |
| 34 | 0100mmmm00100111_sz0_pr0 | ldc-l-vbr | 69 | privileged-in-user 261, unaligned-data 170 | agrees |
| 35 | 0100mmmm00110111_sz0_pr0 | ldc-l-ssr | 48 | privileged-in-user 259, unaligned-data 193 | agrees |
| 36 | 0100mmmm01000111_sz0_pr0 | ldc-l-spc | 58 | privileged-in-user 262, unaligned-data 180 | agrees |
| 37 | 0000nnnn00000010_sz0_pr0 | stc-sr | 260 | privileged-in-user 240 | agrees |
| 38 | 0000nnnn00100010_sz0_pr0 | stc-vbr | 242 | privileged-in-user 258 | agrees |
| 39 | 0000nnnn00110010_sz0_pr0 | stc-ssr | 248 | privileged-in-user 252 | agrees |
| 40 | 0000nnnn01000010_sz0_pr0 | stc-spc | 231 | privileged-in-user 269 | agrees |
| 41 | 0000nnnn00111010_sz0_pr0 | stc-sgr | 247 | privileged-in-user 253 | agrees |
| 42 | 0100nnnn00000011_sz0_pr0 | stc-l-sr | 62 | privileged-in-user 248, unaligned-data 190 | agrees |
| 43 | 0100nnnn00100011_sz0_pr0 | stc-l-vbr | 49 | privileged-in-user 238, unaligned-data 213 | agrees |
| 44 | 0100nnnn00110011_sz0_pr0 | stc-l-ssr | 56 | privileged-in-user 243, unaligned-data 201 | agrees |
| 45 | 0100nnnn01000011_sz0_pr0 | stc-l-spc | 77 | privileged-in-user 248, unaligned-data 175 | agrees |
| 46 | 0100nnnn00110010_sz0_pr0 | stc-l-sgr | 70 | privileged-in-user 246, unaligned-data 184 | agrees |
| 47 | 11000011iiiiiiii_sz0_pr0 | trapa | 0 | trapa-no-entry 500 | agrees |
| 48 | 0000000000101011_sz0_pr0 | rte | 72 | privileged-in-user 235, enters-user-mode 128, rte-slot-old-bank 65 | agrees |

## The earlier disagreement (resolved)

- Files: `0100mmmm00111110` (`ldc-ssr`) and `0100mmmm00110111` (`ldc-l-ssr`); field `ssr` only; 301 admitted vectors
  (253 and 48) before the change, none after.
- Decision: `15-DECISION-SSR.md` (store the source unmasked). The manual does not say what SSR reserved bits read
  back as on hardware; that stays an unknown.

## Not run

- No native lane, toolchain bootstrap or guest rebuild ran. Suite registration for the corpus is plan 15-03.

## Final checks

| Check | Result |
|---|---|
| census | `PASS: vectors census files=48` |
| judge, portable harness | `PASS: vectors judge files=48`, all 48 files `failed=0` |
| judge, Release harness (`build-p15`) | `PASS: vectors judge files=48` |
| judge, sanitizer harness (`build-p15-san`) | `PASS: vectors judge files=48` |
| portable check | passes (suite `system_state` and provenance included) |
| full Release check | 42 of 42 tests pass; `PASS: fresh executed evidence validated` |
| full sanitizer check (clang, Debug) | 42 of 42 tests pass; no sanitizer report; `PASS: fresh executed evidence validated` |
| mutants | all 35 result lines and 35 first-failure lines equal `15-MUTANT-BASELINE.txt` under both builds (no anchor moved) |
| public header | `git diff v0.4 -- include` is empty |

## Commands

- `python3 -I tools/vectors.py fetch --bootstrap` (once), then `python3 -I tools/vectors.py fetch`
- `python3 -I tools/vectors.py verify`
- `python3 -I tools/vectors.py census --harness build-p15-portable/db-vector-judge`
- `python3 -I tools/vectors.py judge --harness build-p15-portable/db-vector-judge`
- `DREAMBLAST_BUILD_DIR=build-p15-portable sh scripts/check.sh -DDREAMBLAST_TIER=portable`
- `DREAMBLAST_BUILD_DIR=build-p15 sh scripts/check.sh` (Release), then
  `DREAMBLAST_BUILD_DIR=build-p15-san sh scripts/check.sh -DCMAKE_C_COMPILER=clang -DCMAKE_BUILD_TYPE=Debug -DDREAMBLAST_SANITIZERS=ON`, serially
- `python3 -I tools/vectors.py judge --harness build-p15/db-vector-judge` and the same with `build-p15-san`

## Timings

Census and judge over 48 files: 0.4 s each on the portable and Release harnesses, 4.5 s on the sanitizer
harness. Release check: 27 s of test time. Sanitizer check: 42 s of test time.

## Core size

`src/` and `include/` total 1,385 lines (v0.4: 1,317; the SSR change adds none). Milestone stop 2,517; the phase
warning is 1,567. Headroom: 1,132 lines to the stop, 182 to the phase warning.

## Limit

A pass here would mean agreement with an admitted subset of an emulator-generated corpus; it is never a claim
of hardware accuracy, and the corpus total is never reported as tested.
