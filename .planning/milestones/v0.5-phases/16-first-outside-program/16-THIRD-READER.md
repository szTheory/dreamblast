# Third reader: SCBRR2 accept set (independent derivation)

Derived from the assembled program (retained sh-elf-objdump over the
assembled text) and the Renesas SH7750 hardware manual (sha256
eaca2e6b83cad904c2518a693e11633664841520d03b6f3ddc6de778368e95bc, verified
before use). Written before opening any earlier reader or decision record.

## 1. What the program writes to SCBRR2 (0xFFE80004, byte)

- `init_serial` (0x74) builds the base with `mov #-24,r2; shll16 r2`
  = 0xFFE80000. The only byte store at offset 4 is `mov.b r0,@(4,r2)` at
  0x10e. No other instruction in the image stores to base+4: the later
  stores use base+8 and base+12 bases (offsets 0x10, 0x18, 0x08, 0x1c, 0x00,
  0x04 from 0xFFE80008 or 0xFFE8000C), i.e. other registers.
- `init_serial` is called from exactly one site (`bsr 0x74` at 0x48), with
  r4 = 57600 (0xE100, literal at 0x60).
- The value: r0 starts as 50000000/32 = 1562500 (literal 0x17d784), plus
  r4/2 = 28800, giving 1591300; the 32-step `rotcl`/`div1` chain computes
  the unsigned quotient floor(1591300 / 57600) = 27; `add #-1` gives 26
  (0x1A). So one write of 0x1A, once per run.

## 2. Manual range and formula

- Section 16.2.8: SCBRR2 is an 8-bit R/W register, initial value H'FF.
- Printed formula (asynchronous mode): N = Pck / (64 x 2^(2n-1) x B) x 10^6
  - 1, with "0 <= N <= 255" and n = 0..3 chosen by CKS1/CKS0.
- Program constants: SCSMR2 written 0, so n = 0 and the divisor is 32 x B.
  Pck = 50 MHz, B = 57600: 1562500 / 57600 - 1 = 26.13, so N = 26. The
  program's rounded-quotient route gives the same 26.

## 3. Narrowest accept set

Exactly {0x1A} (26). Rationale under the exact-value convention: accept only
what a test exercises; the program writes one value, and no source or test
here justifies widening. The legal range 0..255 is a manual fact about what
the register can hold, not evidence for accepting other written values.

## Comparison (written after the derivation above was committed)

Opened only after the derivation commit: the restated rule (accept set is exactly the value the program writes), the
second reader's Part A and Part B rows for a-scbrr2, and the gate's accept row as restated.

| id | third reader | restated rule | second reader (Part A) | first reader (gate row, as restated; original was any byte) | outcome |
|---|---|---|---|---|---|
| a-scbrr2 | width 1, one write of exactly 26 (0x1A), formula N = 26, manual 0..255 not used as a widening | exactly the value 26 | one write of 26, narrowest set | exactly 0x1A after the restatement; the original any-byte wording is the superseded one | agreed |

The third reader's accepted set equals the restated rule and the second reader's derived set. The first reader's
original any-byte wording is the very row the restatement replaced; it is not counted as agreement with this derivation.
No value was changed to make the rows agree.
