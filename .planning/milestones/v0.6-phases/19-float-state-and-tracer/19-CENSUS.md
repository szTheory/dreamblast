# Phase 19 Float Corpus Census

Counts only. Produced from the hash-verified float files by `tools/float_census.py` before any Core float row exists. No record value or byte appears here. Corpus composition: 49 judged-set files (41 single-precision plus 8 transfers), 6 refused-form pins, 11 files excluded by name; 49 + 6 + 11 = 66 of the 233-file listing.

Record shape (cross-checked in the tool against the harness source, 8 constants): 500 records per file, 788 bytes each. Each record carries an initial and a final state, four bus cycles and five opcode words. The tested word is the second opcode word. A padding add of R1 to itself follows it in every recorded sequence, so R1 is doubled in the final state and no other general register changes.

## Findings

PAIR-ORDER: in all 6000 pair-move memory records (12 forms, 500 each), the even register of a pair holds the word at the lower address and the odd register holds the word four bytes above it. Stores write the even register as the low word of the 8-byte value. DR and XD forms use the same order. No record was undecided.

PAIR-ALIGN: the corpus does not model address errors. Pair accesses at addresses that are not a multiple of 8 (the large majority: see the PAIR-ALIGN table) were performed and recorded normally at the effective address, as were single accesses at misaligned addresses. The manual requires a data address error for those, so the census and the manual disagree and the corpus cannot decide the rule. Decision for the judge and the Core literals: a pair access is aligned only when the address is a multiple of 8, a single access only when it is a multiple of 4. Records outside that are excluded by the unaligned-data rule and never rewritten. The manual's quadword alignment statement was not re-read in this plan (no document fetch was authorised); it is recorded here as the alignment rule to confirm against the manual text before the Core literals cite it.

BANK-MAP: the assumption that fp0 and fp1 are fixed physical banks 0 and 1 is FALSE. In every FADD, FSUB, FMUL, FMOV and single-move record the changed destination appears in fp1 whether the initial FPSCR.FR is 0 or 1, and DR-destination pair moves also change fp1 only. XD-destination pair moves (odd destination field) change fp0 only (2438 of 2438 records that changed anything). FRCHG changes both and swaps them (500 of 500: final fp0 equals initial fp1 and final fp1 equals initial fp0). Pair register moves read their source from fp0 for an odd field and fp1 for an even field and write the destination the same way (2000 of 2000). So fp1 is the front (FR) register view and fp0 the back (XF) view for either value of FPSCR.FR. The harness maps fp1 to the FR view and fp0 to the XF view of the Core's register banks, using FPSCR.FR only to find the physical bank behind each view. The 62 unchanged records are moves of a value onto itself.

ACCESS-SIZES: single forms (FMOV.S memory forms, LDS.L and STS.L with FPUL and FPSCR) record one 4-byte cycle. Pair forms record ONE 8-byte cycle at the effective address, not two 4-byte cycles. The recorded cycle address equals the address computed from the opcode and the initial registers in every record (0 differences; pre-decrement forms use address minus the size). The judge therefore needs 8-byte access handling: its access-size check and its 64-bit cycle value fields.

FD: about half of the records have SR.FD set (see FILE-TABLE) and the corpus executed the instruction anyway; no FPU-disabled exception is recorded. Those records are excluded by the fd-set rule, never judged.

INITIAL FPSCR: PR is 0 and SZ equals the file-name SZ in every record of every file. FR, DN and RM are uniformly spread (RM values 2 and 3 appear in about half the records, DN is clear in about half). Enable, cause and flag bits are zero in every initial state. So the rules for enable bits, PR set, and SZ with PR set match no record; they are kept in the ordered rule list and predicted at zero. The final FPSCR differs from the initial FPSCR only for LDS and LDS.L to FPSCR, FSCHG and FRCHG; arithmetic never changes cause or flag bits in the corpus.

NaN: NaN sources or destinations are rare (see FILE-TABLE); once the earlier rules have removed their records, none remain in the arithmetic files, so the NaN rule is predicted at zero. It stays in the ordered rule list.

FPSCR LOADS: every LDS and LDS.L to FPSCR record that survives the FD, rounding mode and DN screens writes a value the Core refuses (the fpscr-write-refused rule). No record of either file is admitted. The FPSCR load forms therefore have no admitted corpus evidence and are covered by hand-derived literals.

