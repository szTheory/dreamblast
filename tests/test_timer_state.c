/* Phase 13 timer suite: TMU0 and its underflow interrupt, observed only through the public API.
 * Guest words are hand-assembled from the SH7750 Hardware Manual (R01UH0456EJ0702 Rev. 7.02)
 * encoding tables and the forms the scene profile already decodes, never from assembler or
 * compiler output. Expected values are literal constants (literal-file ids in comments, from
 * tests/fixtures/sh4/timer_literals.json), not Core macros. Observations come from guest stores
 * into scene RAM and from host single-stepping; db_snapshot carries no timer or system
 * registers and db_read_memory refuses the P4 window by design.
 *
 * The time model under test is a declared synthetic one, not a hardware timing claim: Pck is
 * Iclk/4 and one Iclk is one retired instruction, so TCNT0 decrements once per 16 retired
 * instructions at TPSC /4. Groups are selected with --group NAME and each prints "GROUP NAME pass
 * checks=N" with its counted passing checks; with no argument every group runs in order and the
 * final PASS line is printed only when every group passed. Guests used by one group only are
 * suite_timer_*_words arrays; a variant patches named data halfwords, never instruction words,
 * except the two controls that replace one handler word. */
#include "dreamblast/dreamblast.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *current_group = "none";
static const char *current_row = "";
static unsigned checks;

/* Every CHECK that passes is counted; a group prints the count on its GROUP line. A failure names the
 * group and the row under test first, so the first stderr line says which group saw it. */
#define CHECK(condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "FAIL group=%s row=%s %s:%d: %s\n", current_group, current_row, __FILE__, __LINE__, #condition); \
        return 1; \
    } \
    ++checks; \
} while (0)

#define SUITE_ENTRY UINT32_C(0x8C010000)
#define SUITE_MAILBOX UINT32_C(0x8C020000)
#define SUITE_SENTINEL UINT32_C(0xD0C0FFEE)
#define SUITE_DIGEST_SIZE UINT32_C(0x20000)
#define MAILBOX_WORDS 16U
#define MAILBOX_SENTINEL_INDEX 15U
#define MAILBOX_ENTRIES_INDEX 0U
#define MAILBOX_END_SR_INDEX 9U
#define MAILBOX_END_IPRA_INDEX 10U
#define MAILBOX_END_TCR_INDEX 11U
#define TRACER_BUDGET 400U
#define TRACER_STORE_PC UINT32_C(0x8C01002E)
#define TRACER_HANDLER_SECOND_PC UINT32_C(0x8C010402)
#define TRACER_VBR UINT32_C(0x8C00FE00)
#define TRACER_IMAGE_LIMIT 0x600U
#define TRACER_VBR_LOW_INDEX 44U
#define TRACER_VBR_HIGH_INDEX 45U
#define CONTROL_SHORT_BUDGET 10U
#define TRACER_SPC UINT32_C(0x8C010032)
#define TRACER_RTE_PC UINT32_C(0x8C010446)
#define TRACER_SR_LOW_INDEX 60U
#define TRACER_SR_HIGH_INDEX 61U
#define TRACER_CLEAR_STORE_INDEX 537U

/* Layout: main program and literal pool in words 0-63, zero gap, handler at word 512 (byte
 * 0x400: VBR 0x8C00FE00 plus 0x600 is 0x8C010400), handler literal pool at word 550. The image
 * is shorter than 0x600 bytes, so RAM at 0x8C010600 stays zero after db_load. Registers: R8-R14
 * are shared, R0-R7 are banked (bank 0 in the main program, bank 1 in the handler).
 *   Main: R8 = VBR then scratch, R9 = mailbox, R10 = IPRA, R11 = TCOR0, R12 = TCNT0,
 *   R13 = TCR0, R14 = TSTR addresses; LDC R8,VBR; MOV.W 0x8000 to IPRA (the first P4 access);
 *   TCOR0 = TCNT0 = 3; TCR0 = 0x0020 (UNIE, TPSC /4); LDC SR with 0x40000070 (MD, IMASK 7);
 *   TCNT0 read before the first decrement -> M[14]; bank-0 R1 = 0x5A; MOV.B 1 to TSTR at word 23
 *   (retired index s); wait loop DT R3 / BF/S / NOP, 39 iterations; MOV.B 0 to TSTR; end-of-wait
 *   stores STC SR, IPRA, TCR0, TCNT0 and bank-0 R1 -> M[9..13]; sentinel -> M[15]; BRA self.
 *   Handler (own constants through MOV.L @(disp,PC) because R0-R7 are bank 1): M[0] counts
 *   entries; on the first entry it stores INTEVT, SPC, SSR, SGR, SR, its own R1 and TCR0 -> M[1..7];
 *   on every entry it clears UNF by writing 0x0020 to TCR0 and stores TCR0 -> M[8]; when the
 *   counter reaches 3 it parks in a BRA-to-self loop (never reached in the positive run); RTE
 *   with a NOP slot. */
static const uint16_t case_timer_tracer_words[] = {
    UINT16_C(0xD815), /* core:mov-l-pcrel | mov.l .+88,r8 */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */
    UINT16_C(0xD915), /* core:mov-l-pcrel | mov.l .+88,r9 */
    UINT16_C(0xDA16), /* core:mov-l-pcrel | mov.l .+90,r10 */
    UINT16_C(0xD816), /* core:mov-l-pcrel | mov.l .+92,r8 */
    UINT16_C(0x2A81), /* core:mov-w-store | mov.w r8,@r10 */
    UINT16_C(0xDB16), /* core:mov-l-pcrel | mov.l .+92,r11 */
    UINT16_C(0xDC17), /* core:mov-l-pcrel | mov.l .+94,r12 */
    UINT16_C(0xDD17), /* core:mov-l-pcrel | mov.l .+96,r13 */
    UINT16_C(0xDE18), /* core:mov-l-pcrel | mov.l .+98,r14 */
    UINT16_C(0xE203), /* core:mov-imm | mov #3,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE820), /* core:mov-imm | mov #32,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xD416), /* core:mov-l-pcrel | mov.l .+90,r4 */
    UINT16_C(0x440E), /* ldc-sr | ldc r4,sr */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x195E), /* core:mov-l-disp-store | mov.l r5,@(56,r9) */
    UINT16_C(0xE15A), /* core:mov-imm | mov #90,r1 */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0xE327), /* core:mov-imm | mov #39,r3 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8FFD), /* core:bf-s | bf/s .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0x0002), /* stc-sr | stc sr,r0 */
    UINT16_C(0x1909), /* core:mov-l-disp-store | mov.l r0,@(36,r9) */
    UINT16_C(0x65A1), /* core:mov-w-load | mov.w @r10,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x195A), /* core:mov-l-disp-store | mov.l r5,@(40,r9) */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x195B), /* core:mov-l-disp-store | mov.l r5,@(44,r9) */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x195C), /* core:mov-l-disp-store | mov.l r5,@(48,r9) */
    UINT16_C(0x191D), /* core:mov-l-disp-store | mov.l r1,@(52,r9) */
    UINT16_C(0xD00B), /* core:mov-l-pcrel | mov.l .+46,r0 */
    UINT16_C(0x190F), /* core:mov-l-disp-store | mov.l r0,@(60,r9) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0xFE00), /* data:vbr-lo | .word 0xFE00 */
    UINT16_C(0x8C00), /* data:vbr-hi | .word 0x8C00 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:ipra-address-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:ipra-address-hi | .word 0xFFD0 */
    UINT16_C(0x8000), /* data:ipra-value-lo | .word 0x8000 */
    UINT16_C(0x0000), /* data:ipra-value-hi | .word 0x0000 */
    UINT16_C(0x0008), /* data:tcor0-address-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:tcor0-address-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:tcnt0-address-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:tcnt0-address-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:tcr0-address-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:tcr0-address-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:tstr-address-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:tstr-address-hi | .word 0xFFD8 */
    UINT16_C(0x0070), /* data:sr-imask7-md1-lo | .word 0x0070 */
    UINT16_C(0x4000), /* data:sr-imask7-md1-hi | .word 0x4000 */
    UINT16_C(0xFFEE), /* data:sentinel-lo | .word 0xFFEE */
    UINT16_C(0xD0C0), /* data:sentinel-hi | .word 0xD0C0 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0xD012), /* core:mov-l-pcrel | mov.l .+76,r0 */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0x7201), /* core:add-imm | add #1,r2 */
    UINT16_C(0x2022), /* core:mov-l-store | mov.l r2,@r0 */
    UINT16_C(0x72FF), /* core:add-imm | add #-1,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B0F), /* core:bf | bf .+34 */
    UINT16_C(0xD310), /* core:mov-l-pcrel | mov.l .+66,r3 */
    UINT16_C(0x6332), /* core:mov-l-load | mov.l @r3,r3 */
    UINT16_C(0x1031), /* core:mov-l-disp-store | mov.l r3,@(4,r0) */
    UINT16_C(0x0342), /* stc-spc | stc spc,r3 */
    UINT16_C(0x1032), /* core:mov-l-disp-store | mov.l r3,@(8,r0) */
    UINT16_C(0x0332), /* stc-ssr | stc ssr,r3 */
    UINT16_C(0x1033), /* core:mov-l-disp-store | mov.l r3,@(12,r0) */
    UINT16_C(0x033A), /* stc-sgr | stc sgr,r3 */
    UINT16_C(0x1034), /* core:mov-l-disp-store | mov.l r3,@(16,r0) */
    UINT16_C(0x0302), /* stc-sr | stc sr,r3 */
    UINT16_C(0x1035), /* core:mov-l-disp-store | mov.l r3,@(20,r0) */
    UINT16_C(0x1016), /* core:mov-l-disp-store | mov.l r1,@(24,r0) */
    UINT16_C(0xD30B), /* core:mov-l-pcrel | mov.l .+46,r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1047), /* core:mov-l-disp-store | mov.l r4,@(28,r0) */
    UINT16_C(0xD309), /* core:mov-l-pcrel | mov.l .+38,r3 */
    UINT16_C(0xE520), /* core:mov-imm | mov #32,r5 */
    UINT16_C(0x2351), /* core:mov-w-store | mov.w r5,@r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1048), /* core:mov-l-disp-store | mov.l r4,@(32,r0) */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0x72FD), /* core:add-imm | add #-3,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B01), /* core:bf | bf .+6 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x002B), /* rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x0028), /* data:intevt-address-lo | .word 0x0028 */
    UINT16_C(0xFF00), /* data:intevt-address-hi | .word 0xFF00 */
    UINT16_C(0x0010), /* data:tcr0-address-lo | .word 0x0010 */
    UINT16_C(0xFFD8) /* data:tcr0-address-hi | .word 0xFFD8 */
};
#define TRACER_WORD_COUNT (sizeof(case_timer_tracer_words) / sizeof(case_timer_tracer_words[0]))

typedef struct timer_field {
    const char *name;
    unsigned index;
    uint32_t value;
} timer_field;

/* Literal expectations, derived by hand from the listing and timer_literals.json (never from a
 * run). Index = mailbox word. Positions are retired-instruction indices: the TSTR store is
 * index 23, so counting starts at 24; the first underflow is due at 24 + 16 * (3 + 1) = 88 and
 * the second at 88 + 64 = 152. */
static const timer_field suite_timer_tracer_expected[] = {
    {"entries", 0U, UINT32_C(0x00000002)}, /* derived: tracer-entries (two underflows are taken, the timer is stopped before the third at 216) */
    {"intevt", 1U, UINT32_C(0x00000400)}, /* tuni0-code-vector */
    {"spc", 2U, UINT32_C(0x8C010032)}, /* derived: tracer-spc (the due boundary 88 is wait-loop position 64, the BF/S at word 25) */
    {"ssr", 3U, UINT32_C(0x40000070)}, /* derived: tracer-ssr (SR as loaded, MD 1 IMASK 7, T 0 because the DT at index 87 left R3 nonzero) */
    {"sgr", 4U, UINT32_C(0x8CFFFFFC)}, /* derived: tracer-sgr (R15 is the initial stack and the guest never writes it) */
    {"handler_sr", 5U, UINT32_C(0x70000071)}, /* derived: tracer-handler-sr (SSR plus MD, RB and BL with IMASK unchanged, and T 1 from the handler's own TST of the zero first-entry count) */
    {"handler_r1", 6U, UINT32_C(0x00000000)}, /* derived: tracer-handler-r1 (bank 1 is zeroed at reset and the handler never writes R1) */
    {"tcr_unf_set", 7U, UINT32_C(0x00000120)}, /* derived: tracer-tcr-unf-set (UNF bit 8 and UNIE bit 5) */
    {"tcr_unf_cleared", 8U, UINT32_C(0x00000020)}, /* derived: tracer-tcr-unf-cleared (the handler writes 0 to UNF) */
    {"end_sr", 9U, UINT32_C(0x40000071)}, /* derived: tracer-end-sr (RTE restored SR 0x40000070 and the last DT left T 1) */
    {"end_ipra", 10U, UINT32_C(0x00008000)}, /* derived: tracer-end-ipra (stored as written, read through MOV.W and EXTU.W) */
    {"end_tcr", 11U, UINT32_C(0x00000020)}, /* derived: tracer-end-tcr (UNF cleared by both handlers, no third underflow) */
    {"end_tcnt", 12U, UINT32_C(0x00000001)}, /* derived: tracer-end-tcnt (frozen at the stop store, index 195: 3 - floor((195 - 152) / 16) = 1) */
    {"bank0_r1", 13U, UINT32_C(0x0000005A)}, /* derived: tracer-bank0-r1 (bank 0 R1 survives both entries because RTE restores the bank) */
    {"tcnt_before_start", 14U, UINT32_C(0x00000003)}, /* derived: tcnt-read-pre-decrement (TCNT0 was written 3 and STR0 is still 0, so a read sees the written value) */
};
#define TRACER_FIELD_COUNT (sizeof(suite_timer_tracer_expected) / sizeof(suite_timer_tracer_expected[0]))

#define TRACER_EXPECTED_ENTRIES UINT32_C(2)
#define TRACER_EXPECTED_DELTA UINT32_C(0x40) /* first-underflow: index 88 minus (23 + 1) */
#define TRACER_EXPECTED_PERIOD UINT32_C(0x40) /* period-tcor-plus-1: 16 * (3 + 1) */

static const char *const stop_names[] = {
    "DB_STOP_BUDGET", "DB_STOP_UNSUPPORTED_OPCODE", "DB_STOP_FETCH_FAULT", "DB_STOP_STORE_FAULT",
    "DB_STOP_LOAD_FAULT", "DB_STOP_ILLEGAL_SLOT", "DB_STOP_MAPLE_FAULT", "DB_STOP_AICA_FAULT",
    "DB_STOP_PROGRAM_RETURN", "DB_STOP_SERIAL_FULL", "DB_STOP_BIOS_VECTOR", "DB_STOP_BL1_EXCEPTION"
};

/* Parametric drive guest. Registers: R9 = mailbox, R10-R14 = IPRA, TCOR0, TCNT0, TCR0 and TSTR addresses; every parameter is a 32-bit
 * pool entry (two data halfwords named by label), so a variant only patches data. Handler at word 128 (byte 0x100),
 * reached through VBR 0x8C00FB00 + 0x600; it counts entries in M[0] and stores the first entry's INTEVT, SPC, SSR,
 * SGR, SR (read as the first handler instruction) and R1 in M[1..6], TCR0 before and after its UNF clear in M[7] and M[8]. Main: M[9] SR, M[10] IPRA,
 * M[11] TCR0, M[12] TCNT0 after the wait and the stop, M[15] sentinel. */
static const uint16_t suite_timer_drive_words[] = {
    UINT16_C(0xD818), /* core:mov-l-pcrel | mov.l .+100,r8 */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */
    UINT16_C(0xD918), /* core:mov-l-pcrel | mov.l .+100,r9 */
    UINT16_C(0xDA19), /* core:mov-l-pcrel | mov.l .+102,r10 */
    UINT16_C(0xDB19), /* core:mov-l-pcrel | mov.l .+104,r11 */
    UINT16_C(0xDC1A), /* core:mov-l-pcrel | mov.l .+106,r12 */
    UINT16_C(0xDD1A), /* core:mov-l-pcrel | mov.l .+108,r13 */
    UINT16_C(0xDE1B), /* core:mov-l-pcrel | mov.l .+110,r14 */
    UINT16_C(0xD81B), /* core:mov-l-pcrel | mov.l .+112,r8 */
    UINT16_C(0x2A81), /* core:mov-w-store | mov.w r8,@r10 */
    UINT16_C(0xD21B), /* core:mov-l-pcrel | mov.l .+112,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xD21B), /* core:mov-l-pcrel | mov.l .+112,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xD81B), /* core:mov-l-pcrel | mov.l .+112,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xD41B), /* core:mov-l-pcrel | mov.l .+112,r4 */
    UINT16_C(0x440E), /* ldc-sr | ldc r4,sr */
    UINT16_C(0xD61B), /* core:mov-l-pcrel | mov.l .+112,r6 */
    UINT16_C(0xD31C), /* core:mov-l-pcrel | mov.l .+114,r3 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8FFD), /* core:bf-s | bf/s .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xD81A), /* core:mov-l-pcrel | mov.l .+108,r8 */
    UINT16_C(0x2A81), /* core:mov-w-store | mov.w r8,@r10 */
    UINT16_C(0xD81A), /* core:mov-l-pcrel | mov.l .+108,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xD41A), /* core:mov-l-pcrel | mov.l .+108,r4 */
    UINT16_C(0x440E), /* ldc-sr | ldc r4,sr */
    UINT16_C(0xD31A), /* core:mov-l-pcrel | mov.l .+108,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8FFD), /* core:bf-s | bf/s .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0x0002), /* stc-sr | stc sr,r0 */
    UINT16_C(0x1909), /* core:mov-l-disp-store | mov.l r0,@(36,r9) */
    UINT16_C(0x65A1), /* core:mov-w-load | mov.w @r10,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x195A), /* core:mov-l-disp-store | mov.l r5,@(40,r9) */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x195B), /* core:mov-l-disp-store | mov.l r5,@(44,r9) */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x195C), /* core:mov-l-disp-store | mov.l r5,@(48,r9) */
    UINT16_C(0xD013), /* core:mov-l-pcrel | mov.l .+80,r0 */
    UINT16_C(0x190F), /* core:mov-l-disp-store | mov.l r0,@(60,r9) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xFB00), /* data:P_VBR-lo | .word 0xFB00 */
    UINT16_C(0x8C00), /* data:P_VBR-hi | .word 0x8C00 */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:P_IPRA_A-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:P_IPRA_A-hi | .word 0xFFD0 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0x8000), /* data:P_IPRA1-lo | .word 0x8000 */
    UINT16_C(0x0000), /* data:P_IPRA1-hi | .word 0x0000 */
    UINT16_C(0x0003), /* data:P_TCOR-lo | .word 0x0003 */
    UINT16_C(0x0000), /* data:P_TCOR-hi | .word 0x0000 */
    UINT16_C(0x0003), /* data:P_TCNT-lo | .word 0x0003 */
    UINT16_C(0x0000), /* data:P_TCNT-hi | .word 0x0000 */
    UINT16_C(0x0020), /* data:P_TCR1-lo | .word 0x0020 */
    UINT16_C(0x0000), /* data:P_TCR1-hi | .word 0x0000 */
    UINT16_C(0x0070), /* data:P_SR1-lo | .word 0x0070 */
    UINT16_C(0x4000), /* data:P_SR1-hi | .word 0x4000 */
    UINT16_C(0x0001), /* data:P_TSTR1-lo | .word 0x0001 */
    UINT16_C(0x0000), /* data:P_TSTR1-hi | .word 0x0000 */
    UINT16_C(0x0027), /* data:P_WAIT1-lo | .word 0x0027 */
    UINT16_C(0x0000), /* data:P_WAIT1-hi | .word 0x0000 */
    UINT16_C(0x8000), /* data:P_IPRA2-lo | .word 0x8000 */
    UINT16_C(0x0000), /* data:P_IPRA2-hi | .word 0x0000 */
    UINT16_C(0x0120), /* data:P_TCR2-lo | .word 0x0120 */
    UINT16_C(0x0000), /* data:P_TCR2-hi | .word 0x0000 */
    UINT16_C(0x0070), /* data:P_SR2-lo | .word 0x0070 */
    UINT16_C(0x4000), /* data:P_SR2-hi | .word 0x4000 */
    UINT16_C(0x0001), /* data:P_WAIT2-lo | .word 0x0001 */
    UINT16_C(0x0000), /* data:P_WAIT2-hi | .word 0x0000 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0), /* data:P_SENT-hi | .word 0xD0C0 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0602), /* stc-sr | stc sr,r6 */
    UINT16_C(0xD012), /* core:mov-l-pcrel | mov.l .+74,r0 */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0x7201), /* core:add-imm | add #1,r2 */
    UINT16_C(0x2022), /* core:mov-l-store | mov.l r2,@r0 */
    UINT16_C(0x72FF), /* core:add-imm | add #-1,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B0E), /* core:bf | bf .+32 */
    UINT16_C(0xD30F), /* core:mov-l-pcrel | mov.l .+64,r3 */
    UINT16_C(0x6332), /* core:mov-l-load | mov.l @r3,r3 */
    UINT16_C(0x1031), /* core:mov-l-disp-store | mov.l r3,@(4,r0) */
    UINT16_C(0x0342), /* stc-spc | stc spc,r3 */
    UINT16_C(0x1032), /* core:mov-l-disp-store | mov.l r3,@(8,r0) */
    UINT16_C(0x0332), /* stc-ssr | stc ssr,r3 */
    UINT16_C(0x1033), /* core:mov-l-disp-store | mov.l r3,@(12,r0) */
    UINT16_C(0x033A), /* stc-sgr | stc sgr,r3 */
    UINT16_C(0x1034), /* core:mov-l-disp-store | mov.l r3,@(16,r0) */
    UINT16_C(0x1065), /* core:mov-l-disp-store | mov.l r6,@(20,r0) */
    UINT16_C(0x1016), /* core:mov-l-disp-store | mov.l r1,@(24,r0) */
    UINT16_C(0xD30B), /* core:mov-l-pcrel | mov.l .+46,r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1047), /* core:mov-l-disp-store | mov.l r4,@(28,r0) */
    UINT16_C(0xD309), /* core:mov-l-pcrel | mov.l .+38,r3 */
    UINT16_C(0xD509), /* core:mov-l-pcrel | mov.l .+40,r5 */
    UINT16_C(0x2351), /* core:mov-w-store | mov.w r5,@r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1048), /* core:mov-l-disp-store | mov.l r4,@(32,r0) */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0xD307), /* core:mov-l-pcrel | mov.l .+32,r3 */
    UINT16_C(0x323C), /* core:add | add r3,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B01), /* core:bf | bf .+6 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x002B), /* rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:H_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:H_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0028), /* data:H_INTEVT-lo | .word 0x0028 */
    UINT16_C(0xFF00), /* data:H_INTEVT-hi | .word 0xFF00 */
    UINT16_C(0x0010), /* data:H_TCR-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:H_TCR-hi | .word 0xFFD8 */
    UINT16_C(0x0020), /* data:H_CLEAR-lo | .word 0x0020 */
    UINT16_C(0x0000), /* data:H_CLEAR-hi | .word 0x0000 */
    UINT16_C(0xFF9D), /* data:H_NPARK-lo | .word 0xFF9D */
    UINT16_C(0xFFFF) /* data:H_NPARK-hi | .word 0xFFFF */
};

#define DRIVE_WORDS (sizeof(suite_timer_drive_words) / sizeof(suite_timer_drive_words[0]))

#define DRIVE_I_VBR 50U

#define DRIVE_I_IPRA1 64U

#define DRIVE_I_TCOR 66U

#define DRIVE_I_TCNT 68U

#define DRIVE_I_TCR1 70U

#define DRIVE_I_SR1 72U

#define DRIVE_I_TSTR1 74U

#define DRIVE_I_WAIT1 76U

#define DRIVE_I_IPRA2 78U

#define DRIVE_I_TCR2 80U

#define DRIVE_I_SR2 82U

