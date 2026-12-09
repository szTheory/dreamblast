# Phase 20 Plan 01: Evidence Record

Written before any Core edit. Source: SH-4 Software Manual, Renesas REJ09B0318, Rev 6.00 (13 Sep 2006). Quotes are one short phrase each; section numbers are the manual's. The extracted text lives in the session scratchpad only; nothing from the manual is in the repository.

EVIDENCE STATUS: RECORDED

Commands run and observed results are listed in section 9.

## 1. FORMS

Each row was re-checked against its instruction page (section 9.x) and the encoding column of that page. Register fields n (bits 11..8) and m (bits 7..4) are free.

| Form | Pattern | Word family | Operand roles | Manual section |
|---|---|---|---|---|
| FDIV FRm,FRn | 1111nnnnmmmm0011 | F003 | FRn = FRn / FRm | 9.30 |
| FCMP/EQ FRm,FRn | 1111nnnnmmmm0100 | F004 | T = (FRn == FRm); FRn unchanged | 9.27 |
| FCMP/GT FRm,FRn | 1111nnnnmmmm0101 | F005 | T = (FRn > FRm) (FRn is the left operand) | 9.27 |
| FMAC FR0,FRm,FRn | 1111nnnnmmmm1110 | F00E | FRn = FR0 * FRm + FRn | 9.36 |
| FSTS FPUL,FRn | 1111nnnn00001101 | F00D | FRn = FPUL (copy) | 9.44 |
| FLDS FRm,FPUL | 1111mmmm00011101 | F01D | FPUL = FRm (copy) | 9.34 |
| FLOAT FPUL,FRn | 1111nnnn00101101 | F02D | FRn = (float)FPUL, FPUL read as a signed 32-bit integer | 9.35 |
| FTRC FRm,FPUL | 1111mmmm00111101 | F03D | FPUL = (long)FRm, truncation | 9.46 |
| FNEG FRn | 1111nnnn01001101 | F04D | FRn = -FRn (sign bit flip) | 9.40 |
| FABS FRn | 1111nnnn01011101 | F05D | FRn = FRn with bit 31 cleared | 9.25 |
| FSQRT FRn | 1111nnnn01101101 | F06D | FRn = sqrt(FRn) | 9.43 |
| FLDI0 FRn | 1111nnnn10001101 | F08D | FRn = H'00000000 | 9.32 |
| FLDI1 FRn | 1111nnnn10011101 | F09D | FRn = H'3F800000 | 9.33 |

The CONTEXT word list is confirmed on every row. Each row is the PR=0 format; the PR=1 formats (DRn) are out of scope and stay undecoded.

## 2. NUMERICS

FTRC special cases (9.46, table "FTRC Special Cases", PR=0 column set):

| Input | Result |
|---|---|
| in-range normal | truncation toward zero |
| +0, -0 | 0 |
| positive out of range | +MAX = H'7FFFFFFF |
| negative out of range | -MAX = H'80000000 |
| +INF | +MAX = H'7FFFFFFF |
| -INF | -MAX = H'80000000 |
| qNaN | -MAX = H'80000000 |
| sNaN | -MAX = H'80000000 |
| denormal | "treated as 0" under DN = 1, so 0 |

The page pseudo-code (`ftrc_invalid`) sets H'7FFFFFFF for the positive class and H'80000000 for the negative class; the NaN case is classified as the negative class. The range constant is `P_INT_SINGLE_RANGE 0x4effffff`, so the largest in-range positive pattern is H'4EFFFFFF (value 1.fffffe * 2^30, result H'7FFFFF80) and H'4F000000 and above saturate; the negative bound is `N_INT_SINGLE_RANGE` = H'4F000000 on the magnitude, so H'CF000000 (exactly -2^31) is in range and gives H'80000000, and anything with a larger magnitude saturates to H'80000000. This supersedes the CONTEXT default (NaN gives H'7FFFFFFF): the manual wins and plan 20-01 follows the manual.

FDIV special cases (9.30 table): finite nonzero over zero gives infinity with the exclusive-or sign (Z cause, not set here); zero over zero and INF over INF are Invalid and give the canonical qNaN; INF over finite gives INF; finite over INF gives zero; a denormal is "treated as 0" under DN = 1 for both operands.

