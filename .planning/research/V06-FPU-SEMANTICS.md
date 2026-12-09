# v0.6 Single-Precision Float: SH-4 FPU semantics for a bit-exact first slice

Lens: SH-4 CPU/FPU architect. Date 2026-12-04. Labels: [OBS] read from a primary source this session,
[INF] inferred, [UNK] unknown. Not hardware truth: the manual is a specification; no hardware was run.

Primary sources read this session (full text extracted locally; nothing committed):
- SH-4 Software Manual, Rev. 6.00 (2006-09-13), REJ09B0318-0600, [Renesas PDF](https://www.renesas.com/en/document/mas/sh-4-software-manual).
  Cited below as "SM" with section numbers (6.x FPU, 5.6 exceptions, 2.2 SR, 7.x tables, 9.x instructions).
- [QEMU target/sh4/cpu.c](https://github.com/qemu/qemu/blob/master/target/sh4/cpu.c),
  [QEMU target/sh4/op_helper.c](https://github.com/qemu/qemu/blob/master/target/sh4/op_helper.c),
  [Flycast sh4_fpu.cpp](https://github.com/flyinghead/flycast/blob/master/core/hw/sh4/interpr/sh4_fpu.cpp),
  [Flycast PR 2531](https://github.com/flyinghead/flycast/pull/2531),
  [Flycast issue 2139](https://github.com/flyinghead/flycast/issues/2139),
  [QEMU commit d8299bc "SH4: Implement FD bit"](https://qemu.googlesource.com/qemu/+/d8299bccf265b72db967a064e8151660b78cdfae).
- Not read: MAME sh4 and Redream (no primary read; do not cite them from this report). Reicast is read only
  through the NEXT5 research report.

Repo facts [OBS]: `src/db_cpu.c` decode table has no `0xF***` row and no FPUL/FPSCR transfer row;
`src/db_internal.h` has `sr` with `DB_SR_MASK 0x700083f3` (keeps FD, bit 15) but no FPSCR, FPUL, FR/XF state.
`UNSUPPORTED_OPCODE` stops exist and "a refusal has mutated nothing" (db_cpu.c comment near line 140).
The v0.6 slice therefore adds state and a decode family from nothing.

## 1. Instruction forms

Rule [INF]: v0.6 executes only with FPSCR.PR = 0. Everything else stops with the existing unchanged
`UNSUPPORTED_OPCODE` stop, before mutation. All `0xF***` words are FPU instructions for the FD check [OBS SM 5.6(11) note: first
4 bits F, excluding undefined H'FFFD, plus LDS/STS/LDS.L/STS.L of FPUL and FPSCR].

| Form (opcode, PR=0, SZ=0 unless noted) | Verdict | Reason |
|---|---|---|
| FADD/FSUB/FMUL/FDIV FRm,FRn (F..0..3) | Include | Basic IEEE ops with RN/RZ; special-case tables in SM 9.26/9.39/9.45/9.30 [OBS] |
| FSQRT FRn (F.6D) | Include | Correct-rounded sqrt; negative non-zero gives invalid; -0 returns -0 [OBS SM 9.43] |
| FMAC FR0,FRm,FRn (F..E) | Include | Rounds once [OBS SM 6.4]; PR=1 is "undefined operation" [OBS SM 9.36] |
| FLOAT FPUL,FRn (F.2D) | Include | Integer to single under RM [INF]; SM pseudocode lets host convert, hardware RM use [UNK] |
| FTRC FRm,FPUL (F.3D) | Include | Truncation; saturation fixed by SM 9.46 (see section 2) |
| FCMP/EQ, FCMP/GT (F..4, F..5) | Include | Sets T; NaN rules in SM 9.27 (section 2) |
| FABS, FNEG (F.5D, F.4D) | Include | Bit ops, no cause/flag update, no NaN check [OBS SM 9.25/9.40] |
| FLDI0, FLDI1 (F.8D, F.9D) | Include | Constants H'00000000, H'3F800000 [OBS SM table 7.9] |
| FMOV FRm,FRn; FMOV.S @Rm,FRn; @Rm+; @(R0,Rm); FRm,@Rn; @-Rn; @(R0,Rn) | Include | Bit copy via the existing bus seam; alignment rules as integer long access |
| FLDS FRm,FPUL; FSTS FPUL,FRn (F.1D, F.0D) | Include | Bit copy |
| LDS/STS Rm,FPUL; LDS.L/STS.L FPUL (405A, 4056, 005A, 4052) | Include | Plain 32-bit transfer; no mask |
| STS FPSCR,Rn; STS.L FPSCR,@-Rn (006A, 4062) | Include | Reads stored 22-bit value |
| LDS Rm,FPSCR; LDS.L @Rm+,FPSCR (406A, 4066) | Include with write screen | Store `value & H'003FFFFF` [OBS SM 9.51]; screen below |
| FRCHG (FBFD), FSCHG (F3FD) | Include | Flip FPSCR bit 21 / 20 only when PR=0 [OBS SM 9.41/9.42]; PR=1 is undefined |
| SZ=1 pair FMOV: DRm,DRn; @Rm,DRn; @Rm+,DRn; @(R0,Rm),DRn; DRm,@Rn; DRm,@-Rn; DRm,@(R0,Rn) (same opcodes as single FMOV, selected by SZ) | Include, as a second step | Moves two registers, 8-byte bus access; high-word-even rule below |
| SZ=1 XD forms: XDm,@Rn; @Rm,XDn; @Rm+,XDn; XDm,@-Rn; @(R0,Rm),XDn; XDm,@(R0,Rn); XDm,XDn; XDm,DRn; DRm,XDn (odd register bit selects XD) | Include, with pair FMOV | Bank-select by opcode bit 0 [OBS SM 9.38]; the manual table's column header says "PR" but the description is SZ=1 [INF typo] |
| FCNVSD, FCNVDS | Refuse | Only defined with PR=1; need double format [INF] |
| FIPR, FTRV | Refuse | Approximate by design; I flag forced; SM 6.6.1/6.7.2/6.7.3 list known defects [OBS]; later slice |
| FSCA, FSRRA | Refuse | Not in SM Rev. 6.00 table 7.9/7.10 (NEXT5 says the same) [OBS]; later slice |
| Any double form (PR=1) of FADD..FTRC, FCMP, FLOAT, FABS, FNEG, FSQRT, FMOV | Refuse | PR must be 0 |
| Undefined F-words (H'FFFD and unlisted encodings) | Refuse | Illegal-instruction decode is outside this slice [INF] |
| Float exception traps (enable bits) | Refuse | See section 2 |

PR / SZ handling [INF], recommended:
- Reset FPSCR H'00040001: PR=0, SZ=0, FR=0, DN=1, RM=1 (round to zero) [OBS SM 6.3.2].
- Refuse at the FPSCR write, not at the next FPU op: `LDS`/`LDS.L` to FPSCR with PR=1, with SZ=PR=1, with RM=2 or 3,
  with DN=0 or with any Enable bit set stops `UNSUPPORTED_OPCODE` with state unchanged. Then PR=0, DN=1, Enable=0 and
  RM in {0,1} are invariants of reachable state, so no float op needs those checks, and a double program stops at
  the exact transition. Cost: programs that set PR=1 stop even if they never execute a double op. Accept this.
- FRCHG and FSCHG need no PR guard if the invariant holds, but keep an assert in tests.
- SZ=1 is allowed (single-precision graphics-style code uses pair moves); SZ=1 with PR=1 never reachable.

## 2. State model and what to model or stop on

State to add [INF]: `fpr[2][16]` as uint32 bit patterns (never `float`), `fpul`, `fpscr`.
FPSCR bits [OBS SM 6.3.2]: FR=21, SZ=20, PR=19, DN=18, Cause=17..12 (E,V,Z,O,U,I),
Enable=11..7 (V,Z,O,U,I; no E), Flag=6..2 (V,Z,O,U,I), RM=1..0. Write mask H'003FFFFF [OBS SM 9.51].

| Item | Behavior | Model or stop |
|---|---|---|
| Bank mapping | FR(i)=bank[FR][i]; XF(i)=bank[1-FR][i] [OBS SM 6.3.1]. FRCHG/FSCHG flip bits; `LDS` to FPSCR changing FR changes the mapping without moving data | Model; store physical banks, derive view on access |
| DR pair | DRn = {FR(n), FR(n+1)}, "high word is the even register" in NEXT5 [OBS via corpus reader]; memory order of the pair follows the endian rule in SM 6.6.2 programming note [OBS] | Model; choose and test little-endian order from corpus/manual literal, [UNK] against hardware |
| Reset value | H'00040001 [OBS SM 6.3.2; QEMU system reset sets `FPSCR_DN | FPSCR_RM_ZERO`, cpu.c] | Model. Note QEMU user mode uses PR=1 and RN: not the system value |
| SR.FD | FD=1: any F-word or FPUL/FPSCR LDS/STS: general FPU disable, EXPEVT H'800, SPC=PC, SSR=SR, SGR=R15, MD=RB=BL=1, PC=VBR+H'100; in a delay slot: slot FPU disable, EXPEVT H'820, SPC=PC-2 [OBS SM 5.6(11),(12)] | Model. FD is cleared by reset [OBS SM 2.2]. Vector is VBR+H'100 shared with TRAPA and other general exceptions; reuse the existing entry. Same-mode nested exception with BL=1 stays out of scope as in integer slice |
| FPSCR.cause | Cleared at the start of every FPU operation (FADD, FSUB, FMUL, FDIV, FSQRT, FMAC, FLOAT, FTRC, FCMP) before the result is computed; FMOV, FABS, FNEG, FLDI, FLDS, FSTS, LDS/STS, FRCHG, FSCHG do not touch cause or flag [OBS SM pseudocode `clear_cause()` present only in those nine, absent from FABS] | Model exactly |
| Cause/flag set | Event sets its bit in cause; flag bit also set (flags accumulate, cleared only by software) [OBS SM 6.5] | Model V, Z, O, U, I. Event rules in 9.xx pseudocode |
| Enable bits | Non-zero Enable means "trap regardless of whether an exception occurred" for some ops; enabled V/O/U/I/Z give an FPU exception trap, FRn unchanged | Stop: refuse at write |
| FPU error E | DN=0 and a denormalized input. Not maskable [OBS SM 6.5] | Unreachable (DN=1 invariant). If DN=0 later allowed, stop |
| Rounding RM | 00 nearest-even, 01 toward zero; 10, 11 reserved [OBS] | Model 0 and 1; refuse 2/3 at write |
| Round to zero overflow | Maximum finite value, not infinity; RN overflow gives infinity [OBS SM 6.4, 6.5] | Model; classic wrapper bug if softfloat default differs |
| DN=1 | Denormal source or result is flushed to zero of the same sign in operations that produce a value (not copy/FABS/FNEG) [OBS SM 6.2.3]. FCMP has no E error for denormals; table note says treated as 0 under DN=1 [OBS] | Model flush of inputs and outputs. Flags set by a flush-to-zero result (U, I) are [UNK] |
| NaN encoding | SH-4 signalling NaN has fraction MSB 1: H'7FC00000..H'7FFFFFFF and H'FFC00000..H'FFFFFFFF are signalling; H'7F800001..H'7FBFFFFF quiet [OBS SM table 6.2, fig 6.3]. This is the inverse of IEEE-754-2008 and of x86/ARM | Model with own predicates, not host `isnan` |
| NaN results | sNaN input to any value-producing op: V set, result qNaN H'7FBFFFFF when Enable.V=0. qNaN input: result qNaN, no exception [OBS SM 6.2.2]. Output bit pattern H'7FBFFFFF [OBS]. Whether payload or sign of a qNaN input propagates is [UNK] (the `qnan(n)` helper body was not read; SM 6.2.2 says the generated value is H'7FBFFFFF) | Model canonical H'7FBFFFFF output; mark payload propagation [UNK] and keep out of vectors |
| FTRC (single) | Truncate toward zero; value in [-2^31, 2^31) converts; otherwise: positive out of range, +INF -> H'7FFFFFFF; negative out of range, -INF, any NaN -> H'80000000; V set; trap if Enable.V=1 [OBS SM 9.46 pseudocode and table, thresholds H'4EFFFFFF positive, magnitude > H'4F000000 negative] | Model the manual. NEXT5 observed corpus H'7FFFFF80 and NaN->0 disagree with the manual [OBS NEXT5]; manual rule is the policy, hardware [UNK]. Denormal input yields 0 with no E [INF from pseudocode] |
| FMAC | Exactly rounded `FR0*FRm + FRn`, one rounding [OBS SM 6.4]; special-case table includes 0*INF invalid, INF-INF invalid [OBS SM 9.36] | Model with fused primitive (SoftFP `fma`) |
| FDIV | Z flag for x/0, 0/0 invalid [OBS SM 9.30] | Model |
| FSQRT | RZ adjusts the RN-rounded root down when needed [OBS SM 9.43 pseudocode]; negative operand or -INF invalid | Model with correctly rounded sqrt in RM, not host `sqrtf` |
| Inexact (I) | Set when the rounded result differs; FLOAT sets I if integer needs more than 24 bits [OBS SM 9.35] | Model |
| Underflow (U) | RN: result in (H'007FFFFF, H'00800000) that rounds up to the normal minimum does not set U; I is set [OBS SM 6.7.1, with FPSCR example H'00041004 vs IEEE H'0004300C] | Model; test with the manual's own FMUL example |
| FLDI/FMOV/FABS/FNEG with sNaN | Copy, no check [OBS] | Model |
| FCMP/EQ | sNaN: V, T=0; qNaN: unordered, T=0, no V; equal values and +0/-0: T=1 [OBS SM 9.27 tables] | Model |
| FCMP/GT | sNaN or qNaN either operand: V set, T=0 [OBS SM 9.27 pseudocode `fcmp_invalid`] | Model; this is the case Flycast PR 2531 depends on (section 3) |
| 6.7.4 silicon erratum | Double FADD/FSUB only [OBS] | Out (PR=1) |

## 3. Footguns from other emulators

1. Stale FPSCR cause bits. Flycast did not clear cause in FPU instructions, so a cause bit written back with
   `lds` stayed set forever; a CRT helper that reads FPSCR after `fcmp/gt` treated stale cause.V as an unordered
   comparison and a WinCE title reset to BIOS. Fix: clear cause when FPSCR is written [OBS Flycast PR 2531, merged 2026-10-07].
   Note the divergence: the manual pseudocode keeps cause on `LDS` (`FPSCR = R & H'003FFFFF`) and clears at the next
   FPU operation [OBS SM 9.51, 6.3.2]. Flycast's fix differs only for code that writes cause then reads it with no FPU op between [OBS PR text].
   Follow the manual; add a test: write cause.V, execute FCMP/EQ of two finite values, read FPSCR, expect cause.V = 0.
2. FRCHG bank swap. Flycast calls `UpdateFPSCR` after toggling FR (to re-point the register view) but FSCHG toggles only a bit
   [OBS sh4_fpu.cpp]; a design that physically moves registers on an FR flip (or fails to re-derive the view after
   `LDS FPSCR`) gets XF/FR reversed. Store banks physically; derive the view. The integer core already has an RB-based bank swap (`bank[8]`,
   `set_sr`) that is a different mechanism [OBS repo]; do not reuse it.
3. Fused vs double-rounded FMAC. Flycast uses `std::fma` [OBS sh4_fpu.cpp line `std::fma(fr0, fr[m], fr[n])`]. The
   manual says once [OBS]. A host `a*b+c` with contraction depends on compiler flags (NEXT5 [OBS GCC doc]).
4. Host FTRC. Flycast clamps `fpul > 0x7fffff80` and special-cases NaN to H'80000000, with an x86-only branch
   because Intel converts out-of-range to H'80000000 [OBS sh4_fpu.cpp]. Host cast of an out-of-range float is undefined in C;
   never use it.
5. FD must be implemented. QEMU lacked FD until 2008, so a kernel never saved FPU state [OBS QEMU commit d8299bc].
6. Mixed precision. Flycast issue 2139: a program that switches PR between single and double sees wrong results when the
   emulator "enforces proper" behavior; the reporter's workaround was building with `-m4-single-only` [OBS issue text; claim
   about real hardware is reporter's, [UNK]]. This supports refusing PR=1 outright rather than half-supporting it.
7. NaN canonicalization and flush are explicit configuration in QEMU: default NaN pattern `0b00111111`
   (H'7FBFFFFF), sNaN bit rule `float_snan_bit_is_one`, FTZ before rounding, reset `DN|RM_ZERO` [OBS cpu.c]. A library copy
   with default x86-style qNaN H'7FC00000 returns an SH-4 signalling NaN.
8. Not read: MAME, Redream, Reicast sources [UNK]. No claim here.

## 4. Adversarial pass: three likely silent failures

1. Host-NaN pattern. The corpus carries host NaNs (H'7FC00000, H'7FF80000...) [OBS NEXT5], which SH-4 treats as
   signalling. A vector comparison that rewrites NaN to H'7FBFFFFF (the recorded rewrite) makes NaN-result vectors
   pass while the SH-4 behavior around sNaN inputs (V set, FCMP/GT invalid, sNaN as source) is never checked: thin
   special cases (a few per 500) mean the whole class can be wrong with 100% pass.
   Mitigation: own literal tests per special-case table cell (NORM/ZERO/INF/DENORM/qNaN/sNaN for each of FADD, FMUL, FDIV, FSQRT, FMAC, FCMP, FTRC);
   a control that feeds H'7FC00000 and requires invalid.
2. Wrong rounding/overflow under the reset mode. Reset is RZ, so every unmodified program runs round-to-zero. A softfloat copy
   defaults to RN or implements RZ overflow as infinity. Vectors dominated by RN and mid-size operands (only ~95 of 500 FADD pairs
   stress alignment [OBS NEXT5]) pass. Also FSQRT/FDIV/FMAC and FLOAT/FTRC under RM=0 vs 1 and flush of
   denormal outputs under DN=1 rarely appear.
   Mitigation: for each op, boundary literals: max finite*2 under RZ and RN, 1/3 RZ vs RN, FMAC where
   double rounding differs (needs a chosen counterexample, [UNK] until found), underflow to denormal under DN=1.
3. FPSCR flags and cause are treated as "masked" by the harness while a guest reads them. NEXT5's corpus has cause/flag/enable zero
   initially and no float exception vectors, and the comparison rewrites FD and the mask [OBS NEXT5]. If the harness
   ignores resulting FPSCR flags, a program's `fcmp/gt` + `sts FPSCR` pattern (the Flycast bug) is wrong with all tests green.
   Mitigation: assert resulting FPSCR in vectors where the corpus provides it, and own tests for stale cause and flag accumulation.
   Also: pair-move word order and bank-view (FR vs XF) after FRCHG are tested only if vectors set FR=1 at start; ensure both FR values.

## 5. Decisions for discuss-phase (owner-facing, with recommendation)

| # | Decision | Recommendation |
|---|---|---|
| 1 | Exact form list | Table in section 1; defer pair/XD moves to the second plan inside the phase if size demands |
| 2 | What happens at PR=1 | Refuse at FPSCR write (state unchanged), not at the op |
| 3 | DN=0 | Refuse at write; invariant DN=1 (reset). Revisit when a real guest needs it |
| 4 | RM 2/3 | Refuse at write |
| 5 | Enable bits / float traps | Refuse at write; no FPU exception vector in v0.6 |
| 6 | FPSCR cause and flag fidelity | Model V, Z, O, I, U per manual pseudocode; flush-to-zero flag side effects labeled [UNK]; do not claim FPSCR flag exactness beyond manual-derived tests |
| 7 | FTRC out-of-range/NaN policy | Manual rule (H'7FFFFFFF / H'80000000, V set), record the corpus disagreement as a named exclusion |
| 8 | qNaN output and payload | Canonical H'7FBFFFFF; propagation of input payload stays unclaimed |
| 9 | Float library | NEXT5 recommendation holds: an SH-4 wrapper over a soft-float with explicit rounding mode and flags (SoftFP MIT copy, own code if refused); wrapper handles DN, NaN screening, RZ overflow. Decide the license question first |
| 10 | SR.FD | Model, both slot and non-slot (H'800/H'820), with own literals |
| 11 | Comparison policy | Exact bits, with only the rewrites listed in NEXT5 recommendation, each counted and cited; no tolerance |
| 12 | Positive journey | A `-m4-single-only` compiled guest; its startup must not set PR, DN=0 or RM=2/3; probe first whether GCC's startup touches FPSCR [UNK] |
| 13 | Manual authority | Policy: where hardware evidence is absent, the Rev. 6.00 manual text and pseudocode decide, labeled; other emulators are leads only |

## 6. Known gaps in this report

- Read pseudocode fully for FADD, FCMP, FDIV head, FSQRT, FLOAT, FMAC head, FTRC, FRCHG, FSCHG, FMOV tables, LDS FPSCR.
  Not read: FMUL/FSUB/FDIV body tables line by line, the `qnan()`, `invalid()`, `inf()`, `zero()` helper bodies
  (SM near line 9594 of extracted text), FLDS/FSTS bodies.
- Hardware behavior for flush-to-zero flags, FLOAT under RZ, qNaN payload propagation and FTRC edge values is [UNK].
- No MAME or Redream evidence gathered.
