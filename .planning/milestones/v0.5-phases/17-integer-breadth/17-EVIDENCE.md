# Phase 17 Integer Breadth Evidence

<!-- BEGIN GENERATED BREADTH EVIDENCE -->

This generated section reconciles the frozen 109-form census to the current decoder, the pinned vector manifest, the result ledger, and the required runtime-control ledger. It contains vector names and counts only; no downloaded vector records or guest programs are included.

## Source identities

- Frozen candidate identity: `14a9bea3b342b81f94fa876d252206f0ec9d2d2e3d949191660bf3223179d18a`.
- Baseline Core: commit `08e79fde00714d0375be34a9cf9cd1c4d0721e79`, SHA-256 `f2f88e470dd7b7dc8a7dc253ec2c4c875150fad517986d1066d7578b13d7ce88`, 1770 lines, 63 decoder rows.
- Current Core inputs: `include/dreamblast/dreamblast.h`, `src/db_cpu.c`, `src/db_internal.h`, `src/dreamblast.c`; SHA-256 `f1ecc39e8c47acc0ae5c5bd3333595dc5744028f9deb626e8a01ec9deae76769`; 2294 lines.
- Evidence implementation source SHA-256: `tools/vectors.py` `b57f3e0dd7c4d5908d9a0edb23711a4f75f0e9484f540b100b010d091abedc3f`, `tools/verification.py` `82c1e5b9db6a06b851d50278e5b0c1936b1f5ac02c8a97322442fd6291c88747`, `tests/vector_judge.c` `0423014d07444cdc429ee00061c6337fa428734ebb677065df009325b95c415a`, `tests/test_vectors.py` `a30f1bc10a7b4e0184c077c454b43ab92e19ed86e0607dd21700e32c41ec534e`, `tests/serial_capture.c` `6a94bed33b6fcc9bdbda60756050dd7139ceee8850eb61ce5a040f7d87169da7`.
- Pinned corpus: [`SingleStepTests/sh4` at `48975cb1a9569abb5a0cba587013ea54edf79100`](https://github.com/SingleStepTests/sh4/tree/48975cb1a9569abb5a0cba587013ea54edf79100); manifest bytes SHA-256 `011a6fda1733827456598bc0b70bdebe4e656dc5abc9eb659bb3cd3bd0871adc`; listed-entry digest `327b2816f49bfa456dbdc2d743862079ee41862d2e8c645f5da8e5b4a5929b35` (167 listed entries).
- Pinned full-upstream digest: `9f498d4f5dad693281c4b380c8ad8b23c4ccf87222f18e25488f9cda8c7fb253` across 233 files.
- Current vector result ledger bytes SHA-256 `eff06f83488ec9868290edc8078a2d0742cc975203d0ef2aef9fd426bdf1fd8b` (151 result files).
- Frozen inventory bytes SHA-256 `558a5072d6426ecf0703fabbe3c673f11b3a32127feb5f415bcdd105162e12e1`.
- Runtime-control ledger bytes SHA-256 `eb0e2ab46af1ab3cf2e054636f26d48bbc827d9b3a8ded703035940c8b16892a` (344 registered controls).

## Counted scope

| Scope | Forms or files | Records | Admitted | Excluded |
| --- | ---: | ---: | ---: | ---: |
| Baseline result-judged forms | 63 files | 31500 | 21041 | 10459 |
| Phase 17 vector-route candidate forms | 88 files | 44000 | 36856 | 7144 |
| Phase 17 input-census-only files | 16 files | 8000 | 4006 | 3994 |
| All result-judged files | 151 files | 75500 | 57897 | 17603 |
| All manifest files, including input-only files | 167 files | 83500 | 61903 | 21597 |

The result-judged rows compare Core outcomes with the admitted subset. Input-census-only rows report the rule classifier and are not Core result judgments. The Phase 17 result-judged set adds 88 candidate files; 16 other candidate files retain input-only census counts. Five candidates have no manifest file: `ldc-sgr`, `ldc-l-sgr`, `pref`, `mac-l`, `mac-w`. The result ledger has one unjudged manifest form, `PREF`; its no-file gap is covered by the manual route and is not unresolved.

## Dispositions by family and route

| Family | Candidates | Vector judged | Manual oracle | Unsupported stop | Latest required runtime group |
| --- | ---: | ---: | ---: | ---: | --- |
| B1 | 17 | 17 | 0 | 0 | GROUP breadth-b1 pass checks=344 |
| B2 | 12 | 12 | 0 | 0 | GROUP breadth-b2 pass checks=989 |
| B3 | 17 | 17 | 0 | 0 | GROUP breadth-b3 pass checks=1182 |
| B4 | 12 | 12 | 0 | 0 | GROUP breadth-b4 pass checks=434 |
| B5 | 7 | 5 | 2 | 0 | GROUP breadth-b5 pass checks=302 |
| B6 | 8 | 8 | 0 | 0 | GROUP breadth-b6 pass checks=181 |
| B7 | 14 | 14 | 0 | 0 | GROUP breadth-b7 pass checks=484 |
| B8 | 13 | 3 | 0 | 10 | GROUP breadth-b8 pass checks=7409 |
| B9 | 9 | 0 | 1 | 8 | GROUP breadth-b9 pass checks=7186 |

Across all families: 88 offline-vector judgments, 3 manual-oracle dispositions, 18 tested-unsupported stops; unresolved candidates: **0**.
Manual-backed forms: `sts-mach`, `sts-macl`, `pref`. Unsupported forms: `ldc-dbr`, `ldc-l-dbr`, `stc-dbr`, `stc-l-dbr`, `ldc-l-rn-bank`, `ldc-rn-bank`, `stc-rn-bank`, `stc-l-rn-bank`, `ldc-sgr`, `ldc-l-sgr`, `mac-l`, `mac-w`, `sleep`, `ldtlb`, `movca-l`, `ocbi`, `ocbp`, `ocbwb`.

## Candidate outcomes (109)

| Form | Mask / match | Pattern | Profiles | Final route | Vector-file status | Records and exclusions | Latest runtime and route evidence |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `jsr` | `0xf0ff` / `0x400b` | `0100mmmm00001011` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100mmmm00001011_sz0_pr0.json.bin` — result-judged | 500; admitted=241; excluded=259 (unaligned-fetch=259) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `sts-l-pr` | `0xf0ff` / `0x4022` | `0100nnnn00100010` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00100010_sz0_pr0.json.bin` — result-judged | 500; admitted=122; excluded=378 (unaligned-data=378) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `lds-l-pr` | `0xf0ff` / `0x4026` | `0100mmmm00100110` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100mmmm00100110_sz0_pr0.json.bin` — result-judged | 500; admitted=119; excluded=381 (unaligned-data=381) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `bt-s` | `0xff00` / `0x8d00` | `10001101dddddddd` | admit program; refuse diagnostic, scene | offline-vector-judgment | `10001101dddddddd_sz0_pr0.json.bin` — result-judged | 500; admitted=499; excluded=1 (self-branch=1) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `braf` | `0xf0ff` / `0x0023` | `0000mmmm00100011` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000mmmm00100011_sz0_pr0.json.bin` — result-judged | 500; admitted=247; excluded=253 (unaligned-fetch=253) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `bsrf` | `0xf0ff` / `0x0003` | `0000mmmm00000011` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000mmmm00000011_sz0_pr0.json.bin` — result-judged | 500; admitted=252; excluded=248 (unaligned-fetch=248) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `mov-l-disp-load` | `0xf000` / `0x5000` | `0101nnnnmmmmdddd` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0101nnnnmmmmdddd_sz0_pr0.json.bin` — result-judged | 500; admitted=125; excluded=375 (unaligned-data=375) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `mov-b-index-load` | `0xf00f` / `0x000c` | `0000nnnnmmmm1100` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000nnnnmmmm1100_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `mov-w-index-load` | `0xf00f` / `0x000d` | `0000nnnnmmmm1101` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000nnnnmmmm1101_sz0_pr0.json.bin` — result-judged | 500; admitted=265; excluded=235 (unaligned-data=235) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `mov-l-index-load` | `0xf00f` / `0x000e` | `0000nnnnmmmm1110` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000nnnnmmmm1110_sz0_pr0.json.bin` — result-judged | 500; admitted=139; excluded=361 (unaligned-data=361) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `mov-b-index-store` | `0xf00f` / `0x0004` | `0000nnnnmmmm0100` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000nnnnmmmm0100_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `mov-w-index-store` | `0xf00f` / `0x0005` | `0000nnnnmmmm0101` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000nnnnmmmm0101_sz0_pr0.json.bin` — result-judged | 500; admitted=262; excluded=238 (unaligned-data=238) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `mov-l-index-store` | `0xf00f` / `0x0006` | `0000nnnnmmmm0110` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000nnnnmmmm0110_sz0_pr0.json.bin` — result-judged | 500; admitted=116; excluded=384 (unaligned-data=384) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `mov-w-postinc-load` | `0xf00f` / `0x6005` | `0110nnnnmmmm0101` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0110nnnnmmmm0101_sz0_pr0.json.bin` — result-judged | 500; admitted=242; excluded=258 (unaligned-data=258) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `mov-b-predec-store` | `0xf00f` / `0x2004` | `0010nnnnmmmm0100` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0010nnnnmmmm0100_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `mov-w-predec-store` | `0xf00f` / `0x2005` | `0010nnnnmmmm0101` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0010nnnnmmmm0101_sz0_pr0.json.bin` — result-judged | 500; admitted=239; excluded=261 (unaligned-data=261) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `mov-b-disp-load-r0` | `0xff00` / `0x8400` | `10000100mmmmdddd` | admit program; refuse diagnostic, scene | offline-vector-judgment | `10000100mmmmdddd_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b1 pass checks=344; `integer_vectors` ledger result |
| `cmp-eq-reg` | `0xf00f` / `0x3000` | `0011nnnnmmmm0000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm0000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `cmp-eq-imm` | `0xff00` / `0x8800` | `10001000iiiiiiii` | admit program; refuse diagnostic, scene | offline-vector-judgment | `10001000iiiiiiii_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `cmp-hs` | `0xf00f` / `0x3002` | `0011nnnnmmmm0010` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm0010_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `cmp-ge` | `0xf00f` / `0x3003` | `0011nnnnmmmm0011` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm0011_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `cmp-hi` | `0xf00f` / `0x3006` | `0011nnnnmmmm0110` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm0110_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `cmp-gt` | `0xf00f` / `0x3007` | `0011nnnnmmmm0111` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm0111_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `cmp-pl` | `0xf0ff` / `0x4015` | `0100nnnn00010101` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00010101_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `cmp-str` | `0xf00f` / `0x200c` | `0010nnnnmmmm1100` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0010nnnnmmmm1100_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `cmp-pz` | `0xf0ff` / `0x4011` | `0100nnnn00010001` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00010001_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `movt` | `0xf0ff` / `0x0029` | `0000nnnn00101001` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000nnnn00101001_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `clrt` | `0xffff` / `0x0008` | `0000000000001000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000000000001000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `sett` | `0xffff` / `0x0018` | `0000000000011000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000000000011000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b2 pass checks=989; `integer_vectors` ledger result |
| `sub` | `0xf00f` / `0x3008` | `0011nnnnmmmm1000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm1000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `subc` | `0xf00f` / `0x300a` | `0011nnnnmmmm1010` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm1010_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `subv` | `0xf00f` / `0x300b` | `0011nnnnmmmm1011` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm1011_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `addc` | `0xf00f` / `0x300e` | `0011nnnnmmmm1110` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm1110_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `addv` | `0xf00f` / `0x300f` | `0011nnnnmmmm1111` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm1111_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `neg` | `0xf00f` / `0x600b` | `0110nnnnmmmm1011` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0110nnnnmmmm1011_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `negc` | `0xf00f` / `0x600a` | `0110nnnnmmmm1010` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0110nnnnmmmm1010_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `not` | `0xf00f` / `0x6007` | `0110nnnnmmmm0111` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0110nnnnmmmm0111_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `and-reg` | `0xf00f` / `0x2009` | `0010nnnnmmmm1001` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0010nnnnmmmm1001_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `xor-reg` | `0xf00f` / `0x200a` | `0010nnnnmmmm1010` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0010nnnnmmmm1010_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `or-imm` | `0xff00` / `0xcb00` | `11001011iiiiiiii` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11001011iiiiiiii_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `xor-imm` | `0xff00` / `0xca00` | `11001010iiiiiiii` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11001010iiiiiiii_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `xtrct` | `0xf00f` / `0x200d` | `0010nnnnmmmm1101` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0010nnnnmmmm1101_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `swap-b` | `0xf00f` / `0x6008` | `0110nnnnmmmm1000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0110nnnnmmmm1000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `swap-w` | `0xf00f` / `0x6009` | `0110nnnnmmmm1001` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0110nnnnmmmm1001_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `exts-b` | `0xf00f` / `0x600e` | `0110nnnnmmmm1110` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0110nnnnmmmm1110_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `exts-w` | `0xf00f` / `0x600f` | `0110nnnnmmmm1111` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0110nnnnmmmm1111_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b3 pass checks=1182; `integer_vectors` ledger result |
| `shll` | `0xf0ff` / `0x4000` | `0100nnnn00000000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00000000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `shll2` | `0xf0ff` / `0x4008` | `0100nnnn00001000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00001000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `shll8` | `0xf0ff` / `0x4018` | `0100nnnn00011000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00011000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `shlr2` | `0xf0ff` / `0x4009` | `0100nnnn00001001` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00001001_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `shlr8` | `0xf0ff` / `0x4019` | `0100nnnn00011001` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00011001_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `shlr16` | `0xf0ff` / `0x4029` | `0100nnnn00101001` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00101001_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `shal` | `0xf0ff` / `0x4020` | `0100nnnn00100000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00100000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `shar` | `0xf0ff` / `0x4021` | `0100nnnn00100001` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00100001_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `shad` | `0xf00f` / `0x400c` | `0100nnnnmmmm1100` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnnmmmm1100_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `rotl` | `0xf0ff` / `0x4004` | `0100nnnn00000100` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00000100_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `rotr` | `0xf0ff` / `0x4005` | `0100nnnn00000101` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00000101_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `rotcr` | `0xf0ff` / `0x4025` | `0100nnnn00100101` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00100101_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b4 pass checks=434; `integer_vectors` ledger result |
| `mul-l` | `0xf00f` / `0x0007` | `0000nnnnmmmm0111` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000nnnnmmmm0111_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b5 pass checks=302; `integer_vectors` ledger result |
| `muls-w` | `0xf00f` / `0x200f` | `0010nnnnmmmm1111` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0010nnnnmmmm1111_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b5 pass checks=302; `integer_vectors` ledger result |
| `mulu-w` | `0xf00f` / `0x200e` | `0010nnnnmmmm1110` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0010nnnnmmmm1110_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b5 pass checks=302; `integer_vectors` ledger result |
| `dmuls-l` | `0xf00f` / `0x300d` | `0011nnnnmmmm1101` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm1101_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b5 pass checks=302; `integer_vectors` ledger result |
| `dmulu-l` | `0xf00f` / `0x3005` | `0011nnnnmmmm0101` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0011nnnnmmmm0101_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b5 pass checks=302; `integer_vectors` ledger result |
| `sts-mach` | `0xf0ff` / `0x001a` | `0000nnnn00011010` | admit program; refuse diagnostic, scene | manual-oracle-before-core | `0000nnnn00011010_sz0_pr0.json.bin` — input-census-only | 500; admitted=500; excluded=0 (none) | GROUP breadth-b5 pass checks=302; input census; no Core result judgment; pre-Core oracle commit 4f9c1de4ad7bb30db8f83bb89790bb8f4a2de62e < Core commit b86e3ff0f5c850318987a0605cdaef2f21db50c7; CONTROL breadth-b5-manual-oracle forms=2 |
| `sts-macl` | `0xf0ff` / `0x000a` | `0000nnnn00001010` | admit program; refuse diagnostic, scene | manual-oracle-before-core | `0000nnnn00001010_sz0_pr0.json.bin` — input-census-only | 500; admitted=500; excluded=0 (none) | GROUP breadth-b5 pass checks=302; input census; no Core result judgment; pre-Core oracle commit 4f9c1de4ad7bb30db8f83bb89790bb8f4a2de62e < Core commit b86e3ff0f5c850318987a0605cdaef2f21db50c7; CONTROL breadth-b5-manual-oracle forms=2 |
| `clrmac` | `0xffff` / `0x0028` | `0000000000101000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000000000101000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b6 pass checks=181; `integer_vectors` ledger result |
| `div0s` | `0xf00f` / `0x2007` | `0010nnnnmmmm0111` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0010nnnnmmmm0111_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b6 pass checks=181; `integer_vectors` ledger result |
| `lds-mach` | `0xf0ff` / `0x400a` | `0100mmmm00001010` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100mmmm00001010_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b6 pass checks=181; `integer_vectors` ledger result |
| `lds-macl` | `0xf0ff` / `0x401a` | `0100mmmm00011010` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100mmmm00011010_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b6 pass checks=181; `integer_vectors` ledger result |
| `lds-l-mach` | `0xf0ff` / `0x4006` | `0100mmmm00000110` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100mmmm00000110_sz0_pr0.json.bin` — result-judged | 500; admitted=137; excluded=363 (unaligned-data=363) | GROUP breadth-b6 pass checks=181; `integer_vectors` ledger result |
| `lds-l-macl` | `0xf0ff` / `0x4016` | `0100mmmm00010110` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100mmmm00010110_sz0_pr0.json.bin` — result-judged | 500; admitted=131; excluded=369 (unaligned-data=369) | GROUP breadth-b6 pass checks=181; `integer_vectors` ledger result |
| `sts-l-mach` | `0xf0ff` / `0x4002` | `0100nnnn00000010` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00000010_sz0_pr0.json.bin` — result-judged | 500; admitted=124; excluded=376 (unaligned-data=376) | GROUP breadth-b6 pass checks=181; `integer_vectors` ledger result |
| `sts-l-macl` | `0xf0ff` / `0x4012` | `0100nnnn00010010` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00010010_sz0_pr0.json.bin` — result-judged | 500; admitted=131; excluded=369 (unaligned-data=369) | GROUP breadth-b6 pass checks=181; `integer_vectors` ledger result |
| `ldc-gbr` | `0xf0ff` / `0x401e` | `0100mmmm00011110` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100mmmm00011110_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `ldc-l-gbr` | `0xf0ff` / `0x4017` | `0100mmmm00010111` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100mmmm00010111_sz0_pr0.json.bin` — result-judged | 500; admitted=120; excluded=380 (unaligned-data=380) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `stc-gbr` | `0xf0ff` / `0x0012` | `0000nnnn00010010` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000nnnn00010010_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `stc-l-gbr` | `0xf0ff` / `0x4013` | `0100nnnn00010011` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00010011_sz0_pr0.json.bin` — result-judged | 500; admitted=118; excluded=382 (unaligned-data=382) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `mov-b-gbr-load` | `0xff00` / `0xc400` | `11000100dddddddd` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11000100dddddddd_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `mov-w-gbr-load` | `0xff00` / `0xc500` | `11000101dddddddd` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11000101dddddddd_sz0_pr0.json.bin` — result-judged | 500; admitted=253; excluded=247 (unaligned-data=247) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `mov-l-gbr-load` | `0xff00` / `0xc600` | `11000110dddddddd` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11000110dddddddd_sz0_pr0.json.bin` — result-judged | 500; admitted=133; excluded=367 (unaligned-data=367) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `mov-b-gbr-store` | `0xff00` / `0xc000` | `11000000dddddddd` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11000000dddddddd_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `mov-w-gbr-store` | `0xff00` / `0xc100` | `11000001dddddddd` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11000001dddddddd_sz0_pr0.json.bin` — result-judged | 500; admitted=225; excluded=275 (unaligned-data=275) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `mov-l-gbr-store` | `0xff00` / `0xc200` | `11000010dddddddd` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11000010dddddddd_sz0_pr0.json.bin` — result-judged | 500; admitted=116; excluded=384 (unaligned-data=384) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `tst-b-gbr` | `0xff00` / `0xcc00` | `11001100iiiiiiii` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11001100iiiiiiii_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `and-b-gbr` | `0xff00` / `0xcd00` | `11001101iiiiiiii` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11001101iiiiiiii_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `xor-b-gbr` | `0xff00` / `0xce00` | `11001110iiiiiiii` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11001110iiiiiiii_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `or-b-gbr` | `0xff00` / `0xcf00` | `11001111iiiiiiii` | admit program; refuse diagnostic, scene | offline-vector-judgment | `11001111iiiiiiii_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b7 pass checks=484; `integer_vectors` ledger result |
| `ldc-dbr` | `0xf0ff` / `0x40fa` | `0100mmmm11111010` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0100mmmm11111010_sz0_pr0.json.bin` — input-census-only | 500; admitted=260; excluded=240 (privileged-in-user=240) | GROUP breadth-b8 pass checks=7409; input census; no Core result judgment; CONTROL breadth-b8-unsupported-stops held |
| `ldc-l-dbr` | `0xf0ff` / `0x40f6` | `0100mmmm11110110` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0100mmmm11110110_sz0_pr0.json.bin` — input-census-only | 500; admitted=61; excluded=439 (privileged-in-user=258, unaligned-data=181) | GROUP breadth-b8 pass checks=7409; input census; no Core result judgment; CONTROL breadth-b8-unsupported-stops held |
| `stc-dbr` | `0xf0ff` / `0x00fa` | `0000nnnn11111010` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0000nnnn11111010_sz0_pr0.json.bin` — input-census-only | 500; admitted=258; excluded=242 (privileged-in-user=242) | GROUP breadth-b8 pass checks=7409; input census; no Core result judgment; CONTROL breadth-b8-unsupported-stops held |
| `stc-l-dbr` | `0xf0ff` / `0x40f2` | `0100nnnn11110010` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0100nnnn11110010_sz0_pr0.json.bin` — input-census-only | 500; admitted=73; excluded=427 (privileged-in-user=254, unaligned-data=173) | GROUP breadth-b8 pass checks=7409; input census; no Core result judgment; CONTROL breadth-b8-unsupported-stops held |
| `ldc-l-rn-bank` | `0xf08f` / `0x4087` | `0100mmmm1nnn0111` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0100mmmm1nnn0111_sz0_pr0.json.bin` — input-census-only | 500; admitted=66; excluded=434 (privileged-in-user=248, unaligned-data=186) | GROUP breadth-b8 pass checks=7409; input census; no Core result judgment; CONTROL breadth-b8-unsupported-stops held |
| `ldc-rn-bank` | `0xf08f` / `0x408e` | `0100mmmm1nnn1110` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0100mmmm1nnn1110_sz0_pr0.json.bin` — input-census-only | 500; admitted=249; excluded=251 (privileged-in-user=251) | GROUP breadth-b8 pass checks=7409; input census; no Core result judgment; CONTROL breadth-b8-unsupported-stops held |
| `stc-rn-bank` | `0xf08f` / `0x0082` | `0000nnnn1mmm0010` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0000nnnn1mmm0010_sz0_pr0.json.bin` — input-census-only | 500; admitted=241; excluded=259 (privileged-in-user=259) | GROUP breadth-b8 pass checks=7409; input census; no Core result judgment; CONTROL breadth-b8-unsupported-stops held |
| `stc-l-rn-bank` | `0xf08f` / `0x4083` | `0100nnnn1mmm0011` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0100nnnn1mmm0011_sz0_pr0.json.bin` — input-census-only | 500; admitted=45; excluded=455 (privileged-in-user=256, unaligned-data=199) | GROUP breadth-b8 pass checks=7409; input census; no Core result judgment; CONTROL breadth-b8-unsupported-stops held |
| `ldc-sgr` | `0xf0ff` / `0x403a` | `0100mmmm00111010` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | no-file | no file | GROUP breadth-b8 pass checks=7409; no manifest file; CONTROL breadth-b8-unsupported-stops held |
| `ldc-l-sgr` | `0xf0ff` / `0x4036` | `0100mmmm00110110` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | no-file | no file | GROUP breadth-b8 pass checks=7409; no manifest file; CONTROL breadth-b8-unsupported-stops held |
| `clrs` | `0xffff` / `0x0048` | `0000000001001000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000000001001000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b8 pass checks=7409; `integer_vectors` ledger result |
| `sets` | `0xffff` / `0x0058` | `0000000001011000` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0000000001011000_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b8 pass checks=7409; `integer_vectors` ledger result |
| `tas-b` | `0xf0ff` / `0x401b` | `0100nnnn00011011` | admit program; refuse diagnostic, scene | offline-vector-judgment | `0100nnnn00011011_sz0_pr0.json.bin` — result-judged | 500; admitted=500; excluded=0 (none) | GROUP breadth-b8 pass checks=7409; `integer_vectors` ledger result |
| `pref` | `0xf0ff` / `0x0083` | `0000nnnn10000011` | admit program; refuse diagnostic, scene | manual-oracle-before-core | no-file | no file | GROUP breadth-b9 pass checks=7186; no manifest file; pre-Core oracle commit f4aa3ffcbe88007d8e8b1c760a81cea68699a698 < Core commit e1d5c14fc33f9f2da00c5e4b7957a7dd0d25fc95; CONTROL breadth-b9-unsupported-stops held |
| `mac-l` | `0xf00f` / `0x000f` | `0000nnnnmmmm1111` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | no-file | no file | GROUP breadth-b9 pass checks=7186; no manifest file; CONTROL breadth-b9-unsupported-stops held |
| `mac-w` | `0xf00f` / `0x400f` | `0100nnnnmmmm1111` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | no-file | no file | GROUP breadth-b9 pass checks=7186; no manifest file; CONTROL breadth-b9-unsupported-stops held |
| `sleep` | `0xffff` / `0x001b` | `0000000000011011` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0000000000011011_sz0_pr0.json.bin` — input-census-only | 500; admitted=253; excluded=247 (privileged-in-user=247) | GROUP breadth-b9 pass checks=7186; input census; no Core result judgment; CONTROL breadth-b9-unsupported-stops held |
| `ldtlb` | `0xffff` / `0x0038` | `0000000000111000` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0000000000111000_sz0_pr0.json.bin` — input-census-only | 500; admitted=253; excluded=247 (privileged-in-user=247) | GROUP breadth-b9 pass checks=7186; input census; no Core result judgment; CONTROL breadth-b9-unsupported-stops held |
| `movca-l` | `0xf0ff` / `0x00c3` | `0000nnnn11000011` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0000nnnn11000011_sz0_pr0.json.bin` — input-census-only | 500; admitted=107; excluded=393 (address-in-user=126, unaligned-data=267) | GROUP breadth-b9 pass checks=7186; input census; no Core result judgment; CONTROL breadth-b9-unsupported-stops held |
| `ocbi` | `0xf0ff` / `0x0093` | `0000nnnn10010011` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0000nnnn10010011_sz0_pr0.json.bin` — input-census-only | 500; admitted=397; excluded=103 (address-in-user=103) | GROUP breadth-b9 pass checks=7186; input census; no Core result judgment; CONTROL breadth-b9-unsupported-stops held |
| `ocbp` | `0xf0ff` / `0x00a3` | `0000nnnn10100011` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0000nnnn10100011_sz0_pr0.json.bin` — input-census-only | 500; admitted=373; excluded=127 (address-in-user=127) | GROUP breadth-b9 pass checks=7186; input census; no Core result judgment; CONTROL breadth-b9-unsupported-stops held |
| `ocbwb` | `0xf0ff` / `0x00b3` | `0000nnnn10110011` | admit none; refuse diagnostic, scene, program | tested-unsupported-stop | `0000nnnn10110011_sz0_pr0.json.bin` — input-census-only | 500; admitted=370; excluded=130 (address-in-user=130) | GROUP breadth-b9 pass checks=7186; input census; no Core result judgment; CONTROL breadth-b9-unsupported-stops held |

## Per-file outcomes (167)

| Manifest file | Form | Route | Total | Admitted | Excluded | Nonzero exclusion-rule counts |
| --- | --- | --- | ---: | ---: | ---: | --- |
| `0000000000001000_sz0_pr0.json.bin` | `clrt` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0000000000001001_sz0_pr0.json.bin` | `nop` | baseline result-judged | 500 | 500 | 0 | none |
| `0000000000001011_sz0_pr0.json.bin` | `rts` | baseline result-judged | 500 | 500 | 0 | none |
| `0000000000011000_sz0_pr0.json.bin` | `sett` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0000000000011001_sz0_pr0.json.bin` | `div0u` | baseline result-judged | 500 | 500 | 0 | none |
| `0000000000011011_sz0_pr0.json.bin` | `sleep` | Phase 17 input-census-only | 500 | 253 | 247 | privileged-in-user=247 |
| `0000000000101000_sz0_pr0.json.bin` | `clrmac` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0000000000101011_sz0_pr0.json.bin` | `rte` | baseline result-judged | 500 | 72 | 428 | privileged-in-user=235, enters-user-mode=128, rte-slot-old-bank=65 |
| `0000000000111000_sz0_pr0.json.bin` | `ldtlb` | Phase 17 input-census-only | 500 | 253 | 247 | privileged-in-user=247 |
| `0000000001001000_sz0_pr0.json.bin` | `clrs` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0000000001011000_sz0_pr0.json.bin` | `sets` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0000mmmm00000011_sz0_pr0.json.bin` | `bsrf` | Phase 17 result-judged | 500 | 252 | 248 | unaligned-fetch=248 |
| `0000mmmm00100011_sz0_pr0.json.bin` | `braf` | Phase 17 result-judged | 500 | 247 | 253 | unaligned-fetch=253 |
| `0000nnnn00000010_sz0_pr0.json.bin` | `stc-sr` | baseline result-judged | 500 | 260 | 240 | privileged-in-user=240 |
| `0000nnnn00001010_sz0_pr0.json.bin` | `sts-macl` | Phase 17 input-census-only | 500 | 500 | 0 | none |
| `0000nnnn00010010_sz0_pr0.json.bin` | `stc-gbr` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0000nnnn00011010_sz0_pr0.json.bin` | `sts-mach` | Phase 17 input-census-only | 500 | 500 | 0 | none |
| `0000nnnn00100010_sz0_pr0.json.bin` | `stc-vbr` | baseline result-judged | 500 | 242 | 258 | privileged-in-user=258 |
| `0000nnnn00101001_sz0_pr0.json.bin` | `movt` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0000nnnn00101010_sz0_pr0.json.bin` | `sts-pr` | baseline result-judged | 500 | 500 | 0 | none |
| `0000nnnn00110010_sz0_pr0.json.bin` | `stc-ssr` | baseline result-judged | 500 | 248 | 252 | privileged-in-user=252 |
| `0000nnnn00111010_sz0_pr0.json.bin` | `stc-sgr` | baseline result-judged | 500 | 247 | 253 | privileged-in-user=253 |
| `0000nnnn01000010_sz0_pr0.json.bin` | `stc-spc` | baseline result-judged | 500 | 231 | 269 | privileged-in-user=269 |
| `0000nnnn10010011_sz0_pr0.json.bin` | `ocbi` | Phase 17 input-census-only | 500 | 397 | 103 | address-in-user=103 |
| `0000nnnn10100011_sz0_pr0.json.bin` | `ocbp` | Phase 17 input-census-only | 500 | 373 | 127 | address-in-user=127 |
| `0000nnnn10110011_sz0_pr0.json.bin` | `ocbwb` | Phase 17 input-census-only | 500 | 370 | 130 | address-in-user=130 |
| `0000nnnn11000011_sz0_pr0.json.bin` | `movca-l` | Phase 17 input-census-only | 500 | 107 | 393 | address-in-user=126, unaligned-data=267 |
| `0000nnnn11111010_sz0_pr0.json.bin` | `stc-dbr` | Phase 17 input-census-only | 500 | 258 | 242 | privileged-in-user=242 |
| `0000nnnn1mmm0010_sz0_pr0.json.bin` | `stc-rn-bank` | Phase 17 input-census-only | 500 | 241 | 259 | privileged-in-user=259 |
| `0000nnnnmmmm0100_sz0_pr0.json.bin` | `mov-b-index-store` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0000nnnnmmmm0101_sz0_pr0.json.bin` | `mov-w-index-store` | Phase 17 result-judged | 500 | 262 | 238 | unaligned-data=238 |
| `0000nnnnmmmm0110_sz0_pr0.json.bin` | `mov-l-index-store` | Phase 17 result-judged | 500 | 116 | 384 | unaligned-data=384 |
| `0000nnnnmmmm0111_sz0_pr0.json.bin` | `mul-l` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0000nnnnmmmm1100_sz0_pr0.json.bin` | `mov-b-index-load` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0000nnnnmmmm1101_sz0_pr0.json.bin` | `mov-w-index-load` | Phase 17 result-judged | 500 | 265 | 235 | unaligned-data=235 |
| `0000nnnnmmmm1110_sz0_pr0.json.bin` | `mov-l-index-load` | Phase 17 result-judged | 500 | 139 | 361 | unaligned-data=361 |
| `0001nnnnmmmmdddd_sz0_pr0.json.bin` | `mov-l-store-disp` | baseline result-judged | 500 | 117 | 383 | unaligned-data=383 |
| `0010nnnnmmmm0000_sz0_pr0.json.bin` | `mov-b-store` | baseline result-judged | 500 | 500 | 0 | none |
| `0010nnnnmmmm0001_sz0_pr0.json.bin` | `mov-w-store` | baseline result-judged | 500 | 252 | 248 | unaligned-data=248 |
| `0010nnnnmmmm0010_sz0_pr0.json.bin` | `mov-l-store` | baseline result-judged | 500 | 122 | 378 | unaligned-data=378 |
| `0010nnnnmmmm0100_sz0_pr0.json.bin` | `mov-b-predec-store` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0010nnnnmmmm0101_sz0_pr0.json.bin` | `mov-w-predec-store` | Phase 17 result-judged | 500 | 239 | 261 | unaligned-data=261 |
| `0010nnnnmmmm0110_sz0_pr0.json.bin` | `mov-l-store-predec` | baseline result-judged | 500 | 119 | 381 | unaligned-data=381 |
| `0010nnnnmmmm0111_sz0_pr0.json.bin` | `div0s` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0010nnnnmmmm1000_sz0_pr0.json.bin` | `tst` | baseline result-judged | 500 | 500 | 0 | none |
| `0010nnnnmmmm1001_sz0_pr0.json.bin` | `and-reg` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0010nnnnmmmm1010_sz0_pr0.json.bin` | `xor-reg` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0010nnnnmmmm1011_sz0_pr0.json.bin` | `or-reg` | baseline result-judged | 500 | 500 | 0 | none |
| `0010nnnnmmmm1100_sz0_pr0.json.bin` | `cmp-str` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0010nnnnmmmm1101_sz0_pr0.json.bin` | `xtrct` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0010nnnnmmmm1110_sz0_pr0.json.bin` | `mulu-w` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0010nnnnmmmm1111_sz0_pr0.json.bin` | `muls-w` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm0000_sz0_pr0.json.bin` | `cmp-eq-reg` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm0010_sz0_pr0.json.bin` | `cmp-hs` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm0011_sz0_pr0.json.bin` | `cmp-ge` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm0100_sz0_pr0.json.bin` | `div1` | baseline result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm0101_sz0_pr0.json.bin` | `dmulu-l` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm0110_sz0_pr0.json.bin` | `cmp-hi` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm0111_sz0_pr0.json.bin` | `cmp-gt` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm1000_sz0_pr0.json.bin` | `sub` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm1010_sz0_pr0.json.bin` | `subc` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm1011_sz0_pr0.json.bin` | `subv` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm1100_sz0_pr0.json.bin` | `add` | baseline result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm1101_sz0_pr0.json.bin` | `dmuls-l` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm1110_sz0_pr0.json.bin` | `addc` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0011nnnnmmmm1111_sz0_pr0.json.bin` | `addv` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100mmmm00000110_sz0_pr0.json.bin` | `lds-l-mach` | Phase 17 result-judged | 500 | 137 | 363 | unaligned-data=363 |
| `0100mmmm00000111_sz0_pr0.json.bin` | `ldc-l-sr` | baseline result-judged | 500 | 29 | 471 | privileged-in-user=242, enters-user-mode=127, unaligned-data=102 |
| `0100mmmm00001010_sz0_pr0.json.bin` | `lds-mach` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100mmmm00001011_sz0_pr0.json.bin` | `jsr` | Phase 17 result-judged | 500 | 241 | 259 | unaligned-fetch=259 |
| `0100mmmm00001110_sz0_pr0.json.bin` | `ldc-sr` | baseline result-judged | 500 | 111 | 389 | privileged-in-user=260, enters-user-mode=129 |
| `0100mmmm00010110_sz0_pr0.json.bin` | `lds-l-macl` | Phase 17 result-judged | 500 | 131 | 369 | unaligned-data=369 |
| `0100mmmm00010111_sz0_pr0.json.bin` | `ldc-l-gbr` | Phase 17 result-judged | 500 | 120 | 380 | unaligned-data=380 |
| `0100mmmm00011010_sz0_pr0.json.bin` | `lds-macl` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100mmmm00011110_sz0_pr0.json.bin` | `ldc-gbr` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100mmmm00100110_sz0_pr0.json.bin` | `lds-l-pr` | Phase 17 result-judged | 500 | 119 | 381 | unaligned-data=381 |
| `0100mmmm00100111_sz0_pr0.json.bin` | `ldc-l-vbr` | baseline result-judged | 500 | 69 | 431 | privileged-in-user=261, unaligned-data=170 |
| `0100mmmm00101010_sz0_pr0.json.bin` | `lds-pr` | baseline result-judged | 500 | 500 | 0 | none |
| `0100mmmm00101011_sz0_pr0.json.bin` | `jmp` | baseline result-judged | 500 | 249 | 251 | unaligned-fetch=251 |
| `0100mmmm00101110_sz0_pr0.json.bin` | `ldc-vbr` | baseline result-judged | 500 | 249 | 251 | privileged-in-user=251 |
| `0100mmmm00110111_sz0_pr0.json.bin` | `ldc-l-ssr` | baseline result-judged | 500 | 48 | 452 | privileged-in-user=259, unaligned-data=193 |
| `0100mmmm00111110_sz0_pr0.json.bin` | `ldc-ssr` | baseline result-judged | 500 | 253 | 247 | privileged-in-user=247 |
| `0100mmmm01000111_sz0_pr0.json.bin` | `ldc-l-spc` | baseline result-judged | 500 | 58 | 442 | privileged-in-user=262, unaligned-data=180 |
| `0100mmmm01001110_sz0_pr0.json.bin` | `ldc-spc` | baseline result-judged | 500 | 243 | 257 | privileged-in-user=257 |
| `0100mmmm11110110_sz0_pr0.json.bin` | `ldc-l-dbr` | Phase 17 input-census-only | 500 | 61 | 439 | privileged-in-user=258, unaligned-data=181 |
| `0100mmmm11111010_sz0_pr0.json.bin` | `ldc-dbr` | Phase 17 input-census-only | 500 | 260 | 240 | privileged-in-user=240 |
| `0100mmmm1nnn0111_sz0_pr0.json.bin` | `ldc-l-rn-bank` | Phase 17 input-census-only | 500 | 66 | 434 | privileged-in-user=248, unaligned-data=186 |
| `0100mmmm1nnn1110_sz0_pr0.json.bin` | `ldc-rn-bank` | Phase 17 input-census-only | 500 | 249 | 251 | privileged-in-user=251 |
| `0100nnnn00000000_sz0_pr0.json.bin` | `shll` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00000001_sz0_pr0.json.bin` | `shlr` | baseline result-judged | 500 | 500 | 0 | none |
| `0100nnnn00000010_sz0_pr0.json.bin` | `sts-l-mach` | Phase 17 result-judged | 500 | 124 | 376 | unaligned-data=376 |
| `0100nnnn00000011_sz0_pr0.json.bin` | `stc-l-sr` | baseline result-judged | 500 | 62 | 438 | privileged-in-user=248, unaligned-data=190 |
| `0100nnnn00000100_sz0_pr0.json.bin` | `rotl` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00000101_sz0_pr0.json.bin` | `rotr` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00001000_sz0_pr0.json.bin` | `shll2` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00001001_sz0_pr0.json.bin` | `shlr2` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00010000_sz0_pr0.json.bin` | `dt` | baseline result-judged | 500 | 500 | 0 | none |
| `0100nnnn00010001_sz0_pr0.json.bin` | `cmp-pz` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00010010_sz0_pr0.json.bin` | `sts-l-macl` | Phase 17 result-judged | 500 | 131 | 369 | unaligned-data=369 |
| `0100nnnn00010011_sz0_pr0.json.bin` | `stc-l-gbr` | Phase 17 result-judged | 500 | 118 | 382 | unaligned-data=382 |
| `0100nnnn00010101_sz0_pr0.json.bin` | `cmp-pl` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00011000_sz0_pr0.json.bin` | `shll8` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00011001_sz0_pr0.json.bin` | `shlr8` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00011011_sz0_pr0.json.bin` | `tas-b` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00100000_sz0_pr0.json.bin` | `shal` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00100001_sz0_pr0.json.bin` | `shar` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00100010_sz0_pr0.json.bin` | `sts-l-pr` | Phase 17 result-judged | 500 | 122 | 378 | unaligned-data=378 |
| `0100nnnn00100011_sz0_pr0.json.bin` | `stc-l-vbr` | baseline result-judged | 500 | 49 | 451 | privileged-in-user=238, unaligned-data=213 |
| `0100nnnn00100100_sz0_pr0.json.bin` | `rotcl` | baseline result-judged | 500 | 500 | 0 | none |
| `0100nnnn00100101_sz0_pr0.json.bin` | `rotcr` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00101000_sz0_pr0.json.bin` | `shll16` | baseline result-judged | 500 | 500 | 0 | none |
| `0100nnnn00101001_sz0_pr0.json.bin` | `shlr16` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnn00110010_sz0_pr0.json.bin` | `stc-l-sgr` | baseline result-judged | 500 | 70 | 430 | privileged-in-user=246, unaligned-data=184 |
| `0100nnnn00110011_sz0_pr0.json.bin` | `stc-l-ssr` | baseline result-judged | 500 | 56 | 444 | privileged-in-user=243, unaligned-data=201 |
| `0100nnnn01000011_sz0_pr0.json.bin` | `stc-l-spc` | baseline result-judged | 500 | 77 | 423 | privileged-in-user=248, unaligned-data=175 |
| `0100nnnn11110010_sz0_pr0.json.bin` | `stc-l-dbr` | Phase 17 input-census-only | 500 | 73 | 427 | privileged-in-user=254, unaligned-data=173 |
| `0100nnnn1mmm0011_sz0_pr0.json.bin` | `stc-l-rn-bank` | Phase 17 input-census-only | 500 | 45 | 455 | privileged-in-user=256, unaligned-data=199 |
| `0100nnnnmmmm1100_sz0_pr0.json.bin` | `shad` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0100nnnnmmmm1101_sz0_pr0.json.bin` | `shld` | baseline result-judged | 500 | 500 | 0 | none |
| `0101nnnnmmmmdddd_sz0_pr0.json.bin` | `mov-l-disp-load` | Phase 17 result-judged | 500 | 125 | 375 | unaligned-data=375 |
| `0110nnnnmmmm0000_sz0_pr0.json.bin` | `mov-b-load` | baseline result-judged | 500 | 500 | 0 | none |
| `0110nnnnmmmm0001_sz0_pr0.json.bin` | `mov-w-load` | baseline result-judged | 500 | 241 | 259 | unaligned-data=259 |
| `0110nnnnmmmm0010_sz0_pr0.json.bin` | `mov-l-load` | baseline result-judged | 500 | 128 | 372 | unaligned-data=372 |
| `0110nnnnmmmm0011_sz0_pr0.json.bin` | `mov` | baseline result-judged | 500 | 500 | 0 | none |
| `0110nnnnmmmm0100_sz0_pr0.json.bin` | `mov-b-postinc-load` | baseline result-judged | 500 | 500 | 0 | none |
| `0110nnnnmmmm0101_sz0_pr0.json.bin` | `mov-w-postinc-load` | Phase 17 result-judged | 500 | 242 | 258 | unaligned-data=258 |
| `0110nnnnmmmm0110_sz0_pr0.json.bin` | `mov-l-load-postinc` | baseline result-judged | 500 | 138 | 362 | unaligned-data=362 |
| `0110nnnnmmmm0111_sz0_pr0.json.bin` | `not` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0110nnnnmmmm1000_sz0_pr0.json.bin` | `swap-b` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0110nnnnmmmm1001_sz0_pr0.json.bin` | `swap-w` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0110nnnnmmmm1010_sz0_pr0.json.bin` | `negc` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0110nnnnmmmm1011_sz0_pr0.json.bin` | `neg` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0110nnnnmmmm1100_sz0_pr0.json.bin` | `extu-b` | baseline result-judged | 500 | 500 | 0 | none |
| `0110nnnnmmmm1101_sz0_pr0.json.bin` | `extu-w` | baseline result-judged | 500 | 500 | 0 | none |
| `0110nnnnmmmm1110_sz0_pr0.json.bin` | `exts-b` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0110nnnnmmmm1111_sz0_pr0.json.bin` | `exts-w` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `0111nnnniiiiiiii_sz0_pr0.json.bin` | `add-imm` | baseline result-judged | 500 | 500 | 0 | none |
| `10000000nnnndddd_sz0_pr0.json.bin` | `mov-b-disp-store` | baseline result-judged | 500 | 500 | 0 | none |
| `10000001nnnndddd_sz0_pr0.json.bin` | `mov-w-disp-store` | baseline result-judged | 500 | 250 | 250 | unaligned-data=250 |
| `10000100mmmmdddd_sz0_pr0.json.bin` | `mov-b-disp-load-r0` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `10000101mmmmdddd_sz0_pr0.json.bin` | `mov-w-disp-load` | baseline result-judged | 500 | 253 | 247 | unaligned-data=247 |
| `10001000iiiiiiii_sz0_pr0.json.bin` | `cmp-eq-imm` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `10001001dddddddd_sz0_pr0.json.bin` | `bt` | baseline result-judged | 500 | 500 | 0 | none |
| `10001011dddddddd_sz0_pr0.json.bin` | `bf` | baseline result-judged | 500 | 500 | 0 | none |
| `10001101dddddddd_sz0_pr0.json.bin` | `bt-s` | Phase 17 result-judged | 500 | 499 | 1 | self-branch=1 |
| `10001111dddddddd_sz0_pr0.json.bin` | `bf-s` | baseline result-judged | 500 | 498 | 2 | self-branch=2 |
| `1001nnnndddddddd_sz0_pr0.json.bin` | `mov-w-pcrel` | baseline result-judged | 500 | 500 | 0 | none |
| `1010dddddddddddd_sz0_pr0.json.bin` | `bra` | baseline result-judged | 500 | 500 | 0 | none |
| `1011dddddddddddd_sz0_pr0.json.bin` | `bsr` | baseline result-judged | 500 | 500 | 0 | none |
| `11000000dddddddd_sz0_pr0.json.bin` | `mov-b-gbr-store` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `11000001dddddddd_sz0_pr0.json.bin` | `mov-w-gbr-store` | Phase 17 result-judged | 500 | 225 | 275 | unaligned-data=275 |
| `11000010dddddddd_sz0_pr0.json.bin` | `mov-l-gbr-store` | Phase 17 result-judged | 500 | 116 | 384 | unaligned-data=384 |
| `11000011iiiiiiii_sz0_pr0.json.bin` | `trapa` | baseline result-judged | 500 | 0 | 500 | trapa-no-entry=500 |
| `11000100dddddddd_sz0_pr0.json.bin` | `mov-b-gbr-load` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `11000101dddddddd_sz0_pr0.json.bin` | `mov-w-gbr-load` | Phase 17 result-judged | 500 | 253 | 247 | unaligned-data=247 |
| `11000110dddddddd_sz0_pr0.json.bin` | `mov-l-gbr-load` | Phase 17 result-judged | 500 | 133 | 367 | unaligned-data=367 |
| `11000111dddddddd_sz0_pr0.json.bin` | `mova` | baseline result-judged | 500 | 500 | 0 | none |
| `11001000iiiiiiii_sz0_pr0.json.bin` | `tst-imm` | baseline result-judged | 500 | 500 | 0 | none |
| `11001001iiiiiiii_sz0_pr0.json.bin` | `and-imm` | baseline result-judged | 500 | 500 | 0 | none |
| `11001010iiiiiiii_sz0_pr0.json.bin` | `xor-imm` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `11001011iiiiiiii_sz0_pr0.json.bin` | `or-imm` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `11001100iiiiiiii_sz0_pr0.json.bin` | `tst-b-gbr` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `11001101iiiiiiii_sz0_pr0.json.bin` | `and-b-gbr` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `11001110iiiiiiii_sz0_pr0.json.bin` | `xor-b-gbr` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `11001111iiiiiiii_sz0_pr0.json.bin` | `or-b-gbr` | Phase 17 result-judged | 500 | 500 | 0 | none |
| `1101nnnndddddddd_sz0_pr0.json.bin` | `mov-l-pcrel` | baseline result-judged | 500 | 500 | 0 | none |
| `1110nnnniiiiiiii_sz0_pr0.json.bin` | `mov-imm` | baseline result-judged | 500 | 500 | 0 | none |

## Exclusion totals by named rule

| Rule | Result-judged files | Input-only census | Combined manifest |
| --- | ---: | ---: | ---: |
| trapa-no-entry | 500 | 0 | 500 |
| privileged-in-user | 4769 | 2502 | 7271 |
| enters-user-mode | 384 | 0 | 384 |
| rte-slot-old-bank | 65 | 0 | 65 |
| unaligned-fetch | 1011 | 0 | 1011 |
| address-in-user | 0 | 486 | 486 |
| unaligned-data | 10871 | 1006 | 11877 |
| self-branch | 3 | 0 | 3 |

## Evidence limits

This result establishes agreement only for the admitted subset of the emulator-generated SingleStepTests SH-4 corpus at the pinned revision. It does not establish Dreamcast hardware accuracy. Manual oracles and unsupported stops remain separate routes; input-census exclusions do not stand in for result judgment. The absent PREF vector file is a no-file input gap, not an unresolved form: its manual oracle and direct runtime behavior are recorded above.

<!-- END GENERATED BREADTH EVIDENCE -->

## Final verification

- Core SHA-256: `f1ecc39e8c47acc0ae5c5bd3333595dc5744028f9deb626e8a01ec9deae76769`; tracked Core line count: 2294.
- Full Release: PASS, 50 required tests; config `CMAKE_BUILD_TYPE=Release DREAMBLAST_TIER=full`; elapsed 45.67 s; source SHA-256 `f1ecc39e8c47acc0ae5c5bd3333595dc5744028f9deb626e8a01ec9deae76769`.
- Clang sanitizer: PASS, 50 required tests; config `CMAKE_BUILD_TYPE=Debug CMAKE_C_COMPILER=clang DREAMBLAST_SANITIZERS=ON DREAMBLAST_TIER=full`; elapsed 76.36 s; source SHA-256 `f1ecc39e8c47acc0ae5c5bd3333595dc5744028f9deb626e8a01ec9deae76769`.
- Offline result judgment: PASS, files=151 admitted=57897 excluded=17603; input-only census: files=16 admitted=4006 excluded=3994.
- Final breadth evidence check on the tested Release harness: PASS; Phase 18 reserve: 50 lines; unresolved candidates: 0.