FSQRT special cases (9.43 table): positive normal gives the root; negative normal and -INF are Invalid (qNaN); +0 gives +0; -0 gives -0; +INF gives +INF; NaN gives qNaN. A denormal under DN = 1 acts as a zero of its own sign.

FMAC (9.36 table and 6.4): "Rounding is performed once in FMAC", against twice for FADD, FSUB and FMUL. Zero times INF is Invalid; a product INF added to the opposite-sign INF is Invalid; INF otherwise propagates; a zero total follows the add sign rule.

NaN output (6.2.2): the canonical single-precision qNaN is H'7FBFFFFF; a NaN input gives a qNaN result.

Rounding modes (6.3.2 RM field): 00 nearest even and 01 toward zero are the only modes this phase admits; 10 and 11 are reserved and stay refused.

FNEG and FABS (6.2.3, "other than copy, FNEG, or FABS"): they are bit operations that do not flush or canonicalise.

## 3. FD (FPU disable exception)

SR.FD (3, SR description, "FPU disable bit"): cleared by reset (5.3.1 note 5). When FD = 1 an FPU instruction causes the general FPU disable exception, in a delay slot the slot FPU disable exception.

Entry table (5.4 vector table and 5.6.2 items 11 and 12):

| Property | Not in a delay slot (item 11) | In a delay slot (item 12) |
|---|---|---|
| EXPEVT | H'00000800 | H'00000820 |
| SPC | PC (the instruction itself) | PC - 2 ("preceding delayed branch instruction") |
| SSR | SR | SR |
| SGR | R15 | R15 |
| SR | MD, RB and BL set to 1 | MD, RB and BL set to 1 |
| PC | VBR + H'00000100 | VBR + H'00000100 |
| FD and IMASK | unchanged | unchanged |

Definition of an FPU instruction (5.6.2 item 11 note): "the first 4 bits of the instruction code are F (but excluding undefined instruction H'FFFD)", and the LDS, STS, LDS.L and STS.L instructions corresponding to FPUL and FPSCR. Consequences: every F-prefix word except H'FFFD takes the exception when FD = 1, whether or not any row decodes it (FIPR, FTRV, FSCA, FSRRA, FCNVSD, FCNVDS, PR=1 and reserved words included); H'FFFD is not an FPU instruction; LDS, STS, LDS.L and STS.L of other registers (MACH, MACL, PR and so on) are not FPU instructions. The eight rows of FPUL and FPSCR are 406A, 4066, 405A, 4056, 005A, 4052, 006A and 4062 (see A5).

## 4. A5

Assumption A5 (all eight LDS, STS, LDS.L and STS.L rows of FPUL and FPSCR reach the one FPU decode arm) is checked from the repository: the eight families 406A, 4066, 405A, 4056, 005A, 4052, 006A and 4062 each appear once in `db_rows` with op `DB_OP_FPU` and profiles scene and program, and `execute_fpu` handles each (lines for 406A/4066, 4056, 4052/4062, 405A, 005A/006A).

A5: CONFIRMED rows=8

