# Phase 17 B2 prepared evidence

**Status: input census and authored expectations only. B2 Core execution has not been enabled or certified.**

## Frozen route and input census

All twelve B2 candidates retain their frozen `offline-vector-judgment` route and are admitted only in the program profile. The pinned manifest has a file for each exact pattern. The offline census of each 500-record file admitted all 500 records; no exclusion predicate matched, and no form is unsupported or unjudged. The breadth prepared-stage check revalidates these counts against the input records and staged vector ledger. This census says nothing about instruction-result agreement; B2 remains unjudged until the Core rows are implemented and the full judge runs.

| Form | Pattern | Vector file | Total | Census admitted | Census excluded |
|---|---|---|---:|---:|---:|
| `cmp-eq-reg` | `0011nnnnmmmm0000` | `0011nnnnmmmm0000_sz0_pr0.json.bin` | 500 | 500 | 0 |
| `cmp-eq-imm` | `10001000iiiiiiii` | `10001000iiiiiiii_sz0_pr0.json.bin` | 500 | 500 | 0 |
| `cmp-hs` | `0011nnnnmmmm0010` | `0011nnnnmmmm0010_sz0_pr0.json.bin` | 500 | 500 | 0 |
| `cmp-ge` | `0011nnnnmmmm0011` | `0011nnnnmmmm0011_sz0_pr0.json.bin` | 500 | 500 | 0 |
| `cmp-hi` | `0011nnnnmmmm0110` | `0011nnnnmmmm0110_sz0_pr0.json.bin` | 500 | 500 | 0 |
| `cmp-gt` | `0011nnnnmmmm0111` | `0011nnnnmmmm0111_sz0_pr0.json.bin` | 500 | 500 | 0 |
| `cmp-pl` | `0100nnnn00010101` | `0100nnnn00010101_sz0_pr0.json.bin` | 500 | 500 | 0 |
| `cmp-str` | `0010nnnnmmmm1100` | `0010nnnnmmmm1100_sz0_pr0.json.bin` | 500 | 500 | 0 |
| `cmp-pz` | `0100nnnn00010001` | `0100nnnn00010001_sz0_pr0.json.bin` | 500 | 500 | 0 |
| `movt` | `0000nnnn00101001` | `0000nnnn00101001_sz0_pr0.json.bin` | 500 | 500 | 0 |
| `clrt` | `0000000000001000` | `0000000000001000_sz0_pr0.json.bin` | 500 | 500 | 0 |
| `sett` | `0000000000011000` | `0000000000011000_sz0_pr0.json.bin` | 500 | 500 | 0 |

The existing ordered exclusion classifier still runs against every record. For this family it reports zero matches for every rule, including `unaligned-fetch`; therefore no new or B2-specific exclusion rule is introduced. Corpus admission uses the existing hash-pinned files only.

```b2-prepared-json
{
  "schema": 1,
  "status": "input-census-only",
  "forms": [
    {"form":"cmp-eq-reg","pattern":"0011nnnnmmmm0000","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm0000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"cmp-eq-imm","pattern":"10001000iiiiiiii","route":"offline-vector-judgment","vector_filename":"10001000iiiiiiii_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"cmp-hs","pattern":"0011nnnnmmmm0010","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm0010_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"cmp-ge","pattern":"0011nnnnmmmm0011","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm0011_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"cmp-hi","pattern":"0011nnnnmmmm0110","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm0110_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"cmp-gt","pattern":"0011nnnnmmmm0111","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm0111_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"cmp-pl","pattern":"0100nnnn00010101","route":"offline-vector-judgment","vector_filename":"0100nnnn00010101_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"cmp-str","pattern":"0010nnnnmmmm1100","route":"offline-vector-judgment","vector_filename":"0010nnnnmmmm1100_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"cmp-pz","pattern":"0100nnnn00010001","route":"offline-vector-judgment","vector_filename":"0100nnnn00010001_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"movt","pattern":"0000nnnn00101001","route":"offline-vector-judgment","vector_filename":"0000nnnn00101001_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"clrt","pattern":"0000000000001000","route":"offline-vector-judgment","vector_filename":"0000000000001000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"sett","pattern":"0000000000011000","route":"offline-vector-judgment","vector_filename":"0000000000011000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}}
  ]
}
```

## B3 prepared evidence

**Status: input census and authored expectations only. B3 Core execution has not been enabled or certified.**

Source: Renesas, *SH-4 Software Manual*, REJ09B0318-0600 Rev. 6.00, official copy: <https://www.renesas.com/en/document/mas/sh-4-software-manual?language=en. Section 7 Tables 7.3–7.5 (pp. 151–153) state the operation and encodings; §7.2 (p. 147) states that the 8-bit immediate for AND, OR and XOR is zero-extended. The per-instruction operation descriptions below provide the exact manual basis for each authored result. These are manual-derived expectations, not claims of hardware testing.

Every case executes one aligned instruction at PC `0x8c010000`, retires once, advances PC by two, makes no data access, and leaves unrelated registers and SR bits unchanged. For forms that do not write T, the incoming T value is preserved. Arithmetic result calculations use modulo-2^32 unsigned operations. ADDV sets T from `((~(Rn ^ Rm) & (Rn ^ sum)) >> 31) != 0`; SUBV sets T from `(((Rn ^ Rm) & (Rn ^ diff)) >> 31) != 0`. Carry uses a 64-bit unsigned sum; borrow compares the unsigned minuend with a 64-bit unsigned subtrahend. No C signed-overflow operation is used.

| Form | Manual operation citation | Authored result cases (all hex) |
|---|---|---|
| `sub` | §9.95, p. 394 | `Rn=5, Rm=3 → Rn=2`; self-register `Rn=Rm=0x12345678 → Rn=0`. T is preserved. |
| `subc` | §9.96, p. 395 | `(Rn,Rm,T)=(3,3,0) → (0,0)`; `(3,3,1) → (0xffffffff,1)`; `(3,2,1) → (0,0)`; `(0,0xffffffff,0) → (1,1)`. |
| `subv` | §9.97, p. 396 | `0x7fffffff - 0xffffffff → 0x80000000, T=1`; `0x80000000 - 1 → 0x7fffffff, T=1`; `7 - 5 → 2, T=0`. |
| `addc` | §9.2, p. 209 | `(Rn,Rm,T)=(0xffffffff,0,0) → (0xffffffff,0)`; `(0xffffffff,0,1) → (0,1)`; `(0,0,1) → (1,0)`; self-register `Rn=Rm=0x7fffffff,T=1 → Rn=0xffffffff,T=0`. |
| `addv` | §9.3, p. 210 | `0x7fffffff + 1 → 0x80000000, T=1`; `0x80000000 + 0xffffffff → 0x7fffffff, T=1`; `1 + 2 → 3, T=0`; self-register `0x40000000 + 0x40000000 → 0x80000000, T=1`. |
| `neg` | §9.66, p. 351 | `Rm=0x80000000 → Rn=0x80000000`; `Rm=0xffffffff → Rn=1`. T is preserved. |
| `negc` | §9.67, p. 352 | `(Rm,T)=(0,0) → (Rn,T)=(0,0)`; `(0,1) → (0xffffffff,1)`; `(1,0) → (0xffffffff,1)`; `(0xffffffff,1) → (0,1)`. |
| `not` | §9.69, p. 354 | `Rm=0x12345678 → Rn=0xedcba987`. T is preserved. |
| `and-reg` | §9.4, p. 212 | `Rn=0xf0f0f0f0, Rm=0x0ff00ff0 → Rn=0x00f000f0`. T is preserved. |
| `xor-reg` | §9.102, p. 406 | `Rn=0xaaaaaaaa, Rm=0xffff0000 → Rn=0x5555aaaa`; self-register `Rn=Rm=0x12345678 → Rn=0`. T is preserved. |
| `or-imm` | §9.73, p. 358; §7.2, p. 147 | `R0=0x12345600, imm=0x80 → R0=0x12345680`, proving the immediate is limited to its zero-extended low byte. |
| `xor-imm` | §9.102, p. 406; §7.2, p. 147 | `R0=0x12345600, imm=0x80 → R0=0x12345680`, distinguishing zero-extension from sign-extension. |
| `xtrct` | §9.103, p. 408 | `Rm=0x11223344, Rn=0xaabbccdd → Rn=0x3344aabb` (the middle 32 bits of `Rm:Rn`). |
| `swap-b` | §9.98, p. 398 | `Rm=0x11223344 → Rn=0x11224433` (only the low two bytes exchange places). |
| `swap-w` | §9.98, p. 398 | `Rm=0x11223344 → Rn=0x33441122` (the upper and lower halfwords exchange places). |
| `exts-b` | §9.23, p. 249 | low byte `0x7f → 0x0000007f`; low byte `0x80` from `0x12345680 → 0xffffff80`. |
| `exts-w` | §9.23, p. 249 | low word `0x7fff → 0x00007fff`; low word `0x8001` from `0x12348001 → 0xffff8001`. |