MODEL CROSS-CHECK: see the gate record. The exact-rational model agreed with every recorded final FADD, FSUB and FMUL register that is screened in (compared 211, disagreed 0).

Manual versus census (carried to the gate record): alignment (above); FD (above); cause bits (the manual clears them at the start of each arithmetic operation; the corpus initial cause bits are all zero, so it cannot discriminate).

## FILE-TABLE

| form | kind | records | PR | SZ | FR | DN | RM | enable/cause/flag nonzero | SZ differs from name | SR.FD=1 | final FPSCR changed | NaN records |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| sts-fpul | transfer | 500 | {0: 500} | {0: 500} | {0: 264, 1: 236} | {0: 238, 1: 262} | {0: 145, 1: 112, 2: 129, 3: 114} | 0/0/0 | 0 | 257 | 0 | 0 |
| sts-fpscr | transfer | 500 | {0: 500} | {0: 500} | {0: 261, 1: 239} | {0: 233, 1: 267} | {0: 112, 1: 139, 2: 116, 3: 133} | 0/0/0 | 0 | 242 | 0 | 0 |
| lds-l-fpul | transfer | 500 | {0: 500} | {0: 500} | {0: 236, 1: 264} | {0: 252, 1: 248} | {0: 130, 1: 111, 2: 130, 3: 129} | 0/0/0 | 0 | 254 | 0 | 0 |
| lds-fpul | transfer | 500 | {0: 500} | {0: 500} | {0: 263, 1: 237} | {0: 250, 1: 250} | {0: 142, 1: 128, 2: 131, 3: 99} | 0/0/0 | 0 | 238 | 0 | 0 |
| lds-l-fpscr | transfer | 500 | {0: 500} | {0: 500} | {0: 261, 1: 239} | {0: 259, 1: 241} | {0: 122, 1: 126, 2: 126, 3: 126} | 0/0/0 | 0 | 245 | 500 | 0 |
| lds-fpscr | transfer | 500 | {0: 500} | {0: 500} | {0: 244, 1: 256} | {0: 239, 1: 261} | {0: 145, 1: 117, 2: 116, 3: 122} | 0/0/0 | 0 | 264 | 500 | 0 |
| sts-l-fpul | transfer | 500 | {0: 500} | {0: 500} | {0: 247, 1: 253} | {0: 264, 1: 236} | {0: 130, 1: 120, 2: 131, 3: 119} | 0/0/0 | 0 | 252 | 0 | 0 |
| sts-l-fpscr | transfer | 500 | {0: 500} | {0: 500} | {0: 257, 1: 243} | {0: 244, 1: 256} | {0: 121, 1: 125, 2: 136, 3: 118} | 0/0/0 | 0 | 274 | 0 | 0 |
| fschg | move | 500 | {0: 500} | {0: 500} | {0: 264, 1: 236} | {0: 239, 1: 261} | {0: 119, 1: 128, 2: 118, 3: 135} | 0/0/0 | 0 | 258 | 500 | 0 |
| frchg | move | 500 | {0: 500} | {0: 500} | {0: 240, 1: 260} | {0: 226, 1: 274} | {0: 134, 1: 125, 2: 111, 3: 130} | 0/0/0 | 0 | 242 | 500 | 0 |
| flds | other | 500 | {0: 500} | {0: 500} | {0: 248, 1: 252} | {0: 256, 1: 244} | {0: 124, 1: 112, 2: 136, 3: 128} | 0/0/0 | 0 | 258 | 0 | 0 |
| ftrc | other | 500 | {0: 500} | {0: 500} | {0: 249, 1: 251} | {0: 259, 1: 241} | {0: 128, 1: 108, 2: 131, 3: 133} | 0/0/0 | 0 | 239 | 0 | 0 |
| pair-dr-from-dr | pair | 500 | {0: 500} | {1: 500} | {0: 249, 1: 251} | {0: 267, 1: 233} | {0: 142, 1: 109, 2: 118, 3: 131} | 0/0/0 | 0 | 256 | 0 | 7 |
| pair-dr-from-xd | pair | 500 | {0: 500} | {1: 500} | {0: 265, 1: 235} | {0: 244, 1: 256} | {0: 125, 1: 131, 2: 124, 3: 120} | 0/0/0 | 0 | 223 | 0 | 5 |
| pair-dr-load-indexed | pair | 500 | {0: 500} | {1: 500} | {0: 251, 1: 249} | {0: 239, 1: 261} | {0: 135, 1: 134, 2: 124, 3: 107} | 0/0/0 | 0 | 254 | 0 | 5 |
| pair-dr-load | pair | 500 | {0: 500} | {1: 500} | {0: 247, 1: 253} | {0: 248, 1: 252} | {0: 124, 1: 127, 2: 129, 3: 120} | 0/0/0 | 0 | 237 | 0 | 8 |
| pair-dr-load-postinc | pair | 500 | {0: 500} | {1: 500} | {0: 240, 1: 260} | {0: 248, 1: 252} | {0: 135, 1: 121, 2: 109, 3: 135} | 0/0/0 | 0 | 266 | 0 | 6 |
| pair-xd-from-dr | pair | 500 | {0: 500} | {1: 500} | {0: 243, 1: 257} | {0: 235, 1: 265} | {0: 136, 1: 118, 2: 117, 3: 129} | 0/0/0 | 0 | 239 | 0 | 5 |
| pair-xd-from-xd | pair | 500 | {0: 500} | {1: 500} | {0: 241, 1: 259} | {0: 242, 1: 258} | {0: 121, 1: 121, 2: 135, 3: 123} | 0/0/0 | 0 | 241 | 0 | 2 |
| pair-xd-load-indexed | pair | 500 | {0: 500} | {1: 500} | {0: 241, 1: 259} | {0: 236, 1: 264} | {0: 134, 1: 131, 2: 114, 3: 121} | 0/0/0 | 0 | 241 | 0 | 2 |
| pair-xd-load | pair | 500 | {0: 500} | {1: 500} | {0: 251, 1: 249} | {0: 268, 1: 232} | {0: 123, 1: 112, 2: 131, 3: 134} | 0/0/0 | 0 | 255 | 0 | 2 |
| pair-xd-load-postinc | pair | 500 | {0: 500} | {1: 500} | {0: 267, 1: 233} | {0: 235, 1: 265} | {0: 126, 1: 114, 2: 134, 3: 126} | 0/0/0 | 0 | 253 | 0 | 4 |
| fsts | other | 500 | {0: 500} | {0: 500} | {0: 257, 1: 243} | {0: 239, 1: 261} | {0: 126, 1: 133, 2: 120, 3: 121} | 0/0/0 | 0 | 226 | 0 | 0 |
| float | other | 500 | {0: 500} | {0: 500} | {0: 261, 1: 239} | {0: 238, 1: 262} | {0: 126, 1: 138, 2: 119, 3: 117} | 0/0/0 | 0 | 251 | 0 | 0 |
| fneg | other | 500 | {0: 500} | {0: 500} | {0: 235, 1: 265} | {0: 254, 1: 246} | {0: 127, 1: 116, 2: 126, 3: 131} | 0/0/0 | 0 | 236 | 0 | 0 |
| fabs | other | 500 | {0: 500} | {0: 500} | {0: 253, 1: 247} | {0: 250, 1: 250} | {0: 130, 1: 129, 2: 116, 3: 125} | 0/0/0 | 0 | 258 | 0 | 0 |
| fsqrt | other | 500 | {0: 500} | {0: 500} | {0: 266, 1: 234} | {0: 240, 1: 260} | {0: 137, 1: 107, 2: 140, 3: 116} | 0/0/0 | 0 | 258 | 0 | 0 |
| fldi0 | other | 500 | {0: 500} | {0: 500} | {0: 260, 1: 240} | {0: 253, 1: 247} | {0: 127, 1: 128, 2: 121, 3: 124} | 0/0/0 | 0 | 242 | 0 | 0 |
| fldi1 | other | 500 | {0: 500} | {0: 500} | {0: 251, 1: 249} | {0: 260, 1: 240} | {0: 135, 1: 112, 2: 127, 3: 126} | 0/0/0 | 0 | 236 | 0 | 0 |
| pair-dr-store-indexed | pair | 500 | {0: 500} | {1: 500} | {0: 261, 1: 239} | {0: 245, 1: 255} | {0: 119, 1: 127, 2: 135, 3: 119} | 0/0/0 | 0 | 251 | 0 | 5 |
| pair-dr-store | pair | 500 | {0: 500} | {1: 500} | {0: 252, 1: 248} | {0: 243, 1: 257} | {0: 133, 1: 131, 2: 103, 3: 133} | 0/0/0 | 0 | 233 | 0 | 3 |
| pair-dr-store-predec | pair | 500 | {0: 500} | {1: 500} | {0: 253, 1: 247} | {0: 240, 1: 260} | {0: 115, 1: 126, 2: 130, 3: 129} | 0/0/0 | 0 | 244 | 0 | 5 |
| pair-xd-store-indexed | pair | 500 | {0: 500} | {1: 500} | {0: 272, 1: 228} | {0: 250, 1: 250} | {0: 121, 1: 127, 2: 118, 3: 134} | 0/0/0 | 0 | 238 | 0 | 3 |
| pair-xd-store | pair | 500 | {0: 500} | {1: 500} | {0: 272, 1: 228} | {0: 240, 1: 260} | {0: 124, 1: 119, 2: 135, 3: 122} | 0/0/0 | 0 | 248 | 0 | 7 |
| pair-xd-store-predec | pair | 500 | {0: 500} | {1: 500} | {0: 243, 1: 257} | {0: 254, 1: 246} | {0: 140, 1: 133, 2: 124, 3: 103} | 0/0/0 | 0 | 241 | 0 | 2 |
| fadd | arith | 500 | {0: 500} | {0: 500} | {0: 257, 1: 243} | {0: 263, 1: 237} | {0: 119, 1: 136, 2: 127, 3: 118} | 0/0/0 | 0 | 258 | 0 | 2 |
| fsub | arith | 500 | {0: 500} | {0: 500} | {0: 243, 1: 257} | {0: 230, 1: 270} | {0: 134, 1: 122, 2: 125, 3: 119} | 0/0/0 | 0 | 246 | 0 | 5 |
| fmul | arith | 500 | {0: 500} | {0: 500} | {0: 259, 1: 241} | {0: 229, 1: 271} | {0: 125, 1: 134, 2: 118, 3: 123} | 0/0/0 | 0 | 250 | 0 | 8 |
| fdiv | other | 500 | {0: 500} | {0: 500} | {0: 237, 1: 263} | {0: 238, 1: 262} | {0: 114, 1: 134, 2: 139, 3: 113} | 0/0/0 | 0 | 204 | 0 | 0 |
| fcmp-eq | other | 500 | {0: 500} | {0: 500} | {0: 248, 1: 252} | {0: 235, 1: 265} | {0: 111, 1: 113, 2: 137, 3: 139} | 0/0/0 | 0 | 263 | 0 | 0 |
| fcmp-gt | other | 500 | {0: 500} | {0: 500} | {0: 268, 1: 232} | {0: 250, 1: 250} | {0: 138, 1: 114, 2: 133, 3: 115} | 0/0/0 | 0 | 234 | 0 | 0 |
| fmov-s-load-indexed | move | 500 | {0: 500} | {0: 500} | {0: 252, 1: 248} | {0: 264, 1: 236} | {0: 109, 1: 123, 2: 135, 3: 133} | 0/0/0 | 0 | 248 | 0 | 7 |
| fmov-s-store-indexed | move | 500 | {0: 500} | {0: 500} | {0: 245, 1: 255} | {0: 243, 1: 257} | {0: 130, 1: 114, 2: 144, 3: 112} | 0/0/0 | 0 | 238 | 0 | 5 |
| fmov-s-load | move | 500 | {0: 500} | {0: 500} | {0: 248, 1: 252} | {0: 225, 1: 275} | {0: 145, 1: 104, 2: 134, 3: 117} | 0/0/0 | 0 | 231 | 0 | 6 |
| fmov-s-load-postinc | move | 500 | {0: 500} | {0: 500} | {0: 249, 1: 251} | {0: 257, 1: 243} | {0: 115, 1: 125, 2: 126, 3: 134} | 0/0/0 | 0 | 257 | 0 | 4 |
| fmov-s-store | move | 500 | {0: 500} | {0: 500} | {0: 252, 1: 248} | {0: 257, 1: 243} | {0: 115, 1: 114, 2: 121, 3: 150} | 0/0/0 | 0 | 246 | 0 | 8 |
| fmov-s-store-predec | move | 500 | {0: 500} | {0: 500} | {0: 265, 1: 235} | {0: 245, 1: 255} | {0: 141, 1: 118, 2: 129, 3: 112} | 0/0/0 | 0 | 248 | 0 | 6 |
| fmov | move | 500 | {0: 500} | {0: 500} | {0: 240, 1: 260} | {0: 244, 1: 256} | {0: 136, 1: 131, 2: 112, 3: 121} | 0/0/0 | 0 | 236 | 0 | 4 |
| fmac | other | 500 | {0: 500} | {0: 500} | {0: 237, 1: 263} | {0: 264, 1: 236} | {0: 141, 1: 109, 2: 107, 3: 143} | 0/0/0 | 0 | 238 | 0 | 0 |