#define DRIVE_I_WAIT2 84U

#define DRIVE_I_H_CLEAR 172U

#define DRIVE_STORE_PC UINT32_C(0x8C010028)

#define HANDLER_SECOND_PC UINT32_C(0x8C010102)

#define HANDLER_RTE_PC UINT32_C(0x8C010148)

#define DRIVE_VBR UINT32_C(0x8C00FB00)

/* Slot guest: TCNT0 = 1 and TCOR0 = 10 at /4 with IPRA level 8 and IMASK 7, so the first underflow is due at the
 * anchor plus 32. After the TSTR store (index s) 31 filler instructions place the BRA at s + 32 and its delay slot, a
 * TCR0 store of 0x0120, at s + 33, which is the due boundary. Same handler and mailbox layout as the drive guest. */
static const uint16_t suite_timer_slot_bra_words[] = {
    UINT16_C(0xD817), /* core:mov-l-pcrel | mov.l .+96,r8 */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */
    UINT16_C(0xD917), /* core:mov-l-pcrel | mov.l .+96,r9 */
    UINT16_C(0xDA18), /* core:mov-l-pcrel | mov.l .+98,r10 */
    UINT16_C(0xDB18), /* core:mov-l-pcrel | mov.l .+100,r11 */
    UINT16_C(0xDC19), /* core:mov-l-pcrel | mov.l .+102,r12 */
    UINT16_C(0xDD19), /* core:mov-l-pcrel | mov.l .+104,r13 */
    UINT16_C(0xDE1A), /* core:mov-l-pcrel | mov.l .+106,r14 */
    UINT16_C(0xD81A), /* core:mov-l-pcrel | mov.l .+108,r8 */
    UINT16_C(0x2A81), /* core:mov-w-store | mov.w r8,@r10 */
    UINT16_C(0xE20A), /* core:mov-imm | mov #10,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xE201), /* core:mov-imm | mov #1,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xD818), /* core:mov-l-pcrel | mov.l .+100,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xD418), /* core:mov-l-pcrel | mov.l .+100,r4 */
    UINT16_C(0xD519), /* core:mov-l-pcrel | mov.l .+102,r5 */
    UINT16_C(0x450E), /* ldc-sr | ldc r5,sr */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0xE30E), /* core:mov-imm | mov #14,r3 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xA002), /* core:bra | bra .+8 */
    UINT16_C(0x2D41), /* core:mov-w-store | mov.w r4,@r13 */
    UINT16_C(0x0000), /* data:skip-a | .word 0x0000 */
    UINT16_C(0x0000), /* data:skip-b | .word 0x0000 */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0x0002), /* stc-sr | stc sr,r0 */
    UINT16_C(0x1909), /* core:mov-l-disp-store | mov.l r0,@(36,r9) */
    UINT16_C(0x65A1), /* core:mov-w-load | mov.w @r10,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x195A), /* core:mov-l-disp-store | mov.l r5,@(40,r9) */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x195B), /* core:mov-l-disp-store | mov.l r5,@(44,r9) */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x195C), /* core:mov-l-disp-store | mov.l r5,@(48,r9) */
    UINT16_C(0xD00D), /* core:mov-l-pcrel | mov.l .+54,r0 */
    UINT16_C(0x190F), /* core:mov-l-disp-store | mov.l r0,@(60,r9) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0xFB00), /* data:P_VBR-lo | .word 0xFB00 */
    UINT16_C(0x8C00), /* data:P_VBR-hi | .word 0x8C00 */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:P_IPRA_A-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:P_IPRA_A-hi | .word 0xFFD0 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0x8000), /* data:P_IPRA-lo | .word 0x8000 */
    UINT16_C(0x0000), /* data:P_IPRA-hi | .word 0x0000 */
    UINT16_C(0x0020), /* data:P_TCR-lo | .word 0x0020 */
    UINT16_C(0x0000), /* data:P_TCR-hi | .word 0x0000 */
    UINT16_C(0x0120), /* data:P_TCR_SLOT-lo | .word 0x0120 */
    UINT16_C(0x0000), /* data:P_TCR_SLOT-hi | .word 0x0000 */
    UINT16_C(0x0070), /* data:P_SR-lo | .word 0x0070 */
    UINT16_C(0x4000), /* data:P_SR-hi | .word 0x4000 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0), /* data:P_SENT-hi | .word 0xD0C0 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0602), /* stc-sr | stc sr,r6 */
    UINT16_C(0xD012), /* core:mov-l-pcrel | mov.l .+74,r0 */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0x7201), /* core:add-imm | add #1,r2 */
    UINT16_C(0x2022), /* core:mov-l-store | mov.l r2,@r0 */
    UINT16_C(0x72FF), /* core:add-imm | add #-1,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B0E), /* core:bf | bf .+32 */
    UINT16_C(0xD30F), /* core:mov-l-pcrel | mov.l .+64,r3 */
    UINT16_C(0x6332), /* core:mov-l-load | mov.l @r3,r3 */
    UINT16_C(0x1031), /* core:mov-l-disp-store | mov.l r3,@(4,r0) */
    UINT16_C(0x0342), /* stc-spc | stc spc,r3 */
    UINT16_C(0x1032), /* core:mov-l-disp-store | mov.l r3,@(8,r0) */
    UINT16_C(0x0332), /* stc-ssr | stc ssr,r3 */
    UINT16_C(0x1033), /* core:mov-l-disp-store | mov.l r3,@(12,r0) */
    UINT16_C(0x033A), /* stc-sgr | stc sgr,r3 */
    UINT16_C(0x1034), /* core:mov-l-disp-store | mov.l r3,@(16,r0) */
    UINT16_C(0x1065), /* core:mov-l-disp-store | mov.l r6,@(20,r0) */
    UINT16_C(0x1016), /* core:mov-l-disp-store | mov.l r1,@(24,r0) */
    UINT16_C(0xD30B), /* core:mov-l-pcrel | mov.l .+46,r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1047), /* core:mov-l-disp-store | mov.l r4,@(28,r0) */
    UINT16_C(0xD309), /* core:mov-l-pcrel | mov.l .+38,r3 */
    UINT16_C(0xD509), /* core:mov-l-pcrel | mov.l .+40,r5 */
    UINT16_C(0x2351), /* core:mov-w-store | mov.w r5,@r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1048), /* core:mov-l-disp-store | mov.l r4,@(32,r0) */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0xD307), /* core:mov-l-pcrel | mov.l .+32,r3 */
    UINT16_C(0x323C), /* core:add | add r3,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B01), /* core:bf | bf .+6 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x002B), /* rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:H_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:H_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0028), /* data:H_INTEVT-lo | .word 0x0028 */
    UINT16_C(0xFF00), /* data:H_INTEVT-hi | .word 0xFF00 */
    UINT16_C(0x0010), /* data:H_TCR-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:H_TCR-hi | .word 0xFFD8 */
    UINT16_C(0x0020), /* data:H_CLEAR-lo | .word 0x0020 */
    UINT16_C(0x0000), /* data:H_CLEAR-hi | .word 0x0000 */
    UINT16_C(0xFF9D), /* data:H_NPARK-lo | .word 0xFF9D */
    UINT16_C(0xFFFF) /* data:H_NPARK-hi | .word 0xFFFF */
};

/* Slot guest: TCNT0 = 1 and TCOR0 = 10 at /4 with IPRA level 8 and IMASK 7, so the first underflow is due at the
 * anchor plus 32. After the TSTR store (index s) 31 filler instructions place the BF/S (T 0, taken) at s + 32 and its delay slot, a
 * TCR0 store of 0x0120, at s + 33, which is the due boundary. Same handler and mailbox layout as the drive guest. */
static const uint16_t suite_timer_slot_bfs_words[] = {
    UINT16_C(0xD817), /* core:mov-l-pcrel | mov.l .+96,r8 */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */
    UINT16_C(0xD917), /* core:mov-l-pcrel | mov.l .+96,r9 */
    UINT16_C(0xDA18), /* core:mov-l-pcrel | mov.l .+98,r10 */
    UINT16_C(0xDB18), /* core:mov-l-pcrel | mov.l .+100,r11 */
    UINT16_C(0xDC19), /* core:mov-l-pcrel | mov.l .+102,r12 */
    UINT16_C(0xDD19), /* core:mov-l-pcrel | mov.l .+104,r13 */
    UINT16_C(0xDE1A), /* core:mov-l-pcrel | mov.l .+106,r14 */
    UINT16_C(0xD81A), /* core:mov-l-pcrel | mov.l .+108,r8 */
    UINT16_C(0x2A81), /* core:mov-w-store | mov.w r8,@r10 */
    UINT16_C(0xE20A), /* core:mov-imm | mov #10,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xE201), /* core:mov-imm | mov #1,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xD818), /* core:mov-l-pcrel | mov.l .+100,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xD418), /* core:mov-l-pcrel | mov.l .+100,r4 */
    UINT16_C(0xD519), /* core:mov-l-pcrel | mov.l .+102,r5 */
    UINT16_C(0x450E), /* ldc-sr | ldc r5,sr */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0xE30E), /* core:mov-imm | mov #14,r3 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x2998), /* core:tst | tst r9,r9 */
    UINT16_C(0x8F02), /* core:bf-s | bf/s .+8 */
    UINT16_C(0x2D41), /* core:mov-w-store | mov.w r4,@r13 */
    UINT16_C(0x0000), /* data:skip-a | .word 0x0000 */
    UINT16_C(0x0000), /* data:skip-b | .word 0x0000 */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0x0002), /* stc-sr | stc sr,r0 */
    UINT16_C(0x1909), /* core:mov-l-disp-store | mov.l r0,@(36,r9) */
    UINT16_C(0x65A1), /* core:mov-w-load | mov.w @r10,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x195A), /* core:mov-l-disp-store | mov.l r5,@(40,r9) */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x195B), /* core:mov-l-disp-store | mov.l r5,@(44,r9) */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x195C), /* core:mov-l-disp-store | mov.l r5,@(48,r9) */
    UINT16_C(0xD00D), /* core:mov-l-pcrel | mov.l .+54,r0 */
    UINT16_C(0x190F), /* core:mov-l-disp-store | mov.l r0,@(60,r9) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0xFB00), /* data:P_VBR-lo | .word 0xFB00 */
    UINT16_C(0x8C00), /* data:P_VBR-hi | .word 0x8C00 */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:P_IPRA_A-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:P_IPRA_A-hi | .word 0xFFD0 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0x8000), /* data:P_IPRA-lo | .word 0x8000 */
    UINT16_C(0x0000), /* data:P_IPRA-hi | .word 0x0000 */
    UINT16_C(0x0020), /* data:P_TCR-lo | .word 0x0020 */
    UINT16_C(0x0000), /* data:P_TCR-hi | .word 0x0000 */
    UINT16_C(0x0120), /* data:P_TCR_SLOT-lo | .word 0x0120 */
    UINT16_C(0x0000), /* data:P_TCR_SLOT-hi | .word 0x0000 */
    UINT16_C(0x0070), /* data:P_SR-lo | .word 0x0070 */
    UINT16_C(0x4000), /* data:P_SR-hi | .word 0x4000 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0), /* data:P_SENT-hi | .word 0xD0C0 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0602), /* stc-sr | stc sr,r6 */
    UINT16_C(0xD012), /* core:mov-l-pcrel | mov.l .+74,r0 */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0x7201), /* core:add-imm | add #1,r2 */
    UINT16_C(0x2022), /* core:mov-l-store | mov.l r2,@r0 */
    UINT16_C(0x72FF), /* core:add-imm | add #-1,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B0E), /* core:bf | bf .+32 */
    UINT16_C(0xD30F), /* core:mov-l-pcrel | mov.l .+64,r3 */
    UINT16_C(0x6332), /* core:mov-l-load | mov.l @r3,r3 */
    UINT16_C(0x1031), /* core:mov-l-disp-store | mov.l r3,@(4,r0) */
    UINT16_C(0x0342), /* stc-spc | stc spc,r3 */
    UINT16_C(0x1032), /* core:mov-l-disp-store | mov.l r3,@(8,r0) */
    UINT16_C(0x0332), /* stc-ssr | stc ssr,r3 */
    UINT16_C(0x1033), /* core:mov-l-disp-store | mov.l r3,@(12,r0) */
    UINT16_C(0x033A), /* stc-sgr | stc sgr,r3 */
    UINT16_C(0x1034), /* core:mov-l-disp-store | mov.l r3,@(16,r0) */
    UINT16_C(0x1065), /* core:mov-l-disp-store | mov.l r6,@(20,r0) */
    UINT16_C(0x1016), /* core:mov-l-disp-store | mov.l r1,@(24,r0) */
    UINT16_C(0xD30B), /* core:mov-l-pcrel | mov.l .+46,r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1047), /* core:mov-l-disp-store | mov.l r4,@(28,r0) */
    UINT16_C(0xD309), /* core:mov-l-pcrel | mov.l .+38,r3 */
    UINT16_C(0xD509), /* core:mov-l-pcrel | mov.l .+40,r5 */
    UINT16_C(0x2351), /* core:mov-w-store | mov.w r5,@r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1048), /* core:mov-l-disp-store | mov.l r4,@(32,r0) */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0xD307), /* core:mov-l-pcrel | mov.l .+32,r3 */
    UINT16_C(0x323C), /* core:add | add r3,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B01), /* core:bf | bf .+6 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x002B), /* rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:H_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:H_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0028), /* data:H_INTEVT-lo | .word 0x0028 */
    UINT16_C(0xFF00), /* data:H_INTEVT-hi | .word 0xFF00 */
    UINT16_C(0x0010), /* data:H_TCR-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:H_TCR-hi | .word 0xFFD8 */
    UINT16_C(0x0020), /* data:H_CLEAR-lo | .word 0x0020 */
    UINT16_C(0x0000), /* data:H_CLEAR-hi | .word 0x0000 */
    UINT16_C(0xFF9D), /* data:H_NPARK-lo | .word 0xFF9D */
    UINT16_C(0xFFFF) /* data:H_NPARK-hi | .word 0xFFFF */
};

#define SLOT_STORE_PC UINT32_C(0x8C01002A)

#define SLOT_TARGET UINT32_C(0x8C01003E)

/* Jump guest: same setup as the slot guest, but R5 holds 0x10000000 and a JMP at s + 31 has its delay slot at s + 32, so
 * the retired count equals the due boundary exactly when the pc has become an unfetchable address. */
static const uint16_t suite_timer_jump_words[] = {
    UINT16_C(0xD80E), /* core:mov-l-pcrel | mov.l .+60,r8 */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */
    UINT16_C(0xD90E), /* core:mov-l-pcrel | mov.l .+60,r9 */
    UINT16_C(0xDA0F), /* core:mov-l-pcrel | mov.l .+62,r10 */
    UINT16_C(0xDB0F), /* core:mov-l-pcrel | mov.l .+64,r11 */
    UINT16_C(0xDC10), /* core:mov-l-pcrel | mov.l .+66,r12 */
    UINT16_C(0xDD10), /* core:mov-l-pcrel | mov.l .+68,r13 */
    UINT16_C(0xDE11), /* core:mov-l-pcrel | mov.l .+70,r14 */
    UINT16_C(0xD811), /* core:mov-l-pcrel | mov.l .+72,r8 */
    UINT16_C(0x2A81), /* core:mov-w-store | mov.w r8,@r10 */
    UINT16_C(0xE20A), /* core:mov-imm | mov #10,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xE201), /* core:mov-imm | mov #1,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xD80F), /* core:mov-l-pcrel | mov.l .+64,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xD510), /* core:mov-l-pcrel | mov.l .+68,r5 */
    UINT16_C(0xD40F), /* core:mov-l-pcrel | mov.l .+62,r4 */
    UINT16_C(0x440E), /* ldc-sr | ldc r4,sr */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0xE30E), /* core:mov-imm | mov #14,r3 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x452B), /* core:jmp | jmp @r5 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xFB00), /* data:P_VBR-lo | .word 0xFB00 */
    UINT16_C(0x8C00), /* data:P_VBR-hi | .word 0x8C00 */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:P_IPRA_A-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:P_IPRA_A-hi | .word 0xFFD0 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0x8000), /* data:P_IPRA-lo | .word 0x8000 */
    UINT16_C(0x0000), /* data:P_IPRA-hi | .word 0x0000 */
    UINT16_C(0x0020), /* data:P_TCR-lo | .word 0x0020 */
    UINT16_C(0x0000), /* data:P_TCR-hi | .word 0x0000 */
    UINT16_C(0x0070), /* data:P_SR-lo | .word 0x0070 */
    UINT16_C(0x4000), /* data:P_SR-hi | .word 0x4000 */
    UINT16_C(0x0000), /* data:P_BAD-lo | .word 0x0000 */
    UINT16_C(0x1000), /* data:P_BAD-hi | .word 0x1000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0602), /* stc-sr | stc sr,r6 */
    UINT16_C(0xD012), /* core:mov-l-pcrel | mov.l .+74,r0 */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0x7201), /* core:add-imm | add #1,r2 */
    UINT16_C(0x2022), /* core:mov-l-store | mov.l r2,@r0 */
    UINT16_C(0x72FF), /* core:add-imm | add #-1,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B0E), /* core:bf | bf .+32 */
    UINT16_C(0xD30F), /* core:mov-l-pcrel | mov.l .+64,r3 */
    UINT16_C(0x6332), /* core:mov-l-load | mov.l @r3,r3 */
    UINT16_C(0x1031), /* core:mov-l-disp-store | mov.l r3,@(4,r0) */
    UINT16_C(0x0342), /* stc-spc | stc spc,r3 */
    UINT16_C(0x1032), /* core:mov-l-disp-store | mov.l r3,@(8,r0) */
    UINT16_C(0x0332), /* stc-ssr | stc ssr,r3 */
    UINT16_C(0x1033), /* core:mov-l-disp-store | mov.l r3,@(12,r0) */
    UINT16_C(0x033A), /* stc-sgr | stc sgr,r3 */
    UINT16_C(0x1034), /* core:mov-l-disp-store | mov.l r3,@(16,r0) */
    UINT16_C(0x1065), /* core:mov-l-disp-store | mov.l r6,@(20,r0) */
    UINT16_C(0x1016), /* core:mov-l-disp-store | mov.l r1,@(24,r0) */
    UINT16_C(0xD30B), /* core:mov-l-pcrel | mov.l .+46,r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1047), /* core:mov-l-disp-store | mov.l r4,@(28,r0) */
    UINT16_C(0xD309), /* core:mov-l-pcrel | mov.l .+38,r3 */
    UINT16_C(0xD509), /* core:mov-l-pcrel | mov.l .+40,r5 */
    UINT16_C(0x2351), /* core:mov-w-store | mov.w r5,@r3 */
    UINT16_C(0x6431), /* core:mov-w-load | mov.w @r3,r4 */
    UINT16_C(0x644D), /* core:extu-w | extu.w r4,r4 */
    UINT16_C(0x1048), /* core:mov-l-disp-store | mov.l r4,@(32,r0) */
    UINT16_C(0x6202), /* core:mov-l-load | mov.l @r0,r2 */
    UINT16_C(0xD307), /* core:mov-l-pcrel | mov.l .+32,r3 */
    UINT16_C(0x323C), /* core:add | add r3,r2 */
    UINT16_C(0x2228), /* core:tst | tst r2,r2 */
    UINT16_C(0x8B01), /* core:bf | bf .+6 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x002B), /* rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:H_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:H_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0028), /* data:H_INTEVT-lo | .word 0x0028 */
    UINT16_C(0xFF00), /* data:H_INTEVT-hi | .word 0xFF00 */
    UINT16_C(0x0010), /* data:H_TCR-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:H_TCR-hi | .word 0xFFD8 */
    UINT16_C(0x0020), /* data:H_CLEAR-lo | .word 0x0020 */
    UINT16_C(0x0000), /* data:H_CLEAR-hi | .word 0x0000 */
    UINT16_C(0xFF9D), /* data:H_NPARK-lo | .word 0xFF9D */
    UINT16_C(0xFFFF) /* data:H_NPARK-hi | .word 0xFFFF */
};

#define JUMP_BAD_PC UINT32_C(0x10000000)

/* Count guest (UNIE 0): TCOR0 7, TCNT0 2. After the TSTR store (index s, anchor s + 1) three pairs of back-to-back TCNT0
 * reads (R5 then R6) are taken at offsets from the anchor set by loop counts in the pool: just before and at each tick, so the
 * pairs straddle the first decrement, the first underflow and the first decrement after the reload. Then TCR0 is read and
 * written four ways (UNF set, write 1, write 0, write 1 on a cleared flag). Mailbox M[0..5] pairs, M[6..9] TCR0 reads. */
static const uint16_t suite_timer_count_words[] = {
    UINT16_C(0xD91D), /* core:mov-l-pcrel | mov.l .+120,r9 */
    UINT16_C(0xDB1E), /* core:mov-l-pcrel | mov.l .+122,r11 */
    UINT16_C(0xDC1E), /* core:mov-l-pcrel | mov.l .+124,r12 */
    UINT16_C(0xDD1F), /* core:mov-l-pcrel | mov.l .+126,r13 */
    UINT16_C(0xDE1F), /* core:mov-l-pcrel | mov.l .+128,r14 */
    UINT16_C(0xD221), /* core:mov-l-pcrel | mov.l .+134,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xD221), /* core:mov-l-pcrel | mov.l .+134,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xD821), /* core:mov-l-pcrel | mov.l .+134,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xD322), /* core:mov-l-pcrel | mov.l .+138,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x1950), /* core:mov-l-disp-store | mov.l r5,@(0,r9) */
    UINT16_C(0x1961), /* core:mov-l-disp-store | mov.l r6,@(4,r9) */
    UINT16_C(0xD31F), /* core:mov-l-pcrel | mov.l .+128,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x1952), /* core:mov-l-disp-store | mov.l r5,@(8,r9) */
    UINT16_C(0x1963), /* core:mov-l-disp-store | mov.l r6,@(12,r9) */
    UINT16_C(0xD31C), /* core:mov-l-pcrel | mov.l .+116,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x1954), /* core:mov-l-disp-store | mov.l r5,@(16,r9) */
    UINT16_C(0x1965), /* core:mov-l-disp-store | mov.l r6,@(20,r9) */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x1956), /* core:mov-l-disp-store | mov.l r5,@(24,r9) */
    UINT16_C(0xD813), /* core:mov-l-pcrel | mov.l .+78,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x1957), /* core:mov-l-disp-store | mov.l r5,@(28,r9) */
    UINT16_C(0xD811), /* core:mov-l-pcrel | mov.l .+72,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x1958), /* core:mov-l-disp-store | mov.l r5,@(32,r9) */
    UINT16_C(0xD80E), /* core:mov-l-pcrel | mov.l .+58,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x655D), /* core:extu-w | extu.w r5,r5 */
    UINT16_C(0x1959), /* core:mov-l-disp-store | mov.l r5,@(36,r9) */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xD006), /* core:mov-l-pcrel | mov.l .+28,r0 */
    UINT16_C(0x190F), /* core:mov-l-disp-store | mov.l r0,@(60,r9) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0), /* data:P_SENT-hi | .word 0xD0C0 */
    UINT16_C(0x0007), /* data:P_TCOR-lo | .word 0x0007 */
    UINT16_C(0x0000), /* data:P_TCOR-hi | .word 0x0000 */
    UINT16_C(0x0002), /* data:P_TCNT-lo | .word 0x0002 */
    UINT16_C(0x0000), /* data:P_TCNT-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:P_TCR-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:P_TCR-hi | .word 0x0000 */
    UINT16_C(0x0100), /* data:P_TCRU1-lo | .word 0x0100 */
    UINT16_C(0x0000), /* data:P_TCRU1-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:P_TCRU0-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:P_TCRU0-hi | .word 0x0000 */
    UINT16_C(0x0007), /* data:P_K0-lo | .word 0x0007 */
    UINT16_C(0x0000), /* data:P_K0-hi | .word 0x0000 */
    UINT16_C(0x000D), /* data:P_K1-lo | .word 0x000D */
    UINT16_C(0x0000), /* data:P_K1-hi | .word 0x0000 */
    UINT16_C(0x0005), /* data:P_K2-lo | .word 0x0005 */
    UINT16_C(0x0000) /* data:P_K2-hi | .word 0x0000 */
};

