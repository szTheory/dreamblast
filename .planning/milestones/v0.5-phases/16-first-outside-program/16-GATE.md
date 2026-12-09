# Phase 16 gate record (first reader)

Written by the first reader of plan 16-02, before any Core edit. This record states what the unmodified serial example
needs, what the Core lacks and where the manual says each register behaves. It carries **no verdict**: the verdict line
is written only by plan 16-03 from an independent second reader's agreeing rows (16-CONTEXT.md A-05). Every number
below was measured in this session from the tree, the assembled 448-byte text or the manuals, not copied from memory.
The program listing is not reproduced here: only counts, forms, addresses, widths and values.

Evidence labels: **[OBS]** measured or read this session; **[DECL]** a project declaration, not hardware behavior.

## Closing numbers

| Quantity | Measured | Source of the number | Phase 15 record | Result |
|---|---|---|---|---|
| Core total lines | 1,519 | `wc -l` over `src/db_cpu.c` (504), `src/dreamblast.c` (734), `src/db_internal.h` (137), `include/dreamblast/dreamblast.h` (144) | 1,519 | equal |
| Hard limit, soft cap, warning | 2,517, 1,919, 1,967 | 16-CONTEXT.md decisions and A-09 | same | headroom 998 to the limit, 400 to the soft cap |
| Judged forms (ledger files) | 48 | `tests/fixtures/sh4/vector_ledger.json`, `files` length | 48 | equal |
| Admitted vectors | 14,038 | sum of `admitted` over the 48 files | 14,038 | equal |
| Excluded vectors | 9,962 | sum of the `excluded` counts over the 48 files | 9,962 | equal |
| Exclusion rules | 7 | `rules` length | 7 | equal |
| Unjudged forms | 0 | `unjudged` length | 0 | equal |
| Suites before this phase | 44 (33 portable, 11 local) | `tests/required-suites.json` at the commit before 16-01 | 44 | equal |
| Suites now | 46 (34 portable, 12 local) | `tests/required-suites.json` in the tree (16-01 added two) | n/a | as 16-01 recorded |
| Control entries before this phase's first pin | 135 | `tests/required-controls.json` at the commit before 16-01 | 135 | equal |
| Control entries now | 150 | `tests/required-controls.json` in the tree | n/a | as 16-01 recorded |
| Last commit touching `src` or `include` | 135786e (table dispatch) | `git log -1 -- src include` | core commit 135786e | equal |
| `git diff HEAD -- src include` | empty | `git diff --quiet` | n/a | holds |

Every closing number equals 15-VERIFICATION.md. No stop condition arises from a difference. The 48 ledger form names do
not include any of the 15 forms listed in the survey (the ledger judges forms the Core already decodes); each of the 15
therefore needs a ledger or a judged test of its own in later plans, which is a plan-level matter and not a gate matter.

## Program survey

Source image: the 448-byte text assembled in plan 16-01, SHA-256 observed now
`1c91915db3fadcbe9030eaceb61e9d728c9ea22886b815af099b71c312a3c2d9` (equals the pin). Disassembled this session with the
retained binutils 2.47 objdump into the ignored directory `build-outside-program/work/survey`; that listing is neither
committed nor pasted. As a cross-check I also wrote a small throwaway interpreter outside the repository (it implements
only the forms the program executes and shares nothing with the Core); its trace agreed with the hand count recorded in
16-FIRST-READER.md on the retired total, the 15 byte-store indices, the 61 accesses and the final registers. The script
is not committed and its output is not an oracle for later plans: plan 16-03 re-derives independently.

Layout facts [OBS]: code occupies image offsets 0x00 to 0x1B1, literal data sits at 0x30 to 0x41 (three long words and
one word), the greeting at 0x64 to 0x72 followed by one zero byte at 0x73 and a long constant 57,600 at 0x60, and a
long constant 1,562,500 at 0x130. Entry is offset 0. Eight call and branch targets were followed by hand; the program
reaches three subroutines (set-up, string send, flush) and no other function.

### (a) The 15 forms the Core does not decode

Counts are over code only (literal data excluded). "Executed" is occurrences retired on the single path from the entry
to the return to the sentinel.

