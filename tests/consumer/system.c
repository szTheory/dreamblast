/* Installed-SDK tracer consumer: the same hand-assembled TRAPA/RTE guest and checker as
 * tests/test_system_state.c, built against the installed or relocated public package only.
 * The consumer tree is copied alone, so the words below are an exact copy of the suite's
 * case_system_tracer_words (a later provenance suite asserts the copies are identical).
 * Modes: positive, wrong-vector, wrong-literal, missing-output. Each prints one line. */
#include <dreamblast/dreamblast.h>

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CONSUMER_ENTRY UINT32_C(0x8C010000)
#define CONSUMER_MAILBOX UINT32_C(0x8C020000)
#define CONSUMER_SENTINEL UINT32_C(0xD0C0FFEE)
#define MAILBOX_WORDS 48U
#define TRACER_VBR_LOW_INDEX 26U
#define TRACER_VBR_HIGH_INDEX 27U
#define TRACER_BUDGET 200U
#define SHORT_BUDGET 30U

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

typedef struct tracer_field {
    const char *name;
    unsigned index;
    uint32_t value;
} tracer_field;

static const tracer_field consumer_system_tracer_expected[] = {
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
    {"handler_r0_2", 33U, UINT32_C(0x00000000)},
    {"handler_sr_2", 34U, UINT32_C(0x700000F0)},
    {"spc_2", 35U, UINT32_C(0x8C010028)},       /* tracer-spc-2: TRAPA address 0x8C010026 + 2 */
    {"ssr_2", 36U, UINT32_C(0x400000F0)},
    {"sgr_2", 37U, UINT32_C(0x8CFFFFF4)},       /* tracer-sgr-2: R15 after ADD #-8 */
    {"tra_2", 38U, UINT32_C(0x000000A8)},       /* tracer-tra-2: 0x2A << 2 */
    {"expevt_2", 39U, UINT32_C(0x00000160)},
    {"intevt_2", 40U, UINT32_C(0x00000000)}
};
#define TRACER_FIELD_COUNT (sizeof(consumer_system_tracer_expected) / sizeof(consumer_system_tracer_expected[0]))

#define FORMS_BUDGET 200U
#define FORMS_SENTINEL_INDEX 32U

/* Breadth guest: exact copy of case_system_forms_words in tests/test_system_state.c. */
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