## PAIR-ORDER

| form | even register holds lower-address word | odd register holds lower-address word | undecided (equal or unmatched words) |
| --- | --- | --- | --- |
| pair-dr-load-indexed | 500 | 0 | 0 |
| pair-dr-load | 500 | 0 | 0 |
| pair-dr-load-postinc | 500 | 0 | 0 |
| pair-xd-load-indexed | 500 | 0 | 0 |
| pair-xd-load | 500 | 0 | 0 |
| pair-xd-load-postinc | 500 | 0 | 0 |
| pair-dr-store-indexed | 500 | 0 | 0 |
| pair-dr-store | 500 | 0 | 0 |
| pair-dr-store-predec | 500 | 0 | 0 |
| pair-xd-store-indexed | 500 | 0 | 0 |
| pair-xd-store | 500 | 0 | 0 |
| pair-xd-store-predec | 500 | 0 | 0 |

## PAIR-ALIGN

| form | address multiple of 8 | multiple of 4 only | not a multiple of 4 |
| --- | --- | --- | --- |
| pair-dr-load-indexed | 79 | 61 | 360 |
| pair-dr-load | 54 | 53 | 393 |
| pair-dr-load-postinc | 67 | 56 | 377 |
| pair-xd-load-indexed | 71 | 66 | 363 |
| pair-xd-load | 66 | 47 | 387 |
| pair-xd-load-postinc | 66 | 59 | 375 |
| pair-dr-store-indexed | 68 | 72 | 360 |
| pair-dr-store | 74 | 60 | 366 |
| pair-dr-store-predec | 62 | 64 | 374 |
| pair-xd-store-indexed | 66 | 64 | 370 |
| pair-xd-store | 62 | 70 | 368 |
| pair-xd-store-predec | 51 | 66 | 383 |