| Form | Static in code | Executed | Only in never-called code |
|---|---|---|---|
| OR Rm,Rn | 1 | 1 | 0 |
| STS PR,Rn | 2 | 1 | 1 |
| LDS Rm,PR | 2 | 1 | 1 |
| BSR | 4 | 3 | 1 |
| RTS | 8 | 4 | 4 |
| MOVA | 1 | 1 | 0 |
| MOV.B @Rm+,Rn | 1 | 16 | 0 |
| MOV.B R0,@(disp,Rn) | 1 | 1 | 0 |
| MOV.W R0,@(disp,Rn) | 11 | 23 | 2 |
| MOV.W @(disp,Rm),R0 | 8 | 19 | 3 |
| SHLR | 1 | 1 | 0 |
| SHLL16 | 5 | 3 | 2 |
| ROTCL | 33 | 33 | 0 |
| DIV0U | 1 | 1 | 0 |
| DIV1 | 32 | 32 | 0 |

The 15 forms account for 140 of the 326 retired instructions; 186 are reused forms. Software manual citations for each
form are in the next section.

### (b) Forms only in never-called functions

| Form | Occurrences | Function (by role) | Why unreachable |
|---|---|---|---|
| CMP/PZ | 1 | blocking receive helper | its only caller sits in the same helper chain; nothing on the executed path calls it |
| MOV.B @(disp,Rm),R0 | 1 | non-blocking receive helper | no call or branch from the executed path reaches it |

Three functions are never called (single-byte send, receive, blocking receive); I confirmed by hand that every call and
branch target on the path (the two jumps, the three calls) lands only in the entry code, the main sequence, set-up, string
send or flush, and that the one call instruction inside the dead code targets the dead receive helper. The only
instruction of the single-byte send function that ever executes is its first one, as the delay slot of the string-send
return (see (f)). The Core need not decode the two forms of this table; they are Phase 17 candidates.

### (c) Reused forms (already decoded by the Core), executed counts

ADD #imm 4, ADD Rm,Rn 1, AND #imm 17, BRA 15, BT 32, EXTU.B 15, JMP 2, MOV #imm 13, MOV Rm,Rn 3, MOV.B Rm,@Rn 15,
MOV.L @(disp,PC),Rn 6, MOV.L @Rm+,Rn 1, MOV.L Rm,@-Rn 1, MOV.L Rm,@Rn 1, MOV.W @(disp,PC),Rn 1, MOV.W Rm,@Rn 2,
NOP 25, TST #imm 16, TST Rm,Rn 16 (sum 186). BF occurs only in dead code (1). State touched: R0, R1, R2, R4, R14, R15, PR,
T, M, Q; no SR load, MAC, GBR, exception, timer or ROM call is executed.

### (d) Every device access in program order (61)

Retired index is 1-based, counted over the whole run from the entry (the 326-instruction path). Width in bytes.

| # | Retired | Address | Width | Dir | Value |
|---|---|---|---|---|---|
| 1 | 8 | 0xFF00001C (CCR) | 4 | W | 0x0000090D |
| 2 | 27 | 0xFFE80008 (SCSCR2) | 2 | W | 0x0000 |
| 3 | 28 | 0xFFE80000 (SCSMR2) | 2 | W | 0x0000 |
| 4 | 101 | 0xFFE80004 (SCBRR2) | 1 | W | 0x1A |
| 5 | 104 | 0xFFE80018 (SCFCR2) | 2 | W | 0x000C |
| 6 | 106 | 0xFFE80018 (SCFCR2) | 2 | W | 0x0008 |
| 7 | 108 | 0xFFE80020 (SCSPTR2) | 2 | W | 0x0000 |
| 8 | 109 | 0xFFE80010 (SCFSR2) | 2 | R | model reads 0x0060 |
| 9 | 111 | 0xFFE80010 (SCFSR2) | 2 | W | 0x0060 |
| 10 | 112 | 0xFFE80024 (SCLSR2) | 2 | R | model reads 0x0000 |
| 11 | 114 | 0xFFE80024 (SCLSR2) | 2 | W | 0x0000 |
| 12 | 117 | 0xFFE80008 (SCSCR2) | 2 | W | 0x0030 |
| 13 to 57 | 15 groups of three | see below | | | |
| 58 | 315 | 0xFFE80010 (SCFSR2) | 2 | R | model reads 0x0060 |
| 59 | 317 | 0xFFE80010 (SCFSR2) | 2 | W | 0x0020 |
| 60 | 318 | 0xFFE80010 (SCFSR2) | 2 | R | model reads 0x0060 |
| 61 | 323 | 0xFFE80010 (SCFSR2) | 2 | W | 0x0020 |