The pinned manifest contains one exact file for each frozen B3 pattern. Before any B3 Core row is added, the input-only census rehashed those files and classified all 17 files: each has 500 total, 500 admitted, zero excluded, zero failures, and zero matches for every existing exclusion rule. No new exclusion predicate is introduced. The breadth prepared-stage check will compare these counts with the staged ledger and rerun the input-only classification; it will not judge instruction results.

```b3-prepared-json
{
  "schema": 1,
  "status": "input-census-only",
  "forms": [
    {"form":"sub","pattern":"0011nnnnmmmm1000","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm1000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"subc","pattern":"0011nnnnmmmm1010","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm1010_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"subv","pattern":"0011nnnnmmmm1011","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm1011_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"addc","pattern":"0011nnnnmmmm1110","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm1110_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"addv","pattern":"0011nnnnmmmm1111","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm1111_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"neg","pattern":"0110nnnnmmmm1011","route":"offline-vector-judgment","vector_filename":"0110nnnnmmmm1011_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"negc","pattern":"0110nnnnmmmm1010","route":"offline-vector-judgment","vector_filename":"0110nnnnmmmm1010_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"not","pattern":"0110nnnnmmmm0111","route":"offline-vector-judgment","vector_filename":"0110nnnnmmmm0111_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"and-reg","pattern":"0010nnnnmmmm1001","route":"offline-vector-judgment","vector_filename":"0010nnnnmmmm1001_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"xor-reg","pattern":"0010nnnnmmmm1010","route":"offline-vector-judgment","vector_filename":"0010nnnnmmmm1010_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"or-imm","pattern":"11001011iiiiiiii","route":"offline-vector-judgment","vector_filename":"11001011iiiiiiii_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"xor-imm","pattern":"11001010iiiiiiii","route":"offline-vector-judgment","vector_filename":"11001010iiiiiiii_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"xtrct","pattern":"0010nnnnmmmm1101","route":"offline-vector-judgment","vector_filename":"0010nnnnmmmm1101_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"swap-b","pattern":"0110nnnnmmmm1000","route":"offline-vector-judgment","vector_filename":"0110nnnnmmmm1000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"swap-w","pattern":"0110nnnnmmmm1001","route":"offline-vector-judgment","vector_filename":"0110nnnnmmmm1001_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"exts-b","pattern":"0110nnnnmmmm1110","route":"offline-vector-judgment","vector_filename":"0110nnnnmmmm1110_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"exts-w","pattern":"0110nnnnmmmm1111","route":"offline-vector-judgment","vector_filename":"0110nnnnmmmm1111_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}}
  ]
}
```
## B4 prepared evidence

**Status: input census and authored expectations only. B4 Core execution has not been enabled or certified.**

Source: Renesas, *SH-4 Software Manual*, REJ09B0318-0600 Rev. 6.00, official copy: <https://www.renesas.com/en/document/mas/sh-4-software-manual?language=en. Section 7 Table 7.6 (p. 155) summarizes the shift/rotate operations and T-bit behavior. The individual operation descriptions below supply the exact basis for each expected result. These are manual-derived expectations, not hardware-test claims.

Every direct case executes one aligned instruction at PC `0x8c010000`, retires once, advances PC by two, makes no data access, and leaves unrelated registers and SR storage unchanged. Fixed multi-bit shifts and SHAD preserve T. One-bit SHLL/SHAL, SHAR, ROTL and ROTR set T from the pre-shift boundary bit. ROTCR inserts the incoming T into bit 31 and then sets T from the old bit 0. All calculations are over unsigned 32-bit bit patterns; arithmetic right shifts use explicit sign fill in portable C.

| Form | Manual operation citation | Authored result cases (all hex) |
|---|---|---|
| `shll` | §9.87, p. 377 | `Rn=0x80000001 → Rn=0x00000002,T=1`; `Rn=0x7fffffff → Rn=0xfffffffe,T=0`. |
| `shll2` | §9.88, pp. 378–379 | `Rn=0x12345678 → Rn=0x48d159e0`; shifted-out bits are discarded and T is preserved. |
| `shll8` | §9.88, pp. 378–379 | `Rn=0x12345678 → Rn=0x34567800`; shifted-out bits are discarded and T is preserved. |
| `shlr2` | §9.90, pp. 381–382 | `Rn=0x92345678 → Rn=0x248d159e`; zero-fill and preserve T. |
| `shlr8` | §9.90, pp. 381–382 | `Rn=0x92345678 → Rn=0x00923456`; zero-fill and preserve T. |
| `shlr16` | §9.90, pp. 381–382 | `Rn=0x92345678 → Rn=0x00009234`; zero-fill and preserve T. |
| `shal` | §9.84, p. 373 | `Rn=0x80000001 → Rn=0x00000002,T=1`; `Rn=0x7fffffff → Rn=0xfffffffe,T=0`. |
| `shar` | §9.85, p. 374 | `Rn=0x80000003 → Rn=0xc0000001,T=1`; `Rn=0x7ffffffe → Rn=0x3fffffff,T=0`. |
| `shad` | §9.83, pp. 371–372 | `Rm=0,Rn=0x80000001 → Rn=0x80000001`; `Rm=3,Rn=0xe0000001 → Rn=0x00000008`; `Rm=31,Rn=0x80000001 → Rn=0x80000000`; `Rm=-1,Rn=0x80000003 → Rn=0xc0000001`; `Rm=-31,Rn=0x80000001 → Rn=0xffffffff`; `Rm=-32,Rn=1 → Rn=0`, while `Rm=-32,Rn=0x80000001 → Rn=0xffffffff`; self-register `Rm=Rn=0xffffffe1 → Rn=0xffffffff`. T is preserved in every case. |
| `rotl` | §9.77, p. 363 | `Rn=0x80000001 → Rn=0x00000003,T=1`; old bit 31 wraps into bit 0. |
| `rotr` | §9.78, p. 364 | `Rn=3 → Rn=0x80000001,T=1`; old bit 0 wraps into bit 31. |
| `rotcr` | §9.76, p. 362 | `(Rn,T)=(2,0) → (1,0)`; `(2,1) → (0x80000001,0)`; `(1,1) → (0x80000000,1)`. |

For SHAD, §9.83 defines the shift direction from Rm's sign and uses its low five bits to derive the shift magnitude: positive values shift left by 0–31, and negative values shift right arithmetically by 1–32. When negative Rm has low five bits zero, the result is all copies of Rn's old sign bit; it is not a zero-count no-op. For negative nonzero low bits, the magnitude is `((~Rm) & 31) + 1`. The manual's illustrative pseudocode uses a signed right shift; the Core implementation and tests must instead use unsigned operations with explicit sign fill.

Source note: Table 7.6 p. 155 appears to label SHAD's direction condition with destination Rn. Its specific §9.83 description and operation pseudocode consistently use source/count register Rm, so this oracle follows §9.83. No ambiguity remains for the B4 execution cases.