Single-precision memory forms (4-byte accesses):

| form | aligned | misaligned |
| --- | --- | --- |
| lds-l-fpul | 120 | 380 |
| lds-l-fpscr | 127 | 373 |
| sts-l-fpul | 133 | 367 |
| sts-l-fpscr | 122 | 378 |
| fmov-s-load-indexed | 138 | 362 |
| fmov-s-store-indexed | 134 | 366 |
| fmov-s-load | 121 | 379 |
| fmov-s-load-postinc | 126 | 374 |
| fmov-s-store | 112 | 388 |
| fmov-s-store-predec | 117 | 383 |

## BANK-MAP

| form | FR=0 fp1 only | FR=0 fp0 only | FR=0 both | FR=1 fp1 only | FR=1 fp0 only | FR=1 both |
| --- | --- | --- | --- | --- | --- | --- |
| frchg | 0 | 0 | 240 | 0 | 0 | 260 |
| pair-dr-from-dr | 230 | 0 | 0 | 220 | 0 | 0 |
| pair-dr-from-xd | 265 | 0 | 0 | 235 | 0 | 0 |
| pair-dr-load-indexed | 251 | 0 | 0 | 249 | 0 | 0 |
| pair-dr-load | 247 | 0 | 0 | 253 | 0 | 0 |
| pair-dr-load-postinc | 240 | 0 | 0 | 260 | 0 | 0 |
| pair-xd-from-dr | 0 | 243 | 0 | 0 | 257 | 0 |
| pair-xd-from-xd | 0 | 217 | 0 | 0 | 221 | 0 |
| pair-xd-load-indexed | 0 | 241 | 0 | 0 | 259 | 0 |
| pair-xd-load | 0 | 251 | 0 | 0 | 249 | 0 |
| pair-xd-load-postinc | 0 | 267 | 0 | 0 | 233 | 0 |
| pair-dr-store-indexed | 0 | 0 | 0 | 0 | 0 | 0 |
| pair-dr-store | 0 | 0 | 0 | 0 | 0 | 0 |
| pair-dr-store-predec | 0 | 0 | 0 | 0 | 0 | 0 |
| pair-xd-store-indexed | 0 | 0 | 0 | 0 | 0 | 0 |
| pair-xd-store | 0 | 0 | 0 | 0 | 0 | 0 |
| pair-xd-store-predec | 0 | 0 | 0 | 0 | 0 | 0 |
| fadd | 176 | 0 | 0 | 174 | 0 | 0 |
| fsub | 161 | 0 | 0 | 170 | 0 | 0 |
| fmul | 259 | 0 | 0 | 241 | 0 | 0 |
| fmov-s-load-indexed | 252 | 0 | 0 | 248 | 0 | 0 |
| fmov-s-store-indexed | 0 | 0 | 0 | 0 | 0 | 0 |
| fmov-s-load | 248 | 0 | 0 | 252 | 0 | 0 |
| fmov-s-load-postinc | 249 | 0 | 0 | 251 | 0 | 0 |
| fmov-s-store | 0 | 0 | 0 | 0 | 0 | 0 |
| fmov-s-store-predec | 0 | 0 | 0 | 0 | 0 | 0 |
| fmov | 227 | 0 | 0 | 247 | 0 | 0 |

