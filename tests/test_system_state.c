/* Phase 12 system-state suite: SR/VBR, TRAPA exception entry and RTE, observed only
 * through the public API. Guest words are hand-assembled from the SH7750 Hardware
 * Manual (R01UH0456EJ0702 Rev. 7.02) Table 7.8 and Table 7.3 encodings recorded in
 * tests/fixtures/sh4/system_literals.json, never from assembler or compiler output.
 * Expected values are literal constants (literal-file ids in comments), not Core macros.
 * Observations come from guest stores into scene RAM; db_snapshot carries no system
 * registers and db_read_memory refuses the P4 window by design. */
#include "dreamblast/dreamblast.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

#define SUITE_ENTRY UINT32_C(0x8C010000)
#define SUITE_MAILBOX UINT32_C(0x8C020000)
#define SUITE_SENTINEL UINT32_C(0xD0C0FFEE)
#define SUITE_DIGEST_SIZE UINT32_C(0x40000)
#define MAILBOX_WORDS 48U
#define TRACER_VBR_LOW_INDEX 26U
#define TRACER_VBR_HIGH_INDEX 27U
#define TRACER_BUDGET 200U

/* Layout: main program and literal pool in words 0-37, zero gap, handler at word 384
 * (VBR 0x8C010200 + 0x100). Listing, with R8-R15 shared and R0-R7 banked:
 *   R8=VBR, R9=mailbox, R10/R11/R13=TRA/EXPEVT/INTEVT P4 addresses, R12=handler block.
 *   LDC R8,VBR; STC SR,R1 -> M[0]; STC VBR,R1 -> M[1]; R0=0x11, R1=0x22 (bank 0);
 *   TRAPA #0x15; after RTE: R0 -> M[2], R1 -> M[3], R15 -> M[4]; second TRAPA #0x2A;
 *   R15 -> M[5]; sentinel -> M[6]; BRA self. Handler block B (M[16..24] first trap,
 *   M[32..40] second): entry R1, R0, STC SR, SPC, SSR, SGR, P4 TRA, EXPEVT, INTEVT;
 *   then ADD #-8,R15; RTE with slot STC SR,R1. */
static const uint16_t case_system_tracer_words[] = {
    UINT16_C(0xD80C), /* core:mov-l-pcrel */
    UINT16_C(0x482E), /* ldc-vbr */
    UINT16_C(0xD90C), /* core:mov-l-pcrel */
    UINT16_C(0x0102), /* stc-sr */
    UINT16_C(0x2912), /* core:mov-l-store */
    UINT16_C(0x0122), /* stc-vbr */
    UINT16_C(0x1911), /* core:mov-l-disp-store */
    UINT16_C(0xDA0B), /* core:mov-l-pcrel */
    UINT16_C(0xDB0B), /* core:mov-l-pcrel */
    UINT16_C(0xDD0C), /* core:mov-l-pcrel */
    UINT16_C(0x6C93), /* core:mov-reg */
    UINT16_C(0x7C40), /* core:add-imm */
    UINT16_C(0xE011), /* core:mov-imm */
    UINT16_C(0xE122), /* core:mov-imm */
    UINT16_C(0xC315), /* trapa */
    UINT16_C(0x1902), /* core:mov-l-disp-store */
    UINT16_C(0x1913), /* core:mov-l-disp-store */
    UINT16_C(0x19F4), /* core:mov-l-disp-store */
    UINT16_C(0x7C40), /* core:add-imm */
    UINT16_C(0xC32A), /* trapa */
    UINT16_C(0x19F5), /* core:mov-l-disp-store */
    UINT16_C(0xDE07), /* core:mov-l-pcrel */
    UINT16_C(0x19E6), /* core:mov-l-disp-store */
    UINT16_C(0xAFFE), /* core:bra */
    UINT16_C(0x0009), /* core:nop */
    UINT16_C(0x0000), /* data:pad */
    UINT16_C(0x0200), /* data:vbr-lo */
    UINT16_C(0x8C01), /* data:vbr-hi */
    UINT16_C(0x0000), /* data:mailbox-lo */
    UINT16_C(0x8C02), /* data:mailbox-hi */
    UINT16_C(0x0020), /* data:tra-address-lo */
    UINT16_C(0xFF00), /* data:tra-address-hi */
    UINT16_C(0x0024), /* data:expevt-address-lo */
    UINT16_C(0xFF00), /* data:expevt-address-hi */
    UINT16_C(0x0028), /* data:intevt-address-lo */
    UINT16_C(0xFF00), /* data:intevt-address-hi */
    UINT16_C(0xFFEE), /* data:sentinel-lo */
    UINT16_C(0xD0C0), /* data:sentinel-hi */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x2C12), /* core:mov-l-store */
    UINT16_C(0x1C01), /* core:mov-l-disp-store */
    UINT16_C(0x0102), /* stc-sr */
    UINT16_C(0x1C12), /* core:mov-l-disp-store */
    UINT16_C(0x0242), /* stc-spc */
    UINT16_C(0x1C23), /* core:mov-l-disp-store */
    UINT16_C(0x0332), /* stc-ssr */
    UINT16_C(0x1C34), /* core:mov-l-disp-store */
    UINT16_C(0x043A), /* stc-sgr */
    UINT16_C(0x1C45), /* core:mov-l-disp-store */
    UINT16_C(0x65A2), /* core:mov-l-load */
    UINT16_C(0x1C56), /* core:mov-l-disp-store */
    UINT16_C(0x66B2), /* core:mov-l-load */
    UINT16_C(0x1C67), /* core:mov-l-disp-store */
    UINT16_C(0x67D2), /* core:mov-l-load */
    UINT16_C(0x1C78), /* core:mov-l-disp-store */
    UINT16_C(0x7FF8), /* core:add-imm */
    UINT16_C(0x002B), /* rte */
    UINT16_C(0x0102) /* stc-sr */
};

/* Shared constants (literal-file ids in comments). Index = mailbox word. */
typedef struct tracer_field {
    const char *name;
    unsigned index;
    uint32_t value;
} tracer_field;

static const tracer_field suite_system_tracer_expected[] = {
    {"sr_initial", 0U, UINT32_C(0x400000F0)},   /* tracer-sr-initial (S initial-sr) */
    {"vbr", 1U, UINT32_C(0x8C010200)},          /* tracer-vbr-readback */
    {"after_r0", 2U, UINT32_C(0x00000011)},     /* tracer-after-r0: bank 0 restored */
    {"after_r1", 3U, UINT32_C(0x400000F0)},     /* tracer-after-r1: RTE slot sees restored bank and SR */
    {"after_r15", 4U, UINT32_C(0x8CFFFFF4)},    /* tracer-after-r15: R15 not restored from SGR */
    {"after2_r15", 5U, UINT32_C(0x8CFFFFEC)},   /* tracer-after2-r15 */
    {"sentinel", 6U, UINT32_C(0xD0C0FFEE)},     /* tracer-sentinel */
    {"entry_r1", 16U, UINT32_C(0x00000000)},    /* tracer-entry-r1: zeroed bank 1 */
    {"handler_r0", 17U, UINT32_C(0x00000000)},  /* tracer-handler-r0 */
    {"handler_sr", 18U, UINT32_C(0x700000F0)},  /* tracer-handler-sr: MD, RB, BL set */
    {"spc", 19U, UINT32_C(0x8C01001E)},         /* tracer-spc: TRAPA address 0x8C01001C + 2 */
    {"ssr", 20U, UINT32_C(0x400000F0)},         /* tracer-ssr */
    {"sgr", 21U, UINT32_C(0x8CFFFFFC)},         /* tracer-sgr: R15 at TRAPA */
    {"tra", 22U, UINT32_C(0x00000054)},         /* tracer-tra: 0x15 << 2 */
    {"expevt", 23U, UINT32_C(0x00000160)},      /* tracer-expevt */
    {"intevt", 24U, UINT32_C(0x00000000)},      /* tracer-intevt */
    {"entry_r1_2", 32U, UINT32_C(0x700000F0)},  /* tracer-entry-r1-2: slot did not write bank 1 */
    {"handler_r0_2", 33U, UINT32_C(0x00000000)}, /* tracer-handler-r0 */
    {"handler_sr_2", 34U, UINT32_C(0x700000F0)}, /* tracer-handler-sr */
    {"spc_2", 35U, UINT32_C(0x8C010028)},       /* tracer-spc-2: TRAPA address 0x8C010026 + 2 */
    {"ssr_2", 36U, UINT32_C(0x400000F0)}, /* tracer-ssr */
    {"sgr_2", 37U, UINT32_C(0x8CFFFFF4)},       /* tracer-sgr-2: R15 after ADD #-8 */
    {"tra_2", 38U, UINT32_C(0x000000A8)},       /* tracer-tra-2: 0x2A << 2 */
    {"expevt_2", 39U, UINT32_C(0x00000160)}, /* tracer-expevt */
    {"intevt_2", 40U, UINT32_C(0x00000000)} /* tracer-intevt */
};
#define TRACER_FIELD_COUNT (sizeof(suite_system_tracer_expected) / sizeof(suite_system_tracer_expected[0]))

#define FORMS_BUDGET 200U
#define FORMS_SENTINEL_INDEX 32U

/* Breadth guest: LDC, LDC.L, STC, STC.L, SGR through STC.L only, MOV.L @Rm+,Rn, the
 * SR round trip without OR/AND, the RB bank flip, LDC.L @R1+,SR with R1 in the banked range
 * and a TRAPA whose handler reads SGR. R8 = -1, R9 = saved SR, R10 = table, R11 = scratch,
 * R12/R14 = mailbox bases, R13 = transient. Handler at VBR 0x8C010000 + 0x100 (word 128).
 * An exact copy lives in tests/consumer/system.c. */
static const uint16_t case_system_forms_words[] = {
    UINT16_C(0xDC29), /* core:mov-l-pcrel */
    UINT16_C(0xDE2A), /* core:mov-l-pcrel */
    UINT16_C(0xDA2A), /* core:mov-l-pcrel */
    UINT16_C(0xDB2B), /* core:mov-l-pcrel */
    UINT16_C(0xE8FF), /* core:mov-imm */
    UINT16_C(0x0D02), /* stc-sr */
    UINT16_C(0x1CD0), /* core:mov-l-disp-store */
    UINT16_C(0x0D22), /* stc-vbr */
    UINT16_C(0x1CD1), /* core:mov-l-disp-store */
    UINT16_C(0x0D32), /* stc-ssr */
    UINT16_C(0x1CD2), /* core:mov-l-disp-store */
    UINT16_C(0x0D42), /* stc-spc */
    UINT16_C(0x1CD3), /* core:mov-l-disp-store */
    UINT16_C(0x0D3A), /* stc-sgr */
    UINT16_C(0x1CD4), /* core:mov-l-disp-store */
    UINT16_C(0x0902), /* stc-sr */
    UINT16_C(0xDD25), /* core:mov-l-pcrel */
    UINT16_C(0x39DC), /* core:add */
    UINT16_C(0x490E), /* ldc-sr */
    UINT16_C(0x0D02), /* stc-sr */
    UINT16_C(0x1CD5), /* core:mov-l-disp-store */
    UINT16_C(0xE011), /* core:mov-imm */
    UINT16_C(0x480E), /* ldc-sr */
    UINT16_C(0x0D02), /* stc-sr */
    UINT16_C(0x1CD6), /* core:mov-l-disp-store */
    UINT16_C(0x1C07), /* core:mov-l-disp-store */
    UINT16_C(0xE022), /* core:mov-imm */
    UINT16_C(0x490E), /* ldc-sr */
    UINT16_C(0x1C08), /* core:mov-l-disp-store */
    UINT16_C(0xD120), /* core:mov-l-pcrel */
    UINT16_C(0x4107), /* ldc-l-sr */
    UINT16_C(0x1C19), /* core:mov-l-disp-store */
    UINT16_C(0x1C0A), /* core:mov-l-disp-store */
    UINT16_C(0x490E), /* ldc-sr */
    UINT16_C(0x1C1B), /* core:mov-l-disp-store */
    UINT16_C(0x4A07), /* ldc-l-sr */
    UINT16_C(0x0D02), /* stc-sr */
    UINT16_C(0x1CDC), /* core:mov-l-disp-store */
    UINT16_C(0x4A37), /* ldc-l-ssr */
    UINT16_C(0x0D32), /* stc-ssr */
    UINT16_C(0x1CDD), /* core:mov-l-disp-store */
    UINT16_C(0x4A47), /* ldc-l-spc */
    UINT16_C(0x0D42), /* stc-spc */
    UINT16_C(0x1CDE), /* core:mov-l-disp-store */
    UINT16_C(0x4A27), /* ldc-l-vbr */
    UINT16_C(0x0D22), /* stc-vbr */
    UINT16_C(0x1CDF), /* core:mov-l-disp-store */
    UINT16_C(0x1EA0), /* core:mov-l-disp-store */
    UINT16_C(0x483E), /* ldc-ssr */
    UINT16_C(0x0D32), /* stc-ssr */
    UINT16_C(0x1ED1), /* core:mov-l-disp-store */
    UINT16_C(0x484E), /* ldc-spc */
    UINT16_C(0x0D42), /* stc-spc */
    UINT16_C(0x1ED2), /* core:mov-l-disp-store */
    UINT16_C(0x4B03), /* stc-l-sr */
    UINT16_C(0x4B33), /* stc-l-ssr */
    UINT16_C(0x4B43), /* stc-l-spc */
    UINT16_C(0x4B23), /* stc-l-vbr */
    UINT16_C(0x4B32), /* stc-l-sgr */
    UINT16_C(0x1EB3), /* core:mov-l-disp-store */
    UINT16_C(0x6DB6), /* mov-l-postinc */
    UINT16_C(0x1ED4), /* core:mov-l-disp-store */
    UINT16_C(0x6DB6), /* mov-l-postinc */
    UINT16_C(0x1ED5), /* core:mov-l-disp-store */
    UINT16_C(0x6DB6), /* mov-l-postinc */
    UINT16_C(0x1ED6), /* core:mov-l-disp-store */
    UINT16_C(0x6DB6), /* mov-l-postinc */
    UINT16_C(0x1ED7), /* core:mov-l-disp-store */
    UINT16_C(0x6DB6), /* mov-l-postinc */
    UINT16_C(0x1ED8), /* core:mov-l-disp-store */
    UINT16_C(0x1EB9), /* core:mov-l-disp-store */
    UINT16_C(0x6DB3), /* core:mov-reg */
    UINT16_C(0x7DFC), /* core:add-imm */
    UINT16_C(0x6DD6), /* mov-l-postinc */
    UINT16_C(0x1EDA), /* core:mov-l-disp-store */
    UINT16_C(0xC307), /* trapa */
    UINT16_C(0x0D02), /* stc-sr */
    UINT16_C(0x1EDF), /* core:mov-l-disp-store */
    UINT16_C(0xDD08), /* core:mov-l-pcrel */
    UINT16_C(0x7E40), /* core:add-imm */
    UINT16_C(0x1ED0), /* core:mov-l-disp-store */
    UINT16_C(0xAFFE), /* core:bra */
    UINT16_C(0x0009), /* core:nop */
    UINT16_C(0x0000), /* data:pad */
    UINT16_C(0x0000), /* data:mailbox-lo */
    UINT16_C(0x8C02), /* data:mailbox-hi */
    UINT16_C(0x0040), /* data:mailbox-plus-0x40-lo */
    UINT16_C(0x8C02), /* data:mailbox-plus-0x40-hi */
    UINT16_C(0x00C4), /* data:table-address-lo */
    UINT16_C(0x8C01), /* data:table-address-hi */
    UINT16_C(0x0040), /* data:scratch-lo */
    UINT16_C(0x8C03), /* data:scratch-hi */
    UINT16_C(0x0301), /* data:sr-increment-lo */
    UINT16_C(0x0000), /* data:sr-increment-hi */
    UINT16_C(0x00D4), /* data:table2-address-lo */
    UINT16_C(0x8C01), /* data:table2-address-hi */
    UINT16_C(0xFFEE), /* data:sentinel-lo */
    UINT16_C(0xD0C0), /* data:sentinel-hi */
    UINT16_C(0x02A1), /* data:table-sr-lo */
    UINT16_C(0x4000), /* data:table-sr-hi */
    UINT16_C(0xFFFF), /* data:table-ssr-lo */
    UINT16_C(0xFFFF), /* data:table-ssr-hi */
    UINT16_C(0xBEEF), /* data:table-spc-lo */
    UINT16_C(0xDEAD), /* data:table-spc-hi */
    UINT16_C(0x0000), /* data:table-vbr-lo */
    UINT16_C(0x8C01), /* data:table-vbr-hi */
    UINT16_C(0x00F0), /* data:table2-sr-lo */
    UINT16_C(0x6000), /* data:table2-sr-hi */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x4B32), /* stc-l-sgr */
    UINT16_C(0x6DB6), /* mov-l-postinc */
    UINT16_C(0x1EDB), /* core:mov-l-disp-store */
    UINT16_C(0x1EBC), /* core:mov-l-disp-store */
    UINT16_C(0x0D32), /* stc-ssr */
    UINT16_C(0x1EDD), /* core:mov-l-disp-store */
    UINT16_C(0x0D42), /* stc-spc */
    UINT16_C(0x1EDE), /* core:mov-l-disp-store */
    UINT16_C(0x002B), /* rte */
    UINT16_C(0x0009) /* core:nop */
};