#define COUNT_I_TCR 76U

#define COUNT_I_TCRU1 78U

#define COUNT_I_TCRU0 80U

#define COUNT_I_K0 82U

#define COUNT_I_K1 84U

#define COUNT_I_K2 86U

/* Resync guest: five blocks, each starting a fresh count (TCOR0 100 except where noted) and reading TCNT0 in back-to-back
 * pairs at offsets from the anchor (the instruction after the TSTR store). B1 TCNT0 write while counting. B2 TCOR0 write
 * while counting, then the first underflow. B3 TPSC change. B4 STR0 1 to 0 then 0 to 1. B5 a TSTR write that keeps STR0 and a
 * TCR0 write that only clears UNF. Mailbox M[0..17] pairs, M[31] sentinel (the second half is addressed through R10). */
static const uint16_t suite_timer_resync_words[] = {
    UINT16_C(0xD94E), /* core:mov-l-pcrel | mov.l .+316,r9 */
    UINT16_C(0xDA4F), /* core:mov-l-pcrel | mov.l .+318,r10 */
    UINT16_C(0xDB4F), /* core:mov-l-pcrel | mov.l .+320,r11 */
    UINT16_C(0xDC50), /* core:mov-l-pcrel | mov.l .+322,r12 */
    UINT16_C(0xDD50), /* core:mov-l-pcrel | mov.l .+324,r13 */
    UINT16_C(0xDE51), /* core:mov-l-pcrel | mov.l .+326,r14 */
    UINT16_C(0xE264), /* core:mov-imm | mov #100,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xE214), /* core:mov-imm | mov #20,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE800), /* core:mov-imm | mov #0,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE313), /* core:mov-imm | mov #19,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xE232), /* core:mov-imm | mov #50,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE307), /* core:mov-imm | mov #7,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x1950), /* core:mov-l-disp-store | mov.l r5,@(0,r9) */
    UINT16_C(0x1961), /* core:mov-l-disp-store | mov.l r6,@(4,r9) */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xE264), /* core:mov-imm | mov #100,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xE202), /* core:mov-imm | mov #2,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE800), /* core:mov-imm | mov #0,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE304), /* core:mov-imm | mov #4,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x1952), /* core:mov-l-disp-store | mov.l r5,@(8,r9) */
    UINT16_C(0x1963), /* core:mov-l-disp-store | mov.l r6,@(12,r9) */
    UINT16_C(0xE207), /* core:mov-imm | mov #7,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xE302), /* core:mov-imm | mov #2,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x1954), /* core:mov-l-disp-store | mov.l r5,@(16,r9) */
    UINT16_C(0x1965), /* core:mov-l-disp-store | mov.l r6,@(20,r9) */
    UINT16_C(0xE30A), /* core:mov-imm | mov #10,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x1956), /* core:mov-l-disp-store | mov.l r5,@(24,r9) */
    UINT16_C(0x1967), /* core:mov-l-disp-store | mov.l r6,@(28,r9) */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xE264), /* core:mov-imm | mov #100,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xE228), /* core:mov-imm | mov #40,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE800), /* core:mov-imm | mov #0,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE311), /* core:mov-imm | mov #17,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xE801), /* core:mov-imm | mov #1,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xE31F), /* core:mov-imm | mov #31,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x1958), /* core:mov-l-disp-store | mov.l r5,@(32,r9) */
    UINT16_C(0x1969), /* core:mov-l-disp-store | mov.l r6,@(36,r9) */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xE264), /* core:mov-imm | mov #100,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xE21E), /* core:mov-imm | mov #30,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE800), /* core:mov-imm | mov #0,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE313), /* core:mov-imm | mov #19,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xE331), /* core:mov-imm | mov #49,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x195A), /* core:mov-l-disp-store | mov.l r5,@(40,r9) */
    UINT16_C(0x196B), /* core:mov-l-disp-store | mov.l r6,@(44,r9) */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE307), /* core:mov-imm | mov #7,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x195C), /* core:mov-l-disp-store | mov.l r5,@(48,r9) */
    UINT16_C(0x196D), /* core:mov-l-disp-store | mov.l r6,@(52,r9) */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xE264), /* core:mov-imm | mov #100,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xE21E), /* core:mov-imm | mov #30,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE800), /* core:mov-imm | mov #0,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE304), /* core:mov-imm | mov #4,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE301), /* core:mov-imm | mov #1,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x195E), /* core:mov-l-disp-store | mov.l r5,@(56,r9) */
    UINT16_C(0x196F), /* core:mov-l-disp-store | mov.l r6,@(60,r9) */
    UINT16_C(0xE800), /* core:mov-imm | mov #0,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xE304), /* core:mov-imm | mov #4,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x1A50), /* core:mov-l-disp-store | mov.l r5,@(0,r10) */
    UINT16_C(0x1A61), /* core:mov-l-disp-store | mov.l r6,@(4,r10) */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xD008), /* core:mov-l-pcrel | mov.l .+34,r0 */
    UINT16_C(0x1A0F), /* core:mov-l-disp-store | mov.l r0,@(60,r10) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0040), /* data:P_MBX2-lo | .word 0x0040 */
    UINT16_C(0x8C02), /* data:P_MBX2-hi | .word 0x8C02 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0) /* data:P_SENT-hi | .word 0xD0C0 */
};

/* TCOR0 write after whole ticks (block B6 of the resync group, its own guest so the five-block guest above stays as it is):
 * TCOR0 = TCNT0 = 5 at the /4 divisor, STR0 set. Offsets count from the anchor (the instruction after the TSTR store) as in
 * the five-block guest. At offset 41, after two whole ticks, TCOR0 takes 9. The write moves neither TCNT0 nor the tick phase,
 * so offsets 43 and 44 read 3, offset 95 reads 0 and offset 96, the first underflow at 16 * 6, reads the new TCOR0. A core that
 * froze TCNT0 at the write and re-armed from the old anchor would read 1 at offsets 43 and 44. Mailbox M[0..3] reads, M[15]
 * sentinel. */
static const uint16_t suite_timer_resync_tcor_words[] = {
    UINT16_C(0xD912), /* core:mov-l-pcrel | mov.l .+76,r9 */
    UINT16_C(0xDB13), /* core:mov-l-pcrel | mov.l .+78,r11 */
    UINT16_C(0xDC13), /* core:mov-l-pcrel | mov.l .+80,r12 */
    UINT16_C(0xDD14), /* core:mov-l-pcrel | mov.l .+82,r13 */
    UINT16_C(0xDE14), /* core:mov-l-pcrel | mov.l .+84,r14 */
    UINT16_C(0xE205), /* core:mov-imm | mov #5,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE800), /* core:mov-imm | mov #0,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE313), /* core:mov-imm | mov #19,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0xE209), /* core:mov-imm | mov #9,r2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x1950), /* core:mov-l-disp-store | mov.l r5,@(0,r9) */
    UINT16_C(0x1961), /* core:mov-l-disp-store | mov.l r6,@(4,r9) */
    UINT16_C(0xE317), /* core:mov-imm | mov #23,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x66C2), /* core:mov-l-load | mov.l @r12,r6 */
    UINT16_C(0x1952), /* core:mov-l-disp-store | mov.l r5,@(8,r9) */
    UINT16_C(0x1963), /* core:mov-l-disp-store | mov.l r6,@(12,r9) */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xD007), /* core:mov-l-pcrel | mov.l .+30,r0 */
    UINT16_C(0x190F), /* core:mov-l-disp-store | mov.l r0,@(60,r9) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0) /* data:P_SENT-hi | .word 0xD0C0 */
};

/* Register guest: reads TSTR, TCOR0, TCNT0, TCR0 and IPRA at reset, then IPRA 0xF000 through MOV.W (sign-extended), TCR0 with
 * 0xFFFF0020 through MOV.W and TSTR with 0xFFFFFF01 through MOV.B (width masks), then stops the timer. */
static const uint16_t suite_timer_regs_words[] = {
    UINT16_C(0xD910), /* core:mov-l-pcrel | mov.l .+68,r9 */
    UINT16_C(0xDA11), /* core:mov-l-pcrel | mov.l .+70,r10 */
    UINT16_C(0xDB11), /* core:mov-l-pcrel | mov.l .+72,r11 */
    UINT16_C(0xDC12), /* core:mov-l-pcrel | mov.l .+74,r12 */
    UINT16_C(0xDD12), /* core:mov-l-pcrel | mov.l .+76,r13 */
    UINT16_C(0xDE13), /* core:mov-l-pcrel | mov.l .+78,r14 */
    UINT16_C(0x65E0), /* core:mov-b-load | mov.b @r14,r5 */
    UINT16_C(0x1950), /* core:mov-l-disp-store | mov.l r5,@(0,r9) */
    UINT16_C(0x65B2), /* core:mov-l-load | mov.l @r11,r5 */
    UINT16_C(0x1951), /* core:mov-l-disp-store | mov.l r5,@(4,r9) */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x1952), /* core:mov-l-disp-store | mov.l r5,@(8,r9) */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x1953), /* core:mov-l-disp-store | mov.l r5,@(12,r9) */
    UINT16_C(0x65A1), /* core:mov-w-load | mov.w @r10,r5 */
    UINT16_C(0x1954), /* core:mov-l-disp-store | mov.l r5,@(16,r9) */
    UINT16_C(0xD20F), /* core:mov-l-pcrel | mov.l .+64,r2 */
    UINT16_C(0x2A21), /* core:mov-w-store | mov.w r2,@r10 */
    UINT16_C(0x65A1), /* core:mov-w-load | mov.w @r10,r5 */
    UINT16_C(0x1955), /* core:mov-l-disp-store | mov.l r5,@(20,r9) */
    UINT16_C(0xD20E), /* core:mov-l-pcrel | mov.l .+60,r2 */
    UINT16_C(0x2D21), /* core:mov-w-store | mov.w r2,@r13 */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x1956), /* core:mov-l-disp-store | mov.l r5,@(24,r9) */
    UINT16_C(0xD20D), /* core:mov-l-pcrel | mov.l .+56,r2 */
    UINT16_C(0x2E20), /* core:mov-b-store | mov.b r2,@r14 */
    UINT16_C(0x65E0), /* core:mov-b-load | mov.b @r14,r5 */
    UINT16_C(0x1957), /* core:mov-l-disp-store | mov.l r5,@(28,r9) */
    UINT16_C(0xE200), /* core:mov-imm | mov #0,r2 */
    UINT16_C(0x2E20), /* core:mov-b-store | mov.b r2,@r14 */
    UINT16_C(0xD007), /* core:mov-l-pcrel | mov.l .+32,r0 */
    UINT16_C(0x190F), /* core:mov-l-disp-store | mov.l r0,@(60,r9) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:P_IPRA_A-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:P_IPRA_A-hi | .word 0xFFD0 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0), /* data:P_SENT-hi | .word 0xD0C0 */
    UINT16_C(0xF000), /* data:P_F000-lo | .word 0xF000 */
    UINT16_C(0x0000), /* data:P_F000-hi | .word 0x0000 */
    UINT16_C(0x0020), /* data:P_TCRW-lo | .word 0x0020 */
    UINT16_C(0xFFFF), /* data:P_TCRW-hi | .word 0xFFFF */
    UINT16_C(0xFF01), /* data:P_TSTRW-lo | .word 0xFF01 */
    UINT16_C(0xFFFF) /* data:P_TSTRW-hi | .word 0xFFFF */
};

/* Dormant guest: programs IPRA 0x8000, TCOR0 = TCNT0 = 3 and TCR0 UNIE at /4 and starts TMU0 but never touches SR (IMASK stays 15).
 * The address pool entries are patched to scratch RAM words for the redirected twin; R1 and R2 are cleared before the end. */
static const uint16_t suite_timer_dormant_words[] = {
    UINT16_C(0xD90D), /* core:mov-l-pcrel | mov.l .+56,r9 */
    UINT16_C(0xD10E), /* core:mov-l-pcrel | mov.l .+58,r1 */
    UINT16_C(0xD213), /* core:mov-l-pcrel | mov.l .+80,r2 */
    UINT16_C(0x2121), /* core:mov-w-store | mov.w r2,@r1 */
    UINT16_C(0xD10D), /* core:mov-l-pcrel | mov.l .+56,r1 */
    UINT16_C(0xE203), /* core:mov-imm | mov #3,r2 */
    UINT16_C(0x2122), /* core:mov-l-store | mov.l r2,@r1 */
    UINT16_C(0xD10D), /* core:mov-l-pcrel | mov.l .+54,r1 */
    UINT16_C(0x2122), /* core:mov-l-store | mov.l r2,@r1 */
    UINT16_C(0xD10D), /* core:mov-l-pcrel | mov.l .+54,r1 */
    UINT16_C(0xE220), /* core:mov-imm | mov #32,r2 */
    UINT16_C(0x2121), /* core:mov-w-store | mov.w r2,@r1 */
    UINT16_C(0xD10C), /* core:mov-l-pcrel | mov.l .+52,r1 */
    UINT16_C(0xE201), /* core:mov-imm | mov #1,r2 */
    UINT16_C(0x2120), /* core:mov-b-store | mov.b r2,@r1 */
    UINT16_C(0xE332), /* core:mov-imm | mov #50,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8FFD), /* core:bf-s | bf/s .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xE200), /* core:mov-imm | mov #0,r2 */
    UINT16_C(0x2120), /* core:mov-b-store | mov.b r2,@r1 */
    UINT16_C(0xE100), /* core:mov-imm | mov #0,r1 */
    UINT16_C(0xE200), /* core:mov-imm | mov #0,r2 */
    UINT16_C(0xD408), /* core:mov-l-pcrel | mov.l .+34,r4 */
    UINT16_C(0x2942), /* core:mov-l-store | mov.l r4,@r9 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:P_IPRA_A-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:P_IPRA_A-hi | .word 0xFFD0 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0), /* data:P_SENT-hi | .word 0xD0C0 */
    UINT16_C(0x8000), /* data:P_IPRA-lo | .word 0x8000 */
    UINT16_C(0x0000) /* data:P_IPRA-hi | .word 0x0000 */
};

#define DORM_I_IPRA_A 30U

#define DORM_I_TCOR_A 32U

#define DORM_I_TCNT_A 34U

#define DORM_I_TCR_A 36U

#define DORM_I_TSTR_A 38U

/* Bank guest: SR 0x60000000 (MD and RB set, IMASK 0) so R0-R7 are already bank 1 when the interrupt arrives. The handler uses
 * only R8-R14, so an entry that swapped banks again would show R1 of the other bank in M[1]. */
static const uint16_t suite_timer_rb_words[] = {
    UINT16_C(0xD810), /* core:mov-l-pcrel | mov.l .+68,r8 */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */
    UINT16_C(0xD910), /* core:mov-l-pcrel | mov.l .+68,r9 */
    UINT16_C(0xDA11), /* core:mov-l-pcrel | mov.l .+70,r10 */
    UINT16_C(0xDB11), /* core:mov-l-pcrel | mov.l .+72,r11 */
    UINT16_C(0xDC12), /* core:mov-l-pcrel | mov.l .+74,r12 */
    UINT16_C(0xDD12), /* core:mov-l-pcrel | mov.l .+76,r13 */
    UINT16_C(0xDE13), /* core:mov-l-pcrel | mov.l .+78,r14 */
    UINT16_C(0xD813), /* core:mov-l-pcrel | mov.l .+80,r8 */
    UINT16_C(0x2A81), /* core:mov-w-store | mov.w r8,@r10 */
    UINT16_C(0xE20A), /* core:mov-imm | mov #10,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xE201), /* core:mov-imm | mov #1,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE820), /* core:mov-imm | mov #32,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xD810), /* core:mov-l-pcrel | mov.l .+68,r8 */
    UINT16_C(0x480E), /* ldc-sr | ldc r8,sr */
    UINT16_C(0xE15A), /* core:mov-imm | mov #90,r1 */
    UINT16_C(0xE328), /* core:mov-imm | mov #40,r3 */
    UINT16_C(0xE801), /* core:mov-imm | mov #1,r8 */
    UINT16_C(0x2E80), /* core:mov-b-store | mov.b r8,@r14 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8FFD), /* core:bf-s | bf/s .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xE800), /* core:mov-imm | mov #0,r8 */
    UINT16_C(0x2E80), /* core:mov-b-store | mov.b r8,@r14 */
    UINT16_C(0x0802), /* stc-sr | stc sr,r8 */
    UINT16_C(0x1989), /* core:mov-l-disp-store | mov.l r8,@(36,r9) */
    UINT16_C(0x191D), /* core:mov-l-disp-store | mov.l r1,@(52,r9) */
    UINT16_C(0xD80A), /* core:mov-l-pcrel | mov.l .+44,r8 */
    UINT16_C(0x198F), /* core:mov-l-disp-store | mov.l r8,@(60,r9) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xFB00), /* data:P_VBR-lo | .word 0xFB00 */
    UINT16_C(0x8C00), /* data:P_VBR-hi | .word 0x8C00 */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:P_IPRA_A-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:P_IPRA_A-hi | .word 0xFFD0 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0x8000), /* data:P_IPRA-lo | .word 0x8000 */
    UINT16_C(0x0000), /* data:P_IPRA-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:P_SR-lo | .word 0x0000 */
    UINT16_C(0x6000), /* data:P_SR-hi | .word 0x6000 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0), /* data:P_SENT-hi | .word 0xD0C0 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x0000), /* data:gap | .word 0x0000 */
    UINT16_C(0x6892), /* core:mov-l-load | mov.l @r9,r8 */
    UINT16_C(0x7801), /* core:add-imm | add #1,r8 */
    UINT16_C(0x2982), /* core:mov-l-store | mov.l r8,@r9 */
    UINT16_C(0x1911), /* core:mov-l-disp-store | mov.l r1,@(4,r9) */
    UINT16_C(0x0802), /* stc-sr | stc sr,r8 */
    UINT16_C(0x1982), /* core:mov-l-disp-store | mov.l r8,@(8,r9) */
    UINT16_C(0x0832), /* stc-ssr | stc ssr,r8 */
    UINT16_C(0x1983), /* core:mov-l-disp-store | mov.l r8,@(12,r9) */
    UINT16_C(0xE820), /* core:mov-imm | mov #32,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0x002B), /* rte | rte */
    UINT16_C(0x0009) /* core:nop | nop */
};

#define RB_VBR UINT32_C(0x8C00FB00)

/* Stopped-timer guest. R9 is the mailbox; R11, R12, R13, R14 and R4 address TCOR0, TCNT0, TCR0, TSTR and IPRA; R6 is 1 and R7 is 0.
 * Block 1 writes TCNT0 = 5 and then TCOR0 = 9 with STR0 clear and reads both back (M[0], M[1]). Block 2 gives TMU0 IPRA level 8
 * (the initial IMASK 15 masks it), TCOR0 = TCNT0 = 3 and UNIE at /4, starts the timer, lets the underflow at anchor + 64 assert
 * the masked request, clears STR0 at anchor + 100, reads TCNT0 at once (M[2]), idles 201 instructions, past the underflow that
 * would have been due at anchor + 128, and reads TCNT0 and TCR0 (M[3], M[4]). Block 3 writes TCNT0 = TCOR0 = 2 and TCR0 = 0,
 * changes TPSC to /16 with STR0 clear, idles 201 instructions (the first underflow would need 64 * (2 + 1) = 192) and reads
 * TCR0 and TCNT0 (M[5], M[6]). Block 4 writes TCR0 = 0 and TCNT0 = 0 with STR0 clear, idles 101 instructions (an underflow
 * would need 16 * (0 + 1) = 16) and reads TCR0 and TCNT0 (M[7], M[8]). M[15] is the sentinel. A stopped timer neither counts
 * nor underflows, so no idle period may set UNF or change TCNT0. */
static const uint16_t suite_timer_stopped_words[] = {
    UINT16_C(0xD91F), /* core:mov-l-pcrel | mov.l .+128,r9 */
    UINT16_C(0xDB20), /* core:mov-l-pcrel | mov.l .+130,r11 */
    UINT16_C(0xDC20), /* core:mov-l-pcrel | mov.l .+132,r12 */
    UINT16_C(0xDD21), /* core:mov-l-pcrel | mov.l .+134,r13 */
    UINT16_C(0xDE21), /* core:mov-l-pcrel | mov.l .+136,r14 */
    UINT16_C(0xD422), /* core:mov-l-pcrel | mov.l .+138,r4 */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0xE205), /* core:mov-imm | mov #5,r2 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE209), /* core:mov-imm | mov #9,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x1950), /* core:mov-l-disp-store | mov.l r5,@(0,r9) */
    UINT16_C(0x68B2), /* core:mov-l-load | mov.l @r11,r8 */
    UINT16_C(0x1981), /* core:mov-l-disp-store | mov.l r8,@(4,r9) */
    UINT16_C(0xD81D), /* core:mov-l-pcrel | mov.l .+120,r8 */
    UINT16_C(0x2481), /* core:mov-w-store | mov.w r8,@r4 */
    UINT16_C(0xE203), /* core:mov-imm | mov #3,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0xE820), /* core:mov-imm | mov #32,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE331), /* core:mov-imm | mov #49,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x1952), /* core:mov-l-disp-store | mov.l r5,@(8,r9) */
    UINT16_C(0xE364), /* core:mov-imm | mov #100,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x68C2), /* core:mov-l-load | mov.l @r12,r8 */
    UINT16_C(0x1983), /* core:mov-l-disp-store | mov.l r8,@(12,r9) */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x1954), /* core:mov-l-disp-store | mov.l r5,@(16,r9) */
    UINT16_C(0xE202), /* core:mov-imm | mov #2,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0x2D71), /* core:mov-w-store | mov.w r7,@r13 */
    UINT16_C(0xE801), /* core:mov-imm | mov #1,r8 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0xE364), /* core:mov-imm | mov #100,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x1955), /* core:mov-l-disp-store | mov.l r5,@(20,r9) */
    UINT16_C(0x68C2), /* core:mov-l-load | mov.l @r12,r8 */
    UINT16_C(0x1986), /* core:mov-l-disp-store | mov.l r8,@(24,r9) */
    UINT16_C(0x2D71), /* core:mov-w-store | mov.w r7,@r13 */
    UINT16_C(0x2C72), /* core:mov-l-store | mov.l r7,@r12 */
    UINT16_C(0xE332), /* core:mov-imm | mov #50,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x65D1), /* core:mov-w-load | mov.w @r13,r5 */
    UINT16_C(0x1957), /* core:mov-l-disp-store | mov.l r5,@(28,r9) */
    UINT16_C(0x68C2), /* core:mov-l-load | mov.l @r12,r8 */
    UINT16_C(0x1988), /* core:mov-l-disp-store | mov.l r8,@(32,r9) */
    UINT16_C(0xD008), /* core:mov-l-pcrel | mov.l .+36,r0 */
    UINT16_C(0x190F), /* core:mov-l-disp-store | mov.l r0,@(60,r9) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_IPRA_A-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:P_IPRA_A-hi | .word 0xFFD0 */
    UINT16_C(0x8000), /* data:P_IPRA1-lo | .word 0x8000 */
    UINT16_C(0x0000), /* data:P_IPRA1-hi | .word 0x0000 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0) /* data:P_SENT-hi | .word 0xD0C0 */
};

/* Freeze-instant guest. R9 is the mailbox; R11 to R14 address TCOR0, TCNT0, TCR0 and TSTR; R6 is 1, R7 is 0 and R8 is 1. Every block
 * writes TCOR0 = TCNT0 = 3 and TCR0 = 0 (/4, UNIE clear), starts the timer with the TSTR store whose retired index is s (the anchor
 * is A = s + 1), waits so that its action lands on retired index A + p, and reads TCNT0 at once. Block 1 clears STR0 at p = 32, a
 * tick edge (two ticks have counted); block 2 clears STR0 at p = 31 (one tick has counted); blocks 3 and 4 write TPSC /16 at
 * p = 32 and p = 31, and the read that follows falls on the new anchor, before the new phase can tick. M[0] to M[3] hold the four
 * reads and M[15] the sentinel. */