So one check at the `DB_OP_FPU` dispatch covers the eight LDS and STS words and every F-prefix word that has a row. Words in the F space that no row decodes (and H'FFFD excluded) reach the `row_index == 0` unsupported stop first, so the FD check for those words must sit before that stop (a few lines keyed on the top nibble). That second site is for the Core plan; the A5 outcome only settles the row-based words.

## 5. FD-ENTRY CODE FACTS (from reading the Core)

- TRAPA (system arm in `execute_system`) calls `enter_exception(machine, pc + 2U, DB_VECTOR_GENERAL)`: SPC is the instruction address plus 2 (the return point). FD differs: SPC is the faulting instruction itself (pc, or pc - 2 in a slot). `enter_exception` takes the spc as an argument, so the same routine serves with a different argument. It saves SSR from the composed SR, SGR from R15, and sets MD, RB and BL with the register bank exchange; IMASK is untouched and FD is not cleared.
- Delay slot: the TRAPA row is `slot_illegal = 1` in the scene profile only, so a TRAPA in a slot stops as illegal-slot and there is no TRAPA slot precedent to copy. The FPU rows have `slot_illegal = 0`, so an FPU word in a slot reaches the arm with `pending_branch` set. The slot case follows the manual entry table alone: SPC = pc - 2 (the slot is the word after the branch, so pc - 2 is the branch address), EXPEVT H'820, and the pending branch must be dropped (`pending_branch` and `branch_target` cleared) because the entry replaces the branch; the loop end otherwise selects `pending_target` as the next pc. The Core plan must set pc to the entry address, not through the usual `next_pc` or `pending_target` selection.
- Profile identification: `db_machine` fields `program` and `scene` (diagnostic is neither). `db_decode_init` builds the per-instance decode index from the row `profiles` bits, so a profile that admits no FPU rows never reaches the FD check through a row. The diagnostic profile keeps refusing, but an unrowed F-prefix word in the diagnostic profile with FD set would hit the second-site check: that site must be gated on scene or program too, so the diagnostic profile keeps its unsupported stop.
- SR.BL = 1 at entry: the TRAPA arm returns 0 (unsupported) when `DB_SR_BL` is set ("manual reset transition not modelled"); FD entry keeps the same refusal.
- The faulting instruction retires nothing and the entry consumes no budget and no tick, as the timer interrupt entry does (`continue` without incrementing retired). This is the planner's discretion, recorded as a choice; the consequence is that a guest handler's first instruction runs inside the same `run` call that took the exception, and the retired count rises only when handler instructions retire.
- No TMU interaction beyond the existing pre-fetch check; `SR.FD` is already inside `DB_SR_MASK` and `DB_SR_FD` is defined locally at the head of `execute_fpu`'s block (value H'00008000).

## 6. ROUTE

Batch A forms, B and C as in CONTEXT. Corpus pattern is the file name stem `1111nnnnmmmm....` of each form.

| Form | Batch | Manual section | Model function | Corpus file pattern | Literal group | Ledger rules expected |
|---|---|---|---|---|---|---|
| FCMP/EQ | A | 9.27 | fcmp_eq | `1111nnnnmmmm0100_sz0_pr0` | compare | fd-set, reserved-rm, dn-clear |
| FCMP/GT | A | 9.27 | fcmp_gt | `1111nnnnmmmm0101_sz0_pr0` | compare | fd-set, reserved-rm, dn-clear |
| FLOAT | A | 9.35 | from_int | `1111nnnn00101101_sz0_pr0` | convert, rounding | fd-set, reserved-rm, dn-clear |
| FTRC | A | 9.46 | ftrc | `1111mmmm00111101_sz0_pr0` | convert, nan | fd-set, reserved-rm, dn-clear, ftrc-disagree (positive overflow) |
| FABS | A | 9.25 | fabs | `1111nnnn01011101_sz0_pr0` | bits | fd-set, reserved-rm, dn-clear |
| FNEG | A | 9.40 | fneg | `1111nnnn01001101_sz0_pr0` | bits | fd-set, reserved-rm, dn-clear |
| FLDI0 | A | 9.32 | constant H'00000000 | `1111nnnn10001101_sz0_pr0` | bits | fd-set, reserved-rm, dn-clear |
| FLDI1 | A | 9.33 | constant H'3F800000 | `1111nnnn10011101_sz0_pr0` | bits | fd-set, reserved-rm, dn-clear |
| FLDS | A | 9.34 | identity | `1111mmmm00011101_sz0_pr0` | bits, fpscr | fd-set, reserved-rm, dn-clear |
| FSTS | A | 9.44 | identity | `1111nnnn00001101_sz0_pr0` | bits, fpscr | fd-set, reserved-rm, dn-clear |
| FDIV | B | 9.30 | div | `1111nnnnmmmm0011_sz0_pr0` | div, rounding, denormal, nan | fd-set, reserved-rm, dn-clear |
| FSQRT | B | 9.43 | sqrt | `1111nnnn01101101_sz0_pr0` | sqrt, rounding, nan | fd-set, reserved-rm, dn-clear, nan-pattern |
| FMAC | C | 9.36 | fmac (fmac_double as the mutant oracle) | `1111nnnnmmmm1110_sz0_pr0` | fmac, rounding | fd-set, reserved-rm, dn-clear, nan-pattern |

Plus the fd-exception literal group (section 3) and the fpscr group (the LDS and STS of FPUL and FPSCR, whose corpus files admit zero records). The expected rule names and counts are predictions from the research prototype and are recomputed with the real rule order in plan 20-02, never read from a Core run.