static const tracer_field consumer_system_forms_expected[] = {
    {"sr_initial", 0U, UINT32_C(0x400000F0)}, /* forms-sr-initial (initial-sr) */
    {"vbr_initial", 1U, UINT32_C(0x00000000)}, /* forms-vbr-initial (initial-vbr) */
    {"ssr_initial", 2U, UINT32_C(0x00000000)}, /* forms-ssr-initial (initial-ssr) */
    {"spc_initial", 3U, UINT32_C(0x00000000)}, /* forms-spc-initial (initial-spc) */
    {"sgr_initial", 4U, UINT32_C(0x00000000)}, /* forms-sgr-initial (initial-sgr) */
    {"sr_roundtrip", 5U, UINT32_C(0x400003F1)}, /* STC SR 0x400000F0 + 0x301, LDC SR, STC SR (T=1) */
    {"sr_all_ones", 6U, UINT32_C(0x700083F3)}, /* LDC SR of 0xFFFFFFFF reads back the SR mask (sr-mask) */
    {"bank1_r0", 7U, UINT32_C(0x00000000)}, /* RB=1 exposes the zeroed bank (initial-inactive-bank) */
    {"bank0_r0", 8U, UINT32_C(0x00000011)}, /* RB=0 restores bank 0 */
    {"bank1_r1", 9U, UINT32_C(0x00000000)}, /* LDC.L SR with RB=1: bank 1 R1 untouched (ldc-l-increment-order) */
    {"bank1_r0_kept", 10U, UINT32_C(0x00000022)}, /* bank 1 R0 persisted across the flip */
    {"bank0_r1_postinc", 11U, UINT32_C(0x8C0100D8)}, /* LDC.L @R1+,SR increments R1 in the pre-swap bank */
    {"ldcl_sr", 12U, UINT32_C(0x400002A1)}, /* table SR */
    {"ldcl_ssr", 13U, UINT32_C(0xFFFFFFFF)}, /* ssr-load-stored-unmasked */
    {"ldcl_spc", 14U, UINT32_C(0xDEADBEEF)}, /* SPC as written */
    {"ldcl_vbr", 15U, UINT32_C(0x8C010000)}, /* table VBR */
    {"ldcl_ptr", 16U, UINT32_C(0x8C0100D4)}, /* R10 after four post-increments */
    {"ldc_ssr", 17U, UINT32_C(0xFFFFFFFF)}, /* LDC R8,SSR with 0xFFFFFFFF, stored unmasked */
    {"ldc_spc", 18U, UINT32_C(0xFFFFFFFF)}, /* LDC R8,SPC with 0xFFFFFFFF */
    {"stcl_ptr", 19U, UINT32_C(0x8C03002C)}, /* R11 after five predecrement stores */
    {"stcl_sgr", 20U, UINT32_C(0x00000000)}, /* STC.L SGR before any exception (initial-sgr) */
    {"stcl_vbr", 21U, UINT32_C(0x8C010000)}, /* STC.L VBR */
    {"stcl_spc", 22U, UINT32_C(0xFFFFFFFF)}, /* STC.L SPC */
    {"stcl_ssr", 23U, UINT32_C(0xFFFFFFFF)}, /* STC.L SSR */
    {"stcl_sr", 24U, UINT32_C(0x400002A1)}, /* STC.L SR */
    {"postinc_ptr", 25U, UINT32_C(0x8C030040)}, /* R11 after five post-increment loads */
    {"postinc_same", 26U, UINT32_C(0x400002A1)}, /* MOV.L @R13+,R13: loaded value, no increment (mov-l-postinc-m-eq-n) */
    {"handler_sgr", 27U, UINT32_C(0x8CFFFFFC)}, /* STC.L SGR in the handler stores R15 at TRAPA */
    {"handler_ptr", 28U, UINT32_C(0x8C030040)}, /* R11 after STC.L then MOV.L @R11+ */
    {"handler_ssr", 29U, UINT32_C(0x400002A1)}, /* SSR = SR at TRAPA */
    {"handler_spc", 30U, UINT32_C(0x8C010098)}, /* SPC = TRAPA address + 2 */
    {"sr_after_rte", 31U, UINT32_C(0x400002A1)}, /* SR restored by RTE */
    {"sentinel", 32U, UINT32_C(0xD0C0FFEE)}, /* completion sentinel */
};
#define FORMS_FIELD_COUNT (sizeof(consumer_system_forms_expected) / sizeof(consumer_system_forms_expected[0]))

static const char *const stop_names[] = {
    "DB_STOP_BUDGET", "DB_STOP_UNSUPPORTED_OPCODE", "DB_STOP_FETCH_FAULT", "DB_STOP_STORE_FAULT",
    "DB_STOP_LOAD_FAULT", "DB_STOP_ILLEGAL_SLOT", "DB_STOP_MAPLE_FAULT", "DB_STOP_AICA_FAULT"
};

/* Exactly one reason: pass, missing-output, stop:NAME pc=0x... opcode=0x..., or
 * mismatch:FIELD observed=0x.... Built only from what was observed. */