static const uint16_t suite_timer_freeze_words[] = {
    UINT16_C(0xD91D), /* core:mov-l-pcrel | mov.l .+120,r9 */
    UINT16_C(0xDB1E), /* core:mov-l-pcrel | mov.l .+122,r11 */
    UINT16_C(0xDC1E), /* core:mov-l-pcrel | mov.l .+124,r12 */
    UINT16_C(0xDD1F), /* core:mov-l-pcrel | mov.l .+126,r13 */
    UINT16_C(0xDE1F), /* core:mov-l-pcrel | mov.l .+128,r14 */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0xE700), /* core:mov-imm | mov #0,r7 */
    UINT16_C(0xE801), /* core:mov-imm | mov #1,r8 */
    UINT16_C(0xE203), /* core:mov-imm | mov #3,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0x2D71), /* core:mov-w-store | mov.w r7,@r13 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE30F), /* core:mov-imm | mov #15,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x1950), /* core:mov-l-disp-store | mov.l r5,@(0,r9) */
    UINT16_C(0xE203), /* core:mov-imm | mov #3,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0x2D71), /* core:mov-w-store | mov.w r7,@r13 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE30F), /* core:mov-imm | mov #15,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x1951), /* core:mov-l-disp-store | mov.l r5,@(4,r9) */
    UINT16_C(0xE203), /* core:mov-imm | mov #3,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0x2D71), /* core:mov-w-store | mov.w r7,@r13 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE30F), /* core:mov-imm | mov #15,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x1952), /* core:mov-l-disp-store | mov.l r5,@(8,r9) */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xE203), /* core:mov-imm | mov #3,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0x2C22), /* core:mov-l-store | mov.l r2,@r12 */
    UINT16_C(0x2D71), /* core:mov-w-store | mov.w r7,@r13 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */
    UINT16_C(0xE30F), /* core:mov-imm | mov #15,r3 */
    UINT16_C(0x4310), /* core:dt | dt r3 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */
    UINT16_C(0x2D81), /* core:mov-w-store | mov.w r8,@r13 */
    UINT16_C(0x65C2), /* core:mov-l-load | mov.l @r12,r5 */
    UINT16_C(0x1953), /* core:mov-l-disp-store | mov.l r5,@(12,r9) */
    UINT16_C(0x2E70), /* core:mov-b-store | mov.b r7,@r14 */
    UINT16_C(0xD006), /* core:mov-l-pcrel | mov.l .+28,r0 */
    UINT16_C(0x190F), /* core:mov-l-disp-store | mov.l r0,@(60,r9) */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:P_MBX-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:P_MBX-hi | .word 0x8C02 */
    UINT16_C(0x0008), /* data:P_TCOR_A-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:P_TCOR_A-hi | .word 0xFFD8 */
    UINT16_C(0x000C), /* data:P_TCNT_A-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:P_TCNT_A-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:P_TCR_A-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:P_TCR_A-hi | .word 0xFFD8 */
    UINT16_C(0x0004), /* data:P_TSTR_A-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:P_TSTR_A-hi | .word 0xFFD8 */
    UINT16_C(0xFFEE), /* data:P_SENT-lo | .word 0xFFEE */
    UINT16_C(0xD0C0) /* data:P_SENT-hi | .word 0xD0C0 */
};

static const timer_field suite_timer_regs_expected[] = {
    {"tstr", 0U, UINT32_C(0x00000000)}, /* derived: tstr-address-width (TSTR reset value 0x00 read through MOV.B) */
    {"tcor0", 1U, UINT32_C(0xFFFFFFFF)}, /* derived: tcor0-address-width (TCOR0 reset value 0xFFFFFFFF) */
    {"tcnt0", 2U, UINT32_C(0xFFFFFFFF)}, /* derived: tcnt0-address-width (TCNT0 reset value 0xFFFFFFFF) */
    {"tcr0", 3U, UINT32_C(0x00000000)}, /* derived: tcr0-address-width (TCR0 reset value 0x0000 read through MOV.W) */
    {"ipra", 4U, UINT32_C(0x00000000)}, /* derived: ipra-address (IPRA reset value 0x0000 read through MOV.W) */
    {"ipra_f000", 5U, UINT32_C(0xFFFFF000)}, /* derived: p4-width-mask (IPRA 0xF000 sign-extends to 0xFFFFF000 through MOV.W) */
    {"tcr0_masked", 6U, UINT32_C(0x00000020)}, /* derived: p4-width-mask (a 0xFFFF0020 store through MOV.W stores 0x0020) */
    {"tstr_masked", 7U, UINT32_C(0x00000001)}, /* derived: p4-width-mask (a 0xFFFFFF01 store through MOV.B starts STR0) */
    {"sentinel", 15U, UINT32_C(0xD0C0FFEE)}, /* derived: mailbox sentinel word written at the end of the program */
};

static const timer_field suite_timer_resync_expected[] = {
    {"b1_pair_a", 0U, UINT32_C(0x00000032)}, /* derived: B1 TCNT0 written 50 at index w, anchor w + 1, read at offset 15 gives 50 */
    {"b1_pair_b", 1U, UINT32_C(0x00000031)}, /* derived: B1 offset 16 gives 49 */
    {"b2_before_a", 2U, UINT32_C(0x00000002)}, /* derived: B2 N 2, no tick yet at offset 9 */
    {"b2_before_b", 3U, UINT32_C(0x00000002)}, /* derived: B2 offset 10 */
    {"b2_after_a", 4U, UINT32_C(0x00000001)}, /* derived: B2 TCOR0 written at offset 12, one tick has passed at offset 21 so TCNT0 is 1 and unchanged by the TCOR0 write */
    {"b2_after_b", 5U, UINT32_C(0x00000001)}, /* derived: B2 offset 22 */
    {"b2_underflow_a", 6U, UINT32_C(0x00000000)}, /* derived: B2 offset 47 reads the last count before the underflow due at 16 * 3 = 48 */
    {"b2_underflow_b", 7U, UINT32_C(0x00000007)}, /* derived: B2 offset 48 reads the new TCOR0 7 the reload took */
    {"b3_pair_a", 8U, UINT32_C(0x00000026)}, /* derived: B3 40 less 2 ticks to the write at offset 37 gives 38, then 63 retired later no tick */
    {"b3_pair_b", 9U, UINT32_C(0x00000025)}, /* derived: B3 the /16 divisor of 64 gives a tick at 64 after the write, so 37 */
    {"b4_frozen_a", 10U, UINT32_C(0x0000001C)}, /* derived: B4 STR0 cleared at offset 41 freezes TCNT0 at 30 less 2 ticks */
    {"b4_frozen_b", 11U, UINT32_C(0x0000001C)}, /* derived: B4 still frozen 100 instructions later */
    {"b4_restart_a", 12U, UINT32_C(0x0000001C)}, /* derived: B4 STR0 set again restarts the phase from the stored 28 */
    {"b4_restart_b", 13U, UINT32_C(0x0000001B)}, /* derived: B4 one tick after the restart anchor plus 16 gives 27 */
    {"b5_pair_a", 14U, UINT32_C(0x0000001E)}, /* derived: B5 a TSTR write keeping STR0 moves no phase, offset 15 still reads 30 */
    {"b5_pair_b", 15U, UINT32_C(0x0000001D)}, /* derived: B5 the tick at anchor plus 16 gives 29 */
    {"b5_clear_a", 16U, UINT32_C(0x0000001D)}, /* derived: B5 a TCR0 write that only clears UNF moves no phase, offset 31 reads 29 */
    {"b5_clear_b", 17U, UINT32_C(0x0000001C)}, /* derived: B5 the second tick at anchor plus 32 gives 28 */
    {"sentinel", 31U, UINT32_C(0xD0C0FFEE)}, /* derived: mailbox sentinel word written at the end of the program */
};

static const timer_field suite_timer_resync_tcor_expected[] = {
    {"b6_after_a", 0U, UINT32_C(0x00000003)}, /* derived: B6 N 5 at /4, TCOR0 written 9 at offset 41 after two whole ticks, offset 43 reads 5 less 2 ticks and the TCOR0 write moves neither the count nor the phase */
    {"b6_after_b", 1U, UINT32_C(0x00000003)}, /* derived: B6 offset 44 still two whole ticks, so 3 again */
    {"b6_underflow_a", 2U, UINT32_C(0x00000000)}, /* derived: B6 offset 95 reads the last count before the first underflow due at 16 * 6 = 96 */
    {"b6_underflow_b", 3U, UINT32_C(0x00000009)}, /* derived: B6 offset 96 reads the new TCOR0 9 that the reload took, so the first underflow stayed at anchor plus 96 */
    {"sentinel", 15U, UINT32_C(0xD0C0FFEE)}, /* derived: mailbox sentinel word written at the end of the program */
};

static const timer_field suite_timer_slot_bra_expected[] = {
    {"entries", 0U, UINT32_C(0x00000001)}, /* derived: slot-entries (one interrupt for the one underflow whose boundary falls on the delay slot) */
    {"intevt", 1U, UINT32_C(0x00000400)}, /* tuni0-code-vector */
    {"spc", 2U, UINT32_C(0x8C01003E)}, /* derived: slot-spc (the entry follows the delay slot, so SPC is the branch target and not the slot or the fall-through) */
    {"ssr", 3U, UINT32_C(0x40000071)}, /* derived: slot-ssr (SR as loaded 0x40000070 with T 1 from the last DT of the filler loop) */
    {"sgr", 4U, UINT32_C(0x8CFFFFFC)}, /* derived: tracer-sgr (R15 is the initial stack and the guest never writes it) */
    {"handler_sr", 5U, UINT32_C(0x70000071)}, /* derived: entry-sr (SR read as the first handler instruction: SSR plus MD, RB and BL, IMASK and T as before the entry) */
    {"handler_r1", 6U, UINT32_C(0x00000000)}, /* derived: tracer-handler-r1 (bank 1 is zeroed at reset) */
    {"tcr_before_clear", 7U, UINT32_C(0x00000120)}, /* derived: slot-tcr (UNF still set after the slot write of 0x0120, which sets no flag and clears none) */
    {"tcr_after_clear", 8U, UINT32_C(0x00000020)}, /* derived: tracer-tcr-unf-cleared (the handler writes 0 to UNF) */
    {"end_ipra", 10U, UINT32_C(0x00008000)}, /* derived: tracer-end-ipra (stored as written) */
    {"end_tcr", 11U, UINT32_C(0x00000020)}, /* derived: tracer-end-tcr (UNF cleared by the handler, no second underflow) */
    {"sentinel", 15U, UINT32_C(0xD0C0FFEE)}, /* derived: mailbox sentinel word written at the end of the program */
};

static const timer_field suite_timer_slot_bfs_expected[] = {
    {"entries", 0U, UINT32_C(0x00000001)}, /* derived: slot-entries (one interrupt for the one underflow whose boundary falls on the delay slot) */
    {"intevt", 1U, UINT32_C(0x00000400)}, /* tuni0-code-vector */
    {"spc", 2U, UINT32_C(0x8C01003E)}, /* derived: slot-spc (the entry follows the delay slot, so SPC is the branch target and not the slot or the fall-through) */
    {"ssr", 3U, UINT32_C(0x40000070)}, /* derived: slot-ssr (SR as loaded 0x40000070 with T 0 from the TST of a nonzero register) */
    {"sgr", 4U, UINT32_C(0x8CFFFFFC)}, /* derived: tracer-sgr (R15 is the initial stack and the guest never writes it) */
    {"handler_sr", 5U, UINT32_C(0x70000070)}, /* derived: entry-sr (SR read as the first handler instruction: SSR plus MD, RB and BL, IMASK and T as before the entry) */
    {"handler_r1", 6U, UINT32_C(0x00000000)}, /* derived: tracer-handler-r1 (bank 1 is zeroed at reset) */
    {"tcr_before_clear", 7U, UINT32_C(0x00000120)}, /* derived: slot-tcr (UNF still set after the slot write of 0x0120, which sets no flag and clears none) */
    {"tcr_after_clear", 8U, UINT32_C(0x00000020)}, /* derived: tracer-tcr-unf-cleared (the handler writes 0 to UNF) */
    {"end_ipra", 10U, UINT32_C(0x00008000)}, /* derived: tracer-end-ipra (stored as written) */
    {"end_tcr", 11U, UINT32_C(0x00000020)}, /* derived: tracer-end-tcr (UNF cleared by the handler, no second underflow) */
    {"sentinel", 15U, UINT32_C(0xD0C0FFEE)}, /* derived: mailbox sentinel word written at the end of the program */
};

static const timer_field suite_timer_rb_expected[] = {
    {"entries", 0U, UINT32_C(0x00000001)}, /* derived: rb-entries (one underflow, one entry) */
    {"handler_r1", 1U, UINT32_C(0x0000005A)}, /* derived: rb-no-swap (RB was already 1, so the handler sees the same R1 bank and the marker 0x5A) */
    {"handler_sr", 2U, UINT32_C(0x70000000)}, /* derived: rb-handler-sr (SR 0x60000000 plus BL, with MD and RB already set and IMASK 0) */
    {"ssr", 3U, UINT32_C(0x60000000)}, /* derived: rb-ssr (SR as loaded) */
    {"end_sr", 9U, UINT32_C(0x60000001)}, /* derived: rb-end-sr (RTE restored the loaded SR and the last DT left T 1) */
    {"end_r1", 13U, UINT32_C(0x0000005A)}, /* derived: rb-end-r1 (the marker survives the entry) */
    {"sentinel", 15U, UINT32_C(0xD0C0FFEE)}, /* derived: mailbox sentinel word written at the end of the program */
};

static const timer_field suite_timer_stopped_expected[] = {
    {"tcnt_kept", 0U, UINT32_C(0x00000005)}, /* derived: running-writes (a TCOR0 write changes only the reload value, so TCNT0 written 5 before it still reads 5 with STR0 clear) */
    {"tcor_written", 1U, UINT32_C(0x00000009)}, /* derived: underflow-reload (the TCOR0 value 9 is the register's own and is read back as written) */
    {"stop_frozen", 2U, UINT32_C(0x00000001)}, /* derived: countdown-direction (the underflow at anchor + 64 reloads 3, so the stop at anchor + 100 freezes 3 - floor((100 - 64) / 16) = 1 with UNF and UNIE set and the request masked) */
    {"stop_idle", 3U, UINT32_C(0x00000001)}, /* derived: countdown-direction (201 instructions later, past the underflow that would have been due at anchor + 128, a stopped TCNT0 still reads 1) */
    {"stop_tcr", 4U, UINT32_C(0x00000120)}, /* derived: unf-semantics (UNF from the underflow at anchor + 64 and UNIE both remain, nothing clears or sets them while stopped) */
    {"tpsc_stopped_tcr", 5U, UINT32_C(0x00000001)}, /* derived: countdown-direction (TPSC /16 written with STR0 clear and TCNT0 = 2 never starts a count: UNF stays clear after 201 instructions, more than the 192 an underflow would need) */
    {"tpsc_stopped_tcnt", 6U, UINT32_C(0x00000002)}, /* derived: countdown-direction (TCNT0 stays 2 across the TPSC change and the idle period) */
    {"tcnt_zero_tcr", 7U, UINT32_C(0x00000000)}, /* derived: countdown-direction (TCNT0 = 0 written with STR0 clear arms nothing: UNF stays clear after 101 instructions, more than the 16 an underflow would need) */
    {"tcnt_zero_tcnt", 8U, UINT32_C(0x00000000)}, /* derived: countdown-direction (TCNT0 stays 0, no reload from TCOR0 2 happens) */
    {"sentinel", 15U, UINT32_C(0xD0C0FFEE)}, /* derived: mailbox sentinel word written at the end of the program */
};

static const timer_field suite_timer_freeze_expected[] = {
    {"stop_on_edge", 0U, UINT32_C(0x00000001)}, /* derived: freeze-instant (STR0 cleared at A + 32, a tick edge: 3 - floor(32 / 16) = 1, the tick at A + 32 has counted) */
    {"stop_before_edge", 1U, UINT32_C(0x00000002)}, /* derived: freeze-instant (STR0 cleared at A + 31: 3 - floor(31 / 16) = 2) */
    {"tpsc_on_edge", 2U, UINT32_C(0x00000001)}, /* derived: freeze-instant (TPSC changed at A + 32 freezes 3 - floor(32 / 16) = 1 and the read at the new anchor A + 33 sees it) */
    {"tpsc_before_edge", 3U, UINT32_C(0x00000002)}, /* derived: freeze-instant (TPSC changed at A + 31 freezes 3 - floor(31 / 16) = 2 and the read at the new anchor A + 32 sees it) */
    {"sentinel", 15U, UINT32_C(0xD0C0FFEE)}, /* derived: mailbox sentinel word written at the end of the program */
};

typedef struct drive_case {
    uint32_t ipra1, tcor, tcnt, tcr1, sr1, tstr1, wait1, ipra2, tcr2, sr2, wait2, clear, vbr;
    uint32_t budget, entries, delta, ssr, handler_sr, end_tcr, end_sr;
} drive_case;

/* Drive guest, N = 3: delta is the retired count from the anchor to the first entry. */
static const drive_case suite_timer_model_cases[] = {
    {UINT32_C(0x00008000), UINT32_C(0x00000003), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000019), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 161U, 1U, 64U, UINT32_C(0x40000070), UINT32_C(0x70000070), UINT32_C(0x00000020), UINT32_C(0x40000071)}, /* derived: /4 N=3, first underflow 16 * (3 + 1) = 64 retired instructions after the anchor */
    {UINT32_C(0x00008000), UINT32_C(0x00000003), UINT32_C(0x00000003), UINT32_C(0x00000021), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000078), UINT32_C(0x00008000), UINT32_C(0x00000121), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000021), UINT32_C(0x8C00FB00), 446U, 1U, 256U, UINT32_C(0x40000070), UINT32_C(0x70000070), UINT32_C(0x00000021), UINT32_C(0x40000071)}, /* derived: /16 N=3, 64 * (3 + 1) = 256 */
    {UINT32_C(0x00008000), UINT32_C(0x00000003), UINT32_C(0x00000003), UINT32_C(0x00000022), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000168), UINT32_C(0x00008000), UINT32_C(0x00000122), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000022), UINT32_C(0x8C00FB00), 1166U, 1U, 1024U, UINT32_C(0x40000070), UINT32_C(0x70000070), UINT32_C(0x00000022), UINT32_C(0x40000071)}, /* derived: /64 N=3, 256 * (3 + 1) = 1024 */
};

/* Drive guest, N = 2 and TCOR0 5: three entries 96 retired instructions apart whatever the handler latency. */
static const drive_case suite_timer_period_cases[] = {
    {UINT32_C(0x00008000), UINT32_C(0x00000005), UINT32_C(0x00000002), UINT32_C(0x00000020), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000050), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 368U, 3U, 48U, UINT32_C(0x40000070), UINT32_C(0x70000070), UINT32_C(0x00000020), UINT32_C(0x40000071)}, /* derived: N=2 first at 16 * (2 + 1) = 48, then TCOR 5 gives a period of 16 * (5 + 1) = 96 */
};

/* Drive guest with UNIE 0 during the first wait. */
static const drive_case suite_timer_coalesce_cases[] = {
    {UINT32_C(0x00008000), UINT32_C(0x00000003), UINT32_C(0x00000003), UINT32_C(0x00000000), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000064), UINT32_C(0x00008000), UINT32_C(0x00000100), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 350U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000100), UINT32_C(0x40000071)}, /* derived: four underflows with UNIE 0 leave UNF set and no entry */
    {UINT32_C(0x00008000), UINT32_C(0x00000003), UINT32_C(0x00000003), UINT32_C(0x00000000), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000037), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000005), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 263U, 1U, 169U, UINT32_C(0x40000071), UINT32_C(0x70000071), UINT32_C(0x00000020), UINT32_C(0x40000071)}, /* derived: two underflows coalesce, enabling UNIE gives one entry */
    {UINT32_C(0x00008000), UINT32_C(0x00000003), UINT32_C(0x00000003), UINT32_C(0x00000000), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000037), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000019), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 344U, 2U, 169U, UINT32_C(0x40000071), UINT32_C(0x70000071), UINT32_C(0x00000020), UINT32_C(0x40000071)}, /* derived: no second entry before the underflow at anchor + 256 */
};

/* Drive guest with TCNT0 = TCOR0 = 0 at /4 and UNIE 0 throughout, so a count of zero is one tick (16 retired instructions),
 * not none, for the first underflow and for every period. The anchor A is the instruction after the TSTR store; the TCR0
 * write (W) lands at A + 3 + 3 * wait1 and the TSTR stop (S) at W + 5 + 3 * wait2, and TCR0 is read after the stop.
 * Row 0: W = A + 6, S = A + 14, before the first underflow at A + 16. Row 1: W = A + 18 writes 0x0100 (a one keeps UNF). Row 2:
 * W = A + 48 clears the UNF set at A + 48 and S = A + 56 precedes the next underflow at A + 64. Row 3: the same clear
 * with S = A + 65, after A + 64. */
static const drive_case suite_timer_zero_cases[] = {
    {UINT32_C(0x00008000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000001), UINT32_C(0x00008000), UINT32_C(0x00000000), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 53U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x40000071)}, /* derived: the first underflow is 16 * (0 + 1) = 16 after the anchor, so UNF is still clear at the stop at 14 */
    {UINT32_C(0x00008000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000005), UINT32_C(0x00008000), UINT32_C(0x00000100), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 65U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000100), UINT32_C(0x40000071)}, /* derived: UNF set by the underflow at 16 survives the write of a one at 18 and the stop at 26 */
    {UINT32_C(0x00008000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x0000000F), UINT32_C(0x00008000), UINT32_C(0x00000000), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 95U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x40000071)}, /* derived: the period is one tick, so the UNF cleared at 48 is not set again before the next underflow at 64 and the stop at 56 */
    {UINT32_C(0x00008000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x0000000F), UINT32_C(0x00008000), UINT32_C(0x00000000), UINT32_C(0x40000070), UINT32_C(0x00000004), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 104U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000100), UINT32_C(0x40000071)}, /* derived: the UNF cleared at 48 is set again by the underflow one tick later at 64, before the stop at 65 */
};

/* Drive guest, TCOR0 10 and N = 3: acceptance for each IPRA level and IMASK, then the other gating rows. Every row also
 * reads IPRA back after the second write, so the last row (level 8 lowered to 1 before the underflow at 64) shows that a
 * write replaces the register rather than merging with the old value. */