FRCHG records where final fp0 equals initial fp1 and final fp1 equals initial fp0: 500 of 500
Pair register moves whose destination pair equals the source pair read from its view (odd field selects the fp0 view, even the fp1 view): 2000 of 2000
Pair loads and register moves with an odd destination field, change lands in: {'fp0': 2438, 'unchanged': 62}

## ACCESS-SIZES

| form | read cycle sizes | write cycle sizes | cycle address differs from computed |
| --- | --- | --- | --- |
| lds-l-fpul | {4: 500} | {} | 0 |
| lds-l-fpscr | {4: 500} | {} | 0 |
| sts-l-fpul | {} | {4: 500} | 0 |
| sts-l-fpscr | {} | {4: 500} | 0 |
| pair-dr-load-indexed | {8: 500} | {} | 0 |
| pair-dr-load | {8: 500} | {} | 0 |
| pair-dr-load-postinc | {8: 500} | {} | 0 |
| pair-xd-load-indexed | {8: 500} | {} | 0 |
| pair-xd-load | {8: 500} | {} | 0 |
| pair-xd-load-postinc | {8: 500} | {} | 0 |
| pair-dr-store-indexed | {} | {8: 500} | 0 |
| pair-dr-store | {} | {8: 500} | 0 |
| pair-dr-store-predec | {} | {8: 500} | 0 |
| pair-xd-store-indexed | {} | {8: 500} | 0 |
| pair-xd-store | {} | {8: 500} | 0 |
| pair-xd-store-predec | {} | {8: 500} | 0 |
| fmov-s-load-indexed | {4: 500} | {} | 0 |
| fmov-s-store-indexed | {} | {4: 500} | 0 |
| fmov-s-load | {4: 500} | {} | 0 |
| fmov-s-load-postinc | {4: 500} | {} | 0 |
| fmov-s-store | {} | {4: 500} | 0 |
| fmov-s-store-predec | {} | {4: 500} | 0 |