Per-byte group k (k = 1 to 15), for the store at retired index s = 131 + 12(k - 1): a read of SCFSR2 (width 2) at
index s - 3, a write of byte k to SCFTDR2 0xFFE8000C (width 1) at s, and a write of 0x0000 to SCFSR2 (width 2) at s + 4.
The 15 byte values in order are 48 65 6c 6c 6f 2c 20 77 6f 72 6c 64 21 0d 0a; the stores sit at retired indices 131, 143,
155, 167, 179, 191, 203, 215, 227, 239, 251, 263, 275, 287, 299. The sixteenth pass reads the terminating zero and leaves
the loop without any device access. Totals: 19 reads (18 of SCFSR2, 1 of SCLSR2) and 42 writes.

Per address and width: CCR w4 1 write; SCSMR2 w2 1 write; SCBRR2 w1 1 write; SCSCR2 w2 2 writes (0000, 0030); SCFTDR2 w1
15 writes; SCFSR2 w2 18 reads and 18 writes (0060 once, 0000 15 times, 0020 twice); SCFCR2 w2 2 writes; SCSPTR2 w2 1
write; SCLSR2 w2 1 read and 1 write. Sum 61. Both receive-side data registers (0xFFE80014, 0xFFE8001C) are touched only
by dead code.

### (e) Uncached alias (0xAC000000 area) and stack use

- Instruction fetches through the alias: 13, at 0xAC01000A to 0xAC010022 in steps of 2 (retired indices 6 to 18). Entry
  code builds the alias address by OR with 0xA0000000 and jumps; the alias code writes CCR, loads the main address and
  jumps back to the cached P1 address; every other fetch is in P1.
- Data reads through the alias: 3, all PC-relative: long at image offset +0x3C (0xAC01003C), word at +0x40 (0xAC010040),
  long at +0x38 (0xAC010038). No register load and no store goes through the alias.
- RAM data reads in total: 24 (2 entry literals, 3 alias literals, 1 baud literal, 1 divide literal, 16 string bytes
  including the terminator, 1 stack pop). One RAM write: a long of value 0 at 0x8CFFFFF8 (the R14 push; R15 starts at
  0x8CFFFFFC), retired index 19. [OBS] The observed counts equal the earlier research.
- The CCR write at retired index 8 is followed by the jump to P1 as the ninth instruction after it; the manual's
  eight-instruction rule is met by the program, and the Core is not asked to enforce it (see Accept table).

### (f) Delay slots

| Branch | Slot content | Notes |
|---|---|---|
| JMP (entry, to alias) | NOP | |
| JMP (alias, back to P1) | MOV Rm,Rn (R1 to R0) | not PC-relative, not a branch |
| BSR (set-up call) | NOP | PR is set before the slot runs |
| BSR (string-send call) | MOV Rm,Rn (R0 to R4) | slot reads R0 set by MOVA, and the Core must run it before the target |
| BSR (flush call) | NOP | |
| BRA (string-send loop, 15 times) | MOV.W R0,@(disp,Rn): the SCFSR2 write | store in a slot, executed 15 times |
| RTS (set-up) | MOV.W Rm,@Rn: the SCSCR2 write of 0x0030 | store in a slot |
| RTS (flush) | MOV.W R0,@(disp,Rn): the SCFSR2 write of 0x0020 | store in a slot |
| RTS (string-send, terminator) | MOV #imm,Rn: the first instruction of the next (never called) function | sets R2 to 0xFFFFFFE8 |
| RTS (main return to the sentinel) | MOV.L @Rm+,Rn: the pop of R14 | load in a slot; PR captured before the slot |

Three SCIF stores sit in slots (two RTS slots and the BRA slot, the last executed 15 times). No slot holds a PC-relative
load, MOVA or a branch, so the manual's slot-illegal rule (p.173) is not triggered by this program.

### Where the survey differs from the research