static const drive_case suite_timer_matrix_cases[] = {
    {UINT32_C(0x00000000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000000), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x40000000), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x40000001)}, /* derived: level 0 mask 0, entry exactly when the level is above the mask */
    {UINT32_C(0x00000000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x400000F0), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x400000F0), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x400000F1)}, /* derived: level 0 mask 15, entry exactly when the level is above the mask */
    {UINT32_C(0x00001000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000000), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00001000), UINT32_C(0x00000120), UINT32_C(0x40000000), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 203U, 1U, 64U, UINT32_C(0x40000000), UINT32_C(0x70000000), UINT32_C(0x00000020), UINT32_C(0x40000001)}, /* derived: level 1 mask 0, entry exactly when the level is above the mask */
    {UINT32_C(0x00001000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000010), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00001000), UINT32_C(0x00000120), UINT32_C(0x40000010), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x40000011)}, /* derived: level 1 mask 1, entry exactly when the level is above the mask */
    {UINT32_C(0x00001000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x400000F0), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00001000), UINT32_C(0x00000120), UINT32_C(0x400000F0), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x400000F1)}, /* derived: level 1 mask 15, entry exactly when the level is above the mask */
    {UINT32_C(0x00008000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000000), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000000), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 203U, 1U, 64U, UINT32_C(0x40000000), UINT32_C(0x70000000), UINT32_C(0x00000020), UINT32_C(0x40000001)}, /* derived: level 8 mask 0, entry exactly when the level is above the mask */
    {UINT32_C(0x00008000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 203U, 1U, 64U, UINT32_C(0x40000070), UINT32_C(0x70000070), UINT32_C(0x00000020), UINT32_C(0x40000071)}, /* derived: level 8 mask 7, entry exactly when the level is above the mask */
    {UINT32_C(0x00008000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000080), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000080), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x40000081)}, /* derived: level 8 mask 8, entry exactly when the level is above the mask */
    {UINT32_C(0x00008000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x400000F0), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x400000F0), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x400000F1)}, /* derived: level 8 mask 15, entry exactly when the level is above the mask */
    {UINT32_C(0x0000F000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000000), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x0000F000), UINT32_C(0x00000120), UINT32_C(0x40000000), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 203U, 1U, 64U, UINT32_C(0x40000000), UINT32_C(0x70000000), UINT32_C(0x00000020), UINT32_C(0x40000001)}, /* derived: level 15 mask 0, entry exactly when the level is above the mask */
    {UINT32_C(0x0000F000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x400000E0), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x0000F000), UINT32_C(0x00000120), UINT32_C(0x400000E0), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 203U, 1U, 64U, UINT32_C(0x400000E0), UINT32_C(0x700000E0), UINT32_C(0x00000020), UINT32_C(0x400000E1)}, /* derived: level 15 mask 14, entry exactly when the level is above the mask */
    {UINT32_C(0x0000F000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x400000F0), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x0000F000), UINT32_C(0x00000120), UINT32_C(0x400000F0), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x400000F1)}, /* derived: level 15 mask 15, entry exactly when the level is above the mask */
    {UINT32_C(0x00000FFF), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000000), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00000FFF), UINT32_C(0x00000120), UINT32_C(0x40000000), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x40000001)}, /* derived: only the TMU0 nibble counts, level 0 never enters */
    {UINT32_C(0x00008000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000000), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00008000), UINT32_C(0x00000100), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000100), UINT32_C(0x40000071)}, /* derived: UNIE 0 gives no request */
    {UINT32_C(0x00008000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000070), UINT32_C(0x00000000), UINT32_C(0x00000027), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000020), UINT32_C(0x40000071)}, /* derived: a stopped timer never underflows */
    {UINT32_C(0x00008000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x50000070), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x50000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x50000071)}, /* derived: BL 1 holds the request, never cleared */
    {UINT32_C(0x00008000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x50000070), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000005), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 215U, 1U, 123U, UINT32_C(0x40000070), UINT32_C(0x70000070), UINT32_C(0x00000020), UINT32_C(0x40000071)}, /* derived: BL 1 holds the request until LDC SR clears it, then one entry */
    {UINT32_C(0x00007000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000005), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 215U, 1U, 119U, UINT32_C(0x40000071), UINT32_C(0x70000071), UINT32_C(0x00000020), UINT32_C(0x40000071)}, /* derived: raising the IPRA level while the request is asserted enters at the next boundary */
    {UINT32_C(0x00007000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00007000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x40000071)}, /* derived: level equal to the mask stays masked */
    {UINT32_C(0x00008000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x400000F0), UINT32_C(0x00000001), UINT32_C(0x00000027), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000005), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 215U, 1U, 123U, UINT32_C(0x40000070), UINT32_C(0x70000070), UINT32_C(0x00000020), UINT32_C(0x40000071)}, /* derived: lowering IMASK below the level while the request is asserted enters at the next boundary */
    {UINT32_C(0x00008000), UINT32_C(0x0000000A), UINT32_C(0x00000003), UINT32_C(0x00000020), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000001), UINT32_C(0x00001000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000027), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 167U, 0U, 0U, UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000120), UINT32_C(0x40000071)}, /* derived: IPRA level 8 replaced by level 1 before the underflow at 64 stays masked at IMASK 7 and reads back 0x1000, so a merged register (0x9000) would enter */
};

/* Two instances with different TCOR0, TPSC and IPRA. */
static const drive_case suite_timer_isolation_cases[] = {
    {UINT32_C(0x00008000), UINT32_C(0x00000005), UINT32_C(0x00000002), UINT32_C(0x00000020), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000050), UINT32_C(0x00008000), UINT32_C(0x00000120), UINT32_C(0x40000070), UINT32_C(0x00000001), UINT32_C(0x00000020), UINT32_C(0x8C00FB00), 368U, 3U, 48U, UINT32_C(0x40000070), UINT32_C(0x70000070), UINT32_C(0x00000020), UINT32_C(0x40000071)}, /* derived: instance A /4 TCOR 5 level 8 */
    {UINT32_C(0x00005000), UINT32_C(0x00000007), UINT32_C(0x00000003), UINT32_C(0x00000021), UINT32_C(0x40000040), UINT32_C(0x00000001), UINT32_C(0x00000064), UINT32_C(0x00005000), UINT32_C(0x00000121), UINT32_C(0x40000040), UINT32_C(0x00000001), UINT32_C(0x00000021), UINT32_C(0x8C00FB00), 386U, 1U, 256U, UINT32_C(0x40000040), UINT32_C(0x70000040), UINT32_C(0x00000021), UINT32_C(0x40000041)}, /* derived: instance B /16 TCOR 7 level 5 mask 4 */
};


/* ---- Host observation ------------------------------------------------------------------- */
#define HOST_MAX 8U

typedef struct timer_host {
    int have_store;
    uint64_t store_index;
    unsigned entries;
    uint64_t entry_index[HOST_MAX];
    uint32_t entry_address;
    unsigned rtes;
    uint64_t rte_index[HOST_MAX];
} timer_host;

typedef struct timer_expect {
    uint32_t entries;
    uint32_t first_entry_delta;
    uint32_t period;
    const timer_field *fields;
    size_t count;
} timer_expect;

static uint32_t first_entry_delta(const timer_host *host) {
    return host->have_store && host->entries >= 1U
        ? (uint32_t)(host->entry_index[0] - (host->store_index + 1U)) : 0U;
}

static uint32_t entry_period(const timer_host *host) {
    return host->entries >= 2U ? (uint32_t)(host->entry_index[1] - host->entry_index[0]) : 0U;
}

/* Exactly one reason built from what was observed: pass, stop:NAME pc=0x... opcode=0x...,
 * excess-entries observed=N expected=M, no-entry ipra=0x... imask=K bl=B tcr=0x..., missing-output,
 * mismatch:first-entry-delta|period|FIELD observed=0x.... */
static void check_timer(const db_machine *machine, const db_run_result *last, const timer_host *host,
                        const timer_expect *expect, char *reason, size_t capacity) {
    uint8_t bytes[MAILBOX_WORDS * 4U];
    uint32_t words[MAILBOX_WORDS];
    if (db_read_memory(machine, SUITE_MAILBOX, bytes, sizeof(bytes)) != DB_OK) {
        (void)snprintf(reason, capacity, "mailbox-unreadable");
        return;
    }
    for (size_t i = 0U; i < MAILBOX_WORDS; ++i)
        words[i] = (uint32_t)bytes[i * 4U] | ((uint32_t)bytes[i * 4U + 1U] << 8U) |
            ((uint32_t)bytes[i * 4U + 2U] << 16U) | ((uint32_t)bytes[i * 4U + 3U] << 24U);
    const int sentinel = words[MAILBOX_SENTINEL_INDEX] == SUITE_SENTINEL;
    if (!sentinel && last->stop != DB_STOP_BUDGET) {
        const char *name = (unsigned)last->stop < sizeof(stop_names) / sizeof(stop_names[0])
            ? stop_names[(unsigned)last->stop] : "DB_STOP_UNKNOWN";
        (void)snprintf(reason, capacity, "stop:%s pc=0x%08X opcode=0x%04X", name,
                       (unsigned)last->pc, (unsigned)last->opcode);
        return;
    }
    if (words[MAILBOX_ENTRIES_INDEX] > expect->entries) {
        (void)snprintf(reason, capacity, "excess-entries observed=%u expected=%u",
                       (unsigned)words[MAILBOX_ENTRIES_INDEX], (unsigned)expect->entries);
        return;
    }
    if (sentinel && words[MAILBOX_ENTRIES_INDEX] == 0U && expect->entries > 0U) {
        (void)snprintf(reason, capacity, "no-entry ipra=0x%04X imask=%u bl=%u tcr=0x%04X",
                       (unsigned)(words[MAILBOX_END_IPRA_INDEX] & UINT32_C(0xFFFF)),
                       (unsigned)((words[MAILBOX_END_SR_INDEX] >> 4U) & UINT32_C(15)),
                       (unsigned)((words[MAILBOX_END_SR_INDEX] >> 28U) & UINT32_C(1)),
                       (unsigned)(words[MAILBOX_END_TCR_INDEX] & UINT32_C(0xFFFF)));
        return;
    }
    if (!sentinel) {
        (void)snprintf(reason, capacity, "missing-output");
        return;
    }
    if (first_entry_delta(host) != expect->first_entry_delta) {
        (void)snprintf(reason, capacity, "mismatch:first-entry-delta observed=0x%08X",
                       (unsigned)first_entry_delta(host));
        return;
    }
    if (entry_period(host) != expect->period) {
        (void)snprintf(reason, capacity, "mismatch:period observed=0x%08X", (unsigned)entry_period(host));
        return;
    }
    for (size_t i = 0U; i < expect->count; ++i) {
        if (words[expect->fields[i].index] != expect->fields[i].value) {
            (void)snprintf(reason, capacity, "mismatch:%s observed=0x%08X", expect->fields[i].name,
                           (unsigned)words[expect->fields[i].index]);
            return;
        }
    }
    (void)snprintf(reason, capacity, "pass");
}

static int load_words(db_machine *machine, const uint16_t *words, size_t count, uint32_t address) {
    uint8_t bytes[2048];
    if (count > sizeof(bytes) / 2U) return 0;
    for (size_t i = 0U; i < count; ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0x00FF));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
    return db_load(machine, bytes, count * 2U, address, address) == DB_OK;
}

/* FNV-1a 64 over a RAM window: a regression digest only, not a security hash. */
static uint64_t region_digest(const db_machine *machine, uint32_t base, uint32_t size) {
    static uint8_t window[SUITE_DIGEST_SIZE];
    uint64_t hash = UINT64_C(14695981039346656037);
    if (size > sizeof(window) || db_read_memory(machine, base, window, size) != DB_OK) return 0U;
    for (uint32_t i = 0U; i < size; ++i) {
        hash ^= (uint64_t)window[i];
        hash *= UINT64_C(1099511628211);
    }
    return hash;
}

static int same_state(const db_snapshot *a, const db_snapshot *b) {
    return memcmp(a->gpr, b->gpr, sizeof(a->gpr)) == 0 && a->pc == b->pc && a->loaded == b->loaded &&
        a->retired == b->retired && a->pending_branch == b->pending_branch &&
        a->branch_target == b->branch_target && a->t == b->t;
}

static int read_mailbox(const db_machine *machine, uint32_t *words, size_t count) {
    uint8_t bytes[128];
    if (count * 4U > sizeof(bytes) || db_read_memory(machine, SUITE_MAILBOX, bytes, count * 4U) != DB_OK) return 1;
    for (size_t i = 0U; i < count; ++i)
        words[i] = (uint32_t)bytes[i * 4U] | ((uint32_t)bytes[i * 4U + 1U] << 8U) |
            ((uint32_t)bytes[i * 4U + 2U] << 16U) | ((uint32_t)bytes[i * 4U + 3U] << 24U);
    return 0;
}

static void patch_long(uint16_t *words, size_t index, uint32_t value) {
    words[index] = (uint16_t)(value & UINT32_C(0xFFFF));
    words[index + 1U] = (uint16_t)(value >> 16U);
}

/* Replays the guest on a fresh machine one instruction per call and records the retired index of
 * the TSTR store, of every handler entry (the first handler instruction retires at the entry
 * index) and of every RTE. A stop ends the replay. */
static int observe_host(const uint16_t *words, size_t count, uint32_t budget, uint32_t store_pc,
                        uint32_t second_pc, uint32_t rte_pc, timer_host *host) {
    db_machine *machine = NULL;
    db_snapshot snapshot;
    db_run_result step;
    memset(host, 0, sizeof(*host));
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, words, count, SUITE_ENTRY));
    for (uint32_t i = 0U; i < budget; ++i) {
        CHECK(db_inspect(machine, &snapshot) == DB_OK);
        if (host->have_store == 0 && snapshot.pc == store_pc) {
            host->have_store = 1;
            host->store_index = snapshot.retired;
        }
        if (rte_pc != 0U && snapshot.pc == rte_pc) {
            if (host->rtes < HOST_MAX) host->rte_index[host->rtes] = snapshot.retired;
            ++host->rtes;
        }
        CHECK(db_run(machine, 1U, &step) == DB_OK);
        if (step.stop != DB_STOP_BUDGET) break;
        CHECK(db_inspect(machine, &snapshot) == DB_OK);
        if (snapshot.pc == second_pc) {
            if (host->entries < HOST_MAX) host->entry_index[host->entries] = snapshot.retired - 1U;
            if (host->entries == 0U) host->entry_address = snapshot.pc - 2U;
            ++host->entries;
        }
    }
    db_destroy(machine);
    return 0;
}

/* Runs one variant of the tracer and reports the single reason check_timer built from what was observed. */
static int run_check(const uint16_t *words, size_t count, uint32_t budget, const timer_expect *expect,
                     char *reason, size_t capacity) {
    db_machine *machine = NULL;
    db_run_result last;
    timer_host host;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, words, count, SUITE_ENTRY));
    CHECK(db_run(machine, budget, &last) == DB_OK);
    CHECK(observe_host(words, count, budget, TRACER_STORE_PC, TRACER_HANDLER_SECOND_PC, 0U, &host) == 0);
    check_timer(machine, &last, &host, expect, reason, capacity);
    db_destroy(machine);
    return 0;
}

static const timer_expect tracer_expect = {
    TRACER_EXPECTED_ENTRIES, TRACER_EXPECTED_DELTA, TRACER_EXPECTED_PERIOD,
    suite_timer_tracer_expected, TRACER_FIELD_COUNT
};

static int group_tracer(void) {
    db_machine *machine = NULL;
    db_machine *replay = NULL;
    db_run_result last;
    db_run_result again;
    db_snapshot before;
    db_snapshot after;
    timer_host host;
    char reason[160];
    uint8_t bytes[4];
    CHECK(TRACER_WORD_COUNT * 2U < TRACER_IMAGE_LIMIT);
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, case_timer_tracer_words, TRACER_WORD_COUNT, SUITE_ENTRY));
    CHECK(db_run(machine, TRACER_BUDGET, &last) == DB_OK);
    CHECK(observe_host(case_timer_tracer_words, TRACER_WORD_COUNT, TRACER_BUDGET, TRACER_STORE_PC,
                       TRACER_HANDLER_SECOND_PC, 0U, &host) == 0);
    check_timer(machine, &last, &host, &tracer_expect, reason, sizeof(reason));
    if (strcmp(reason, "pass") != 0) {
        (void)fprintf(stderr, "FAIL group=tracer reason=%s fault=0x%08X\n", reason, (unsigned)last.fault_address);
        db_destroy(machine);
        return 1;
    }
    CHECK(last.stop == DB_STOP_BUDGET && last.retired == TRACER_BUDGET);
    CHECK(db_read_memory(machine, SUITE_MAILBOX + 4U, bytes, sizeof(bytes)) == DB_OK);
    (void)printf("TRACER first-entry-delta=0x%08X period=0x%08X intevt=0x%08X vector-offset=0x%08X entries=%u\n",
                 (unsigned)first_entry_delta(&host), (unsigned)entry_period(&host),
                 (unsigned)((uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) | ((uint32_t)bytes[2] << 16U) |
                            ((uint32_t)bytes[3] << 24U)),
                 (unsigned)(host.entry_address - TRACER_VBR), host.entries);
    /* Reset replays the same program: identical state, identical RAM, identical entries. */
    CHECK(db_inspect(machine, &before) == DB_OK);
    {
        const uint64_t digest = region_digest(machine, SUITE_ENTRY, SUITE_DIGEST_SIZE);
        CHECK(digest != 0U);
        CHECK(db_reset(machine) == DB_OK);
        CHECK(db_run(machine, TRACER_BUDGET, &again) == DB_OK && again.stop == last.stop &&
              again.retired == last.retired && again.pc == last.pc);
        CHECK(db_inspect(machine, &after) == DB_OK && same_state(&before, &after));
        CHECK(region_digest(machine, SUITE_ENTRY, SUITE_DIGEST_SIZE) == digest);
    }
    CHECK(db_create(DB_SCENE_PROFILE_ID, &replay) == DB_OK && replay != NULL);
    CHECK(load_words(replay, case_timer_tracer_words, TRACER_WORD_COUNT, SUITE_ENTRY));
    CHECK(db_run(replay, TRACER_BUDGET, &again) == DB_OK);
    CHECK(db_inspect(replay, &after) == DB_OK && same_state(&before, &after));
    db_destroy(replay);
    db_destroy(machine);
    return 0;
}

/* ---- Shared helpers for the breadth groups ---------------------------------------------- */
typedef struct observed {
    db_run_result last;
    timer_host host;
    uint32_t mb[32];
    db_snapshot state;
    uint64_t digest;
} observed;

static int observe_run(const uint16_t *words, size_t count, uint32_t budget, uint32_t store_pc,
                       uint32_t second_pc, uint32_t rte_pc, observed *out) {
    db_machine *machine = NULL;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, words, count, SUITE_ENTRY));
    CHECK(db_run(machine, budget, &out->last) == DB_OK);
    CHECK(read_mailbox(machine, out->mb, 32U) == 0);
    CHECK(db_inspect(machine, &out->state) == DB_OK);
    out->digest = region_digest(machine, SUITE_ENTRY, SUITE_DIGEST_SIZE);
    CHECK(out->digest != 0U);
    db_destroy(machine);
    CHECK(observe_host(words, count, budget, store_pc, second_pc, rte_pc, &out->host) == 0);
    return 0;
}

static int match_fields(const uint32_t *mb, const timer_field *fields, size_t count) {
    for (size_t i = 0U; i < count; ++i) {
        current_row = fields[i].name;
        CHECK(mb[fields[i].index] == fields[i].value);
    }
    current_row = "";
    return 0;
}

static size_t drive_build(uint16_t *out, const drive_case *c) {
    memcpy(out, suite_timer_drive_words, sizeof(suite_timer_drive_words));
    patch_long(out, DRIVE_I_VBR, c->vbr);
    patch_long(out, DRIVE_I_IPRA1, c->ipra1);
    patch_long(out, DRIVE_I_TCOR, c->tcor);
    patch_long(out, DRIVE_I_TCNT, c->tcnt);
    patch_long(out, DRIVE_I_TCR1, c->tcr1);
    patch_long(out, DRIVE_I_SR1, c->sr1);
    patch_long(out, DRIVE_I_TSTR1, c->tstr1);
    patch_long(out, DRIVE_I_WAIT1, c->wait1);
    patch_long(out, DRIVE_I_IPRA2, c->ipra2);
    patch_long(out, DRIVE_I_TCR2, c->tcr2);
    patch_long(out, DRIVE_I_SR2, c->sr2);
    patch_long(out, DRIVE_I_WAIT2, c->wait2);
    patch_long(out, DRIVE_I_H_CLEAR, c->clear);
    return DRIVE_WORDS;
}

static int observe_drive(const drive_case *c, observed *out) {
    uint16_t words[DRIVE_WORDS];
    const size_t count = drive_build(words, c);
    return observe_run(words, count, c->budget, DRIVE_STORE_PC, HANDLER_SECOND_PC, HANDLER_RTE_PC, out);
}

/* One drive row against its literals: entries (guest and host agree), first-entry delta, the
 * entry's SSR and handler SR (IMASK unchanged), and the final IPRA, TCR0 and SR reads. The IPRA
 * read-back (a MOV.W read zero-extended by EXTU.W) must equal the second IPRA value written: the
 * register keeps all 16 bits as written and a later write replaces it. */
static int check_drive(const drive_case *c, observed *ob) {
    CHECK(observe_drive(c, ob) == 0);
    CHECK(ob->last.stop == DB_STOP_BUDGET && ob->mb[15] == SUITE_SENTINEL);
    CHECK(ob->mb[0] == c->entries && ob->host.entries == c->entries);
    CHECK(ob->host.rtes == c->entries);
    CHECK(first_entry_delta(&ob->host) == c->delta);
    if (c->entries != 0U) {
        CHECK(ob->mb[1] == UINT32_C(0x400));
        CHECK(ob->mb[3] == c->ssr && ob->mb[5] == c->handler_sr);
        CHECK(((ob->mb[5] >> 4U) & 15U) == ((ob->mb[3] >> 4U) & 15U));
    } else {
        CHECK(ob->mb[1] == 0U && ob->mb[3] == 0U && ob->mb[5] == 0U);
    }
    CHECK(ob->mb[10] == c->ipra2);
    CHECK(ob->mb[11] == c->end_tcr && ob->mb[9] == c->end_sr);
    return 0;
}

static char row_label[48];
static void set_row(const char *name, size_t index) {
    (void)snprintf(row_label, sizeof(row_label), "%s-%u", name, (unsigned)index);
    current_row = row_label;
}

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

/* ---- regs ---- */
#define REGS_BUDGET 120U
static int group_regs(void) {
    db_machine *machine = NULL;
    db_run_result last;
    uint32_t first[32];
    uint32_t second[32];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_timer_regs_words, ARRAY_COUNT(suite_timer_regs_words), SUITE_ENTRY));
    CHECK(db_run(machine, REGS_BUDGET, &last) == DB_OK && last.stop == DB_STOP_BUDGET);
    CHECK(read_mailbox(machine, first, 32U) == 0);
    CHECK(match_fields(first, suite_timer_regs_expected, ARRAY_COUNT(suite_timer_regs_expected)) == 0);
    /* The program wrote IPRA, TCR0 and TSTR: a reset must give the reset values again. */
    CHECK(db_reset(machine) == DB_OK);
    CHECK(db_run(machine, REGS_BUDGET, &last) == DB_OK && last.stop == DB_STOP_BUDGET);
    CHECK(read_mailbox(machine, second, 32U) == 0);
    CHECK(match_fields(second, suite_timer_regs_expected, ARRAY_COUNT(suite_timer_regs_expected)) == 0);
    CHECK(memcmp(first, second, sizeof(first)) == 0);
    db_destroy(machine);
    return 0;
}

/* ---- model ---- */
static int group_model(void) {
    static const uint32_t divisor[3] = {16U, 64U, 256U};
    uint32_t delta[3];
    observed ob;
    CHECK(ARRAY_COUNT(suite_timer_model_cases) == 3U);
    for (size_t i = 0U; i < 3U; ++i) {
        set_row("model", i);
        CHECK(check_drive(&suite_timer_model_cases[i], &ob) == 0);
        delta[i] = first_entry_delta(&ob.host);
        CHECK(delta[i] == divisor[i] * (3U + 1U));
    }
    current_row = "";
    (void)printf("MODEL divisor-4=%u divisor-16=%u divisor-64=%u first-entry-delta-4=0x%08X "
                 "first-entry-delta-16=0x%08X first-entry-delta-64=0x%08X\n",
                 (unsigned)(delta[0] / 4U), (unsigned)(delta[1] / 4U), (unsigned)(delta[2] / 4U),
                 (unsigned)delta[0], (unsigned)delta[1], (unsigned)delta[2]);
    return 0;
}

/* ---- count and unf (the count guest at each prescaler) ---- */
typedef struct count_case {
    uint32_t tpsc, k0, k1, k2;
    uint32_t mailbox[10];
} count_case;

static const count_case suite_timer_count_cases[] = {
    {0U, 7U, 13U, 5U, {2U, 1U, 0U, 7U, 7U, 6U, UINT32_C(0x100), UINT32_C(0x100), 0U, 0U}}, /* derived: /4, TCNT0 2 and TCOR0 7; pairs at anchor offsets 15, 47 and 63, TCR0 UNF 1 then write-1 kept, write-0 cleared, write-1 not set */
    {1U, 31U, 61U, 29U, {2U, 1U, 0U, 7U, 7U, 6U, UINT32_C(0x101), UINT32_C(0x101), 1U, 1U}}, /* derived: /16, the same pairs at offsets 63, 191 and 255 */
    {2U, 127U, 253U, 125U, {2U, 1U, 0U, 7U, 7U, 6U, UINT32_C(0x102), UINT32_C(0x102), 2U, 2U}}, /* derived: /64, the same pairs at offsets 255, 767 and 1023 */
};