## 7. FLUSH-RULE

Passages re-read: 6.2.3 (denormalized numbers: with DN = 1 a denormalized "source operand or operation result" is always flushed to 0), 6.5 (underflow with DN = 1: "zero with the same sign as the unrounded value, is generated") and 6.7.1 (a worked FMUL example). 6.2.3 and 6.5 do not say whether the flush looks at the value before or after rounding. The 6.7.1 example does bear on it: with RM = 00 and the FPSCR shown after the operation as H'00041004 (bit 18, DN, is set), `FMUL H'00FFF000 * H'3F000800` gives result H'00800000. Hand arithmetic: H'00FFF000 = 0xFFF000 * 2^-149 and H'3F000800 = 0x800800 * 2^-24, so the exact product is 0xFFF * 0x1001 * 2^-150 = (2^24 - 1) * 2^-150 = 2^-126 - 2^-150, just below the minimum normal and exactly half way between H'007FFFFF and H'00800000 on the denormal grid (spacing 2^-149); a tie to even goes up to H'00800000.

Observed with the model as it stands (section 9): both implemented variants give +0 for this product, flush after rounding because the 24-bit rounding with an unbounded exponent leaves the value unchanged (it already fits in 24 bits) and the result is then under the minimum normal, flush before rounding because the exact value is under the minimum normal. Neither implemented variant reproduces the manual's worked result. A third rule does: round on the denormal grid (spacing 2^-149 below the minimum normal), then flush a result that is still denormal. The model gains this as an opt-in third variant named `grid` (comparison only; the default stays `after`). The corpus cannot separate any of the three (the research cross-check found identical bits on every admitted record for after, before and grid).

The status stays open: the manual's worked example contradicts both of the implemented variants and agrees with `grid`, but it is a single example inside an errata notice about the underflow flag, so the status is not recorded as decided. The Core default is a decision for the owner and plan owners: flush after rounding as defined in the model disagrees with that example; the one-line change would be to use the grid rule.

FLUSH-RULE: OPEN

## 8. OPEN items carried to docs and the final record

1. FLUSH-RULE (section 7): open, with the new `grid` finding. The edge literals in plan 20-03 are to be written for all three variants where they differ.
2. CAUSE-CLEAR: the manual pseudo-code calls `clear_cause()` at the start of each operation (FTRC, FCMP and the rest); the project keeps written cause and flag bits and never sets them. Re-asserted for these forms: no form in this phase touches FPSCR cause or flag bits.
3. 8-byte pair alignment: searched the extracted text again for an explicit pair rule. Found: the longword rule (section 3, operand access: 4n boundary) and, in 5.6.2 item 6 (Data Address Error), a "Quadword data access from other than a quadword data boundary (8n ...)" source. No sentence ties an FMOV pair move with SZ = 1 to a quadword access, and the first-and-second-transfer priority text (5.6.2, exception priority note 1) lists MAC, memory-to-memory and TAS only. So the 8-byte pair rule remains corpus-derived, with the quadword wording as supporting but not explicit text. Out of scope for new forms.
4. FPSCR loads: the LDS FPSCR evidence rests on hand-derived literals (the two corpus files admit zero records).

## 9. COMMANDS AND OBSERVED RESULTS

| Command | Observed |
|---|---|
| search for a local text copy of REJ09B0318 in the scratchpad and download folders | found an extracted text of Rev 6.00 in the session scratchpad (17782 lines); kept there |
| `grep -cE "UINT16_C\(0x(406a\|4066\|405a\|4056\|005a\|4052\|006a\|4062)\), DB_ROW_SCENE \| DB_ROW_PROGRAM, 0U, DB_OP_FPU" src/db_cpu.c` | 8 |
| `grep -nE "UINT16_C\(0x(406a\|...\|4062)\)" src/db_cpu.c` | rows at lines 530, 541-547; handlers at lines 310-330 |
| model check: `mul(0x00FFF000, 0x3F000800, mode, variant)` for both modes under after and before | 0x00000000 in all four, against the manual's H'00800000 (RN) |
| manual reads | sections 5.4, 5.6.2 items 6, 11, 12; 6.2.2, 6.2.3, 6.4, 6.5, 6.7.1; 9.25, 9.27, 9.30, 9.32-9.36, 9.40, 9.43, 9.44, 9.46 |