None of substance. Counts, indices and addresses equal the research values (326 retired, 61 accesses, 13 alias fetches,
3 alias reads, 1 stack write, the 15 and 2 form split, three SCIF stores in slots). The survey adds the static and
executed counts per form (research gave only the form list), the per-address use counts, and that the string-send RTS
slot sets R2 to 0xFFFFFFE8 (R2 is later reloaded by the flush set-up, so it does not reach the final registers).

## Manual citations

Hardware manual R01UH0456EJ0702 Rev. 7.02 (SH7750, SH7750S, SH7750R Group User's Manual: Hardware). The Renesas copy was
read this session as agent research of a cited public source (canonical page named in 16-CONTEXT.md A-11): the request
carried no project, user or contact details, the copy was kept only under the ignored directory
`build-outside-program/manuals`, it is not committed, and no project tool downloads it.

- Observed SHA-256 of the copy: `eaca2e6b83cad904c2518a693e11633664841520d03b6f3ddc6de778368e95bc`.
- Pin recorded in 16-CONTEXT.md A-06 and A-11: `eaca2e6b83cad904c2518a693e11633664841520d03b6f3ddc6de778368e95bc`.
- **The observed hash equals the pin**; the copy is the recorded edition and is cited below. The PDF carries 1,132
  pages; printed page numbers ("Page N of 1076") run 52 below the PDF page index, and the page numbers below are the
  printed ones.

Software manual REJ09B0318-0600 Rev. 6.00 (SH-4 Software Manual): fetched the same way, observed SHA-256
`577a998dd0f926a5dd9de756bd97c3c886b595a7892a960009b3bdbee895b1e7`, equal to the hash the research recorded for it.
Page numbers below are its printed ones ("page N of 424"). The A-06 and A-11 amendments name only the hardware manual;
the software manual is read under the same terms because the plan requires per-form citations, and this is recorded as
a note rather than a decision.

### Hardware manual pages read

| Topic | Section, page | What was read |
|---|---|---|
| Physical space, P1 and P2 | 3.3.1 pp.79 to 80 | Figure 3.3 gives P1 cacheable, P2 non-cacheable; P2 and P1 map to the same external space by zeroizing the upper 3 bits; the P2 area cannot be used with the cache |
| External memory areas | 3.3.2 p.82 | Figure 3.5 external memory space, area 7 reserved |
| CCR address and register | 4.1.2 p.113, 4.2 pp.114 to 116 | Table 4.4: CCR at 0xFF00001C, 32 bits; the text says CCR changes must be made by a program in the non-cached P2 area, a data access to P0/P1/P3/U0 at least four instructions after the update and a branch to P0/P1/P3/U0 at least eight after; bits: ICI 11, ICE 8, OCI 3, CB 2, OCE 0 (values 0x800, 0x100, 0x08, 0x04, 0x01 sum to 0x090D) |
| Delay-slot rule | 5 p.173 | Item (10): an instruction that modifies PC (JMP, JSR, BRA, BRAF, BSR, BSRF, RTS, RTE, BT, BF, BT/S, BF/S, TRAPA, LDC to SR) or a PC-relative MOV or MOVA in a delay slot raises the slot illegal instruction exception (code H'1A0) |
| SCIF register table | 16.1.4 p.729 | Table 16.2: addresses, widths and initial values of SCSMR2 (H'0000, 16), SCBRR2 (H'FF, 8), SCSCR2 (H'0000, 16), SCFTDR2 (write only, 8), SCFSR2 (H'0060, 16), SCFRDR2, SCFCR2 (H'0000, 16), SCFDR2, SCSPTR2 (H'0000, 16), SCLSR2 (H'0000, 16) |
| SCFTDR2 | 16.2.4 p.731 | write-only 8-bit 16-stage FIFO; cannot be read |
| SCSMR2 | 16.2.5 pp.731 to 733 | CHR 6, PE 5, O/E 4, STOP 3, CKS1/0 1 and 0; 0x0000 selects 8-bit, no parity, one stop bit, Pck clock |
| SCSCR2 | 16.2.6 pp.734 to 736 | TIE 7, RIE 6, TE 5, RE 4, REIE 3, CKE1 1; 0x0030 is TE and RE set; TE enables the start of transmission when data is written to SCFTDR2 |
| SCFSR2 | 16.2.7 pp.737 to 744 | ER 7, TEND 6, TDFE 5, BRK 4, FER 3, PER 2, RDF 1, DR 0; initial 0x0060 (TEND and TDFE set); only 0 can be written to clear a flag and 1 cannot be written |
| SCBRR2 and its formula | 16.2.8 pp.744 to 745 | initial 0xFF; the printed formula is N = Pck / (64 x 2^(2n-1) x B) x 10^6 - 1; for n = 0 (Pck clock, SCSMR2 CKS bits 0) it reads N = Pck / (32 x B) - 1 with Pck in MHz |
| SCFCR2 | 16.2.9 pp.745 to 748 | MCE bit 3, TFRST bit 2, RFRST 1, LOOP 0, trigger fields; 0x000C is MCE and TFRST set; 0x0008 is MCE set with the transmit FIFO reset released |
| SCSPTR2 | 16.2.11 pp.750 to 752 | port control and data bits; 0x0000 is all output-select bits clear |
| SCLSR2 | 16.2.12 p.756 | only ORER bit 0 is defined (clear by writing 0); initial 0x0000 |

### Software manual citations (the 15 forms and the two dead forms)

| Form | Section, printed page |
|---|---|
| OR Rm,Rn | 9.73 OR, p.358 |
| STS PR,Rn | 9.93 STS, p.389 |
| LDS Rm,PR | 9.52 LDS, p.319 |
| BSR | 9.9 BSR, p.222 (PC + 4 to PR before the slot) |
| RTS | 9.80 RTS, p.367 (PR to PC after the slot; the instruction that restores PR cannot be in the slot) |
| MOVA | 9.60 MOVA, p.345 (illegal in a delay slot) |
| MOV.B @Rm+,Rn | 9.56 MOV data, p.330 |
| MOV.B R0,@(disp,Rn), MOV.W R0,@(disp,Rn), MOV.W @(disp,Rm),R0 and the dead MOV.B @(disp,Rm),R0 | 9.59 MOV structure data, p.342 |
| SHLR | 9.89 SHLR, p.380 |
| SHLL16 | 9.88 SHLLn, p.378 |
| ROTCL | 9.75 ROTCL, p.361 |
| DIV0U | 9.18 DIV0U, p.238 |
| DIV1 | 9.19 DIV1, p.239 |
| CMP/PZ (dead only) | not cited: never reached by the program; a Phase 17 matter |

## Accept table

One row per address and width. Everything else is refused with no change (the exact-value rule itself is a project
choice [DECL]; the manual defines more values than the program uses). "Use count" is the program's executed uses from
survey (d). A row flagged DECL carries a project declaration in the cited column.

| Address (name) | Width | Admitted | Manual page | Program uses | Flag |
|---|---|---|---|---|---|
| 0xFF00001C (CCR) | 4 | write 0x0000090D only, and only while the PC is in the 0xAC000000 alias area; no read | HW 4.1.2 p.113, 4.2 pp.114 to 116 (the "must be in P2" text; bit values) | 1 write | write value and PC rule sourced; "no cache, no effect, eight-instruction rule not enforced" is DECL |
| 0xFFE80000 (SCSMR2) | 2 | write 0x0000 | HW pp.729, 731 to 733 | 1 write | exact-value rule DECL |
| 0xFFE80004 (SCBRR2) | 1 | write of exactly the value 0x1A (26); any other value refuses; the byte is stored and reported; never timed (restated by amendment A-12; the first reader's original rule was any byte) | HW pp.729, 744 to 745 | 1 write (0x1A) | "stored and reported, never timed" is DECL |
| 0xFFE80008 (SCSCR2) | 2 | write 0x0000 or 0x0030 | HW pp.729, 734 to 736 | 2 writes | RE accepted but nothing is ever received: DECL |
| 0xFFE8000C (SCFTDR2) | 1 | write only; the byte is captured only when SCSCR2 TE is set and SCFCR2 TFRST is clear | HW p.731 (write-only), p.735 (TE), p.748 (TFRST) | 15 writes | capture gate DECL (hardware would hold or ignore the byte) |
| 0xFFE80010 (SCFSR2) | 2 | read gives 0x0060 always; writes 0x0060, 0x0000 and 0x0020 change nothing | HW pp.729, 737 to 744 (initial 0x0060; only 0 clears a flag) | 18 reads, 18 writes (0060 x1, 0000 x15, 0020 x2) | read-always-0x0060 (instant drain) is DECL; write set fixed from the survey |
| 0xFFE80018 (SCFCR2) | 2 | write 0x000C or 0x0008; no FIFO; CTS taken as ready | HW pp.729, 745 to 748 | 2 writes | no FIFO behavior and CTS assumption DECL |
| 0xFFE80020 (SCSPTR2) | 2 | write 0x0000 | HW pp.729, 750 to 752 | 1 write | exact-value rule DECL |
| 0xFFE80024 (SCLSR2) | 2 | read 0x0000; write 0x0000 | HW pp.729, 756 | 1 read, 1 write | exact-value rule DECL |
| 0xAC000000 to 0xACFFFFFF (uncached alias) | n/a | RAM view for instruction fetch and PC-relative reads only; register loads and all stores refused | HW 3.3.1 pp.79 to 80, 3.3.2 p.82 (P2 maps to the same space with the upper 3 bits dropped) | 13 fetches, 3 PC-relative reads | restriction to fetch and PC-relative reads is DECL (hardware allows more) |

Not admitted (refused, nothing changed): SCFRDR2 (0xFFE80014) and SCFDR2 (0xFFE8001C), which only dead code touches;
every other width or value of an admitted address; the neighbors 0xFF000018, 0xFF000020 and 0xFFE80028; the area 7
spellings; the alias outside 0xAC000000 to 0xACFFFFFF.

Note: the exit sentinel 0xFFFFFFF0 (a P4 address no code uses), the boot values (R15 0x8CFFFFFC, SR 0x400000F0, all other
registers zero, RAM zero outside the image) and instant transmit are **project declarations, not sourced hardware
behavior**. What the profile provides is "transmit capture", not serial-port emulation: it passes a guest that does not
overrun the 16-byte FIFO, does not poll for timing and does not depend on flow control.

## Stop conditions

| Condition | Observed answer | Evidence |
|---|---|---|
| The program needs excluded hardware | No | The 61 accesses touch only CCR and eight SCIF registers, each in the Accept table; receive-side registers are touched only by dead code; no interrupt, timer, ROM call, system register, MMU, video, audio, input or media access is executed; the CCR and SCIF behavior is accepted as declared stubs, not as modelled hardware |
| The program needs a toolchain rebuild | No | The pinned 448-byte text (hash equal to the record) was assembled by plan 16-01 with the retained binutils 2.47; no compiler or other tool is required, and no rebuild or bootstrap was run here |
| The program needs behavior no source supports | No | Every register row and the alias carry hardware manual pages read this session; every executed form (the 15 and the reused ones) has a software manual section; the sentinel, boot values and instant transmit are labelled declarations, not claimed as behavior |

Additional stops checked: a closing number differing from 15-VERIFICATION.md (none, see Closing numbers) and a manual copy
whose hash differs from the pin (none, hashes equal).

No stop condition holds at the first reader's reading. This record deliberately contains no verdict line: the verdict is
decided only by plan 16-03 from the independent second reader's rows.

GATE VERDICT: STOPPED
Reason: row a-scbrr2 disagreed in 16-SECOND-READER.md Part B (accepted set: any byte versus the single value 26); no reconciliation was attempted.

## Re-check (A-12)

The STOPPED line above and its reason stay as recorded. The owner restated the a-scbrr2 rule (accepted set is exactly the value the program writes, 26) and chose a fresh-reader re-check of that one row.

RE-CHECK (A-12): GATE VERDICT: PASSED
Basis: 24 rows agreed by independent derivation in the second-reader pass (16-SECOND-READER.md Part B); the a-scbrr2 row was re-derived by a fresh independent reader (16-THIRD-READER.md, derivation committed before any other reader's file was opened) under the restated rule, and agrees with the restated rule and with the second reader's Part A row. The first reader's original any-byte wording is the superseded one. The plan's own counting command expects 25 `agreed` rows, no `disagreed` row and no STOPPED line, so it cannot accept this record as it stands; the recorded rows were not edited, and the check was adapted as described in 16-03-SUMMARY.md.