/* Literal expectations, derived by hand from the listing and system_literals.json (never
 * from a run). Index = mailbox word; the layout addresses come from the word positions. */
static const tracer_field suite_system_forms_expected[] = {
    {"sr_initial", 0U, UINT32_C(0x400000F0)}, /* forms-sr-initial (initial-sr) */
    {"vbr_initial", 1U, UINT32_C(0x00000000)}, /* forms-vbr-initial (initial-vbr) */
    {"ssr_initial", 2U, UINT32_C(0x00000000)}, /* forms-ssr-initial (initial-ssr) */
    {"spc_initial", 3U, UINT32_C(0x00000000)}, /* forms-spc-initial (initial-spc) */
    {"sgr_initial", 4U, UINT32_C(0x00000000)}, /* forms-sgr-initial (initial-sgr) */
    {"sr_roundtrip", 5U, UINT32_C(0x400003F1)}, /* derived: 0x400000F0 plus 0x301 is 0x400003F1; every set bit lies inside sr-mask and bit 0 is T */
    {"sr_all_ones", 6U, UINT32_C(0x700083F3)}, /* LDC SR of 0xFFFFFFFF reads back the SR mask (sr-mask) */
    {"bank1_r0", 7U, UINT32_C(0x00000000)}, /* RB=1 exposes the zeroed bank (initial-inactive-bank) */
    {"bank0_r0", 8U, UINT32_C(0x00000011)}, /* derived: the guest set bank 0 R0 to 0x11 before the first flip; RB 1 to 0 exposes it again */
    {"bank1_r1", 9U, UINT32_C(0x00000000)}, /* derived: the LDC.L post-increment lands in bank 0 R1 before the swap, so bank 1 R1 keeps its initial zero (ldc-l-increment-order) */
    {"bank1_r0_kept", 10U, UINT32_C(0x00000022)}, /* derived: the guest set bank 1 R0 to 0x22 during the first RB=1 stay and the second flip exposes it again */
    {"bank0_r1_postinc", 11U, UINT32_C(0x8C0100D8)}, /* derived: table2 address 0x8C0100D4 plus the post-increment of 4, applied to bank 0 R1 before the swap */
    {"ldcl_sr", 12U, UINT32_C(0x400002A1)}, /* derived: the table SR word 0x400002A1 lies inside sr-mask, so STC SR reads it back unchanged */
    {"ldcl_ssr", 13U, UINT32_C(0xFFFFFFFF)}, /* ssr-load-stored-unmasked */
    {"ldcl_spc", 14U, UINT32_C(0xDEADBEEF)}, /* derived: SPC takes the table word 0xDEADBEEF as written; SPC has no mask */
    {"ldcl_vbr", 15U, UINT32_C(0x8C010000)}, /* derived: VBR takes the table word 0x8C010000 as written */
    {"ldcl_ptr", 16U, UINT32_C(0x8C0100D4)}, /* derived: R10 starts at the table address 0x8C0100C4 and gains 4 for each of four post-increment loads */
    {"ldc_ssr", 17U, UINT32_C(0xFFFFFFFF)}, /* ssr-load-stored-unmasked */
    {"ldc_spc", 18U, UINT32_C(0xFFFFFFFF)}, /* derived: SPC takes R8 = 0xFFFFFFFF as written */
    {"stcl_ptr", 19U, UINT32_C(0x8C03002C)}, /* derived: R11 starts at 0x8C030040 and loses 4 for each of five predecrement stores */
    {"stcl_sgr", 20U, UINT32_C(0x00000000)}, /* STC.L SGR before any exception (initial-sgr) */
    {"stcl_vbr", 21U, UINT32_C(0x8C010000)}, /* derived: STC.L stores VBR, loaded earlier with the table word 0x8C010000 */
    {"stcl_spc", 22U, UINT32_C(0xFFFFFFFF)}, /* derived: STC.L stores SPC, loaded earlier with R8 = 0xFFFFFFFF */
    {"stcl_ssr", 23U, UINT32_C(0xFFFFFFFF)}, /* derived: STC.L stores SSR, loaded earlier with R8 = 0xFFFFFFFF and stored unmasked */
    {"stcl_sr", 24U, UINT32_C(0x400002A1)}, /* derived: STC.L stores SR, which is the table SR 0x400002A1 with T=1 */
    {"postinc_ptr", 25U, UINT32_C(0x8C030040)}, /* derived: R11 is 0x8C03002C after five predecrement stores and gains 4 for each of five post-increment loads */
    {"postinc_same", 26U, UINT32_C(0x400002A1)}, /* derived: MOV.L @R13+,R13 with m = n keeps the loaded word, the stored SR 0x400002A1, and does not increment (mov-l-postinc-m-eq-n) */
    {"handler_sgr", 27U, UINT32_C(0x8CFFFFFC)}, /* derived: R15 is the initial stack 0x8CFFFFFC at TRAPA, which the guest never writes, and STC.L SGR stores it */
    {"handler_ptr", 28U, UINT32_C(0x8C030040)}, /* derived: R11 returns to 0x8C030040 after the handler stores SGR with STC.L and reloads it with MOV.L @R11+ */
    {"handler_ssr", 29U, UINT32_C(0x400002A1)}, /* derived: SSR is the SR at TRAPA, 0x400002A1 (trapa-entry) */
    {"handler_spc", 30U, UINT32_C(0x8C010098)}, /* derived: TRAPA is at 0x8C010096 and SPC is that address plus 2 (completion-spc-rule) */
    {"sr_after_rte", 31U, UINT32_C(0x400002A1)}, /* derived: RTE restores SR from SSR, which was 0x400002A1 (rte-restore) */
    {"sentinel", 32U, UINT32_C(0xD0C0FFEE)}, /* tracer-sentinel */
};
#define FORMS_FIELD_COUNT (sizeof(suite_system_forms_expected) / sizeof(suite_system_forms_expected[0]))

static const char *const stop_names[] = {
    "DB_STOP_BUDGET", "DB_STOP_UNSUPPORTED_OPCODE", "DB_STOP_FETCH_FAULT", "DB_STOP_STORE_FAULT",
    "DB_STOP_LOAD_FAULT", "DB_STOP_ILLEGAL_SLOT", "DB_STOP_MAPLE_FAULT", "DB_STOP_AICA_FAULT",
    "DB_STOP_PROGRAM_RETURN", "DB_STOP_SERIAL_FULL", "DB_STOP_BIOS_VECTOR", "DB_STOP_BL1_EXCEPTION"
};

/* Exactly one reason: pass, missing-output, stop:NAME pc=0x... opcode=0x..., or
 * mismatch:FIELD observed=0x.... Built only from what was observed. */
static void check_tracer(const db_machine *machine, const db_run_result *last,
                         const tracer_field *expected, size_t count, unsigned sentinel_index,
                         char *reason, size_t capacity) {
    uint8_t bytes[MAILBOX_WORDS * 4U];
    uint32_t words[MAILBOX_WORDS];
    if (db_read_memory(machine, SUITE_MAILBOX, bytes, sizeof(bytes)) != DB_OK) {
        (void)snprintf(reason, capacity, "mailbox-unreadable");
        return;
    }
    for (size_t i = 0U; i < MAILBOX_WORDS; ++i)
        words[i] = (uint32_t)bytes[i * 4U] | ((uint32_t)bytes[i * 4U + 1U] << 8U) |
            ((uint32_t)bytes[i * 4U + 2U] << 16U) | ((uint32_t)bytes[i * 4U + 3U] << 24U);
    if (words[sentinel_index] != SUITE_SENTINEL) {
        if (last->stop == DB_STOP_BUDGET) {
            (void)snprintf(reason, capacity, "missing-output");
        } else {
            const char *name = (unsigned)last->stop < sizeof(stop_names) / sizeof(stop_names[0])
                ? stop_names[(unsigned)last->stop] : "DB_STOP_UNKNOWN";
            (void)snprintf(reason, capacity, "stop:%s pc=0x%08X opcode=0x%04X", name,
                           (unsigned)last->pc, (unsigned)last->opcode);
        }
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

static int load_words(db_machine *machine, const uint16_t *words, size_t count,
                      uint32_t address) {
    uint8_t bytes[2048];
    if (count > sizeof(bytes) / 2U) return 0;
    for (size_t i = 0U; i < count; ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0x00FF));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
    return db_load(machine, bytes, count * 2U, address, address) == DB_OK;
}

static uint64_t region_digest(const db_machine *machine, uint32_t base, uint32_t size) {
    static uint8_t window[UINT32_C(0x800000)];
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

/* The db_run contract for a refusal: nothing retires, pc/state/RAM are unchanged, the
 * identical stop repeats, and a zero budget retires nothing. Works in either profile. */
static int stable_fault(db_machine *machine, db_stop stop, uint16_t opcode,
                        uint32_t fault_address, uint32_t base, uint32_t size) {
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

static int test_tracer(void) {
    db_machine *machine = NULL;
    db_run_result last;
    char reason[96];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, case_system_tracer_words,
        sizeof(case_system_tracer_words) / sizeof(case_system_tracer_words[0]), SUITE_ENTRY));
    CHECK(db_run(machine, TRACER_BUDGET, &last) == DB_OK);
    check_tracer(machine, &last, suite_system_tracer_expected, TRACER_FIELD_COUNT, 6U, reason, sizeof(reason));
    if (strcmp(reason, "pass") != 0) {
        (void)fprintf(stderr, "%s:%d: tracer reason=%s\n", __FILE__, __LINE__, reason);
        db_destroy(machine);
        return 1;
    }
    CHECK(last.stop == DB_STOP_BUDGET && last.retired == TRACER_BUDGET);
    db_destroy(machine);
    return 0;
}

/* Guest 32-bit aligned P4 access to the three registers, each independent and stored
 * as written, without touching VRAM. Declared model behaviour (values stored as written), not a
 * manual oracle. */
static const uint16_t suite_system_p4_roundtrip_words[] = {
    UINT16_C(0xD106), /* core:mov-l-pcrel */
    UINT16_C(0xD207), /* core:mov-l-pcrel */
    UINT16_C(0xD307), /* core:mov-l-pcrel */
    UINT16_C(0xD408), /* core:mov-l-pcrel */
    UINT16_C(0xD508), /* core:mov-l-pcrel */
    UINT16_C(0xD609), /* core:mov-l-pcrel */
    UINT16_C(0x2142), /* core:mov-l-store */
    UINT16_C(0x2252), /* core:mov-l-store */
    UINT16_C(0x2362), /* core:mov-l-store */
    UINT16_C(0x6812), /* core:mov-l-load */
    UINT16_C(0x6922), /* core:mov-l-load */
    UINT16_C(0x6A32), /* core:mov-l-load */
    UINT16_C(0x0009), /* core:nop */
    UINT16_C(0x0000), /* data:pad */
    UINT16_C(0x0020), /* data:tra-address-lo */
    UINT16_C(0xFF00), /* data:tra-address-hi */
    UINT16_C(0x0024), /* data:expevt-address-lo */
    UINT16_C(0xFF00), /* data:expevt-address-hi */
    UINT16_C(0x0028), /* data:intevt-address-lo */
    UINT16_C(0xFF00), /* data:intevt-address-hi */
    UINT16_C(0x3344), /* data:tra-value-lo */
    UINT16_C(0x1122), /* data:tra-value-hi */
    UINT16_C(0x7788), /* data:expevt-value-lo */
    UINT16_C(0x5566), /* data:expevt-value-hi */
    UINT16_C(0xBBCC), /* data:intevt-value-lo */
    UINT16_C(0x99AA)  /* data:intevt-value-hi */
};

static int test_p4_roundtrip(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot state;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_system_p4_roundtrip_words,
        sizeof(suite_system_p4_roundtrip_words) / sizeof(suite_system_p4_roundtrip_words[0]), SUITE_ENTRY));
    const uint64_t vram_before = region_digest(machine, DB_SCENE_VRAM_BASE, DB_SCENE_VRAM_SIZE);
    CHECK(vram_before != 0U);
    CHECK(db_run(machine, 12U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 12U);
    CHECK(db_inspect(machine, &state) == DB_OK);
    CHECK(state.gpr[8] == UINT32_C(0x11223344) && state.gpr[9] == UINT32_C(0x55667788) &&
          state.gpr[10] == UINT32_C(0x99AABBCC));
    CHECK(region_digest(machine, DB_SCENE_VRAM_BASE, DB_SCENE_VRAM_SIZE) == vram_before);
    db_destroy(machine);
    return 0;
}

/* Table: the tracer's system encodings (literal-file ids). Each must keep the prior
 * UNSUPPORTED_OPCODE refusal in the diagnostic profile with nothing retired. */
static const struct { const char *id; uint16_t word; } suite_system_tracer_encodings[] = {
    {"ldc-vbr", UINT16_C(0x482E)}, {"stc-sr", UINT16_C(0x0102)}, {"stc-vbr", UINT16_C(0x0122)},
    {"stc-spc", UINT16_C(0x0242)}, {"stc-ssr", UINT16_C(0x0332)}, {"stc-sgr", UINT16_C(0x043A)},
    {"trapa", UINT16_C(0xC315)}, {"rte", UINT16_C(0x002B)}
};

