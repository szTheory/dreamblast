# Phase 19 float guest probe record

Measured with the retained pinned compiler (`build-phase9/prefix/bin/sh-elf-gcc`) under `FLOAT_FLAGS` from `tools/float_guest.py`
(`-std=c17 -m4-single-only -ml -ffreestanding -fno-builtin -fno-math-errno -ffp-contract=off -fno-common -fno-stack-protector -fno-pic -fno-pie -fno-unwind-tables -fno-asynchronous-unwind-tables -Os`), linked with `-nostdlib -nostartfiles -nodefaultlibs --no-undefined`, no libgcc, no undefined symbol.

## Result

- Rounding phases: **2** (explicit round to nearest, then round toward zero). The one-phase fallback was NOT needed.
- Profile: scene, unchanged (no profile switch).
- Final image: 368 bytes, sha256 `79e9f4b520a8c5c2d305a8cdbcf50c37d0dd30a63f8014706b7ed8be2582cf18`; two consecutive builds identical.
- Reachable code words from the entry: 124 executed, 76 distinct. Every one decodes in the scene profile (existing scene rows of `src/db_cpu.c` with every `DB_OP_FPU` row skipped, plus the 20 pinned float rows of `float_pins.json`). No later-phase float form (compare, truncate, integer-to-float, divide, square root, fused multiply-add, constants, negate, absolute value), no call, no link-register save, no sleep.

## Emitted mnemonics of the final source (code only)

Float: `lds Rm,fpscr` (x2), `fmov.s @Rm,FRn`, `fmov.s @Rm+,FRn`, `fmov.s FRm,@Rn`, `fadd` (x2), `fsub` (x2), `fmul` (x2).
Integer (all scene rows): `mov.l` literal and displacement stores, `mov #imm`, `mov Rm,Rn`, `mov.w @Rm,Rn`, `mov.w Rm,@Rn`, `mov.w` literal, `add #imm`, `add Rm,Rn`, `dt`, `bf/s`, `bra`, `nop`.

## Reshapes made (each trial repeated after the change)

1. First trial used the compiler builtin that sets the status register. It preserved the other bits through a read-modify-write
   (`sts fpscr,Rn; xor; and; xor; lds`), and `xor` (0x212a, 0x217a) and `and Rm,Rn` (0x2189) are program-only forms. Reshaped to a
   one-line inline `lds %0,fpscr` with a memory clobber, which emits a plain `lds Rn,fpscr` (0x406A, a pinned row). The builtin was
   therefore not used, but the two-phase shape was kept, so this is not the one-phase fallback.
2. First trial drew the four tiles in one interleaved loop; register pressure made the compiler emit `mov.w r0,@(0,Rn)` (0x8180),
   program-only. Reshaped to four sequential single-colour tile loops (the shape of the existing tracer guest).
3. No cast between float and integer, no division, no comparison, no double and no library call appears in the source.

## Read-only coupling

The scene decode set is read from the row table of `src/db_cpu.c` (never written, `DB_OP_FPU` rows skipped) through the same row
parser as `tools/vectors.py decode_rows`, so a Core change to the row-table shape must update that reader. The pinned float rows come
only from `float_pins.json`. The set is therefore identical before and after the Core float rows landed.

One reading note: the pinned rows include the FPUL transfers (they are this phase's forms), so only compare, truncate, integer-to-float and
the other forms listed in `LATER_FLOAT` are treated as later-phase forms by the admission check.

## Tool identity trial (`float_guest.py trial-tools --toolchain build-phase9`)

`tool_id` takes no flags. The trial reads it, compiles one probe object under `FLOAT_FLAGS` in the owned scratch directory
(`build-phase19/trial`, never `build-phase9`), reads it again, and requires equal identity and equal file hashes.

- `tools/sh4-toolchain.json` sha256: `f736bfcbb599bf472addf8f7160f0d877cd504f0b0e4d8a9b07020092d128181` (before and after)
- `build-phase9/toolchain-attestation.json` sha256: `f96c92b4b3dce67107c5b4d0be95d00826904e37f983cb0d8dfff45b660b8ee7` (before and after)
- Verdict line: `PASS: tool identity and attestation unchanged around a float-flag compile`. No bootstrap or attest action was run.

## Literals

Operands chosen by a deterministic search over `tools/float_model.py`: add `0x3fdc167e + 0x338427df` (nearest `0x3fdc167f`, toward zero
`0x3fdc167e`) and product `0x3fe51c2c * 0x3faa96f5` (nearest `0x4018abcf`, toward zero `0x4018abce`). Tile colours are low halfwords
`0x167f`, `0xabcf`, `0x167e`, `0xabce`: nonzero, pairwise different, different from the zero background, and different between the modes.