The pinned manifest contains one exact file for each frozen B4 pattern. The pre-Core input-only census rehashed the 12 files: each has 500 total, 500 admitted, zero exclusions, zero failures, and zero matches for every existing exclusion rule. No new exclusion predicate is introduced. The B4 prepared-stage check will compare these counts with the staged ledger and rerun input classification; it will not judge instruction results.

## B5 prepared evidence

**Status: manual expectations were recorded before Core execution. Five multiply forms use result-judged vectors; `STS MACH` and `STS MACL` use their manual oracle after a defect was found in both pinned result files.**

Source: Renesas, *SH-4 Software Manual*, REJ09B0318-0600 Rev. 6.00, [official manual](https://www.renesas.com/en/document/mas/sh-4-software-manual?language=en). The operation tables give the encodings and destinations: Table 7.4 (p. 152) for `DMULS.L` and `DMULU.L`; Table 7.7 (p. 155) for `MUL.L`, `MULS.W`, and `MULU.W`; and the system-register instruction table (p. 158) for `STS MACH, Rn` and `STS MACL, Rn`. The instruction descriptions give the individual operation rules: §§9.20–9.21 (pp. 244–246), §§9.63–9.65 (pp. 348–350), and §9.93 (p. 389). These are manual-derived expectations, not hardware-test claims.

Every direct case executes aligned instructions in the program profile, retires once per instruction, advances PC by two each time, makes no data access, and leaves unrelated GPRs and SR storage unchanged. The multiply instructions do not change T. `MUL.L`, `MULS.W`, and `MULU.W` write MACL only and preserve MACH; `DMULS.L` and `DMULU.L` write the full 64-bit result with the high word in MACH and low word in MACL. `STS` copies the named MAC register to Rn and preserves both MAC registers and SR. Inputs below are hexadecimal register bit patterns; arithmetic expectations follow the cited signed/unsigned operand widths.

The pinned `STS MACH` and `STS MACL` vector files each contain 500 admitted records, but their expected results consistently name the opposite MAC half. The recorded guest executes `ADD R1,R1` after the tested instruction, so the comparison accounts for that doubling when STS targets R1: 0/500 results per form match the Renesas manual's selected MAC half and 500/500 match the opposite half. The Renesas operation description and system-register table explicitly select MACH for `STS MACH` and MACL for `STS MACL`. Under D-04, these two result files are therefore routed to the manual oracle. Their input counts remain recorded below; they are excluded from result judgment, not hidden or filtered by a new exclusion rule. All five multiply vector files passed result judgment at 500 records each.

| Form | Route and manual operation citation | Authored direct expectation |
|---|---|---|
| `mul-l` | `offline-vector-judgment`; §9.63, p. 348 | `Rn=0xffffffff, Rm=2` writes `MACL=0xfffffffe`; `MACH` retains its initial value. This is the low 32 bits of the 32×32-bit product. |
| `muls-w` | `offline-vector-judgment`; §9.64, p. 349 | `Rn=0x12348000, Rm=0xabcdffff` uses signed low words `-32768` and `-1`, writing `MACL=0x00008000`; `MACH` is preserved. |
| `mulu-w` | `offline-vector-judgment`; §9.65, p. 350 | `Rn=0x1234ffff, Rm=0xabcdffff` uses unsigned low words `65535` and `65535`, writing `MACL=0xfffe0001`; `MACH` is preserved. |
| `dmuls-l` | `offline-vector-judgment`; §9.20, p. 244 | `Rn=0xfffffffe (-2), Rm=0x40000001` writes the signed 64-bit product `0xffffffff7ffffffe` (`MACH=0xffffffff`, `MACL=0x7ffffffe`). Boundary case `0x80000000 × 0xffffffff` writes `0x0000000080000000`. |
| `dmulu-l` | `offline-vector-judgment`; §9.21, p. 246 | `Rn=0xffffffff, Rm=0xffffffff` writes `0xfffffffe00000001` (`MACH=0xfffffffe`, `MACL=1`); the same value is expected when `Rn=Rm=0xffffffff`. |
| `sts-mach` | `manual-oracle-before-core`; §9.93, p. 389 | Following `DMULU.L` with `0xffffffff × 0xffffffff`, `STS MACH,Rn` copies `0xfffffffe` to Rn and preserves MACL, the other GPRs, and SR. |
| `sts-macl` | `manual-oracle-before-core`; §9.93, p. 389 | Following `DMULU.L` with `0xffffffff × 0xffffffff`, `STS MACL,Rn` copies `1` to Rn and preserves MACH, the other GPRs, and SR. |

The seven candidates and their exact encodings are frozen in `tests/fixtures/sh4/vector_breadth.json`; each remains admitted only in the program profile and refused in diagnostic and scene. Five use the offline result-judgment route. The two `STS` forms use `manual-oracle-before-core` because the vector result values are reversed; the authored operations above remain the expected behavior. The prepared stage rehashes and classifies all seven pinned 500-record files with the existing ordered input-only exclusion rules and verifies the counts. That census does not establish result agreement, and the two manual-route files do not appear in the result-judged ledger.

The pre-Core input-only census rehashed all seven pinned files. Every form has 500 records, 500 admitted, zero excluded, zero failures, and zero matches for each existing rule. No new exclusion predicate is needed. This classification is used only to decide which inputs can be judged; it does not claim agreement with instruction results.

```b5-prepared-json
{
  "schema": 1,
  "status": "input-census-only",
  "forms": [
    {"form":"mul-l","pattern":"0000nnnnmmmm0111","route":"offline-vector-judgment","vector_filename":"0000nnnnmmmm0111_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"muls-w","pattern":"0010nnnnmmmm1111","route":"offline-vector-judgment","vector_filename":"0010nnnnmmmm1111_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"mulu-w","pattern":"0010nnnnmmmm1110","route":"offline-vector-judgment","vector_filename":"0010nnnnmmmm1110_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"dmuls-l","pattern":"0011nnnnmmmm1101","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm1101_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"dmulu-l","pattern":"0011nnnnmmmm0101","route":"offline-vector-judgment","vector_filename":"0011nnnnmmmm0101_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"sts-mach","pattern":"0000nnnn00011010","route":"manual-oracle-before-core","vector_filename":"0000nnnn00011010_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"sts-macl","pattern":"0000nnnn00001010","route":"manual-oracle-before-core","vector_filename":"0000nnnn00001010_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}}
  ]
}
```

```b4-prepared-json
{
  "schema": 1,
  "status": "input-census-only",
  "forms": [
    {"form":"shll","pattern":"0100nnnn00000000","route":"offline-vector-judgment","vector_filename":"0100nnnn00000000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"shll2","pattern":"0100nnnn00001000","route":"offline-vector-judgment","vector_filename":"0100nnnn00001000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"shll8","pattern":"0100nnnn00011000","route":"offline-vector-judgment","vector_filename":"0100nnnn00011000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"shlr2","pattern":"0100nnnn00001001","route":"offline-vector-judgment","vector_filename":"0100nnnn00001001_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"shlr8","pattern":"0100nnnn00011001","route":"offline-vector-judgment","vector_filename":"0100nnnn00011001_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"shlr16","pattern":"0100nnnn00101001","route":"offline-vector-judgment","vector_filename":"0100nnnn00101001_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"shal","pattern":"0100nnnn00100000","route":"offline-vector-judgment","vector_filename":"0100nnnn00100000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"shar","pattern":"0100nnnn00100001","route":"offline-vector-judgment","vector_filename":"0100nnnn00100001_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"shad","pattern":"0100nnnnmmmm1100","route":"offline-vector-judgment","vector_filename":"0100nnnnmmmm1100_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"rotl","pattern":"0100nnnn00000100","route":"offline-vector-judgment","vector_filename":"0100nnnn00000100_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"rotr","pattern":"0100nnnn00000101","route":"offline-vector-judgment","vector_filename":"0100nnnn00000101_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"rotcr","pattern":"0100nnnn00100101","route":"offline-vector-judgment","vector_filename":"0100nnnn00100101_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}}
  ]
}
```

## B6 prepared evidence

**Status: authored expectations and the B6 input-only census are complete before Core execution. All eight candidates retain their frozen offline-vector route; this section does not claim result judgment.**

Source: Renesas, *SH-4 Software Manual*, REJ09B0318-0600 Rev. 6.00, [official manual](https://www.renesas.com/en/document/mas/sh-4-software-manual?language=en). Table 7.3 (p. 152) and the system-register instruction table (pp. 157–158) give the B6 operations and encodings. The per-instruction descriptions are §9.13 `CLRMAC` (p. 230), §9.17 `DIV0S` (p. 237), §9.52 `LDS` (p. 319), and §9.93 `STS` (p. 389). The alignment predicate uses §2.5 (p. 17), which requires a longword access at a 4-byte boundary, and §5.6.2(6) (p. 104), which classifies an unaligned longword access as a data address error. These are manual-derived operation expectations and input-only exclusions, not hardware-test claims.

Each direct case executes in the program profile at an aligned PC, retires once, advances PC by two, and preserves all unrelated state. `DIV0S` overwrites Q, M, and T from the operand sign bits while preserving other SR bits. `LDS` and `LDS.L` update only the selected MAC register and, for post-increment, the address register. `STS.L` stores one longword at the decremented address and leaves surrounding memory untouched. Transfer cases include aligned success and unaligned/fault boundaries; failure checks assert the existing Core contract that a failed transfer does not partially change the MAC register, address register, memory, or retirement count.

| Form | Route and manual operation citation | Authored direct expectation | Input census |
|---|---|---|
| `clrmac` | `offline-vector-judgment`; §9.13, p. 230 | With `MACH=0x89abcdef` and `MACL=0x01234567`, clears both to zero; leaves SR and GPRs unchanged. | 500 total; 500 admitted; no exclusions. |
| `div0s` | `offline-vector-judgment`; §9.17, p. 237 | Across all `(MSB(Rn),MSB(Rm))` pairs `(0,0),(1,0),(0,1),(1,1)`, writes `(Q,M,T)=(Rn[31],Rm[31],Rn[31] XOR Rm[31])`; preserves operands and all other SR bits. | 500 total; 500 admitted; no exclusions. |
| `lds-mach` | `offline-vector-judgment`; §9.52, p. 319 | `R4=0x80000001` writes `MACH=0x80000001`; preserves MACL, R4, and SR. | 500 total; 500 admitted; no exclusions. |
| `lds-macl` | `offline-vector-judgment`; §9.52, p. 319 | `R5=0x7fffffff` writes `MACL=0x7fffffff`; preserves MACH, R5, and SR. | 500 total; 500 admitted; no exclusions. |
| `lds-l-mach` | `offline-vector-judgment`; §9.52, p. 319 | With `R6=0x8c010080` and longword `[0x8c010080]=0x89abcdef`, loads MACH and advances R6 to `0x8c010084`; memory is unchanged. An unaligned source is refused at the fault boundary without partial state change. | 500 total; 137 admitted; 363 excluded by `unaligned-data`. |
| `lds-l-macl` | `offline-vector-judgment`; §9.52, p. 319 | With `R7=0x8c010080` and longword `[0x8c010080]=0x01234567`, loads MACL and advances R7 to `0x8c010084`; memory is unchanged. An unaligned source is refused at the fault boundary without partial state change. | 500 total; 131 admitted; 369 excluded by `unaligned-data`. |
| `sts-l-mach` | `offline-vector-judgment`; §9.93, p. 389 | With `R15=0x8c010100` and `MACH=0x89abcdef`, stores that longword at `0x8c0100fc` and decrements R15 to `0x8c0100fc`; neighboring bytes are unchanged. An unaligned or unmapped destination does not partially update R15 or memory. | 500 total; 124 admitted; 376 excluded by `unaligned-data`. |
| `sts-l-macl` | `offline-vector-judgment`; §9.93, p. 389 | With `R15=0x8c010100` and `MACL=0x01234567`, stores that longword at `0x8c0100fc` and decrements R15 to `0x8c0100fc`; neighboring bytes are unchanged. An unaligned or unmapped destination does not partially update R15 or memory. | 500 total; 131 admitted; 369 excluded by `unaligned-data`. |

The frozen manifest has one 500-record input file for each B6 pattern. The input-only census passed across all 4,000 records: 2,523 admitted and 1,477 excluded, all four nonzero exclusion counts due only to `unaligned-data`; every other ordered rule had zero matches. For the two longword transfer families, the effective access comes from the encoded base register and initial address; `LDS.L` reads `[Rm]`, while `STS.L` writes `[Rn-4]`. The existing `unaligned-data` rule applies the manual's four-byte alignment requirement to those accesses. It does not inspect or depend on a Core result.

```b6-prepared-json
{
  "schema": 1,
  "status": "input-census-only",
  "forms": [
    {"form":"clrmac","pattern":"0000000000101000","route":"offline-vector-judgment","vector_filename":"0000000000101000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"div0s","pattern":"0010nnnnmmmm0111","route":"offline-vector-judgment","vector_filename":"0010nnnnmmmm0111_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"lds-mach","pattern":"0100mmmm00001010","route":"offline-vector-judgment","vector_filename":"0100mmmm00001010_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"lds-macl","pattern":"0100mmmm00011010","route":"offline-vector-judgment","vector_filename":"0100mmmm00011010_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"lds-l-mach","pattern":"0100mmmm00000110","route":"offline-vector-judgment","vector_filename":"0100mmmm00000110_sz0_pr0.json.bin","total":500,"admitted":137,"excluded":{"unaligned-data":363}},
    {"form":"lds-l-macl","pattern":"0100mmmm00010110","route":"offline-vector-judgment","vector_filename":"0100mmmm00010110_sz0_pr0.json.bin","total":500,"admitted":131,"excluded":{"unaligned-data":369}},
    {"form":"sts-l-mach","pattern":"0100nnnn00000010","route":"offline-vector-judgment","vector_filename":"0100nnnn00000010_sz0_pr0.json.bin","total":500,"admitted":124,"excluded":{"unaligned-data":376}},
    {"form":"sts-l-macl","pattern":"0100nnnn00010010","route":"offline-vector-judgment","vector_filename":"0100nnnn00010010_sz0_pr0.json.bin","total":500,"admitted":131,"excluded":{"unaligned-data":369}}
  ]
}
```

## B7 manual expectations

### Frozen inventory correction

The 14 B7 bit patterns, vector filenames, program-only profiles, and offline-vector routes remain unchanged. The frozen names for the four immediate GBR logical forms were rotated across opcodes. Renesas Table 7.5 assigns `11001100` to `TST.B`, `11001101` to `AND.B`, `11001110` to `XOR.B`, and `11001111` to `OR.B`; the corrected labels now match those encodings. The form count remains 14 and no route or admission changed. Candidate identity was recomputed from `fa7ddbf02c542c282d97091dc7e5b609c849d8a639dcfbb7d0b55a1b7240bad2` to `bb230d071c37dddca6fc3f8009f834145c2c9c48e4824ea3524d5e6279a230b5` before any B7 Core edit. ([Renesas SH-4 Software Manual, Table 7.5, p. 154](https://www.renesas.com/en/document/mas/sh-4-software-manual))

### Authored operation expectations

Manual values below were authored before B7 Core changes. Every form is admitted only in the program profile and directly refused in diagnostic and scene. Successful direct cases retire once and advance PC by two; unrelated registers and SR bits remain unchanged. Memory forms use the checked access seam, preserve unaffected memory, and commit register or memory results only after the access succeeds. Unaligned word/longword accesses and failed memory resolutions preserve the affected state and retirement count.

| Form | Exact manual operation reference | Authored direct expectation |
|---|---|---|
| `ldc-gbr` | §9.50, pp. 312–314 | `LDC R3,GBR` with `R3=0x89abcdef` sets `GBR=0x89abcdef`; R3 and SR are unchanged. The manual explicitly permits this form in user mode. |
| `ldc-l-gbr` | §9.50, pp. 312–315 | `LDC.L @R6+,GBR` with `R6=0x8c010080` and `[0x8c010080]=0x89abcdef` sets GBR to that longword and advances R6 to `0x8c010084`; memory is unchanged. |
| `stc-gbr` | §9.92, pp. 384–386 | `STC GBR,R4` copies `GBR=0x89abcdef` to R4 and preserves SR. The operation table and description name GBR as the source. The pseudocode line for `STCGBR` assigns SGR instead; that internal inconsistency is recorded, and this expectation follows the instruction table/description. In the pinned file, all 467 cases whose destination is not subsequently changed by the fixed `ADD R1,R1` agree with GBR as the source. |
| `stc-l-gbr` | §9.92, pp. 384–387 | `STC.L GBR,@-R5` with `R5=0x8c010104` and `GBR=0x89abcdef` stores that longword at `0x8c010100`, decrements R5 to `0x8c010100`, and preserves neighboring memory. |
| `mov-b-gbr-load` | §9.58, pp. 339–341 | `MOV.B @(3,GBR),R0` reads one byte at `GBR+3`; byte `0x80` sign-extends to R0=`0xffffff80`. |
| `mov-w-gbr-load` | §9.58, pp. 339–341 | `MOV.W @(2,GBR),R0` reads one word at `GBR+4`; word `0x8001` sign-extends to R0=`0xffff8001`. |
| `mov-l-gbr-load` | §9.58, pp. 339–341 | `MOV.L @(3,GBR),R0` reads one longword at `GBR+12`; value `0x89abcdef` is copied to R0. |
| `mov-b-gbr-store` | §9.58, pp. 339–342 | `MOV.B R0,@(3,GBR)` stores the low byte of R0 (`0x78` for R0=`0x12345678`) at `GBR+3`; neighboring bytes remain unchanged. |
| `mov-w-gbr-store` | §9.58, pp. 339–342 | `MOV.W R0,@(2,GBR)` stores the low word of R0 (`0x5678` for R0=`0x12345678`) at `GBR+4`; neighboring memory remains unchanged. |
| `mov-l-gbr-store` | §9.58, pp. 339–342 | `MOV.L R0,@(3,GBR)` stores R0=`0x12345678` at `GBR+12`; neighboring memory remains unchanged. |
| `tst-b-gbr` | Table 7.5, p. 154; §9.101, pp. 404–406 | `TST.B #0x5a,@(R0,GBR)` with the addressed byte `0xa5` leaves memory unchanged and sets T=1 because `0xa5 & 0x5a` is zero. It performs one byte read and no write. |
| `and-b-gbr` | Table 7.5, p. 154; §9.4, pp. 212–213 | `AND.B #0x5a,@(R0,GBR)` with the addressed byte `0xa5` reads `GBR+R0`, writes `0x00` to the same byte, and leaves T unchanged. |
| `xor-b-gbr` | Table 7.5, p. 154; §9.102, pp. 406–407 | `XOR.B #0x5a,@(R0,GBR)` with the addressed byte `0xa5` reads `GBR+R0`, writes `0xff` to the same byte, and leaves T unchanged. |
| `or-b-gbr` | Table 7.5, p. 154; §9.73, pp. 358–360 | `OR.B #0x5a,@(R0,GBR)` with the addressed byte `0xa5` reads `GBR+R0`, writes `0xff` to the same byte, and leaves T unchanged. |

For displacement `MOV`, the eight-bit displacement is zero-extended and scaled by operand width (1, 2, or 4); the destination register for loads is always R0. For indexed immediate operations the byte address is the unscaled 32-bit sum `GBR+R0`. `AND.B`, `XOR.B`, and `OR.B` perform one ordered byte read followed by a same-address byte write; `TST.B` only reads. These memory rules are checked against each record's access trace, including direction, address, width, value, and order.

## B7 prepared evidence

### Input-only census

The pinned corpus files were hash-verified before census. This stage classifies only the opcode and initial state; it does not execute B7 in the Core or judge final results. The only nonzero input exclusion is the existing `unaligned-data` rule, sourced to §2.5 (p. 17) and §5.6.2(6) (p. 104). The four control-register transfers are unprivileged in the manual, so none match `privileged-in-user`. No separate address-range or generator exclusion was needed: the offline judge observes accesses on a flat 32-bit bus and records the exact unsigned effective address.

| Form | Route | Vector file | Total | Admitted | Excluded |
|---|---|---|---:|---:|---:|
| `ldc-gbr` | `offline-vector-judgment` | `0100mmmm00011110_sz0_pr0.json.bin` | 500 | 500 | — |
| `ldc-l-gbr` | `offline-vector-judgment` | `0100mmmm00010111_sz0_pr0.json.bin` | 500 | 120 | 380 `unaligned-data` |
| `stc-gbr` | `offline-vector-judgment` | `0000nnnn00010010_sz0_pr0.json.bin` | 500 | 500 | — |
| `stc-l-gbr` | `offline-vector-judgment` | `0100nnnn00010011_sz0_pr0.json.bin` | 500 | 118 | 382 `unaligned-data` |
| `mov-b-gbr-load` | `offline-vector-judgment` | `11000100dddddddd_sz0_pr0.json.bin` | 500 | 500 | — |
| `mov-w-gbr-load` | `offline-vector-judgment` | `11000101dddddddd_sz0_pr0.json.bin` | 500 | 253 | 247 `unaligned-data` |
| `mov-l-gbr-load` | `offline-vector-judgment` | `11000110dddddddd_sz0_pr0.json.bin` | 500 | 133 | 367 `unaligned-data` |
| `mov-b-gbr-store` | `offline-vector-judgment` | `11000000dddddddd_sz0_pr0.json.bin` | 500 | 500 | — |
| `mov-w-gbr-store` | `offline-vector-judgment` | `11000001dddddddd_sz0_pr0.json.bin` | 500 | 225 | 275 `unaligned-data` |
| `mov-l-gbr-store` | `offline-vector-judgment` | `11000010dddddddd_sz0_pr0.json.bin` | 500 | 116 | 384 `unaligned-data` |
| `tst-b-gbr` | `offline-vector-judgment` | `11001100iiiiiiii_sz0_pr0.json.bin` | 500 | 500 | — |
| `and-b-gbr` | `offline-vector-judgment` | `11001101iiiiiiii_sz0_pr0.json.bin` | 500 | 500 | — |
| `xor-b-gbr` | `offline-vector-judgment` | `11001110iiiiiiii_sz0_pr0.json.bin` | 500 | 500 | — |
| `or-b-gbr` | `offline-vector-judgment` | `11001111iiiiiiii_sz0_pr0.json.bin` | 500 | 500 | — |

The 14 files total 7,000 records: 4,965 admitted and 2,035 excluded, all by `unaligned-data`. Every other ordered rule has zero matches and no classifier failures occurred. The prepared-stage action rehashes these inputs and replays the census against the staged ledger. This proves the exclusion counts only; result agreement remains for the post-implementation judge.

```b7-prepared-json
{
  "schema": 1,
  "status": "input-census-only",
  "forms": [
    {"form":"ldc-gbr","pattern":"0100mmmm00011110","route":"offline-vector-judgment","vector_filename":"0100mmmm00011110_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"ldc-l-gbr","pattern":"0100mmmm00010111","route":"offline-vector-judgment","vector_filename":"0100mmmm00010111_sz0_pr0.json.bin","total":500,"admitted":120,"excluded":{"unaligned-data":380}},
    {"form":"stc-gbr","pattern":"0000nnnn00010010","route":"offline-vector-judgment","vector_filename":"0000nnnn00010010_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"stc-l-gbr","pattern":"0100nnnn00010011","route":"offline-vector-judgment","vector_filename":"0100nnnn00010011_sz0_pr0.json.bin","total":500,"admitted":118,"excluded":{"unaligned-data":382}},
    {"form":"mov-b-gbr-load","pattern":"11000100dddddddd","route":"offline-vector-judgment","vector_filename":"11000100dddddddd_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"mov-w-gbr-load","pattern":"11000101dddddddd","route":"offline-vector-judgment","vector_filename":"11000101dddddddd_sz0_pr0.json.bin","total":500,"admitted":253,"excluded":{"unaligned-data":247}},
    {"form":"mov-l-gbr-load","pattern":"11000110dddddddd","route":"offline-vector-judgment","vector_filename":"11000110dddddddd_sz0_pr0.json.bin","total":500,"admitted":133,"excluded":{"unaligned-data":367}},
    {"form":"mov-b-gbr-store","pattern":"11000000dddddddd","route":"offline-vector-judgment","vector_filename":"11000000dddddddd_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"mov-w-gbr-store","pattern":"11000001dddddddd","route":"offline-vector-judgment","vector_filename":"11000001dddddddd_sz0_pr0.json.bin","total":500,"admitted":225,"excluded":{"unaligned-data":275}},
    {"form":"mov-l-gbr-store","pattern":"11000010dddddddd","route":"offline-vector-judgment","vector_filename":"11000010dddddddd_sz0_pr0.json.bin","total":500,"admitted":116,"excluded":{"unaligned-data":384}},
    {"form":"tst-b-gbr","pattern":"11001100iiiiiiii","route":"offline-vector-judgment","vector_filename":"11001100iiiiiiii_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"and-b-gbr","pattern":"11001101iiiiiiii","route":"offline-vector-judgment","vector_filename":"11001101iiiiiiii_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"xor-b-gbr","pattern":"11001110iiiiiiii","route":"offline-vector-judgment","vector_filename":"11001110iiiiiiii_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"or-b-gbr","pattern":"11001111iiiiiiii","route":"offline-vector-judgment","vector_filename":"11001111iiiiiiii_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}}
  ]
}
```

## B8 prepared evidence

**Status: manual expectations and the disposition for all thirteen frozen forms were authored before B8 Core work. The input census below classifies only each opcode and initial state; none of the B8 operations has been judged against Core results yet.**

### Frozen inventory label correction

The frozen `LDC Rn_BANK` and `LDC.L @Rm+,Rn_BANK` labels were exchanged. Renesas §9.50 (p. 313) and Table 7.8 (p. 156) assign `0100mmmm1nnn1110` to register `LDC Rm,Rn_BANK` and `0100mmmm1nnn0111` to `LDC.L @Rm+,Rn_BANK`. The patterns, files, routes, profile lists, and 13-form count are unchanged; only the form labels now match the manual. The candidate identity was recomputed from `bb230d071c37dddca6fc3f8009f834145c2c9c48e4824ea3524d5e6279a230b5` to `14a9bea3b342b81f94fa876d252206f0ec9d2d2e3d949191660bf3223179d18a` before B8 Core work.

Source: Renesas, *SH-4 Software Manual*, REJ09B0318-0600 Rev. 6.00, [official manual](https://www.renesas.com/en/document/mas/sh-4-software-manual). Table 7.8 (p. 156) lists the system-control encodings and privileged status. It marks CLRS and SETS unprivileged and DBR/Rn_BANK transfers privileged. The operation descriptions are §9.14 CLRS (pp. 231–232), §9.50 LDC (pp. 312–315), §9.81 SETS (pp. 369–370), §9.92 STC (pp. 384–387), and §9.99 TAS (pp. 400–402). TAS reads one byte, sets T when the old byte is zero, sets bit 7, then writes that byte back; the manual says the two accesses occur without an intervening access.

The direct expectations below use the program profile and an even instruction PC. Successful instructions retire once and advance PC by two. CLRS and SETS alter only SR.S (bit 1), preserving every other modeled SR bit, including T; both are tested with MD=0 because the manual does not mark them privileged. TAS uses `Rn=0x8c002203`: old byte `0x00` produces T=1 and byte `0x80`; old byte `0x7f` produces T=0 and byte `0xff`; old byte `0x80` produces T=0 and remains `0x80`. Each case performs exactly one byte read followed by one byte write at the same address and preserves neighboring bytes. A rejected TAS store leaves T, memory, PC and retirement unchanged.

The ten explicit unsupported stops remain unsupported in the program profile in both user and supervisor mode. The tested encodings cover every DBR source/destination GPR, every Rn_BANK index 0–7 with all 16 GPR operands, and every SGR source GPR. Each refusal stops as `UNSUPPORTED_OPCODE` before changing PC, retirement, SR, GPRs, banks, control state or memory, and performs no data read or write. Existing scene `STC SGR,Rn` and `STC.L SGR,@-Rn` retain their prior behavior. The inherited program refusals for TRAPA, RTE and both LDC SR forms are separate from B8's thirteen candidates.

| Form | Route and source | Authored direct expectation and input-only count |
|---|---|---|
| `ldc-dbr` | `tested-unsupported-stop`; D-06; Table 7.8, p. 156; §9.50, pp. 312–315 | All source GPR encodings refuse unchanged in user and supervisor mode. Input: 500 total, 260 admitted, 240 `privileged-in-user`; result remains unjudged. |
| `ldc-l-dbr` | `tested-unsupported-stop`; D-06; Table 7.8, p. 156; §9.50, pp. 312–315 | All source GPR encodings refuse before a data access or post-increment. Input: 500 total, 61 admitted, 258 `privileged-in-user`, 181 `unaligned-data`; result remains unjudged. |
| `stc-dbr` | `tested-unsupported-stop`; D-06; Table 7.8, p. 156; §9.92, pp. 384–387 | All destination GPR encodings refuse unchanged in user and supervisor mode. Input: 500 total, 258 admitted, 242 `privileged-in-user`; result remains unjudged. |
| `stc-l-dbr` | `tested-unsupported-stop`; D-06; Table 7.8, p. 156; §9.92, pp. 384–387 | All destination GPR encodings refuse before a data access or pre-decrement. Input: 500 total, 73 admitted, 254 `privileged-in-user`, 173 `unaligned-data`; result remains unjudged. |
| `ldc-l-rn-bank` | `tested-unsupported-stop`; D-06; Table 7.8, p. 156; §9.50, pp. 312–315 | All source GPRs and bank indexes refuse before a data access or post-increment. Input: 500 total, 66 admitted, 248 `privileged-in-user`, 186 `unaligned-data`; result remains unjudged. |
| `ldc-rn-bank` | `tested-unsupported-stop`; D-06; Table 7.8, p. 156; §9.50, pp. 312–315 | All 16 source GPRs and bank indexes 0–7 refuse without changing the selected bank register. Input: 500 total, 249 admitted, 251 `privileged-in-user`; result remains unjudged. |
| `stc-rn-bank` | `tested-unsupported-stop`; D-06; Table 7.8, p. 156; §9.92, pp. 384–387 | All bank indexes and destination GPRs refuse without changing either bank. Input: 500 total, 241 admitted, 259 `privileged-in-user`; result remains unjudged. |
| `stc-l-rn-bank` | `tested-unsupported-stop`; D-06; Table 7.8, p. 156; §9.92, pp. 384–387 | All bank indexes and destination GPRs refuse before a data access or pre-decrement. Input: 500 total, 45 admitted, 256 `privileged-in-user`, 199 `unaligned-data`; result remains unjudged. |
| `ldc-sgr` | `tested-unsupported-stop`; D-06; Table 7.8, p. 156; §9.50, pp. 312–315 | All source GPR encodings refuse unchanged. This pattern has no pinned input file. |
| `ldc-l-sgr` | `tested-unsupported-stop`; D-06; Table 7.8, p. 156; §9.50, pp. 312–315 | All source GPR encodings refuse before a data access or post-increment. This pattern has no pinned input file. |
| `clrs` | `offline-vector-judgment`; §9.14, pp. 231–232; Table 7.8, p. 156 | With SR=`0x000083f2` and T=1, clears only S, yielding SR=`0x000083f0`, leaves T=1 and retires once. Input: 500/500 admitted. |
| `sets` | `offline-vector-judgment`; §9.81, pp. 369–370; Table 7.8, p. 156 | With SR=`0x000083f0` and T=0, sets only S, yielding SR=`0x000083f2`, leaves T=0 and retires once. Input: 500/500 admitted. |
| `tas-b` | `offline-vector-judgment`; §9.99, pp. 400–402 | Uses the documented byte read, T result and bit-7 write sequence at `[Rn]`. Input: 500/500 admitted. |

The hash-verified eleven files contain 5,500 records: 2,753 are admitted and 2,747 are excluded by the existing `privileged-in-user` (2,008) and `unaligned-data` (739) rules. The privilege rule extends to DBR and Rn_BANK because §9.50 identifies these LDC/LDC.L destinations as privileged; longword alignment is independently covered by §2.5 (p. 17) and §5.6.2(6) (p. 104). No result-dependent rule or new exclusion category was introduced. The eight vector-backed stop forms were censused only to verify the input filters; they remain outside the result ledger. The first replay had misread the encoded source register for the two `LDC.L` forms as bits 7–4; §9.50 places that register in bits 11–8. The input classifier and the two resulting alignment counts were corrected and replayed before vector result judgment; this census reads only opcodes and initial state.

```b8-prepared-json
{
  "schema": 1,
  "status": "input-census-only",
  "forms": [
    {"form":"ldc-dbr","pattern":"0100mmmm11111010","route":"tested-unsupported-stop","vector_filename":"0100mmmm11111010_sz0_pr0.json.bin","total":500,"admitted":260,"excluded":{"privileged-in-user":240}},
    {"form":"ldc-l-dbr","pattern":"0100mmmm11110110","route":"tested-unsupported-stop","vector_filename":"0100mmmm11110110_sz0_pr0.json.bin","total":500,"admitted":61,"excluded":{"privileged-in-user":258,"unaligned-data":181}},
    {"form":"stc-dbr","pattern":"0000nnnn11111010","route":"tested-unsupported-stop","vector_filename":"0000nnnn11111010_sz0_pr0.json.bin","total":500,"admitted":258,"excluded":{"privileged-in-user":242}},
    {"form":"stc-l-dbr","pattern":"0100nnnn11110010","route":"tested-unsupported-stop","vector_filename":"0100nnnn11110010_sz0_pr0.json.bin","total":500,"admitted":73,"excluded":{"privileged-in-user":254,"unaligned-data":173}},
    {"form":"ldc-l-rn-bank","pattern":"0100mmmm1nnn0111","route":"tested-unsupported-stop","vector_filename":"0100mmmm1nnn0111_sz0_pr0.json.bin","total":500,"admitted":66,"excluded":{"privileged-in-user":248,"unaligned-data":186}},
    {"form":"ldc-rn-bank","pattern":"0100mmmm1nnn1110","route":"tested-unsupported-stop","vector_filename":"0100mmmm1nnn1110_sz0_pr0.json.bin","total":500,"admitted":249,"excluded":{"privileged-in-user":251}},
    {"form":"stc-rn-bank","pattern":"0000nnnn1mmm0010","route":"tested-unsupported-stop","vector_filename":"0000nnnn1mmm0010_sz0_pr0.json.bin","total":500,"admitted":241,"excluded":{"privileged-in-user":259}},
    {"form":"stc-l-rn-bank","pattern":"0100nnnn1mmm0011","route":"tested-unsupported-stop","vector_filename":"0100nnnn1mmm0011_sz0_pr0.json.bin","total":500,"admitted":45,"excluded":{"privileged-in-user":256,"unaligned-data":199}},
    {"form":"ldc-sgr","pattern":"0100mmmm00111010","route":"tested-unsupported-stop","vector_filename":null,"total":null,"admitted":null,"excluded":{}},
    {"form":"ldc-l-sgr","pattern":"0100mmmm00110110","route":"tested-unsupported-stop","vector_filename":null,"total":null,"admitted":null,"excluded":{}},
    {"form":"clrs","pattern":"0000000001001000","route":"offline-vector-judgment","vector_filename":"0000000001001000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"sets","pattern":"0000000001011000","route":"offline-vector-judgment","vector_filename":"0000000001011000_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}},
    {"form":"tas-b","pattern":"0100nnnn00011011","route":"offline-vector-judgment","vector_filename":"0100nnnn00011011_sz0_pr0.json.bin","total":500,"admitted":500,"excluded":{}}
  ]
}
```
## Independent operation expectations

The values below are authored before the B2 Core rows. Unless stated otherwise, each case runs exactly one instruction at an aligned PC, must retire once, advance PC by two, perform no data access, and leave all registers unchanged except where specified. Every comparison replaces only SR.T and preserves the remaining SR bits, including Q and M. The manual's instruction table marks the comparison result as the T bit result; the exact predicates and the immediate extension are stated below.

Source: [Renesas SH7750, SH7750S, SH7750R Group User's Manual: Hardware, R01UH0456EJ0702 Rev. 7.02](https://www.renesas.com/en/document/mah/sh7750-sh7750s-sh7750r-group-users-manual-hardware).

| Form | Manual operation citation | Authored boundary cases |
|---|---|---|
| `cmp-eq-reg` | §7, Table 7.4, p. 219 | Rn=Rm=0x80000000 sets T; Rn=0x7fffffff and Rm=0x80000000 clears T. |
| `cmp-eq-imm` | §7, §7.2 immediate notation, p. 214 | Immediate 0x80 sign-extends to 0xffffff80: R0=0xffffff80 sets T; R0=0x00000080 clears T. |
| `cmp-hs` | §7, Table 7.4, p. 219 | Unsigned Rn=0x80000000 is >= Rm=0x7fffffff; the reverse is false; equality is true. |
| `cmp-ge` | §7, Table 7.4, p. 219 | Signed Rn=0x7fffffff is >= Rm=0x80000000; the reverse is false; equality is true. |
| `cmp-hi` | §7, Table 7.4, p. 219 | Unsigned Rn=0x80000000 is > Rm=0x7fffffff; equality is false. |
| `cmp-gt` | §7, Table 7.4, p. 219 | Signed Rn=0x7fffffff is > Rm=0x80000000; the reverse and equality are false. |
| `cmp-pl` | §7, Table 7.4, p. 219 | Rn=1 sets T; Rn=0 and Rn=0xffffffff clear T. |
| `cmp-str` | §7, Table 7.4, p. 219 | With Rn=0x10203040, compare separately against 0xff203040, 0x10ff3040, 0x1020ff40 and 0x102030ff; each sets T. Rm=0x50607080 clears T. |
| `cmp-pz` | §7, Table 7.4, p. 219 | Rn=1 and Rn=0 set T; Rn=0xffffffff and Rn=0x80000000 clear T. |
| `movt` | §7, Table 7.3, p. 218 | With initial T=0, selected Rn becomes 0; with T=1, selected Rn becomes 1. SR is unchanged. |
| `clrt` | §7, Table 7.8, p. 223 | Clears T from either entering T state while preserving Q, M and every other SR bit. |
| `sett` | §7, Table 7.8, p. 223 | Sets T from either entering T state while preserving Q, M and every other SR bit. |

`CMP/PL` is strictly greater than zero; `CMP/PZ` is greater than or equal to zero. The distinct boundary rows above prevent the two encodings from being conflated. `CMP/STR` checks for any equal corresponding byte lane, with one authored match at each of the four positions.

## B9 prepared evidence

**Status: the PREF oracle and all eight unsupported-stop contracts were recorded before B9 Core work. This section classifies only pinned opcodes and initial state; no B9 vector result has been judged against the Core.**

Source: Renesas, *SH-4 Software Manual*, REJ09B0318-0600 Rev. 6.00, [official manual](https://www.renesas.com/en/document/mas/sh-4-software-manual). The PREF behavior is in §4.3.9 (pp. 70–71) and §9.74 (p. 360); store-queue address space and transfer behavior are in §4.6.3 (pp. 79–80). The cache-block and longword operations are in §§9.61 and 9.70–9.72 (pp. 346, 355–357). User-mode address errors and alignment are in §3.3.1 (p. 28) and §5.6.2(6) (p. 104). The privileged status of SLEEP and LDTLB is in Table 7.8 (p. 156), §9.53 (p. 321), §9.91 (p. 383), and §5.6.2(9) (p. 107). MAC.L and MAC.W are §§9.54–9.55 (pp. 323–327).

PREF is a cache hint: a cache hit, a TLB miss, or a protection violation has no architectural effect and does not raise an exception. Its ordinary cacheable-RAM use is therefore a no-op in this Core, which does not model the operand cache. In the program profile, successful PREF retires once and advances PC by two; all modeled registers and memory remain unchanged and it makes no data-bus access. The manual also defines PREF as a 32-byte store-queue transfer in the `0xe0000000`–`0xe3ffffff` window. Since Dreamblast does not model store queues, any PREF operand in that window is refused as `UNSUPPORTED_OPCODE` before retirement, state mutation, or data access. The same no-op oracle applies to low address bits other than zero and to the tested P0/P1 RAM aliases; PREF does not impose longword alignment.

The stop contracts below apply to every encoded operand in the program profile, in both user and supervisor mode. Each unsupported instruction has no B9 decode row and returns `UNSUPPORTED_OPCODE` before retirement, PC advance, register or memory mutation, or data access. The three cache/MMU forms remain stopped by D-06 even when their corpus input passes the input-only filter. The MAC forms have no pinned file; SLEEP's file is retained only for input census because its generator stalls PC and is not a reliable result oracle. All eight stops remain outside `FORMS`; PREF is registered in `FORMS` but remains unjudged by vectors.

| Form | Route | Source or stop contract | Pinned file and input-only census |
|---|---|---|---|
| `pref` | `manual-oracle-before-core` | §4.3.9, pp. 70–71; §4.6.3, pp. 79–80; §9.74, p. 360. Cacheable RAM is an architectural no-op here: PC += 2, retired += 1, no data access, and all modeled state unchanged. Store-queue addresses `0xe0000000`–`0xe3ffffff` refuse before mutation because store-queue transfer is outside this model. | No file; registered as the one executed no-file form and listed as unjudged in the ledger. |
| `mac-l` | `tested-unsupported-stop` | D-06; §§9.54–9.55, pp. 323–327. No independent result fixture is available; remain unsupported. | No file. |
| `mac-w` | `tested-unsupported-stop` | D-06; §§9.54–9.55, pp. 323–327. No independent result fixture is available; remain unsupported. | No file. |
| `sleep` | `tested-unsupported-stop` | D-06; Table 7.8, p. 156; §9.91, p. 383. Remain unsupported in both privilege modes. | `0000000000011011_sz0_pr0.json.bin`: 500 total, 253 admitted, 247 `privileged-in-user`; input census only. |
| `ldtlb` | `tested-unsupported-stop` | D-06; Table 7.8, p. 156; §9.53, p. 321. Remain unsupported in both privilege modes; the MMU/TLB is outside this model. | `0000000000111000_sz0_pr0.json.bin`: 500 total, 253 admitted, 247 `privileged-in-user`; input census only. |
| `movca-l` | `tested-unsupported-stop` | D-06; §9.61, p. 346. This is a longword store and can raise a data address error; it remains unsupported in both privilege modes. | `0000nnnn11000011_sz0_pr0.json.bin`: 500 total, 107 admitted, 126 `address-in-user`, 267 `unaligned-data`; input census only. |
| `ocbi` | `tested-unsupported-stop` | D-06; §9.70, p. 355. Remain unsupported in both privilege modes. Rn selects an operand-cache block; no byte/word/longword alignment filter is applied. | `0000nnnn10010011_sz0_pr0.json.bin`: 500 total, 397 admitted, 103 `address-in-user`; input census only. |
| `ocbp` | `tested-unsupported-stop` | D-06; §9.71, p. 356. Remain unsupported in both privilege modes. Rn selects an operand-cache block; no byte/word/longword alignment filter is applied. | `0000nnnn10100011_sz0_pr0.json.bin`: 500 total, 373 admitted, 127 `address-in-user`; input census only. |
| `ocbwb` | `tested-unsupported-stop` | D-06; §9.72, p. 357. Remain unsupported in both privilege modes. Rn selects an operand-cache block; no byte/word/longword alignment filter is applied. | `0000nnnn10110011_sz0_pr0.json.bin`: 500 total, 370 admitted, 130 `address-in-user`; input census only. |

The input classifier uses the ordered rules `trapa-no-entry`, `privileged-in-user`, `enters-user-mode`, `rte-slot-old-bank`, `unaligned-fetch`, `address-in-user`, `unaligned-data`, then `self-branch`. The new address predicate reads only the candidate opcode, SR.MD, and Rn: P-area addresses in user mode are excluded outside the store-queue window. MOVCA.L's longword store is additionally alignment-checked; the OCB forms are not assigned a transfer width because the manual describes block selection by effective address and does not specify a data-transfer alignment requirement for them. The address predicate runs first so overlapping MOVCA.L cases receive one disjoint reason. The six hash-verified files contain 3,000 records: 1,753 admitted and 1,247 excluded—494 `privileged-in-user`, 486 `address-in-user`, and 267 `unaligned-data`. No rule is unused and no classifier failures occurred. These counts are input evidence only; the unsupported files remain unjudged.

```b9-prepared-json
{
  "schema": 1,
  "status": "input-census-only",
  "forms": [
    {"form":"pref","pattern":"0000nnnn10000011","route":"manual-oracle-before-core","vector_filename":null,"total":null,"admitted":null,"excluded":{}},
    {"form":"mac-l","pattern":"0000nnnnmmmm1111","route":"tested-unsupported-stop","vector_filename":null,"total":null,"admitted":null,"excluded":{}},
    {"form":"mac-w","pattern":"0100nnnnmmmm1111","route":"tested-unsupported-stop","vector_filename":null,"total":null,"admitted":null,"excluded":{}},
    {"form":"sleep","pattern":"0000000000011011","route":"tested-unsupported-stop","vector_filename":"0000000000011011_sz0_pr0.json.bin","total":500,"admitted":253,"excluded":{"privileged-in-user":247}},
    {"form":"ldtlb","pattern":"0000000000111000","route":"tested-unsupported-stop","vector_filename":"0000000000111000_sz0_pr0.json.bin","total":500,"admitted":253,"excluded":{"privileged-in-user":247}},
    {"form":"movca-l","pattern":"0000nnnn11000011","route":"tested-unsupported-stop","vector_filename":"0000nnnn11000011_sz0_pr0.json.bin","total":500,"admitted":107,"excluded":{"address-in-user":126,"unaligned-data":267}},
    {"form":"ocbi","pattern":"0000nnnn10010011","route":"tested-unsupported-stop","vector_filename":"0000nnnn10010011_sz0_pr0.json.bin","total":500,"admitted":397,"excluded":{"address-in-user":103}},
    {"form":"ocbp","pattern":"0000nnnn10100011","route":"tested-unsupported-stop","vector_filename":"0000nnnn10100011_sz0_pr0.json.bin","total":500,"admitted":373,"excluded":{"address-in-user":127}},
    {"form":"ocbwb","pattern":"0000nnnn10110011","route":"tested-unsupported-stop","vector_filename":"0000nnnn10110011_sz0_pr0.json.bin","total":500,"admitted":370,"excluded":{"address-in-user":130}}
  ]
}
```