static int test_diagnostic_and_observer_refusals(void) {
    db_machine *machine = NULL;
    uint8_t canary[4];
    const uint32_t p4[] = {UINT32_C(0xFF000020), UINT32_C(0xFF000024), UINT32_C(0xFF000028)};
    for (size_t i = 0U; i < sizeof(suite_system_tracer_encodings) / sizeof(suite_system_tracer_encodings[0]); ++i) {
        const uint16_t word = suite_system_tracer_encodings[i].word;
        CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, &word, 1U, UINT32_C(0x8C010000)));
        CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, word, 0U, UINT32_C(0x8C010000), 256U) == 0);
        db_destroy(machine);
    }
    /* db_read_memory refuses the P4 window in both profiles and leaves the destination alone. */
    const char *profiles[] = {DB_PROFILE_ID, DB_SCENE_PROFILE_ID};
    for (size_t p = 0U; p < 2U; ++p) {
        CHECK(db_create(profiles[p], &machine) == DB_OK && machine != NULL);
        for (size_t i = 0U; i < 3U; ++i) {
            memset(canary, 0xA5, sizeof(canary));
            CHECK(db_read_memory(machine, p4[i], canary, sizeof(canary)) == DB_INVALID_ARGUMENT);
            CHECK(canary[0] == 0xA5U && canary[1] == 0xA5U && canary[2] == 0xA5U && canary[3] == 0xA5U);
        }
        db_destroy(machine);
    }
    /* Diagnostic profile: a guest load from the EXPEVT address keeps LOAD_FAULT. R1 is built
     * as -(2^24) + 0x24 = 0xFF000024 with the diagnostic subset (MOV #imm, ADD Rm,Rn, ADD #imm). */
    uint16_t words[28];
    size_t count = 0U;
    words[count++] = UINT16_C(0xE1FF); /* core:mov-imm */
    for (unsigned i = 0U; i < 24U; ++i) words[count++] = UINT16_C(0x311C); /* core:add */
    words[count++] = UINT16_C(0x7124); /* core:add-imm */
    words[count++] = UINT16_C(0x6212); /* core:mov-l-load */
    CHECK(count == 27U);
    db_run_result result;
    CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, words, count, UINT32_C(0x8C010000)));
    CHECK(db_run(machine, 26U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 26U);
    CHECK(stable_fault(machine, DB_STOP_LOAD_FAULT, UINT16_C(0x6212), UINT32_C(0xFF000024),
        UINT32_C(0x8C010000), 256U) == 0);
    db_destroy(machine);
    return 0;
}

/* TRAPA in a BRA delay slot: ILLEGAL_SLOT in the scene profile with the BRA retired,
 * unchanged UNSUPPORTED_OPCODE in the diagnostic profile (the encoding is undecoded there). */
static const uint16_t suite_system_slot_words[] = {
    UINT16_C(0xA000), /* core:bra */
    UINT16_C(0xC300)  /* trapa */
};

static int test_slot_rule(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot state;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_system_slot_words, 2U, SUITE_ENTRY));
    CHECK(db_run(machine, 5U, &result) == DB_OK && result.stop == DB_STOP_ILLEGAL_SLOT &&
          result.retired == 1U && result.opcode == UINT16_C(0xC300));
    CHECK(db_inspect(machine, &state) == DB_OK && state.pending_branch == 1U &&
          state.branch_target == SUITE_ENTRY + 4U && state.pc == SUITE_ENTRY + 2U);
    CHECK(stable_fault(machine, DB_STOP_ILLEGAL_SLOT, UINT16_C(0xC300), 0U, SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
    db_destroy(machine);
    CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_system_slot_words, 2U, UINT32_C(0x8C010000)));
    CHECK(db_run(machine, 5U, &result) == DB_OK && result.stop == DB_STOP_UNSUPPORTED_OPCODE &&
          result.retired == 1U && result.opcode == UINT16_C(0xC300));
    CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, UINT16_C(0xC300), 0U,
        UINT32_C(0x8C010000), 256U) == 0);
    db_destroy(machine);
    return 0;
}


/* Kind-D neighbours of the Table 7.8 rows in system_literals.json (one word per entry, each
 * with non-zero register fields so a loose mask is caught). The Core decodes none of them:
 * every one stops UNSUPPORTED_OPCODE with nothing retired in both profiles. Suite-only. The FPUL
 * transfers and the FPSCR read and store forms left this list when the float stage made them rows; the
 * FPSCR load stays because the zeroed register fails the FPSCR screen. */
static const uint16_t suite_system_neighbour_words[] = {
    UINT16_C(0x411E), /* nb-ldc-gbr */
    UINT16_C(0x415E), /* nb-ldc-undef-5e */
    UINT16_C(0x416E), /* nb-ldc-undef-6e */
    UINT16_C(0x417E), /* nb-ldc-undef-7e */
    UINT16_C(0x41BE), /* nb-ldc-rn-bank */
    UINT16_C(0x41FA), /* nb-ldc-dbr */
    UINT16_C(0x410A), /* nb-lds-mach */
    UINT16_C(0x411A), /* nb-lds-macl */
    UINT16_C(0x412A), /* nb-lds-pr */
    UINT16_C(0x416A), /* nb-lds-fpscr */
    UINT16_C(0x4117), /* nb-ldc-l-gbr */
    UINT16_C(0x4157), /* nb-ldc-l-undef-57 */
    UINT16_C(0x4167), /* nb-ldc-l-undef-67 */
    UINT16_C(0x4177), /* nb-ldc-l-undef-77 */
    UINT16_C(0x41B7), /* nb-ldc-l-rn-bank */
    UINT16_C(0x41F6), /* nb-ldc-l-dbr */
    UINT16_C(0x4106), /* nb-lds-l-mach */
    UINT16_C(0x4116), /* nb-lds-l-macl */
    UINT16_C(0x4126), /* nb-lds-l-pr */
    UINT16_C(0x0112), /* nb-stc-gbr */
    UINT16_C(0x0152), /* nb-stc-undef-52 */
    UINT16_C(0x0162), /* nb-stc-undef-62 */
    UINT16_C(0x0172), /* nb-stc-undef-72 */
    UINT16_C(0x01B2), /* nb-stc-rm-bank */
    UINT16_C(0x01FA), /* nb-stc-dbr */
    UINT16_C(0x010A), /* nb-sts-mach */
    UINT16_C(0x011A), /* nb-sts-macl */
    UINT16_C(0x012A), /* nb-sts-pr */
    UINT16_C(0x4113), /* nb-stc-l-gbr */
    UINT16_C(0x4153), /* nb-stc-l-undef-53 */
    UINT16_C(0x4163), /* nb-stc-l-undef-63 */
    UINT16_C(0x4173), /* nb-stc-l-undef-73 */
    UINT16_C(0x41B3), /* nb-stc-l-rm-bank */
    UINT16_C(0x41F2), /* nb-stc-l-dbr */
    UINT16_C(0x4102), /* nb-sts-l-mach */
    UINT16_C(0x4112), /* nb-sts-l-macl */
    UINT16_C(0x4122), /* nb-sts-l-pr */
    UINT16_C(0x4142), /* nb-stc-l-undef-42 */
    UINT16_C(0x000B), /* nb-rts */
    UINT16_C(0x001B), /* nb-sleep */
    UINT16_C(0x0038), /* nb-ldtlb */
    UINT16_C(0x0028), /* nb-clrmac */
    UINT16_C(0xC255), /* nb-trapa-c2 */
    UINT16_C(0xC455), /* nb-trapa-c4 */
    UINT16_C(0xC755), /* nb-mova */
    UINT16_C(0x6124), /* nb-6nm4 */
    UINT16_C(0x6125), /* nb-6nm5 */
    UINT16_C(0x6127), /* nb-6nm7 */
    UINT16_C(0x6128), /* nb-6nm8 */
    UINT16_C(0x6129), /* nb-6nm9 */
    UINT16_C(0x612A), /* nb-6nma */
    UINT16_C(0x612B), /* nb-6nmb */
    UINT16_C(0x612E), /* nb-6nme */
    UINT16_C(0x612F) /* nb-6nmf */
};

/* The two SGR loads are refused by a model decision (Table 7.8 has no SGR load row) although
 * sh-elf-as accepts them. */
static const uint16_t suite_system_sgr_load_words[] = {
    UINT16_C(0x413A), /* ldc-sgr */
    UINT16_C(0x4136) /* ldc-l-sgr */
};

/* One word per neighbour_exclusions family: these decode today and must keep decoding in
 * the profiles the literals file lists. The first eight run in both profiles; the last four
 * (index SUITE_EXCLUSION_SCENE_ONLY_FIRST on) are scene-gated arms. Suite-only. */
#define SUITE_EXCLUSION_SCENE_ONLY_FIRST 8U
static const uint16_t suite_system_exclusion_words[] = {
    UINT16_C(0x60F0), /* 0x6nm0 */
    UINT16_C(0x60F1), /* 0x6nm1 */
    UINT16_C(0x60F2), /* 0x6nm2 */
    UINT16_C(0x6013), /* 0x6nm3 */
    UINT16_C(0x601C), /* 0x6nmC */
    UINT16_C(0x601D), /* 0x6nmD */
    UINT16_C(0x4F2B), /* 0x4m2B */
    UINT16_C(0x0009), /* 0x0009 */
    UINT16_C(0xC801), /* 0xC8ii */
    UINT16_C(0x4110), /* 0x4n10 */
    UINT16_C(0x2F16), /* 0x2nm6 */
    UINT16_C(0x2118)  /* 0x2nm8 */
};

/* Guest whose only instruction is LDC R1,SGR: the unsupported-form negative control. */
static const uint16_t suite_system_control_unsupported_words[] = {
    UINT16_C(0x413A) /* control: LDC R1,SGR is refused by decision */
};

static size_t digest_size_for(const char *profile) {
    return strcmp(profile, DB_SCENE_PROFILE_ID) == 0 ? (size_t)SUITE_DIGEST_SIZE : (size_t)DB_RAM_SIZE;
}

static int test_neighbours_and_exclusions(void) {
    const char *profiles[2] = {DB_PROFILE_ID, DB_SCENE_PROFILE_ID};
    db_profile profile;
    CHECK(db_get_profile(DB_SCENE_PROFILE_ID, &profile) == DB_OK);
    CHECK(strstr(profile.unsupported, "user-mode") != NULL &&
          strstr(profile.unsupported, "exception-reset-state") != NULL);
    for (size_t p = 0U; p < 2U; ++p) {
        db_machine *machine = NULL;
        db_run_result result;
        CHECK(db_create(profiles[p], &machine) == DB_OK && machine != NULL);
        const size_t size = digest_size_for(profiles[p]);
        for (size_t i = 0U; i < sizeof(suite_system_neighbour_words) / sizeof(suite_system_neighbour_words[0]); ++i) {
            CHECK(load_words(machine, &suite_system_neighbour_words[i], 1U, SUITE_ENTRY));
            CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, suite_system_neighbour_words[i], 0U,
                SUITE_ENTRY, (uint32_t)size) == 0);
        }
        for (size_t i = 0U; i < sizeof(suite_system_sgr_load_words) / sizeof(suite_system_sgr_load_words[0]); ++i) {
            CHECK(load_words(machine, &suite_system_sgr_load_words[i], 1U, SUITE_ENTRY));
            CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, suite_system_sgr_load_words[i], 0U,
                SUITE_ENTRY, (uint32_t)size) == 0);
        }
        for (size_t i = 0U; i < sizeof(suite_system_exclusion_words) / sizeof(suite_system_exclusion_words[0]); ++i) {
            const uint16_t word = suite_system_exclusion_words[i];
            CHECK(load_words(machine, &word, 1U, SUITE_ENTRY));
            if (i >= SUITE_EXCLUSION_SCENE_ONLY_FIRST && p == 0U) {
                CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, word, 0U, SUITE_ENTRY, (uint32_t)size) == 0);
            } else {
                CHECK(db_run(machine, 1U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 1U);
            }
        }
        db_destroy(machine);
    }
    return 0;
}

/* Atomic refusals that exist since the tracer: the refused word keeps pc, state and RAM,
 * stops UNSUPPORTED_OPCODE with fault_address 0 and repeats identically. */
static const uint16_t suite_system_refusal_ldc_md0_words[] = {
    UINT16_C(0xE800), /* core:mov-imm: R8 = 0, so SR would lose MD */
    UINT16_C(0x480E)  /* ldc-sr */
};
static const uint16_t suite_system_refusal_rte_words[] = {
    UINT16_C(0x002B)  /* rte with the initial SSR (MD=0) */
};
static const uint16_t suite_system_refusal_trapa_words[] = {
    UINT16_C(0xD801), /* core:mov-l-pcrel: R8 = 0x50000000 (MD and BL) */
    UINT16_C(0x480E), /* ldc-sr */
    UINT16_C(0xC301), /* trapa with BL=1 */
    UINT16_C(0x0000), /* data:pad */
    UINT16_C(0x0000), /* data:literal-lo */
    UINT16_C(0x5000)  /* data:literal-hi */
};

static int test_existing_refusals(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot state;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_system_refusal_ldc_md0_words, 2U, SUITE_ENTRY));
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, UINT16_C(0x480E), 0U, SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
    CHECK(load_words(machine, suite_system_refusal_rte_words, 1U, SUITE_ENTRY));
    CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, UINT16_C(0x002B), 0U, SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
    CHECK(db_inspect(machine, &state) == DB_OK && state.pending_branch == 0U && state.branch_target == 0U);
    CHECK(load_words(machine, suite_system_refusal_trapa_words, 6U, SUITE_ENTRY));
    CHECK(db_run(machine, 2U, &result) == DB_OK && result.retired == 2U && result.stop == DB_STOP_BUDGET);
    CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, UINT16_C(0xC301), 0U, SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
    db_destroy(machine);
    return 0;
}


static int test_forms(void) {
    db_machine *machine = NULL;
    db_run_result last;
    db_snapshot state;
    char reason[96];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, case_system_forms_words,
        sizeof(case_system_forms_words) / sizeof(case_system_forms_words[0]), SUITE_ENTRY));
    CHECK(db_run(machine, FORMS_BUDGET, &last) == DB_OK);
    check_tracer(machine, &last, suite_system_forms_expected, FORMS_FIELD_COUNT, FORMS_SENTINEL_INDEX,
                 reason, sizeof(reason));
    if (strcmp(reason, "pass") != 0) {
        (void)fprintf(stderr, "%s:%d: forms reason=%s\n", __FILE__, __LINE__, reason);
        db_destroy(machine);
        return 1;
    }
    CHECK(last.stop == DB_STOP_BUDGET && db_inspect(machine, &state) == DB_OK && state.t == 1U);
    db_destroy(machine);
    return 0;
}

/* Forms that touch memory: a fault leaves the pointer register, pc, state and RAM alone. */
static const uint16_t suite_system_fault_stcl_words[] = {
    UINT16_C(0xE800), /* core:mov-imm: R8 = 0 */
    UINT16_C(0x4803)  /* stc-l-sr: stores at 0xFFFFFFFC */
};
static const uint16_t suite_system_fault_ldcl_words[] = {
    UINT16_C(0xE800), /* core:mov-imm: R8 = 0 */
    UINT16_C(0x4807)  /* ldc-l-sr: loads from 0 */
};
static const uint16_t suite_system_fault_postinc_words[] = {
    UINT16_C(0xE800), /* core:mov-imm: R8 = 0 */
    UINT16_C(0x6286)  /* mov-l-postinc: loads from 0 */
};
static const uint16_t suite_system_refusal_ldcl_md0_words[] = {
    UINT16_C(0x4F07)  /* ldc-l-sr: R15 points at a zero word, so SR would lose MD */
};
/* STC.L VBR,@-R8 into INTEVT then MOV.L @R8+,R9 reads it back */
static const uint16_t suite_system_p4_long_words[] = {
    UINT16_C(0xD802), /* core:mov-l-pcrel */
    UINT16_C(0xDA03), /* core:mov-l-pcrel */
    UINT16_C(0x4A2E), /* ldc-vbr */
    UINT16_C(0x4823), /* stc-l-vbr */
    UINT16_C(0x6986), /* mov-l-postinc */
    UINT16_C(0x0009), /* core:nop */
    UINT16_C(0x002C), /* data:intevt-address-plus-4-lo */
    UINT16_C(0xFF00), /* data:intevt-address-plus-4-hi */
    UINT16_C(0x5678), /* data:value-lo */
    UINT16_C(0x1234) /* data:value-hi */
};

