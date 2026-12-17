/* Installed-SDK timer consumer: the same hand-assembled TMU0 tracer guest and checker as
 * tests/test_timer_state.c, built against the installed or relocated public package only. The
 * consumer tree is copied alone, so the words below are an exact copy of the suite's
 * case_timer_tracer_words (a later provenance suite asserts the copies are identical). The time
 * model is the declared synthetic one (Pck is Iclk/4, one Iclk per retired instruction), not a
 * hardware timing claim.
 * Modes: positive, wrong-vector, wrong-expected-value, missing-output. Each prints one line. */
#include <dreamblast/dreamblast.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CONSUMER_ENTRY UINT32_C(0x8C010000)
#define CONSUMER_MAILBOX UINT32_C(0x8C020000)
#define CONSUMER_SENTINEL UINT32_C(0xD0C0FFEE)
#define MAILBOX_WORDS 16U
#define MAILBOX_SENTINEL_INDEX 15U
#define MAILBOX_ENTRIES_INDEX 0U
#define MAILBOX_END_SR_INDEX 9U
#define MAILBOX_END_IPRA_INDEX 10U
#define MAILBOX_END_TCR_INDEX 11U
#define TRACER_BUDGET 400U
#define SHORT_BUDGET 10U
#define TRACER_STORE_PC UINT32_C(0x8C01002E)
#define TRACER_HANDLER_SECOND_PC UINT32_C(0x8C010402)
#define TRACER_VBR_LOW_INDEX 44U
#define TRACER_VBR_HIGH_INDEX 45U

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

/* Same literal expectations as the suite: positions are retired-instruction indices (the TSTR
 * store is index 23, the first underflow is due at 24 + 16 * (3 + 1) = 88, the second at 152). */
static const timer_field consumer_timer_tracer_expected[] = {
    {"entries", 0U, UINT32_C(0x00000002)},
    {"intevt", 1U, UINT32_C(0x00000400)},
    {"spc", 2U, UINT32_C(0x8C010032)},
    {"ssr", 3U, UINT32_C(0x40000070)},
    {"sgr", 4U, UINT32_C(0x8CFFFFFC)},
    {"handler_sr", 5U, UINT32_C(0x70000071)},
    {"handler_r1", 6U, UINT32_C(0x00000000)},
    {"tcr_unf_set", 7U, UINT32_C(0x00000120)},
    {"tcr_unf_cleared", 8U, UINT32_C(0x00000020)},
    {"end_sr", 9U, UINT32_C(0x40000071)},
    {"end_ipra", 10U, UINT32_C(0x00008000)},
    {"end_tcr", 11U, UINT32_C(0x00000020)},
    {"end_tcnt", 12U, UINT32_C(0x00000001)},
    {"bank0_r1", 13U, UINT32_C(0x0000005A)},
    {"tcnt_before_start", 14U, UINT32_C(0x00000003)},
};
#define TRACER_FIELD_COUNT (sizeof(consumer_timer_tracer_expected) / sizeof(consumer_timer_tracer_expected[0]))

static const char *const stop_names[] = {
    "DB_STOP_BUDGET", "DB_STOP_UNSUPPORTED_OPCODE", "DB_STOP_FETCH_FAULT", "DB_STOP_STORE_FAULT",
    "DB_STOP_LOAD_FAULT", "DB_STOP_ILLEGAL_SLOT", "DB_STOP_MAPLE_FAULT", "DB_STOP_AICA_FAULT"
};

typedef struct timer_host {
    int have_store;
    uint64_t store_index;
    unsigned entries;
    uint64_t entry_index[2];
} timer_host;

static uint32_t first_entry_delta(const timer_host *host) {
    return host->have_store && host->entries >= 1U
        ? (uint32_t)(host->entry_index[0] - (host->store_index + 1U)) : 0U;
}

static uint32_t entry_period(const timer_host *host) {
    return host->entries >= 2U ? (uint32_t)(host->entry_index[1] - host->entry_index[0]) : 0U;
}

/* Hand copy of the suite's reason grammar: pass, stop:NAME pc=0x... opcode=0x...,
 * excess-entries observed=N expected=M, no-entry ipra=0x... imask=K bl=B tcr=0x..., missing-output,
 * mismatch:first-entry-delta|period|FIELD observed=0x.... */