#define COUNT_BUDGET 1100U
static int run_count(const count_case *c, uint32_t *mb) {
    uint16_t words[ARRAY_COUNT(suite_timer_count_words)];
    db_machine *machine = NULL;
    db_run_result last;
    memcpy(words, suite_timer_count_words, sizeof(words));
    patch_long(words, COUNT_I_TCR, c->tpsc);
    patch_long(words, COUNT_I_TCRU1, UINT32_C(0x100) | c->tpsc);
    patch_long(words, COUNT_I_TCRU0, c->tpsc);
    patch_long(words, COUNT_I_K0, c->k0);
    patch_long(words, COUNT_I_K1, c->k1);
    patch_long(words, COUNT_I_K2, c->k2);
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, words, ARRAY_COUNT(words), SUITE_ENTRY));
    CHECK(db_run(machine, COUNT_BUDGET, &last) == DB_OK && last.stop == DB_STOP_BUDGET);
    CHECK(read_mailbox(machine, mb, 32U) == 0);
    CHECK(mb[15] == SUITE_SENTINEL);
    db_destroy(machine);
    return 0;
}

static int group_count(void) {
    uint32_t mb[32];
    for (size_t i = 0U; i < ARRAY_COUNT(suite_timer_count_cases); ++i) {
        set_row("count", i);
        CHECK(run_count(&suite_timer_count_cases[i], mb) == 0);
        for (size_t j = 0U; j < 6U; ++j) CHECK(mb[j] == suite_timer_count_cases[i].mailbox[j]);
    }
    current_row = "";
    return 0;
}

static int group_unf(void) {
    uint32_t mb[32];
    for (size_t i = 0U; i < ARRAY_COUNT(suite_timer_count_cases); ++i) {
        set_row("unf", i);
        CHECK(run_count(&suite_timer_count_cases[i], mb) == 0);
        for (size_t j = 6U; j < 10U; ++j) CHECK(mb[j] == suite_timer_count_cases[i].mailbox[j]);
        /* set by the underflow, a 1 write keeps it, a 0 write clears it, a 1 write cannot set it */
        CHECK((mb[6] & UINT32_C(0x100)) != 0U && mb[7] == mb[6]);
        CHECK((mb[8] & UINT32_C(0x100)) == 0U && mb[9] == mb[8]);
    }
    current_row = "";
    return 0;
}

/* ---- period ---- */
static int group_period(void) {
    observed ob;
    const drive_case *c = &suite_timer_period_cases[0];
    CHECK(check_drive(c, &ob) == 0);
    CHECK(ob.host.entries == 3U && ob.host.rtes == 3U);
    CHECK(first_entry_delta(&ob.host) == 16U * (2U + 1U));
    /* three consecutive underflows, each TCOR0 + 1 ticks apart whatever the handler latency */
    CHECK(ob.host.entry_index[1] - ob.host.entry_index[0] == 16U * (5U + 1U));
    CHECK(ob.host.entry_index[2] - ob.host.entry_index[1] == 16U * (5U + 1U));
    return 0;
}

/* ---- coalesce ---- */
static int group_coalesce(void) {
    observed ob;
    CHECK(ARRAY_COUNT(suite_timer_coalesce_cases) == 3U);
    for (size_t i = 0U; i < ARRAY_COUNT(suite_timer_coalesce_cases); ++i) {
        set_row("coalesce", i);
        CHECK(check_drive(&suite_timer_coalesce_cases[i], &ob) == 0);
        if (i == 0U) {
            CHECK(ob.mb[11] == UINT32_C(0x100) && ob.mb[0] == 0U);
        } else if (i == 2U) {
            /* after the handler clears UNF the next entry is the next underflow, 16 * (3 + 1) * 4 = 256 after the anchor */
            CHECK(ob.host.entry_index[1] - (ob.host.store_index + 1U) == 16U * (3U + 1U) * 4U);
        }
    }
    current_row = "";
    return 0;
}

/* ---- zero-count: TCNT0 = TCOR0 = 0 is a one-tick period ---- */
static int group_zero_count(void) {
    observed ob;
    CHECK(ARRAY_COUNT(suite_timer_zero_cases) == 4U);
    for (size_t i = 0U; i < ARRAY_COUNT(suite_timer_zero_cases); ++i) {
        set_row("zero-count", i);
        CHECK(check_drive(&suite_timer_zero_cases[i], &ob) == 0);
        /* a count of zero reloads zero: TCNT0 reads 0 after the stop whatever the phase */
        CHECK(ob.mb[12] == 0U);
    }
    current_row = "";
    return 0;
}

/* ---- resync ---- */
#define RESYNC_BUDGET 482U
#define RESYNC_TCOR_BUDGET 130U
static int group_resync(void) {
    db_machine *machine = NULL;
    db_run_result last;
    uint32_t mb[32];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_timer_resync_words, ARRAY_COUNT(suite_timer_resync_words), SUITE_ENTRY));
    CHECK(db_run(machine, RESYNC_BUDGET, &last) == DB_OK && last.stop == DB_STOP_BUDGET);
    CHECK(read_mailbox(machine, mb, 32U) == 0);
    CHECK(match_fields(mb, suite_timer_resync_expected, ARRAY_COUNT(suite_timer_resync_expected)) == 0);
    db_destroy(machine);
    /* B6: a TCOR0 write after whole ticks have elapsed keeps the count and the phase (115 retired instructions to the sentinel store, then the spin) */
    machine = NULL;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_timer_resync_tcor_words, ARRAY_COUNT(suite_timer_resync_tcor_words), SUITE_ENTRY));
    CHECK(db_run(machine, RESYNC_TCOR_BUDGET, &last) == DB_OK && last.stop == DB_STOP_BUDGET);
    CHECK(read_mailbox(machine, mb, MAILBOX_WORDS) == 0);
    CHECK(match_fields(mb, suite_timer_resync_tcor_expected, ARRAY_COUNT(suite_timer_resync_tcor_expected)) == 0);
    db_destroy(machine);
    return 0;
}

/* ---- stopped: a timer with STR0 clear neither counts nor underflows ---- */
#define STOPPED_BUDGET 660U
static int group_stopped(void) {
    db_machine *machine = NULL;
    db_run_result last;
    uint32_t mb[32];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_timer_stopped_words, ARRAY_COUNT(suite_timer_stopped_words), SUITE_ENTRY));
    CHECK(db_run(machine, STOPPED_BUDGET, &last) == DB_OK && last.stop == DB_STOP_BUDGET);
    CHECK(read_mailbox(machine, mb, 32U) == 0);
    CHECK(match_fields(mb, suite_timer_stopped_expected, ARRAY_COUNT(suite_timer_stopped_expected)) == 0);
    db_destroy(machine);
    return 0;
}

/* ---- freeze: the instant at which a STR0 stop and a TPSC change take effect ---- */
#define FREEZE_BUDGET 180U
static int group_freeze(void) {
    db_machine *machine = NULL;
    db_run_result last;
    uint32_t mb[32];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_timer_freeze_words, ARRAY_COUNT(suite_timer_freeze_words), SUITE_ENTRY));
    CHECK(db_run(machine, FREEZE_BUDGET, &last) == DB_OK && last.stop == DB_STOP_BUDGET);
    CHECK(read_mailbox(machine, mb, 32U) == 0);
    CHECK(match_fields(mb, suite_timer_freeze_expected, ARRAY_COUNT(suite_timer_freeze_expected)) == 0);
    db_destroy(machine);
    return 0;
}

/* ---- accept-matrix ---- */
#define RB_BUDGET 170U
static int group_accept_matrix(void) {
    observed ob;
    CHECK(ARRAY_COUNT(suite_timer_matrix_cases) == 21U);
    for (size_t i = 0U; i < ARRAY_COUNT(suite_timer_matrix_cases); ++i) {
        set_row("matrix", i);
        CHECK(check_drive(&suite_timer_matrix_cases[i], &ob) == 0);
    }
    current_row = "";
    /* an interrupt taken while RB is already 1 swaps no bank */
    CHECK(observe_run(suite_timer_rb_words, ARRAY_COUNT(suite_timer_rb_words), RB_BUDGET, 0U, HANDLER_SECOND_PC,
                      HANDLER_RTE_PC, &ob) == 0);
    CHECK(ob.last.stop == DB_STOP_BUDGET);
    CHECK(match_fields(ob.mb, suite_timer_rb_expected, ARRAY_COUNT(suite_timer_rb_expected)) == 0);
    return 0;
}

/* ---- slot ---- */
#define SLOT_BUDGET 120U
static int check_slot(const uint16_t *words, size_t count, const timer_field *fields, size_t field_count) {
    observed ob;
    CHECK(observe_run(words, count, SLOT_BUDGET, SLOT_STORE_PC, HANDLER_SECOND_PC, HANDLER_RTE_PC, &ob) == 0);
    CHECK(ob.last.stop == DB_STOP_BUDGET);
    CHECK(match_fields(ob.mb, fields, field_count) == 0);
    CHECK(ob.host.entries == 1U && ob.host.rtes == 1U);
    /* the underflow is due 16 * (1 + 1) = 32 after the anchor; the delay slot sits on that boundary, so the entry follows it */
    CHECK(first_entry_delta(&ob.host) == 16U * (1U + 1U) + 1U);
    return 0;
}

static int group_slot(void) {
    CHECK(check_slot(suite_timer_slot_bra_words, ARRAY_COUNT(suite_timer_slot_bra_words),
                     suite_timer_slot_bra_expected, ARRAY_COUNT(suite_timer_slot_bra_expected)) == 0);
    CHECK(check_slot(suite_timer_slot_bfs_words, ARRAY_COUNT(suite_timer_slot_bfs_words),
                     suite_timer_slot_bfs_expected, ARRAY_COUNT(suite_timer_slot_bfs_expected)) == 0);
    return 0;
}

/* ---- P4 access guests ---- */
enum { PROFILE_DIAG = 0, PROFILE_SCENE = 1 };
typedef struct p4_case {
    uint16_t word;
    uint32_t address;
    int profile;
    db_stop stop;
    uint32_t fault;
} p4_case;

/* Pre-timer behaviour rows: every access here stopped LOAD_FAULT or STORE_FAULT at the access address with retired 0
 * before TMU0 existed, and must keep doing so. Rows are {access word, address, profile, stop, fault address}. */
static const p4_case suite_timer_p4_cases[] = {
    {UINT16_C(0x6210), UINT32_C(0xFFD80000), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80000)},
    {UINT16_C(0x2120), UINT32_C(0xFFD80000), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80000)},
    {UINT16_C(0x6212), UINT32_C(0xFFD80014), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80014)},
    {UINT16_C(0x2122), UINT32_C(0xFFD80014), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80014)},
    {UINT16_C(0x6212), UINT32_C(0xFFD80018), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80018)},
    {UINT16_C(0x2122), UINT32_C(0xFFD80018), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80018)},
    {UINT16_C(0x6211), UINT32_C(0xFFD8001C), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD8001C)},
    {UINT16_C(0x2121), UINT32_C(0xFFD8001C), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD8001C)},
    {UINT16_C(0x6210), UINT32_C(0xFE100004), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFE100004)},
    {UINT16_C(0x2120), UINT32_C(0xFE100004), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFE100004)},
    {UINT16_C(0x6211), UINT32_C(0xFFD00000), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD00000)},
    {UINT16_C(0x2121), UINT32_C(0xFFD00000), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD00000)},
    {UINT16_C(0x6211), UINT32_C(0xFFD00008), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD00008)},
    {UINT16_C(0x2121), UINT32_C(0xFFD00008), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD00008)},
    {UINT16_C(0x6211), UINT32_C(0xFFD0000C), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD0000C)},
    {UINT16_C(0x2121), UINT32_C(0xFFD0000C), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD0000C)},
    {UINT16_C(0x6210), UINT32_C(0x1FD80004), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0x1FD80004)},
    {UINT16_C(0x2120), UINT32_C(0x1FD80004), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0x1FD80004)},
    {UINT16_C(0x6212), UINT32_C(0x1FD80008), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0x1FD80008)},
    {UINT16_C(0x2122), UINT32_C(0x1FD80008), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0x1FD80008)},
    {UINT16_C(0x6212), UINT32_C(0x1FD8000C), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0x1FD8000C)},
    {UINT16_C(0x2122), UINT32_C(0x1FD8000C), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0x1FD8000C)},
    {UINT16_C(0x6211), UINT32_C(0x1FD80010), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0x1FD80010)},
    {UINT16_C(0x2121), UINT32_C(0x1FD80010), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0x1FD80010)},
    {UINT16_C(0x6211), UINT32_C(0x1FD00004), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0x1FD00004)},
    {UINT16_C(0x2121), UINT32_C(0x1FD00004), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0x1FD00004)},
    {UINT16_C(0x6211), UINT32_C(0xFFD80004), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80004)},
    {UINT16_C(0x2121), UINT32_C(0xFFD80004), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80004)},
    {UINT16_C(0x6212), UINT32_C(0xFFD80004), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80004)},
    {UINT16_C(0x2122), UINT32_C(0xFFD80004), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80004)},
    {UINT16_C(0x6210), UINT32_C(0xFFD80008), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80008)},
    {UINT16_C(0x2120), UINT32_C(0xFFD80008), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80008)},
    {UINT16_C(0x6211), UINT32_C(0xFFD80008), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80008)},
    {UINT16_C(0x2121), UINT32_C(0xFFD80008), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80008)},
    {UINT16_C(0x6210), UINT32_C(0xFFD8000C), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD8000C)},
    {UINT16_C(0x2120), UINT32_C(0xFFD8000C), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD8000C)},
    {UINT16_C(0x6211), UINT32_C(0xFFD8000C), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD8000C)},
    {UINT16_C(0x2121), UINT32_C(0xFFD8000C), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD8000C)},
    {UINT16_C(0x6210), UINT32_C(0xFFD80010), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80010)},
    {UINT16_C(0x2120), UINT32_C(0xFFD80010), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80010)},
    {UINT16_C(0x6212), UINT32_C(0xFFD80010), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80010)},
    {UINT16_C(0x2122), UINT32_C(0xFFD80010), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80010)},
    {UINT16_C(0x6210), UINT32_C(0xFFD00004), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD00004)},
    {UINT16_C(0x2120), UINT32_C(0xFFD00004), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD00004)},
    {UINT16_C(0x6212), UINT32_C(0xFFD00004), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD00004)},
    {UINT16_C(0x2122), UINT32_C(0xFFD00004), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD00004)},
    {UINT16_C(0x6211), UINT32_C(0xFFD80009), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80009)},
    {UINT16_C(0x2121), UINT32_C(0xFFD80009), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80009)},
    {UINT16_C(0x6212), UINT32_C(0xFFD8000E), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD8000E)},
    {UINT16_C(0x2122), UINT32_C(0xFFD8000E), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD8000E)},
    {UINT16_C(0x6211), UINT32_C(0xFFD80011), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80011)},
    {UINT16_C(0x2121), UINT32_C(0xFFD80011), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80011)},
    {UINT16_C(0x6211), UINT32_C(0xFFD00005), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD00005)},
    {UINT16_C(0x2121), UINT32_C(0xFFD00005), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD00005)},
    {UINT16_C(0x6210), UINT32_C(0xFFD80009), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80009)},
    {UINT16_C(0x2120), UINT32_C(0xFFD80009), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80009)},
    {UINT16_C(0x6210), UINT32_C(0xFFD8000D), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD8000D)},
    {UINT16_C(0x2120), UINT32_C(0xFFD8000D), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD8000D)},
    {UINT16_C(0x6210), UINT32_C(0xFFD80011), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80011)},
    {UINT16_C(0x2120), UINT32_C(0xFFD80011), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80011)},
    {UINT16_C(0x6210), UINT32_C(0xFFD80000), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80000)},
    {UINT16_C(0x2120), UINT32_C(0xFFD80000), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80000)},
    {UINT16_C(0x6212), UINT32_C(0xFFD80014), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80014)},
    {UINT16_C(0x2122), UINT32_C(0xFFD80014), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80014)},
    {UINT16_C(0x6212), UINT32_C(0xFFD80018), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80018)},
    {UINT16_C(0x2122), UINT32_C(0xFFD80018), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80018)},
    {UINT16_C(0x6211), UINT32_C(0xFFD8001C), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD8001C)},
    {UINT16_C(0x2121), UINT32_C(0xFFD8001C), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD8001C)},
    {UINT16_C(0x6210), UINT32_C(0xFE100004), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFE100004)},
    {UINT16_C(0x2120), UINT32_C(0xFE100004), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFE100004)},
    {UINT16_C(0x6211), UINT32_C(0xFFD00000), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD00000)},
    {UINT16_C(0x2121), UINT32_C(0xFFD00000), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD00000)},
    {UINT16_C(0x6211), UINT32_C(0xFFD00008), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD00008)},
    {UINT16_C(0x2121), UINT32_C(0xFFD00008), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD00008)},
    {UINT16_C(0x6211), UINT32_C(0xFFD0000C), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD0000C)},
    {UINT16_C(0x2121), UINT32_C(0xFFD0000C), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD0000C)},
};

/* Diagnostic profile: every TMU0 and IPRA register at each width through the forms that profile decodes. */
static const p4_case suite_timer_diag_cases[] = {
    {UINT16_C(0x6210), UINT32_C(0xFFD80004), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80004)},
    {UINT16_C(0x2120), UINT32_C(0xFFD80004), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80004)},
    {UINT16_C(0x6211), UINT32_C(0xFFD80004), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80004)},
    {UINT16_C(0x2121), UINT32_C(0xFFD80004), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80004)},
    {UINT16_C(0x6212), UINT32_C(0xFFD80004), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80004)},
    {UINT16_C(0x2122), UINT32_C(0xFFD80004), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80004)},
    {UINT16_C(0x6210), UINT32_C(0xFFD80008), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80008)},
    {UINT16_C(0x2120), UINT32_C(0xFFD80008), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80008)},
    {UINT16_C(0x6211), UINT32_C(0xFFD80008), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80008)},
    {UINT16_C(0x2121), UINT32_C(0xFFD80008), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80008)},
    {UINT16_C(0x6212), UINT32_C(0xFFD80008), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80008)},
    {UINT16_C(0x2122), UINT32_C(0xFFD80008), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80008)},
    {UINT16_C(0x6210), UINT32_C(0xFFD8000C), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD8000C)},
    {UINT16_C(0x2120), UINT32_C(0xFFD8000C), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD8000C)},
    {UINT16_C(0x6211), UINT32_C(0xFFD8000C), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD8000C)},
    {UINT16_C(0x2121), UINT32_C(0xFFD8000C), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD8000C)},
    {UINT16_C(0x6212), UINT32_C(0xFFD8000C), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD8000C)},
    {UINT16_C(0x2122), UINT32_C(0xFFD8000C), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD8000C)},
    {UINT16_C(0x6210), UINT32_C(0xFFD80010), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80010)},
    {UINT16_C(0x2120), UINT32_C(0xFFD80010), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80010)},
    {UINT16_C(0x6211), UINT32_C(0xFFD80010), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80010)},
    {UINT16_C(0x2121), UINT32_C(0xFFD80010), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80010)},
    {UINT16_C(0x6212), UINT32_C(0xFFD80010), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD80010)},
    {UINT16_C(0x2122), UINT32_C(0xFFD80010), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD80010)},
    {UINT16_C(0x6210), UINT32_C(0xFFD00004), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD00004)},
    {UINT16_C(0x2120), UINT32_C(0xFFD00004), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD00004)},
    {UINT16_C(0x6211), UINT32_C(0xFFD00004), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD00004)},
    {UINT16_C(0x2121), UINT32_C(0xFFD00004), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD00004)},
    {UINT16_C(0x6212), UINT32_C(0xFFD00004), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFD00004)},
    {UINT16_C(0x2122), UINT32_C(0xFFD00004), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFD00004)},
};

static const char *stop_name(db_stop stop) {
    return (unsigned)stop < sizeof(stop_names) / sizeof(stop_names[0]) ? stop_names[(unsigned)stop] : "DB_STOP_UNKNOWN";
}

/* A stopped run must repeat identically: retired 0, same pc, state and RAM unchanged, and a zero budget does nothing. */
static int stable_fault(db_machine *machine, db_stop stop, uint16_t opcode, uint32_t fault_address,
                        uint32_t base, uint32_t size) {
    db_snapshot before, after;
    db_run_result first, second, zero;
    const uint64_t digest = region_digest(machine, base, size);
    CHECK(digest != 0U && db_inspect(machine, &before) == DB_OK);
    CHECK(db_run(machine, 1U, &first) == DB_OK && first.stop == stop && first.retired == 0U &&
          first.opcode == opcode && first.fault_address == fault_address && first.pc == before.pc &&
          first.cumulative_retired == before.retired);
    CHECK(db_inspect(machine, &after) == DB_OK && same_state(&before, &after));
    CHECK(region_digest(machine, base, size) == digest);
    CHECK(db_run(machine, 1U, &second) == DB_OK && second.stop == first.stop &&
          second.retired == 0U && second.opcode == first.opcode && second.pc == first.pc &&
          second.fault_address == first.fault_address &&
          second.cumulative_retired == first.cumulative_retired);
    CHECK(db_run(machine, 0U, &zero) == DB_OK && zero.retired == 0U && zero.stop == DB_STOP_BUDGET);
    CHECK(db_inspect(machine, &after) == DB_OK && same_state(&before, &after));
    return 0;
}

/* Builds the one-access guest. R1 carries the address. The scene guest loads it from a pool word;
 * the diagnostic guest (256 bytes of RAM, no PC-relative loads) builds it from MOV #imm, ADD Rm,Rn
 * and ADD #imm only: four signed bytes joined by eight doublings each. */
static size_t build_p4_guest(const p4_case *row, uint16_t *words, size_t *prefix) {
    if (row->profile == PROFILE_SCENE) {
        words[0] = UINT16_C(0xD101);
        words[1] = row->word;
        words[2] = UINT16_C(0x0009);
        words[3] = UINT16_C(0x0000);
        words[4] = (uint16_t)(row->address & UINT32_C(0xFFFF));
        words[5] = (uint16_t)(row->address >> 16U);
        *prefix = 1U;
        return 6U;
    }
    int digits[4];
    int carry = 0;
    size_t count = 0U;
    for (unsigned i = 0U; i < 4U; ++i) {
        int digit = (int)((row->address >> (8U * i)) & UINT32_C(0xFF)) + carry;
        carry = digit >= 128 ? 1 : 0;
        digits[i] = digit >= 128 ? digit - 256 : digit;
    }
    words[count++] = (uint16_t)(UINT16_C(0xE100) | (uint16_t)((unsigned)digits[3] & 0xFFU));
    for (int i = 2; i >= 0; --i) {
        for (unsigned j = 0U; j < 8U; ++j) words[count++] = UINT16_C(0x311C);
        words[count++] = (uint16_t)(UINT16_C(0x7100) | (uint16_t)((unsigned)digits[i] & 0xFFU));
    }
    *prefix = count;
    words[count++] = row->word;
    return count;
}

#define VRAM_BYTES DB_SCENE_VRAM_SIZE
static uint8_t vram_saved[VRAM_BYTES];
static uint8_t vram_now[VRAM_BYTES];