static int test_breadth_faults_and_p4_long(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot state;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_system_fault_stcl_words, 2U, SUITE_ENTRY));
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(stable_fault(machine, DB_STOP_STORE_FAULT, UINT16_C(0x4803), UINT32_C(0xFFFFFFFC), SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
    CHECK(db_inspect(machine, &state) == DB_OK && state.gpr[8] == 0U);
    CHECK(load_words(machine, suite_system_fault_ldcl_words, 2U, SUITE_ENTRY));
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(stable_fault(machine, DB_STOP_LOAD_FAULT, UINT16_C(0x4807), 0U, SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
    CHECK(db_inspect(machine, &state) == DB_OK && state.gpr[8] == 0U);
    CHECK(load_words(machine, suite_system_fault_postinc_words, 2U, SUITE_ENTRY));
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(stable_fault(machine, DB_STOP_LOAD_FAULT, UINT16_C(0x6286), 0U, SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
    CHECK(db_inspect(machine, &state) == DB_OK && state.gpr[8] == 0U && state.gpr[2] == 0U);
    CHECK(load_words(machine, suite_system_refusal_ldcl_md0_words, 1U, SUITE_ENTRY));
    CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, UINT16_C(0x4F07), 0U, SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
    CHECK(db_inspect(machine, &state) == DB_OK && state.gpr[15] == UINT32_C(0x8CFFFFFC));
    /* P4 through the .L forms follows the same window: INTEVT is written by STC.L and read back
     * by a post-increment load, and VRAM is untouched. */
    CHECK(load_words(machine, suite_system_p4_long_words,
        sizeof(suite_system_p4_long_words) / sizeof(suite_system_p4_long_words[0]), SUITE_ENTRY));
    const uint64_t vram_before = region_digest(machine, DB_SCENE_VRAM_BASE, DB_SCENE_VRAM_SIZE);
    CHECK(vram_before != 0U);
    CHECK(db_run(machine, 6U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 6U);
    CHECK(db_inspect(machine, &state) == DB_OK && state.gpr[9] == UINT32_C(0x12345678) &&
          state.gpr[8] == UINT32_C(0xFF00002C));
    CHECK(region_digest(machine, DB_SCENE_VRAM_BASE, DB_SCENE_VRAM_SIZE) == vram_before);
    db_destroy(machine);
    return 0;
}


/* ---- Slot rule, entry rules, P4 neighbour matrix, split sweep, replay and isolation ---- */
/* R8 = target and SPC, R9 = SSR 0x400000F0 (MD set) so RTE is a valid branch */
static const uint16_t suite_system_slot_prefix_words[] = {
    UINT16_C(0xD802), /* core:mov-l-pcrel */
    UINT16_C(0xD903), /* core:mov-l-pcrel */
    UINT16_C(0x493E), /* ldc-ssr */
    UINT16_C(0x484E) /* ldc-spc */
};
/* literal pool after the branch and the slot */
static const uint16_t suite_system_slot_pool_words[] = {
    UINT16_C(0x0100), /* data:target-lo */
    UINT16_C(0x8C01), /* data:target-hi */
    UINT16_C(0x00F0), /* data:ssr-value-lo */
    UINT16_C(0x4000) /* data:ssr-value-hi */
};

static const uint16_t suite_system_slot_branch_words[] = {
    UINT16_C(0xA000), /* core:bra, displacement 0 */
    UINT16_C(0x482B), /* core:jmp @R8 */
    UINT16_C(0x8F00), /* core:bf-s, displacement 0, taken because T is 0 */
    UINT16_C(0x002B)  /* rte with SSR 0x400000F0 and SPC 0x8C010100 */
};
static const uint16_t suite_system_slot_form_words[] = {
    UINT16_C(0xC315), /* trapa */
    UINT16_C(0x002B), /* rte */
    UINT16_C(0x490E), /* ldc-sr */
    UINT16_C(0x4907)  /* ldc-l-sr */
};
/* The delay-slot negative control: BRA with a TRAPA in its slot. */
static const uint16_t suite_system_control_slot_words[] = {
    UINT16_C(0xA000), /* core:bra */
    UINT16_C(0xC315)  /* trapa in the slot */
};
static const uint32_t slot_targets[4] = {
    UINT32_C(0x8C01000C), UINT32_C(0x8C010100), UINT32_C(0x8C01000C), UINT32_C(0x8C010100)
};

/* TRAPA, RTE, LDC Rm,SR and LDC.L @Rm+,SR in the slot of BRA, JMP, BF/S and RTE stop
 * ILLEGAL_SLOT in the scene profile (the branch is retired, its slot is not, pending_branch
 * and branch_target survive) and UNSUPPORTED_OPCODE in the diagnostic profile, where only
 * BRA and JMP decode. Each stop repeats identically. */
static int test_slot_matrix(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot state;
    uint16_t words[10];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t b = 0U; b < 4U; ++b) {
        for (size_t s = 0U; s < 4U; ++s) {
            const uint16_t slot = suite_system_slot_form_words[s];
            memcpy(words, suite_system_slot_prefix_words, 4U * sizeof(words[0]));
            words[4] = suite_system_slot_branch_words[b];
            words[5] = slot;
            memcpy(&words[6], suite_system_slot_pool_words, 4U * sizeof(words[0]));
            CHECK(load_words(machine, words, 10U, SUITE_ENTRY));
            CHECK(db_run(machine, 20U, &result) == DB_OK && result.stop == DB_STOP_ILLEGAL_SLOT &&
                  result.retired == 5U && result.opcode == slot && result.fault_address == 0U &&
                  result.pc == SUITE_ENTRY + 10U);
            CHECK(db_inspect(machine, &state) == DB_OK && state.pending_branch == 1U &&
                  state.branch_target == slot_targets[b]);
            CHECK(stable_fault(machine, DB_STOP_ILLEGAL_SLOT, slot, 0U, SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
        }
    }
    db_destroy(machine);
    CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t s = 0U; s < 4U; ++s) {
        const uint16_t slot = suite_system_slot_form_words[s];
        words[0] = UINT16_C(0xA000);
        words[1] = slot;
        CHECK(load_words(machine, words, 2U, SUITE_ENTRY));
        CHECK(db_run(machine, 5U, &result) == DB_OK && result.stop == DB_STOP_UNSUPPORTED_OPCODE &&
              result.retired == 1U && result.opcode == slot && result.fault_address == 0U);
        CHECK(db_inspect(machine, &state) == DB_OK && state.pending_branch == 1U &&
              state.branch_target == SUITE_ENTRY + 4U);
        CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, slot, 0U, SUITE_ENTRY, DB_RAM_SIZE) == 0);
        words[0] = UINT16_C(0xE800); /* core:mov-imm: R8 = 0 */
        words[1] = UINT16_C(0x482B); /* core:jmp @R8 */
        words[2] = slot;
        CHECK(load_words(machine, words, 3U, SUITE_ENTRY));
        CHECK(db_run(machine, 5U, &result) == DB_OK && result.stop == DB_STOP_UNSUPPORTED_OPCODE &&
              result.retired == 2U && result.opcode == slot && result.fault_address == 0U);
        CHECK(db_inspect(machine, &state) == DB_OK && state.pending_branch == 1U && state.branch_target == 0U);
        CHECK(stable_fault(machine, DB_STOP_UNSUPPORTED_OPCODE, slot, 0U, SUITE_ENTRY, DB_RAM_SIZE) == 0);
    }
    db_destroy(machine);
    return 0;
}

/* TRAPA as a branch target, handler at VBR+0x100 (word 128); vbr literal is words 14,15 */
static const uint16_t suite_system_entry_words[] = {
    UINT16_C(0xD806), /* core:mov-l-pcrel */
    UINT16_C(0x482E), /* ldc-vbr */
    UINT16_C(0xDC06), /* core:mov-l-pcrel */
    UINT16_C(0xE077), /* core:mov-imm */
    UINT16_C(0xA001), /* core:bra */
    UINT16_C(0x0009), /* core:nop */
    UINT16_C(0xE455), /* core:mov-imm */
    UINT16_C(0xC321), /* trapa */
    UINT16_C(0xDD04), /* core:mov-l-pcrel */
    UINT16_C(0x1CD2), /* core:mov-l-disp-store */
    UINT16_C(0x1C01), /* core:mov-l-disp-store */
    UINT16_C(0xAFFE), /* core:bra */
    UINT16_C(0x0009), /* core:nop */
    UINT16_C(0x0000), /* data:pad */
    UINT16_C(0x0000), /* data:vbr-lo */
    UINT16_C(0x8C01), /* data:vbr-hi */
    UINT16_C(0x0000), /* data:mailbox-lo */
    UINT16_C(0x8C02), /* data:mailbox-hi */
    UINT16_C(0xFFEE), /* data:sentinel-lo */
    UINT16_C(0xD0C0), /* data:sentinel-hi */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0942), /* stc-spc */
    UINT16_C(0x1C90), /* core:mov-l-disp-store */
    UINT16_C(0x002B), /* rte */
    UINT16_C(0x0009) /* core:nop */
};
/* handler RTE whose slot is an unaligned MOV.L load */
static const uint16_t suite_system_rte_fault_words[] = {
    UINT16_C(0xD802), /* core:mov-l-pcrel */
    UINT16_C(0x482E), /* ldc-vbr */
    UINT16_C(0xD902), /* core:mov-l-pcrel */
    UINT16_C(0xE011), /* core:mov-imm */
    UINT16_C(0xC303), /* trapa */
    UINT16_C(0x0000), /* data:pad */
    UINT16_C(0x0000), /* data:vbr-lo */
    UINT16_C(0x8C01), /* data:vbr-hi */
    UINT16_C(0x0001), /* data:unaligned-address-lo */
    UINT16_C(0x8C02), /* data:unaligned-address-hi */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0xE099), /* core:mov-imm */
    UINT16_C(0x002B), /* rte */
    UINT16_C(0x6192) /* core:mov-l-load */
};
#define ENTRY_VBR_LOW_INDEX 14U
#define ENTRY_VBR_HIGH_INDEX 15U
#define ENTRY_RETIRED_AT_TRAPA 7U

static int read_u32(const db_machine *machine, uint32_t address, uint32_t *value) {
    uint8_t bytes[4];
    if (db_read_memory(machine, address, bytes, sizeof(bytes)) != DB_OK) return 0;
    *value = (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) | ((uint32_t)bytes[2] << 16U) |
        ((uint32_t)bytes[3] << 24U);
    return 1;
}

/* A TRAPA whose VBR+0x100 wraps, is odd or leaves RAM commits entry (the bank is exchanged
 * and the TRAPA retires) and then stops FETCH_FAULT at the handler address, stably. */
static int run_entry_variant(uint32_t vbr, uint32_t handler) {
    uint16_t words[sizeof(suite_system_entry_words) / sizeof(suite_system_entry_words[0])];
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot state;
    memcpy(words, suite_system_entry_words, sizeof(words));
    words[ENTRY_VBR_LOW_INDEX] = (uint16_t)(vbr & UINT32_C(0xFFFF));
    words[ENTRY_VBR_HIGH_INDEX] = (uint16_t)(vbr >> 16U);
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, words, sizeof(words) / sizeof(words[0]), SUITE_ENTRY));
    CHECK(db_run(machine, 50U, &result) == DB_OK && result.stop == DB_STOP_FETCH_FAULT &&
          result.retired == ENTRY_RETIRED_AT_TRAPA && result.fault_address == handler &&
          result.pc == handler && result.opcode == 0U);
    CHECK(db_inspect(machine, &state) == DB_OK && state.pc == handler && state.gpr[0] == 0U &&
          state.pending_branch == 0U);
    CHECK(stable_fault(machine, DB_STOP_FETCH_FAULT, 0U, handler, SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
    db_destroy(machine);
    return 0;
}

static int test_entry_rules(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot state;
    uint32_t value = 0U;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_system_entry_words,
        sizeof(suite_system_entry_words) / sizeof(suite_system_entry_words[0]), SUITE_ENTRY));
    /* Rule A: a zero budget retires nothing, and a budget ending exactly after the TRAPA
     * leaves pc at VBR+0x100 with the TRAPA retired and the bank exchanged. */
    CHECK(db_run(machine, 0U, &result) == DB_OK && result.retired == 0U && result.stop == DB_STOP_BUDGET);
    CHECK(db_inspect(machine, &state) == DB_OK && state.pc == SUITE_ENTRY && state.retired == 0U);
    CHECK(db_run(machine, ENTRY_RETIRED_AT_TRAPA, &result) == DB_OK && result.stop == DB_STOP_BUDGET &&
          result.retired == ENTRY_RETIRED_AT_TRAPA && result.pc == UINT32_C(0x8C010100));
    CHECK(db_inspect(machine, &state) == DB_OK && state.pc == UINT32_C(0x8C010100) && state.gpr[0] == 0U);
    CHECK(db_run(machine, 50U, &result) == DB_OK && result.stop == DB_STOP_BUDGET);
    /* TRAPA as the target of BRA saves target+2: the BRA skips R4, the handler stores SPC. */
    CHECK(read_u32(machine, SUITE_MAILBOX, &value) && value == UINT32_C(0x8C010010));
    CHECK(read_u32(machine, SUITE_MAILBOX + 4U, &value) && value == UINT32_C(0x00000077));
    CHECK(read_u32(machine, SUITE_MAILBOX + 8U, &value) && value == SUITE_SENTINEL);
    CHECK(db_inspect(machine, &state) == DB_OK && state.gpr[4] == 0U);
    db_destroy(machine);
    CHECK(run_entry_variant(UINT32_C(0xFFFFFF80), UINT32_C(0x00000080)) == 0);   /* wraps */
    CHECK(run_entry_variant(UINT32_C(0x8C010201), UINT32_C(0x8C010301)) == 0);   /* odd */
    CHECK(run_entry_variant(UINT32_C(0x00001000), UINT32_C(0x00001100)) == 0);   /* outside RAM */
    return 0;
}

/* RTE restores SR and the bank before its slot runs: a faulting slot (an unaligned MOV.L)
 * stops LOAD_FAULT with the RTE branch pending to SPC and bank 0 already active. */
static int test_rte_slot_fault(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot state;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_system_rte_fault_words,
        sizeof(suite_system_rte_fault_words) / sizeof(suite_system_rte_fault_words[0]), SUITE_ENTRY));
    CHECK(db_run(machine, 30U, &result) == DB_OK && result.stop == DB_STOP_LOAD_FAULT &&
          result.retired == 7U && result.fault_address == UINT32_C(0x8C020001) &&
          result.opcode == UINT16_C(0x6192));
    CHECK(db_inspect(machine, &state) == DB_OK && state.pending_branch == 1U &&
          state.branch_target == UINT32_C(0x8C01000A) && state.gpr[0] == UINT32_C(0x11));
    CHECK(stable_fault(machine, DB_STOP_LOAD_FAULT, UINT16_C(0x6192), UINT32_C(0x8C020001),
        SUITE_ENTRY, SUITE_DIGEST_SIZE) == 0);
    db_destroy(machine);
    return 0;
}