static void check_timer(const db_machine *machine, const db_run_result *last, const timer_host *host,
                        const timer_field *expected, size_t count, char *reason, size_t capacity) {
    uint8_t bytes[MAILBOX_WORDS * 4U];
    uint32_t words[MAILBOX_WORDS];
    if (db_read_memory(machine, CONSUMER_MAILBOX, bytes, sizeof(bytes)) != DB_OK) {
        (void)snprintf(reason, capacity, "mailbox-unreadable");
        return;
    }
    for (size_t i = 0U; i < MAILBOX_WORDS; ++i)
        words[i] = (uint32_t)bytes[i * 4U] | ((uint32_t)bytes[i * 4U + 1U] << 8U) |
            ((uint32_t)bytes[i * 4U + 2U] << 16U) | ((uint32_t)bytes[i * 4U + 3U] << 24U);
    const int sentinel = words[MAILBOX_SENTINEL_INDEX] == CONSUMER_SENTINEL;
    if (!sentinel && last->stop != DB_STOP_BUDGET) {
        const char *name = (unsigned)last->stop < sizeof(stop_names) / sizeof(stop_names[0])
            ? stop_names[(unsigned)last->stop] : "DB_STOP_UNKNOWN";
        (void)snprintf(reason, capacity, "stop:%s pc=0x%08X opcode=0x%04X", name,
                       (unsigned)last->pc, (unsigned)last->opcode);
        return;
    }
    if (words[MAILBOX_ENTRIES_INDEX] > UINT32_C(2)) {
        (void)snprintf(reason, capacity, "excess-entries observed=%u expected=%u",
                       (unsigned)words[MAILBOX_ENTRIES_INDEX], 2U);
        return;
    }
    if (sentinel && words[MAILBOX_ENTRIES_INDEX] == 0U) {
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
    if (first_entry_delta(host) != UINT32_C(0x40)) {
        (void)snprintf(reason, capacity, "mismatch:first-entry-delta observed=0x%08X",
                       (unsigned)first_entry_delta(host));
        return;
    }
    if (entry_period(host) != UINT32_C(0x40)) {
        (void)snprintf(reason, capacity, "mismatch:period observed=0x%08X", (unsigned)entry_period(host));
        return;
    }
    for (size_t i = 0U; i < count; ++i) {
        if (words[expected[i].index] != expected[i].value) {
            (void)snprintf(reason, capacity, "mismatch:%s observed=0x%08X", expected[i].name,
                           (unsigned)words[expected[i].index]);
            return;
        }
    }
    (void)snprintf(reason, capacity, "pass");
}

static void to_bytes(const uint16_t *words, size_t count, uint8_t *bytes) {
    for (size_t i = 0U; i < count; ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0x00FF));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
}

/* Replays the guest on a fresh machine one instruction per call: s is the retired count at the
 * TSTR store, an entry is recorded when pc is at the second handler word after a step. */
static int observe_host(const uint8_t *bytes, size_t length, uint32_t budget, timer_host *host) {
    db_machine *machine = NULL;
    db_snapshot snapshot;
    db_run_result step;
    memset(host, 0, sizeof(*host));
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL) return 74;
    if (db_load(machine, bytes, length, CONSUMER_ENTRY, CONSUMER_ENTRY) != DB_OK) {
        db_destroy(machine);
        return 74;
    }
    for (uint32_t i = 0U; i < budget; ++i) {
        if (db_inspect(machine, &snapshot) != DB_OK) break;
        if (host->have_store == 0 && snapshot.pc == TRACER_STORE_PC) {
            host->have_store = 1;
            host->store_index = snapshot.retired;
        }
        if (db_run(machine, 1U, &step) != DB_OK || step.stop != DB_STOP_BUDGET) break;
        if (db_inspect(machine, &snapshot) != DB_OK) break;
        if (snapshot.pc == TRACER_HANDLER_SECOND_PC) {
            if (host->entries < 2U) host->entry_index[host->entries] = snapshot.retired - 1U;
            ++host->entries;
        }
    }
    db_destroy(machine);
    return 0;
}

int main(int argc, char **argv) {
    uint16_t words[TRACER_WORD_COUNT];
    uint8_t bytes[sizeof(case_timer_tracer_words)];
    timer_field expected[TRACER_FIELD_COUNT];
    db_profile profile;
    db_machine *machine = NULL;
    db_run_result last;
    timer_host host;
    char reason[160];
    uint32_t budget = TRACER_BUDGET;
    int positive = 0;
    if (strcmp(db_build_identity(), EXPECTED_BUILD_ID) != 0) {
        (void)fprintf(stderr, "Dreamblast runtime identity mismatch\n");
        return 73;
    }
    if (argc != 2) return 64;
    memcpy(words, case_timer_tracer_words, sizeof(words));
    memcpy(expected, consumer_timer_tracer_expected, sizeof(expected));
    if (strcmp(argv[1], "positive") == 0) {
        positive = 1;
    } else if (strcmp(argv[1], "wrong-vector") == 0) {
        words[TRACER_VBR_LOW_INDEX] = UINT16_C(0x0000); /* data:vbr-lo: VBR 0x8C010000, so the handler sits at VBR+0x400 */
        words[TRACER_VBR_HIGH_INDEX] = UINT16_C(0x8C01); /* data:vbr-hi */
    } else if (strcmp(argv[1], "wrong-expected-value") == 0) {
        for (size_t i = 0U; i < TRACER_FIELD_COUNT; ++i)
            if (strcmp(expected[i].name, "intevt") == 0) expected[i].value = UINT32_C(0x00000401);
    } else if (strcmp(argv[1], "missing-output") == 0) {
        budget = SHORT_BUDGET;
    } else {
        return 64;
    }
    if (db_get_profile(DB_SCENE_PROFILE_ID, &profile) != DB_OK || strcmp(profile.id, DB_SCENE_PROFILE_ID) != 0) {
        (void)fprintf(stderr, "scene profile unavailable\n");
        return 74;
    }
    to_bytes(words, TRACER_WORD_COUNT, bytes);
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL) return 74;
    if (db_load(machine, bytes, sizeof(bytes), CONSUMER_ENTRY, CONSUMER_ENTRY) != DB_OK ||
        db_run(machine, budget, &last) != DB_OK || observe_host(bytes, sizeof(bytes), budget, &host) != 0) {
        db_destroy(machine);
        return 74;
    }
    check_timer(machine, &last, &host, expected, TRACER_FIELD_COUNT, reason, sizeof(reason));
    db_destroy(machine);
    if (positive != 0 && strcmp(reason, "pass") == 0) {
        (void)puts("PASS: timer_tracer TMU0 underflow interrupt at the declared boundaries and RTE return observed through the public API");
        return 0;
    }
    (void)printf("FAIL: timer_tracer %s\n", reason);
    return 1;
}