static void check_tracer(const db_machine *machine, const db_run_result *last,
                         const tracer_field *expected, size_t count, unsigned sentinel_index,
                         char *reason, size_t capacity) {
    uint8_t bytes[MAILBOX_WORDS * 4U];
    uint32_t words[MAILBOX_WORDS];
    if (db_read_memory(machine, CONSUMER_MAILBOX, bytes, sizeof(bytes)) != DB_OK) {
        (void)snprintf(reason, capacity, "mailbox-unreadable");
        return;
    }
    for (size_t i = 0U; i < MAILBOX_WORDS; ++i)
        words[i] = (uint32_t)bytes[i * 4U] | ((uint32_t)bytes[i * 4U + 1U] << 8U) |
            ((uint32_t)bytes[i * 4U + 2U] << 16U) | ((uint32_t)bytes[i * 4U + 3U] << 24U);
    if (words[sentinel_index] != CONSUMER_SENTINEL) {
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

/* Breadth guest through the same public SDK: LDC/LDC.L/STC/STC.L forms, SGR via STC.L,
 * MOV.L @Rm+,Rn, the SR round trip, the RB bank flip and a TRAPA handler. */
static int run_forms(void) {
    uint8_t bytes[sizeof(case_system_forms_words)];
    db_machine *machine = NULL;
    db_run_result last;
    db_snapshot state;
    char reason[96];
    for (size_t i = 0U; i < sizeof(case_system_forms_words) / sizeof(case_system_forms_words[0]); ++i) {
        bytes[i * 2U] = (uint8_t)(case_system_forms_words[i] & UINT16_C(0x00FF));
        bytes[i * 2U + 1U] = (uint8_t)(case_system_forms_words[i] >> 8U);
    }
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL) return 74;
    if (db_load(machine, bytes, sizeof(bytes), CONSUMER_ENTRY, CONSUMER_ENTRY) != DB_OK ||
        db_run(machine, FORMS_BUDGET, &last) != DB_OK || db_inspect(machine, &state) != DB_OK) {
        db_destroy(machine);
        return 74;
    }
    check_tracer(machine, &last, consumer_system_forms_expected, FORMS_FIELD_COUNT, FORMS_SENTINEL_INDEX,
                 reason, sizeof(reason));
    db_destroy(machine);
    if (strcmp(reason, "pass") == 0 && last.stop == DB_STOP_BUDGET && state.t == 1U) {
        (void)puts("PASS: system_forms LDC/LDC.L/STC/STC.L, SGR, MOV.L @Rm+,Rn, SR round trip and bank flip observed through the public API");
        return 0;
    }
    (void)printf("FAIL: system_forms %s\n", reason);
    return 1;
}

int main(int argc, char **argv) {
    uint16_t words[sizeof(case_system_tracer_words) / sizeof(case_system_tracer_words[0])];
    uint8_t bytes[sizeof(case_system_tracer_words)];
    tracer_field expected[TRACER_FIELD_COUNT];
    db_profile profile;
    db_machine *machine = NULL;
    db_run_result last;
    char reason[96];
    uint32_t budget = TRACER_BUDGET;
    int positive = 0;
    if (strcmp(db_build_identity(), EXPECTED_BUILD_ID) != 0) {
        (void)fprintf(stderr, "Dreamblast runtime identity mismatch\n");
        return 73;
    }
    if (argc != 2) return 64;
    memcpy(words, case_system_tracer_words, sizeof(words));
    memcpy(expected, consumer_system_tracer_expected, sizeof(expected));
    if (strcmp(argv[1], "positive") == 0) {
        positive = 1;
    } else if (strcmp(argv[1], "wrong-vector") == 0) {
        words[TRACER_VBR_LOW_INDEX] = UINT16_C(0xFD00); /* data:vbr-lo: VBR 0x8C00FD00 */
        words[TRACER_VBR_HIGH_INDEX] = UINT16_C(0x8C00); /* data:vbr-hi */
    } else if (strcmp(argv[1], "wrong-literal") == 0) {
        for (size_t i = 0U; i < TRACER_FIELD_COUNT; ++i)
            if (strcmp(expected[i].name, "tra") == 0) expected[i].value = UINT32_C(0x00000055);
    } else if (strcmp(argv[1], "missing-output") == 0) {
        budget = SHORT_BUDGET;
    } else {
        return 64;
    }
    if (db_get_profile(DB_SCENE_PROFILE_ID, &profile) != DB_OK || strcmp(profile.id, DB_SCENE_PROFILE_ID) != 0) {
        (void)fprintf(stderr, "scene profile unavailable\n");
        return 74;
    }
    for (size_t i = 0U; i < sizeof(words) / sizeof(words[0]); ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0x00FF));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL) return 74;
    if (db_load(machine, bytes, sizeof(bytes), CONSUMER_ENTRY, CONSUMER_ENTRY) != DB_OK ||
        db_run(machine, budget, &last) != DB_OK) {
        db_destroy(machine);
        return 74;
    }
    check_tracer(machine, &last, expected, TRACER_FIELD_COUNT, 6U, reason, sizeof(reason));
    db_destroy(machine);
    if (positive != 0 && strcmp(reason, "pass") == 0) {
        (void)puts("PASS: system_tracer TRAPA entry at VBR+0x100 and RTE return observed through the public API");
        return run_forms();
    }
    (void)printf("FAIL: system_tracer %s\n", reason);
    return 1;
}