/* P4 neighbour matrix. Every row keeps its pre-Phase-12 LOAD_FAULT or STORE_FAULT:
 * retired 0, fault address equal to the access address, state, RAM and VRAM unchanged, an
 * identical repeat and a refusing observer. Rows are {access word, address, profile, stop,
 * fault address}; the table is committed so the pre-Phase-12 baseline can be rendered from it. */
enum { PROFILE_DIAG = 0, PROFILE_SCENE = 1 };
typedef struct p4_case {
    uint16_t word;
    uint32_t address;
    int profile;
    db_stop stop;
    uint32_t fault;
} p4_case;
static const p4_case suite_system_p4_cases[] = {
    {UINT16_C(0x6212), UINT32_C(0xFF00001C), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF00001C)},
    {UINT16_C(0x2122), UINT32_C(0xFF00001C), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF00001C)},
    {UINT16_C(0x6212), UINT32_C(0xFF00002C), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF00002C)},
    {UINT16_C(0x2122), UINT32_C(0xFF00002C), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF00002C)},
    {UINT16_C(0x6212), UINT32_C(0xFF000000), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000000)},
    {UINT16_C(0x2122), UINT32_C(0xFF000000), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF000000)},
    {UINT16_C(0x6212), UINT32_C(0xFF000030), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000030)},
    {UINT16_C(0x2122), UINT32_C(0xFF000030), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF000030)},
    {UINT16_C(0x6212), UINT32_C(0xFFFFFFFC), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFFFFFFFC)},
    {UINT16_C(0x2122), UINT32_C(0xFFFFFFFC), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFFFFFFFC)},
    {UINT16_C(0x6210), UINT32_C(0xFF000020), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000020)},
    {UINT16_C(0x6211), UINT32_C(0xFF000020), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000020)},
    {UINT16_C(0x2120), UINT32_C(0xFF000020), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF000020)},
    {UINT16_C(0x2121), UINT32_C(0xFF000020), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF000020)},
    {UINT16_C(0x6210), UINT32_C(0xFF000024), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000024)},
    {UINT16_C(0x6211), UINT32_C(0xFF000024), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000024)},
    {UINT16_C(0x2120), UINT32_C(0xFF000024), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF000024)},
    {UINT16_C(0x2121), UINT32_C(0xFF000024), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF000024)},
    {UINT16_C(0x6210), UINT32_C(0xFF000028), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000028)},
    {UINT16_C(0x6211), UINT32_C(0xFF000028), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000028)},
    {UINT16_C(0x2120), UINT32_C(0xFF000028), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF000028)},
    {UINT16_C(0x2121), UINT32_C(0xFF000028), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF000028)},
    {UINT16_C(0x6212), UINT32_C(0xFF000022), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000022)},
    {UINT16_C(0x2122), UINT32_C(0xFF000022), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF000022)},
    {UINT16_C(0x6212), UINT32_C(0xFF000025), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000025)},
    {UINT16_C(0x2122), UINT32_C(0xFF000025), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF000025)},
    {UINT16_C(0x6212), UINT32_C(0x1F000020), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0x1F000020)},
    {UINT16_C(0x2122), UINT32_C(0x1F000020), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0x1F000020)},
    {UINT16_C(0x6212), UINT32_C(0x1F000024), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0x1F000024)},
    {UINT16_C(0x2122), UINT32_C(0x1F000024), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0x1F000024)},
    {UINT16_C(0x6212), UINT32_C(0x1F000028), PROFILE_SCENE, DB_STOP_LOAD_FAULT, UINT32_C(0x1F000028)},
    {UINT16_C(0x2122), UINT32_C(0x1F000028), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0x1F000028)},
    {UINT16_C(0x6212), UINT32_C(0xFF00001C), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF00001C)},
    {UINT16_C(0x2122), UINT32_C(0xFF00001C), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF00001C)},
    {UINT16_C(0x6212), UINT32_C(0xFF00002C), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF00002C)},
    {UINT16_C(0x2122), UINT32_C(0xFF00002C), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF00002C)},
    {UINT16_C(0x6212), UINT32_C(0xFF000000), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000000)},
    {UINT16_C(0x2122), UINT32_C(0xFF000000), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000000)},
    {UINT16_C(0x6212), UINT32_C(0xFF000030), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000030)},
    {UINT16_C(0x2122), UINT32_C(0xFF000030), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000030)},
    {UINT16_C(0x6212), UINT32_C(0xFFFFFFFC), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFFFFFFFC)},
    {UINT16_C(0x2122), UINT32_C(0xFFFFFFFC), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFFFFFFFC)},
    {UINT16_C(0x6210), UINT32_C(0xFF000020), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000020)},
    {UINT16_C(0x6211), UINT32_C(0xFF000020), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000020)},
    {UINT16_C(0x2120), UINT32_C(0xFF000020), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000020)},
    {UINT16_C(0x2121), UINT32_C(0xFF000020), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000020)},
    {UINT16_C(0x6210), UINT32_C(0xFF000024), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000024)},
    {UINT16_C(0x6211), UINT32_C(0xFF000024), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000024)},
    {UINT16_C(0x2120), UINT32_C(0xFF000024), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000024)},
    {UINT16_C(0x2121), UINT32_C(0xFF000024), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000024)},
    {UINT16_C(0x6210), UINT32_C(0xFF000028), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000028)},
    {UINT16_C(0x6211), UINT32_C(0xFF000028), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000028)},
    {UINT16_C(0x2120), UINT32_C(0xFF000028), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000028)},
    {UINT16_C(0x2121), UINT32_C(0xFF000028), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000028)},
    {UINT16_C(0x6212), UINT32_C(0xFF000022), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000022)},
    {UINT16_C(0x2122), UINT32_C(0xFF000022), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000022)},
    {UINT16_C(0x6212), UINT32_C(0xFF000025), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000025)},
    {UINT16_C(0x2122), UINT32_C(0xFF000025), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000025)},
    {UINT16_C(0x6212), UINT32_C(0x1F000020), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0x1F000020)},
    {UINT16_C(0x2122), UINT32_C(0x1F000020), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0x1F000020)},
    {UINT16_C(0x6212), UINT32_C(0x1F000024), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0x1F000024)},
    {UINT16_C(0x2122), UINT32_C(0x1F000024), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0x1F000024)},
    {UINT16_C(0x6212), UINT32_C(0x1F000028), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0x1F000028)},
    {UINT16_C(0x2122), UINT32_C(0x1F000028), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0x1F000028)},
    {UINT16_C(0x6212), UINT32_C(0xFF000020), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000020)},
    {UINT16_C(0x2122), UINT32_C(0xFF000020), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000020)},
    {UINT16_C(0x6212), UINT32_C(0xFF000024), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000024)},
    {UINT16_C(0x2122), UINT32_C(0xFF000024), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000024)},
    {UINT16_C(0x6212), UINT32_C(0xFF000028), PROFILE_DIAG, DB_STOP_LOAD_FAULT, UINT32_C(0xFF000028)},
    {UINT16_C(0x2122), UINT32_C(0xFF000028), PROFILE_DIAG, DB_STOP_STORE_FAULT, UINT32_C(0xFF000028)},
    {UINT16_C(0x1120), UINT32_C(0xFF00001C), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF00001C)},
    {UINT16_C(0x2126), UINT32_C(0xFF00001C), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF00001C)},
    {UINT16_C(0x1120), UINT32_C(0xFF00002C), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF00002C)},
    {UINT16_C(0x2126), UINT32_C(0xFF00002C), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0xFF00002C)},
    {UINT16_C(0x1120), UINT32_C(0x1F000024), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0x1F000024)},
    {UINT16_C(0x2126), UINT32_C(0x1F000024), PROFILE_SCENE, DB_STOP_STORE_FAULT, UINT32_C(0x1F000024)}
};
#define P4_CASE_COUNT (sizeof(suite_system_p4_cases) / sizeof(suite_system_p4_cases[0]))

static uint8_t vram_saved[DB_SCENE_VRAM_SIZE];
static uint8_t vram_now[DB_SCENE_VRAM_SIZE];

static const char *stop_name(db_stop stop) {
    return (unsigned)stop < sizeof(stop_names) / sizeof(stop_names[0]) ? stop_names[(unsigned)stop]
                                                                       : "DB_STOP_UNKNOWN";
}

/* R1 carries the address (plus 4 for the predecrement store). The scene guest loads it from a
 * pool; the diagnostic guest builds it from MOV #imm, ADD Rm,Rn and ADD #imm only. */
static size_t build_p4_guest(const p4_case *row, uint16_t *words, size_t *prefix) {
    uint32_t value = row->address;
    if (row->word == UINT16_C(0x2126)) value += 4U;
    if (row->profile == PROFILE_SCENE) {
        words[0] = UINT16_C(0xD101);
        words[1] = row->word;
        words[2] = UINT16_C(0x0009);
        words[3] = UINT16_C(0x0000);
        words[4] = (uint16_t)(value & UINT32_C(0xFFFF));
        words[5] = (uint16_t)(value >> 16U);
        *prefix = 1U;
        return 6U;
    }
    size_t count = 0U;
    if (value == UINT32_C(0xFFFFFFFC)) {
        words[count++] = UINT16_C(0xE1FC);
    } else {
        if ((value & UINT32_C(0x00FFFFFF)) >= UINT32_C(0x80)) return 0U;
        words[count++] = (uint16_t)(UINT16_C(0xE100) | (uint16_t)(value >> 24U));
        for (unsigned i = 0U; i < 24U; ++i) words[count++] = UINT16_C(0x311C);
        words[count++] = (uint16_t)(UINT16_C(0x7100) | (uint16_t)(value & UINT32_C(0x7F)));
    }
    *prefix = count;
    words[count++] = row->word;
    return count;
}

static int run_p4_row(db_machine *const machines[2], const p4_case *row, int print) {
    db_machine *machine = machines[row->profile == PROFILE_SCENE ? 1 : 0];
    const uint32_t ram_span = row->profile == PROFILE_SCENE ? SUITE_DIGEST_SIZE : DB_RAM_SIZE;
    uint16_t words[40];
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

static int run_p4_matrix(int print) {
    db_machine *machines[2] = {NULL, NULL};
    CHECK(db_create(DB_PROFILE_ID, &machines[0]) == DB_OK && machines[0] != NULL);
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machines[1]) == DB_OK && machines[1] != NULL);
    int failed = 0;
    for (size_t i = 0U; i < P4_CASE_COUNT && failed == 0; ++i)
        failed = run_p4_row(machines, &suite_system_p4_cases[i], print);
    db_destroy(machines[0]);
    db_destroy(machines[1]);
    return failed;
}

/* Split sweep: run(k) then run(n-k) equals run(n) in the public state, the retired total and
 * the program, mailbox and scratch RAM, for every k in a window around each TRAPA and RTE
 * (the entry, the slot and the continuation) plus k = 0 and k = n. The guest must retire exactly
 * the stated number of TRAPA and RTE instructions, so an edit that drops one cannot pass. */
static int sweep_guest(const uint16_t *words, size_t count, uint32_t budget, unsigned traps,
                       unsigned rtes) {
    db_machine *reference = NULL, *split = NULL, *stepper = NULL;
    db_run_result whole, first, second, step;
    db_snapshot whole_state, split_state;
    uint32_t windows[64];
    size_t window_count = 0U;
    unsigned seen_traps = 0U, seen_rtes = 0U;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &reference) == DB_OK && db_create(DB_SCENE_PROFILE_ID, &split) == DB_OK &&
          db_create(DB_SCENE_PROFILE_ID, &stepper) == DB_OK);
    CHECK(load_words(stepper, words, count, SUITE_ENTRY));
    windows[window_count++] = 0U;
    windows[window_count++] = budget;
    for (uint32_t index = 1U; index <= budget; ++index) {
        CHECK(db_run(stepper, 1U, &step) == DB_OK);
        if (step.retired == 0U) break;
        if ((step.opcode & UINT16_C(0xFF00)) == UINT16_C(0xC300) || step.opcode == UINT16_C(0x002B)) {
            if (step.opcode == UINT16_C(0x002B)) ++seen_rtes;
            else ++seen_traps;
            for (uint32_t k = index > 2U ? index - 2U : 0U; k <= index + 3U && k <= budget; ++k) {
                CHECK(window_count < sizeof(windows) / sizeof(windows[0]));
                windows[window_count++] = k;
            }
        }
    }
    CHECK(seen_traps == traps && seen_rtes == rtes);
    CHECK(load_words(reference, words, count, SUITE_ENTRY));
    CHECK(db_run(reference, budget, &whole) == DB_OK && db_inspect(reference, &whole_state) == DB_OK);
    const uint64_t whole_digest = region_digest(reference, SUITE_ENTRY, SUITE_DIGEST_SIZE);
    CHECK(whole_digest != 0U);
    for (size_t w = 0U; w < window_count; ++w) {
        const uint32_t k = windows[w];
        CHECK(load_words(split, words, count, SUITE_ENTRY));
        CHECK(db_run(split, k, &first) == DB_OK && db_run(split, budget - k, &second) == DB_OK);
        CHECK(first.retired + second.retired == whole.retired && (k == budget || second.stop == whole.stop));
        CHECK(db_inspect(split, &split_state) == DB_OK && same_state(&whole_state, &split_state));
        CHECK(region_digest(split, SUITE_ENTRY, SUITE_DIGEST_SIZE) == whole_digest);
    }
    db_destroy(reference);
    db_destroy(split);
    db_destroy(stepper);
    return 0;
}

static int test_split_sweep(void) {
    /* Events per guest: tracer 2 TRAPA and 2 RTE, forms 1 and 1, entry-rule guest 1 and 1,
     * RTE-slot-fault guest 1 and 1 (its slot faults after the RTE retired). */
    CHECK(sweep_guest(case_system_tracer_words,
        sizeof(case_system_tracer_words) / sizeof(case_system_tracer_words[0]), TRACER_BUDGET, 2U, 2U) == 0);
    CHECK(sweep_guest(case_system_forms_words,
        sizeof(case_system_forms_words) / sizeof(case_system_forms_words[0]), FORMS_BUDGET, 1U, 1U) == 0);
    CHECK(sweep_guest(suite_system_entry_words,
        sizeof(suite_system_entry_words) / sizeof(suite_system_entry_words[0]), 60U, 1U, 1U) == 0);
    CHECK(sweep_guest(suite_system_rte_fault_words,
        sizeof(suite_system_rte_fault_words) / sizeof(suite_system_rte_fault_words[0]), 30U, 1U, 1U) == 0);
    return 0;
}

/* Step into the handler (bank 1, BL set) then a few instructions further. */
static int run_into_handler(db_machine *machine) {
    db_run_result step;
    db_snapshot state;
    for (unsigned i = 0U; i < 200U; ++i) {
        CHECK(db_run(machine, 1U, &step) == DB_OK && step.retired == 1U);
        CHECK(db_inspect(machine, &state) == DB_OK);
        if (state.pc == UINT32_C(0x8C010100)) return db_run(machine, 3U, &step) == DB_OK ? 0 : 1;
    }
    return 1;
}