static int run_p4_row(db_machine *const machines[2], const p4_case *row, int print) {
    db_machine *machine = machines[row->profile == PROFILE_SCENE ? 1 : 0];
    const uint32_t ram_span = row->profile == PROFILE_SCENE ? SUITE_DIGEST_SIZE : DB_RAM_SIZE;
    uint16_t words[64];
    size_t prefix = 0U;
    db_run_result prepared, access;
    db_snapshot before, after;
    uint8_t canary[4];
    const size_t count = build_p4_guest(row, words, &prefix);
    CHECK(count != 0U && load_words(machine, words, count, SUITE_ENTRY));
    CHECK(db_run(machine, (uint32_t)prefix, &prepared) == DB_OK && prepared.stop == DB_STOP_BUDGET &&
          prepared.retired == (uint32_t)prefix);
    const uint64_t ram_digest = region_digest(machine, SUITE_ENTRY, ram_span);
    CHECK(ram_digest != 0U && db_inspect(machine, &before) == DB_OK);
    if (row->profile == PROFILE_SCENE)
        CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE, vram_saved, DB_SCENE_VRAM_SIZE) == DB_OK);
    CHECK(db_run(machine, 1U, &access) == DB_OK);
    if (print != 0)
        (void)printf("P4 %s 0x%04X 0x%08X stop=%s fault=0x%08X retired=%u\n",
                     row->profile == PROFILE_SCENE ? "scene" : "diag", (unsigned)row->word,
                     (unsigned)row->address, stop_name(access.stop), (unsigned)access.fault_address,
                     (unsigned)access.retired);
    CHECK(access.stop == row->stop && access.fault_address == row->fault && access.retired == 0U &&
          access.opcode == row->word);
    CHECK(db_inspect(machine, &after) == DB_OK && same_state(&before, &after));
    CHECK(region_digest(machine, SUITE_ENTRY, ram_span) == ram_digest);
    if (row->profile == PROFILE_SCENE) {
        CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE, vram_now, DB_SCENE_VRAM_SIZE) == DB_OK);
        CHECK(memcmp(vram_saved, vram_now, DB_SCENE_VRAM_SIZE) == 0);
    }
    memset(canary, 0xA5, sizeof(canary));
    CHECK(db_read_memory(machine, row->address, canary, sizeof(canary)) == DB_INVALID_ARGUMENT);
    CHECK(canary[0] == 0xA5U && canary[3] == 0xA5U);
    CHECK(stable_fault(machine, row->stop, row->word, row->fault, SUITE_ENTRY, ram_span) == 0);
    return 0;
}

static int run_p4_table(const p4_case *rows, size_t count, int print) {
    db_machine *machines[2] = {NULL, NULL};
    CHECK(db_create(DB_PROFILE_ID, &machines[0]) == DB_OK && machines[0] != NULL);
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machines[1]) == DB_OK && machines[1] != NULL);
    int failed = 0;
    for (size_t i = 0U; i < count && failed == 0; ++i) {
        set_row("p4", i);
        failed = run_p4_row(machines, &rows[i], print);
    }
    current_row = "";
    db_destroy(machines[0]);
    db_destroy(machines[1]);
    return failed;
}

static int group_p4_neighbours(void) {
    return run_p4_table(suite_timer_p4_cases, ARRAY_COUNT(suite_timer_p4_cases), 1);
}

/* ---- refusals and width masks ---- */
/* Layout: LDR R1 addr, LDR R2 value, store R2 to @R1, load @R1 into R3, two NOPs, then the pool. */
static size_t build_access_guest(uint16_t *words, uint32_t address, uint32_t value, uint16_t store, uint16_t load) {
    memset(words, 0, 14U * sizeof(uint16_t));
    words[0] = UINT16_C(0xD104);
    words[1] = UINT16_C(0xD205);
    words[2] = store;
    words[3] = load;
    words[4] = UINT16_C(0x0009);
    words[5] = UINT16_C(0x0009);
    words[10] = (uint16_t)(address & UINT32_C(0xFFFF));
    words[11] = (uint16_t)(address >> 16U);
    words[12] = (uint16_t)(value & UINT32_C(0xFFFF));
    words[13] = (uint16_t)(value >> 16U);
    return 14U;
}

typedef struct refusal_row {
    uint32_t address;
    uint32_t value;
    uint16_t store;
} refusal_row;

/* TCR0 values 3 to 7 (TPSC 3-7, manual TPSC encodings beyond /64), 8 and 0x10 (CKEG), 0x40, 0x80 and 0x200 (reserved bits);
 * TSTR values 2 and 4 (STR1, STR2) and 0x80 (reserved). Stores are MOV.W for TCR0 and MOV.B for TSTR. */
static const refusal_row suite_timer_refusal_rows[] = {
    {UINT32_C(0xFFD80010), UINT32_C(0x0003), UINT16_C(0x2121)}, {UINT32_C(0xFFD80010), UINT32_C(0x0004), UINT16_C(0x2121)},
    {UINT32_C(0xFFD80010), UINT32_C(0x0005), UINT16_C(0x2121)}, {UINT32_C(0xFFD80010), UINT32_C(0x0006), UINT16_C(0x2121)},
    {UINT32_C(0xFFD80010), UINT32_C(0x0007), UINT16_C(0x2121)}, {UINT32_C(0xFFD80010), UINT32_C(0x0008), UINT16_C(0x2121)},
    {UINT32_C(0xFFD80010), UINT32_C(0x0010), UINT16_C(0x2121)}, {UINT32_C(0xFFD80010), UINT32_C(0x0040), UINT16_C(0x2121)},
    {UINT32_C(0xFFD80010), UINT32_C(0x0080), UINT16_C(0x2121)}, {UINT32_C(0xFFD80010), UINT32_C(0x0200), UINT16_C(0x2121)},
    {UINT32_C(0xFFD80004), UINT32_C(0x0002), UINT16_C(0x2120)}, {UINT32_C(0xFFD80004), UINT32_C(0x0004), UINT16_C(0x2120)},
    {UINT32_C(0xFFD80004), UINT32_C(0x0080), UINT16_C(0x2120)},
};

static int group_refusals(void) {
    uint16_t words[14];
    db_machine *machine = NULL;
    db_snapshot before, after;
    db_run_result prepared, access;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t i = 0U; i < ARRAY_COUNT(suite_timer_refusal_rows); ++i) {
        const refusal_row *row = &suite_timer_refusal_rows[i];
        set_row("refusal", i);
        CHECK(load_words(machine, words, build_access_guest(words, row->address, row->value, row->store, UINT16_C(0x6312)),
                         SUITE_ENTRY));
        CHECK(db_run(machine, 2U, &prepared) == DB_OK && prepared.retired == 2U);
        CHECK(db_inspect(machine, &before) == DB_OK);
        const uint64_t digest = region_digest(machine, SUITE_ENTRY, SUITE_DIGEST_SIZE);
        CHECK(db_run(machine, 1U, &access) == DB_OK);
        CHECK(access.stop == DB_STOP_UNSUPPORTED_OPCODE && access.retired == 0U && access.fault_address == row->address &&
              access.opcode == row->store && access.pc == before.pc);
        CHECK(db_inspect(machine, &after) == DB_OK && same_state(&before, &after));
        CHECK(region_digest(machine, SUITE_ENTRY, SUITE_DIGEST_SIZE) == digest);
        CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, row->store, row->address, SUITE_ENTRY,
                           SUITE_DIGEST_SIZE) == 0);
    }
    current_row = "";
    /* Width masks: a 16-bit store of 0xFFFF0020 to TCR0 and an 8-bit store of 0xFFFFFF01 to TSTR are accepted. */
    CHECK(load_words(machine, words, build_access_guest(words, UINT32_C(0xFFD80010), UINT32_C(0xFFFF0020), UINT16_C(0x2121),
                                                       UINT16_C(0x6311)), SUITE_ENTRY));
    CHECK(db_run(machine, 4U, &access) == DB_OK && access.stop == DB_STOP_BUDGET && access.retired == 4U);
    CHECK(db_inspect(machine, &after) == DB_OK && after.gpr[3] == UINT32_C(0x00000020));
    CHECK(load_words(machine, words, build_access_guest(words, UINT32_C(0xFFD80004), UINT32_C(0xFFFFFF01), UINT16_C(0x2120),
                                                       UINT16_C(0x6310)), SUITE_ENTRY));
    CHECK(db_run(machine, 4U, &access) == DB_OK && access.stop == DB_STOP_BUDGET && access.retired == 4U);
    CHECK(db_inspect(machine, &after) == DB_OK && after.gpr[3] == UINT32_C(0x00000001));
    /* IPRA 0xF000 reads back through MOV.W with the sign extended. */
    CHECK(load_words(machine, words, build_access_guest(words, UINT32_C(0xFFD00004), UINT32_C(0xF000), UINT16_C(0x2121),
                                                       UINT16_C(0x6311)), SUITE_ENTRY));
    CHECK(db_run(machine, 4U, &access) == DB_OK && access.stop == DB_STOP_BUDGET && access.retired == 4U);
    CHECK(db_inspect(machine, &after) == DB_OK && after.gpr[3] == UINT32_C(0xFFFFF000));
    /* IPRA keeps all 16 bits as written (the manual gives meaning to bits 15:12 only) and every one reads back, sign-extended. */
    {
        static const uint32_t written[3] = {UINT32_C(0x1234), UINT32_C(0x0FF1), UINT32_C(0xFFFF)};
        static const uint32_t read_back[3] = {UINT32_C(0x00001234), UINT32_C(0x00000FF1), UINT32_C(0xFFFFFFFF)};
        for (size_t i = 0U; i < 3U; ++i) {
            set_row("ipra-width", i);
            CHECK(load_words(machine, words, build_access_guest(words, UINT32_C(0xFFD00004), written[i], UINT16_C(0x2121),
                                                               UINT16_C(0x6311)), SUITE_ENTRY));
            CHECK(db_run(machine, 4U, &access) == DB_OK && access.stop == DB_STOP_BUDGET && access.retired == 4U);
            CHECK(db_inspect(machine, &after) == DB_OK && after.gpr[3] == read_back[i]);
        }
        current_row = "";
    }
    db_destroy(machine);
    return 0;
}

/* ---- p4-forms ---- */
/* Layout: LDR R1 addr, LDR R3 value, LDC R3,VBR, then the form under test and a read-back, NOP, pool. */
typedef struct form_row {
    uint32_t address;       /* the register address the form touches */
    uint16_t form;          /* MOV.L @R1+,R2 or STC.L VBR,@-R1 */
    int accepted;
} form_row;

static size_t build_form_guest(uint16_t *words, const form_row *row) {
    const uint32_t pointer = row->form == UINT16_C(0x6216) ? row->address : row->address + 4U;
    memset(words, 0, 16U * sizeof(uint16_t));
    words[0] = UINT16_C(0xD105);
    words[1] = UINT16_C(0xD306);
    words[2] = UINT16_C(0x432E);
    words[3] = row->form;
    words[4] = row->form == UINT16_C(0x6216) ? UINT16_C(0x0009) : UINT16_C(0x6412);
    words[5] = UINT16_C(0x0009);
    words[12] = (uint16_t)(pointer & UINT32_C(0xFFFF));
    words[13] = (uint16_t)(pointer >> 16U);
    words[14] = UINT16_C(0x5A50);
    words[15] = UINT16_C(0xA5A5);
    return 16U;
}

static const form_row suite_timer_form_rows[] = {
    {UINT32_C(0xFFD80008), UINT16_C(0x6216), 1}, {UINT32_C(0xFFD8000C), UINT16_C(0x6216), 1},
    {UINT32_C(0xFFD80008), UINT16_C(0x4123), 1}, {UINT32_C(0xFFD8000C), UINT16_C(0x4123), 1},
    {UINT32_C(0xFFD80004), UINT16_C(0x6216), 0}, {UINT32_C(0xFFD80010), UINT16_C(0x6216), 0},
    {UINT32_C(0xFFD00004), UINT16_C(0x6216), 0}, {UINT32_C(0xFFD80004), UINT16_C(0x4123), 0},
    {UINT32_C(0xFFD80010), UINT16_C(0x4123), 0}, {UINT32_C(0xFFD00004), UINT16_C(0x4123), 0},
};

static int group_p4_forms(void) {
    uint16_t words[16];
    db_machine *machine = NULL;
    db_snapshot before, after;
    db_run_result run;
    unsigned accepted = 0U, refused = 0U, diagnostic = 0U, mismatched = 0U;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t i = 0U; i < ARRAY_COUNT(suite_timer_form_rows); ++i) {
        const form_row *row = &suite_timer_form_rows[i];
        const int load = row->form == UINT16_C(0x6216);
        set_row("form", i);
        CHECK(load_words(machine, words, build_form_guest(words, row), SUITE_ENTRY));
        CHECK(db_run(machine, 3U, &run) == DB_OK && run.retired == 3U);
        CHECK(db_inspect(machine, &before) == DB_OK);
        if (row->accepted != 0) {
            CHECK(db_run(machine, 2U, &run) == DB_OK && run.stop == DB_STOP_BUDGET && run.retired == 2U);
            CHECK(db_inspect(machine, &after) == DB_OK);
            if (load) {
                /* the register resets to all ones, and the pointer moves on by four */
                if (after.gpr[2] != UINT32_C(0xFFFFFFFF) || after.gpr[1] != row->address + 4U) ++mismatched;
            } else {
                /* the VBR value 0xA5A55A50 was stored at the register and is read back, and the pointer moved down by four */
                if (after.gpr[4] != UINT32_C(0xA5A55A50) || after.gpr[1] != row->address) ++mismatched;
            }
            ++accepted;
        } else {
            CHECK(db_run(machine, 1U, &run) == DB_OK);
            CHECK(run.stop == (load ? DB_STOP_LOAD_FAULT : DB_STOP_STORE_FAULT) && run.retired == 0U &&
                  run.fault_address == row->address && run.opcode == row->form);
            CHECK(db_inspect(machine, &after) == DB_OK && same_state(&before, &after));
            ++refused;
        }
    }
    current_row = "";
    db_destroy(machine);
    CHECK(run_p4_table(suite_timer_diag_cases, ARRAY_COUNT(suite_timer_diag_cases), 0) == 0);
    diagnostic = (unsigned)ARRAY_COUNT(suite_timer_diag_cases);
    (void)printf("P4-FORMS accepted=%u refused=%u diagnostic=%u mismatched=%u\n", accepted, refused, diagnostic, mismatched);
    CHECK(mismatched == 0U && accepted == 4U && refused == 6U);
    return 0;
}

/* ---- split sweep ---- */
typedef struct run_view {
    db_snapshot snap;
    uint64_t digest;
    uint32_t entries;
} run_view;

static int capture_view(const db_machine *machine, run_view *view) {
    uint32_t word = 0U;
    CHECK(db_inspect(machine, &view->snap) == DB_OK);
    view->digest = region_digest(machine, SUITE_ENTRY, SUITE_DIGEST_SIZE);
    CHECK(view->digest != 0U && read_mailbox(machine, &word, 1U) == 0);
    view->entries = word;
    return 0;
}

/* "same", or the first divergent field in the order retired, pc, registers, mailbox digest, entries, with a signed
 * delta (split minus whole) for the numeric fields. */
static void split_compare(const run_view *split, const run_view *whole, const char *label, char *reason, size_t capacity) {
    if (split->snap.retired != whole->snap.retired) {
        (void)snprintf(reason, capacity, "split-diverged at=%s field=retired delta=%+lld", label,
                       (long long)split->snap.retired - (long long)whole->snap.retired);
        return;
    }
    if (split->snap.pc != whole->snap.pc) {
        (void)snprintf(reason, capacity, "split-diverged at=%s field=pc delta=%+lld", label,
                       (long long)split->snap.pc - (long long)whole->snap.pc);
        return;
    }
    for (unsigned i = 0U; i < 16U; ++i) {
        if (split->snap.gpr[i] != whole->snap.gpr[i]) {
            (void)snprintf(reason, capacity, "split-diverged at=%s field=r%u delta=%+lld", label, i,
                           (long long)split->snap.gpr[i] - (long long)whole->snap.gpr[i]);
            return;
        }
    }
    if (split->snap.t != whole->snap.t || split->snap.pending_branch != whole->snap.pending_branch ||
        split->snap.branch_target != whole->snap.branch_target) {
        (void)snprintf(reason, capacity, "split-diverged at=%s field=flags", label);
        return;
    }
    if (split->digest != whole->digest) {
        (void)snprintf(reason, capacity, "split-diverged at=%s field=digest", label);
        return;
    }
    if (split->entries != whole->entries) {
        (void)snprintf(reason, capacity, "split-diverged at=%s field=entries delta=%+lld", label,
                       (long long)split->entries - (long long)whole->entries);
        return;
    }
    (void)snprintf(reason, capacity, "same");
}

typedef struct sweep_spec {
    const uint16_t *words;
    size_t count;
    uint32_t budget;
    uint32_t store_pc, second_pc, rte_pc;
    unsigned entries, rtes;
} sweep_spec;

#define SWEEP_MAX_BUDGET 1500U
static int run_split(db_machine *machine, const sweep_spec *spec, uint32_t k, run_view *view) {
    db_run_result first, second;
    CHECK(load_words(machine, spec->words, spec->count, SUITE_ENTRY));
    CHECK(db_run(machine, k, &first) == DB_OK && first.retired == k);
    CHECK(db_run(machine, spec->budget - k, &second) == DB_OK && second.retired == spec->budget - k);
    CHECK(capture_view(machine, view) == 0);
    return 0;
}

static int sweep_guest(const sweep_spec *spec) {
    static uint8_t mark[SWEEP_MAX_BUDGET + 1U];
    timer_host host;
    run_view whole, split, stepped;
    db_machine *reference = NULL;
    db_machine *stepper = NULL;
    db_machine *scratch = NULL;
    db_run_result run;
    char reason[96];
    uint64_t centers[3U * HOST_MAX];
    size_t center_count = 0U;
    CHECK(spec->budget <= SWEEP_MAX_BUDGET);
    CHECK(observe_host(spec->words, spec->count, spec->budget, spec->store_pc, spec->second_pc, spec->rte_pc, &host) == 0);
    /* the windows must contain exactly the entries and RTEs the guest is declared to take (compared, never "at least") */
    CHECK(host.have_store != 0 && host.entries == spec->entries && host.rtes == spec->rtes);
    centers[center_count++] = host.store_index;
    for (unsigned i = 0U; i < host.entries; ++i) centers[center_count++] = host.entry_index[i];
    for (unsigned i = 0U; i < host.rtes; ++i) centers[center_count++] = host.rte_index[i];
    memset(mark, 0, sizeof(mark));
    mark[0] = 1U;
    mark[spec->budget] = 1U;
    for (size_t c = 0U; c < center_count; ++c) {
        for (int64_t d = -10; d <= 10; ++d) {
            const int64_t k = (int64_t)centers[c] + d;
            if (k >= 0 && k <= (int64_t)spec->budget) mark[k] = 1U;
        }
    }
    CHECK(db_create(DB_SCENE_PROFILE_ID, &reference) == DB_OK && db_create(DB_SCENE_PROFILE_ID, &stepper) == DB_OK &&
          db_create(DB_SCENE_PROFILE_ID, &scratch) == DB_OK);
    CHECK(load_words(reference, spec->words, spec->count, SUITE_ENTRY) && load_words(stepper, spec->words, spec->count, SUITE_ENTRY));
    CHECK(db_run(reference, spec->budget, &run) == DB_OK && run.retired == spec->budget);
    CHECK(capture_view(reference, &whole) == 0);
    for (uint32_t k = 0U; k <= spec->budget; ++k) {
        if (mark[k] == 0U) continue;
        CHECK(run_split(scratch, spec, k, &split) == 0);
        split_compare(&split, &whole, "sweep", reason, sizeof(reason));
        if (strcmp(reason, "same") != 0) {
            (void)fprintf(stderr, "FAIL group=%s k=%u %s\n", current_group, (unsigned)k, reason);
            db_destroy(reference);
            db_destroy(stepper);
            db_destroy(scratch);
            return 1;
        }
        ++checks;
    }
    for (uint32_t i = 0U; i < spec->budget; ++i) CHECK(db_run(stepper, 1U, &run) == DB_OK && run.retired == 1U);
    CHECK(capture_view(stepper, &stepped) == 0);
    split_compare(&stepped, &whole, "single-steps", reason, sizeof(reason));
    CHECK(strcmp(reason, "same") == 0);
    db_destroy(reference);
    db_destroy(stepper);
    db_destroy(scratch);
    return 0;
}

static int group_split(void) {
    uint16_t model16[DRIVE_WORDS];
    uint16_t period[DRIVE_WORDS];
    sweep_spec spec;
    CHECK(drive_build(model16, &suite_timer_model_cases[1]) == DRIVE_WORDS);
    CHECK(drive_build(period, &suite_timer_period_cases[0]) == DRIVE_WORDS);
    spec = (sweep_spec){case_timer_tracer_words, TRACER_WORD_COUNT, TRACER_BUDGET, TRACER_STORE_PC,
                        TRACER_HANDLER_SECOND_PC, TRACER_RTE_PC, 2U, 2U};
    set_row("split-tracer", 0U);
    CHECK(sweep_guest(&spec) == 0);
    spec = (sweep_spec){model16, DRIVE_WORDS, suite_timer_model_cases[1].budget, DRIVE_STORE_PC, HANDLER_SECOND_PC,
                        HANDLER_RTE_PC, 1U, 1U};
    set_row("split-prescaler", 0U);
    CHECK(sweep_guest(&spec) == 0);
    spec = (sweep_spec){suite_timer_slot_bra_words, ARRAY_COUNT(suite_timer_slot_bra_words), SLOT_BUDGET, SLOT_STORE_PC,
                        HANDLER_SECOND_PC, HANDLER_RTE_PC, 1U, 1U};
    set_row("split-slot", 0U);
    CHECK(sweep_guest(&spec) == 0);
    spec = (sweep_spec){period, DRIVE_WORDS, suite_timer_period_cases[0].budget, DRIVE_STORE_PC, HANDLER_SECOND_PC,
                        HANDLER_RTE_PC, 3U, 3U};
    set_row("split-period", 0U);
    CHECK(sweep_guest(&spec) == 0);
    current_row = "";
    return 0;
}

/* ---- budget ---- */
static int group_budget(void) {
    timer_host host;
    db_machine *machine = NULL;
    db_run_result run;
    db_snapshot state;
    uint32_t word = 0U;
    CHECK(observe_host(case_timer_tracer_words, TRACER_WORD_COUNT, TRACER_BUDGET, TRACER_STORE_PC,
                       TRACER_HANDLER_SECOND_PC, 0U, &host) == 0 && host.entries == 2U);
    const uint32_t due = (uint32_t)host.entry_index[0];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, case_timer_tracer_words, TRACER_WORD_COUNT, SUITE_ENTRY));
    /* the call ends exactly at the due boundary: the interrupted instruction is still next and nothing was entered */
    CHECK(db_run(machine, due, &run) == DB_OK && run.stop == DB_STOP_BUDGET && run.retired == due);
    CHECK(db_inspect(machine, &state) == DB_OK && state.pc == TRACER_SPC && state.retired == due);
    CHECK(read_mailbox(machine, &word, 1U) == 0 && word == 0U);
    CHECK(db_run(machine, 0U, &run) == DB_OK && run.retired == 0U && run.stop == DB_STOP_BUDGET);
    CHECK(db_inspect(machine, &state) == DB_OK && state.pc == TRACER_SPC && state.retired == due);
    /* the next one-instruction call enters once and retires the handler's first instruction */
    CHECK(db_run(machine, 1U, &run) == DB_OK && run.retired == 1U);
    CHECK(db_inspect(machine, &state) == DB_OK && state.pc == TRACER_HANDLER_SECOND_PC && state.retired == due + 1U);
    CHECK(db_run(machine, TRACER_BUDGET - due - 1U, &run) == DB_OK && run.retired == TRACER_BUDGET - due - 1U);
    CHECK(read_mailbox(machine, &word, 1U) == 0 && word == 2U);
    db_destroy(machine);
    /* a BL-held request survives call boundaries and is accepted once after BL clears, whatever the slice size */
    {
        const drive_case *held = &suite_timer_matrix_cases[16];
        const uint32_t slices[3] = {1U, 7U, 33U};
        uint16_t words[DRIVE_WORDS];
        run_view whole, sliced;
        char reason[96];
        CHECK(drive_build(words, held) == DRIVE_WORDS);
        CHECK(held->entries == 1U && held->sr1 == UINT32_C(0x50000070));
        CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && load_words(machine, words, DRIVE_WORDS, SUITE_ENTRY));
        CHECK(db_run(machine, held->budget, &run) == DB_OK && capture_view(machine, &whole) == 0 && whole.entries == 1U);
        db_destroy(machine);
        for (size_t s = 0U; s < 3U; ++s) {
            uint32_t done = 0U;
            CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && load_words(machine, words, DRIVE_WORDS, SUITE_ENTRY));
            while (done < held->budget) {
                const uint32_t slice = held->budget - done < slices[s] ? held->budget - done : slices[s];
                CHECK(db_run(machine, slice, &run) == DB_OK && run.retired == slice);
                done += slice;
            }
            CHECK(capture_view(machine, &sliced) == 0);
            split_compare(&sliced, &whole, "bl-held", reason, sizeof(reason));
            CHECK(strcmp(reason, "same") == 0 && sliced.entries == 1U);
            db_destroy(machine);
        }
    }
    return 0;
}