## RULE-COUNTS

| form | records | admitted | excluded by rule |
| --- | --- | --- | --- |
| sts-fpul | 500 | 67 | fd-set=257 reserved-rm=109 dn-clear=67 |
| sts-fpscr | 500 | 75 | fd-set=242 reserved-rm=124 dn-clear=59 |
| lds-l-fpul | 500 | 18 | fd-set=254 reserved-rm=121 dn-clear=63 unaligned-data=44 |
| lds-fpul | 500 | 73 | fd-set=238 reserved-rm=115 dn-clear=74 |
| lds-l-fpscr | 500 | 0 | fd-set=245 reserved-rm=134 dn-clear=64 fpscr-write-refused=57 |
| lds-fpscr | 500 | 0 | fd-set=264 reserved-rm=112 dn-clear=56 fpscr-write-refused=68 |
| sts-l-fpul | 500 | 16 | fd-set=252 reserved-rm=126 dn-clear=61 unaligned-data=45 |
| sts-l-fpscr | 500 | 9 | fd-set=274 reserved-rm=123 dn-clear=55 unaligned-data=39 |
| fschg | 500 | 59 | fd-set=258 reserved-rm=119 dn-clear=64 |
| frchg | 500 | 74 | fd-set=242 reserved-rm=126 dn-clear=58 |
| pair-dr-from-dr | 500 | 57 | fd-set=256 reserved-rm=115 dn-clear=72 |
| pair-dr-from-xd | 500 | 76 | fd-set=223 reserved-rm=132 dn-clear=69 |
| pair-dr-load-indexed | 500 | 10 | fd-set=254 reserved-rm=110 dn-clear=70 unaligned-data=56 |
| pair-dr-load | 500 | 6 | fd-set=237 reserved-rm=131 dn-clear=66 unaligned-data=60 |
| pair-dr-load-postinc | 500 | 9 | fd-set=266 reserved-rm=113 dn-clear=58 unaligned-data=54 |
| pair-xd-from-dr | 500 | 67 | fd-set=239 reserved-rm=132 dn-clear=62 |
| pair-xd-from-xd | 500 | 59 | fd-set=241 reserved-rm=140 dn-clear=60 |
| pair-xd-load-indexed | 500 | 6 | fd-set=241 reserved-rm=118 dn-clear=60 unaligned-data=75 |
| pair-xd-load | 500 | 9 | fd-set=255 reserved-rm=137 dn-clear=60 unaligned-data=39 |
| pair-xd-load-postinc | 500 | 8 | fd-set=253 reserved-rm=118 dn-clear=57 unaligned-data=64 |
| pair-dr-store-indexed | 500 | 7 | fd-set=251 reserved-rm=131 dn-clear=55 unaligned-data=56 |
| pair-dr-store | 500 | 10 | fd-set=233 reserved-rm=132 dn-clear=63 unaligned-data=62 |
| pair-dr-store-predec | 500 | 4 | fd-set=244 reserved-rm=132 dn-clear=57 unaligned-data=63 |
| pair-xd-store-indexed | 500 | 8 | fd-set=238 reserved-rm=133 dn-clear=69 unaligned-data=52 |
| pair-xd-store | 500 | 12 | fd-set=248 reserved-rm=126 dn-clear=64 unaligned-data=50 |
| pair-xd-store-predec | 500 | 7 | fd-set=241 reserved-rm=110 dn-clear=74 unaligned-data=68 |
| fadd | 500 | 63 | fd-set=258 reserved-rm=118 dn-clear=61 |
| fsub | 500 | 72 | fd-set=246 reserved-rm=112 dn-clear=70 |
| fmul | 500 | 76 | fd-set=250 reserved-rm=120 dn-clear=54 |
| fmov-s-load-indexed | 500 | 18 | fd-set=248 reserved-rm=132 dn-clear=59 unaligned-data=43 |
| fmov-s-store-indexed | 500 | 16 | fd-set=238 reserved-rm=137 dn-clear=61 unaligned-data=48 |
| fmov-s-load | 500 | 15 | fd-set=231 reserved-rm=132 dn-clear=59 unaligned-data=63 |
| fmov-s-load-postinc | 500 | 10 | fd-set=257 reserved-rm=124 dn-clear=66 unaligned-data=43 |
| fmov-s-store | 500 | 10 | fd-set=246 reserved-rm=144 dn-clear=64 unaligned-data=36 |
| fmov-s-store-predec | 500 | 16 | fd-set=248 reserved-rm=119 dn-clear=72 unaligned-data=45 |
| fmov | 500 | 79 | fd-set=236 reserved-rm=117 dn-clear=68 |

Totals: judged files 36, records 18000, admitted 1121, excluded {'fd-set': 8904, 'reserved-rm': 4474, 'dn-clear': 2271, 'enable-bits': 0, 'pr-set': 0, 'sz-pr-set': 0, 'fpscr-write-refused': 125, 'nan-operand-or-result': 0, 'unaligned-data': 1105}.
Rules that match no record: enable-bits, pr-set, sz-pr-set, nan-operand-or-result.
Refused by design in the lane (hash-checked, never judged): 13. Refused-form pins: 6. Excluded by name: 11.
