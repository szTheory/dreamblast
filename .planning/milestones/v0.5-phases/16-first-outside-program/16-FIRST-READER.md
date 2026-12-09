# Phase 16 first reader: hand-derived expected values

**Every row below is a first-reader proposal. Nothing here is a verdict.** The values were derived by hand from the
program survey in 16-GATE.md (the assembled 448-byte text and the manuals) under the instant-drain model: one retire per
instruction, a transmitted byte is visible when the SCFTDR2 store retires, SCFSR2 always reads 0x0060. The Core was not
consulted and no Core result was looked at; this file was written after the survey and the red result of the unchanged
Core, and its values come from neither run. The same file will be compared, row by row, by an independent second reader
in plan 16-03; the gate verdict depends only on that reader's agreeing rows, and any disagreement stops the phase. The
instant-drain model, the exit sentinel and the boot values are project declarations, not hardware behavior.

Retired indices are 1-based over the single path from the entry to the return to the sentinel.

## Hand count of the path (the basis of the S rows)

| Segment | Retired indices | Instructions |
|---|---|---|
| Entry code (two literal loads, OR, JMP, its slot) | 1 to 5 | 5 |
| Alias code (CCR write, literal loads, six NOPs, JMP, slot) | 6 to 18 | 13 |
| Main prologue (push R14, STS PR, load baud, BSR, slot) | 19 to 23 | 5 |
| Set-up: 11 before the divide, 65 divide instructions (33 ROTCL, 32 DIV1), 18 after (ending with RTS and its store slot) | 24 to 117 | 94 |
| MOVA, BSR, slot | 118 to 120 | 3 |
| String-send prelude (three instructions) | 121 to 123 | 3 |
| 15 string passes of 12 instructions | 124 to 303 | 180 |
| Terminator pass (load, test, taken branch, NOP, RTS, slot) | 304 to 309 | 6 |
| BSR to flush, slot | 310 to 311 | 2 |
| Flush (including RTS and its store slot) | 312 to 323 | 12 |
| Main epilogue (LDS PR, RTS, slot that pops R14) | 324 to 326 | 3 |
| **Total** | 1 to 326 | **326** |

A string pass is: byte load, TST, BT not taken, EXTU.B, status read, TST, BT not taken, byte store (the eighth), NOP, AND,
BRA, slot (the status write): 12 instructions, so pass k starts at 124 + 12(k - 1) and its store is at 131 + 12(k - 1).

## Rows

| id | value | derivation |
|---|---|---|
| m-greeting-bytes | 48656c6c6f2c20776f726c64210d0a | The 15 bytes of the greeting stored in the image's data area and passed one at a time to SCFTDR2 in order: "Hello, world!" followed by carriage return and line feed (0x48 0x65 0x6c 0x6c 0x6f 0x2c 0x20 0x77 0x6f 0x72 0x6c 0x64 0x21 0x0d 0x0a). Read from the program's data bytes; the next byte is the zero terminator and is not transmitted. |
| m-greeting-length | 15 | Count of the bytes above; equal to the number of SCFTDR2 writes in the access list (survey d) and to the number of non-zero passes of the send loop. |
| m-bit-rate-register | 26 | Hardware manual 16.2.8 p.745: N = Pck / (64 x 2^(2n-1) x B) x 10^6 - 1; with SCSMR2 = 0 (n = 0, Pck clock) the divisor is 32 x B. Source constants: Pck 50 MHz, B 57,600. 50,000,000 / (32 x 57,600) = 27.13, minus 1 is 26.13, an integer register value of 26 (0x1A). The source's own rounding agrees: it adds half the baud to 1,562,500 (which is 50,000,000 / 32), giving 1,591,300, divides by 57,600 with the unsigned divide sequence (quotient 27, remainder 36,100) and subtracts 1, storing 26. The manual's error figure for 26 is +0.47 percent. |
| s-exit-retired | 326 | Sum of the segment table above (5 + 13 + 5 + 94 + 3 + 3 + 180 + 6 + 2 + 12 + 3). The 326th instruction is the slot of the final RTS; the next fetch address would be the sentinel 0xFFFFFFF0. |
| s-store-indices | 131,143,155,167,179,191,203,215,227,239,251,263,275,287,299 | Store k of SCFTDR2 retires at 131 + 12(k - 1) for k = 1 to 15: pass k starts at 124 + 12(k - 1) and the store is the eighth instruction of the pass. |
| s-visible-formula | r < 131: 0; 131 <= r <= 299: floor((r - 131) / 12) + 1; r > 299: 15 | A byte is visible once its store has retired: the count of k in 1 to 15 with 131 + 12(k - 1) <= r. That is 0 below 131, floor((r - 131) / 12) + 1 between 131 and 299 (it reaches 15 at 299), and 15 from then to the end of the run. |
| s-final-r0 | 0x00000020 | Last write of R0 is the AND of the flush that reduces the read value 0x60 with 0xBF (0xBF = 191), giving 0x20, at index 321. The store in the slot at 323, the LDS, the RTS and the pop do not write R0. |
| s-final-r1 | 0x00000000 | Last write of R1 is the byte load that reads the zero terminator at index 304; the terminator pass leaves before EXTU.B, and no later instruction names R1 (flush uses R0 and R2). |
| s-final-r2 | 0xFFE8000C | The flush rebuilds R2: the immediate -24 is 0xFFFFFFE8, shifted left 16 is 0xFFE80000, plus 12 is 0xFFE8000C, at indices 312 to 314. |
| s-final-r4 | 0x8C010074 | MOVA gives the string address 0x8C010064 (image offset 0x64), moved to R4 in the call slot; the byte load post-increments R4 once per load, 16 loads (15 characters and the terminator), so 0x8C010064 + 16 = 0x8C010074. |
| s-final-r14 | 0x00000000 | R14 is zero at boot and is pushed at index 19 (value 0), set to the incoming PR 0xFFFFFFF0 at index 20, and restored from the stack by the pop in the final slot at index 326, giving 0. |
| s-final-r15 | 0x8CFFFFFC | Boot value 0x8CFFFFFC; the push subtracts 4 (index 19) and the pop adds 4 (index 326). |
| s-final-t | 0 | The last instruction that sets T is the TST on bit 6 of the status value 0x60 at index 319: 0x60 AND 0x40 is non-zero, so T is 0. AND, RTS, LDS and the pop do not set T. |
| s-final-pc | 0xFFFFFFF0 | The final RTS (index 325) takes PC from PR, which LDS loaded from R14 at index 324; R14 held 0xFFFFFFF0 from the STS at index 20. |
| s-final-pr | 0xFFFFFFF0 | The LDS at index 324 loads PR from R14 (0xFFFFFFF0); the RTS captures but does not change PR. PR starts at 0xFFFFFFF0 at boot and is overwritten by the three BSR calls (set to the return addresses 0x8C01004C, 0x8C010052 and 0x8C010056) and finally by that LDS. |

## Notes for the second reader

- The count of 326 and the final-register values were also reproduced with a throwaway script outside the repository
  during the survey (see 16-GATE.md); that script is not an oracle and is not committed. The second reader is expected
  to count independently from the assembled bytes and the manual.
- The accept-table register values in 16-GATE.md (rows and use counts) are the first reader's reading; the second reader
  re-derives them without opening this file first.
- Disagreement on any row, including a disagreement that the first reader considers a second reader's miscount, stops
  the phase; no row is adjusted to match another reading.