/* ---- replay ---- */
static int group_replay(void) {
    db_machine *machine = NULL;
    db_machine *fresh = NULL;
    db_run_result run;
    run_view first, second, solo;
    uint32_t mb[32];
    uint32_t solo_mb[32];
    char reason[96];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && db_create(DB_SCENE_PROFILE_ID, &fresh) == DB_OK);
    CHECK(load_words(fresh, case_timer_tracer_words, TRACER_WORD_COUNT, SUITE_ENTRY));
    CHECK(db_run(fresh, TRACER_BUDGET, &run) == DB_OK && capture_view(fresh, &solo) == 0 && solo.entries == 2U);
    /* run into the handler, then reset: the whole trace repeats */
    CHECK(load_words(machine, case_timer_tracer_words, TRACER_WORD_COUNT, SUITE_ENTRY));
    CHECK(db_run(machine, 100U, &run) == DB_OK && run.retired == 100U);
    CHECK(db_reset(machine) == DB_OK);
    CHECK(db_run(machine, TRACER_BUDGET, &run) == DB_OK && capture_view(machine, &first) == 0);
    split_compare(&first, &solo, "reset", reason, sizeof(reason));
    CHECK(strcmp(reason, "same") == 0);
    CHECK(db_reset(machine) == DB_OK && db_run(machine, TRACER_BUDGET, &run) == DB_OK && capture_view(machine, &second) == 0);
    split_compare(&second, &solo, "second-reset", reason, sizeof(reason));
    CHECK(strcmp(reason, "same") == 0);
    /* run into the handler again, then load another program: the register observations are the fresh ones */
    CHECK(db_reset(machine) == DB_OK && db_run(machine, 100U, &run) == DB_OK);
    CHECK(load_words(machine, suite_timer_regs_words, ARRAY_COUNT(suite_timer_regs_words), SUITE_ENTRY));
    CHECK(db_run(machine, REGS_BUDGET, &run) == DB_OK && read_mailbox(machine, mb, 32U) == 0);
    CHECK(match_fields(mb, suite_timer_regs_expected, ARRAY_COUNT(suite_timer_regs_expected)) == 0);
    CHECK(load_words(fresh, suite_timer_regs_words, ARRAY_COUNT(suite_timer_regs_words), SUITE_ENTRY));
    CHECK(db_run(fresh, REGS_BUDGET, &run) == DB_OK && read_mailbox(fresh, solo_mb, 32U) == 0);
    for (size_t i = 0U; i < 8U; ++i) CHECK(mb[i] == solo_mb[i]);
    db_destroy(machine);
    db_destroy(fresh);
    return 0;
}

/* ---- isolation ---- */
static int group_isolation(void) {
    uint16_t words[2][DRIVE_WORDS];
    db_machine *machine[2] = {NULL, NULL};
    timer_host host[2];
    observed solo[2];
    db_snapshot snapshot;
    db_run_result run;
    uint32_t mb[2][32];
    CHECK(ARRAY_COUNT(suite_timer_isolation_cases) == 2U);
    for (size_t i = 0U; i < 2U; ++i) {
        CHECK(drive_build(words[i], &suite_timer_isolation_cases[i]) == DRIVE_WORDS);
        CHECK(observe_drive(&suite_timer_isolation_cases[i], &solo[i]) == 0);
        memset(&host[i], 0, sizeof(host[i]));
        CHECK(db_create(DB_SCENE_PROFILE_ID, &machine[i]) == DB_OK && load_words(machine[i], words[i], DRIVE_WORDS, SUITE_ENTRY));
    }
    CHECK(solo[0].host.entries != solo[1].host.entries);
    /* single steps alternate between the two instances, so a shared timer field would show at once */
    const uint32_t budget = suite_timer_isolation_cases[0].budget > suite_timer_isolation_cases[1].budget
        ? suite_timer_isolation_cases[0].budget : suite_timer_isolation_cases[1].budget;
    for (uint32_t step = 0U; step < budget; ++step) {
        for (size_t i = 0U; i < 2U; ++i) {
            if (step >= suite_timer_isolation_cases[i].budget) continue;
            CHECK(db_run(machine[i], 1U, &run) == DB_OK && run.retired == 1U);
            CHECK(db_inspect(machine[i], &snapshot) == DB_OK);
            if (snapshot.pc == HANDLER_SECOND_PC) {
                if (host[i].entries < HOST_MAX) host[i].entry_index[host[i].entries] = snapshot.retired - 1U;
                ++host[i].entries;
            }
        }
    }
    for (size_t i = 0U; i < 2U; ++i) {
        set_row("isolation", i);
        CHECK(read_mailbox(machine[i], mb[i], 32U) == 0);
        CHECK(host[i].entries == solo[i].host.entries);
        for (unsigned e = 0U; e < host[i].entries && e < HOST_MAX; ++e) CHECK(host[i].entry_index[e] == solo[i].host.entry_index[e]);
        for (size_t w = 0U; w < 16U; ++w) CHECK(mb[i][w] == solo[i].mb[w]);
        CHECK(db_inspect(machine[i], &snapshot) == DB_OK && snapshot.retired == suite_timer_isolation_cases[i].budget);
        db_destroy(machine[i]);
    }
    current_row = "";
    return 0;
}

/* ---- units ---- */
static uint8_t frame_scratch[UINT32_C(1) << 20];

static int token_present(const char *list, const char *token) {
    const size_t length = strlen(token);
    for (const char *at = list; (at = strstr(at, token)) != NULL; at += length)
        if ((at == list || at[-1] == ',') && (at[length] == ',' || at[length] == '\0')) return 1;
    return 0;
}

static int group_units(void) {
    static const char *const added[] = {"interrupts-other-than-TMU0", "TMU1-2", "TOCR", "input-capture", "Holly-INTC",
                                        "VBlank", "retail-timing", "cycle-accurate", "interrupt-latency",
                                        "TMU0-time-synthetic", "SLEEP", "user-mode", "exception-reset-state"};
    db_profile profile;
    db_machine *machine = NULL;
    db_machine *entry = NULL;
    db_snapshot snapshot;
    db_run_result run;
    db_audio_snapshot audio;
    db_framebuffer_snapshot frame;
    uint8_t pcm[64];
    uint8_t word[4];
    timer_host host;
    uint32_t index_a[2] = {0U, 0U};
    unsigned entries = 0U;
    CHECK(db_get_profile(DB_SCENE_PROFILE_ID, &profile) == DB_OK);
    for (size_t i = 0U; i < ARRAY_COUNT(added); ++i) {
        set_row("token", i);
        CHECK(token_present(profile.unsupported, added[i]));
    }
    current_row = "";
    CHECK(!token_present(profile.unsupported, "interrupts") && !token_present(profile.unsupported, "TMU"));
    CHECK(db_get_profile(DB_PROFILE_ID, &profile) == DB_OK);
    CHECK(strcmp(profile.unsupported, "retail-reset,full-ram-map,full-exceptions,cycles,FPU,MMU,caches,devices,firmware,"
                                       "media,video,audio,input,persistence,snapshots") == 0);
    /* entry consumes no budget: a fresh run of E1 + 1 retires E1 + 1 and lands on the second handler word */
    CHECK(observe_host(case_timer_tracer_words, TRACER_WORD_COUNT, TRACER_BUDGET, TRACER_STORE_PC,
                       TRACER_HANDLER_SECOND_PC, 0U, &host) == 0 && host.entries == 2U);
    CHECK(db_create(DB_SCENE_PROFILE_ID, &entry) == DB_OK && load_words(entry, case_timer_tracer_words, TRACER_WORD_COUNT, SUITE_ENTRY));
    CHECK(db_run(entry, (uint32_t)host.entry_index[0] + 1U, &run) == DB_OK);
    CHECK(run.retired == (uint32_t)host.entry_index[0] + 1U && run.pc == TRACER_HANDLER_SECOND_PC);
    db_destroy(entry);
    /* audio, inspection, observer reads and framebuffer copies between single steps change no entry index */
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && load_words(machine, case_timer_tracer_words, TRACER_WORD_COUNT, SUITE_ENTRY));
    for (uint32_t i = 0U; i < TRACER_BUDGET; ++i) {
        CHECK(db_run(machine, 1U, &run) == DB_OK && run.stop == DB_STOP_BUDGET);
        (void)db_advance_audio(machine, 4U, pcm, sizeof(pcm), &audio);
        (void)db_copy_framebuffer(machine, frame_scratch, sizeof(frame_scratch), &frame);
        CHECK(db_read_memory(machine, SUITE_MAILBOX, word, sizeof(word)) == DB_OK);
        CHECK(db_inspect(machine, &snapshot) == DB_OK);
        if (snapshot.pc == TRACER_HANDLER_SECOND_PC) {
            if (entries < 2U) index_a[entries] = (uint32_t)snapshot.retired - 1U;
            ++entries;
        }
    }
    CHECK(entries == host.entries && index_a[0] == (uint32_t)host.entry_index[0] && index_a[1] == (uint32_t)host.entry_index[1]);
    {
        uint32_t mb[16];
        CHECK(read_mailbox(machine, mb, 16U) == 0);
        CHECK(match_fields(mb, suite_timer_tracer_expected, TRACER_FIELD_COUNT) == 0);
    }
    db_destroy(machine);
    return 0;
}

/* ---- dormant ---- */
#define DORM_BUDGET 200U
#define DORM_SCRATCH UINT32_C(0x8C020100)
static int run_dormant(int redirected, run_view *view, uint64_t *outside) {
    uint16_t words[ARRAY_COUNT(suite_timer_dormant_words)];
    db_machine *machine = NULL;
    db_run_result run;
    uint8_t bytes[0x100];
    memcpy(words, suite_timer_dormant_words, sizeof(words));
    if (redirected != 0) {
        patch_long(words, DORM_I_IPRA_A, DORM_SCRATCH);
        patch_long(words, DORM_I_TCOR_A, DORM_SCRATCH + 4U);
        patch_long(words, DORM_I_TCNT_A, DORM_SCRATCH + 8U);
        patch_long(words, DORM_I_TCR_A, DORM_SCRATCH + 12U);
        patch_long(words, DORM_I_TSTR_A, DORM_SCRATCH + 16U);
    }
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && load_words(machine, words, ARRAY_COUNT(words), SUITE_ENTRY));
    CHECK(db_run(machine, DORM_BUDGET, &run) == DB_OK && run.stop == DB_STOP_BUDGET && run.retired == DORM_BUDGET);
    CHECK(capture_view(machine, view) == 0);
    /* The program image is untouched by the guest, and the RAM outside the five scratch words (the mailbox side) is hashed. */
    {
        uint8_t image[ARRAY_COUNT(suite_timer_dormant_words) * 2U];
        uint64_t hash = UINT64_C(14695981039346656037);
        CHECK(db_read_memory(machine, SUITE_ENTRY, image, sizeof(image)) == DB_OK);
        for (size_t i = 0U; i < ARRAY_COUNT(words); ++i)
            CHECK(image[i * 2U] == (uint8_t)(words[i] & UINT16_C(0xFF)) && image[i * 2U + 1U] == (uint8_t)(words[i] >> 8U));
        CHECK(db_read_memory(machine, SUITE_MAILBOX, bytes, DORM_SCRATCH - SUITE_MAILBOX) == DB_OK);
        for (uint32_t i = 0U; i < DORM_SCRATCH - SUITE_MAILBOX; ++i) {
            hash ^= (uint64_t)bytes[i];
            hash *= UINT64_C(1099511628211);
        }
        CHECK(db_read_memory(machine, DORM_SCRATCH + 20U, bytes, 0xE0U) == DB_OK);
        for (size_t i = 0U; i < 0xE0U; ++i) {
            hash ^= (uint64_t)bytes[i];
            hash *= UINT64_C(1099511628211);
        }
        *outside = hash;
    }
    if (redirected != 0) {
        uint8_t scratch[20];
        CHECK(db_read_memory(machine, DORM_SCRATCH, scratch, sizeof(scratch)) == DB_OK);
        CHECK(scratch[0] == 0x00 && scratch[1] == 0x80 && scratch[4] == 0x03 && scratch[12] == 0x20 && scratch[16] == 0x00);
    }
    db_destroy(machine);
    return 0;
}

static int group_dormant(void) {
    run_view timer, plain;
    uint64_t timer_outside, plain_outside;
    CHECK(run_dormant(0, &timer, &timer_outside) == 0 && run_dormant(1, &plain, &plain_outside) == 0);
    CHECK(timer.snap.retired == plain.snap.retired && timer.snap.pc == plain.snap.pc);
    CHECK(memcmp(timer.snap.gpr, plain.snap.gpr, sizeof(timer.snap.gpr)) == 0 && timer.snap.t == plain.snap.t);
    CHECK(timer.snap.pending_branch == plain.snap.pending_branch && timer_outside == plain_outside);
    CHECK(timer.entries == UINT32_C(0xD0C0FFEE) && plain.entries == UINT32_C(0xD0C0FFEE));
    /* the TMU0 request never became an entry: neither run retired anything the other did not */
    return 0;
}

/* ---- fault ---- */
static int group_fault(void) {
    static const uint32_t vbr[2] = {UINT32_C(0x00000000), UINT32_C(0xFFFFFA10)};
    static const uint32_t vector[2] = {UINT32_C(0x00000600), UINT32_C(0x00000010)};
    uint16_t words[DRIVE_WORDS];
    drive_case c = suite_timer_model_cases[0];
    db_machine *machine = NULL;
    db_run_result run;
    db_snapshot state;
    uint32_t word = 0U;
    c.ipra1 = c.ipra2 = UINT32_C(0x8000);
    c.tcor = c.tcnt = 3U;
    for (size_t i = 0U; i < 2U; ++i) {
        set_row("fault", i);
        c.vbr = vbr[i];
        CHECK(drive_build(words, &c) == DRIVE_WORDS);
        CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && load_words(machine, words, DRIVE_WORDS, SUITE_ENTRY));
        CHECK(db_run(machine, c.budget, &run) == DB_OK);
        /* the entry committed (it retired nothing) and the vector then failed the fetch check, at the due boundary 85 */
        CHECK(run.stop == DB_STOP_FETCH_FAULT && run.fault_address == vector[i] && run.pc == vector[i]);
        CHECK(run.cumulative_retired == 85U && run.retired == 85U);
        CHECK(db_inspect(machine, &state) == DB_OK && state.pc == vector[i] && state.retired == 85U);
        CHECK(read_mailbox(machine, &word, 1U) == 0 && word == 0U);
        CHECK(stable_fault(machine, DB_STOP_FETCH_FAULT, 0U, vector[i], SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
        db_destroy(machine);
    }
    /* a request due while the pc itself fails the fetch check: the fetch fault wins and nothing is mutated */
    set_row("fault", 2U);
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK);
    CHECK(load_words(machine, suite_timer_jump_words, ARRAY_COUNT(suite_timer_jump_words), SUITE_ENTRY));
    CHECK(db_run(machine, 200U, &run) == DB_OK);
    CHECK(run.stop == DB_STOP_FETCH_FAULT && run.fault_address == JUMP_BAD_PC && run.pc == JUMP_BAD_PC);
    CHECK(run.cumulative_retired == 54U);
    CHECK(read_mailbox(machine, &word, 1U) == 0 && word == 0U);
    CHECK(stable_fault(machine, DB_STOP_FETCH_FAULT, 0U, JUMP_BAD_PC, SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
    db_destroy(machine);
    current_row = "";
    return 0;
}

/* ---- controls: eight named reasons, each from what was observed ---- */
static const char *const suite_timer_control_reasons[] = {
    "stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C010600 opcode=0x0000",
    "mismatch:intevt observed=0x00000400",
    "missing-output",
    "mismatch:first-entry-delta observed=0x00000040",
    "no-entry ipra=0x8000 imask=8 bl=0 tcr=0x0120",
    "no-entry ipra=0x8000 imask=7 bl=1 tcr=0x0120",
    "excess-entries observed=3 expected=2",
    "split-diverged at=due-boundary field=retired delta=-1",
};
static const char *const control_names[8] = {"wrong-vector", "wrong-expected-value", "missing-output", "wrong-divisor",
                                             "masked", "blocked", "uncleared-unf", "split-budget"};

static int variant_reason(uint16_t *variant, const timer_expect *expect, char *reason, size_t capacity) {
    return run_check(variant, TRACER_WORD_COUNT, TRACER_BUDGET, expect, reason, capacity);
}

static int group_controls(void) {
    uint16_t variant[TRACER_WORD_COUNT];
    timer_field wrong_fields[TRACER_FIELD_COUNT];
    timer_expect wrong_expect = tracer_expect;
    char reasons[8][160];

    memcpy(variant, case_timer_tracer_words, sizeof(variant));
    variant[TRACER_VBR_LOW_INDEX] = UINT16_C(0x0000); /* data:vbr-lo: VBR 0x8C010000, so the handler sits at VBR+0x400 */
    variant[TRACER_VBR_HIGH_INDEX] = UINT16_C(0x8C01); /* data:vbr-hi */
    CHECK(variant_reason(variant, &tracer_expect, reasons[0], sizeof(reasons[0])) == 0);

    memcpy(wrong_fields, suite_timer_tracer_expected, sizeof(wrong_fields));
    for (size_t i = 0U; i < TRACER_FIELD_COUNT; ++i)
        if (strcmp(wrong_fields[i].name, "intevt") == 0) wrong_fields[i].value = UINT32_C(0x00000401);
    wrong_expect.fields = wrong_fields;
    CHECK(run_check(case_timer_tracer_words, TRACER_WORD_COUNT, TRACER_BUDGET, &wrong_expect, reasons[1], sizeof(reasons[1])) == 0);

    CHECK(run_check(case_timer_tracer_words, TRACER_WORD_COUNT, CONTROL_SHORT_BUDGET, &tracer_expect, reasons[2], sizeof(reasons[2])) == 0);

    /* wrong-divisor: the positive guest checked against a first-entry delta of 0x100 */
    wrong_expect = tracer_expect;
    wrong_expect.first_entry_delta = UINT32_C(0x100);
    CHECK(run_check(case_timer_tracer_words, TRACER_WORD_COUNT, TRACER_BUDGET, &wrong_expect, reasons[3], sizeof(reasons[3])) == 0);

    /* masked: IMASK 8 equals the IPRA level 8 */
    memcpy(variant, case_timer_tracer_words, sizeof(variant));
    variant[TRACER_SR_LOW_INDEX] = UINT16_C(0x0080);
    variant[TRACER_SR_HIGH_INDEX] = UINT16_C(0x4000);
    CHECK(variant_reason(variant, &tracer_expect, reasons[4], sizeof(reasons[4])) == 0);

    /* blocked: BL 1 and never cleared */
    variant[TRACER_SR_LOW_INDEX] = UINT16_C(0x0070);
    variant[TRACER_SR_HIGH_INDEX] = UINT16_C(0x5000);
    CHECK(variant_reason(variant, &tracer_expect, reasons[5], sizeof(reasons[5])) == 0);

    /* uncleared-unf: the handler's UNF-clearing store becomes a NOP, so the request re-enters until the handler parks at count 3 */
    memcpy(variant, case_timer_tracer_words, sizeof(variant));
    CHECK(variant[TRACER_CLEAR_STORE_INDEX] == UINT16_C(0x2351));
    variant[TRACER_CLEAR_STORE_INDEX] = UINT16_C(0x0009);
    CHECK(variant_reason(variant, &tracer_expect, reasons[6], sizeof(reasons[6])) == 0);

    /* split-budget: the split at the first due boundary with a second slice one short */
    {
        timer_host host;
        db_machine *whole = NULL;
        db_machine *split = NULL;
        db_run_result run;
        run_view whole_view, split_view;
        CHECK(observe_host(case_timer_tracer_words, TRACER_WORD_COUNT, TRACER_BUDGET, TRACER_STORE_PC,
                           TRACER_HANDLER_SECOND_PC, 0U, &host) == 0 && host.entries == 2U);
        const uint32_t due = (uint32_t)host.entry_index[0];
        CHECK(db_create(DB_SCENE_PROFILE_ID, &whole) == DB_OK && db_create(DB_SCENE_PROFILE_ID, &split) == DB_OK);
        CHECK(load_words(whole, case_timer_tracer_words, TRACER_WORD_COUNT, SUITE_ENTRY));
        CHECK(load_words(split, case_timer_tracer_words, TRACER_WORD_COUNT, SUITE_ENTRY));
        CHECK(db_run(whole, TRACER_BUDGET, &run) == DB_OK && capture_view(whole, &whole_view) == 0);
        CHECK(db_run(split, due, &run) == DB_OK && db_run(split, TRACER_BUDGET - due - 1U, &run) == DB_OK);
        CHECK(capture_view(split, &split_view) == 0);
        split_compare(&split_view, &whole_view, "due-boundary", reasons[7], sizeof(reasons[7]));
        db_destroy(whole);
        db_destroy(split);
    }

    for (size_t i = 0U; i < 8U; ++i) {
        set_row("control", i);
        CHECK(strcmp(reasons[i], suite_timer_control_reasons[i]) == 0);
        (void)printf("CONTROL %s reason=%s\n", control_names[i], reasons[i]);
        for (size_t j = i + 1U; j < 8U; ++j) CHECK(strcmp(reasons[i], reasons[j]) != 0);
    }
    current_row = "";
    (void)printf("TIMER-CONTROLS:");
    for (size_t i = 0U; i < 8U; ++i) (void)printf(" %s", control_names[i]);
    (void)printf("\n");
    return 0;
}

typedef struct suite_group {
    const char *name;
    int (*run)(void);
} suite_group;

static const suite_group groups[] = {
    {"tracer", group_tracer},
    {"regs", group_regs},
    {"model", group_model},
    {"count", group_count},
    {"period", group_period},
    {"unf", group_unf},
    {"coalesce", group_coalesce},
    {"zero-count", group_zero_count},
    {"resync", group_resync},
    {"stopped", group_stopped},
    {"freeze", group_freeze},
    {"accept-matrix", group_accept_matrix},
    {"slot", group_slot},
    {"refusals", group_refusals},
    {"p4-neighbours", group_p4_neighbours},
    {"p4-forms", group_p4_forms},
    {"split", group_split},
    {"budget", group_budget},
    {"replay", group_replay},
    {"isolation", group_isolation},
    {"units", group_units},
    {"dormant", group_dormant},
    {"fault", group_fault},
    {"controls", group_controls},
};

int main(int argc, char **argv) {
    const char *only = NULL;
    if (argc == 3 && strcmp(argv[1], "--group") == 0) {
        only = argv[2];
    } else if (argc != 1) {
        (void)fprintf(stderr, "usage: %s [--group NAME]\n", argv[0]);
        return 2;
    }
    unsigned ran = 0U;
    for (size_t i = 0U; i < sizeof(groups) / sizeof(groups[0]); ++i) {
        if (only != NULL && strcmp(only, groups[i].name) != 0) continue;
        current_group = groups[i].name;
        current_row = "";
        checks = 0U;
        if (groups[i].run() != 0) return 1;
        (void)printf("GROUP %s pass checks=%u\n", groups[i].name, checks);
        ++ran;
    }
    if (ran == 0U) {
        (void)fprintf(stderr, "unknown group: %s\n", only != NULL ? only : "(none)");
        return 2;
    }
    if (only == NULL)
        (void)puts("PASS: timer_state TMU0 programs through the public API and takes its underflow interrupt at the declared boundaries");
    return 0;
}