static int fresh_machine_state(const db_machine *machine) {
    db_snapshot state;
    CHECK(db_inspect(machine, &state) == DB_OK);
    CHECK(state.pc == SUITE_ENTRY && state.retired == 0U && state.pending_branch == 0U &&
          state.branch_target == 0U && state.t == 0U && state.loaded == 1U);
    for (unsigned i = 0U; i < 15U; ++i) CHECK(state.gpr[i] == 0U);
    CHECK(state.gpr[15] == UINT32_C(0x8CFFFFFC));
    return 0;
}

/* db_reset and db_load after running into a handler restore the fresh state: the forms guest
 * reads SR 0x400000F0 and VBR 0 first, so it passes only from a fresh machine, and a second
 * full trace equals the first. */
static int test_reset_and_load_replay(void) {
    const size_t count = sizeof(case_system_forms_words) / sizeof(case_system_forms_words[0]);
    db_machine *machine = NULL;
    db_run_result last;
    db_snapshot reference, replay;
    char reason[96];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, case_system_forms_words, count, SUITE_ENTRY));
    CHECK(db_run(machine, FORMS_BUDGET, &last) == DB_OK);
    check_tracer(machine, &last, suite_system_forms_expected, FORMS_FIELD_COUNT, FORMS_SENTINEL_INDEX,
                 reason, sizeof(reason));
    CHECK(strcmp(reason, "pass") == 0);
    CHECK(db_inspect(machine, &reference) == DB_OK);
    const uint64_t reference_digest = region_digest(machine, SUITE_ENTRY, SUITE_DIGEST_SIZE);
    for (unsigned mode = 0U; mode < 2U; ++mode) {
        if (mode == 0U) {
            CHECK(db_reset(machine) == DB_OK);
        } else {
            CHECK(load_words(machine, case_system_forms_words, count, SUITE_ENTRY));
        }
        CHECK(fresh_machine_state(machine) == 0);
        CHECK(run_into_handler(machine) == 0);
        if (mode == 0U) {
            CHECK(db_reset(machine) == DB_OK);
        } else {
            CHECK(load_words(machine, case_system_forms_words, count, SUITE_ENTRY));
        }
        CHECK(fresh_machine_state(machine) == 0);
        CHECK(db_run(machine, FORMS_BUDGET, &last) == DB_OK);
        check_tracer(machine, &last, suite_system_forms_expected, FORMS_FIELD_COUNT, FORMS_SENTINEL_INDEX,
                     reason, sizeof(reason));
        CHECK(strcmp(reason, "pass") == 0);
        CHECK(db_inspect(machine, &replay) == DB_OK && same_state(&reference, &replay));
        CHECK(region_digest(machine, SUITE_ENTRY, SUITE_DIGEST_SIZE) == reference_digest);
    }
    db_destroy(machine);
    return 0;
}

/* Two machines with different VBR and TRAPA immediates, run in alternating odd-sized chunks,
 * each keep their own expected mailbox, and neither passes the other's expectations. */
static int test_two_instance_isolation(void) {
    const size_t base_count = sizeof(case_system_tracer_words) / sizeof(case_system_tracer_words[0]);
    uint16_t variant[700];
    tracer_field expected_a[TRACER_FIELD_COUNT], expected_b[TRACER_FIELD_COUNT];
    db_machine *a = NULL, *b = NULL;
    db_run_result last_a, last_b;
    char reason[96];
    CHECK(base_count == 403U);
    memset(variant, 0, sizeof(variant));
    memcpy(variant, case_system_tracer_words, base_count * sizeof(variant[0]));
    variant[TRACER_VBR_LOW_INDEX] = UINT16_C(0x0400);   /* VBR 0x8C010400 */
    variant[TRACER_VBR_HIGH_INDEX] = UINT16_C(0x8C01);
    variant[14] = UINT16_C(0xC333);                     /* first TRAPA immediate */
    variant[19] = UINT16_C(0xC344);                     /* second TRAPA immediate */
    memcpy(&variant[640], &case_system_tracer_words[384], (base_count - 384U) * sizeof(variant[0]));
    memcpy(expected_a, suite_system_tracer_expected, sizeof(expected_a));
    memcpy(expected_b, suite_system_tracer_expected, sizeof(expected_b));
    for (size_t i = 0U; i < TRACER_FIELD_COUNT; ++i) {
        if (strcmp(expected_b[i].name, "vbr") == 0) expected_b[i].value = UINT32_C(0x8C010400);
        if (strcmp(expected_b[i].name, "tra") == 0) expected_b[i].value = UINT32_C(0x33) << 2U;
        if (strcmp(expected_b[i].name, "tra_2") == 0) expected_b[i].value = UINT32_C(0x44) << 2U;
    }
    CHECK(db_create(DB_SCENE_PROFILE_ID, &a) == DB_OK && db_create(DB_SCENE_PROFILE_ID, &b) == DB_OK);
    CHECK(load_words(a, case_system_tracer_words, base_count, SUITE_ENTRY));
    CHECK(load_words(b, variant, 659U, SUITE_ENTRY));
    uint32_t done_a = 0U, done_b = 0U;
    while (done_a < TRACER_BUDGET || done_b < TRACER_BUDGET) {
        uint32_t step = TRACER_BUDGET - done_a < 7U ? TRACER_BUDGET - done_a : 7U;
        CHECK(db_run(a, step, &last_a) == DB_OK);
        done_a += step;
        step = TRACER_BUDGET - done_b < 5U ? TRACER_BUDGET - done_b : 5U;
        CHECK(db_run(b, step, &last_b) == DB_OK);
        done_b += step;
    }
    check_tracer(a, &last_a, expected_a, TRACER_FIELD_COUNT, 6U, reason, sizeof(reason));
    CHECK(strcmp(reason, "pass") == 0);
    check_tracer(b, &last_b, expected_b, TRACER_FIELD_COUNT, 6U, reason, sizeof(reason));
    CHECK(strcmp(reason, "pass") == 0);
    check_tracer(a, &last_a, expected_b, TRACER_FIELD_COUNT, 6U, reason, sizeof(reason));
    CHECK(strcmp(reason, "mismatch:vbr observed=0x8C010200") == 0);
    check_tracer(b, &last_b, expected_a, TRACER_FIELD_COUNT, 6U, reason, sizeof(reason));
    CHECK(strcmp(reason, "mismatch:vbr observed=0x8C010400") == 0);
    db_destroy(a);
    db_destroy(b);
    return 0;
}

/* Negative controls through the same checker. Each variant must fail with its own observed
 * reason, so a generic failure cannot satisfy another control. A wrong vector sends the
 * handler to zeroed RAM (an unsupported opcode proves refusal, not the intended entry), a
 * wrong literal is caught as the named divergent field, and a short budget never reaches
 * the sentinel. */
static int run_control(const char *name, const char *expected_reason, int wrong_vector,
                       int wrong_literal, uint32_t budget) {
    uint16_t words[sizeof(case_system_tracer_words) / sizeof(case_system_tracer_words[0])];
    tracer_field expected[TRACER_FIELD_COUNT];
    db_machine *machine = NULL;
    db_run_result last;
    char reason[96];
    memcpy(words, case_system_tracer_words, sizeof(words));
    memcpy(expected, suite_system_tracer_expected, sizeof(expected));
    if (wrong_vector != 0) {
        words[TRACER_VBR_LOW_INDEX] = UINT16_C(0xFD00); /* data:vbr-lo: VBR 0x8C00FD00 */
        words[TRACER_VBR_HIGH_INDEX] = UINT16_C(0x8C00); /* data:vbr-hi */
    }
    if (wrong_literal != 0) {
        for (size_t i = 0U; i < TRACER_FIELD_COUNT; ++i)
            if (strcmp(expected[i].name, "tra") == 0) expected[i].value = UINT32_C(0x00000055);
    }
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, words, sizeof(words) / sizeof(words[0]), SUITE_ENTRY));
    CHECK(db_run(machine, budget, &last) == DB_OK);
    check_tracer(machine, &last, expected, TRACER_FIELD_COUNT, 6U, reason, sizeof(reason));
    (void)printf("CONTROL %s reason=%s\n", name, reason);
    CHECK(strcmp(reason, expected_reason) == 0);
    db_destroy(machine);
    return 0;
}

static int run_guest_control(const char *name, const char *expected_reason,
                            const uint16_t *words, size_t count, uint32_t budget) {
    db_machine *machine = NULL;
    db_run_result last;
    char reason[96];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, words, count, SUITE_ENTRY));
    CHECK(db_run(machine, budget, &last) == DB_OK);
    check_tracer(machine, &last, NULL, 0U, 6U, reason, sizeof(reason));
    (void)printf("CONTROL %s reason=%s\n", name, reason);
    CHECK(strcmp(reason, expected_reason) == 0);
    db_destroy(machine);
    return 0;
}

static int test_controls(void) {
    const char *wrong_vector = "stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C00FE00 opcode=0x0000";
    const char *wrong_literal = "mismatch:tra observed=0x00000054";
    const char *missing_output = "missing-output";
    const char *unsupported_form = "stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C010000 opcode=0x413A";
    const char *delay_slot = "stop:DB_STOP_ILLEGAL_SLOT pc=0x8C010002 opcode=0xC315";
    CHECK(strcmp(wrong_vector, wrong_literal) != 0 && strcmp(wrong_vector, missing_output) != 0 &&
          strcmp(wrong_literal, missing_output) != 0);
    CHECK(run_control("wrong-vector", wrong_vector, 1, 0, TRACER_BUDGET) == 0);
    CHECK(run_control("wrong-literal", wrong_literal, 0, 1, TRACER_BUDGET) == 0);
    CHECK(run_control("missing-output", missing_output, 0, 0, 30U) == 0);
    CHECK(run_guest_control("unsupported-form", unsupported_form,
        suite_system_control_unsupported_words, 1U, 10U) == 0);
    CHECK(run_guest_control("delay-slot", delay_slot,
        suite_system_control_slot_words, 2U, 10U) == 0);
    CHECK(strcmp(unsupported_form, "stop:DB_STOP_UNSUPPORTED_OPCODE pc=0x8C010000 opcode=0x413A") == 0 &&
          strcmp(delay_slot, wrong_vector) != 0 && strcmp(delay_slot, unsupported_form) != 0);
    (void)puts("CONTROLS: wrong-vector wrong-literal missing-output delay-slot unsupported-form");
    return 0;
}

/* ---- Register-bank preservation ---- */

/* An SR write that leaves RB unchanged must not exchange R0-R7. R0-R7 hold markers that differ at
 * every index between the banks (bank 0: 0x11..0x7F, bank 1: 0x01..0x08). R8 = SR 0x600000F0 (RB=1),
 * R11 = SR 0x400003F1 (RB=0, T=1), R10 -> a table holding 0x600000F0. Steps, each followed by
 * stores of R0/R3/R7: LDC Rm,SR 0 to 0; LDC Rm,SR 0 to 1 (the only exchange); LDC Rm,SR 1 to 1;
 * LDC.L @R10+,SR 1 to 1; TRAPA with RB already 1; RTE with SSR.RB = 1 from RB = 1; then 1 to 0 and
 * 0 to 1 again. Handler at VBR 0x8C00FFC0 + 0x100. */
static const uint16_t suite_system_bankkeep_words[] = {
    UINT16_C(0xD91E), /* core:mov-l-pcrel */
    UINT16_C(0xD820), /* core:mov-l-pcrel */
    UINT16_C(0xDB20), /* core:mov-l-pcrel */
    UINT16_C(0xDC21), /* core:mov-l-pcrel */
    UINT16_C(0xDA23), /* core:mov-l-pcrel */
    UINT16_C(0xDD1D), /* core:mov-l-pcrel */
    UINT16_C(0x4C2E), /* ldc-vbr */
    UINT16_C(0xE011), /* core:mov-imm */
    UINT16_C(0xE122), /* core:mov-imm */
    UINT16_C(0xE233), /* core:mov-imm */
    UINT16_C(0xE344), /* core:mov-imm */
    UINT16_C(0xE455), /* core:mov-imm */
    UINT16_C(0xE566), /* core:mov-imm */
    UINT16_C(0xE677), /* core:mov-imm */
    UINT16_C(0xE77F), /* core:mov-imm */
    UINT16_C(0x4B0E), /* ldc-sr */
    UINT16_C(0x1900), /* core:mov-l-disp-store */
    UINT16_C(0x1911), /* core:mov-l-disp-store */
    UINT16_C(0x1922), /* core:mov-l-disp-store */
    UINT16_C(0x1933), /* core:mov-l-disp-store */
    UINT16_C(0x1944), /* core:mov-l-disp-store */
    UINT16_C(0x1955), /* core:mov-l-disp-store */
    UINT16_C(0x1966), /* core:mov-l-disp-store */
    UINT16_C(0x1977), /* core:mov-l-disp-store */
    UINT16_C(0x0E02), /* stc-sr */
    UINT16_C(0x19E8), /* core:mov-l-disp-store */
    UINT16_C(0x480E), /* ldc-sr */
    UINT16_C(0x1909), /* core:mov-l-disp-store */
    UINT16_C(0xE001), /* core:mov-imm */
    UINT16_C(0xE102), /* core:mov-imm */
    UINT16_C(0xE203), /* core:mov-imm */
    UINT16_C(0xE304), /* core:mov-imm */
    UINT16_C(0xE405), /* core:mov-imm */
    UINT16_C(0xE506), /* core:mov-imm */
    UINT16_C(0xE607), /* core:mov-imm */
    UINT16_C(0xE708), /* core:mov-imm */
    UINT16_C(0x480E), /* ldc-sr */
    UINT16_C(0x190A), /* core:mov-l-disp-store */
    UINT16_C(0x193B), /* core:mov-l-disp-store */
    UINT16_C(0x197C), /* core:mov-l-disp-store */
    UINT16_C(0x4A07), /* ldc-l-sr */
    UINT16_C(0x190D), /* core:mov-l-disp-store */
    UINT16_C(0x193E), /* core:mov-l-disp-store */
    UINT16_C(0x197F), /* core:mov-l-disp-store */
    UINT16_C(0x1DA0), /* core:mov-l-disp-store */
    UINT16_C(0xC315), /* trapa */
    UINT16_C(0x1D06), /* core:mov-l-disp-store */
    UINT16_C(0x1D37), /* core:mov-l-disp-store */
    UINT16_C(0x1D78), /* core:mov-l-disp-store */
    UINT16_C(0x4B0E), /* ldc-sr */
    UINT16_C(0x1D09), /* core:mov-l-disp-store */
    UINT16_C(0x1D3A), /* core:mov-l-disp-store */
    UINT16_C(0x1D7B), /* core:mov-l-disp-store */
    UINT16_C(0x480E), /* ldc-sr */
    UINT16_C(0x1D0C), /* core:mov-l-disp-store */
    UINT16_C(0x1D3D), /* core:mov-l-disp-store */
    UINT16_C(0x1D7E), /* core:mov-l-disp-store */
    UINT16_C(0xDE07), /* core:mov-l-pcrel */
    UINT16_C(0x1DEF), /* core:mov-l-disp-store */
    UINT16_C(0xAFFE), /* core:bra */
    UINT16_C(0x0009), /* core:nop */
    UINT16_C(0x0000), /* data:pad */
    UINT16_C(0x0000), /* data:mailbox-lo */
    UINT16_C(0x8C02), /* data:mailbox-hi */
    UINT16_C(0x0040), /* data:mailbox-plus-0x40-lo */
    UINT16_C(0x8C02), /* data:mailbox-plus-0x40-hi */
    UINT16_C(0x00F0), /* data:sr-rb1-lo */
    UINT16_C(0x6000), /* data:sr-rb1-hi */
    UINT16_C(0x03F1), /* data:sr-rb0-t1-lo */
    UINT16_C(0x4000), /* data:sr-rb0-t1-hi */
    UINT16_C(0xFFC0), /* data:vbr-lo */
    UINT16_C(0x8C00), /* data:vbr-hi */
    UINT16_C(0xFFEE), /* data:sentinel-lo */
    UINT16_C(0xD0C0), /* data:sentinel-hi */
    UINT16_C(0x00F0), /* data:table-sr-rb1-lo */
    UINT16_C(0x6000), /* data:table-sr-rb1-hi */
    UINT16_C(0x0094), /* data:table-address-lo */
    UINT16_C(0x8C01), /* data:table-address-hi */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x1D01), /* core:mov-l-disp-store */
    UINT16_C(0x1D32), /* core:mov-l-disp-store */
    UINT16_C(0x1D73), /* core:mov-l-disp-store */
    UINT16_C(0x0E02), /* stc-sr */
    UINT16_C(0x1DE4), /* core:mov-l-disp-store */
    UINT16_C(0x0E32), /* stc-ssr */
    UINT16_C(0x1DE5), /* core:mov-l-disp-store */
    UINT16_C(0x002B), /* rte */
    UINT16_C(0x0009) /* core:nop */
};

#define BANKKEEP_BUDGET 200U
#define BANKKEEP_SENTINEL_INDEX 31U
static const tracer_field suite_system_bankkeep_expected[] = {
    {"b0_r0", 0U, UINT32_C(0x00000011)},        /* derived: bank 0 marker R0 survives LDC Rm,SR 0 to 0 */
    {"b0_r1", 1U, UINT32_C(0x00000022)},        /* derived: bank 0 marker R1 survives LDC Rm,SR 0 to 0 */
    {"b0_r2", 2U, UINT32_C(0x00000033)},        /* derived: bank 0 marker R2 survives LDC Rm,SR 0 to 0 */
    {"b0_r3", 3U, UINT32_C(0x00000044)},        /* derived: bank 0 marker R3 survives LDC Rm,SR 0 to 0 */
    {"b0_r4", 4U, UINT32_C(0x00000055)},        /* derived: bank 0 marker R4 survives LDC Rm,SR 0 to 0 */
    {"b0_r5", 5U, UINT32_C(0x00000066)},        /* derived: bank 0 marker R5 survives LDC Rm,SR 0 to 0 */
    {"b0_r6", 6U, UINT32_C(0x00000077)},        /* derived: bank 0 marker R6 survives LDC Rm,SR 0 to 0 */
    {"b0_r7", 7U, UINT32_C(0x0000007F)},        /* derived: bank 0 marker R7 survives LDC Rm,SR 0 to 0 */
    {"sr_t1", 8U, UINT32_C(0x400003F1)},        /* derived: 0x400003F1 lies inside sr-mask, so STC SR reads it back unchanged */
    {"b1_zero", 9U, UINT32_C(0x00000000)},      /* initial-inactive-bank: RB 0 to 1 exposes the zeroed bank 1 */
    {"b1_r0_same", 10U, UINT32_C(0x00000001)},  /* derived: bank 1 marker R0 survives LDC Rm,SR 1 to 1 */
    {"b1_r3_same", 11U, UINT32_C(0x00000004)},  /* derived: bank 1 marker R3 survives LDC Rm,SR 1 to 1 */
    {"b1_r7_same", 12U, UINT32_C(0x00000008)},  /* derived: bank 1 marker R7 survives LDC Rm,SR 1 to 1 */
    {"b1_r0_ldcl", 13U, UINT32_C(0x00000001)},  /* derived: bank 1 marker R0 survives LDC.L @Rm+,SR 1 to 1 */
    {"b1_r3_ldcl", 14U, UINT32_C(0x00000004)},  /* derived: bank 1 marker R3 survives LDC.L @Rm+,SR 1 to 1 */
    {"b1_r7_ldcl", 15U, UINT32_C(0x00000008)},  /* derived: bank 1 marker R7 survives LDC.L @Rm+,SR 1 to 1 */
    {"table_ptr", 16U, UINT32_C(0x8C010098)},   /* derived: table address 0x8C010094 plus the LDC.L post-increment of 4 (ldc-l-increment-order) */
    {"h_r0", 17U, UINT32_C(0x00000001)},        /* derived: TRAPA with RB already 1 leaves bank 1 R0 visible to the handler */
    {"h_r3", 18U, UINT32_C(0x00000004)},        /* derived: TRAPA with RB already 1 leaves bank 1 R3 visible to the handler */
    {"h_r7", 19U, UINT32_C(0x00000008)},        /* derived: TRAPA with RB already 1 leaves bank 1 R7 visible to the handler */
    {"h_sr", 20U, UINT32_C(0x700000F0)},        /* derived: SR 0x600000F0 at TRAPA gains BL, so the handler reads 0x700000F0 (trapa-entry) */
    {"h_ssr", 21U, UINT32_C(0x600000F0)},       /* derived: SSR is the SR at TRAPA, RB=1 included (trapa-entry) */
    {"rte_r0", 22U, UINT32_C(0x00000001)},      /* derived: RTE with SSR.RB=1 from RB=1 leaves bank 1 R0 alone (rte-restore) */
    {"rte_r3", 23U, UINT32_C(0x00000004)},      /* derived: RTE with SSR.RB=1 from RB=1 leaves bank 1 R3 alone (rte-restore) */
    {"rte_r7", 24U, UINT32_C(0x00000008)},      /* derived: RTE with SSR.RB=1 from RB=1 leaves bank 1 R7 alone (rte-restore) */
    {"back0_r0", 25U, UINT32_C(0x00000011)},    /* derived: RB 1 to 0 exposes bank 0 again with its marker R0 */
    {"back0_r3", 26U, UINT32_C(0x00000044)},    /* derived: RB 1 to 0 exposes bank 0 again with its marker R3 */
    {"back0_r7", 27U, UINT32_C(0x0000007F)},    /* derived: RB 1 to 0 exposes bank 0 again with its marker R7 */
    {"back1_r0", 28U, UINT32_C(0x00000001)},    /* derived: RB 0 to 1 exposes bank 1 again with its marker R0 */
    {"back1_r3", 29U, UINT32_C(0x00000004)},    /* derived: RB 0 to 1 exposes bank 1 again with its marker R3 */
    {"back1_r7", 30U, UINT32_C(0x00000008)},    /* derived: RB 0 to 1 exposes bank 1 again with its marker R7 */
    {"sentinel", 31U, UINT32_C(0xD0C0FFEE)}     /* tracer-sentinel */
};
#define BANKKEEP_FIELD_COUNT (sizeof(suite_system_bankkeep_expected) / sizeof(suite_system_bankkeep_expected[0]))

static int test_bankkeep(void) {
    db_machine *machine = NULL;
    db_run_result last;
    db_snapshot state;
    char reason[96];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_system_bankkeep_words,
        sizeof(suite_system_bankkeep_words) / sizeof(suite_system_bankkeep_words[0]), SUITE_ENTRY));
    CHECK(db_run(machine, BANKKEEP_BUDGET, &last) == DB_OK);
    check_tracer(machine, &last, suite_system_bankkeep_expected, BANKKEEP_FIELD_COUNT,
                 BANKKEEP_SENTINEL_INDEX, reason, sizeof(reason));
    if (strcmp(reason, "pass") != 0) {
        (void)fprintf(stderr, "%s:%d: bankkeep reason=%s\n", __FILE__, __LINE__, reason);
        db_destroy(machine);
        return 1;
    }
    /* RB ends at 1, so the public snapshot shows bank 1. */
    CHECK(last.stop == DB_STOP_BUDGET && db_inspect(machine, &state) == DB_OK);
    CHECK(state.gpr[0] == UINT32_C(0x01) && state.gpr[3] == UINT32_C(0x04) && state.gpr[7] == UINT32_C(0x08));
    db_destroy(machine);
    return 0;
}

/* ---- T bit and TRAPA immediates from 0x80 up ---- */

/* T lives only in state.t. R8 = SR 0x400000F1 (T=1), R9 = mailbox, R13 = P4 TRA address, R14 =
 * handler output pointer (mailbox + 0x40). Main: LDC R8,SR then STC SR (T=1); TST #0xFF,R0 with
 * R0 = 0x11 clears T, then STC SR must read T=0; LDC R8,SR (T=1) then TRAPA #0x2A, whose handler
 * appends its SR and TRA; RTE restores T=1; TST clears T again; TRAPA #0x80 and TRAPA #0xFF append
 * SR and TRA of T=0 entries. Handler at VBR 0x8C00FF60 + 0x100. */
static const uint16_t suite_system_tflag_words[] = {
    UINT16_C(0xD90C), /* core:mov-l-pcrel */
    UINT16_C(0xD80E), /* core:mov-l-pcrel */
    UINT16_C(0xDC0F), /* core:mov-l-pcrel */
    UINT16_C(0xDD0E), /* core:mov-l-pcrel */
    UINT16_C(0xDE0B), /* core:mov-l-pcrel */
    UINT16_C(0x4C2E), /* ldc-vbr */
    UINT16_C(0xE011), /* core:mov-imm */
    UINT16_C(0x480E), /* ldc-sr */
    UINT16_C(0x0102), /* stc-sr */
    UINT16_C(0x1910), /* core:mov-l-disp-store */
    UINT16_C(0xC8FF), /* tst-imm */
    UINT16_C(0x0102), /* stc-sr */
    UINT16_C(0x1911), /* core:mov-l-disp-store */
    UINT16_C(0x480E), /* ldc-sr */
    UINT16_C(0xC32A), /* trapa */
    UINT16_C(0x0102), /* stc-sr */
    UINT16_C(0x1912), /* core:mov-l-disp-store */
    UINT16_C(0xC8FF), /* tst-imm */
    UINT16_C(0xC380), /* trapa */
    UINT16_C(0xC3FF), /* trapa */
    UINT16_C(0x0102), /* stc-sr */
    UINT16_C(0x1913), /* core:mov-l-disp-store */
    UINT16_C(0xD106), /* core:mov-l-pcrel */
    UINT16_C(0x1914), /* core:mov-l-disp-store */
    UINT16_C(0xAFFE), /* core:bra */
    UINT16_C(0x0009), /* core:nop */
    UINT16_C(0x0000), /* data:mailbox-lo */
    UINT16_C(0x8C02), /* data:mailbox-hi */
    UINT16_C(0x0040), /* data:mailbox-plus-0x40-lo */
    UINT16_C(0x8C02), /* data:mailbox-plus-0x40-hi */
    UINT16_C(0x00F1), /* data:sr-t1-lo */
    UINT16_C(0x4000), /* data:sr-t1-hi */
    UINT16_C(0x0020), /* data:tra-address-lo */
    UINT16_C(0xFF00), /* data:tra-address-hi */
    UINT16_C(0xFF60), /* data:vbr-lo */
    UINT16_C(0x8C00), /* data:vbr-hi */
    UINT16_C(0xFFEE), /* data:sentinel-lo */
    UINT16_C(0xD0C0), /* data:sentinel-hi */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0202), /* stc-sr */
    UINT16_C(0x2E22), /* core:mov-l-store */
    UINT16_C(0x7E04), /* core:add-imm */
    UINT16_C(0x62D2), /* core:mov-l-load */
    UINT16_C(0x2E22), /* core:mov-l-store */
    UINT16_C(0x7E04), /* core:add-imm */
    UINT16_C(0x002B), /* rte */
    UINT16_C(0x0009) /* core:nop */
};

#define TFLAG_BUDGET 200U
#define TFLAG_SENTINEL_INDEX 4U
static const tracer_field suite_system_tflag_expected[] = {
    {"sr_t1", 0U, UINT32_C(0x400000F1)},        /* tflag-sr-t1 */
    {"sr_t_cleared", 1U, UINT32_C(0x400000F0)}, /* tflag-sr-t0: TST cleared T and no stale bit comes back */
    {"sr_after_rte_t1", 2U, UINT32_C(0x400000F1)}, /* tflag-sr-t1: RTE restores the T=1 saved in SSR */
    {"sr_after_rte_t0", 3U, UINT32_C(0x400000F0)}, /* tflag-sr-t0 */
    {"sentinel", 4U, UINT32_C(0xD0C0FFEE)},     /* tracer-sentinel */
    {"entry_sr_t1", 16U, UINT32_C(0x700000F1)}, /* tflag-entry-sr-t1: TRAPA keeps T=1 in the handler's SR */
    {"tra_2a", 17U, UINT32_C(0x000000A8)},      /* tflag-tra-2a */
    {"entry_sr_t0", 18U, UINT32_C(0x700000F0)}, /* tracer-handler-sr */
    {"tra_80", 19U, UINT32_C(0x00000200)},      /* tflag-tra-80: unsigned immediate, no sign extension */
    {"entry_sr_t0_2", 20U, UINT32_C(0x700000F0)}, /* tracer-handler-sr */
    {"tra_ff", 21U, UINT32_C(0x000003FC)}       /* tflag-tra-ff: eight immediate bits, not seven */
};
#define TFLAG_FIELD_COUNT (sizeof(suite_system_tflag_expected) / sizeof(suite_system_tflag_expected[0]))

static int test_tflag(void) {
    db_machine *machine = NULL;
    db_run_result last;
    db_snapshot state;
    char reason[96];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_system_tflag_words,
        sizeof(suite_system_tflag_words) / sizeof(suite_system_tflag_words[0]), SUITE_ENTRY));
    CHECK(db_run(machine, TFLAG_BUDGET, &last) == DB_OK);
    check_tracer(machine, &last, suite_system_tflag_expected, TFLAG_FIELD_COUNT,
                 TFLAG_SENTINEL_INDEX, reason, sizeof(reason));
    if (strcmp(reason, "pass") != 0) {
        (void)fprintf(stderr, "%s:%d: tflag reason=%s\n", __FILE__, __LINE__, reason);
        db_destroy(machine);
        return 1;
    }
    /* The last RTE returned T=0, and R0 is bank 0's 0x11 again. */
    CHECK(last.stop == DB_STOP_BUDGET && db_inspect(machine, &state) == DB_OK && state.t == 0U &&
          state.gpr[0] == UINT32_C(0x11));
    db_destroy(machine);
    return 0;
}

/* ---- Faults of the new .L and post-increment forms ---- */

/* Each row is {name, form word, R1 before, stop, fault address}. R1 is loaded from a literal, the
 * form runs once against it and must refuse with that stop and that non-zero fault address while
 * the pointer register, pc, state and RAM stay as they were (checked by stable_fault). The forms are
 * LDC.L @R1+,SR (0x4107), STC.L SR,@-R1 (0x4103), STC.L VBR,@-R1 (0x4123, VBR is 0 so a write that
 * needs another value is rejected) and MOV.L @R1+,R2 (0x6216). Addresses: 0x8C020002 is in RAM but
 * not 4-byte aligned; 0xA05F6C1C is inside the Maple window but is none of its four registers;
 * 0xA0700100 is inside the AICA register window but is none of its registers; 0xA0800002 is
 * unaligned sound RAM; 0xA05F6C18 is the Maple MDST register, which accepts only the value 1;
 * 0xA0700010 is AICA register word 4, which accepts only 0x1F. */
typedef struct fault_case {
    const char *name;
    uint16_t word;
    uint32_t pointer;
    db_stop stop;
    uint32_t fault;
} fault_case;
static const fault_case suite_system_fault_cases[] = {
    {"ldcl-sr-unaligned", UINT16_C(0x4107), UINT32_C(0x8C020002), DB_STOP_LOAD_FAULT, UINT32_C(0x8C020002)},
    {"stcl-sr-unaligned", UINT16_C(0x4103), UINT32_C(0x8C020006), DB_STOP_STORE_FAULT, UINT32_C(0x8C020002)},
    {"postinc-unaligned", UINT16_C(0x6216), UINT32_C(0x8C020002), DB_STOP_LOAD_FAULT, UINT32_C(0x8C020002)},
    {"postinc-maple-hole", UINT16_C(0x6216), UINT32_C(0xA05F6C1C), DB_STOP_MAPLE_FAULT, UINT32_C(0xA05F6C1C)},
    {"ldcl-maple-hole", UINT16_C(0x4107), UINT32_C(0xA05F6C1C), DB_STOP_MAPLE_FAULT, UINT32_C(0xA05F6C1C)},
    {"postinc-aica-hole", UINT16_C(0x6216), UINT32_C(0xA0700100), DB_STOP_AICA_FAULT, UINT32_C(0xA0700100)},
    {"ldcl-aica-hole", UINT16_C(0x4107), UINT32_C(0xA0700100), DB_STOP_AICA_FAULT, UINT32_C(0xA0700100)},
    {"postinc-aica-sound-unaligned", UINT16_C(0x6216), UINT32_C(0xA0800002), DB_STOP_AICA_FAULT, UINT32_C(0xA0800002)},
    {"stcl-maple-hole", UINT16_C(0x4123), UINT32_C(0xA05F6C20), DB_STOP_MAPLE_FAULT, UINT32_C(0xA05F6C1C)},
    {"stcl-aica-hole", UINT16_C(0x4123), UINT32_C(0xA0700104), DB_STOP_AICA_FAULT, UINT32_C(0xA0700100)},
    {"stcl-maple-mdst-rejected", UINT16_C(0x4123), UINT32_C(0xA05F6C1C), DB_STOP_MAPLE_FAULT, UINT32_C(0xA05F6C18)},
    {"stcl-aica-register-rejected", UINT16_C(0x4123), UINT32_C(0xA0700014), DB_STOP_AICA_FAULT, UINT32_C(0xA0700010)}
};

static int test_new_form_faults(void) {
    db_machine *machine = NULL;
    db_run_result prepared;
    db_snapshot before, after;
    uint16_t words[6];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t i = 0U; i < sizeof(suite_system_fault_cases) / sizeof(suite_system_fault_cases[0]); ++i) {
        const fault_case *row = &suite_system_fault_cases[i];
        words[0] = UINT16_C(0xD101); /* core:mov-l-pcrel: R1 = the literal at word 4 */
        words[1] = row->word;
        words[2] = UINT16_C(0x0009); /* core:nop */
        words[3] = UINT16_C(0x0000); /* data:pad */
        words[4] = (uint16_t)(row->pointer & UINT32_C(0xFFFF));
        words[5] = (uint16_t)(row->pointer >> 16U);
        CHECK(load_words(machine, words, 6U, SUITE_ENTRY));
        CHECK(db_run(machine, 1U, &prepared) == DB_OK && prepared.retired == 1U);
        CHECK(db_inspect(machine, &before) == DB_OK && before.gpr[1] == row->pointer && before.gpr[2] == 0U);
        if (stable_fault(machine, row->stop, row->word, row->fault, SUITE_ENTRY, SUITE_DIGEST_SIZE) != 0) {
            (void)fprintf(stderr, "%s:%d: fault case %s\n", __FILE__, __LINE__, row->name);
            db_destroy(machine);
            return 1;
        }
        /* The pointer register is not post-incremented or predecremented by a refused access. */
        CHECK(db_inspect(machine, &after) == DB_OK && after.gpr[1] == row->pointer && after.gpr[2] == 0U);
    }
    db_destroy(machine);
    return 0;
}

/* ---- Legal system forms in a delay slot ---- */

/* In privileged mode only TRAPA, RTE, LDC Rm,SR and LDC.L @Rm+,SR are illegal in a delay slot among
 * the system forms (manual 5.6.3(10); the privileged-instruction source applies in user mode).
 * Every other form must retire in the slot of BRA, JMP and RTE and the branch must still complete.
 * Setup (six instructions): R8 = branch target 0x8C010040 (also SPC), R9 = SSR 0x400000F0, R10 ->
 * the operand word 0x8C010024 (the word before it, 0x8C010020, is the STC.L target), R11 =
 * 0x12345678. Words 6 and 7 are the branch and the slot, patched by the test. The target holds
 * STC VBR,R3; STC SSR,R4; STC SPC,R5 to read the system registers back. */
static const uint16_t suite_system_slot_legal_words[] = {
    UINT16_C(0xD803), /* core:mov-l-pcrel */
    UINT16_C(0xD904), /* core:mov-l-pcrel */
    UINT16_C(0x493E), /* ldc-ssr */
    UINT16_C(0x484E), /* ldc-spc */
    UINT16_C(0xDA03), /* core:mov-l-pcrel */
    UINT16_C(0xDB04), /* core:mov-l-pcrel */
    UINT16_C(0x0009), /* core:nop */
    UINT16_C(0x0009), /* core:nop */
    UINT16_C(0x0040), /* data:target-lo */
    UINT16_C(0x8C01), /* data:target-hi */
    UINT16_C(0x00F0), /* data:ssr-value-lo */
    UINT16_C(0x4000), /* data:ssr-value-hi */
    UINT16_C(0x0024), /* data:pointer-lo */
    UINT16_C(0x8C01), /* data:pointer-hi */
    UINT16_C(0x5678), /* data:value-lo */
    UINT16_C(0x1234), /* data:value-hi */
    UINT16_C(0x0000), /* data:scratch-lo */
    UINT16_C(0x0000), /* data:scratch-hi */
    UINT16_C(0x5678), /* data:operand-lo */
    UINT16_C(0x1234), /* data:operand-hi */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0000), /* data:gap */
    UINT16_C(0x0322), /* stc-vbr */
    UINT16_C(0x0432), /* stc-ssr */
    UINT16_C(0x0542), /* stc-spc */
    UINT16_C(0x0009) /* core:nop */
};

static const uint16_t suite_system_slot_legal_branch_words[] = {
    UINT16_C(0xA018), /* core:bra, displacement 24 reaches word 32 */
    UINT16_C(0x482B), /* core:jmp @R8 */
    UINT16_C(0x002B)  /* rte */
};

#define SLOT_LEGAL_BRANCH_INDEX 6U
#define SLOT_LEGAL_SLOT_INDEX 7U
#define SLOT_LEGAL_TARGET UINT32_C(0x8C010040)
#define SLOT_LEGAL_SCRATCH UINT32_C(0x8C010020)

/* Row: {name, slot word, then VBR, SSR, SPC read back at the target, R10, R11, R12 and the word at
 * 0x8C010020}. Before the slot VBR is 0, SSR 0x400000F0, SPC 0x8C010040, R10 0x8C010024, R11
 * 0x12345678, R12 0 and SGR 0. LDC and LDC.L into SSR store the source word unchanged
 * (SSR=R[m], SSR=Read_Long(R[m]); SH-4 Software Manual section 9.50): 0x12345678. A load post-increments R10 by 4, STC.L predecrements it by 4. */
typedef struct slot_legal_case {
    const char *name;
    uint16_t word;
    uint32_t vbr, ssr, spc, r10, r11, r12, scratch;
} slot_legal_case;
static const slot_legal_case suite_system_slot_legal_cases[] = {
    {"ldc-vbr", UINT16_C(0x4B2E), UINT32_C(0x12345678), UINT32_C(0x400000F0), UINT32_C(0x8C010040),
     UINT32_C(0x8C010024), UINT32_C(0x12345678), UINT32_C(0), UINT32_C(0)},
    {"ldc-ssr", UINT16_C(0x4B3E), UINT32_C(0), UINT32_C(0x12345678), UINT32_C(0x8C010040),
     UINT32_C(0x8C010024), UINT32_C(0x12345678), UINT32_C(0), UINT32_C(0)},
    {"ldc-spc", UINT16_C(0x4B4E), UINT32_C(0), UINT32_C(0x400000F0), UINT32_C(0x12345678),
     UINT32_C(0x8C010024), UINT32_C(0x12345678), UINT32_C(0), UINT32_C(0)},
    {"ldc-l-vbr", UINT16_C(0x4A27), UINT32_C(0x12345678), UINT32_C(0x400000F0), UINT32_C(0x8C010040),
     UINT32_C(0x8C010028), UINT32_C(0x12345678), UINT32_C(0), UINT32_C(0)},
    {"ldc-l-ssr", UINT16_C(0x4A37), UINT32_C(0), UINT32_C(0x12345678), UINT32_C(0x8C010040),
     UINT32_C(0x8C010028), UINT32_C(0x12345678), UINT32_C(0), UINT32_C(0)},
    {"ldc-l-spc", UINT16_C(0x4A47), UINT32_C(0), UINT32_C(0x400000F0), UINT32_C(0x12345678),
     UINT32_C(0x8C010028), UINT32_C(0x12345678), UINT32_C(0), UINT32_C(0)},
    {"stc-l-sr", UINT16_C(0x4A03), UINT32_C(0), UINT32_C(0x400000F0), UINT32_C(0x8C010040),
     UINT32_C(0x8C010020), UINT32_C(0x12345678), UINT32_C(0), UINT32_C(0x400000F0)},
    {"stc-sgr", UINT16_C(0x0B3A), UINT32_C(0), UINT32_C(0x400000F0), UINT32_C(0x8C010040),
     UINT32_C(0x8C010024), UINT32_C(0), UINT32_C(0), UINT32_C(0)},
    {"mov-l-postinc", UINT16_C(0x6CA6), UINT32_C(0), UINT32_C(0x400000F0), UINT32_C(0x8C010040),
     UINT32_C(0x8C010028), UINT32_C(0x12345678), UINT32_C(0x12345678), UINT32_C(0)},
    {"stc-sr", UINT16_C(0x0C02), UINT32_C(0), UINT32_C(0x400000F0), UINT32_C(0x8C010040),
     UINT32_C(0x8C010024), UINT32_C(0x12345678), UINT32_C(0x400000F0), UINT32_C(0)}
};
#define SLOT_LEGAL_CASE_COUNT (sizeof(suite_system_slot_legal_cases) / sizeof(suite_system_slot_legal_cases[0]))
#define SLOT_LEGAL_BRANCH_COUNT (sizeof(suite_system_slot_legal_branch_words) / sizeof(suite_system_slot_legal_branch_words[0]))

static int test_slot_legal(void) {
    uint16_t words[sizeof(suite_system_slot_legal_words) / sizeof(suite_system_slot_legal_words[0])];
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot state;
    uint32_t scratch = 0U;
    CHECK(SLOT_LEGAL_CASE_COUNT == 10U && SLOT_LEGAL_BRANCH_COUNT == 3U);
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t b = 0U; b < SLOT_LEGAL_BRANCH_COUNT; ++b) {
        for (size_t s = 0U; s < SLOT_LEGAL_CASE_COUNT; ++s) {
            const slot_legal_case *row = &suite_system_slot_legal_cases[s];
            memcpy(words, suite_system_slot_legal_words, sizeof(words));
            words[SLOT_LEGAL_BRANCH_INDEX] = suite_system_slot_legal_branch_words[b];
            words[SLOT_LEGAL_SLOT_INDEX] = row->word;
            CHECK(load_words(machine, words, sizeof(words) / sizeof(words[0]), SUITE_ENTRY));
            /* Six setup instructions, the branch and its slot: the slot retires and the branch completes. */
            CHECK(db_run(machine, 8U, &result) == DB_OK);
            CHECK(db_run(machine, 0U, &result) == DB_OK);
            CHECK(db_inspect(machine, &state) == DB_OK);
            if (state.retired != 8U || state.pc != SLOT_LEGAL_TARGET || state.pending_branch != 0U) {
                (void)fprintf(stderr, "%s:%d: slot case %s branch %zu: retired=%u pc=0x%08X pending=%u\n",
                              __FILE__, __LINE__, row->name, b, (unsigned)state.retired, (unsigned)state.pc,
                              (unsigned)state.pending_branch);
                db_destroy(machine);
                return 1;
            }
            CHECK(db_run(machine, 3U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 3U);
            CHECK(db_inspect(machine, &state) == DB_OK && read_u32(machine, SLOT_LEGAL_SCRATCH, &scratch));
            if (state.gpr[3] != row->vbr || state.gpr[4] != row->ssr || state.gpr[5] != row->spc ||
                state.gpr[10] != row->r10 || state.gpr[11] != row->r11 || state.gpr[12] != row->r12 ||
                scratch != row->scratch) {
                (void)fprintf(stderr, "%s:%d: slot case %s branch %zu: vbr=0x%08X ssr=0x%08X spc=0x%08X "
                              "r10=0x%08X r11=0x%08X r12=0x%08X scratch=0x%08X\n", __FILE__, __LINE__,
                              row->name, b, (unsigned)state.gpr[3], (unsigned)state.gpr[4],
                              (unsigned)state.gpr[5], (unsigned)state.gpr[10], (unsigned)state.gpr[11],
                              (unsigned)state.gpr[12], (unsigned)scratch);
                db_destroy(machine);
                return 1;
            }
        }
    }
    db_destroy(machine);
    return 0;
}

/* The bank-preservation and T-bit guests join the split sweep: bank exchanges and T handling must not
 * depend on where a run is split. Events: bankkeep 1 TRAPA and 1 RTE, tflag 3 and 3. */
static int test_split_sweep_state_guests(void) {
    CHECK(sweep_guest(suite_system_bankkeep_words,
        sizeof(suite_system_bankkeep_words) / sizeof(suite_system_bankkeep_words[0]), BANKKEEP_BUDGET, 1U, 1U) == 0);
    CHECK(sweep_guest(suite_system_tflag_words,
        sizeof(suite_system_tflag_words) / sizeof(suite_system_tflag_words[0]), TFLAG_BUDGET, 3U, 3U) == 0);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "--group") == 0 && strcmp(argv[2], "p4-neighbours") == 0)
        return run_p4_matrix(1);
    if (argc != 1) return 64;
    if (test_tracer() != 0) return 1;
    if (test_p4_roundtrip() != 0) return 1;
    if (test_diagnostic_and_observer_refusals() != 0) return 1;
    if (test_slot_rule() != 0) return 1;
    if (test_neighbours_and_exclusions() != 0) return 1;
    if (test_existing_refusals() != 0) return 1;
    if (test_forms() != 0) return 1;
    if (test_bankkeep() != 0) return 1;
    if (test_tflag() != 0) return 1;
    if (test_new_form_faults() != 0) return 1;
    if (test_slot_legal() != 0) return 1;
    if (test_breadth_faults_and_p4_long() != 0) return 1;
    if (test_slot_matrix() != 0) return 1;
    if (test_entry_rules() != 0) return 1;
    if (test_rte_slot_fault() != 0) return 1;
    if (run_p4_matrix(0) != 0) return 1;
    if (test_split_sweep() != 0) return 1;
    if (test_split_sweep_state_guests() != 0) return 1;
    if (test_reset_and_load_replay() != 0) return 1;
    if (test_two_instance_isolation() != 0) return 1;
    if (test_controls() != 0) return 1;
    (void)puts("PASS: system_state tracer, breadth forms, slot and entry rules, P4 matrix, split sweep, replay, isolation and controls");
    return 0;
}
