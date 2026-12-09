/* Holly suite: the video profile, the declared progressive display schedule and the level-6 vblank
 * interrupt, observed only through the public API. Guest words are hand-assembled from the SH7750 Hardware
 * Manual (R01UH0456EJ0702 Rev. 7.02) encoding tables and the forms the scene profile already decodes, never
 * from assembler or compiler output. Expected values are constants typed from the Holly literal table
 * (tests/fixtures/sh4/holly_literals.json, row names in the comments) or derived by hand from the declared
 * schedule model, never read from a Core header. Observations come from guest stores into RAM and from the
 * retired-instruction counts of the run results; the host cannot read any Holly register.
 *
 * The time model under test is declared and synthetic, not a hardware timing claim: a frame spans several
 * run calls, one retired instruction is one iclk and the pixel clock is 27 MHz against a 200 MHz iclk. Groups
 * are selected with --group NAME and each prints "GROUP NAME pass checks=N" with its counted passing checks;
 * with no argument every group runs in order and the final PASS line is printed only when every group
 * passed. The masked twin patches one named data halfword, never an instruction word. */
#include "dreamblast/dreamblast.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *current_group = "none";
static const char *current_row = "";
static unsigned checks;

/* Every CHECK that passes is counted; a failure names the group and the case under test first (case=none in a group
 * without cases), so the first stderr line says which group and case saw it. */
#define CHECK(condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "FAIL group=%s case=%s %s:%d: %s\n", current_group, current_row[0] != '\0' ? current_row : "none", __FILE__, __LINE__, #condition); \
        return 1; \
    } \
    ++checks; \
} while (0)

/* As CHECK, with a diagnostic printed after the FAIL line, so the first line of stderr stays the failure the lane judges. */
#define CHECK_NOTE(condition, note) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "FAIL group=%s case=%s %s:%d: %s\n", current_group, current_row[0] != '\0' ? current_row : "none", __FILE__, __LINE__, #condition); \
        note; \
        return 1; \
    } \
    ++checks; \
} while (0)

/* The video profile id is private to the library, so the suite passes it as a literal string. */
#define SUITE_VIDEO_PROFILE "dreamcast-direct-load-video"
#define SUITE_ENTRY UINT32_C(0x8C010000) /* derived: the profile entry, where the image is loaded and execution starts */
#define SUITE_MAILBOX UINT32_C(0x8C020000) /* derived: guest layout choice, 0x10000 above the entry and clear of the image */
#define SUITE_CALL_BUDGET 1000000U
#define SUITE_CALLS 9U
#define SUITE_ISTNRM UINT32_C(0xA05F6900) /* addr-istnrm */
#define SUITE_SPG_STATUS UINT32_C(0xA05F810C) /* addr-spg-status */
#define SUITE_INTEVT_LEVEL6 UINT32_C(0x00000320) /* irl-iml6-level6-intevt-320 */
#define SUITE_IML_PATCH_INDEX 40U /* the low halfword of the IML6 NRM data value in the literal pool */
#define SUITE_HANDLER_WORD 512U /* VBR 0x8C00FE00 plus 0x600 is 0x8C010400, word 512 of the image */
#define SUITE_FB_R_CTRL_CLOCK UINT32_C(0x00800005) /* guest-fb-r-ctrl-store */
#define SUITE_IMAGE_WORDS 560U /* 1120 bytes: the main array, a zero gap and the handler array at word 512 (the longest handler is 42 words) */
#define SUITE_PROLOGUE_RETIRED UINT64_C(4) /* derived: the clock prologue is two long loads, a long store and a nop, four instructions */
#define SUITE_PROLOGUE_BYTES UINT32_C(8) /* derived: four instructions of two bytes each */
#define SUITE_PROLOGUE_WORDS 4U /* the prologue occupies words 0 to 3 of a clocked image, the guest starts at word 4 */
#define SUITE_CLOCK_LITERAL_WORD 504U /* the two prologue longs sit at words 504 to 507, above the longest guest plus the prologue and below the handler at word 512 */

/* Layout: main program words 0-20, literal pool at words 22-45, handler at word 512, handler pool at word 528.
 * Main: R8 = VBR then LDC; one store of 0x00800005 to FB_R_CTRL (guest-fb-r-ctrl-store, the display word with the clock bit
 * set that the realistic guests write, bit 23 set before the SPG_LOAD store); IML6 NRM = 8 (guest-iml6-bit3); ISTNRM = 0x18 (guest-ist-clear-both); SPG_VBLANK_INT =
 * pair A (guest-vint-pair-a); SPG_LOAD last (guest-load-vga), which starts the SPG; LDC SR with MD set and IMASK 0;
 * then BRA to itself. Every constant is a PC-relative literal, so the masked twin patches only the data halfword.
 * Handler (bank 1 registers, own constants): add one to the RAM counter at mailbox word 0; on the first entry only,
 * store INTEVT to mailbox word 1; write 8 to ISTNRM (guest-ist-clear-bit3); RTE with a NOP slot. */
static const uint16_t suite_main_words[] = {
    UINT16_C(0xD80A), /* core:mov-l-pcrel | mov.l .+44,r8 */ /* VBR value */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */
    UINT16_C(0xD90A), /* core:mov-l-pcrel | mov.l .+44,r9 */ /* FB_R_CTRL address */
    UINT16_C(0xD114), /* core:mov-l-pcrel | mov.l .+82,r1 */ /* value 0x00800005 */
    UINT16_C(0x2912), /* core:mov-l-store | mov.l r1,@r9 */ /* the one display control store */
    UINT16_C(0xDA0A), /* core:mov-l-pcrel | mov.l .+42,r10 */ /* IML6 NRM address */
    UINT16_C(0xD110), /* core:mov-l-pcrel | mov.l .+68,r1 */ /* IML6 NRM value, the patched datum */
    UINT16_C(0x2A12), /* core:mov-l-store | mov.l r1,@r10 */
    UINT16_C(0xDB09), /* core:mov-l-pcrel | mov.l .+40,r11 */ /* ISTNRM address */
    UINT16_C(0xD210), /* core:mov-l-pcrel | mov.l .+66,r2 */ /* value 0x18 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDC09), /* core:mov-l-pcrel | mov.l .+38,r12 */ /* SPG_VBLANK_INT address */
    UINT16_C(0xD309), /* core:mov-l-pcrel | mov.l .+40,r3 */ /* pair A value */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */
    UINT16_C(0xDD09), /* core:mov-l-pcrel | mov.l .+40,r13 */ /* SPG_LOAD address */
    UINT16_C(0xD40A), /* core:mov-l-pcrel | mov.l .+42,r4 */ /* VGA load value */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store, the 17th instruction */
    UINT16_C(0xD50A), /* core:mov-l-pcrel | mov.l .+42,r5 */ /* SR value */
    UINT16_C(0x450E), /* ldc-sr | ldc r5,sr */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0xFE00), /* data:vbr-lo | .word 0xFE00 */
    UINT16_C(0x8C00), /* data:vbr-hi | .word 0x8C00 */
    UINT16_C(0x8044), /* data:fb-r-ctrl-lo | .word 0x8044 */
    UINT16_C(0xA05F), /* data:fb-r-ctrl-hi | .word 0xA05F */
    UINT16_C(0x6930), /* data:iml6-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:iml6-address-hi | .word 0xA05F */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */ /* in 260 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */ /* out 21 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */ /* hcount 857 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */ /* vcount 524 */
    UINT16_C(0x0000), /* data:sr-md1-lo | .word 0x0000 */
    UINT16_C(0x4000), /* data:sr-md1-hi | .word 0x4000 */ /* MD 1, RB 0, BL 0, IMASK 0 */
    UINT16_C(0x0008), /* data:iml6-value-lo | .word 0x0008 */ /* the patched halfword, word 40 */
    UINT16_C(0x0000), /* data:iml6-value-hi | .word 0x0000 */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x0005), /* data:fb-r-ctrl-value-lo | .word 0x0005 */
    UINT16_C(0x0080)  /* data:fb-r-ctrl-value-hi | .word 0x0080 */ /* bit 23 set, guest-fb-r-ctrl-store */
};

/* Clock prologue of every guest that starts the SPG and does not store the display control word itself. The loader puts these
 * four words at the entry, the guest from word 4 and the two longs below at word 504, so no instruction word and no
 * PC-relative displacement of any guest changes (the guest moves by 8 bytes, a multiple of the 4-byte alignment the
 * displacements are computed in). Displacements, target = (PC & ~3) + 4 + 4 x disp: word 0 at byte 0 loads the long at byte
 * 1008 (word 504), (0 + 4 + 4 x 251 = 1008), disp 251 = 0xFB; word 1 at byte 2 loads the long at byte 1012 (word 506),
 * ((2 & ~3) + 4 + 4 x 252 = 1012), disp 252 = 0xFC. The prologue writes r0 (the display control address) and r1 (the value);
 * every clocked guest writes both registers before it reads them. */
static const uint16_t suite_clock_prologue_words[] = {
    UINT16_C(0xD0FB), /* core:mov-l-pcrel | mov.l .+1008,r0 */
    UINT16_C(0xD1FC), /* core:mov-l-pcrel | mov.l .+1010,r1 */
    UINT16_C(0x2012), /* core:mov-l-store | mov.l r1,@r0 */
    UINT16_C(0x0009)  /* core:nop | nop */
};

/* The two longs of the prologue: the display control address and the value with bit 23 set. */
static const uint16_t suite_clock_literal_words[] = {
    UINT16_C(0x8044), /* data:fb-r-ctrl-address-lo | .word 0x8044 */
    UINT16_C(0xA05F), /* data:fb-r-ctrl-address-hi | .word 0xA05F */
    UINT16_C(0x0005), /* data:fb-r-ctrl-value-lo | .word 0x0005 */
    UINT16_C(0x0080)  /* data:fb-r-ctrl-value-hi | .word 0x0080 */ /* bit 23 set, guest-fb-r-ctrl-store */
};

static const uint16_t suite_handler_words[] = {
    UINT16_C(0xD007), /* core:mov-l-pcrel | mov.l .+32,r0 */ /* mailbox address */
    UINT16_C(0x6102), /* core:mov-l-load | mov.l @r0,r1 */ /* the counter before this entry */
    UINT16_C(0x2118), /* core:tst-reg | tst r1,r1 */ /* T set on the first entry only */
    UINT16_C(0x7101), /* core:add-imm | add #1,r1 */
    UINT16_C(0x2012), /* core:mov-l-store | mov.l r1,@r0 */ /* the counter */
    UINT16_C(0x8B02), /* core:bf | bf .+8 */ /* skips the three INTEVT words after the first entry */
    UINT16_C(0xD305), /* core:mov-l-pcrel | mov.l .+24,r3 */ /* INTEVT address */
    UINT16_C(0x6432), /* core:mov-l-load | mov.l @r3,r4 */
    UINT16_C(0x1041), /* core:mov-l-disp-store | mov.l r4,@(4,r0) */ /* mailbox word 1 */
    UINT16_C(0xD505), /* core:mov-l-pcrel | mov.l .+22,r5 */ /* ISTNRM address */
    UINT16_C(0xD605), /* core:mov-l-pcrel | mov.l .+24,r6 */ /* value 8 */
    UINT16_C(0x2562), /* core:mov-l-store | mov.l r6,@r5 */ /* acknowledge bit 3 */
    UINT16_C(0x002B), /* core:rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x0028), /* data:intevt-address-lo | .word 0x0028 */
    UINT16_C(0xFF00), /* data:intevt-address-hi | .word 0xFF00 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:ist-clear-bit3-lo | .word 0x0008 */
    UINT16_C(0x0000)  /* data:ist-clear-bit3-hi | .word 0x0000 */
};

/* Counter after each call, hand-derived. The SPG_LOAD store is the 17th instruction, so 16 are retired when it
 * executes and the anchor is 17 (anchor-load-store-plus-one). Pair A in-line events (event-time-ceiling-integer):
 * 260 lines is 223,080 pixels, times 200 is 44,616,000, divided by 27 is 1,652,444.4, so 1,652,445; the next
 * frame adds 450,450 pixels (frame-period-declared): 673,530 pixels, 134,706,000 / 27 = 4,989,111.1, so 4,989,112;
 * the third: 1,123,980 pixels, 224,796,000 / 27 = 8,325,777.8, so 8,325,778. Absolute event times are then
 * 1,652,462, 4,989,129 and 8,325,795. The handler retires its counter store about 4 instructions after the entry. */
typedef struct expected_count {
    unsigned call; /* 1-based call number, the run ends at call * 1,000,000 retired */
    uint32_t count;
} expected_count;

static const expected_count counting_rows[SUITE_CALLS] = {
    {1U, 0U}, /* derived: call 1 ends at 1,000,000, 652,462 before the first event at 1,652,462 */
    {2U, 1U}, /* derived: call 2 ends at 2,000,000, 347,534 after the first handler counted at about 1,652,466 */
    {3U, 1U}, /* derived: call 3 ends at 3,000,000, 1,989,129 before the second event at 4,989,129 */
    {4U, 1U}, /* derived: call 4 ends at 4,000,000, 989,129 before the second event */
    {5U, 2U}, /* derived: call 5 ends at 5,000,000, 10,867 after the second event at 4,989,129 (the counter store is 4 later) */
    {6U, 2U}, /* derived: call 6 ends at 6,000,000, 2,325,795 before the third event at 8,325,795 */
    {7U, 2U}, /* derived: call 7 ends at 7,000,000, 1,325,795 before the third event */
    {8U, 2U}, /* derived: call 8 ends at 8,000,000, 325,795 before the third event */
    {9U, 3U}  /* derived: call 9 ends at 9,000,000, 674,205 after the third event at 8,325,795 */
};

static uint32_t le32(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) | ((uint32_t)bytes[2] << 16U) | ((uint32_t)bytes[3] << 24U);
}

/* A variant of the counting guest for the controls: one data or instruction halfword of the main array or the handler
 * replaced before the load (a negative index means unchanged). */
typedef struct guest_variant {
    int main_index;
    uint16_t main_value;
    int handler_index;
    uint16_t handler_value;
} guest_variant;

/* Builds the image (main program, zero gap, handler) and loads it at the entry; patch_iml writes the IML data
 * halfword (the masked twin passes 1 and a zero value). */
static int load_guest_with(db_machine *machine, int patch_iml, const guest_variant *variant) {
    uint16_t words[SUITE_IMAGE_WORDS];
    uint8_t bytes[SUITE_IMAGE_WORDS * 2U];
    memset(words, 0, sizeof(words));
    memcpy(words, suite_main_words, sizeof(suite_main_words));
    memcpy(words + SUITE_HANDLER_WORD, suite_handler_words, sizeof(suite_handler_words));
    if (patch_iml != 0) words[SUITE_IML_PATCH_INDEX] = 0U;
    if (variant != NULL && variant->main_index >= 0) words[variant->main_index] = variant->main_value;
    if (variant != NULL && variant->handler_index >= 0) words[SUITE_HANDLER_WORD + (unsigned)variant->handler_index] = variant->handler_value;
    for (size_t i = 0U; i < SUITE_IMAGE_WORDS; ++i) {
        bytes[2U * i] = (uint8_t)(words[i] & 0xffU);
        bytes[2U * i + 1U] = (uint8_t)(words[i] >> 8U);
    }
    return db_load(machine, bytes, sizeof(bytes), SUITE_ENTRY, SUITE_ENTRY) == DB_OK;
}

static int load_guest(db_machine *machine, int patch_iml) {
    return load_guest_with(machine, patch_iml, NULL);
}

/* Runs calls of 1,000,000 retired and records the mailbox counter after each call (and INTEVT after the second). */
static int run_calls_n(db_machine *machine, unsigned calls, uint32_t *counts, uint32_t *intevt_first) {
    uint8_t bytes[4];
    for (unsigned call = 0U; call < calls; ++call) {
        db_run_result result;
        current_row = "call";
        CHECK(db_run(machine, SUITE_CALL_BUDGET, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == SUITE_CALL_BUDGET);
        CHECK(result.cumulative_retired == (uint64_t)(call + 1U) * SUITE_CALL_BUDGET);
        CHECK(db_read_memory(machine, SUITE_MAILBOX, bytes, sizeof(bytes)) == DB_OK);
        counts[call] = le32(bytes);
        if (call == 1U) {
            CHECK(db_read_memory(machine, SUITE_MAILBOX + 4U, bytes, sizeof(bytes)) == DB_OK);
            *intevt_first = le32(bytes);
        }
    }
    return 0;
}

/* Runs nine calls of 1,000,000 retired and records the mailbox counter after each call. */
static int run_calls(db_machine *machine, uint32_t *counts, uint32_t *intevt_first) {
    return run_calls_n(machine, SUITE_CALLS, counts, intevt_first);
}

static int group_tracer(void) {
    db_machine *machine = NULL;
    uint32_t counts[SUITE_CALLS];
    uint32_t intevt = 0U;
    uint8_t marker[4] = {0xA5U, 0x5AU, 0xC3U, 0x3CU};
    uint8_t probe[4];
    current_row = "clock-bit";
    /* The display control value every SPG-starting guest stores before its SPG_LOAD store has bit 23 (the clock double enable) set:
     * the tracer and bits guests hold it as a changed data halfword pair, every other guest through the prologue literals. */
    CHECK((SUITE_FB_R_CTRL_CLOCK & UINT32_C(0x00800000)) != 0U);
    CHECK((((uint32_t)suite_main_words[45] << 16U) | suite_main_words[44]) == SUITE_FB_R_CTRL_CLOCK);
    CHECK((((uint32_t)suite_clock_literal_words[3] << 16U) | suite_clock_literal_words[2]) == SUITE_FB_R_CTRL_CLOCK);
    current_row = "create";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_guest(machine, 0));
    CHECK(run_calls(machine, counts, &intevt) == 0);
    current_row = "counting";
    for (unsigned i = 0U; i < SUITE_CALLS; ++i) CHECK(counts[i] == counting_rows[i].count);
    current_row = "intevt";
    CHECK(intevt == SUITE_INTEVT_LEVEL6); /* irl-iml6-level6-intevt-320, recorded at the first entry */
    current_row = "observer";
    memcpy(probe, marker, sizeof(probe));
    CHECK(db_read_memory(machine, SUITE_ISTNRM, probe, sizeof(probe)) != DB_OK);
    CHECK(memcmp(probe, marker, sizeof(probe)) == 0);
    CHECK(db_read_memory(machine, SUITE_SPG_STATUS, probe, sizeof(probe)) != DB_OK);
    CHECK(memcmp(probe, marker, sizeof(probe)) == 0);
    db_destroy(machine);

    /* The masked twin differs by the IML6 NRM data halfword only: the vblank is latched, never delivered. */
    machine = NULL;
    current_row = "masked-twin";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_guest(machine, 1));
    intevt = 0U;
    CHECK(run_calls(machine, counts, &intevt) == 0);
    for (unsigned i = 0U; i < SUITE_CALLS; ++i) CHECK(counts[i] == 0U); /* derived: no mask bit, so level 0 on every call */
    db_destroy(machine);
    return 0;
}

/* ---- Groups: bits, ack, negatives, latch and levels -------------------------------------------------
 * Every guest below is hand-assembled from the same encoding tables as the tracer guest: PC-relative long loads
 * (the literal pool sits after the code on a 4-byte boundary), the long store forms, the displacement store, add
 * immediate, tst register, bf, bra, dt, mov immediate and the LDC forms. A guest is a short array of tagged words;
 * the cases of a group differ only by patched data halfwords (an index into the literal pool), never by a patched
 * instruction word. The pair values never have the in line equal to the out line: pair A is (in 260, out 21) and
 * pair B is (in 520, out 21).
 *
 * Absolute event times: the retired count of an event is the anchor plus the model offset; the anchor is the index
 * (counting from one) of the SPG_LOAD store of the guest, because the store itself retires at that count and the
 * anchor is one past the count retired before it (anchor-load-store-plus-one). Model offsets are typed from the
 * schedule model: pair A out line 21 is 18,018 pixels, 18,018 * 200 / 27 = 133,466.67 so 133,467; in line 260 is
 * 223,080 pixels, so 1,652,445, next frame 4,989,112, the one after 8,325,778 (the tracer group derives these);
 * pair B in line 520 is 446,160 pixels, 89,232,000 / 27 = 3,304,888.9 so 3,304,889. */
#define SUITE_OFFSET_OUT_A UINT64_C(133467) /* derived: ceiling of 21 lines of 858 pixels times 200 over 27 */
#define SUITE_OFFSET_IN_A UINT64_C(1652445) /* derived: ceiling of 260 lines times 858 pixels times 200 over 27 */
#define SUITE_OFFSET_IN_A2 UINT64_C(4989112) /* derived: in line of the second frame, 450,450 pixels later */
#define SUITE_OFFSET_IN_A3 UINT64_C(8325778) /* derived: in line of the third frame, 900,900 pixels later */
#define SUITE_OFFSET_IN_B UINT64_C(3304889) /* derived: ceiling of 520 lines times 858 pixels times 200 over 27 */
#define SUITE_PAIR_C UINT32_C(0x00150105) /* derived: in line 261 in the low field and out line 21 in the high field, in 0x105 and out 0x15 */
#define SUITE_OFFSET_IN_C UINT64_C(1658800) /* derived: 261 lines times 858 pixels is 223,938, times 200 is 44,787,600, exactly 27 times 1,658,800 */
#define SUITE_OFFSET_OUT_A3 UINT64_C(6806800) /* derived: out line of the third frame, 18,018 plus 900,900 pixels */
#define SUITE_OFFSET_OUT_A4 UINT64_C(10143467) /* derived: out line of the fourth frame, 18,018 plus 1,351,350 pixels */
#define SUITE_DISTANCE_B UINT64_C(3171422) /* derived: distance-out21-in520-499-lines, 428,142 pixels times 200 over 27 */
#define SUITE_DISTANCE_A UINT64_C(1518978) /* derived: distance-out21-in260-239-lines, 205,062 pixels times 200 over 27 */
#define SUITE_INTEVT_LEVEL4 UINT32_C(0x00000360) /* irl-iml4-level4-intevt-360 */
#define SUITE_INTEVT_LEVEL2 UINT32_C(0x000003A0) /* irl-iml2-level2-intevt-3a0 */
#define SUITE_SENTINEL UINT32_C(0xFFFFFFFF) /* derived: the all-ones word the ack guest stores before any step */
#define SUITE_VECTOR_ENTRY UINT32_C(0x8C010400) /* derived: VBR 0x8C00FE00 plus the 0x600 offset of accept-saves-and-vector */
#define SUITE_ANCHOR_ACK UINT64_C(13) /* derived: old value 9 plus the 4-instruction clock prologue, the SPG_LOAD store of the ack guest is then the 13th instruction (anchor-load-store-plus-one) */

/* Guest BITS: the polling guest. Instructions 0-12 are the setup (the SPG_LOAD store is instruction 12 of the guest,
 * so the anchor is 12); the loop starts at retired 13 and is four instructions: load ISTNRM, store it at mailbox
 * word 0, bra, nop. The iteration j loads with 13 + 4j retired and its store completes at retired 15 + 4j. */
static const uint16_t suite_bits_words[] = {
    UINT16_C(0xD908), /* core:mov-l-pcrel | mov.l @(32,pc),r9 */ /* fbr */
    UINT16_C(0xD109), /* core:mov-l-pcrel | mov.l @(36,pc),r1 */ /* display value with bit 23 */
    UINT16_C(0x2912), /* core:mov-l-store | mov.l r1,@r9 */ /* the one display control store */
    UINT16_C(0xDB09), /* core:mov-l-pcrel | mov.l @(36,pc),r11 */ /* istnrm */
    UINT16_C(0xD209), /* core:mov-l-pcrel | mov.l @(36,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDC09), /* core:mov-l-pcrel | mov.l @(36,pc),r12 */ /* vint */
    UINT16_C(0xD30A), /* core:mov-l-pcrel | mov.l @(40,pc),r3 */ /* pair */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDD0A), /* core:mov-l-pcrel | mov.l @(40,pc),r13 */ /* load */
    UINT16_C(0xD40A), /* core:mov-l-pcrel | mov.l @(40,pc),r4 */ /* loadv */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store, the 12th instruction */
    UINT16_C(0xDA0A), /* core:mov-l-pcrel | mov.l @(40,pc),r10 */ /* mail */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read ISTNRM */
    UINT16_C(0x2A02), /* core:mov-l-store | mov.l r0,@r10 */ /* store it at mailbox word 0 */
    UINT16_C(0xAFFC), /* core:bra | bra .-4 */ /* loop of 4 retired */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0x8044), /* data:fb-r-ctrl-address-lo | .word 0x8044 */
    UINT16_C(0xA05F), /* data:fb-r-ctrl-address-hi | .word 0xA05F */
    UINT16_C(0x0005), /* data:fb-r-ctrl-value-lo | .word 0x0005 */
    UINT16_C(0x0080), /* data:fb-r-ctrl-value-hi | .word 0x0080 */ /* bit 23 set, guest-fb-r-ctrl-store */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x0000), /* data:mailbox-address-lo | .word 0x0000 */
    UINT16_C(0x8C02)  /* data:mailbox-address-hi | .word 0x8C02 */
};

/* Guest ACK: straight line after the setup (SPG_LOAD store is instruction 9, the anchor is 9). It stores the all-ones
 * sentinel at mailbox words 1-11, polls until ISTNRM reads 0x18 and then performs, with a read of ISTNRM stored after
 * every write: write 8 (word 1), write 0 (word 2), write 0x10 (word 3); polls to 0x18 again; write all ones (word 4);
 * polls to 0x10; write 0x18 (word 5); polls to 0x18; writes all ones to ISTEXT and ISTERR; stores ISTNRM, ISTEXT and
 * ISTERR reads (words 6-8); writes 8, 0x10 and 0x18 to IML2, IML4 and IML6 and stores their reads (words 9-11). The
 * default SR keeps IMASK at 15, so no level is ever delivered. */
static const uint16_t suite_ack_words[] = {
    UINT16_C(0xDB27), /* core:mov-l-pcrel | mov.l @(156,pc),r11 */ /* istnrm */
    UINT16_C(0xD228), /* core:mov-l-pcrel | mov.l @(160,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDC28), /* core:mov-l-pcrel | mov.l @(160,pc),r12 */ /* vint */
    UINT16_C(0xD328), /* core:mov-l-pcrel | mov.l @(160,pc),r3 */ /* pair */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDD28), /* core:mov-l-pcrel | mov.l @(160,pc),r13 */ /* load */
    UINT16_C(0xD429), /* core:mov-l-pcrel | mov.l @(164,pc),r4 */ /* loadv */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store, the 9th instruction */
    UINT16_C(0xDA29), /* core:mov-l-pcrel | mov.l @(164,pc),r10 */ /* mail */
    UINT16_C(0xD629), /* core:mov-l-pcrel | mov.l @(164,pc),r6 */ /* eight */
    UINT16_C(0xD72A), /* core:mov-l-pcrel | mov.l @(168,pc),r7 */ /* sixteen */
    UINT16_C(0xE3FF), /* core:mov-imm | mov #-1,r3 */ /* all ones */
    UINT16_C(0xE100), /* core:mov-imm | mov #0,r1 */ /* zero */
    UINT16_C(0x1A31), /* core:mov-l-disp-store | mov.l r3,@(4,r10) */ /* sentinel at mailbox word 1 */
    UINT16_C(0x1A32), /* core:mov-l-disp-store | mov.l r3,@(8,r10) */ /* sentinel at mailbox word 2 */
    UINT16_C(0x1A33), /* core:mov-l-disp-store | mov.l r3,@(12,r10) */ /* sentinel at mailbox word 3 */
    UINT16_C(0x1A34), /* core:mov-l-disp-store | mov.l r3,@(16,r10) */ /* sentinel at mailbox word 4 */
    UINT16_C(0x1A35), /* core:mov-l-disp-store | mov.l r3,@(20,r10) */ /* sentinel at mailbox word 5 */
    UINT16_C(0x1A36), /* core:mov-l-disp-store | mov.l r3,@(24,r10) */ /* sentinel at mailbox word 6 */
    UINT16_C(0x1A37), /* core:mov-l-disp-store | mov.l r3,@(28,r10) */ /* sentinel at mailbox word 7 */
    UINT16_C(0x1A38), /* core:mov-l-disp-store | mov.l r3,@(32,r10) */ /* sentinel at mailbox word 8 */
    UINT16_C(0x1A39), /* core:mov-l-disp-store | mov.l r3,@(36,r10) */ /* sentinel at mailbox word 9 */
    UINT16_C(0x1A3A), /* core:mov-l-disp-store | mov.l r3,@(40,r10) */ /* sentinel at mailbox word 10 */
    UINT16_C(0x1A3B), /* core:mov-l-disp-store | mov.l r3,@(44,r10) */ /* sentinel at mailbox word 11 */
    UINT16_C(0xD824), /* core:mov-l-pcrel | mov.l @(144,pc),r8 */ /* istext */
    UINT16_C(0xD924), /* core:mov-l-pcrel | mov.l @(144,pc),r9 */ /* isterr */
    UINT16_C(0xDE25), /* core:mov-l-pcrel | mov.l @(148,pc),r14 */ /* iml6 */
    UINT16_C(0xDC25), /* core:mov-l-pcrel | mov.l @(148,pc),r12 */ /* iml2 */
    UINT16_C(0xDD26), /* core:mov-l-pcrel | mov.l @(152,pc),r13 */ /* iml4 */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read ISTNRM */
    UINT16_C(0x70E8), /* core:add-imm | add #-24,r0 */ /* minus the wanted value 0x18 */
    UINT16_C(0x2008), /* core:tst-reg | tst r0,r0 */ /* T when equal */
    UINT16_C(0x8BFB), /* core:bf | bf .-6 */ /* loop while not equal */
    UINT16_C(0x2B62), /* core:mov-l-store | mov.l r6,@r11 */ /* write 8 */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read */
    UINT16_C(0x1A01), /* core:mov-l-disp-store | mov.l r0,@(4,r10) */ /* mailbox word 1 */
    UINT16_C(0x2B12), /* core:mov-l-store | mov.l r1,@r11 */ /* write 0 */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read */
    UINT16_C(0x1A02), /* core:mov-l-disp-store | mov.l r0,@(8,r10) */ /* mailbox word 2 */
    UINT16_C(0x2B72), /* core:mov-l-store | mov.l r7,@r11 */ /* write 0x10 */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read */
    UINT16_C(0x1A03), /* core:mov-l-disp-store | mov.l r0,@(12,r10) */ /* mailbox word 3 */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read ISTNRM */
    UINT16_C(0x70E8), /* core:add-imm | add #-24,r0 */ /* minus the wanted value 0x18 */
    UINT16_C(0x2008), /* core:tst-reg | tst r0,r0 */ /* T when equal */
    UINT16_C(0x8BFB), /* core:bf | bf .-6 */ /* loop while not equal */
    UINT16_C(0x2B32), /* core:mov-l-store | mov.l r3,@r11 */ /* write all ones */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read */
    UINT16_C(0x1A04), /* core:mov-l-disp-store | mov.l r0,@(16,r10) */ /* mailbox word 4 */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read ISTNRM */
    UINT16_C(0x70F0), /* core:add-imm | add #-16,r0 */ /* minus the wanted value 0x10 */
    UINT16_C(0x2008), /* core:tst-reg | tst r0,r0 */ /* T when equal */
    UINT16_C(0x8BFB), /* core:bf | bf .-6 */ /* loop while not equal */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* write 0x18 */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read */
    UINT16_C(0x1A05), /* core:mov-l-disp-store | mov.l r0,@(20,r10) */ /* mailbox word 5 */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read ISTNRM */
    UINT16_C(0x70E8), /* core:add-imm | add #-24,r0 */ /* minus the wanted value 0x18 */
    UINT16_C(0x2008), /* core:tst-reg | tst r0,r0 */ /* T when equal */
    UINT16_C(0x8BFB), /* core:bf | bf .-6 */ /* loop while not equal */
    UINT16_C(0x2832), /* core:mov-l-store | mov.l r3,@r8 */ /* ISTEXT all ones */
    UINT16_C(0x2932), /* core:mov-l-store | mov.l r3,@r9 */ /* ISTERR all ones */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read ISTNRM */
    UINT16_C(0x1A06), /* core:mov-l-disp-store | mov.l r0,@(24,r10) */ /* mailbox word 6 */
    UINT16_C(0x6082), /* core:mov-l-load | mov.l @r8,r0 */ /* read ISTEXT */
    UINT16_C(0x1A07), /* core:mov-l-disp-store | mov.l r0,@(28,r10) */ /* mailbox word 7 */
    UINT16_C(0x6092), /* core:mov-l-load | mov.l @r9,r0 */ /* read ISTERR */
    UINT16_C(0x1A08), /* core:mov-l-disp-store | mov.l r0,@(32,r10) */ /* mailbox word 8 */
    UINT16_C(0x2C62), /* core:mov-l-store | mov.l r6,@r12 */ /* IML2 NRM 8 */
    UINT16_C(0x2D72), /* core:mov-l-store | mov.l r7,@r13 */ /* IML4 NRM 0x10 */
    UINT16_C(0x2E22), /* core:mov-l-store | mov.l r2,@r14 */ /* IML6 NRM 0x18 */
    UINT16_C(0x60C2), /* core:mov-l-load | mov.l @r12,r0 */ /* read IML2 */
    UINT16_C(0x1A09), /* core:mov-l-disp-store | mov.l r0,@(36,r10) */ /* mailbox word 9 */
    UINT16_C(0x60D2), /* core:mov-l-load | mov.l @r13,r0 */ /* read IML4 */
    UINT16_C(0x1A0A), /* core:mov-l-disp-store | mov.l r0,@(40,r10) */ /* mailbox word 10 */
    UINT16_C(0x60E2), /* core:mov-l-load | mov.l @r14,r0 */ /* read IML6 */
    UINT16_C(0x1A0B), /* core:mov-l-disp-store | mov.l r0,@(44,r10) */ /* mailbox word 11 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x0000), /* data:mailbox-address-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-address-hi | .word 0x8C02 */
    UINT16_C(0x0008), /* data:ist-clear-bit3-lo | .word 0x0008 */
    UINT16_C(0x0000), /* data:ist-clear-bit3-hi | .word 0x0000 */
    UINT16_C(0x0010), /* data:ist-clear-bit4-lo | .word 0x0010 */
    UINT16_C(0x0000), /* data:ist-clear-bit4-hi | .word 0x0000 */
    UINT16_C(0x6904), /* data:istext-address-lo | .word 0x6904 */
    UINT16_C(0xA05F), /* data:istext-address-hi | .word 0xA05F */
    UINT16_C(0x6908), /* data:isterr-address-lo | .word 0x6908 */
    UINT16_C(0xA05F), /* data:isterr-address-hi | .word 0xA05F */
    UINT16_C(0x6930), /* data:iml6-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:iml6-address-hi | .word 0xA05F */
    UINT16_C(0x6910), /* data:iml2-address-lo | .word 0x6910 */
    UINT16_C(0xA05F), /* data:iml2-address-hi | .word 0xA05F */
    UINT16_C(0x6920), /* data:iml4-address-lo | .word 0x6920 */
    UINT16_C(0xA05F)  /* data:iml4-address-hi | .word 0xA05F */
};

/* Guest NEG: instruction 6 (index 5) is the SPG_LOAD store and instruction 9 (index 8) the store under test. */
static const uint16_t suite_neg_words[] = {
    UINT16_C(0xDD05), /* core:mov-l-pcrel | mov.l @(20,pc),r13 */ /* load */
    UINT16_C(0xDC06), /* core:mov-l-pcrel | mov.l @(24,pc),r12 */ /* vint */
    UINT16_C(0xD306), /* core:mov-l-pcrel | mov.l @(24,pc),r3 */ /* pair */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */ /* SPG_VBLANK_INT */
    UINT16_C(0xD406), /* core:mov-l-pcrel | mov.l @(24,pc),r4 */ /* loadv */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store, the 6th instruction */
    UINT16_C(0xD606), /* core:mov-l-pcrel | mov.l @(24,pc),r6 */ /* target */
    UINT16_C(0xD707), /* core:mov-l-pcrel | mov.l @(28,pc),r7 */ /* value */
    UINT16_C(0x2672), /* core:mov-l-store | mov.l r7,@r6 */ /* the store under test, the 9th instruction */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x6930), /* data:target-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:target-address-hi | .word 0xA05F */
    UINT16_C(0x0020), /* data:target-value-lo | .word 0x0020 */
    UINT16_C(0x0000)  /* data:target-value-hi | .word 0x0000 */
};

/* Guest STOPS: four step slots of six instructions, the park loop and a literal pool of three longs per slot (address, value and spin
 * count). A slot loads the access address into r6 and the value into r7, makes one access through them (the loader patches the
 * instruction to the byte or word form or to a load, and every instruction of an unused slot to a NOP) and then spins a countdown held
 * in r8, one pass by default (mov, dt and bf retire three instructions). The pool starts at word 26 (byte 52), so for every
 * slot the displacements are the same: the long of the address sits 12 displacement units, the value 13 and the spin 13 beyond the
 * aligned base of the instruction, target = (PC & ~3) + 4 + 4 x disp, for example 0 + 4 + 4 x 12 = 52 for the first address. */
static const uint16_t suite_stops_words[] = {
    UINT16_C(0xD60C), /* core:mov-l-pcrel | mov.l @(48,pc),r6 */ /* address of step 0 */
    UINT16_C(0xD70D), /* core:mov-l-pcrel | mov.l @(52,pc),r7 */ /* value of step 0 */
    UINT16_C(0x2672), /* core:mov-l-store | mov.l r7,@r6 */ /* the access of step 0 */
    UINT16_C(0xD80D), /* core:mov-l-pcrel | mov.l @(52,pc),r8 */ /* spin count of step 0 */
    UINT16_C(0x4810), /* core:dt | dt r8 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */ /* spin while nonzero */
    UINT16_C(0xD60C), /* core:mov-l-pcrel | mov.l @(48,pc),r6 */ /* address of step 1 */
    UINT16_C(0xD70D), /* core:mov-l-pcrel | mov.l @(52,pc),r7 */ /* value of step 1 */
    UINT16_C(0x2672), /* core:mov-l-store | mov.l r7,@r6 */ /* the access of step 1 */
    UINT16_C(0xD80D), /* core:mov-l-pcrel | mov.l @(52,pc),r8 */ /* spin count of step 1 */
    UINT16_C(0x4810), /* core:dt | dt r8 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */ /* spin while nonzero */
    UINT16_C(0xD60C), /* core:mov-l-pcrel | mov.l @(48,pc),r6 */ /* address of step 2 */
    UINT16_C(0xD70D), /* core:mov-l-pcrel | mov.l @(52,pc),r7 */ /* value of step 2 */
    UINT16_C(0x2672), /* core:mov-l-store | mov.l r7,@r6 */ /* the access of step 2 */
    UINT16_C(0xD80D), /* core:mov-l-pcrel | mov.l @(52,pc),r8 */ /* spin count of step 2 */
    UINT16_C(0x4810), /* core:dt | dt r8 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */ /* spin while nonzero */
    UINT16_C(0xD60C), /* core:mov-l-pcrel | mov.l @(48,pc),r6 */ /* address of step 3 */
    UINT16_C(0xD70D), /* core:mov-l-pcrel | mov.l @(52,pc),r7 */ /* value of step 3 */
    UINT16_C(0x2672), /* core:mov-l-store | mov.l r7,@r6 */ /* the access of step 3 */
    UINT16_C(0xD80D), /* core:mov-l-pcrel | mov.l @(52,pc),r8 */ /* spin count of step 3 */
    UINT16_C(0x4810), /* core:dt | dt r8 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */ /* spin while nonzero */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:step0-address-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:step0-address-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:step0-value-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:step0-value-hi | .word 0x0000 */
    UINT16_C(0x0001), /* data:step0-spin-lo | .word 0x0001 */ /* one pass */
    UINT16_C(0x0000), /* data:step0-spin-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:step1-address-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:step1-address-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:step1-value-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:step1-value-hi | .word 0x0000 */
    UINT16_C(0x0001), /* data:step1-spin-lo | .word 0x0001 */ /* one pass */
    UINT16_C(0x0000), /* data:step1-spin-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:step2-address-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:step2-address-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:step2-value-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:step2-value-hi | .word 0x0000 */
    UINT16_C(0x0001), /* data:step2-spin-lo | .word 0x0001 */ /* one pass */
    UINT16_C(0x0000), /* data:step2-spin-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:step3-address-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:step3-address-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:step3-value-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:step3-value-hi | .word 0x0000 */
    UINT16_C(0x0001), /* data:step3-spin-lo | .word 0x0001 */ /* one pass */
    UINT16_C(0x0000)  /* data:step3-spin-hi | .word 0x0000 */
};

/* Guest DIAG for the diagnostic profile, which decodes only its original forms (no PC-relative literal): r0 holds the mailbox, byte 20 of the
 * image, where the address and the value of the one access sit. The access instruction is the fourth and the loader patches it to the
 * byte, word or load form. */
static const uint16_t suite_diagnostic_words[] = {
    UINT16_C(0x6602), /* core:mov-l-load | mov.l @r0,r6 */ /* address */
    UINT16_C(0x7004), /* core:add-imm | add #4,r0 */
    UINT16_C(0x6702), /* core:mov-l-load | mov.l @r0,r7 */ /* value */
    UINT16_C(0x2672), /* core:mov-l-store | mov.l r7,@r6 */ /* the access */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad-0 | .word 0x0000 */
    UINT16_C(0x0000), /* data:pad-1 | .word 0x0000 */
    UINT16_C(0x0000), /* data:pad-2 | .word 0x0000 */
    UINT16_C(0x0000), /* data:pad-3 | .word 0x0000 */
    UINT16_C(0x0000), /* data:access-address-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:access-address-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:access-value-lo | .word 0x0000 */
    UINT16_C(0x0000)  /* data:access-value-hi | .word 0x0000 */
};

/* Guest L1: VBR set, SR with IMASK 0 and BL 0, SPG_LOAD store is instruction 11 (anchor 11), mask words untouched
 * until a poll loop of four instructions (loop at retired 15) reads 0x18, then one store of 8 to IML6 NRM (index 19). */
static const uint16_t suite_l1_words[] = {
    UINT16_C(0xD80A), /* core:mov-l-pcrel | mov.l @(40,pc),r8 */ /* vbr */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */ /* VBR */
    UINT16_C(0xDB0A), /* core:mov-l-pcrel | mov.l @(40,pc),r11 */ /* istnrm */
    UINT16_C(0xD20B), /* core:mov-l-pcrel | mov.l @(44,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDC0B), /* core:mov-l-pcrel | mov.l @(44,pc),r12 */ /* vint */
    UINT16_C(0xD30B), /* core:mov-l-pcrel | mov.l @(44,pc),r3 */ /* pair */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDD0B), /* core:mov-l-pcrel | mov.l @(44,pc),r13 */ /* load */
    UINT16_C(0xD40C), /* core:mov-l-pcrel | mov.l @(48,pc),r4 */ /* loadv */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store, the 11th instruction */
    UINT16_C(0xD50C), /* core:mov-l-pcrel | mov.l @(48,pc),r5 */ /* sr */
    UINT16_C(0x450E), /* ldc-sr | ldc r5,sr */ /* SR */
    UINT16_C(0xDA0C), /* core:mov-l-pcrel | mov.l @(48,pc),r10 */ /* iml6 */
    UINT16_C(0xD60C), /* core:mov-l-pcrel | mov.l @(48,pc),r6 */ /* eight */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read ISTNRM */
    UINT16_C(0x70E8), /* core:add-imm | add #-24,r0 */ /* minus the wanted value 0x18 */
    UINT16_C(0x2008), /* core:tst-reg | tst r0,r0 */ /* T when equal */
    UINT16_C(0x8BFB), /* core:bf | bf .-6 */ /* loop while not equal */
    UINT16_C(0x2A62), /* core:mov-l-store | mov.l r6,@r10 */ /* unmask IML6 bit 3 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xFE00), /* data:vbr-value-lo | .word 0xFE00 */
    UINT16_C(0x8C00), /* data:vbr-value-hi | .word 0x8C00 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x0000), /* data:sr-value-lo | .word 0x0000 */
    UINT16_C(0x4000), /* data:sr-value-hi | .word 0x4000 */
    UINT16_C(0x6930), /* data:iml6-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:iml6-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:iml6-value-lo | .word 0x0008 */
    UINT16_C(0x0000)  /* data:iml6-value-hi | .word 0x0000 */
};

/* Guest L2: as L1 up to retired 16, then dt and bf (two instructions per count) and the unmask store (index 18). */
static const uint16_t suite_l2_words[] = {
    UINT16_C(0xD80A), /* core:mov-l-pcrel | mov.l @(40,pc),r8 */ /* vbr */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */ /* VBR */
    UINT16_C(0xDB0A), /* core:mov-l-pcrel | mov.l @(40,pc),r11 */ /* istnrm */
    UINT16_C(0xD20B), /* core:mov-l-pcrel | mov.l @(44,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDC0B), /* core:mov-l-pcrel | mov.l @(44,pc),r12 */ /* vint */
    UINT16_C(0xD30B), /* core:mov-l-pcrel | mov.l @(44,pc),r3 */ /* pair */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDD0B), /* core:mov-l-pcrel | mov.l @(44,pc),r13 */ /* load */
    UINT16_C(0xD40C), /* core:mov-l-pcrel | mov.l @(48,pc),r4 */ /* loadv */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store, the 11th instruction */
    UINT16_C(0xD50C), /* core:mov-l-pcrel | mov.l @(48,pc),r5 */ /* sr */
    UINT16_C(0x450E), /* ldc-sr | ldc r5,sr */ /* SR */
    UINT16_C(0xDA0C), /* core:mov-l-pcrel | mov.l @(48,pc),r10 */ /* iml6 */
    UINT16_C(0xD60C), /* core:mov-l-pcrel | mov.l @(48,pc),r6 */ /* eight */
    UINT16_C(0xD70D), /* core:mov-l-pcrel | mov.l @(52,pc),r7 */ /* spin */
    UINT16_C(0x4710), /* core:dt | dt r7 */ /* spin counter */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */ /* loop while nonzero */
    UINT16_C(0x2A62), /* core:mov-l-store | mov.l r6,@r10 */ /* unmask IML6 bit 3, the unmask store */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0xFE00), /* data:vbr-value-lo | .word 0xFE00 */
    UINT16_C(0x8C00), /* data:vbr-value-hi | .word 0x8C00 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x0000), /* data:sr-value-lo | .word 0x0000 */
    UINT16_C(0x4000), /* data:sr-value-hi | .word 0x4000 */
    UINT16_C(0x6930), /* data:iml6-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:iml6-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:iml6-value-lo | .word 0x0008 */
    UINT16_C(0x0000), /* data:iml6-value-hi | .word 0x0000 */
    UINT16_C(0xC6C0), /* data:spin-count-lo | .word 0xC6C0 */
    UINT16_C(0x002D)  /* data:spin-count-hi | .word 0x002D */
};

/* Guest L3: SR with BL set (IMASK 0). Setup is 18 instructions, then the poll loop; the unmask store and the reads
 * come with BL set, the mask is written back to zero, LDC SR clears BL and the last read follows. */
static const uint16_t suite_l3_words[] = {
    UINT16_C(0xD80F), /* core:mov-l-pcrel | mov.l @(60,pc),r8 */ /* vbr */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */ /* VBR */
    UINT16_C(0xDB0F), /* core:mov-l-pcrel | mov.l @(60,pc),r11 */ /* istnrm */
    UINT16_C(0xD210), /* core:mov-l-pcrel | mov.l @(64,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDC10), /* core:mov-l-pcrel | mov.l @(64,pc),r12 */ /* vint */
    UINT16_C(0xD310), /* core:mov-l-pcrel | mov.l @(64,pc),r3 */ /* pair */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDD10), /* core:mov-l-pcrel | mov.l @(64,pc),r13 */ /* load */
    UINT16_C(0xD411), /* core:mov-l-pcrel | mov.l @(68,pc),r4 */ /* loadv */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store, the 11th instruction */
    UINT16_C(0xD511), /* core:mov-l-pcrel | mov.l @(68,pc),r5 */ /* sr */
    UINT16_C(0x450E), /* ldc-sr | ldc r5,sr */ /* SR */
    UINT16_C(0xDA11), /* core:mov-l-pcrel | mov.l @(68,pc),r10 */ /* iml6 */
    UINT16_C(0xD611), /* core:mov-l-pcrel | mov.l @(68,pc),r6 */ /* eight */
    UINT16_C(0xD712), /* core:mov-l-pcrel | mov.l @(72,pc),r7 */ /* mail */
    UINT16_C(0xD912), /* core:mov-l-pcrel | mov.l @(72,pc),r9 */ /* srclear */
    UINT16_C(0xE100), /* core:mov-imm | mov #0,r1 */ /* zero */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read ISTNRM */
    UINT16_C(0x70E8), /* core:add-imm | add #-24,r0 */ /* minus the wanted value 0x18 */
    UINT16_C(0x2008), /* core:tst-reg | tst r0,r0 */ /* T when equal */
    UINT16_C(0x8BFB), /* core:bf | bf .-6 */ /* loop while not equal */
    UINT16_C(0x2A62), /* core:mov-l-store | mov.l r6,@r10 */ /* unmask with BL set */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read */
    UINT16_C(0x1702), /* core:mov-l-disp-store | mov.l r0,@(8,r7) */ /* mailbox word 2 */
    UINT16_C(0x2A12), /* core:mov-l-store | mov.l r1,@r10 */ /* mask back to zero */
    UINT16_C(0x490E), /* ldc-sr | ldc r9,sr */ /* BL clear */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read */
    UINT16_C(0x1703), /* core:mov-l-disp-store | mov.l r0,@(12,r7) */ /* mailbox word 3 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0xFE00), /* data:vbr-value-lo | .word 0xFE00 */
    UINT16_C(0x8C00), /* data:vbr-value-hi | .word 0x8C00 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x0000), /* data:sr-value-lo | .word 0x0000 */
    UINT16_C(0x5000), /* data:sr-value-hi | .word 0x5000 */
    UINT16_C(0x6930), /* data:iml6-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:iml6-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:iml6-value-lo | .word 0x0008 */
    UINT16_C(0x0000), /* data:iml6-value-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:mailbox-address-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-address-hi | .word 0x8C02 */
    UINT16_C(0x0000), /* data:sr-bl-clear-lo | .word 0x0000 */
    UINT16_C(0x4000)  /* data:sr-bl-clear-hi | .word 0x4000 */
};

typedef struct patch {
    unsigned index; /* halfword index of the low halfword of a pool literal */
    uint32_t value;
    int wide; /* 1: both halfwords, 0: the low halfword only */
} patch;

/* Loads a main array plus a handler array at the vector (the handler is only reached when a guest unmasks a level). A clocked
 * image puts the four-instruction clock prologue at the entry, the guest from word 4 with every patch index moved by the same
 * four words (so patch tables keep the guest-relative indices) and the prologue longs at the fixed literal word. */
static int load_image_with(db_machine *machine, const uint16_t *main_words, size_t count, const uint16_t *handler, size_t handler_count,
                           const patch *patches, size_t patch_count, int clocked) {
    uint16_t words[SUITE_IMAGE_WORDS];
    uint8_t bytes[SUITE_IMAGE_WORDS * 2U];
    const size_t base = clocked != 0 ? SUITE_PROLOGUE_WORDS : 0U;
    if (base + count > SUITE_CLOCK_LITERAL_WORD) return 0;
    memset(words, 0, sizeof(words));
    if (clocked != 0) {
        memcpy(words, suite_clock_prologue_words, sizeof(suite_clock_prologue_words));
        memcpy(words + SUITE_CLOCK_LITERAL_WORD, suite_clock_literal_words, sizeof(suite_clock_literal_words));
    }
    memcpy(words + base, main_words, count * sizeof(uint16_t));
    memcpy(words + SUITE_HANDLER_WORD, handler, handler_count * sizeof(uint16_t));
    for (size_t i = 0U; i < patch_count; ++i) {
        words[base + patches[i].index] = (uint16_t)(patches[i].value & 0xffffU);
        if (patches[i].wide != 0) words[base + patches[i].index + 1U] = (uint16_t)(patches[i].value >> 16U);
    }
    for (size_t i = 0U; i < SUITE_IMAGE_WORDS; ++i) {
        bytes[2U * i] = (uint8_t)(words[i] & 0xffU);
        bytes[2U * i + 1U] = (uint8_t)(words[i] >> 8U);
    }
    return db_load(machine, bytes, sizeof(bytes), SUITE_ENTRY, SUITE_ENTRY) == DB_OK;
}

static int load_image(db_machine *machine, const uint16_t *main_words, size_t count, const uint16_t *handler, size_t handler_count,
                      const patch *patches, size_t patch_count) {
    return load_image_with(machine, main_words, count, handler, handler_count, patches, patch_count, 0);
}

/* The guests that store the display control word themselves (the tracer and bits guests) load plain; every other guest that
 * starts the SPG loads behind the clock prologue. */
static int load_words(db_machine *machine, const uint16_t *main_words, size_t count, const patch *patches, size_t patch_count) {
    return load_image(machine, main_words, count, suite_handler_words, sizeof(suite_handler_words) / sizeof(suite_handler_words[0]),
                      patches, patch_count);
}

static int load_words_clocked(db_machine *machine, const uint16_t *main_words, size_t count, const patch *patches, size_t patch_count) {
    return load_image_with(machine, main_words, count, suite_handler_words, sizeof(suite_handler_words) / sizeof(suite_handler_words[0]),
                           patches, patch_count, 1);
}

static int word_at(const db_machine *machine, unsigned word, uint32_t *value) {
    uint8_t bytes[4];
    if (db_read_memory(machine, SUITE_MAILBOX + 4U * word, bytes, sizeof(bytes)) != DB_OK) return 0;
    *value = le32(bytes);
    return 1;
}

/* Runs in calls of at most the budget limit until the cumulative retired count equals target. */
static int run_to(db_machine *machine, uint64_t target) {
    db_snapshot snap;
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.retired <= target);
    while (snap.retired < target) {
        db_run_result result;
        const uint64_t left = target - snap.retired;
        const uint32_t budget = left > SUITE_CALL_BUDGET ? SUITE_CALL_BUDGET : (uint32_t)left;
        CHECK(db_run(machine, budget, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == budget);
        snap.retired += budget;
    }
    return 0;
}

/* Mailbox word 0 read-back the guest stored for an iteration of the BITS loop that completed by retired count n:
 * iteration j loads at 13 + 4j retired and stores at 15 + 4j retired, so after n retired the last completed
 * iteration is floor((n - 15) / 4) and its read saw every event with time at or before 13 + 4j. */
static uint32_t bits_expected(uint64_t n, uint64_t t_out, uint64_t t_in) {
    if (n < UINT64_C(15)) return 0U;
    const uint64_t loaded_at = UINT64_C(13) + 4U * ((n - UINT64_C(15)) / 4U);
    return (loaded_at >= t_out ? UINT32_C(0x10) : 0U) | (loaded_at >= t_in ? UINT32_C(0x08) : 0U);
}

static int near_event(uint64_t n, uint64_t t) {
    return n + 8U >= t && n <= t + 8U;
}

/* One pair: a sweep of every retired count at a stride of the loop length (one at a time within 8 of an event)
 * compares mailbox word 0 with the hand-derived formula, so a swapped bit, a swapped line field or an event off by
 * a few instructions fails here; no value outside 0, 0x10 and 0x18 can occur in the table. */
static int bits_pair(uint32_t pair, uint64_t t_out, uint64_t t_in) {
    db_machine *machine = NULL;
    patch patches[1];
    uint64_t n = 0U;
    unsigned bad = 0U;
    uint64_t first_n = 0U;
    uint32_t first_value = 0U;
    uint32_t seen = 0U;
    patches[0].index = 28U; patches[0].value = pair; patches[0].wide = 1;
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_bits_words, sizeof(suite_bits_words) / sizeof(suite_bits_words[0]), patches, 1U));
    while (n < t_in + 64U) {
        const uint32_t step = (near_event(n, t_out) || near_event(n, t_in)) ? 1U : 4U;
        db_run_result result;
        uint32_t value = 0U;
        CHECK_NOTE(db_run(machine, step, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == step && word_at(machine, 0U, &value),
                   (void)fprintf(stderr, "bits sweep: run or read failed at n=%llu\n", (unsigned long long)n));
        n += step;
        seen |= value;
        if (value != bits_expected(n, t_out, t_in) || (value & ~UINT32_C(0x18)) != 0U) {
            if (bad == 0U) {
                first_n = n;
                first_value = value;
            }
            ++bad;
        }
    }
    CHECK_NOTE(bad == 0U, (void)fprintf(stderr, "bits sweep: n=%llu value=0x%08x expected=0x%08x\n", (unsigned long long)first_n, (unsigned)first_value,
                                        (unsigned)bits_expected(first_n, t_out, t_in))); /* every sample equals the formula, so no value outside 0, 0x10 and 0x18 appeared */
    CHECK(seen == UINT32_C(0x18)); /* both bits appeared, never a bit outside 3 and 4, 30 or 31 */
    db_destroy(machine);
    return 0;
}

static int group_bits(void) {
    current_row = "clock-bit";
    CHECK((((uint32_t)suite_bits_words[21] << 16U) | suite_bits_words[20]) == SUITE_FB_R_CTRL_CLOCK);
    current_row = "pair-a";
    /* anchor 12: out at 12 + 133,467, in at 12 + 1,652,445 (both derived above) */
    CHECK(SUITE_OFFSET_IN_A - SUITE_OFFSET_OUT_A == SUITE_DISTANCE_A);
    CHECK(bits_pair(UINT32_C(0x00150104), UINT64_C(12) + SUITE_OFFSET_OUT_A, UINT64_C(12) + SUITE_OFFSET_IN_A) == 0); /* guest-vint-pair-a */
    current_row = "pair-b";
    CHECK(SUITE_OFFSET_IN_B - SUITE_OFFSET_OUT_A == SUITE_DISTANCE_B);
    CHECK(bits_pair(UINT32_C(0x00150208), UINT64_C(12) + SUITE_OFFSET_OUT_A, UINT64_C(12) + SUITE_OFFSET_IN_B) == 0); /* guest-vint-pair-b */
    return 0;
}

typedef struct ack_row {
    unsigned word; /* mailbox word */
    uint32_t value;
} ack_row;

/* Expected mailbox words once the ack guest finishes. */
static const ack_row ack_rows[] = {
    {1U, UINT32_C(0x00000010)}, /* derived: write 8 with both bits latched clears only bit 3 (ist-write-one-clears) so 0x10 remains */
    {2U, UINT32_C(0x00000010)}, /* derived: write 0 keeps both bits (ist-write-zero-keeps) so 0x10 still reads */
    {3U, UINT32_C(0x00000000)}, /* derived: write 0x10 clears bit 4, the only latched bit, so zero reads */
    {4U, UINT32_C(0x00000000)}, /* derived: write all ones with both latched clears both and sets nothing */
    {5U, UINT32_C(0x00000000)}, /* derived: write 0x18 with only bit 4 latched leaves zero */
    {6U, UINT32_C(0x00000018)}, /* derived: all ones to ISTEXT and ISTERR leave ISTNRM unchanged (ist-ext-err-write-ignored) */
    {7U, UINT32_C(0x00000000)}, /* derived: ISTEXT reads zero after an all-ones write (ist-ext-err-write-ignored) */
    {8U, UINT32_C(0x00000000)}, /* derived: ISTERR reads zero after an all-ones write (ist-ext-err-write-ignored) */
    {9U, UINT32_C(0x00000008)}, /* derived: IML2 NRM reads back the 8 written (iml-nrm-bits-3-4-only) */
    {10U, UINT32_C(0x00000010)}, /* derived: IML4 NRM reads back the 0x10 written (iml-nrm-bits-3-4-only) */
    {11U, UINT32_C(0x00000018)} /* derived: IML6 NRM reads back the 0x18 written (iml-nrm-bits-3-4-only) */
};

/* Checks that words from..11 still hold the sentinel and words below hold their final rows. */
static int ack_progress(const db_machine *machine, unsigned done) {
    uint32_t value = 0U;
    CHECK(word_at(machine, 0U, &value) && value == 0U);
    for (unsigned word = 1U; word <= 11U; ++word) {
        CHECK(word_at(machine, word, &value));
        CHECK(value == (word <= done ? ack_rows[word - 1U].value : SUITE_SENTINEL));
    }
    return 0;
}

static int group_ack(void) {
    db_machine *machine = NULL;
    current_row = "create";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words_clocked(machine, suite_ack_words, sizeof(suite_ack_words) / sizeof(suite_ack_words[0]), NULL, 0U));
    /* anchor 13 (9 plus the clock prologue); the guest polls (four instructions a read), so each phase completes a few instructions after its
     * event; the margins below are 100 instructions, far above the 13 the longest step needs. */
    current_row = "phase-1";
    CHECK(run_to(machine, SUITE_ANCHOR_ACK + SUITE_OFFSET_IN_A - 100U) == 0);
    CHECK(ack_progress(machine, 0U) == 0); /* before the in event of the first frame nothing is stored */
    CHECK(run_to(machine, SUITE_ANCHOR_ACK + SUITE_OFFSET_IN_A + 100U) == 0);
    CHECK(ack_progress(machine, 3U) == 0); /* words 1-3 stored */
    current_row = "phase-2";
    CHECK(run_to(machine, SUITE_ANCHOR_ACK + SUITE_OFFSET_IN_A2 + 100U) == 0);
    CHECK(ack_progress(machine, 4U) == 0);
    current_row = "phase-3";
    CHECK(run_to(machine, SUITE_ANCHOR_ACK + SUITE_OFFSET_OUT_A3 + 100U) == 0);
    CHECK(ack_progress(machine, 5U) == 0);
    current_row = "final";
    CHECK(run_to(machine, SUITE_ANCHOR_ACK + SUITE_OFFSET_OUT_A4 + 200U) == 0);
    CHECK(ack_progress(machine, 11U) == 0);
    db_destroy(machine);
    return 0;
}

typedef struct neg_row {
    const char *name;
    uint32_t pair; /* SPG_VBLANK_INT value the guest stores first */
    uint32_t address; /* word of the store under test */
    uint32_t value;
    unsigned store_index; /* instruction index of the refused store */
} neg_row;

/* The four refusals. The first three use pair A and the VGA load; the line-above-vcount row stores in line 600 (above
 * the vcount of 524) so the SPG_LOAD store itself is refused; a second SPG_LOAD value while running differs only in
 * its vcount (523, in line 260 still fits); a store to SPG_STATUS has no accepted value. */
static const neg_row neg_rows[] = {
    {"iml6-bit5", UINT32_C(0x00150104), UINT32_C(0xA05F6930), UINT32_C(0x00000020), 8U}, /* addr-iml6-nrm; derived: bit 5 is outside the iml-nrm-bits-3-4-only mask 0x18 */
    {"iml2-bit0", UINT32_C(0x00150104), UINT32_C(0xA05F6910), UINT32_C(0x00000001), 8U}, /* addr-iml2-nrm; derived: bit 0 is outside the iml-nrm-bits-3-4-only mask 0x18 */
    {"iml4-bit31", UINT32_C(0x00150104), UINT32_C(0xA05F6920), UINT32_C(0x80000000), 8U}, /* addr-iml4-nrm; derived: bit 31 is outside the iml-nrm-bits-3-4-only mask 0x18 */
    {"line-above-vcount", UINT32_C(0x00150258), UINT32_C(0xA05F6930), UINT32_C(0x00000008), 5U}, /* derived: in line 0x258 is 600, above vcount 524 of guest-load-vga */
    {"different-load", UINT32_C(0x00150104), UINT32_C(0xA05F80D8), UINT32_C(0x020B0359), 8U}, /* addr-spg-load; derived: vcount 0x20B is 523, not 524 */
    {"status-write", UINT32_C(0x00150104), UINT32_C(0xA05F810C), UINT32_C(0x00000000), 8U} /* addr-spg-status; SPG_STATUS has no write the Core accepts */
};

static int same_snapshot(const db_snapshot *a, const db_snapshot *b) {
    return memcmp(a->gpr, b->gpr, sizeof(a->gpr)) == 0 && a->pc == b->pc && a->loaded == b->loaded && a->retired == b->retired &&
           a->pending_branch == b->pending_branch && a->branch_target == b->branch_target && a->t == b->t;
}

/* The negative guest is clocked: the prologue retires first, so every retired count and every guest PC of a row is the guest-relative
 * value plus the prologue (old value plus the 4-instruction clock prologue; the PC moves by 8 bytes). */
static int group_negatives(void) {
    for (size_t i = 0U; i < sizeof(neg_rows) / sizeof(neg_rows[0]); ++i) {
        const neg_row *row = &neg_rows[i];
        const uint64_t retired = (uint64_t)row->store_index + SUITE_PROLOGUE_RETIRED;
        const uint32_t store_pc = SUITE_ENTRY + SUITE_PROLOGUE_BYTES + 2U * row->store_index;
        db_machine *machine = NULL;
        patch patches[3];
        db_snapshot before, after;
        db_run_result result;
        uint8_t ram_before[64], ram_after[64];
        current_row = row->name;
        patches[0].index = 16U; patches[0].value = row->pair; patches[0].wide = 1;
        patches[1].index = 20U; patches[1].value = row->address; patches[1].wide = 1;
        patches[2].index = 22U; patches[2].value = row->value; patches[2].wide = 1;
        CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
        CHECK(load_words_clocked(machine, suite_neg_words, sizeof(suite_neg_words) / sizeof(suite_neg_words[0]), patches, 3U));
        CHECK(run_to(machine, retired) == 0); /* every earlier instruction retired */
        CHECK(db_inspect(machine, &before) == DB_OK && before.retired == retired);
        CHECK(before.pc == store_pc);
        CHECK(db_read_memory(machine, SUITE_MAILBOX, ram_before, sizeof(ram_before)) == DB_OK);
        CHECK(db_run(machine, 10U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE);
        CHECK(result.retired == 0U && result.cumulative_retired == retired);
        CHECK(result.pc == store_pc);
        CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));
        CHECK(db_read_memory(machine, SUITE_MAILBOX, ram_after, sizeof(ram_after)) == DB_OK);
        CHECK(memcmp(ram_before, ram_after, sizeof(ram_before)) == 0);
        CHECK(db_run(machine, 10U, &result) == DB_OK && result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U); /* refused again */
        CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));
        db_destroy(machine);
    }
    return 0;
}

/* The stop table of the Holly slice. Every row names one guest of up to four accesses (stores and loads of the width given) and the
 * stop the last of them ends with; the rows are the rows of the stop table fixture (same ids, same steps, same stops). A refusal row
 * asserts the stop, the fault address, the retired count and the PC of the refused instruction, that the snapshot and every readable
 * memory region are unchanged, and that the same refusal comes again. An accepted row runs the guest to its park loop and asserts its
 * stated effect. A CLOCKED row first retires the clock prologue (bit 23 of the display control word set); an UNCLOCKED row does not; a
 * LATCHED row is clocked and starts the schedule of pair A first, spins until both vblank bits are latched and ends with a load of
 * ISTNRM. */
#define SUITE_SCENE_PROFILE "dreamcast-direct-load-scene"
#define SUITE_PROGRAM_PROFILE "dreamcast-direct-load-program"
#define SUITE_DIAGNOSTIC_PROFILE "dreamcast-direct-load-diagnostic"
#define STOP_CLOCKED 0U
#define STOP_UNCLOCKED 1U
#define STOP_LATCHED 2U
#define STOP_VGA_CTRL 3U /* clocked, with the prologue display control literal replaced by SCAN_VGA_CTRL */
#define SCAN_VGA_CTRL UINT32_C(0x00800001) /* scanout-vga-fb-r-ctrl-low */
#define STOP_SLOTS 4U
#define STOP_SLOT_WORDS 6U
#define STOP_POOL_WORD 26U /* the literal pool of the stops guest starts at word 26 */
#define STOP_PARK_WORD 24U /* the park loop follows the four slots */
#define STOP_SPIN_LATCH UINT32_C(900000) /* derived: 1,800,001 instructions after the SPG_LOAD store, past the in event 1,652,445 after the anchor of pair A */
#define STOP_PAIR_A UINT32_C(0x00150104) /* guest-vint-pair-a */
#define STOP_LOAD_VGA UINT32_C(0x020C0359) /* guest-load-vga */
#define STOP_VINT_ADDRESS UINT32_C(0xA05F80CC) /* addr-spg-vblank-int */
#define STOP_LOAD_ADDRESS UINT32_C(0xA05F80D8) /* addr-spg-load */
#define STOP_LOAD_SENTINEL UINT32_C(0xA5A5C3C3) /* derived: the value r7 holds before a load slot, so a load that returned zero is told from a load that did not run */
#define STOP_REGION_ENTRY 128U
#define STOP_REGION_SMALL 64U

typedef struct stop_access {
    unsigned load; /* 1: a load into r7, 0: a store of the value */
    unsigned width; /* bytes; zero ends the step list */
    uint32_t address;
    uint32_t value;
} stop_access;

typedef struct stop_row {
    const char *id;
    const char *profile;
    unsigned mode;
    db_stop stop; /* DB_STOP_BUDGET: the guest reaches its park loop */
    int stop_step; /* index of the refused step, or -1 */
    unsigned has_effect;
    uint32_t effect; /* r7 once the park loop is reached */
    stop_access steps[STOP_SLOTS];
} stop_row;

#define ST(address, width, value) {0U, (width), UINT32_C(address), UINT32_C(value)}
#define LD(address, width) {1U, (width), UINT32_C(address), 0U}
#define FX_NONE 0U, 0U
#define FX(value) 1U, UINT32_C(value)

static const stop_row stops_rows[] = {
    {"iml6-bit5", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, FX_NONE, {ST(0xA05F6930, 4, 0x00000020)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 0 (iml-nrm-bits-3-4-only) */
    {"iml2-bit5", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, FX_NONE, {ST(0xA05F6910, 4, 0x00000020)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 0 (iml-nrm-bits-3-4-only) */
    {"iml4-bit5", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, FX_NONE, {ST(0xA05F6920, 4, 0x00000020)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 0 (iml-nrm-bits-3-4-only) */
    {"iml2-bit0", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, FX_NONE, {ST(0xA05F6910, 4, 0x00000001)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 0 (iml-nrm-bits-3-4-only) */
    {"iml4-bit31", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, FX_NONE, {ST(0xA05F6920, 4, 0x80000000)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 0 (iml-nrm-bits-3-4-only) */
    {"status-write", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, FX_NONE, {ST(0xA05F810C, 4, 0x020C0359)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 0 (addr-spg-status) */
    {"different-load-running", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 2, FX_NONE, {ST(0xA05F80CC, 4, 0x00150104), ST(0xA05F80D8, 4, 0x020C0359), ST(0xA05F80D8, 4, 0x020B0359)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 2 (addr-spg-load) */
    {"different-vint-running", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 2, FX_NONE, {ST(0xA05F80CC, 4, 0x00150104), ST(0xA05F80D8, 4, 0x020C0359), ST(0xA05F80CC, 4, 0x00150208)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 2 (addr-spg-vblank-int) */
    {"stray-load-bits", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, FX_NONE, {ST(0xA05F80D8, 4, 0x060C0359)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 0 (load-field-vcount-high) */
    {"stray-vint-bits", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 0, FX_NONE, {ST(0xA05F80CC, 4, 0x04150104)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 0 (vint-field-out-high) */
    {"line-above-vcount", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 1, FX_NONE, {ST(0xA05F80CC, 4, 0x00150258), ST(0xA05F80D8, 4, 0x020C0359)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 1 (guest-load-vga) */
    {"pal-vint-line-623", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 1, FX_NONE, {ST(0xA05F80CC, 4, 0x0015026F), ST(0xA05F80D8, 4, 0x020C0359)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 1 (progressive-class-vcount-524) */
    {"hblank-int-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F80C8, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 */
    {"hblank-int-load", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_LOAD_FAULT, 0, FX_NONE, {LD(0xA05F80C8, 4)}}, /* derived: stop table row, DB_STOP_LOAD_FAULT at step 0 */
    {"iml2-ext-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6914, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 */
    {"iml2-err-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6918, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 */
    {"iml4-ext-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6924, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 */
    {"iml4-err-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6928, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 */
    {"iml6-ext-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6934, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 */
    {"iml6-err-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6938, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 */
    {"istnrm-word-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6900, 2, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 (addr-istnrm) */
    {"istnrm-byte-load", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_LOAD_FAULT, 0, FX_NONE, {LD(0xA05F6900, 1)}}, /* derived: stop table row, DB_STOP_LOAD_FAULT at step 0 (addr-istnrm) */
    {"istnrm-unaligned-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6902, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 (addr-istnrm) */
    {"istnrm-unaligned-load", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_LOAD_FAULT, 0, FX_NONE, {LD(0xA05F6902, 4)}}, /* derived: stop table row, DB_STOP_LOAD_FAULT at step 0 (addr-istnrm) */
    {"spg-status-byte-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F810C, 1, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 (addr-spg-status) */
    {"spg-load-half-load", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_LOAD_FAULT, 0, FX_NONE, {LD(0xA05F80D8, 2)}}, /* derived: stop table row, DB_STOP_LOAD_FAULT at step 0 (addr-spg-load) */
    {"iml6-half-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6930, 2, 0x00000008)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 (iml-nrm-bits-3-4-only) */
    {"spg-vint-unaligned-load", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_LOAD_FAULT, 0, FX_NONE, {LD(0xA05F80CE, 4)}}, /* derived: stop table row, DB_STOP_LOAD_FAULT at step 0 (addr-spg-vblank-int) */
    {"sof2-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F8054, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 */
    {"border-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F8040, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 */
    {"spg-control-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F80D0, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 */
    {"spg-control-load", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_LOAD_FAULT, 0, FX_NONE, {LD(0xA05F80D0, 4)}}, /* derived: stop table row, DB_STOP_LOAD_FAULT at step 0 */
    {"vram-alias-store", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA4000000, 4, 0x00000000)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 */
    {"istext-write", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_BUDGET, -1, FX(0x00000000), {ST(0xA05F6904, 4, 0xFFFFFFFF), LD(0xA05F6904, 4)}}, /* derived: stop table row, accepted and run to the park loop (ist-ext-err-write-ignored) */
    {"isterr-write", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_BUDGET, -1, FX(0x00000000), {ST(0xA05F6908, 4, 0xFFFFFFFF), LD(0xA05F6908, 4)}}, /* derived: stop table row, accepted and run to the park loop (ist-ext-err-write-ignored) */
    {"istnrm-other-bits", SUITE_VIDEO_PROFILE, STOP_LATCHED, DB_STOP_BUDGET, -1, FX(0x00000018), {ST(0xA05F6900, 4, 0xFFFFFFE7)}}, /* derived: stop table row, accepted and run to the park loop (ist-write-one-clears) */
    {"load-859-columns-accepted", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_BUDGET, -1, FX_NONE, {ST(0xA05F80CC, 4, 0x001A0104), ST(0xA05F80D8, 4, 0x020C035A)}}, /* derived: stop table row, accepted and run to the park loop (guest-load-859-columns) */
    {"load-line-equal-vcount-accepted", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_BUDGET, -1, FX_NONE, {ST(0xA05F80CC, 4, 0x0015020C), ST(0xA05F80D8, 4, 0x020C0359)}}, /* derived: stop table row, accepted and run to the park loop (guest-load-vga) */
    {"pal-load-vcount-624", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 1, FX_NONE, {ST(0xA05F80CC, 4, 0x0015026F), ST(0xA05F80D8, 4, 0x0270035F)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 1 (progressive-class-vcount-524) */
    {"load-vcount-523", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 1, FX_NONE, {ST(0xA05F80CC, 4, 0x00150104), ST(0xA05F80D8, 4, 0x020B0359)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 1 (progressive-class-vcount-524) */
    {"load-clock-never-written", SUITE_VIDEO_PROFILE, STOP_UNCLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 1, FX_NONE, {ST(0xA05F80CC, 4, 0x00150104), ST(0xA05F80D8, 4, 0x020C0359)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 1 (fb-r-ctrl-bit23-clock) */
    {"load-clock-bit-clear", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 2, FX_NONE, {ST(0xA05F8044, 4, 0x00000005), ST(0xA05F80CC, 4, 0x00150104), ST(0xA05F80D8, 4, 0x020C0359)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 2 (fb-r-ctrl-bit23-clock) */
    {"clock-bit-cleared-running", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_UNSUPPORTED_OPCODE, 3, FX_NONE, {ST(0xA05F8044, 4, 0x00800005), ST(0xA05F80CC, 4, 0x00150104), ST(0xA05F80D8, 4, 0x020C0359), ST(0xA05F8044, 4, 0x00000005)}}, /* derived: stop table row, DB_STOP_UNSUPPORTED_OPCODE at step 3 (fb-r-ctrl-bit23-clock) */
    {"clock-bit-kept-running", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_BUDGET, -1, FX_NONE, {ST(0xA05F8044, 4, 0x00800005), ST(0xA05F80CC, 4, 0x00150104), ST(0xA05F80D8, 4, 0x020C0359), ST(0xA05F8044, 4, 0x00800001)}}, /* derived: stop table row, accepted and run to the park loop (fb-r-ctrl-bit23-clock) */
    {"clock-word-rewritten-running", SUITE_VIDEO_PROFILE, STOP_CLOCKED, DB_STOP_BUDGET, -1, FX_NONE, {ST(0xA05F8044, 4, 0x00800005), ST(0xA05F80CC, 4, 0x00150104), ST(0xA05F80D8, 4, 0x020C0359), ST(0xA05F8044, 4, 0x00800005)}} /* derived: stop table row, accepted and run to the park loop (fb-r-ctrl-bit23-clock) */
};

typedef struct stop_regions {
    uint8_t entry[STOP_REGION_ENTRY];
    uint8_t mailbox[STOP_REGION_SMALL];
    uint8_t vram[STOP_REGION_SMALL];
} stop_regions;

static int profile_has_vram(const char *profile) {
    return strcmp(profile, SUITE_VIDEO_PROFILE) == 0 || strcmp(profile, SUITE_SCENE_PROFILE) == 0;
}

/* Copies the readable regions: the image area in every profile and, where the profile has them, the mailbox and the start of VRAM. */
static int read_regions(const db_machine *machine, const char *profile, stop_regions *regions) {
    memset(regions, 0, sizeof(*regions));
    CHECK(db_read_memory(machine, SUITE_ENTRY, regions->entry, sizeof(regions->entry)) == DB_OK);
    if (profile_has_vram(profile)) {
        CHECK(db_read_memory(machine, SUITE_MAILBOX, regions->mailbox, sizeof(regions->mailbox)) == DB_OK);
        CHECK(db_read_memory(machine, UINT32_C(0xA5000000), regions->vram, sizeof(regions->vram)) == DB_OK);
    }
    return 0;
}

/* The compact image of the profiles without a large RAM: the stops guest alone at the entry. */
static int load_compact(db_machine *machine, const patch *patches, size_t patch_count) {
    uint16_t words[sizeof(suite_stops_words) / sizeof(suite_stops_words[0])];
    uint8_t bytes[sizeof(suite_stops_words)];
    memcpy(words, suite_stops_words, sizeof(words));
    for (size_t i = 0U; i < patch_count; ++i) {
        words[patches[i].index] = (uint16_t)(patches[i].value & 0xffffU);
        if (patches[i].wide != 0) words[patches[i].index + 1U] = (uint16_t)(patches[i].value >> 16U);
    }
    for (size_t i = 0U; i < sizeof(words) / sizeof(words[0]); ++i) {
        bytes[2U * i] = (uint8_t)(words[i] & 0xffU);
        bytes[2U * i + 1U] = (uint8_t)(words[i] >> 8U);
    }
    return db_load(machine, bytes, sizeof(bytes), SUITE_ENTRY, SUITE_ENTRY) == DB_OK;
}

/* A refusal row of the diagnostic profile: one access, the three instructions before it retire, the access itself is refused. */
static int run_diagnostic_row(const stop_row *row) {
    const stop_access *access = &row->steps[0];
    uint16_t words[sizeof(suite_diagnostic_words) / sizeof(suite_diagnostic_words[0])];
    uint8_t bytes[sizeof(suite_diagnostic_words)];
    const uint32_t stop_pc = SUITE_ENTRY + 2U * 3U;
    db_machine *machine = NULL;
    db_snapshot before, after;
    db_run_result result;
    stop_regions ram_before, ram_after;
    current_row = row->id;
    CHECK(row->stop != DB_STOP_BUDGET && row->stop_step == 0 && access->width == 4U && row->steps[1].width == 0U);
    memcpy(words, suite_diagnostic_words, sizeof(words));
    words[3] = (uint16_t)(access->load != 0U ? UINT16_C(0x6762) : UINT16_C(0x2672));
    words[10] = (uint16_t)(access->address & 0xffffU);
    words[11] = (uint16_t)(access->address >> 16U);
    words[12] = (uint16_t)(access->value & 0xffffU);
    words[13] = (uint16_t)(access->value >> 16U);
    for (size_t i = 0U; i < sizeof(words) / sizeof(words[0]); ++i) {
        bytes[2U * i] = (uint8_t)(words[i] & 0xffU);
        bytes[2U * i + 1U] = (uint8_t)(words[i] >> 8U);
    }
    CHECK(db_create(row->profile, &machine) == DB_OK && machine != NULL);
    CHECK(db_load(machine, bytes, sizeof(bytes), SUITE_ENTRY, SUITE_ENTRY) == DB_OK);
    CHECK(run_to(machine, 3U) == 0);
    CHECK(db_inspect(machine, &before) == DB_OK && before.retired == 3U && before.pc == stop_pc);
    CHECK(read_regions(machine, row->profile, &ram_before) == 0);
    CHECK(db_run(machine, 10U, &result) == DB_OK);
    CHECK(result.stop == row->stop && result.fault_address == access->address);
    CHECK(result.retired == 0U && result.cumulative_retired == 3U && result.pc == stop_pc);
    CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));
    CHECK(read_regions(machine, row->profile, &ram_after) == 0);
    CHECK(memcmp(&ram_before, &ram_after, sizeof(ram_before)) == 0);
    CHECK(db_run(machine, 10U, &result) == DB_OK && result.stop == row->stop && result.retired == 0U && result.pc == stop_pc); /* refused again */
    CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));
    db_destroy(machine);
    return 0;
}

typedef int (*stop_park_hook)(db_machine *machine);

static int run_stop_row_hook(const stop_row *row, stop_park_hook hook) {
    stop_access slots[STOP_SLOTS];
    uint32_t spins[STOP_SLOTS];
    patch patches[STOP_SLOTS * STOP_SLOT_WORDS + 4U];
    size_t patch_count = 0U;
    unsigned used = 0U, prelude = 0U, own = 0U;
    const int video = strcmp(row->profile, SUITE_VIDEO_PROFILE) == 0;
    if (strcmp(row->profile, SUITE_DIAGNOSTIC_PROFILE) == 0) return run_diagnostic_row(row);
    memset(slots, 0, sizeof(slots));
    for (unsigned i = 0U; i < STOP_SLOTS; ++i) spins[i] = 1U;
    while (own < STOP_SLOTS && row->steps[own].width != 0U) ++own;
    if (row->mode == STOP_LATCHED) {
        const stop_access vint = ST(0xA05F80CC, 4, 0x00150104);
        const stop_access load = ST(0xA05F80D8, 4, 0x020C0359);
        const stop_access observer = LD(0xA05F6900, 4);
        CHECK(own + 3U <= STOP_SLOTS);
        slots[0] = vint;
        slots[1] = load;
        spins[1] = STOP_SPIN_LATCH;
        prelude = 2U;
        for (unsigned i = 0U; i < own; ++i) slots[prelude + i] = row->steps[i];
        slots[prelude + own] = observer;
        used = prelude + own + 1U;
    } else {
        for (unsigned i = 0U; i < own; ++i) slots[i] = row->steps[i];
        used = own;
    }
    CHECK(used >= 1U);
    for (unsigned k = 0U; k < STOP_SLOTS; ++k) {
        if (k < used) {
            const unsigned size = slots[k].width == 1U ? 0U : slots[k].width == 2U ? 1U : 2U;
            patches[patch_count].index = STOP_POOL_WORD + STOP_SLOT_WORDS * k; patches[patch_count].value = slots[k].address; patches[patch_count++].wide = 1;
            patches[patch_count].index = STOP_POOL_WORD + STOP_SLOT_WORDS * k + 2U; patches[patch_count].value = slots[k].load != 0U ? STOP_LOAD_SENTINEL : slots[k].value; patches[patch_count++].wide = 1;
            patches[patch_count].index = STOP_POOL_WORD + STOP_SLOT_WORDS * k + 4U; patches[patch_count].value = spins[k]; patches[patch_count++].wide = 1;
            patches[patch_count].index = STOP_SLOT_WORDS * k + 2U; patches[patch_count].value = (slots[k].load != 0U ? UINT32_C(0x6760) : UINT32_C(0x2670)) + size;
            patches[patch_count++].wide = 0;
        } else {
            for (unsigned w = 0U; w < STOP_SLOT_WORDS; ++w) {
                patches[patch_count].index = STOP_SLOT_WORDS * k + w; patches[patch_count].value = UINT32_C(0x0009); patches[patch_count++].wide = 0;
            }
        }
    }
    if (row->mode == STOP_VGA_CTRL) { /* the low halfword of the prologue value, a guest-relative index from the guest base */
        patches[patch_count].index = SUITE_CLOCK_LITERAL_WORD + 2U - SUITE_PROLOGUE_WORDS;
        patches[patch_count].value = SCAN_VGA_CTRL & UINT32_C(0xFFFF); patches[patch_count++].wide = 0;
    }
    CHECK(patch_count <= sizeof(patches) / sizeof(patches[0]));
    {
        db_machine *machine = NULL;
        const unsigned clocked = video && row->mode != STOP_UNCLOCKED ? 1U : 0U;
        const uint64_t base = clocked != 0U ? SUITE_PROLOGUE_RETIRED : 0U;
        const uint32_t base_bytes = clocked != 0U ? SUITE_PROLOGUE_BYTES : 0U;
        current_row = row->id;
        CHECK(db_create(row->profile, &machine) == DB_OK && machine != NULL);
        if (video) {
            CHECK(load_image_with(machine, suite_stops_words, sizeof(suite_stops_words) / sizeof(suite_stops_words[0]), suite_handler_words,
                                  sizeof(suite_handler_words) / sizeof(suite_handler_words[0]), patches, patch_count, (int)clocked));
        } else {
            CHECK(load_compact(machine, patches, patch_count));
        }
        if (row->stop == DB_STOP_BUDGET) {
            const uint64_t total = base + (uint64_t)STOP_SLOTS * STOP_SLOT_WORDS + (row->mode == STOP_LATCHED ? 2U * (STOP_SPIN_LATCH - 1U) : 0U);
            db_snapshot park;
            db_run_result result;
            CHECK(row->stop_step < 0);
            CHECK(run_to(machine, total) == 0);
            CHECK(db_inspect(machine, &park) == DB_OK && park.retired == total);
            CHECK(park.pc == SUITE_ENTRY + base_bytes + 2U * STOP_PARK_WORD);
            if (row->has_effect != 0U) CHECK(park.gpr[7] == row->effect);
            if (hook != NULL) CHECK(hook(machine) == 0);
            CHECK(db_run(machine, 10U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 10U);
        } else {
            const unsigned slot = prelude + (unsigned)row->stop_step;
            const uint64_t retired = base + (uint64_t)STOP_SLOT_WORDS * slot + 2U;
            const uint32_t stop_pc = SUITE_ENTRY + base_bytes + 2U * (STOP_SLOT_WORDS * slot + 2U);
            db_snapshot before, after;
            db_run_result result;
            stop_regions ram_before, ram_after;
            CHECK(row->stop_step >= 0 && (unsigned)row->stop_step < own);
            CHECK(run_to(machine, retired) == 0); /* every earlier instruction retired */
            CHECK(db_inspect(machine, &before) == DB_OK && before.retired == retired);
            CHECK(before.pc == stop_pc);
            CHECK(read_regions(machine, row->profile, &ram_before) == 0);
            CHECK(db_run(machine, 10U, &result) == DB_OK);
            CHECK(result.stop == row->stop);
            CHECK(result.fault_address == row->steps[row->stop_step].address);
            CHECK(result.retired == 0U && result.cumulative_retired == retired);
            CHECK(result.pc == stop_pc);
            CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));
            CHECK(read_regions(machine, row->profile, &ram_after) == 0);
            CHECK(memcmp(&ram_before, &ram_after, sizeof(ram_before)) == 0);
            CHECK(db_run(machine, 10U, &result) == DB_OK && result.stop == row->stop && result.retired == 0U && result.pc == stop_pc); /* refused again */
            CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));
        }
        db_destroy(machine);
    }
    return 0;
}

static int run_stop_row(const stop_row *row) {
    return run_stop_row_hook(row, NULL);
}

static int run_stop_rows(const stop_row *rows, size_t count) {
    for (size_t i = 0U; i < count; ++i)
        if (run_stop_row(&rows[i]) != 0) return 1;
    return 0;
}

static int group_stops(void) {
    return run_stop_rows(stops_rows, sizeof(stops_rows) / sizeof(stops_rows[0]));
}

/* The older profiles hold no Holly word: the same words resolve to nothing there and end as load and store faults. */
static const stop_row profiles_rows[] = {
    {"scene-istnrm-store", SUITE_SCENE_PROFILE, STOP_UNCLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6900, 4, 0x00000008)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 (addr-istnrm) */
    {"scene-status-load", SUITE_SCENE_PROFILE, STOP_UNCLOCKED, DB_STOP_LOAD_FAULT, 0, FX_NONE, {LD(0xA05F810C, 4)}}, /* derived: stop table row, DB_STOP_LOAD_FAULT at step 0 (addr-spg-status) */
    {"program-istnrm-store", SUITE_PROGRAM_PROFILE, STOP_UNCLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6900, 4, 0x00000008)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 (addr-istnrm) */
    {"program-status-load", SUITE_PROGRAM_PROFILE, STOP_UNCLOCKED, DB_STOP_LOAD_FAULT, 0, FX_NONE, {LD(0xA05F810C, 4)}}, /* derived: stop table row, DB_STOP_LOAD_FAULT at step 0 (addr-spg-status) */
    {"diagnostic-istnrm-store", SUITE_DIAGNOSTIC_PROFILE, STOP_UNCLOCKED, DB_STOP_STORE_FAULT, 0, FX_NONE, {ST(0xA05F6900, 4, 0x00000008)}}, /* derived: stop table row, DB_STOP_STORE_FAULT at step 0 (addr-istnrm) */
    {"diagnostic-status-load", SUITE_DIAGNOSTIC_PROFILE, STOP_UNCLOCKED, DB_STOP_LOAD_FAULT, 0, FX_NONE, {LD(0xA05F810C, 4)}} /* derived: stop table row, DB_STOP_LOAD_FAULT at step 0 (addr-spg-status) */
};

static int group_profiles(void) {
    return run_stop_rows(profiles_rows, sizeof(profiles_rows) / sizeof(profiles_rows[0]));
}

/* ---- Group: scanout. A clocked video-profile guest holds the display control word with bit 23 set (the 27 MHz clock) and the
 * copy reads the 320x240 RGB565 frame or the 640x480 RGB555 frame by named row; the scene profile keeps its exact tuple check
 * and refuses the same words. The decoder below is written here, apart from the Core, and compares channels with literals. ---- */
#define SCAN_FRAME_BYTES UINT32_C(153600) /* derived: 320 x 240 pixels of 2 bytes */
#define SCAN_LAST_PIXELS UINT32_C(0x257FC) /* derived: the last two pixels of the frame, 153,600 - 4 */
#define SCAN_VGA_BYTES UINT32_C(614400) /* derived: 640 x 480 pixels of 2 bytes */
#define SCAN_VGA_LAST UINT32_C(0x95FFC) /* derived: the last two pixels of the frame, 614,400 - 4 */
#define SCAN_VGA_FIT UINT32_C(0x76A000) /* derived: 0x800000 of VRAM less 614,400 bytes (0x96000), the last offset that fits */
#define SCAN_FILL 0xA5U /* derived: the byte the output buffer holds before a refused copy */

static uint8_t scan_frame[SCAN_VGA_BYTES];

static int scan_check_frame(db_machine *machine) {
    db_framebuffer_snapshot meta;
    memset(scan_frame, 0, sizeof(scan_frame));
    CHECK(db_copy_framebuffer(machine, scan_frame, SCAN_FRAME_BYTES, &meta) == DB_OK);
    CHECK(meta.width == 320U && meta.height == 240U && meta.stride_bytes == 640U);
    CHECK(meta.format == DB_PIXEL_FORMAT_RGB565_LE && meta.length_bytes == SCAN_FRAME_BYTES && meta.valid == 1U);
    CHECK(scan_frame[0] == 0x34U && scan_frame[1] == 0x12U && scan_frame[2] == 0xE0U && scan_frame[3] == 0x07U); /* 0x1234, 0x07E0 */
    CHECK(scan_frame[SCAN_LAST_PIXELS] == 0xE0U && scan_frame[SCAN_LAST_PIXELS + 1U] == 0x03U); /* 0x03E0 */
    CHECK(scan_frame[SCAN_LAST_PIXELS + 2U] == 0x00U && scan_frame[SCAN_LAST_PIXELS + 3U] == 0xF8U); /* 0xF800 */
    return 0;
}

static int scan_check_vga(db_machine *machine) {
    db_framebuffer_snapshot meta;
    memset(scan_frame, 0, sizeof(scan_frame));
    CHECK(db_copy_framebuffer(machine, scan_frame, SCAN_VGA_BYTES, &meta) == DB_OK);
    CHECK(meta.width == 640U && meta.height == 480U && meta.stride_bytes == 1280U);
    CHECK(meta.format == DB_PIXEL_FORMAT_RGB555_LE && meta.length_bytes == SCAN_VGA_BYTES && meta.valid == 1U);
    CHECK(scan_frame[0] == 0x34U && scan_frame[1] == 0x12U && scan_frame[2] == 0xE0U && scan_frame[3] == 0x07U); /* 0x1234, 0x07E0 */
    CHECK(scan_frame[SCAN_VGA_LAST] == 0xE0U && scan_frame[SCAN_VGA_LAST + 1U] == 0x03U); /* 0x03E0 */
    CHECK(scan_frame[SCAN_VGA_LAST + 2U] == 0x00U && scan_frame[SCAN_VGA_LAST + 3U] == 0xF8U); /* 0xF800 */
    return 0;
}

/* Channels of 0x1234, 0x07E0, 0x03E0 and 0xF800 at rows 1 and 2 with different columns, written by hand: red, green, blue and the
 * top bit, for the 16-bit format (index 0) and the 15-bit format (index 1). 0x07E0 is green 63 in one and red 1, green 31 in the other. */
typedef struct scan_probe {
    unsigned row, col;
    unsigned expect[2][4];
} scan_probe;

static const scan_probe scan_probes[] = {
    {1U, 4U, {{2U, 17U, 20U, 0U}, {4U, 17U, 20U, 0U}}}, /* derived: 0x1234 by hand */
    {1U, 5U, {{0U, 63U, 0U, 0U}, {1U, 31U, 0U, 0U}}}, /* derived: 0x07E0 by hand */
    {2U, 50U, {{0U, 31U, 0U, 0U}, {0U, 31U, 0U, 0U}}}, /* derived: 0x03E0 by hand */
    {2U, 51U, {{31U, 0U, 0U, 0U}, {30U, 0U, 0U, 1U}}} /* derived: 0xF800 by hand */
};

/* Decodes by the reported format: red 15:11, green 10:5, blue 4:0; or top bit 15, red 14:10, green 9:5, blue 4:0. */
static void scan_decode(uint32_t format, uint16_t pixel, unsigned out[4]) {
    if (format == DB_PIXEL_FORMAT_RGB565_LE) {
        out[0] = (pixel >> 11U) & 31U; out[1] = (pixel >> 5U) & 63U; out[2] = pixel & 31U; out[3] = 0U;
    } else {
        out[0] = (pixel >> 10U) & 31U; out[1] = (pixel >> 5U) & 31U; out[2] = pixel & 31U; out[3] = (unsigned)(pixel >> 15U);
    }
}

static int scan_check_decode(db_machine *machine, uint32_t width, uint32_t height, uint32_t format) {
    db_framebuffer_snapshot meta;
    memset(scan_frame, 0, sizeof(scan_frame));
    CHECK(db_copy_framebuffer(machine, scan_frame, sizeof(scan_frame), &meta) == DB_OK);
    CHECK(meta.width == width && meta.height == height && meta.stride_bytes == 2U * width && meta.format == format);
    for (size_t i = 0U; i < sizeof(scan_probes) / sizeof(scan_probes[0]); ++i) {
        const size_t at = (size_t)scan_probes[i].row * meta.stride_bytes + 2U * (size_t)scan_probes[i].col;
        unsigned got[4];
        scan_decode(meta.format, (uint16_t)(scan_frame[at] | (scan_frame[at + 1U] << 8U)), got);
        CHECK(memcmp(got, scan_probes[i].expect[meta.format == DB_PIXEL_FORMAT_RGB565_LE ? 0 : 1], sizeof(got)) == 0);
    }
    return 0;
}

static int scan_check_qvga_decode(db_machine *machine) { return scan_check_decode(machine, 320U, 240U, DB_PIXEL_FORMAT_RGB565_LE); }
static int scan_check_vga_decode(db_machine *machine) { return scan_check_decode(machine, 640U, 480U, DB_PIXEL_FORMAT_RGB555_LE); }

/* A refused copy returns the status and leaves every byte of the caller buffer as it was. */
static int scan_check_status(db_machine *machine, size_t capacity, db_status expected) {
    db_framebuffer_snapshot meta;
    memset(scan_frame, (int)SCAN_FILL, sizeof(scan_frame));
    CHECK(db_copy_framebuffer(machine, scan_frame, capacity, &meta) == expected);
    for (size_t i = 0U; i < sizeof(scan_frame); ++i) CHECK(scan_frame[i] == SCAN_FILL);
    return 0;
}

static int scan_check_refused(db_machine *machine) { return scan_check_status(machine, sizeof(scan_frame), DB_UNSUPPORTED); }
static int scan_check_capacity(db_machine *machine) { return scan_check_status(machine, SCAN_VGA_BYTES - 1U, DB_RESOURCE_EXHAUSTED); }

static int scan_check_fit(db_machine *machine) {
    db_framebuffer_snapshot meta;
    CHECK(db_copy_framebuffer(machine, scan_frame, SCAN_VGA_BYTES, &meta) == DB_OK && meta.vram_offset == SCAN_VGA_FIT);
    return 0;
}

#define SCAN_ROW(id, profile, mode, hook, ...) do { \
    static const stop_row scan_row = {(id), (profile), (mode), DB_STOP_BUDGET, -1, FX_NONE, {__VA_ARGS__}}; \
    if (run_stop_row_hook(&scan_row, (hook)) != 0) return 1; \
} while (0)

static int group_scanout(void) {
    /* derived: the clock prologue holds 0x00800005 (0x00800001 in the VGA mode); steps set the write control and the size, then two long stores of two halfwords each */
    SCAN_ROW("rgb565-clocked-copy", SUITE_VIDEO_PROFILE, STOP_CLOCKED, scan_check_frame, ST(0xA05F8048, 4, 0x00000009), ST(0xA05F805C, 4, 0x0013BC9F), ST(0xA5000000, 4, 0x07E01234), ST(0xA50257FC, 4, 0xF80003E0));
    SCAN_ROW("rgb565-decode", SUITE_VIDEO_PROFILE, STOP_CLOCKED, scan_check_qvga_decode, ST(0xA05F8048, 4, 0x00000009), ST(0xA05F805C, 4, 0x0013BC9F), ST(0xA5000288, 4, 0x07E01234), ST(0xA5000564, 4, 0xF80003E0)); /* derived: offsets 1 x 640 + 8 and 2 x 640 + 100 */
    SCAN_ROW("vga-decode", SUITE_VIDEO_PROFILE, STOP_VGA_CTRL, scan_check_vga_decode, ST(0xA05F8048, 4, 0x00000008), ST(0xA05F805C, 4, 0x00177D3F), ST(0xA5000508, 4, 0x07E01234), ST(0xA5000A64, 4, 0xF80003E0)); /* derived: offsets 1 x 1280 + 8 and 2 x 1280 + 100 */
    SCAN_ROW("vga-copy", SUITE_VIDEO_PROFILE, STOP_VGA_CTRL, scan_check_vga, ST(0xA05F8048, 4, 0x00000008), ST(0xA05F805C, 4, 0x00177D3F), ST(0xA5000000, 4, 0x07E01234), ST(0xA5095FFC, 4, 0xF80003E0)); /* derived: FB_R_CTRL 0x00800001 from the prologue, write control 0x8, size of scanout-vga-fb-r-size; SOF1 stays 0 */
    SCAN_ROW("vga-last-fit", SUITE_VIDEO_PROFILE, STOP_VGA_CTRL, scan_check_fit, ST(0xA05F8048, 4, 0x00000008), ST(0xA05F805C, 4, 0x00177D3F), ST(0xA05F8050, 4, 0x0076A000));
    SCAN_ROW("cross-565-vga-size", SUITE_VIDEO_PROFILE, STOP_CLOCKED, scan_check_refused, ST(0xA05F8048, 4, 0x00000009), ST(0xA05F805C, 4, 0x00177D3F));
    SCAN_ROW("cross-555-qvga-size", SUITE_VIDEO_PROFILE, STOP_VGA_CTRL, scan_check_refused, ST(0xA05F8048, 4, 0x00000008), ST(0xA05F805C, 4, 0x0013BC9F));
    SCAN_ROW("format-bits-2", SUITE_VIDEO_PROFILE, STOP_CLOCKED, scan_check_refused, ST(0xA05F8044, 4, 0x00800009), ST(0xA05F8048, 4, 0x00000009), ST(0xA05F805C, 4, 0x0013BC9F)); /* derived: bits 3:2 equal to 2 */
    SCAN_ROW("format-bits-3", SUITE_VIDEO_PROFILE, STOP_CLOCKED, scan_check_refused, ST(0xA05F8044, 4, 0x0080000D), ST(0xA05F8048, 4, 0x00000009), ST(0xA05F805C, 4, 0x0013BC9F)); /* derived: bits 3:2 equal to 3 */
    SCAN_ROW("sof1-unaligned", SUITE_VIDEO_PROFILE, STOP_CLOCKED, scan_check_refused, ST(0xA05F8048, 4, 0x00000009), ST(0xA05F805C, 4, 0x0013BC9F), ST(0xA05F8050, 4, 0x00000002));
    SCAN_ROW("sof1-beyond-vram", SUITE_VIDEO_PROFILE, STOP_VGA_CTRL, scan_check_refused, ST(0xA05F8048, 4, 0x00000008), ST(0xA05F805C, 4, 0x00177D3F), ST(0xA05F8050, 4, 0x0076A004)); /* derived: the last offset that fits plus 4 */
    SCAN_ROW("capacity-short", SUITE_VIDEO_PROFILE, STOP_VGA_CTRL, scan_check_capacity, ST(0xA05F8048, 4, 0x00000008), ST(0xA05F805C, 4, 0x00177D3F));
    SCAN_ROW("scene-clocked-refused", SUITE_SCENE_PROFILE, STOP_UNCLOCKED, scan_check_refused, ST(0xA05F8044, 4, 0x00800005), ST(0xA05F8048, 4, 0x00000009), ST(0xA05F805C, 4, 0x0013BC9F));
    SCAN_ROW("scene-refuses-vga", SUITE_SCENE_PROFILE, STOP_UNCLOCKED, scan_check_refused, ST(0xA05F8044, 4, 0x00000001), ST(0xA05F8048, 4, 0x00000008), ST(0xA05F805C, 4, 0x00177D3F));
    return 0;
}

/* ---- Group: video-timer. A clocked video-profile guest also programs TMU0 (reload and counter 0xFFFFFFFF, TCR0 0, TSTR 1) and the
 * level-6 handler reads TCNT0 at a fixed instruction offset after each entry and stores the value in a per-entry mailbox slot. The
 * entry instants are found by bisecting run budgets on fresh instances, and each stored TCNT0 is compared with the declared timer
 * model: 0xFFFFFFFF less floor((index - anchor) / divisor), the anchor one past the TSTR store, 16 retired instructions a count at
 * TPSC 0. A TPSC 1 image must fail the same equality and match the 64-instruction divisor. The guest is hand-assembled like the
 * others: the main program is words 0 to 31 and its literal pool follows; the handler is at the vector. ---- */

/* Main program: VBR, the display control word with bit 23, IML6 bit 3, ISTNRM clear, pair A and LOAD (the 17th instruction), then TMU0:
 * TCOR0 and TCNT0 all ones, TCR0 from the pool (0), TSTR 1 (main word 27), then SR with IMASK 0 and a spin. */
static const uint16_t suite_vtimer_words[] = {
    UINT16_C(0xD80F), /* core:mov-l-pcrel | mov.l .+64,r8 */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */
    UINT16_C(0xD90F), /* core:mov-l-pcrel | mov.l .+64,r9 */
    UINT16_C(0xD110), /* core:mov-l-pcrel | mov.l .+66,r1 */
    UINT16_C(0x2912), /* core:mov-l-store | mov.l r1,@r9 */
    UINT16_C(0xDA10), /* core:mov-l-pcrel | mov.l .+66,r10 */
    UINT16_C(0xD110), /* core:mov-l-pcrel | mov.l .+68,r1 */
    UINT16_C(0x2A12), /* core:mov-l-store | mov.l r1,@r10 */
    UINT16_C(0xDB10), /* core:mov-l-pcrel | mov.l .+68,r11 */
    UINT16_C(0xD211), /* core:mov-l-pcrel | mov.l .+70,r2 */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */
    UINT16_C(0xDC11), /* core:mov-l-pcrel | mov.l .+70,r12 */
    UINT16_C(0xD311), /* core:mov-l-pcrel | mov.l .+72,r3 */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */
    UINT16_C(0xDD11), /* core:mov-l-pcrel | mov.l .+72,r13 */
    UINT16_C(0xD412), /* core:mov-l-pcrel | mov.l .+74,r4 */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */
    UINT16_C(0xD512), /* core:mov-l-pcrel | mov.l .+74,r5 */
    UINT16_C(0xD612), /* core:mov-l-pcrel | mov.l .+76,r6 */
    UINT16_C(0x2562), /* core:mov-l-store | mov.l r6,@r5 */
    UINT16_C(0xD512), /* core:mov-l-pcrel | mov.l .+76,r5 */
    UINT16_C(0x2562), /* core:mov-l-store | mov.l r6,@r5 */
    UINT16_C(0xD512), /* core:mov-l-pcrel | mov.l .+76,r5 */
    UINT16_C(0xD713), /* core:mov-l-pcrel | mov.l .+78,r7 */
    UINT16_C(0x2571), /* core:mov-w-store | mov.w r7,@r5 */
    UINT16_C(0xD513), /* core:mov-l-pcrel | mov.l .+78,r5 */
    UINT16_C(0xE701), /* core:mov-imm | mov #1,r7 */
    UINT16_C(0x2570), /* core:mov-b-store | mov.b r7,@r5 */
    UINT16_C(0xD512), /* core:mov-l-pcrel | mov.l .+76,r5 */
    UINT16_C(0x450E), /* ldc-sr | ldc r5,sr */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xFE00), /* data:vbr-lo | .word 0xFE00 */
    UINT16_C(0x8C00), /* data:vbr-hi | .word 0x8C00 */ /* VBR value */
    UINT16_C(0x8044), /* data:fb-r-ctrl-address-lo | .word 0x8044 */
    UINT16_C(0xA05F), /* data:fb-r-ctrl-address-hi | .word 0xA05F */ /* FB_R_CTRL address */
    UINT16_C(0x0005), /* data:fb-r-ctrl-value-lo | .word 0x0005 */
    UINT16_C(0x0080), /* data:fb-r-ctrl-value-hi | .word 0x0080 */ /* bit 23 set, guest-fb-r-ctrl-store */
    UINT16_C(0x6930), /* data:iml6-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:iml6-address-hi | .word 0xA05F */ /* IML6 NRM address */
    UINT16_C(0x0008), /* data:iml6-value-lo | .word 0x0008 */
    UINT16_C(0x0000), /* data:iml6-value-hi | .word 0x0000 */ /* guest-iml6-bit3 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */ /* ISTNRM address */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */ /* guest-ist-clear-both */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */ /* SPG_VBLANK_INT address */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */ /* guest-vint-pair-a, out 21 in 260 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */ /* SPG_LOAD address */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */ /* guest-load-vga, hcount 857 vcount 524 */
    UINT16_C(0x0008), /* data:tcor0-address-lo | .word 0x0008 */
    UINT16_C(0xFFD8), /* data:tcor0-address-hi | .word 0xFFD8 */ /* TCOR0 address */
    UINT16_C(0xFFFF), /* data:timer-ones-lo | .word 0xFFFF */
    UINT16_C(0xFFFF), /* data:timer-ones-hi | .word 0xFFFF */ /* TCOR0 and TCNT0 value */
    UINT16_C(0x000C), /* data:tcnt0-address-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:tcnt0-address-hi | .word 0xFFD8 */ /* TCNT0 address */
    UINT16_C(0x0010), /* data:tcr0-address-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:tcr0-address-hi | .word 0xFFD8 */ /* TCR0 address */
    UINT16_C(0x0000), /* data:tcr0-value-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:tcr0-value-hi | .word 0x0000 */ /* TCR0 value, TPSC 0, the patched datum */
    UINT16_C(0x0004), /* data:tstr-address-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:tstr-address-hi | .word 0xFFD8 */ /* TSTR address */
    UINT16_C(0x0000), /* data:sr-md1-lo | .word 0x0000 */
    UINT16_C(0x4000)  /* data:sr-md1-hi | .word 0x4000 */ /* MD 1, RB 0, BL 0, IMASK 0 */
};

/* Handler: the TCNT0 load is the second instruction; the mailbox slot is word 2 plus the entry count; the counter store is the
 * fourteenth instruction, after which the handler returns. Bank 1 registers r0 to r6 only. */
static const uint16_t suite_vtimer_handler_words[] = {
    UINT16_C(0xD007), /* core:mov-l-pcrel | mov.l .+32,r0 */ /* TCNT0 address */
    UINT16_C(0x6102), /* core:mov-l-load | mov.l @r0,r1 */ /* the TCNT0 load, handler instruction 1 */
    UINT16_C(0xD207), /* core:mov-l-pcrel | mov.l .+32,r2 */ /* mailbox address */
    UINT16_C(0x6322), /* core:mov-l-load | mov.l @r2,r3 */ /* the counter before this entry */
    UINT16_C(0x6422), /* core:mov-l-load | mov.l @r2,r4 */ /* the same counter, to build the slot address */
    UINT16_C(0x344C), /* core:add | add r4,r4 */ /* twice the count */
    UINT16_C(0x344C), /* core:add | add r4,r4 */ /* four times the count */
    UINT16_C(0x342C), /* core:add | add r2,r4 */ /* the mailbox plus four times the count */
    UINT16_C(0x1412), /* core:mov-l-disp-store | mov.l r1,@(8,r4) */ /* mailbox word 2 plus the count */
    UINT16_C(0xD505), /* core:mov-l-pcrel | mov.l .+22,r5 */ /* ISTNRM address */
    UINT16_C(0xD605), /* core:mov-l-pcrel | mov.l .+24,r6 */ /* value 8 */
    UINT16_C(0x2562), /* core:mov-l-store | mov.l r6,@r5 */ /* acknowledge bit 3 */
    UINT16_C(0x7301), /* core:add-imm | add #1,r3 */
    UINT16_C(0x2232), /* core:mov-l-store | mov.l r3,@r2 */ /* the counter, handler instruction 13 */
    UINT16_C(0x002B), /* core:rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x000C), /* data:tcnt0-address-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:tcnt0-address-hi | .word 0xFFD8 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:ist-clear-bit3-lo | .word 0x0008 */
    UINT16_C(0x0000)  /* data:ist-clear-bit3-hi | .word 0x0000 */
};

#define VT_START_STORE UINT64_C(27) /* derived: the TSTR byte store is main word 27, so 27 instructions retire before it; the anchor is one more */
#define VT_TCNT_LOAD UINT64_C(1) /* derived: the TCNT0 load is handler instruction 1, so it executes at the entry index plus one */
#define VT_COUNT_STORE UINT64_C(14) /* derived: handler instruction 13 stores the counter, so 14 instructions have retired from the entry through it */
#define VT_TCR_INDEX 62U /* derived: pool entry 15 of the main array starts at word 32 plus 2 x 15 */
#define VT_FULL UINT32_C(0xFFFFFFFF) /* derived: TCOR0 and TCNT0 both loaded with all ones, the reset value of both */
#define VT_ENTRIES 3U
#define VT_WORDS 5U /* mailbox words read back: the counter, the spare word and one slot per entry */
#define VT_END UINT64_C(9000000) /* derived: after the third entry at about 8,325,800 and before the fourth at about 11,660,000 */
#define VT_BRACKET UINT64_C(64) /* derived: the entry follows its event by a few instructions of spin loop and the count store is 14 later */

typedef struct vt_row {
    unsigned entry;
    uint64_t event; /* the in event of the schedule model, retired index from the start of the image */
} vt_row;

static const vt_row vt_rows[VT_ENTRIES] = {
    {1U, UINT64_C(1652462)}, /* derived: anchor-load-store-plus-one, the LOAD store is the 17th instruction: 17 plus 1,652,445 (event-time-ceiling-integer) */
    {2U, UINT64_C(4989129)}, /* derived: 17 plus 4,989,112, the second in event of pair A (frame-period-declared) */
    {3U, UINT64_C(8325795)} /* derived: 17 plus 8,325,778, the third in event of pair A (frame-period-declared) */
};

/* A fresh instance runs to exactly the budget (in calls of at most the budget limit) and the mailbox words are read back. */
static int vt_run(const patch *patches, size_t patch_count, uint64_t budget, uint32_t words[VT_WORDS]) {
    db_machine *machine = NULL;
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_image(machine, suite_vtimer_words, sizeof(suite_vtimer_words) / sizeof(suite_vtimer_words[0]), suite_vtimer_handler_words,
                     sizeof(suite_vtimer_handler_words) / sizeof(suite_vtimer_handler_words[0]), patches, patch_count));
    CHECK(run_to(machine, budget) == 0);
    for (unsigned i = 0U; i < VT_WORDS; ++i) CHECK(word_at(machine, i, &words[i]));
    db_destroy(machine);
    return 0;
}

/* The smallest budget in (lo, hi] after which the counter has reached the entry number: the counter store of that entry has just retired. */
static int vt_first_budget(const patch *patches, size_t patch_count, unsigned entry, uint64_t lo, uint64_t hi, uint64_t *found) {
    uint32_t words[VT_WORDS];
    CHECK(vt_run(patches, patch_count, lo, words) == 0 && words[0] < entry);
    CHECK(vt_run(patches, patch_count, hi, words) == 0 && words[0] >= entry);
    while (hi - lo > 1U) {
        const uint64_t mid = lo + (hi - lo) / 2U;
        CHECK(vt_run(patches, patch_count, mid, words) == 0);
        if (words[0] >= entry) hi = mid; else lo = mid;
    }
    *found = hi;
    return 0;
}

/* The model of the declared timer: a TCNT0 read executing at retired index r, at or after the anchor, before the first underflow. */
static uint32_t vt_model(uint64_t index, uint64_t divisor) {
    return VT_FULL - (uint32_t)((index - (VT_START_STORE + 1U)) / divisor);
}

static int group_video_timer(void) {
    uint64_t entry_index[VT_ENTRIES];
    uint32_t base[VT_WORDS];
    uint32_t slow[VT_WORDS];
    patch tpsc1[1];
    tpsc1[0].index = VT_TCR_INDEX; tpsc1[0].value = 1U; tpsc1[0].wide = 0;
    current_row = "entries";
    for (unsigned k = 0U; k < VT_ENTRIES; ++k) {
        uint64_t found = 0U;
        CHECK(vt_first_budget(NULL, 0U, vt_rows[k].entry, vt_rows[k].event, vt_rows[k].event + VT_BRACKET, &found) == 0);
        entry_index[k] = found - VT_COUNT_STORE; /* the first handler instruction executes at this retired index */
        CHECK(entry_index[k] >= vt_rows[k].event && entry_index[k] <= vt_rows[k].event + 8U); /* derived: the spin loop is two instructions, so the entry follows its event by at most the loop and the slot */
    }
    current_row = "tpsc0";
    CHECK(vt_run(NULL, 0U, VT_END, base) == 0);
    CHECK(base[0] == VT_ENTRIES);
    for (unsigned k = 0U; k < VT_ENTRIES; ++k) {
        CHECK(base[2U + k] != VT_FULL); /* the counter moved: the reload and the start were accepted */
        CHECK(base[2U + k] == vt_model(entry_index[k] + VT_TCNT_LOAD, 16U));
    }
    current_row = "tpsc1-control";
    CHECK(vt_run(tpsc1, 1U, VT_END, slow) == 0);
    CHECK(slow[0] == VT_ENTRIES); /* the divisor does not move the entries */
    for (unsigned k = 0U; k < VT_ENTRIES; ++k) {
        uint32_t words[VT_WORDS];
        CHECK(slow[2U + k] != vt_model(entry_index[k] + VT_TCNT_LOAD, 16U)); /* the equality of the first divisor fails */
        CHECK(slow[2U + k] == vt_model(entry_index[k] + VT_TCNT_LOAD, 64U)); /* and the second divisor holds exactly */
        CHECK(vt_run(tpsc1, 1U, entry_index[k] + VT_COUNT_STORE, words) == 0 && words[0] == vt_rows[k].entry);
        CHECK(vt_run(tpsc1, 1U, entry_index[k] + VT_COUNT_STORE - 1U, words) == 0 && words[0] == vt_rows[k].entry - 1U);
    }
    return 0;
}

/* Counter and INTEVT words of the mailbox. */
static int counter_is(const db_machine *machine, uint32_t expected) {
    uint32_t value = 0U;
    CHECK(word_at(machine, 0U, &value) && value == expected);
    return 0;
}

static int group_latch(void) {
    db_machine *machine = NULL;
    db_snapshot snap;
    uint32_t value = 0U;
    patch spin[1];

    /* Every count and PC below is the old value plus the 4-instruction clock prologue (the PC moves by 8 bytes); the loop
     * lengths of 4 and 2 instructions are multiples of the shift, so each phase relation is unchanged.
     * Test 1: the guest polls to 0x18 with every mask zero, then stores 8 to IML6 NRM (index 19). Anchor 15 so the in
     * event is at 15 + 1,652,445 = 1,652,460; the loop loads at 19 + 4j retired; the first load at or after the event
     * is j = 413,111 at 1,652,463; the poll ends at 1,652,467 retired, where the unmask store is the next instruction. */
    current_row = "unmask";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words_clocked(machine, suite_l1_words, sizeof(suite_l1_words) / sizeof(suite_l1_words[0]), NULL, 0U));
    CHECK(run_to(machine, 1000000U) == 0);
    CHECK(counter_is(machine, 0U) == 0); /* both bits latched or not, nothing is delivered with the masks zero */
    CHECK(run_to(machine, UINT64_C(1652463) + SUITE_PROLOGUE_RETIRED) == 0);
    CHECK(counter_is(machine, 0U) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_ENTRY + SUITE_PROLOGUE_BYTES + 2U * 19U);
    CHECK(run_to(machine, UINT64_C(1652464) + SUITE_PROLOGUE_RETIRED) == 0); /* the store retires; the entry waits for the next call */
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_ENTRY + SUITE_PROLOGUE_BYTES + 2U * 20U);
    CHECK(counter_is(machine, 0U) == 0);
    CHECK(run_to(machine, UINT64_C(1652465) + SUITE_PROLOGUE_RETIRED) == 0); /* one more instruction: the first handler word, pc just past it */
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_VECTOR_ENTRY + 2U);
    CHECK(run_to(machine, UINT64_C(1652468) + SUITE_PROLOGUE_RETIRED) == 0);
    CHECK(counter_is(machine, 0U) == 0); /* derived: the counter store is the fifth handler word, at 1,652,469 plus the prologue */
    CHECK(run_to(machine, UINT64_C(1652469) + SUITE_PROLOGUE_RETIRED) == 0);
    CHECK(counter_is(machine, 1U) == 0);
    CHECK(run_to(machine, UINT64_C(1652478) + SUITE_PROLOGUE_RETIRED) == 0); /* derived: first entry is 14 instructions, 1,652,464 plus the prologue plus 14 */
    CHECK(word_at(machine, 1U, &value) && value == SUITE_INTEVT_LEVEL6);
    CHECK(run_to(machine, UINT64_C(2000000)) == 0);
    CHECK(counter_is(machine, 1U) == 0); /* the handler acknowledged bit 3, so nothing more before the next in event */
    db_destroy(machine);

    /* Test 2: no polling. Anchor 15; the spin count 3,000,000 gives two instructions a count, so the unmask store is
     * the instruction after 20 + 6,000,000 retired. The in events are at 1,652,460, 4,989,127 and 8,325,793; the store
     * lies 1,010,893 after the second and 2,325,772 before the third (retired 6,000,021 after it). */
    current_row = "absorb";
    spin[0].index = 42U; spin[0].value = 3000000U; spin[0].wide = 1;
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words_clocked(machine, suite_l2_words, sizeof(suite_l2_words) / sizeof(suite_l2_words[0]), spin, 1U));
    CHECK(run_to(machine, UINT64_C(6000016) + SUITE_PROLOGUE_RETIRED) == 0);
    CHECK(counter_is(machine, 0U) == 0); /* two events came and went while masked, nothing delivered */
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_ENTRY + SUITE_PROLOGUE_BYTES + 2U * 18U);
    CHECK(run_to(machine, UINT64_C(6000021) + SUITE_PROLOGUE_RETIRED) == 0);
    CHECK(counter_is(machine, 0U) == 0); /* derived: store retires at 6,000,017 plus the prologue, counter store is handler word 5, at 6,000,022 plus the prologue */
    CHECK(run_to(machine, UINT64_C(6000022) + SUITE_PROLOGUE_RETIRED) == 0);
    CHECK(counter_is(machine, 1U) == 0);
    CHECK(run_to(machine, UINT64_C(6000031) + SUITE_PROLOGUE_RETIRED) == 0); /* derived: 6,000,017 plus the prologue plus the 14-instruction first entry */
    CHECK(counter_is(machine, 1U) == 0); /* two latched events, one delivery */
    CHECK(run_to(machine, UINT64_C(8325788) + SUITE_PROLOGUE_RETIRED) == 0);
    CHECK(counter_is(machine, 1U) == 0); /* the instruction before the third in event at 8,325,789 plus the prologue */
    CHECK(run_to(machine, UINT64_C(8325789) + SUITE_PROLOGUE_RETIRED) == 0);
    CHECK(counter_is(machine, 1U) == 0);
    CHECK(run_to(machine, UINT64_C(8325793) + SUITE_PROLOGUE_RETIRED) == 0);
    CHECK(counter_is(machine, 1U) == 0); /* derived: the event is taken at the next call, the counter store is word 5 at 8,325,794 plus the prologue */
    CHECK(run_to(machine, UINT64_C(8325794) + SUITE_PROLOGUE_RETIRED) == 0);
    CHECK(counter_is(machine, 2U) == 0);
    CHECK(run_to(machine, UINT64_C(8325800) + SUITE_PROLOGUE_RETIRED) == 0); /* derived: 8,325,789 plus the prologue plus the 11-instruction later entry */
    CHECK(counter_is(machine, 2U) == 0);
    CHECK(run_to(machine, UINT64_C(9000000)) == 0);
    CHECK(counter_is(machine, 2U) == 0);
    db_destroy(machine);

    /* Test 3: BL set while the mask is written; the bit reads set, the mask goes back to zero and BL clears. Setup is
     * 22 instructions, in event at 1,652,460, the poll ends by 1,652,466 and the rest finishes by 1,652,473; the margin to
     * the run target below is unchanged. */
    current_row = "blocked";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words_clocked(machine, suite_l3_words, sizeof(suite_l3_words) / sizeof(suite_l3_words[0]), NULL, 0U));
    CHECK(run_to(machine, UINT64_C(1652600)) == 0);
    CHECK(counter_is(machine, 0U) == 0);
    CHECK(word_at(machine, 2U, &value) && value == UINT32_C(0x18)); /* derived: both bits latched and still set with the mask written */
    CHECK(word_at(machine, 3U, &value) && value == UINT32_C(0x18)); /* derived: still set after the mask returned to zero and BL cleared */
    CHECK(run_to(machine, UINT64_C(4000000)) == 0);
    CHECK(counter_is(machine, 0U) == 0); /* derived: no entry after BL clears, the mask is zero */
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc >= SUITE_ENTRY && snap.pc < SUITE_ENTRY + 2U * 40U);
    db_destroy(machine);
    return 0;
}

typedef struct level_row {
    const char *name;
    uint32_t mask_address_low; /* low halfword of the mask word address */
    uint32_t intevt;
} level_row;

static const level_row level_rows[] = {
    {"iml2", UINT32_C(0x6910), SUITE_INTEVT_LEVEL2}, /* derived: low halfword of addr-iml2-nrm, INTEVT through the constant of irl-iml2-level2-intevt-3a0 */
    {"iml4", UINT32_C(0x6920), SUITE_INTEVT_LEVEL4}, /* derived: low halfword of addr-iml4-nrm, INTEVT through the constant of irl-iml4-level4-intevt-360 */
    {"iml6", UINT32_C(0x6930), SUITE_INTEVT_LEVEL6} /* derived: low halfword of addr-iml6-nrm, INTEVT through the constant of irl-iml6-level6-intevt-320 */
};

/* The counting guest of the tracer group with the address halfword of the mask patched: only that mask word is set,
 * to bit 3, and the first entry stores INTEVT. Anchor 17, the event at 1,652,462, handled by 1,652,500. */
static int group_levels(void) {
    for (size_t i = 0U; i < sizeof(level_rows) / sizeof(level_rows[0]); ++i) {
        db_machine *machine = NULL;
        patch address;
        uint32_t value = 0U;
        current_row = level_rows[i].name;
        address.index = 26U; /* the low halfword of the IML address literal in the tracer main array */
        address.value = level_rows[i].mask_address_low; address.wide = 0;
        CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, suite_main_words, sizeof(suite_main_words) / sizeof(suite_main_words[0]), &address, 1U));
        CHECK(run_to(machine, UINT64_C(1652400)) == 0);
        CHECK(counter_is(machine, 0U) == 0);
        CHECK(word_at(machine, 1U, &value) && value == 0U);
        CHECK(run_to(machine, UINT64_C(1652500)) == 0);
        CHECK(counter_is(machine, 1U) == 0);
        CHECK(word_at(machine, 1U, &value) && value == level_rows[i].intevt);
        db_destroy(machine);
    }
    return 0;
}

/* ---- Groups: accept-matrix, entry-state and slot -----------------------------------------------------
 * The guests are the tracer main array with data halfwords patched (the mask address low halfword at index 26, the SR
 * low halfword at index 38 where the IMASK nibble sits at bits 7 to 4, and the pair at index 32), plus two arrays: a
 * handler that stores INTEVT, SPC, SSR, SGR and its own SR in mailbox words 1 to 5 on every entry, and a guest that
 * holds BL set across the due instant. The tracer main loop is bra at instruction numbers 20, 22, 24 and so on (the
 * 17th instruction is the SPG_LOAD store, then mov, ldc, bra), with the delay-slot nop at the odd numbers. */
#define SUITE_STACK_INITIAL UINT32_C(0x8CFFFFFC) /* derived: RAM base 0x8C000000 plus 16 MiB minus 4, the initial R15 no guest here writes */
#define SUITE_SPC_LOOP UINT32_C(0x8C010026) /* derived: entry 0x8C010000 plus word 19 of 2 bytes, the bra of the park loop (0x26 is 38) */
#define SUITE_ANCHOR_TRACER UINT64_C(17) /* derived: the SPG_LOAD store of the tracer guest is the 17th instruction (anchor-load-store-plus-one) */
#define SUITE_ANCHOR_BL UINT64_C(15) /* derived: old value 11 plus the 4-instruction clock prologue, the SPG_LOAD store of the BL guest is then the 15th instruction (anchor-load-store-plus-one) */
#define SUITE_BL_SPIN UINT32_C(1000000) /* derived: 1,000,000 counts of two instructions put the BL clear at retired 2,000,019 */
#define SUITE_BL_CLEAR_RETIRED UINT64_C(2000023) /* derived: old value 2,000,019 plus the 4-instruction clock prologue: 20 instructions, the spin load, 2,000,000 loop instructions, the srclear load, then the ldc as the 2,000,023rd */
#define SUITE_ENTRY_BUDGET UINT64_C(60) /* derived: the handler is 20 instructions, so the first entry is complete well inside 60 */
#define SUITE_MATRIX_LONG UINT64_C(5100000) /* derived: past the second in event of pair A at 4,989,129, so two latched events stay undelivered */


/* BL guest: as the L2 guest up to the SPG start, then SR with MD and BL set (IMASK 0), the IML6 unmask store while BL is
 * set, a spin of 1,000,000 counts and a store of SR with BL clear. The in event at 11 + 1,652,445 = 1,652,456 falls due
 * while BL is set; the request enters on the first instruction after the SR store that clears BL. */
static const uint16_t suite_bl_words[] = {
    UINT16_C(0xD80B), /* core:mov-l-pcrel | mov.l @(44,pc),r8 */ /* vbr */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */ /* VBR */
    UINT16_C(0xDB0B), /* core:mov-l-pcrel | mov.l @(44,pc),r11 */ /* istnrm */
    UINT16_C(0xD20C), /* core:mov-l-pcrel | mov.l @(48,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDC0C), /* core:mov-l-pcrel | mov.l @(48,pc),r12 */ /* vint */
    UINT16_C(0xD30C), /* core:mov-l-pcrel | mov.l @(48,pc),r3 */ /* pair */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDD0C), /* core:mov-l-pcrel | mov.l @(48,pc),r13 */ /* load */
    UINT16_C(0xD40D), /* core:mov-l-pcrel | mov.l @(52,pc),r4 */ /* loadv */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store, the 11th instruction */
    UINT16_C(0xD50D), /* core:mov-l-pcrel | mov.l @(52,pc),r5 */ /* sr with BL set */
    UINT16_C(0x450E), /* ldc-sr | ldc r5,sr */ /* SR with MD and BL, IMASK 0 */
    UINT16_C(0xDA0D), /* core:mov-l-pcrel | mov.l @(52,pc),r10 */ /* iml6 */
    UINT16_C(0xD60D), /* core:mov-l-pcrel | mov.l @(52,pc),r6 */ /* eight */
    UINT16_C(0x2A62), /* core:mov-l-store | mov.l r6,@r10 */ /* unmask IML6 bit 3 with BL set */
    UINT16_C(0xD70D), /* core:mov-l-pcrel | mov.l @(52,pc),r7 */ /* spin */
    UINT16_C(0x4710), /* core:dt | dt r7 */ /* spin counter */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */ /* loop while nonzero */
    UINT16_C(0xD90D), /* core:mov-l-pcrel | mov.l @(52,pc),r9 */ /* srclear */
    UINT16_C(0x490E), /* ldc-sr | ldc r9,sr */ /* BL clear, the first instruction after it is the entry point */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xFE00), /* data:vbr-value-lo | .word 0xFE00 */
    UINT16_C(0x8C00), /* data:vbr-value-hi | .word 0x8C00 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x0000), /* data:sr-bl-set-lo | .word 0x0000 */
    UINT16_C(0x5000), /* data:sr-bl-set-hi | .word 0x5000 */
    UINT16_C(0x6930), /* data:iml6-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:iml6-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:iml6-value-lo | .word 0x0008 */
    UINT16_C(0x0000), /* data:iml6-value-hi | .word 0x0000 */
    UINT16_C(0x4240), /* data:spin-count-lo | .word 0x4240 */
    UINT16_C(0x000F), /* data:spin-count-hi | .word 0x000F */
    UINT16_C(0x0000), /* data:sr-bl-clear-lo | .word 0x0000 */
    UINT16_C(0x4000)  /* data:sr-bl-clear-hi | .word 0x4000 */
};

/* Entry handler: word 0 of the mailbox counts entries; INTEVT, SPC, SSR, SGR and the handler's SR (read as the
 * handler's fourteenth instruction, before any instruction that changes T) go to words 1 to 5 on every entry. */
static const uint16_t suite_ent_handler_words[] = {
    UINT16_C(0xD009), /* core:mov-l-pcrel | mov.l @(36,pc),r0 */ /* mailbox address */
    UINT16_C(0x6102), /* core:mov-l-load | mov.l @r0,r1 */ /* the counter before this entry */
    UINT16_C(0x7101), /* core:add-imm | add #1,r1 */
    UINT16_C(0x2012), /* core:mov-l-store | mov.l r1,@r0 */ /* the counter */
    UINT16_C(0xD308), /* core:mov-l-pcrel | mov.l @(32,pc),r3 */ /* INTEVT address */
    UINT16_C(0x6432), /* core:mov-l-load | mov.l @r3,r4 */
    UINT16_C(0x1041), /* core:mov-l-disp-store | mov.l r4,@(4,r0) */ /* mailbox word 1, INTEVT */
    UINT16_C(0x0342), /* stc-spc | stc spc,r3 */
    UINT16_C(0x1032), /* core:mov-l-disp-store | mov.l r3,@(8,r0) */ /* mailbox word 2, SPC */
    UINT16_C(0x0332), /* stc-ssr | stc ssr,r3 */
    UINT16_C(0x1033), /* core:mov-l-disp-store | mov.l r3,@(12,r0) */ /* mailbox word 3, SSR */
    UINT16_C(0x033A), /* stc-sgr | stc sgr,r3 */
    UINT16_C(0x1034), /* core:mov-l-disp-store | mov.l r3,@(16,r0) */ /* mailbox word 4, SGR */
    UINT16_C(0x0302), /* stc-sr | stc sr,r3 */
    UINT16_C(0x1035), /* core:mov-l-disp-store | mov.l r3,@(20,r0) */ /* mailbox word 5, handler SR */
    UINT16_C(0xD504), /* core:mov-l-pcrel | mov.l @(16,pc),r5 */ /* ISTNRM address */
    UINT16_C(0xD604), /* core:mov-l-pcrel | mov.l @(16,pc),r6 */ /* value 8 */
    UINT16_C(0x2562), /* core:mov-l-store | mov.l r6,@r5 */ /* acknowledge bit 3 */
    UINT16_C(0x002B), /* core:rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x0028), /* data:intevt-address-lo | .word 0x0028 */
    UINT16_C(0xFF00), /* data:intevt-address-hi | .word 0xFF00 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:ist-clear-bit3-lo | .word 0x0008 */
    UINT16_C(0x0000)  /* data:ist-clear-bit3-hi | .word 0x0000 */
};


static int load_entry_words(db_machine *machine, const patch *patches, size_t patch_count) {
    return load_image(machine, suite_main_words, sizeof(suite_main_words) / sizeof(suite_main_words[0]), suite_ent_handler_words,
                      sizeof(suite_ent_handler_words) / sizeof(suite_ent_handler_words[0]), patches, patch_count);
}

typedef struct accept_row {
    const char *name;
    uint32_t iml_low; /* low halfword of the mask word address: IML2, IML4 or IML6 NRM */
    uint32_t sr_low; /* low halfword of the loaded SR: IMASK in bits 7 to 4 */
    unsigned enters;
} accept_row;

/* Level L enters only with IMASK strictly below L (accept-level-above-imask). IML6 is 0x6930, IML4 0x6920, IML2 0x6910. */
static const accept_row accept_rows[] = {
    {"l6-imask5", UINT32_C(0x6930), UINT32_C(0x0050), 1U}, /* derived: level 6 above IMASK 5 enters, 6 is greater than 5 in accept-level-above-imask */
    {"l6-imask6", UINT32_C(0x6930), UINT32_C(0x0060), 0U}, /* derived: level 6 equal to IMASK 6 does not enter, the comparison is strict */
    {"l6-imask7", UINT32_C(0x6930), UINT32_C(0x0070), 0U}, /* derived: level 6 below IMASK 7 does not enter */
    {"l4-imask3", UINT32_C(0x6920), UINT32_C(0x0030), 1U}, /* derived: level 4 above IMASK 3 enters */
    {"l4-imask4", UINT32_C(0x6920), UINT32_C(0x0040), 0U}, /* derived: level 4 equal to IMASK 4 does not enter */
    {"l2-imask1", UINT32_C(0x6910), UINT32_C(0x0010), 1U}, /* derived: level 2 above IMASK 1 enters */
    {"l2-imask2", UINT32_C(0x6910), UINT32_C(0x0020), 0U}, /* derived: level 2 equal to IMASK 2 does not enter */
    {"l6-imask0", UINT32_C(0x6930), UINT32_C(0x0000), 1U}, /* derived: IMASK 0 admits level 6 */
    {"l4-imask0", UINT32_C(0x6920), UINT32_C(0x0000), 1U}, /* derived: IMASK 0 admits level 4 */
    {"l2-imask0", UINT32_C(0x6910), UINT32_C(0x0000), 1U} /* derived: IMASK 0 admits level 2 */
};

/* The tracer guest with the mask address and the loaded SR patched; the event is at 17 + 1,652,445 = 1,652,462 and
 * the entry, when it comes, is complete by 1,652,500. The tracer handler counts entries in mailbox word 0. */
static int accept_case(const accept_row *row) {
    db_machine *machine = NULL;
    patch patches[2];
    current_row = row->name;
    patches[0].index = 26U; patches[0].value = row->iml_low; patches[0].wide = 0;
    patches[1].index = 38U; patches[1].value = row->sr_low; patches[1].wide = 0;
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_main_words, sizeof(suite_main_words) / sizeof(suite_main_words[0]), patches, 2U));
    CHECK(run_to(machine, SUITE_ANCHOR_TRACER + SUITE_OFFSET_IN_A - 62U) == 0);
    CHECK(counter_is(machine, 0U) == 0);
    CHECK(run_to(machine, UINT64_C(1652500)) == 0);
    CHECK(counter_is(machine, row->enters) == 0);
    if (row->enters == 0U) {
        CHECK(run_to(machine, SUITE_MATRIX_LONG) == 0);
        CHECK(counter_is(machine, 0U) == 0); /* the request stays held through the second in event too */
    }
    db_destroy(machine);
    return 0;
}

static int group_accept_matrix(void) {
    db_machine *machine = NULL;
    db_snapshot snap;
    patch spin[1];
    for (size_t i = 0U; i < sizeof(accept_rows) / sizeof(accept_rows[0]); ++i) CHECK(accept_case(&accept_rows[i]) == 0);

    /* BL: the request falls due at 1,652,460 and is held by BL=1 for the whole spin. The SR store that clears BL is the
     * 2,000,023rd instruction; the entry is not taken before it retires and happens on the next instruction. */
    current_row = "bl-held";
    spin[0].index = 44U; spin[0].value = SUITE_BL_SPIN; spin[0].wide = 1;
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words_clocked(machine, suite_bl_words, sizeof(suite_bl_words) / sizeof(suite_bl_words[0]), spin, 1U));
    CHECK(run_to(machine, SUITE_ANCHOR_BL + SUITE_OFFSET_IN_A + 100U) == 0);
    CHECK(counter_is(machine, 0U) == 0); /* the request is due and unmasked, BL holds it */
    CHECK(run_to(machine, SUITE_BL_CLEAR_RETIRED - 1U) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_ENTRY + SUITE_PROLOGUE_BYTES + 2U * 20U); /* the BL clear store is next */
    CHECK(counter_is(machine, 0U) == 0);
    CHECK(run_to(machine, SUITE_BL_CLEAR_RETIRED) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_ENTRY + SUITE_PROLOGUE_BYTES + 2U * 21U); /* BL is clear, the entry comes with the next instruction */
    CHECK(counter_is(machine, 0U) == 0);
    CHECK(run_to(machine, SUITE_BL_CLEAR_RETIRED + 1U) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_VECTOR_ENTRY + 2U); /* the first handler word retired */
    CHECK(run_to(machine, SUITE_BL_CLEAR_RETIRED + 5U) == 0);
    CHECK(counter_is(machine, 1U) == 0); /* derived: the counter store is the fifth handler word, at 2,000,024 */
    db_destroy(machine);
    return 0;
}

typedef struct entry_row {
    const char *name;
    uint32_t iml_low;
    uint32_t sr_low;
    uint32_t intevt;
    uint32_t ssr;
    uint32_t handler_sr;
} entry_row;

/* The loaded SR is MD with the IMASK nibble, so SSR equals it; the handler SR adds RB and BL (0x30000000) and keeps IMASK
 * and T (T stays 0, no instruction here writes it). */
static const entry_row entry_rows[] = {
    {"level6-imask5", UINT32_C(0x6930), UINT32_C(0x0050), UINT32_C(0x00000320), UINT32_C(0x40000050), UINT32_C(0x70000050)}, /* derived: IML6 low halfword, INTEVT of irl-iml6-level6-intevt-320, SSR is MD with IMASK 5, handler SR adds RB and BL */
    {"level4-imask3", UINT32_C(0x6920), UINT32_C(0x0030), UINT32_C(0x00000360), UINT32_C(0x40000030), UINT32_C(0x70000030)}, /* derived: IML4 low halfword, INTEVT of irl-iml4-level4-intevt-360, SSR is MD with IMASK 3, handler SR adds RB and BL */
    {"level2-imask1", UINT32_C(0x6910), UINT32_C(0x0010), UINT32_C(0x000003A0), UINT32_C(0x40000010), UINT32_C(0x70000010)} /* derived: IML2 low halfword, INTEVT of irl-iml2-level2-intevt-3a0, SSR is MD with IMASK 1, handler SR adds RB and BL */
};

/* Pair C (in 261, out 21) puts the in event at 17 + 1,658,800 = 1,658,817, an odd count: the bra of the park loop retires at
 * even counts, so the delay slot has just retired, nothing is pending and the next instruction is the bra at word 19. */
static int group_entry_state(void) {
    for (size_t i = 0U; i < sizeof(entry_rows) / sizeof(entry_rows[0]); ++i) {
        const entry_row *row = &entry_rows[i];
        const uint64_t due = SUITE_ANCHOR_TRACER + SUITE_OFFSET_IN_C;
        db_machine *machine = NULL;
        db_snapshot snap;
        patch patches[3];
        uint32_t value = 0U;
        current_row = row->name;
        patches[0].index = 26U; patches[0].value = row->iml_low; patches[0].wide = 0;
        patches[1].index = 38U; patches[1].value = row->sr_low; patches[1].wide = 0;
        patches[2].index = 32U; patches[2].value = SUITE_PAIR_C; patches[2].wide = 1;
        CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
        CHECK(load_entry_words(machine, patches, 3U));
        CHECK(run_to(machine, due) == 0);
        CHECK(db_inspect(machine, &snap) == DB_OK && snap.pending_branch == 0U && snap.pc == SUITE_SPC_LOOP);
        CHECK(snap.gpr[15] == SUITE_STACK_INITIAL);
        CHECK(counter_is(machine, 0U) == 0); /* due, not yet taken: the entry happens with the next instruction */
        CHECK(run_to(machine, due + 1U) == 0);
        CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_VECTOR_ENTRY + 2U); /* the first handler word retired */
        CHECK(run_to(machine, due + SUITE_ENTRY_BUDGET) == 0);
        CHECK(counter_is(machine, 1U) == 0);
        CHECK(word_at(machine, 1U, &value) && value == row->intevt);
        CHECK(word_at(machine, 2U, &value) && value == SUITE_SPC_LOOP); /* the interrupted next instruction */
        CHECK(word_at(machine, 3U, &value) && value == row->ssr); /* the interrupted SR */
        CHECK(word_at(machine, 4U, &value) && value == SUITE_STACK_INITIAL); /* R15 at entry */
        CHECK(word_at(machine, 5U, &value) && value == row->handler_sr); /* SSR with MD, RB and BL, IMASK unchanged */
        db_destroy(machine);
    }
    return 0;
}

/* Pair A puts the in event at 17 + 1,652,445 = 1,652,462, an even count: the bra of the park loop is instruction number
 * 20, 22 and so on, so the bra retires exactly at the due count and its delay slot (the next instruction) is pending.
 * No padding is needed: the alignment follows from the 17 setup instructions and the two-instruction loop. */
static int group_slot(void) {
    const uint64_t due = SUITE_ANCHOR_TRACER + SUITE_OFFSET_IN_A;
    db_machine *machine = NULL;
    db_snapshot snap;
    uint32_t value = 0U;
    current_row = "slot";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_entry_words(machine, NULL, 0U));
    CHECK(run_to(machine, due - 1U) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pending_branch == 0U && snap.pc == SUITE_SPC_LOOP); /* the slot of the previous pass retired */
    CHECK(run_to(machine, due) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pending_branch != 0U && snap.pc == SUITE_ENTRY + 2U * 20U); /* the bra retired, the slot is next */
    CHECK(snap.branch_target == SUITE_SPC_LOOP);
    CHECK(counter_is(machine, 0U) == 0); /* due inside the delayed branch, not taken */
    CHECK(run_to(machine, due + 1U) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pending_branch == 0U && snap.pc == SUITE_SPC_LOOP); /* the slot retired, the branch is complete */
    CHECK(counter_is(machine, 0U) == 0);
    CHECK(run_to(machine, due + 2U) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_VECTOR_ENTRY + 2U); /* the first handler word follows the slot */
    CHECK(run_to(machine, due + SUITE_ENTRY_BUDGET) == 0);
    CHECK(counter_is(machine, 1U) == 0);
    CHECK(word_at(machine, 2U, &value) && value == SUITE_SPC_LOOP); /* the branch target, never the slot address (word 20) */
    CHECK(word_at(machine, 3U, &value) && value == UINT32_C(0x40000000)); /* derived: the loaded SR, MD with IMASK 0, T 0 */
    CHECK(word_at(machine, 5U, &value) && value == UINT32_C(0x70000000)); /* derived: that SR with RB and BL set */
    db_destroy(machine);
    return 0;
}

/* ---- Groups: reenter, priority, schedule, status and split -------------------------------------------
 * Hand-assembled from the same encoding tables as the earlier guests. The image grew to hold the 42-word logging
 * handler; one handler word is replaced by a nop only in the reenter control. A frame is 450,450 pixels, about
 * 3.34 million retired, so every long run below is a chain of calls of at most 1,000,000 (run_to); a boundary that is
 * due at the end of one call is taken at the start of the next. */
#define SUITE_OFFSET_OUT_A2 UINT64_C(3470134) /* derived: out line of the second frame, 18,018 plus 450,450 pixels is 468,468, times 200 over 27 is 3,470,133.3 */
#define SUITE_OFFSET_IN_A4 UINT64_C(11662445) /* derived: in line of the fourth frame, 223,080 plus 1,351,350 pixels is 1,574,430, times 200 over 27 is 11,662,444.4 */
#define SUITE_OFFSET_IN_B2 UINT64_C(6641556) /* derived: pair B in line of the second frame, 446,160 plus 450,450 pixels is 896,610, times 200 over 27 is 6,641,555.6 */
#define SUITE_OFFSET_IN_B3 UINT64_C(9978223) /* derived: pair B in line of the third frame, 446,160 plus 900,900 pixels is 1,347,060, times 200 over 27 is 9,978,222.2 */
#define SUITE_OFFSET_IN_B4 UINT64_C(13314889) /* derived: pair B in line of the fourth frame, 446,160 plus 1,351,350 pixels is 1,797,510, times 200 over 27 is 13,314,888.9 */
#define SUITE_THREE_FRAMES UINT64_C(10010000) /* derived: three frames are 1,351,350 pixels, times 200 is 270,270,000, exactly 27 times 10,010,000 */
#define SUITE_ANCHOR_PRIO UINT64_C(33) /* derived: old value 29 plus the 4-instruction clock prologue, the SPG_LOAD store of the priority guest is then the 33rd instruction (anchor-load-store-plus-one) */
#define SUITE_ANCHOR_SCHED UINT64_C(24) /* derived: old value 20 plus the 4-instruction clock prologue, the SPG_LOAD store of the schedule guest is then the 24th instruction (anchor-load-store-plus-one) */
#define SUITE_ANCHOR_STAT UINT64_C(17) /* derived: old value 13 plus the 4-instruction clock prologue, the SPG_LOAD store of the status guest is then the 17th instruction (anchor-load-store-plus-one) */
#define SUITE_ANCHOR_LINES UINT64_C(15) /* derived: old value 11 plus the 4-instruction clock prologue, the SPG_LOAD store of the line guest is then the 15th instruction (anchor-load-store-plus-one) */
#define SUITE_LOG_BASE UINT32_C(0x8C020008) /* derived: the mailbox 0x8C020000 plus two words, where the handler log pointer starts */
#define SUITE_HANDLER_FIRST UINT64_C(14) /* derived: the first entry of the counting handler retires words 0 to 13, fourteen instructions */
#define SUITE_HANDLER_NEXT UINT64_C(11) /* derived: later entries skip words 6 to 8 by the taken bf, so 14 minus 3 is eleven instructions */
#define SUITE_REENTER_END UINT64_C(1652477) /* derived: due 17 plus 1,652,445 is 1,652,462 and even, so the entry waits one count and the 14 instructions end at 1,652,477 */
#define SUITE_REENTER_MORE UINT64_C(1100) /* derived: one hundred more entries of eleven instructions */
#define SUITE_REENTER_FEW UINT64_C(99) /* derived: nine more entries of eleven instructions */
#define SUITE_PRIO_PATH UINT64_C(19) /* derived: both Holly paths of the logging handler retire 19 instructions, the timer path 15 */
#define SUITE_PRIO_BOUND UINT64_C(1700000) /* derived: unchanged by the 4-instruction clock prologue: past the in event 33 plus 1,652,445 and both handler runs, before the next event at 3,470,167 */
#define SUITE_PRIO_FAR UINT64_C(3000000) /* derived: unchanged by the 4-instruction clock prologue: still before the second frame out event at 33 plus 3,470,134 */
#define SUITE_LINES_OUT_LOAD UINT64_C(133484) /* derived: old value 133,480 plus the 4-instruction clock prologue: loop of 7 from retired 15, first load at or after 15 plus 133,467 is 15 plus 7 times 19,067 */
#define SUITE_LINES_IN_LOAD_A UINT64_C(1652463) /* derived: old value 1,652,459 plus the 4-instruction clock prologue: second loop from 133,491 in sevens, first load at or after 15 plus 1,652,445 is 133,491 plus 7 times 216,996 */
#define SUITE_LINES_IN_LOAD_B UINT64_C(3304904) /* derived: old value 3,304,900 plus the 4-instruction clock prologue: second loop from 133,491 in sevens, 15 plus 3,304,889 is 3,304,904, exactly 133,491 plus 7 times 453,059 */
#define SUITE_SPLIT_TOTAL UINT64_C(2000000) /* derived: two calls of 1,000,000 retired, past the first handler return and before the second event */
#define SUITE_SPLIT_DUE UINT64_C(1652462) /* derived: anchor 17 plus the pair A in offset 1,652,445 */
#define SUITE_DIGEST_SIZE UINT32_C(0x20000) /* derived: the 128 KiB RAM window from the entry, which holds the image and the mailbox at 0x10000 */
#define SUITE_SPLIT_RETURN UINT64_C(1652477) /* derived: the entry at 1,652,463 retires 14 handler instructions, so the return slot ends at 1,652,477 */

/* Guest PRIO: TMU0 programmed through IPRA (patched), TCNT0 3 at /4 so the first underflow is 64 retired after TSTR, TCOR0 left
 * at its reset value so there is no second underflow; IML6 NRM and IML2 NRM patched; the SPG is started (the SPG_LOAD store is
 * the 29th instruction); SR with BL set holds everything while the guest polls ISTNRM until it reads 0x18 (both status bits
 * latched, the out event long before the in event); then SR with BL clear. The log pointer at mailbox word 0 starts at
 * mailbox word 2. */
static const uint16_t suite_prio_words[] = {
    UINT16_C(0xD814), /* core:mov-l-pcrel | mov.l @(80,pc),r8 */ /* vbr */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */ /* VBR */
    UINT16_C(0xD914), /* core:mov-l-pcrel | mov.l @(80,pc),r9 */ /* mailbox */
    UINT16_C(0xD115), /* core:mov-l-pcrel | mov.l @(84,pc),r1 */ /* initial log pointer */
    UINT16_C(0x2912), /* core:mov-l-store | mov.l r1,@r9 */ /* log pointer at mailbox word 0 */
    UINT16_C(0xDA15), /* core:mov-l-pcrel | mov.l @(84,pc),r10 */ /* IPRA address */
    UINT16_C(0xD215), /* core:mov-l-pcrel | mov.l @(84,pc),r2 */ /* IPRA value, the patched datum */
    UINT16_C(0x2A21), /* core:mov-w-store | mov.w r2,@r10 */ /* TMU0 level */
    UINT16_C(0xDB15), /* core:mov-l-pcrel | mov.l @(84,pc),r11 */ /* TCNT0 address */
    UINT16_C(0xE303), /* core:mov-imm | mov #3,r3 */
    UINT16_C(0x2B32), /* core:mov-l-store | mov.l r3,@r11 */ /* TCNT0 = 3 */
    UINT16_C(0xDC15), /* core:mov-l-pcrel | mov.l @(84,pc),r12 */ /* TCR0 address */
    UINT16_C(0xE320), /* core:mov-imm | mov #32,r3 */
    UINT16_C(0x2C31), /* core:mov-w-store | mov.w r3,@r12 */ /* TCR0 = UNIE, /4 */
    UINT16_C(0xDD14), /* core:mov-l-pcrel | mov.l @(80,pc),r13 */ /* IML6 NRM address */
    UINT16_C(0xD415), /* core:mov-l-pcrel | mov.l @(84,pc),r4 */ /* IML6 value, the patched datum */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */
    UINT16_C(0xDE15), /* core:mov-l-pcrel | mov.l @(84,pc),r14 */ /* IML2 NRM address */
    UINT16_C(0xD515), /* core:mov-l-pcrel | mov.l @(84,pc),r5 */ /* IML2 value, the patched datum */
    UINT16_C(0x2E52), /* core:mov-l-store | mov.l r5,@r14 */
    UINT16_C(0xDB15), /* core:mov-l-pcrel | mov.l @(84,pc),r11 */ /* ISTNRM address */
    UINT16_C(0xD216), /* core:mov-l-pcrel | mov.l @(88,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDC16), /* core:mov-l-pcrel | mov.l @(88,pc),r12 */ /* vint */
    UINT16_C(0xD316), /* core:mov-l-pcrel | mov.l @(88,pc),r3 */ /* pair */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDD16), /* core:mov-l-pcrel | mov.l @(88,pc),r13 */ /* load */
    UINT16_C(0xD417), /* core:mov-l-pcrel | mov.l @(92,pc),r4 */ /* loadv */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store, the 29th instruction */
    UINT16_C(0xDE17), /* core:mov-l-pcrel | mov.l @(92,pc),r14 */ /* TSTR address */
    UINT16_C(0xE601), /* core:mov-imm | mov #1,r6 */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */ /* start TMU0 */
    UINT16_C(0xD716), /* core:mov-l-pcrel | mov.l @(88,pc),r7 */ /* SR with MD and BL */
    UINT16_C(0x470E), /* ldc-sr | ldc r7,sr */ /* hold every request */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read ISTNRM */
    UINT16_C(0x70E8), /* core:add-imm | add #-24,r0 */ /* minus the wanted value 0x18 */
    UINT16_C(0x2008), /* core:tst-reg | tst r0,r0 */ /* T when equal */
    UINT16_C(0x8BFB), /* core:bf | bf .-6 */ /* loop while not equal */
    UINT16_C(0xD714), /* core:mov-l-pcrel | mov.l @(80,pc),r7 */ /* SR with MD, BL clear */
    UINT16_C(0x470E), /* ldc-sr | ldc r7,sr */ /* BL clear, the next instruction is the entry point */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xFE00), /* data:vbr-value-lo | .word 0xFE00 */
    UINT16_C(0x8C00), /* data:vbr-value-hi | .word 0x8C00 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x0008), /* data:log-pointer-lo | .word 0x0008 */
    UINT16_C(0x8C02), /* data:log-pointer-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:ipra-address-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:ipra-address-hi | .word 0xFFD0 */
    UINT16_C(0x0000), /* data:ipra-value-lo | .word 0x0000 */ /* the patched halfword, word 50 */
    UINT16_C(0x0000), /* data:ipra-value-hi | .word 0x0000 */
    UINT16_C(0x000C), /* data:tcnt0-address-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:tcnt0-address-hi | .word 0xFFD8 */
    UINT16_C(0x0010), /* data:tcr0-address-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:tcr0-address-hi | .word 0xFFD8 */
    UINT16_C(0x6930), /* data:iml6-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:iml6-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:iml6-value-lo | .word 0x0008 */ /* the patched halfword, word 58 */
    UINT16_C(0x0000), /* data:iml6-value-hi | .word 0x0000 */
    UINT16_C(0x6910), /* data:iml2-address-lo | .word 0x6910 */
    UINT16_C(0xA05F), /* data:iml2-address-hi | .word 0xA05F */
    UINT16_C(0x0010), /* data:iml2-value-lo | .word 0x0010 */ /* the patched halfword, word 62 */
    UINT16_C(0x0000), /* data:iml2-value-hi | .word 0x0000 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x0004), /* data:tstr-address-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:tstr-address-hi | .word 0xFFD8 */
    UINT16_C(0x0000), /* data:sr-bl-set-lo | .word 0x0000 */
    UINT16_C(0x5000), /* data:sr-bl-set-hi | .word 0x5000 */
    UINT16_C(0x0000), /* data:sr-md1-lo | .word 0x0000 */
    UINT16_C(0x4000)  /* data:sr-md1-hi | .word 0x4000 */
};

/* Logging handler: it appends INTEVT to the log at the pointer held in mailbox word 0 (the pointer moves on by four), then
 * clears the source that matches INTEVT. Word 7 to 9 test INTEVT against 0x400 (tst gives T when no bit is shared, bf branches
 * to the TMU clear when T is 0); word 10 to 12 test INTEVT against 0x80, which only 0x3A0 carries of the two Holly codes
 * (0x320 has bits 0x300 and 0x20), and branch to the level-2 clear. Paths: level 6 writes 8 to ISTNRM in the branch slot,
 * level 2 writes 0x10, the timer path writes 0x0020 to TCR0 (UNIE kept, UNF clear). */
static const uint16_t suite_prio_handler_words[] = {
    UINT16_C(0xD00C), /* core:mov-l-pcrel | mov.l @(48,pc),r0 */ /* mailbox address */
    UINT16_C(0x6102), /* core:mov-l-load | mov.l @r0,r1 */ /* the log pointer */
    UINT16_C(0xD40C), /* core:mov-l-pcrel | mov.l @(48,pc),r4 */ /* INTEVT address */
    UINT16_C(0x6442), /* core:mov-l-load | mov.l @r4,r4 */ /* INTEVT */
    UINT16_C(0x2142), /* core:mov-l-store | mov.l r4,@r1 */ /* append to the log */
    UINT16_C(0x7104), /* core:add-imm | add #4,r1 */
    UINT16_C(0x2012), /* core:mov-l-store | mov.l r1,@r0 */ /* the moved pointer */
    UINT16_C(0xD50B), /* core:mov-l-pcrel | mov.l @(44,pc),r5 */ /* 0x400 */
    UINT16_C(0x2458), /* core:tst-reg | tst r5,r4 */ /* T when INTEVT shares no bit with 0x400 */
    UINT16_C(0x8B0A), /* core:bf | bf .+24 */ /* T clear: the timer path */
    UINT16_C(0xD60A), /* core:mov-l-pcrel | mov.l @(40,pc),r6 */ /* 0x80 */
    UINT16_C(0x2468), /* core:tst-reg | tst r6,r4 */ /* T when INTEVT shares no bit with 0x80 */
    UINT16_C(0x8B03), /* core:bf | bf .+10 */ /* T clear: the level 2 path */
    UINT16_C(0xD20A), /* core:mov-l-pcrel | mov.l @(40,pc),r2 */ /* ISTNRM address */
    UINT16_C(0xD70A), /* core:mov-l-pcrel | mov.l @(40,pc),r7 */ /* value 8 */
    UINT16_C(0xA007), /* core:bra | bra .+18 */ /* to the return */
    UINT16_C(0x2272), /* core:mov-l-store | mov.l r7,@r2 */ /* slot: acknowledge bit 3 */
    UINT16_C(0xD208), /* core:mov-l-pcrel | mov.l @(32,pc),r2 */ /* ISTNRM address */
    UINT16_C(0xD709), /* core:mov-l-pcrel | mov.l @(36,pc),r7 */ /* value 0x10 */
    UINT16_C(0xA003), /* core:bra | bra .+10 */ /* to the return */
    UINT16_C(0x2272), /* core:mov-l-store | mov.l r7,@r2 */ /* slot: acknowledge bit 4 */
    UINT16_C(0xD309), /* core:mov-l-pcrel | mov.l @(36,pc),r3 */ /* TCR0 address */
    UINT16_C(0xE720), /* core:mov-imm | mov #32,r7 */
    UINT16_C(0x2371), /* core:mov-w-store | mov.w r7,@r3 */ /* clear UNF, keep UNIE */
    UINT16_C(0x002B), /* core:rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x0028), /* data:intevt-address-lo | .word 0x0028 */
    UINT16_C(0xFF00), /* data:intevt-address-hi | .word 0xFF00 */
    UINT16_C(0x0400), /* data:mask-tmu-lo | .word 0x0400 */
    UINT16_C(0x0000), /* data:mask-tmu-hi | .word 0x0000 */
    UINT16_C(0x0080), /* data:mask-level2-lo | .word 0x0080 */
    UINT16_C(0x0000), /* data:mask-level2-hi | .word 0x0000 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:ist-clear-bit3-lo | .word 0x0008 */
    UINT16_C(0x0000), /* data:ist-clear-bit3-hi | .word 0x0000 */
    UINT16_C(0x0010), /* data:ist-clear-bit4-lo | .word 0x0010 */
    UINT16_C(0x0000), /* data:ist-clear-bit4-hi | .word 0x0000 */
    UINT16_C(0x0010), /* data:tcr0-address-lo | .word 0x0010 */
    UINT16_C(0xFFD8)  /* data:tcr0-address-hi | .word 0xFFD8 */
};

/* Guest SCHED: the tracer guest with IML6 NRM and IML2 NRM both unmasked and the logging handler, so every in event enters at
 * level 6 (0x320) and every out event at level 2 (0x3A0). The SPG_LOAD store is the 20th instruction; the park bra is the
 * 23rd, so a request enters only at an even retired count until a handler of 19 instructions flips the phase. */
static const uint16_t suite_sched_words[] = {
    UINT16_C(0xD80B), /* core:mov-l-pcrel | mov.l @(44,pc),r8 */ /* vbr */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */ /* VBR */
    UINT16_C(0xD90B), /* core:mov-l-pcrel | mov.l @(44,pc),r9 */ /* mailbox */
    UINT16_C(0xD10C), /* core:mov-l-pcrel | mov.l @(48,pc),r1 */ /* initial log pointer */
    UINT16_C(0x2912), /* core:mov-l-store | mov.l r1,@r9 */ /* log pointer at mailbox word 0 */
    UINT16_C(0xDD0C), /* core:mov-l-pcrel | mov.l @(48,pc),r13 */ /* IML6 NRM address */
    UINT16_C(0xD40C), /* core:mov-l-pcrel | mov.l @(48,pc),r4 */ /* IML6 value */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */
    UINT16_C(0xDE0C), /* core:mov-l-pcrel | mov.l @(48,pc),r14 */ /* IML2 NRM address */
    UINT16_C(0xD50D), /* core:mov-l-pcrel | mov.l @(52,pc),r5 */ /* IML2 value */
    UINT16_C(0x2E52), /* core:mov-l-store | mov.l r5,@r14 */
    UINT16_C(0xDB0D), /* core:mov-l-pcrel | mov.l @(52,pc),r11 */ /* ISTNRM address */
    UINT16_C(0xD20D), /* core:mov-l-pcrel | mov.l @(52,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDC0D), /* core:mov-l-pcrel | mov.l @(52,pc),r12 */ /* vint */
    UINT16_C(0xD30E), /* core:mov-l-pcrel | mov.l @(56,pc),r3 */ /* pair, the patched datum */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDD0E), /* core:mov-l-pcrel | mov.l @(56,pc),r13 */ /* load */
    UINT16_C(0xD40E), /* core:mov-l-pcrel | mov.l @(56,pc),r4 */ /* loadv */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store, the 20th instruction */
    UINT16_C(0xD70E), /* core:mov-l-pcrel | mov.l @(56,pc),r7 */ /* SR with MD, IMASK 0 */
    UINT16_C(0x470E), /* ldc-sr | ldc r7,sr */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park, the 23rd instruction */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0xFE00), /* data:vbr-value-lo | .word 0xFE00 */
    UINT16_C(0x8C00), /* data:vbr-value-hi | .word 0x8C00 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x0008), /* data:log-pointer-lo | .word 0x0008 */
    UINT16_C(0x8C02), /* data:log-pointer-hi | .word 0x8C02 */
    UINT16_C(0x6930), /* data:iml6-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:iml6-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:iml6-value-lo | .word 0x0008 */
    UINT16_C(0x0000), /* data:iml6-value-hi | .word 0x0000 */
    UINT16_C(0x6910), /* data:iml2-address-lo | .word 0x6910 */
    UINT16_C(0xA05F), /* data:iml2-address-hi | .word 0xA05F */
    UINT16_C(0x0010), /* data:iml2-value-lo | .word 0x0010 */
    UINT16_C(0x0000), /* data:iml2-value-hi | .word 0x0000 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */ /* the patched pair, word 44 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x0000), /* data:sr-md1-lo | .word 0x0000 */
    UINT16_C(0x4000)  /* data:sr-md1-hi | .word 0x4000 */
};

/* Guest STAT: reads the register at the patched address (STATUS 0xA05F810C or ISTNRM 0xA05F6900) once before the SPG_LOAD store
 * (the 13th instruction, anchor 13) and then three times in three consecutive instructions after a counted spin. The first
 * of the three reads is the (16 + 2k)th instruction, so it executes with 15 + 2k retired, d = 2k + 2 counts after the anchor:
 * the mov of the count, one nop and k loops of dt and bf are 2k + 2 instructions after the store. */
static const uint16_t suite_stat_words[] = {
    UINT16_C(0xDA0C), /* core:mov-l-pcrel | mov.l @(48,pc),r10 */ /* mailbox */
    UINT16_C(0xDC0D), /* core:mov-l-pcrel | mov.l @(52,pc),r12 */ /* the read address, the patched datum */
    UINT16_C(0x60C2), /* core:mov-l-load | mov.l @r12,r0 */ /* the read before SPG_LOAD */
    UINT16_C(0x1A03), /* core:mov-l-disp-store | mov.l r0,@(12,r10) */ /* mailbox word 3 */
    UINT16_C(0xDB0C), /* core:mov-l-pcrel | mov.l @(48,pc),r11 */ /* ISTNRM address */
    UINT16_C(0xD20D), /* core:mov-l-pcrel | mov.l @(52,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDD0D), /* core:mov-l-pcrel | mov.l @(52,pc),r13 */ /* vint */
    UINT16_C(0xD30D), /* core:mov-l-pcrel | mov.l @(52,pc),r3 */ /* pair */
    UINT16_C(0x2D32), /* core:mov-l-store | mov.l r3,@r13 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDE0D), /* core:mov-l-pcrel | mov.l @(52,pc),r14 */ /* load */
    UINT16_C(0xD40E), /* core:mov-l-pcrel | mov.l @(56,pc),r4 */ /* loadv */
    UINT16_C(0x2E42), /* core:mov-l-store | mov.l r4,@r14 */ /* SPG_LOAD store, the 13th instruction */
    UINT16_C(0xD70E), /* core:mov-l-pcrel | mov.l @(56,pc),r7 */ /* spin count, the patched datum */
    UINT16_C(0x0009), /* core:nop | nop */ /* one instruction of padding for the odd offsets */
    UINT16_C(0x4710), /* core:dt | dt r7 */
    UINT16_C(0x8BFD), /* core:bf | bf .-2 */ /* loop while nonzero */
    UINT16_C(0x60C2), /* core:mov-l-load | mov.l @r12,r0 */ /* first read */
    UINT16_C(0x61C2), /* core:mov-l-load | mov.l @r12,r1 */ /* second read, one count later */
    UINT16_C(0x62C2), /* core:mov-l-load | mov.l @r12,r2 */ /* third read, two counts later */
    UINT16_C(0x2A02), /* core:mov-l-store | mov.l r0,@r10 */ /* mailbox word 0 */
    UINT16_C(0x1A11), /* core:mov-l-disp-store | mov.l r1,@(4,r10) */ /* mailbox word 1 */
    UINT16_C(0x1A22), /* core:mov-l-disp-store | mov.l r2,@(8,r10) */ /* mailbox word 2 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x810C), /* data:status-address-lo | .word 0x810C */ /* the patched halfword, word 28 */
    UINT16_C(0xA05F), /* data:status-address-hi | .word 0xA05F */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x0000), /* data:spin-count-lo | .word 0x0000 */ /* the patched count, word 42, both halfwords */
    UINT16_C(0x0000)  /* data:spin-count-hi | .word 0x0000 */
};

/* Guest LINES: two polling loops of seven instructions that store both ISTNRM and STATUS on every iteration, the first until
 * ISTNRM reads 0x10 (the out event) and the second until it reads 0x18 (the in event). The SPG_LOAD store is the 11th
 * instruction. The first loop starts at retired 11, the iteration j loads with 11 + 7j retired, its ISTNRM store (word 0 then
 * word 2) completes at 3 more and its STATUS store at 4 more; the STATUS load is one count after the ISTNRM load. */
static const uint16_t suite_lines_words[] = {
    UINT16_C(0xDA0D), /* core:mov-l-pcrel | mov.l @(52,pc),r10 */ /* mailbox */
    UINT16_C(0xDB0E), /* core:mov-l-pcrel | mov.l @(56,pc),r11 */ /* ISTNRM address */
    UINT16_C(0xDC0E), /* core:mov-l-pcrel | mov.l @(56,pc),r12 */ /* STATUS address */
    UINT16_C(0xD20F), /* core:mov-l-pcrel | mov.l @(60,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDD0F), /* core:mov-l-pcrel | mov.l @(60,pc),r13 */ /* vint */
    UINT16_C(0xD30F), /* core:mov-l-pcrel | mov.l @(60,pc),r3 */ /* pair, the patched datum */
    UINT16_C(0x2D32), /* core:mov-l-store | mov.l r3,@r13 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDE0F), /* core:mov-l-pcrel | mov.l @(60,pc),r14 */ /* load */
    UINT16_C(0xD410), /* core:mov-l-pcrel | mov.l @(64,pc),r4 */ /* loadv */
    UINT16_C(0x2E42), /* core:mov-l-store | mov.l r4,@r14 */ /* SPG_LOAD store, the 11th instruction */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read ISTNRM */
    UINT16_C(0x61C2), /* core:mov-l-load | mov.l @r12,r1 */ /* read STATUS */
    UINT16_C(0x2A02), /* core:mov-l-store | mov.l r0,@r10 */ /* mailbox word 0 */
    UINT16_C(0x1A11), /* core:mov-l-disp-store | mov.l r1,@(4,r10) */ /* mailbox word 1 */
    UINT16_C(0x70F0), /* core:add-imm | add #-16,r0 */ /* minus the wanted value 0x10 */
    UINT16_C(0x2008), /* core:tst-reg | tst r0,r0 */ /* T when equal */
    UINT16_C(0x8BF8), /* core:bf | bf .-12 */ /* loop while not equal */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* read ISTNRM */
    UINT16_C(0x61C2), /* core:mov-l-load | mov.l @r12,r1 */ /* read STATUS */
    UINT16_C(0x1A02), /* core:mov-l-disp-store | mov.l r0,@(8,r10) */ /* mailbox word 2 */
    UINT16_C(0x1A13), /* core:mov-l-disp-store | mov.l r1,@(12,r10) */ /* mailbox word 3 */
    UINT16_C(0x70E8), /* core:add-imm | add #-24,r0 */ /* minus the wanted value 0x18 */
    UINT16_C(0x2008), /* core:tst-reg | tst r0,r0 */ /* T when equal */
    UINT16_C(0x8BF8), /* core:bf | bf .-12 */ /* loop while not equal */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x810C), /* data:status-address-lo | .word 0x810C */
    UINT16_C(0xA05F), /* data:status-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */ /* the patched pair, word 38 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C)  /* data:load-vga-hi | .word 0x020C */
};
/* COIN-GEN-BEGIN */
/* Guest COIN: the SPG tracer pair with IML6 NRM, TMU0 and IPRA all patched, one handler that logs four words per entry. TCR0 is set
 * to UNIE at TPSC 0 and TCNT0 to the patched count; the SPG_LOAD store is the 26th instruction (the 30th behind the clock prologue);
 * the TSTR store follows the TSTR literal loads and a run of nops, then SR with MD, IMASK 0 opens the guest to every request and
 * the park loop spins. The log pointer at mailbox word 0 starts at mailbox word 2 and moves 16 bytes per entry: INTEVT, SPC, ISTNRM
 * and TCR0, the last two read after the handler cleared its own source. */
static const uint16_t suite_coin_words[] = {
    UINT16_C(0xD815), /* core:mov-l-pcrel | mov.l @(84,pc),r8 */ /* vbr */
    UINT16_C(0x482E), /* ldc-vbr | ldc r8,vbr */ /* VBR */
    UINT16_C(0xD915), /* core:mov-l-pcrel | mov.l @(84,pc),r9 */ /* mailbox */
    UINT16_C(0xD116), /* core:mov-l-pcrel | mov.l @(88,pc),r1 */ /* initial log pointer */
    UINT16_C(0x2912), /* core:mov-l-store | mov.l r1,@r9 */ /* log pointer at mailbox word 0 */
    UINT16_C(0xDA16), /* core:mov-l-pcrel | mov.l @(88,pc),r10 */ /* IPRA address */
    UINT16_C(0xD216), /* core:mov-l-pcrel | mov.l @(88,pc),r2 */ /* IPRA value, the patched datum */
    UINT16_C(0x2A21), /* core:mov-w-store | mov.w r2,@r10 */ /* TMU0 level */
    UINT16_C(0xDB16), /* core:mov-l-pcrel | mov.l @(88,pc),r11 */ /* TCNT0 address */
    UINT16_C(0xD317), /* core:mov-l-pcrel | mov.l @(92,pc),r3 */ /* TCNT0 value, the patched datum */
    UINT16_C(0x2B32), /* core:mov-l-store | mov.l r3,@r11 */ /* TCNT0 = n */
    UINT16_C(0xDC17), /* core:mov-l-pcrel | mov.l @(92,pc),r12 */ /* TCR0 address */
    UINT16_C(0xE320), /* core:mov-imm | mov #32,r3 */
    UINT16_C(0x2C31), /* core:mov-w-store | mov.w r3,@r12 */ /* TCR0 = UNIE, /4 */
    UINT16_C(0xDD16), /* core:mov-l-pcrel | mov.l @(88,pc),r13 */ /* IML6 NRM address */
    UINT16_C(0xD417), /* core:mov-l-pcrel | mov.l @(92,pc),r4 */ /* IML6 value, the patched datum */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */
    UINT16_C(0xDB17), /* core:mov-l-pcrel | mov.l @(92,pc),r11 */ /* ISTNRM address */
    UINT16_C(0xD217), /* core:mov-l-pcrel | mov.l @(92,pc),r2 */ /* both */
    UINT16_C(0x2B22), /* core:mov-l-store | mov.l r2,@r11 */ /* clear stale bits */
    UINT16_C(0xDC17), /* core:mov-l-pcrel | mov.l @(92,pc),r12 */ /* vint */
    UINT16_C(0xD318), /* core:mov-l-pcrel | mov.l @(96,pc),r3 */ /* pair */
    UINT16_C(0x2C32), /* core:mov-l-store | mov.l r3,@r12 */ /* SPG_VBLANK_INT */
    UINT16_C(0xDD18), /* core:mov-l-pcrel | mov.l @(96,pc),r13 */ /* load */
    UINT16_C(0xD418), /* core:mov-l-pcrel | mov.l @(96,pc),r4 */ /* loadv */
    UINT16_C(0x2D42), /* core:mov-l-store | mov.l r4,@r13 */ /* SPG_LOAD store, the 26th instruction */
    UINT16_C(0xDE18), /* core:mov-l-pcrel | mov.l @(96,pc),r14 */ /* TSTR address */
    UINT16_C(0xD619), /* core:mov-l-pcrel | mov.l @(100,pc),r6 */ /* TSTR value, the patched datum */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x0009), /* core:nop | nop */ /* padding that places the TSTR store */
    UINT16_C(0x2E60), /* core:mov-b-store | mov.b r6,@r14 */ /* TSTR store */
    UINT16_C(0xD714), /* core:mov-l-pcrel | mov.l @(80,pc),r7 */ /* SR with MD, IMASK 0 */
    UINT16_C(0x470E), /* ldc-sr | ldc r7,sr */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0xFE00), /* data:vbr-value-lo | .word 0xFE00 */
    UINT16_C(0x8C00), /* data:vbr-value-hi | .word 0x8C00 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x0008), /* data:log-pointer-lo | .word 0x0008 */
    UINT16_C(0x8C02), /* data:log-pointer-hi | .word 0x8C02 */
    UINT16_C(0x0004), /* data:ipra-address-lo | .word 0x0004 */
    UINT16_C(0xFFD0), /* data:ipra-address-hi | .word 0xFFD0 */
    UINT16_C(0x0000), /* data:ipra-value-lo | .word 0x0000 */ /* the patched halfword */
    UINT16_C(0x0000), /* data:ipra-value-hi | .word 0x0000 */
    UINT16_C(0x000C), /* data:tcnt0-address-lo | .word 0x000C */
    UINT16_C(0xFFD8), /* data:tcnt0-address-hi | .word 0xFFD8 */
    UINT16_C(0x0000), /* data:tcnt0-value-lo | .word 0x0000 */ /* the patched value, both halfwords */
    UINT16_C(0x0000), /* data:tcnt0-value-hi | .word 0x0000 */
    UINT16_C(0x0010), /* data:tcr0-address-lo | .word 0x0010 */
    UINT16_C(0xFFD8), /* data:tcr0-address-hi | .word 0xFFD8 */
    UINT16_C(0x6930), /* data:iml6-address-lo | .word 0x6930 */
    UINT16_C(0xA05F), /* data:iml6-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:iml6-value-lo | .word 0x0008 */ /* the patched halfword */
    UINT16_C(0x0000), /* data:iml6-value-hi | .word 0x0000 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0018), /* data:ist-clear-both-lo | .word 0x0018 */
    UINT16_C(0x0000), /* data:ist-clear-both-hi | .word 0x0000 */
    UINT16_C(0x80CC), /* data:vblank-int-address-lo | .word 0x80CC */
    UINT16_C(0xA05F), /* data:vblank-int-address-hi | .word 0xA05F */
    UINT16_C(0x0104), /* data:vint-pair-a-lo | .word 0x0104 */
    UINT16_C(0x0015), /* data:vint-pair-a-hi | .word 0x0015 */
    UINT16_C(0x80D8), /* data:spg-load-address-lo | .word 0x80D8 */
    UINT16_C(0xA05F), /* data:spg-load-address-hi | .word 0xA05F */
    UINT16_C(0x0359), /* data:load-vga-lo | .word 0x0359 */
    UINT16_C(0x020C), /* data:load-vga-hi | .word 0x020C */
    UINT16_C(0x0004), /* data:tstr-address-lo | .word 0x0004 */
    UINT16_C(0xFFD8), /* data:tstr-address-hi | .word 0xFFD8 */
    UINT16_C(0x0000), /* data:tstr-value-lo | .word 0x0000 */ /* the patched halfword */
    UINT16_C(0x0000), /* data:tstr-value-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:sr-md1-lo | .word 0x0000 */
    UINT16_C(0x4000)  /* data:sr-md1-hi | .word 0x4000 */
};

/* COIN handler: logs INTEVT as its fifth instruction, then SPC; INTEVT 0x320 acknowledges bit 3 of ISTNRM, INTEVT 0x400 writes 0x0020
 * to TCR0 (UNF clear, UNIE kept); both paths read ISTNRM and TCR0 back into the log before the RTE. */
static const uint16_t suite_coin_handler_words[] = {
    UINT16_C(0xD00D), /* core:mov-l-pcrel | mov.l @(52,pc),r0 */ /* mailbox address */
    UINT16_C(0x6102), /* core:mov-l-load | mov.l @r0,r1 */ /* the log pointer */
    UINT16_C(0xD40D), /* core:mov-l-pcrel | mov.l @(52,pc),r4 */ /* INTEVT address */
    UINT16_C(0x6442), /* core:mov-l-load | mov.l @r4,r4 */ /* INTEVT */
    UINT16_C(0x2142), /* core:mov-l-store | mov.l r4,@r1 */ /* INTEVT into the log, the fifth instruction */
    UINT16_C(0x0542), /* stc-spc | stc spc,r5 */
    UINT16_C(0x1151), /* core:mov-l-disp-store | mov.l r5,@(4,r1) */ /* SPC into the log */
    UINT16_C(0xD50C), /* core:mov-l-pcrel | mov.l @(48,pc),r5 */ /* 0x400 */
    UINT16_C(0x2458), /* core:tst-reg | tst r5,r4 */ /* T when INTEVT shares no bit with 0x400 */
    UINT16_C(0x8B03), /* core:bf | bf .+10 */ /* T clear: the timer path */
    UINT16_C(0xD20B), /* core:mov-l-pcrel | mov.l @(44,pc),r2 */ /* ISTNRM address */
    UINT16_C(0xD70C), /* core:mov-l-pcrel | mov.l @(48,pc),r7 */ /* value 8 */
    UINT16_C(0xA003), /* core:bra | bra .+10 */ /* to the common tail */
    UINT16_C(0x2272), /* core:mov-l-store | mov.l r7,@r2 */ /* slot: acknowledge bit 3 */
    UINT16_C(0xD30B), /* core:mov-l-pcrel | mov.l @(44,pc),r3 */ /* TCR0 address */
    UINT16_C(0xE720), /* core:mov-imm | mov #32,r7 */
    UINT16_C(0x2371), /* core:mov-w-store | mov.w r7,@r3 */ /* clear UNF, keep UNIE */
    UINT16_C(0xD208), /* core:mov-l-pcrel | mov.l @(32,pc),r2 */ /* ISTNRM address */
    UINT16_C(0x6222), /* core:mov-l-load | mov.l @r2,r2 */ /* ISTNRM after the acknowledge */
    UINT16_C(0x1122), /* core:mov-l-disp-store | mov.l r2,@(8,r1) */ /* ISTNRM into the log */
    UINT16_C(0xD308), /* core:mov-l-pcrel | mov.l @(32,pc),r3 */ /* TCR0 address */
    UINT16_C(0x6331), /* core:mov-w-load | mov.w @r3,r3 */ /* TCR0 after the acknowledge */
    UINT16_C(0x1133), /* core:mov-l-disp-store | mov.l r3,@(12,r1) */ /* TCR0 into the log */
    UINT16_C(0x7110), /* core:add-imm | add #16,r1 */ /* four words per entry */
    UINT16_C(0x2012), /* core:mov-l-store | mov.l r1,@r0 */ /* the moved pointer */
    UINT16_C(0x002B), /* core:rte | rte */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:pad | .word 0x0000 */
    UINT16_C(0x0000), /* data:mailbox-lo | .word 0x0000 */
    UINT16_C(0x8C02), /* data:mailbox-hi | .word 0x8C02 */
    UINT16_C(0x0028), /* data:intevt-address-lo | .word 0x0028 */
    UINT16_C(0xFF00), /* data:intevt-address-hi | .word 0xFF00 */
    UINT16_C(0x0400), /* data:mask-tmu-lo | .word 0x0400 */
    UINT16_C(0x0000), /* data:mask-tmu-hi | .word 0x0000 */
    UINT16_C(0x6900), /* data:istnrm-address-lo | .word 0x6900 */
    UINT16_C(0xA05F), /* data:istnrm-address-hi | .word 0xA05F */
    UINT16_C(0x0008), /* data:ist-clear-bit3-lo | .word 0x0008 */
    UINT16_C(0x0000), /* data:ist-clear-bit3-hi | .word 0x0000 */
    UINT16_C(0x0010), /* data:tcr0-address-lo | .word 0x0010 */
    UINT16_C(0xFFD8)  /* data:tcr0-address-hi | .word 0xFFD8 */
};

#define SUITE_COIN_IPRA_INDEX 52U /* the low halfword of the IPRA value in the COIN array */
#define SUITE_COIN_TCNT_INDEX 56U /* both halfwords of the TCNT0 value in the COIN array */
#define SUITE_COIN_IML_INDEX 62U /* the low halfword of the IML6 NRM value in the COIN array */
#define SUITE_COIN_TSTR_INDEX 78U /* the low halfword of the TSTR value in the COIN array */
#define SUITE_COIN_WORDS 82U /* the length of the COIN main array */
#define SUITE_COIN_STORE UINT64_C(5) /* derived: the INTEVT store is the fifth instruction of the COIN handler, so the first log word is written five retired after the entry */
#define SUITE_COIN_TSTR_ANCHOR UINT64_C(43) /* derived: the TSTR store is instruction 43 counting the four prologue instructions; the write retires at count 42 and the timer phase is anchored one later at 43 */
#define SUITE_COIN_TICK UINT64_C(16) /* derived: at TPSC 0 the count steps once per 16 retired instructions from the start instant, and the first underflow is one count after the value reaches zero */
/* COIN-GEN-END */
/* Reads the log pointer of the logging handler and counts the entries it recorded. */
static int log_count(const db_machine *machine, unsigned *count) {
    uint32_t pointer = 0U;
    CHECK(word_at(machine, 0U, &pointer) && pointer >= SUITE_LOG_BASE && ((pointer - SUITE_LOG_BASE) & 3U) == 0U);
    *count = (pointer - SUITE_LOG_BASE) / 4U;
    return 0;
}

static int load_prio_words(db_machine *machine, const uint16_t *main_words, size_t count, const patch *patches, size_t patch_count) {
    return load_image_with(machine, main_words, count, suite_prio_handler_words, sizeof(suite_prio_handler_words) / sizeof(suite_prio_handler_words[0]),
                           patches, patch_count, 1); /* the priority and schedule guests are clocked */
}

static int outside_vector(const db_snapshot *snap) {
    return snap->pc < SUITE_VECTOR_ENTRY || snap->pc >= SUITE_VECTOR_ENTRY + UINT32_C(0x100);
}

/* reenter: the tracer guest at the first in event. The due count is 17 + 1,652,445 = 1,652,462, even, so the entry waits for the
 * slot of the park bra and is taken at 1,652,463; the first entry retires 14 instructions to 1,652,477 and the handler keeps
 * entering after that when it does not clear the source: every later entry retires 11. */
static int group_reenter(void) {
    db_machine *machine = NULL;
    db_snapshot snap;
    patch noop[1];
    noop[0].index = SUITE_HANDLER_WORD + 11U; noop[0].value = UINT32_C(0x0009); noop[0].wide = 0; /* the ISTNRM write word of the handler */
    current_row = "uncleared";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_main_words, sizeof(suite_main_words) / sizeof(suite_main_words[0]), noop, 1U));
    CHECK(run_to(machine, SUITE_REENTER_END) == 0);
    CHECK(counter_is(machine, 1U) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pending_branch == 0U && snap.pc == SUITE_SPC_LOOP); /* returned, not yet entered again */
    CHECK(run_to(machine, SUITE_REENTER_END + SUITE_REENTER_FEW) == 0);
    CHECK(counter_is(machine, 10U) == 0); /* derived: 1 plus 99 over 11 is 1 plus 9 more entries */
    CHECK(run_to(machine, SUITE_REENTER_END + SUITE_REENTER_MORE) == 0);
    CHECK(counter_is(machine, 101U) == 0); /* derived: 1 plus 1,100 over 11 is 1 plus 100 more entries */
    db_destroy(machine);

    machine = NULL;
    current_row = "cleared";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_main_words, sizeof(suite_main_words) / sizeof(suite_main_words[0]), NULL, 0U));
    CHECK(run_to(machine, SUITE_REENTER_END) == 0);
    CHECK(counter_is(machine, 1U) == 0);
    CHECK(run_to(machine, SUITE_REENTER_END + SUITE_REENTER_MORE) == 0);
    CHECK(counter_is(machine, 1U) == 0); /* the same budget, one event, one entry */
    db_destroy(machine);
    return 0;
}

typedef struct prio_row {
    const char *name;
    uint32_t ipra; /* IPRA value: the TMU0 level in bits 15 to 12 */
    uint32_t iml6;
    uint32_t iml2;
    uint32_t first;
    uint32_t second;
} prio_row;

static const prio_row prio_rows[] = {
    {"irl6-before-irl2", UINT32_C(0x0000), UINT32_C(0x08), UINT32_C(0x10), UINT32_C(0x320), UINT32_C(0x3A0)}, /* derived: level 6 outranks level 2, the second entry follows once bit 3 is cleared (irl-highest-level-wins) */
    {"irl6-wins-tie-with-tmu6", UINT32_C(0x6000), UINT32_C(0x08), UINT32_C(0x00), UINT32_C(0x320), UINT32_C(0x400)}, /* derived: IPRA level 6 equals the IRL level 6 and the IRL source goes first (irl-wins-tie-with-tmu0) */
    {"tmu8-before-irl6", UINT32_C(0x8000), UINT32_C(0x08), UINT32_C(0x00), UINT32_C(0x400), UINT32_C(0x320)} /* derived: IPRA level 8 outranks the IRL level 6, so the timer entry comes first (irl-highest-level-wins) */
};

static int prio_case(const prio_row *row) {
    db_machine *machine = NULL;
    patch patches[3];
    unsigned count = 0U;
    uint32_t value = 0U;
    current_row = row->name;
    patches[0].index = 50U; patches[0].value = row->ipra; patches[0].wide = 0;
    patches[1].index = 58U; patches[1].value = row->iml6; patches[1].wide = 0;
    patches[2].index = 62U; patches[2].value = row->iml2; patches[2].wide = 0;
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_prio_words(machine, suite_prio_words, sizeof(suite_prio_words) / sizeof(suite_prio_words[0]), patches, 3U));
    /* The guest holds BL while it polls, so nothing enters before the in event at 33 + 1,652,445 = 1,652,478. */
    CHECK(run_to(machine, SUITE_ANCHOR_PRIO + SUITE_OFFSET_IN_A - 8U) == 0);
    CHECK(log_count(machine, &count) == 0 && count == 0U);
    CHECK(run_to(machine, SUITE_PRIO_BOUND) == 0);
    CHECK(log_count(machine, &count) == 0 && count == 2U);
    CHECK(word_at(machine, 2U, &value) && value == row->first);
    CHECK(word_at(machine, 3U, &value) && value == row->second);
    CHECK(run_to(machine, SUITE_PRIO_FAR) == 0);
    CHECK(log_count(machine, &count) == 0 && count == 2U); /* both sources cleared, nothing more before the next frame */
    db_destroy(machine);
    return 0;
}

/* priority: the fixed processing order at a shared boundary (the timer before the SPG) is declared in the table and only
 * stated here; the test of a boundary that both fall due on belongs to the next phase. */
static int group_priority(void) {
    for (size_t i = 0U; i < sizeof(prio_rows) / sizeof(prio_rows[0]); ++i) CHECK(prio_case(&prio_rows[i]) == 0);
    return 0;
}

typedef struct sched_row {
    uint64_t due; /* absolute retired count at which the event is due */
    uint64_t entry; /* retired count at which the entry is taken, the first count at or after due with no delay slot pending */
    uint32_t intevt;
} sched_row;

/* Anchor 24 (20 plus the clock prologue). The park bra is the 27th instruction (23 plus the prologue), so a request enters at an even retired count at first. Every entry
 * retires 19 instructions, an odd number, so the phase flips after each entry. */
static const sched_row sched_a_rows[] = {
    {UINT64_C(133491), UINT64_C(133492), UINT32_C(0x3A0)}, /* derived: old values plus the 4-instruction clock prologue; out frame 0, 24 plus 133,467, odd so the entry waits one count for the slot */
    {UINT64_C(1652469), UINT64_C(1652469), UINT32_C(0x320)}, /* derived: old values plus the 4-instruction clock prologue; in frame 0, 24 plus 1,652,445, odd and the phase is odd after the 19 of the first entry */
    {UINT64_C(3470158), UINT64_C(3470158), UINT32_C(0x3A0)}, /* derived: old values plus the 4-instruction clock prologue; out frame 1, 24 plus 3,470,134, even and the phase is even after the second entry */
    {UINT64_C(4989136), UINT64_C(4989137), UINT32_C(0x320)}, /* derived: old values plus the 4-instruction clock prologue; in frame 1, 24 plus 4,989,112, even and the phase is odd after the third entry */
    {UINT64_C(6806824), UINT64_C(6806824), UINT32_C(0x3A0)}, /* derived: old values plus the 4-instruction clock prologue; out frame 2, 24 plus 6,806,800, even and the phase is even after the fourth entry */
    {UINT64_C(8325802), UINT64_C(8325803), UINT32_C(0x320)}, /* derived: old values plus the 4-instruction clock prologue; in frame 2, 24 plus 8,325,778, even and the phase is odd after the fifth entry */
    {UINT64_C(10143491), UINT64_C(10143492), UINT32_C(0x3A0)}, /* derived: old values plus the 4-instruction clock prologue; out frame 3, 24 plus 10,143,467, odd and the phase is even after the sixth entry */
    {UINT64_C(11662469), UINT64_C(11662469), UINT32_C(0x320)} /* derived: old values plus the 4-instruction clock prologue; in frame 3, 24 plus 11,662,445, odd and the phase is odd after the seventh entry */
};

static const sched_row sched_b_rows[] = {
    {UINT64_C(133491), UINT64_C(133492), UINT32_C(0x3A0)}, /* derived: old values plus the 4-instruction clock prologue; out frame 0, 24 plus 133,467, odd so the entry waits one count for the slot */
    {UINT64_C(3304913), UINT64_C(3304913), UINT32_C(0x320)}, /* derived: old values plus the 4-instruction clock prologue; in frame 0, 24 plus 3,304,889, odd and the phase is odd after the first entry */
    {UINT64_C(3470158), UINT64_C(3470158), UINT32_C(0x3A0)}, /* derived: old values plus the 4-instruction clock prologue; out frame 1, 24 plus 3,470,134, even and the phase is even after the second entry */
    {UINT64_C(6641580), UINT64_C(6641581), UINT32_C(0x320)}, /* derived: old values plus the 4-instruction clock prologue; in frame 1, 24 plus 6,641,556, even and the phase is odd after the third entry */
    {UINT64_C(6806824), UINT64_C(6806824), UINT32_C(0x3A0)}, /* derived: old values plus the 4-instruction clock prologue; out frame 2, 24 plus 6,806,800, even and the phase is even after the fourth entry */
    {UINT64_C(9978247), UINT64_C(9978247), UINT32_C(0x320)}, /* derived: old values plus the 4-instruction clock prologue; in frame 2, 24 plus 9,978,223, odd and the phase is odd after the fifth entry */
    {UINT64_C(10143491), UINT64_C(10143492), UINT32_C(0x3A0)}, /* derived: old values plus the 4-instruction clock prologue; out frame 3, 24 plus 10,143,467, odd and the phase is even after the sixth entry */
    {UINT64_C(13314913), UINT64_C(13314913), UINT32_C(0x320)} /* derived: old values plus the 4-instruction clock prologue; in frame 3, 24 plus 13,314,889, odd and the phase is odd after the seventh entry */
};

/* One pair over four frames: for each event the machine one count before the entry and at the entry count is still outside the
 * vector area with the log unchanged, one count later the first handler word has retired, and after the 19 instructions the log
 * holds the event code and the machine is back at the park bra. An entry waits a count behind a pending slot, which is
 * asserted from the table. A defect that moves every event by one count is caught by the half of the events whose parity it
 * changes; the exact retired counts of the first frame are swept in group bits. */
static int sched_pair(const char *name, uint32_t pair, const sched_row *rows, size_t count) {
    db_machine *machine = NULL;
    patch pair_patch[1];
    pair_patch[0].index = 44U; pair_patch[0].value = pair; pair_patch[0].wide = 1;
    current_row = name;
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_prio_words(machine, suite_sched_words, sizeof(suite_sched_words) / sizeof(suite_sched_words[0]), pair_patch, 1U));
    for (size_t k = 0U; k < count; ++k) {
        const sched_row *row = &rows[k];
        db_snapshot snap;
        unsigned entries = 0U;
        uint32_t value = 0U;
        CHECK(row->entry == row->due || row->entry == row->due + 1U);
        CHECK(run_to(machine, row->entry - 1U) == 0);
        CHECK(log_count(machine, &entries) == 0 && entries == (unsigned)k);
        CHECK(db_inspect(machine, &snap) == DB_OK && outside_vector(&snap));
        if (row->entry == row->due + 1U) CHECK(snap.pending_branch != 0U); /* due inside the slot of the park bra, taken after it */
        CHECK(run_to(machine, row->entry) == 0);
        CHECK(log_count(machine, &entries) == 0 && entries == (unsigned)k);
        CHECK(db_inspect(machine, &snap) == DB_OK && outside_vector(&snap) && snap.pending_branch == 0U);
        CHECK(run_to(machine, row->entry + 1U) == 0);
        CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_VECTOR_ENTRY + 2U);
        CHECK(run_to(machine, row->entry + SUITE_PRIO_PATH) == 0);
        CHECK(log_count(machine, &entries) == 0 && entries == (unsigned)k + 1U);
        CHECK(word_at(machine, 2U + (unsigned)k, &value) && value == row->intevt);
        CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_ENTRY + SUITE_PROLOGUE_BYTES + 2U * 22U && snap.pending_branch == 0U); /* back at the park bra */
    }
    db_destroy(machine);
    return 0;
}

/* One pair of the polling guest: the first-seen iteration of each loop, its two stores, and the line numbers it saw. */
static int lines_pair(const char *name, uint32_t pair, uint64_t in_load, uint32_t in_line, uint32_t distance) {
    db_machine *machine = NULL;
    patch pair_patch[1];
    uint32_t value = 0U;
    pair_patch[0].index = 38U; pair_patch[0].value = pair; pair_patch[0].wide = 1;
    current_row = name;
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words_clocked(machine, suite_lines_words, sizeof(suite_lines_words) / sizeof(suite_lines_words[0]), pair_patch, 1U));
    /* The iteration before the first sight stored status 20 (its STATUS load is at retired 133,478, d 133,463, pixel 18,017). */
    CHECK(run_to(machine, SUITE_LINES_OUT_LOAD - 2U) == 0);
    CHECK(word_at(machine, 0U, &value) && value == 0U);
    CHECK(word_at(machine, 1U, &value) && value == 20U);
    CHECK(run_to(machine, SUITE_LINES_OUT_LOAD + 2U) == 0);
    CHECK(word_at(machine, 0U, &value) && value == 0U); /* the load retires at the next count, the store one count later */
    CHECK(run_to(machine, SUITE_LINES_OUT_LOAD + 3U) == 0);
    CHECK(word_at(machine, 0U, &value) && value == UINT32_C(0x10)); /* the out bit, first seen by this iteration */
    CHECK(run_to(machine, SUITE_LINES_OUT_LOAD + 4U) == 0);
    CHECK(word_at(machine, 1U, &value) && value == 21U); /* the line at the instant the out bit is first seen */
    CHECK(run_to(machine, in_load - 2U) == 0);
    CHECK(word_at(machine, 2U, &value) && value == UINT32_C(0x10)); /* the second loop still reads the out bit alone */
    CHECK(word_at(machine, 3U, &value) && value == in_line - 1U); /* the iteration before still saw the line before */
    CHECK(run_to(machine, in_load + 2U) == 0);
    CHECK(word_at(machine, 2U, &value) && value == UINT32_C(0x10)); /* the load retires at the next count, the store one count later */
    CHECK(run_to(machine, in_load + 3U) == 0);
    CHECK(word_at(machine, 2U, &value) && value == UINT32_C(0x18)); /* the in bit, first seen by this iteration */
    CHECK(run_to(machine, in_load + 4U) == 0);
    CHECK(word_at(machine, 3U, &value) && value == in_line); /* the line at the instant the in bit is first seen */
    CHECK(in_line - 21U == distance); /* the guest sees the distance as lines, not as retired counts */
    db_destroy(machine);
    return 0;
}

static int group_schedule(void) {
    /* No drift: three frames later every event sits exactly 10,010,000 retired later, since three frames are a whole number
     * of 27 pixel-clock units and a single frame is 3,336,666.67. */
    CHECK(SUITE_OFFSET_IN_A4 - SUITE_OFFSET_IN_A == SUITE_THREE_FRAMES);
    CHECK(SUITE_OFFSET_OUT_A4 - SUITE_OFFSET_OUT_A == SUITE_THREE_FRAMES);
    CHECK(SUITE_OFFSET_IN_B4 - SUITE_OFFSET_IN_B == SUITE_THREE_FRAMES);
    CHECK(SUITE_OFFSET_IN_A2 - SUITE_OFFSET_IN_A == UINT64_C(3336667) && SUITE_OFFSET_IN_A3 - SUITE_OFFSET_IN_A2 == UINT64_C(3336666));
    CHECK(SUITE_OFFSET_OUT_A2 - SUITE_OFFSET_OUT_A == UINT64_C(3336667) && SUITE_OFFSET_OUT_A3 - SUITE_OFFSET_OUT_A2 == UINT64_C(3336666));
    CHECK(SUITE_OFFSET_IN_B2 - SUITE_OFFSET_IN_B == UINT64_C(3336667) && SUITE_OFFSET_IN_B3 - SUITE_OFFSET_IN_B2 == UINT64_C(3336667));
    for (size_t k = 0U; k < 8U; k += 2U) { /* the table rows follow the event constants */
        CHECK(sched_a_rows[k].due == SUITE_ANCHOR_SCHED + (k == 0U ? SUITE_OFFSET_OUT_A : k == 2U ? SUITE_OFFSET_OUT_A2 : k == 4U ? SUITE_OFFSET_OUT_A3 : SUITE_OFFSET_OUT_A4));
        CHECK(sched_b_rows[k].due == sched_a_rows[k].due);
    }
    CHECK(sched_a_rows[1].due == SUITE_ANCHOR_SCHED + SUITE_OFFSET_IN_A && sched_a_rows[3].due == SUITE_ANCHOR_SCHED + SUITE_OFFSET_IN_A2);
    CHECK(sched_a_rows[5].due == SUITE_ANCHOR_SCHED + SUITE_OFFSET_IN_A3 && sched_a_rows[7].due == SUITE_ANCHOR_SCHED + SUITE_OFFSET_IN_A4);
    CHECK(sched_b_rows[1].due == SUITE_ANCHOR_SCHED + SUITE_OFFSET_IN_B && sched_b_rows[3].due == SUITE_ANCHOR_SCHED + SUITE_OFFSET_IN_B2);
    CHECK(sched_b_rows[5].due == SUITE_ANCHOR_SCHED + SUITE_OFFSET_IN_B3 && sched_b_rows[7].due == SUITE_ANCHOR_SCHED + SUITE_OFFSET_IN_B4);
    CHECK(sched_pair("pair-a-four-frames", UINT32_C(0x00150104), sched_a_rows, sizeof(sched_a_rows) / sizeof(sched_a_rows[0])) == 0);
    CHECK(sched_pair("pair-b-four-frames", UINT32_C(0x00150208), sched_b_rows, sizeof(sched_b_rows) / sizeof(sched_b_rows[0])) == 0);
    /* The distances seen through STATUS: 260 minus 21 is 239 lines and 520 minus 21 is 499 lines. */
    CHECK(SUITE_LINES_IN_LOAD_A - SUITE_LINES_OUT_LOAD > SUITE_DISTANCE_A - 14U && SUITE_LINES_IN_LOAD_A - SUITE_LINES_OUT_LOAD < SUITE_DISTANCE_A + 14U);
    CHECK(SUITE_LINES_IN_LOAD_B - SUITE_LINES_OUT_LOAD > SUITE_DISTANCE_B - 14U && SUITE_LINES_IN_LOAD_B - SUITE_LINES_OUT_LOAD < SUITE_DISTANCE_B + 14U);
    CHECK(lines_pair("lines-pair-a", UINT32_C(0x00150104), SUITE_LINES_IN_LOAD_A, 260U, 239U) == 0);
    CHECK(lines_pair("lines-pair-b", UINT32_C(0x00150208), SUITE_LINES_IN_LOAD_B, 520U, 499U) == 0);
    return 0;
}

typedef struct stat_row {
    const char *name;
    uint32_t address_low; /* low halfword of the read address: STATUS 0x810C or ISTNRM 0x6900 */
    uint32_t spin; /* k: the first of the three reads executes at d = 2k + 2 counts after the anchor */
    uint32_t reads[3];
    uint32_t before; /* the read before the SPG_LOAD store */
    uint32_t load; /* the SPG_LOAD word the guest stores */
    uint32_t pair; /* the SPG_VBLANK_INT word the guest stores */
} stat_row;

#define SUITE_LOAD_STAT_858 UINT32_C(0x020C0359) /* guest-load-vga: 858 columns */
#define SUITE_LOAD_STAT_859 UINT32_C(0x020C035A) /* guest-load-859-columns */
#define SUITE_PAIR_STAT_A UINT32_C(0x00150104) /* guest-vint-pair-a */
#define SUITE_PAIR_STAT_D UINT32_C(0x001A0104) /* guest-vint-pair-d */

/* STATUS is the floor of floor(d * 27 / 200) over the column count, modulo 525, d counts after the anchor; the in and out events are
 * the first d with floor(d * 27 / 200) at or above the event pixel. The reads at d, d + 1 and d + 2 straddle one boundary each; bits 31
 * to 10 of every read are checked zero, and the other flag bits of the status word are zero by declaration, not sourced. The
 * 859-column rows are the only ones where 200 times the event pixel is not a multiple of 3 modulo 27 at the out line, so the
 * rounding up of the event time is visible there: out line 26 is pixel 22,334, 22,334 x 200 = 4,466,800 and 27 x 165,437 = 4,466,799. */
static const stat_row stat_rows[] = {
    {"first-line", UINT32_C(0x810C), UINT32_C(3176), {0U, 0U, 1U}, 0U, SUITE_LOAD_STAT_858, SUITE_PAIR_STAT_A}, /* derived: d 6,354 and 6,355 are pixel 857 and line 0, d 6,356 is pixel 858 and line 1 (status-line-closed-form) */
    {"frame-wrap", UINT32_C(0x810C), UINT32_C(1668332), {524U, 0U, 0U}, 0U, SUITE_LOAD_STAT_858, SUITE_PAIR_STAT_A}, /* derived: d 3,336,666 is pixel 450,449 and line 524, d 3,336,667 is pixel 450,450 and line 525 modulo 525 is 0 (wrap-count-plus-one) */
    {"around-out", UINT32_C(0x810C), UINT32_C(66732), {20U, 21U, 21U}, 0U, SUITE_LOAD_STAT_858, SUITE_PAIR_STAT_A}, /* derived: d 133,466 is pixel 18,017 and line 20, d 133,467 is pixel 18,018 and line 21 (status-line-closed-form) */
    {"latch-at-out", UINT32_C(0x6900), UINT32_C(66732), {0U, 16U, 16U}, 0U, SUITE_LOAD_STAT_858, SUITE_PAIR_STAT_A}, /* derived: the same counts read ISTNRM, bit 4 is clear at 133,466 and set at 133,467, the retired count of the line change (status-latch-same-retired) */
    {"col859-out26-before", UINT32_C(0x6900), UINT32_C(82717), {0U, 0U, 16U}, 0U, SUITE_LOAD_STAT_859, SUITE_PAIR_STAT_D}, /* derived: ISTNRM at d 165,436 and 165,437 reads 0 and at 165,438 reads 16, the ceiling of 4,466,800 over 27 (a floor or a plus-25 rounding gives 165,437) */
    {"col859-out26-at", UINT32_C(0x6900), UINT32_C(82718), {16U, 16U, 16U}, 0U, SUITE_LOAD_STAT_859, SUITE_PAIR_STAT_D}, /* derived: ISTNRM at d 165,438 and after reads 16 and the latch stays set */
    {"sweep-859-out-26", UINT32_C(0x810C), UINT32_C(82717), {25U, 25U, 26U}, 0U, SUITE_LOAD_STAT_859, SUITE_PAIR_STAT_D}, /* derived: d 165,436 and 165,437 are pixel 22,333 and line 25, d 165,438 is pixel 22,334 (26 x 859) and line 26, the out event instruction */
    {"sweep-858-anchor", UINT32_C(0x810C), UINT32_C(1), {0U, 0U, 0U}, 0U, SUITE_LOAD_STAT_858, SUITE_PAIR_STAT_A}, /* derived: d 4, 5 and 6 are pixel 0 and line 0, the line field is zero up to the first line change (status-before-load-zero) */
    {"sweep-859-anchor", UINT32_C(0x810C), UINT32_C(1), {0U, 0U, 0U}, 0U, SUITE_LOAD_STAT_859, SUITE_PAIR_STAT_D}, /* derived: d 4, 5 and 6 are pixel 0 and line 0 at 859 columns */
    {"sweep-859-first-line", UINT32_C(0x810C), UINT32_C(3180), {0U, 1U, 1U}, 0U, SUITE_LOAD_STAT_859, SUITE_PAIR_STAT_D}, /* derived: d 6,362 is pixel 858 and line 0, d 6,363 is pixel 859 (171,801 over 200) and line 1 */
    {"sweep-859-around-out", UINT32_C(0x810C), UINT32_C(66810), {20U, 21U, 21U}, 0U, SUITE_LOAD_STAT_859, SUITE_PAIR_STAT_D}, /* derived: d 133,622 is pixel 18,038 and line 20, d 133,623 is pixel 18,039 (21 x 859) and line 21 */
    {"sweep-858-in-260", UINT32_C(0x810C), UINT32_C(826221), {259U, 260U, 260U}, 0U, SUITE_LOAD_STAT_858, SUITE_PAIR_STAT_A}, /* derived: d 1,652,444 is pixel 223,079 and line 259, d 1,652,445 is pixel 223,080 (260 x 858) and line 260, the in event instruction */
    {"sweep-859-in-260", UINT32_C(0x810C), UINT32_C(827184), {259U, 260U, 260U}, 0U, SUITE_LOAD_STAT_859, SUITE_PAIR_STAT_D}, /* derived: d 1,654,370 is pixel 223,339 and line 259, d 1,654,371 is pixel 223,340 (260 x 859) and line 260, the in event instruction */
    {"sweep-858-line-261", UINT32_C(0x810C), UINT32_C(829398), {260U, 260U, 261U}, 0U, SUITE_LOAD_STAT_858, SUITE_PAIR_STAT_A}, /* derived: d 1,658,799 is pixel 223,937 and line 260, d 1,658,800 is pixel 223,938 (261 x 858) and line 261 */
    {"sweep-859-line-261", UINT32_C(0x810C), UINT32_C(830365), {260U, 260U, 261U}, 0U, SUITE_LOAD_STAT_859, SUITE_PAIR_STAT_D}, /* derived: d 1,660,733 is pixel 224,198 and line 260, d 1,660,734 is pixel 224,199 (261 x 859) and line 261 */
    {"sweep-858-line-524", UINT32_C(0x810C), UINT32_C(1665154), {523U, 523U, 524U}, 0U, SUITE_LOAD_STAT_858, SUITE_PAIR_STAT_A}, /* derived: d 3,330,311 is pixel 449,591 and line 523, d 3,330,312 is pixel 449,592 (524 x 858) and line 524 */
    {"sweep-859-line-524", UINT32_C(0x810C), UINT32_C(1667095), {523U, 524U, 524U}, 0U, SUITE_LOAD_STAT_859, SUITE_PAIR_STAT_D}, /* derived: d 3,334,192 is pixel 450,115 and line 523, d 3,334,193 is pixel 450,116 (524 x 859) and line 524 */
    {"sweep-859-frame-wrap", UINT32_C(0x810C), UINT32_C(1670276), {524U, 524U, 0U}, 0U, SUITE_LOAD_STAT_859, SUITE_PAIR_STAT_D} /* derived: d 3,340,555 is pixel 450,974 and line 524, d 3,340,556 is pixel 450,975 (525 x 859) and line 525 modulo 525 is 0 (wrap-count-plus-one) */
};

static int stat_case(const stat_row *row) {
    db_machine *machine = NULL;
    db_snapshot snap;
    patch patches[4];
    uint32_t value = 0U;
    const uint64_t first_read = 15U + SUITE_PROLOGUE_RETIRED + 2U * (uint64_t)row->spin; /* retired before the first read: the 20 plus 2k th instruction (16 plus 2k, plus the prologue) */
    current_row = row->name;
    patches[0].index = 28U; patches[0].value = row->address_low; patches[0].wide = 0;
    patches[1].index = 42U; patches[1].value = row->spin; patches[1].wide = 1;
    patches[2].index = 36U; patches[2].value = row->pair; patches[2].wide = 1; /* the pair of the row: guest-vint-pair-a or guest-vint-pair-d */
    patches[3].index = 40U; patches[3].value = row->load; patches[3].wide = 1; /* the load of the row: guest-load-vga or guest-load-859-columns */
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words_clocked(machine, suite_stat_words, sizeof(suite_stat_words) / sizeof(suite_stat_words[0]), patches, 4U));
    CHECK(run_to(machine, first_read) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_ENTRY + SUITE_PROLOGUE_BYTES + 2U * 17U); /* the first read is next, d = 2k + 2 after the anchor 17 */
    CHECK(run_to(machine, first_read + 9U) == 0);
    for (unsigned i = 0U; i < 3U; ++i) {
        CHECK(word_at(machine, i, &value) && value == row->reads[i]);
        CHECK((value & ~UINT32_C(0x3FF)) == 0U); /* bits 10 and up read zero */
    }
    CHECK(word_at(machine, 3U, &value) && value == row->before);
    db_destroy(machine);
    return 0;
}

static int group_status(void) {
    for (size_t i = 0U; i < sizeof(stat_rows) / sizeof(stat_rows[0]); ++i) CHECK(stat_case(&stat_rows[i]) == 0);
    return 0;
}

static int capture_state(const db_machine *machine, db_snapshot *snap, uint64_t *digest, uint32_t *count) {
    static uint8_t window[SUITE_DIGEST_SIZE];
    uint64_t hash = UINT64_C(14695981039346656037);
    CHECK(db_inspect(machine, snap) == DB_OK);
    CHECK(db_read_memory(machine, SUITE_ENTRY, window, sizeof(window)) == DB_OK);
    for (size_t i = 0U; i < sizeof(window); ++i) {
        hash ^= (uint64_t)window[i];
        hash *= UINT64_C(1099511628211);
    }
    *digest = hash;
    CHECK(word_at(machine, 0U, count));
    return 0;
}

/* "same", or the name of the first differing field in the order retired, pc, registers, flags, digest, counter. */
static const char *state_diff(const db_snapshot *a, uint64_t digest_a, uint32_t count_a, const db_snapshot *b, uint64_t digest_b, uint32_t count_b) {
    static char field[8];
    if (a->retired != b->retired) return "retired";
    if (a->pc != b->pc) return "pc";
    for (unsigned i = 0U; i < 16U; ++i) {
        if (a->gpr[i] != b->gpr[i]) {
            (void)snprintf(field, sizeof(field), "r%u", i);
            return field;
        }
    }
    if (a->t != b->t || a->pending_branch != b->pending_branch || a->branch_target != b->branch_target) return "flags";
    if (digest_a != digest_b) return "digest";
    if (count_a != count_b) return "counter";
    return "same";
}

/* split: the counting guest to 2,000,000 retired in one chain, then split at the instruction before the first in event, at it, one
 * after, after the first handler word and after the RTE with its slot. The split machine runs to the split point and on from there. */
static int group_split(void) {
    static const uint64_t points[5] = {
        SUITE_SPLIT_DUE - 1U, /* derived: the count before the due count 1,652,462 */
        SUITE_SPLIT_DUE, /* derived: the due count itself, the bra just retired with its slot pending */
        SUITE_SPLIT_DUE + 1U, /* derived: the slot retired, the entry is taken with the next instruction */
        SUITE_SPLIT_DUE + 2U, /* derived: the first handler word retired */
        SUITE_SPLIT_RETURN /* derived: the handler of 14 instructions entered at 1,652,463 has retired its RTE and slot */
    };
    static const char *const names[5] = {"before", "at", "after", "handler-first", "after-rte"};
    db_machine *machine = NULL;
    db_snapshot whole;
    uint64_t whole_digest = 0U;
    uint32_t whole_count = 0U;
    current_row = "whole";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_main_words, sizeof(suite_main_words) / sizeof(suite_main_words[0]), NULL, 0U));
    CHECK(run_to(machine, SUITE_SPLIT_TOTAL) == 0);
    CHECK(capture_state(machine, &whole, &whole_digest, &whole_count) == 0);
    CHECK(whole.retired == SUITE_SPLIT_TOTAL && whole_count == 1U);
    db_destroy(machine);
    for (size_t i = 0U; i < sizeof(points) / sizeof(points[0]); ++i) {
        db_snapshot split;
        uint64_t digest = 0U;
        uint32_t count = 0U;
        const char *diff;
        current_row = names[i];
        machine = NULL;
        CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, suite_main_words, sizeof(suite_main_words) / sizeof(suite_main_words[0]), NULL, 0U));
        CHECK(run_to(machine, points[i]) == 0);
        CHECK(run_to(machine, SUITE_SPLIT_TOTAL) == 0);
        CHECK(capture_state(machine, &split, &digest, &count) == 0);
        diff = state_diff(&split, digest, count, &whole, whole_digest, whole_count);
        if (strcmp(diff, "same") != 0) (void)fprintf(stderr, "split-diverged at=%s field=%s\n", names[i], diff);
        CHECK(strcmp(diff, "same") == 0);
        db_destroy(machine);
    }
    return 0;
}

/* DET-BEGIN */
/* ---- Group: determinism ------------------------------------------------------------------------------
 * Three machines run the same COIN image and differ only in patched data. Instance A starts the SPG alone (IML6 NRM 8, TMU0 left
 * stopped) and enters its handler at an observed retired count E. Instance C starts TMU0 alone (IML6 NRM 0) with TCNT0 chosen so
 * the first underflow falls due at that same E. Instance B starts both and shows which request enters first at the shared boundary.
 *
 * Granularity: a Holly event at offset t is visible to a read at offset d when d is at least t, and it is delivered at the first
 * instruction boundary at or after t that is not a branch delay slot. TMU0 at TPSC 0 underflows on a grid of 16 retired
 * instructions from its start instant. E is an observed instruction boundary, found by running fresh instances to bisected retired
 * counts until the first log word is written, never computed from the clock relation, the frame constant or the line tables.
 * The timer value then comes from the timer literal alone: the underflow is due at the anchor plus 16 times the value plus one. */
typedef struct coin_instance {
    uint32_t ipra; /* IPRA value: the TMU0 level in bits 15 to 12 */
    uint32_t iml6; /* IML6 NRM value, 8 for the in event or 0 for none */
    uint32_t tstr; /* TSTR value, 1 starts TMU0 */
    uint32_t tcnt; /* TCNT0 value written before the start */
} coin_instance;

static int coin_load(db_machine *machine, const coin_instance *instance) {
    patch patches[4];
    patches[0].index = SUITE_COIN_IPRA_INDEX; patches[0].value = instance->ipra; patches[0].wide = 0;
    patches[1].index = SUITE_COIN_TCNT_INDEX; patches[1].value = instance->tcnt; patches[1].wide = 1;
    patches[2].index = SUITE_COIN_IML_INDEX; patches[2].value = instance->iml6; patches[2].wide = 0;
    patches[3].index = SUITE_COIN_TSTR_INDEX; patches[3].value = instance->tstr; patches[3].wide = 0;
    return load_image_with(machine, suite_coin_words, SUITE_COIN_WORDS, suite_coin_handler_words,
                           sizeof(suite_coin_handler_words) / sizeof(suite_coin_handler_words[0]), patches, 4U, 1);
}

/* Sets *logged when a fresh instance has stored its first INTEVT after exactly k retired. */
static int coin_logged(const coin_instance *instance, uint64_t k, int *logged) {
    db_machine *machine = NULL;
    uint32_t value = 0U;
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(coin_load(machine, instance));
    CHECK(run_to(machine, k) == 0);
    CHECK(word_at(machine, 2U, &value));
    *logged = value != 0U;
    db_destroy(machine);
    return 0;
}

/* E by bisection: the smallest run budget that has the first log word written, less the five instructions up to that store. */
static int coin_entry(const coin_instance *instance, uint64_t *entry, int *found) {
    uint64_t low = 0U;
    uint64_t high = SUITE_PRIO_BOUND;
    int logged = 0;
    CHECK(coin_logged(instance, high, &logged) == 0);
    *found = logged;
    *entry = 0U;
    if (!logged) return 0;
    while (low < high) {
        const uint64_t middle = low + (high - low) / 2U;
        CHECK(coin_logged(instance, middle, &logged) == 0);
        if (logged) high = middle; else low = middle + 1U;
    }
    CHECK(low >= SUITE_COIN_STORE);
    *entry = low - SUITE_COIN_STORE;
    return 0;
}

/* Sets *coincident when a TMU0 only instance with this value enters at exactly the observed count. */
static int coin_coincident(uint32_t tcnt, uint64_t observed, int *coincident) {
    coin_instance timer;
    uint64_t entry = 0U;
    int found = 0;
    timer.ipra = UINT32_C(0x8000); timer.iml6 = 0U; timer.tstr = 1U; timer.tcnt = tcnt;
    CHECK(coin_entry(&timer, &entry, &found) == 0);
    *coincident = found != 0 && entry == observed;
    return 0;
}

/* The log entry e of the COIN handler: INTEVT, SPC, ISTNRM and TCR0 read back after the acknowledge. */
typedef struct coin_entry_words {
    uint32_t intevt;
    uint32_t spc;
    uint32_t istnrm;
    uint32_t tcr0;
} coin_entry_words;

static int coin_entries(const db_machine *machine, unsigned *count, coin_entry_words *entries, unsigned capacity) {
    uint32_t pointer = 0U;
    CHECK(word_at(machine, 0U, &pointer) && pointer >= SUITE_LOG_BASE && ((pointer - SUITE_LOG_BASE) & 15U) == 0U);
    *count = (pointer - SUITE_LOG_BASE) / 16U;
    CHECK(*count <= capacity);
    for (unsigned i = 0U; i < *count; ++i) {
        CHECK(word_at(machine, 2U + 4U * i, &entries[i].intevt) && word_at(machine, 3U + 4U * i, &entries[i].spc));
        CHECK(word_at(machine, 4U + 4U * i, &entries[i].istnrm) && word_at(machine, 5U + 4U * i, &entries[i].tcr0));
    }
    return 0;
}

#define COIN_BIT3 UINT32_C(0x8) /* the vblank in bit of ISTNRM */
#define COIN_UNF UINT32_C(0x100) /* TCR0 underflow flag */

typedef struct coin_row {
    const char *name;
    uint32_t ipra;
    uint32_t first;
    uint32_t second;
} coin_row;

static const coin_row coin_rows[] = {
    {"coincide-holly-higher", UINT32_C(0x4000), UINT32_C(0x320), UINT32_C(0x400)}, /* derived: TMU0 level 4 under the Holly level 6, so the Holly request enters first */
    {"coincide-tmu-higher", UINT32_C(0x8000), UINT32_C(0x400), UINT32_C(0x320)}, /* derived: TMU0 level 8 over the Holly level 6, so the timer request enters first */
    {"coincide-equal", UINT32_C(0x6000), UINT32_C(0x320), UINT32_C(0x400)} /* derived: TMU0 level 6 equal to the Holly level 6, and the Holly request wins the tie */
};

static uint64_t coin_observed; /* E: the observed entry count of instance A */
static uint32_t coin_observed_pc; /* the guest pc at E on instance A */
static uint32_t coin_tcnt; /* TCNT0 for instance C, derived from E and the timer literal */

static int coin_alone(void) {
    db_machine *machine = NULL;
    db_snapshot snap;
    coin_entry_words entries[4];
    unsigned count = 0U;
    coin_instance holly;
    coin_instance timer;
    uint64_t entry = 0U;
    int found = 0;
    holly.ipra = 0U; holly.iml6 = 8U; holly.tstr = 0U; holly.tcnt = 0U;
    current_row = "holly-alone";
    CHECK(coin_entry(&holly, &coin_observed, &found) == 0 && found != 0);
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(coin_load(machine, &holly));
    CHECK(run_to(machine, coin_observed) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && outside_vector(&snap) && snap.pending_branch == 0U);
    coin_observed_pc = snap.pc;
    CHECK(run_to(machine, coin_observed + 1U) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && !outside_vector(&snap)); /* the first handler instruction retired */
    CHECK(run_to(machine, SUITE_PRIO_BOUND) == 0);
    CHECK(coin_entries(machine, &count, entries, 4U) == 0 && count == 1U);
    CHECK(entries[0].intevt == SUITE_INTEVT_LEVEL6 && entries[0].spc == coin_observed_pc);
    CHECK((entries[0].istnrm & COIN_BIT3) == 0U);
    db_destroy(machine);

    /* the timer literal: due at the anchor plus 16 times (value plus one), so the value for a due count of E follows from E */
    CHECK(coin_observed >= SUITE_COIN_TSTR_ANCHOR + 2U * SUITE_COIN_TICK);
    if ((coin_observed - SUITE_COIN_TSTR_ANCHOR) % SUITE_COIN_TICK != 0U)
        (void)fprintf(stderr, "coin-misaligned E=%llu anchor=%llu\n", (unsigned long long)coin_observed, (unsigned long long)SUITE_COIN_TSTR_ANCHOR);
    CHECK((coin_observed - SUITE_COIN_TSTR_ANCHOR) % SUITE_COIN_TICK == 0U);
    coin_tcnt = (uint32_t)((coin_observed - SUITE_COIN_TSTR_ANCHOR) / SUITE_COIN_TICK) - 1U;

    current_row = "timer-alone";
    timer.ipra = UINT32_C(0x8000); timer.iml6 = 0U; timer.tstr = 1U; timer.tcnt = coin_tcnt;
    CHECK(coin_entry(&timer, &entry, &found) == 0 && found != 0);
    CHECK(entry == coin_observed);
    machine = NULL;
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(coin_load(machine, &timer));
    CHECK(run_to(machine, SUITE_PRIO_BOUND) == 0);
    CHECK(coin_entries(machine, &count, entries, 4U) == 0 && count == 1U);
    CHECK(entries[0].intevt == UINT32_C(0x400) && entries[0].spc == coin_observed_pc);
    CHECK((entries[0].tcr0 & COIN_UNF) == 0U);
    db_destroy(machine);
    return 0;
}

static int coin_controls(void) {
    int coincident = 1;
    current_row = "early-refused";
    CHECK(coin_coincident(coin_tcnt, coin_observed, &coincident) == 0 && coincident == 1);
    CHECK(coin_coincident(coin_tcnt - 1U, coin_observed, &coincident) == 0 && coincident == 0); /* one count early enters 16 earlier */
    current_row = "late-refused";
    CHECK(coin_coincident(coin_tcnt + 1U, coin_observed, &coincident) == 0 && coincident == 0);
    return 0;
}

static int coin_case(const coin_row *row) {
    db_machine *machine = NULL;
    db_snapshot snap;
    coin_entry_words entries[4];
    coin_instance both;
    unsigned count = 0U;
    uint64_t entry = 0U;
    int found = 0;
    both.ipra = row->ipra; both.iml6 = 8U; both.tstr = 1U; both.tcnt = coin_tcnt;
    current_row = row->name;
    CHECK(coin_entry(&both, &entry, &found) == 0 && found != 0 && entry == coin_observed);
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(coin_load(machine, &both));
    CHECK(run_to(machine, coin_observed) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == coin_observed_pc);
    CHECK(run_to(machine, SUITE_PRIO_BOUND) == 0);
    CHECK(coin_entries(machine, &count, entries, 4U) == 0 && count == 2U);
    CHECK(entries[0].intevt == row->first);
    CHECK(entries[1].intevt == row->second);
    CHECK(entries[0].spc == coin_observed_pc);
    CHECK((entries[1].istnrm & COIN_BIT3) == 0U && (entries[1].tcr0 & COIN_UNF) == 0U); /* both sources acknowledged after the second handler */
    if (row->first == SUITE_INTEVT_LEVEL6) CHECK((entries[0].istnrm & COIN_BIT3) == 0U && (entries[0].tcr0 & COIN_UNF) != 0U); /* the timer still pending */
    else CHECK((entries[0].istnrm & COIN_BIT3) != 0U && (entries[0].tcr0 & COIN_UNF) == 0U); /* the Holly bit still pending */
    CHECK(run_to(machine, SUITE_PRIO_FAR) == 0);
    CHECK(coin_entries(machine, &count, entries, 4U) == 0 && count == 2U); /* nothing more before the next event */
    db_destroy(machine);
    return 0;
}

/* Splitting, reset and interleaving. The status guest reads one register three times in consecutive instructions; patched with the
 * spin below its first read executes one retired before the in event of pair A, so the three reads see before, at and after it.
 * The same guest patched with other addresses reads ISTNRM, STATUS, SPG_LOAD or SPG_VBLANK_INT once before its own SPG_LOAD store,
 * which is where a reset must show the power-on value. */
#define SUITE_DET_SPIN UINT32_C(826221) /* derived: the first read executes with 19 plus 2k retired, and 1,652,461 is one before the in event due at 1,652,462, so k is 826,221 */
#define SUITE_DET_READ UINT64_C(1652461) /* derived: one retired before the in event of pair A due at 1,652,462, with the status guest anchor of 17 */
#define SUITE_DET_TOTAL UINT64_C(1652470) /* derived: the first read plus nine, past the three reads and their mailbox stores */
#define SUITE_DET_BEFORE UINT64_C(12) /* derived: the read before the SPG_LOAD store is stored by the eighth instruction counting the prologue, and the store is the 17th */
#define SUITE_DET_RESET_MID UINT64_C(1000000) /* derived: one call of the budget limit, well inside the frame that the in event of pair A ends */

typedef struct det_variant {
    const char *name;
    uint32_t address_low; /* low halfword of the read address, all in the register window at 0xA05F0000 */
} det_variant;

static const det_variant det_variants[] = {
    {"istnrm", UINT32_C(0x6900)}, /* derived: ISTNRM, where bit 3 latches at the in event */
    {"status", UINT32_C(0x810C)}, /* derived: SPG_STATUS, whose line field steps at the in event */
    {"load", UINT32_C(0x80D8)}, /* derived: SPG_LOAD, written by the guest after its first read */
    {"vint", UINT32_C(0x80CC)} /* derived: SPG_VBLANK_INT, written by the guest after its first read */
};

static int det_load(db_machine *machine, uint32_t address_low) {
    patch patches[2];
    patches[0].index = 28U; patches[0].value = address_low; patches[0].wide = 0;
    patches[1].index = 42U; patches[1].value = SUITE_DET_SPIN; patches[1].wide = 1;
    return load_words_clocked(machine, suite_stat_words, sizeof(suite_stat_words) / sizeof(suite_stat_words[0]), patches, 2U);
}

static int det_reads(const db_machine *machine, uint32_t *reads) {
    for (unsigned i = 0U; i < 4U; ++i) CHECK(word_at(machine, i, &reads[i]));
    return 0;
}

/* One split run against the unsplit run of the same guest: snapshot, RAM digest, counter and the four guest reads must agree. */
static int det_split(uint32_t address_low, uint64_t split, const uint32_t *expected) {
    db_machine *whole = NULL;
    db_machine *cut = NULL;
    db_snapshot a;
    db_snapshot b;
    uint64_t da = 0U;
    uint64_t db = 0U;
    uint32_t ca = 0U;
    uint32_t cb = 0U;
    uint32_t ra[4];
    uint32_t rb[4];
    CHECK(db_create(SUITE_VIDEO_PROFILE, &whole) == DB_OK && db_create(SUITE_VIDEO_PROFILE, &cut) == DB_OK);
    CHECK(det_load(whole, address_low) && det_load(cut, address_low));
    CHECK(run_to(whole, SUITE_DET_TOTAL) == 0);
    CHECK(run_to(cut, split) == 0 && run_to(cut, SUITE_DET_TOTAL) == 0);
    CHECK(capture_state(whole, &a, &da, &ca) == 0 && capture_state(cut, &b, &db, &cb) == 0);
    CHECK(strcmp(state_diff(&a, da, ca, &b, db, cb), "same") == 0);
    CHECK(det_reads(whole, ra) == 0 && det_reads(cut, rb) == 0);
    for (unsigned i = 0U; i < 4U; ++i) CHECK(ra[i] == rb[i] && ra[i] == expected[i]);
    db_destroy(whole);
    db_destroy(cut);
    return 0;
}

typedef struct det_split_row {
    const char *name;
    uint64_t at;
} det_split_row;

static const det_split_row det_split_rows[] = {
    {"split-event-minus-1", SUITE_SPLIT_DUE - 1U}, /* derived: the count before the in event due at 1,652,462 */
    {"split-event", SUITE_SPLIT_DUE}, /* derived: the in event count itself, the first read just retired */
    {"split-event-plus-1", SUITE_SPLIT_DUE + 1U} /* derived: one after the in event, between the second and third read */
};

static int det_split_case(const det_split_row *row) {
    static const uint32_t istnrm_reads[4] = {16U, 24U, 24U, 0U}; /* bit 4 latched at the earlier out event, bit 3 joins at the in event, and the read before the load */
    static const uint32_t status_reads[4] = {259U, 260U, 260U, 0U}; /* the line field steps from 259 to 260 at the in event */
    current_row = row->name;
    CHECK(det_split(det_variants[0].address_low, row->at, istnrm_reads) == 0);
    CHECK(det_split(det_variants[1].address_low, row->at, status_reads) == 0);
    return 0;
}

/* split-delivery: the COIN guest with both sources, split at the observed entry count, equals the unsplit run. */
static int det_delivery_case(void) {
    db_machine *whole = NULL;
    db_machine *cut = NULL;
    db_snapshot a;
    db_snapshot b;
    uint64_t da = 0U;
    uint64_t db = 0U;
    uint32_t ca = 0U;
    uint32_t cb = 0U;
    coin_instance both;
    both.ipra = UINT32_C(0x8000); both.iml6 = 8U; both.tstr = 1U; both.tcnt = coin_tcnt;
    current_row = "split-delivery";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &whole) == DB_OK && db_create(SUITE_VIDEO_PROFILE, &cut) == DB_OK);
    CHECK(coin_load(whole, &both) && coin_load(cut, &both));
    CHECK(run_to(whole, SUITE_PRIO_BOUND) == 0);
    CHECK(run_to(cut, coin_observed) == 0 && run_to(cut, SUITE_PRIO_BOUND) == 0);
    CHECK(capture_state(whole, &a, &da, &ca) == 0 && capture_state(cut, &b, &db, &cb) == 0);
    CHECK(strcmp(state_diff(&a, da, ca, &b, db, cb), "same") == 0);
    CHECK(ca != 0U); /* the log pointer moved: the entries happened */
    db_destroy(whole);
    db_destroy(cut);
    return 0;
}

/* reset-mid-frame: a reset after the in event has latched leaves every Holly register at its power-on value, the image is kept, and
 * the re-run equals a fresh instance. The first read of each variant happens before the guest writes anything, so a stale register
 * would show in it. */
static int det_reset_case(void) {
    for (size_t i = 0U; i < sizeof(det_variants) / sizeof(det_variants[0]); ++i) {
        db_machine *machine = NULL;
        db_machine *fresh = NULL;
        db_snapshot a;
        db_snapshot b;
        uint64_t da = 0U;
        uint64_t db = 0U;
        uint32_t ca = 0U;
        uint32_t cb = 0U;
        uint32_t reads[4];
        uint32_t fresh_reads[4];
        current_row = "reset-mid-frame";
        CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && db_create(SUITE_VIDEO_PROFILE, &fresh) == DB_OK);
        CHECK(det_load(machine, det_variants[i].address_low) && det_load(fresh, det_variants[i].address_low));
        CHECK(run_to(machine, SUITE_DET_RESET_MID) == 0);
        CHECK(run_to(machine, SUITE_DET_TOTAL) == 0); /* past the in event: ISTNRM bit 3 is latched, the schedule is running, LOAD and VBLANK_INT are written */
        CHECK(db_reset(machine) == DB_OK);
        CHECK(run_to(machine, SUITE_DET_BEFORE) == 0 && run_to(fresh, SUITE_DET_BEFORE) == 0);
        CHECK(det_reads(machine, reads) == 0 && reads[3] == 0U); /* the power-on value, before any LOAD */
        CHECK(capture_state(machine, &a, &da, &ca) == 0 && capture_state(fresh, &b, &db, &cb) == 0);
        CHECK(strcmp(state_diff(&a, da, ca, &b, db, cb), "same") == 0);
        CHECK(run_to(machine, SUITE_DET_TOTAL) == 0 && run_to(fresh, SUITE_DET_TOTAL) == 0);
        CHECK(capture_state(machine, &a, &da, &ca) == 0 && capture_state(fresh, &b, &db, &cb) == 0);
        CHECK(strcmp(state_diff(&a, da, ca, &b, db, cb), "same") == 0);
        CHECK(det_reads(machine, reads) == 0 && det_reads(fresh, fresh_reads) == 0);
        for (unsigned k = 0U; k < 4U; ++k) CHECK(reads[k] == fresh_reads[k]);
        db_destroy(machine);
        db_destroy(fresh);
    }
    return 0;
}

/* interleave-two: two instances with different programs and different budget lists, run alternately in one process, each equal to
 * its own solo run; the cross control compares one with the other's solo run and must differ. */
#define DET_LIST 6U
static const uint32_t det_budgets_a[DET_LIST] = {1U, 1000U, 7U, 1000000U, 13U, 999U};
static const uint32_t det_budgets_b[DET_LIST] = {999999U, 2U, 31U, 1000000U, 5U, 17U};

static int det_step(db_machine *machine, uint64_t *done, uint64_t total, uint32_t budget) {
    db_run_result result;
    const uint64_t left = total - *done;
    const uint32_t step = left < budget ? (uint32_t)left : budget;
    if (step == 0U) return 0;
    CHECK(db_run(machine, step, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == step);
    *done += step;
    return 0;
}

static int det_interleave_case(void) {
    db_machine *ma = NULL;
    db_machine *mb = NULL;
    db_machine *sa = NULL;
    db_machine *sb = NULL;
    db_snapshot a;
    db_snapshot b;
    db_snapshot c;
    uint64_t da = 0U;
    uint64_t db = 0U;
    uint64_t dc = 0U;
    uint32_t ca = 0U;
    uint32_t cb = 0U;
    uint32_t cc = 0U;
    uint64_t done_a = 0U;
    uint64_t done_b = 0U;
    current_row = "interleave-two";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &ma) == DB_OK && db_create(SUITE_VIDEO_PROFILE, &mb) == DB_OK);
    CHECK(db_create(SUITE_VIDEO_PROFILE, &sa) == DB_OK && db_create(SUITE_VIDEO_PROFILE, &sb) == DB_OK);
    CHECK(load_words(ma, suite_main_words, sizeof(suite_main_words) / sizeof(suite_main_words[0]), NULL, 0U));
    CHECK(load_words(sa, suite_main_words, sizeof(suite_main_words) / sizeof(suite_main_words[0]), NULL, 0U));
    CHECK(det_load(mb, det_variants[0].address_low) && det_load(sb, det_variants[0].address_low));
    for (unsigned turn = 0U; done_a < SUITE_SPLIT_TOTAL || done_b < SUITE_DET_TOTAL; ++turn) {
        CHECK(turn < 10000U);
        CHECK(det_step(ma, &done_a, SUITE_SPLIT_TOTAL, det_budgets_a[turn % DET_LIST]) == 0);
        CHECK(det_step(mb, &done_b, SUITE_DET_TOTAL, det_budgets_b[turn % DET_LIST]) == 0);
    }
    CHECK(run_to(sa, SUITE_SPLIT_TOTAL) == 0 && run_to(sb, SUITE_DET_TOTAL) == 0);
    CHECK(capture_state(ma, &a, &da, &ca) == 0 && capture_state(sa, &b, &db, &cb) == 0);
    CHECK(strcmp(state_diff(&a, da, ca, &b, db, cb), "same") == 0);
    CHECK(capture_state(mb, &a, &da, &ca) == 0 && capture_state(sb, &c, &dc, &cc) == 0);
    CHECK(strcmp(state_diff(&a, da, ca, &c, dc, cc), "same") == 0);
    CHECK(strcmp(state_diff(&b, db, cb, &c, dc, cc), "same") != 0); /* the control: the two programs are not the same run */
    db_destroy(ma);
    db_destroy(mb);
    db_destroy(sa);
    db_destroy(sb);
    return 0;
}

static int group_determinism(void) {
    CHECK(coin_alone() == 0);
    CHECK(coin_controls() == 0);
    for (size_t i = 0U; i < sizeof(coin_rows) / sizeof(coin_rows[0]); ++i) CHECK(coin_case(&coin_rows[i]) == 0);
    for (size_t i = 0U; i < sizeof(det_split_rows) / sizeof(det_split_rows[0]); ++i) CHECK(det_split_case(&det_split_rows[i]) == 0);
    CHECK(det_delivery_case() == 0);
    CHECK(det_reset_case() == 0);
    CHECK(det_interleave_case() == 0);
    return 0;
}

/* DET-END */
/* ---- Groups: guest and controls ----------------------------------------------------------------------
 * The frame-counting guest of the tracer over twelve calls of 1,000,000 retired. The SPG_LOAD store is the 17th
 * instruction, so the anchor is 17 (anchor-load-store-plus-one), and the first handler entry retires 14 instructions
 * whose counter store is the fifth. Pair A in-line events are the anchor plus 1,652,445, 4,989,112, 8,325,778 and
 * 11,662,445, which are absolute counts 1,652,462, 4,989,129, 8,325,795 and 11,662,462. Distance of each event to the
 * nearest call boundary (a boundary due at the end of a call is taken at the start of the next, so a count never
 * lands on a boundary by accident): 652,462 above the 1,000,000 boundary and 347,538 below 2,000,000; 989,129 above
 * 4,000,000 and 10,871 below 5,000,000; 325,795 above 8,000,000 and 674,205 below 9,000,000; 662,462 above
 * 11,000,000 and 337,538 below 12,000,000. The smallest is 10,871, far above the handler length of 14. */
#define SUITE_GUEST_CALLS 12U
#define SUITE_GUEST_ANCHOR UINT64_C(17) /* derived: the SPG_LOAD store of the counting guest is the 17th instruction (anchor-load-store-plus-one) */
#define SUITE_GUEST_HANDLER UINT64_C(14) /* derived: the first handler entry retires 14 instructions, twelve then three skipped on later entries */
#define SUITE_GUEST_BOUNDARY UINT64_C(1000000) /* derived: the retired budget of one run call */
#define SUITE_CONTROLS 6U
#define SUITE_REASON_BYTES 96U
#define SUITE_IMASK_PATCH_INDEX 38 /* the low halfword of the SR value in the main array: IMASK is bits 7 to 4 */
#define SUITE_HANDLER_CLEAR_INDEX 11 /* the handler word that writes 8 to ISTNRM */

typedef struct guest_row {
    unsigned call; /* 1-based call number, the run ends at call * 1,000,000 retired */
    uint32_t count;
} guest_row;

static const guest_row guest_rows[SUITE_GUEST_CALLS] = {
    {1U, 0U}, /* derived: call 1 ends at 1,000,000, 652,462 before the first event at 1,652,462 */
    {2U, 1U}, /* derived: call 2 ends at 2,000,000, 347,538 after the first event at 1,652,462 */
    {3U, 1U}, /* derived: call 3 ends at 3,000,000, 1,989,129 before the second event at 4,989,129 */
    {4U, 1U}, /* derived: call 4 ends at 4,000,000, 989,129 before the second event */
    {5U, 2U}, /* derived: call 5 ends at 5,000,000, 10,871 after the second event at 4,989,129 */
    {6U, 2U}, /* derived: call 6 ends at 6,000,000, 2,325,795 before the third event at 8,325,795 */
    {7U, 2U}, /* derived: call 7 ends at 7,000,000, 1,325,795 before the third event */
    {8U, 2U}, /* derived: call 8 ends at 8,000,000, 325,795 before the third event */
    {9U, 3U}, /* derived: call 9 ends at 9,000,000, 674,205 after the third event at 8,325,795 */
    {10U, 3U}, /* derived: call 10 ends at 10,000,000, 1,662,462 before the fourth event at 11,662,462 */
    {11U, 3U}, /* derived: call 11 ends at 11,000,000, 662,462 before the fourth event */
    {12U, 4U} /* derived: call 12 ends at 12,000,000, 337,538 after the fourth event at 11,662,462 */
};

/* A check returns zero when the observation matches and otherwise one with a stable description of what was seen. */
static int field_mismatch(const char *field, uint32_t observed, uint32_t expected, char *reason, size_t capacity) {
    if (observed == expected) {
        reason[0] = '\0';
        return 0;
    }
    (void)snprintf(reason, capacity, "mismatch:%s observed=0x%08X", field, (unsigned)observed);
    return 1;
}

static int count_mismatch(const uint32_t *observed, uint32_t delta, char *reason, size_t capacity) {
    char field[24];
    for (unsigned call = 0U; call < SUITE_GUEST_CALLS; ++call) {
        (void)snprintf(field, sizeof(field), "count-call-%u", call + 1U);
        if (field_mismatch(field, observed[call], guest_rows[call].count + delta, reason, capacity) != 0) return 1;
    }
    reason[0] = '\0';
    return 0;
}

static int excess_mismatch(uint32_t observed, uint32_t expected, char *reason, size_t capacity) {
    if (observed <= expected) {
        reason[0] = '\0';
        return 0;
    }
    (void)snprintf(reason, capacity, "excess-entries call=2");
    return 1;
}

/* STATUS read twice at different retired counts must differ once the SPG runs. */
static int status_advance_mismatch(uint32_t first, uint32_t second, char *reason, size_t capacity) {
    if (first != second) {
        reason[0] = '\0';
        return 0;
    }
    (void)snprintf(reason, capacity, "constant-status first=0x%08X second=0x%08X", (unsigned)first, (unsigned)second);
    return 1;
}

/* The short guest of the constant-status control: it reads STATUS, waits two instructions, reads it again and stores
 * both reads at mailbox words 0 and 1, and it never stores SPG_LOAD. The first read executes with 2 retired and the
 * second with 6 retired. */
static const uint16_t suite_const_words[] = {
    UINT16_C(0xDB04), /* core:mov-l-pcrel | mov.l .+20,r11 */ /* STATUS address */
    UINT16_C(0xDA05), /* core:mov-l-pcrel | mov.l .+22,r10 */ /* mailbox address */
    UINT16_C(0x60B2), /* core:mov-l-load | mov.l @r11,r0 */ /* the first read */
    UINT16_C(0x2A02), /* core:mov-l-store | mov.l r0,@r10 */ /* mailbox word 0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x61B2), /* core:mov-l-load | mov.l @r11,r1 */ /* the second read */
    UINT16_C(0x1A11), /* core:mov-l-disp-store | mov.l r1,@(4,r10) */ /* mailbox word 1 */
    UINT16_C(0xAFFE), /* core:bra | bra .+0 */ /* park */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x810C), /* data:status-address-lo | .word 0x810C */
    UINT16_C(0xA05F), /* data:status-address-hi | .word 0xA05F */
    UINT16_C(0x0000), /* data:mailbox-address-lo | .word 0x0000 */
    UINT16_C(0x8C02)  /* data:mailbox-address-hi | .word 0x8C02 */
};

static int const_status_reads(uint32_t *first, uint32_t *second) {
    db_machine *machine = NULL;
    db_snapshot snap;
    current_row = "const-status";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_const_words, sizeof(suite_const_words) / sizeof(suite_const_words[0]), NULL, 0U));
    CHECK(run_to(machine, 12U) == 0);
    CHECK(db_inspect(machine, &snap) == DB_OK && snap.pc == SUITE_ENTRY + 16U); /* parked: both stores retired */
    CHECK(word_at(machine, 0U, first) && word_at(machine, 1U, second));
    db_destroy(machine);
    return 0;
}

/* Pair A through the polling guest: the first ISTNRM value seen after the out event and after the in event. */
static int pair_a_bits(uint32_t *after_out, uint32_t *after_in) {
    db_machine *machine = NULL;
    patch patches[1];
    patches[0].index = 28U; patches[0].value = UINT32_C(0x00150104); patches[0].wide = 1; /* guest-vint-pair-a */
    current_row = "pair-a-order";
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, suite_bits_words, sizeof(suite_bits_words) / sizeof(suite_bits_words[0]), patches, 1U));
    CHECK(run_to(machine, UINT64_C(12) + SUITE_OFFSET_OUT_A + 40U) == 0);
    CHECK(word_at(machine, 0U, after_out));
    CHECK(run_to(machine, UINT64_C(12) + SUITE_OFFSET_IN_A + 40U) == 0);
    CHECK(word_at(machine, 0U, after_in));
    db_destroy(machine);
    return 0;
}

static int run_variant(int patch_iml, const guest_variant *variant, unsigned calls, uint32_t *counts, uint32_t *intevt) {
    db_machine *machine = NULL;
    CHECK(db_create(SUITE_VIDEO_PROFILE, &machine) == DB_OK && machine != NULL);
    CHECK(load_guest_with(machine, patch_iml, variant));
    CHECK(run_calls_n(machine, calls, counts, intevt) == 0);
    db_destroy(machine);
    return 0;
}

static int group_guest(void) {
    static const uint64_t events[4] = {
        SUITE_GUEST_ANCHOR + SUITE_OFFSET_IN_A, SUITE_GUEST_ANCHOR + SUITE_OFFSET_IN_A2,
        SUITE_GUEST_ANCHOR + SUITE_OFFSET_IN_A3, SUITE_GUEST_ANCHOR + SUITE_OFFSET_IN_A4
    };
    uint32_t counts[SUITE_GUEST_CALLS];
    uint32_t intevt = 0U;
    uint32_t first = 0U;
    uint32_t second = 0U;
    uint32_t after_out = 0U;
    uint32_t after_in = 0U;
    char reason[SUITE_REASON_BYTES];
    guest_variant variant = {-1, 0U, -1, 0U};

    current_row = "margins";
    for (size_t i = 0U; i < 4U; ++i) {
        const uint64_t above = events[i] % SUITE_GUEST_BOUNDARY;
        CHECK(above > SUITE_GUEST_HANDLER && SUITE_GUEST_BOUNDARY - above > SUITE_GUEST_HANDLER);
    }
    current_row = "rows";
    for (unsigned call = 0U; call < SUITE_GUEST_CALLS; ++call) {
        unsigned due = 0U;
        for (size_t i = 0U; i < 4U; ++i)
            if (events[i] + SUITE_GUEST_HANDLER <= (uint64_t)(call + 1U) * SUITE_GUEST_BOUNDARY) ++due;
        CHECK(guest_rows[call].call == call + 1U && guest_rows[call].count == due); /* the typed row equals the events counted by hand */
    }

    current_row = "counting-twelve";
    CHECK(run_variant(0, NULL, SUITE_GUEST_CALLS, counts, &intevt) == 0);
    CHECK(count_mismatch(counts, 0U, reason, sizeof(reason)) == 0);
    CHECK(field_mismatch("intevt", intevt, SUITE_INTEVT_LEVEL6, reason, sizeof(reason)) == 0); /* irl-iml6-level6-intevt-320 */
    CHECK(excess_mismatch(counts[1], guest_rows[1].count, reason, sizeof(reason)) == 0);

    current_row = "masked-twin";
    intevt = 0U;
    CHECK(run_variant(1, NULL, SUITE_GUEST_CALLS, counts, &intevt) == 0);
    for (unsigned call = 0U; call < SUITE_GUEST_CALLS; ++call) CHECK(counts[call] == 0U); /* derived: no mask bit, so level 0 on every call */
    CHECK(intevt == 0U);

    current_row = "imask-below";
    variant.main_index = SUITE_IMASK_PATCH_INDEX;
    variant.main_value = UINT16_C(0x0050); /* IMASK 5 below the level 6 */
    CHECK(run_variant(0, &variant, 2U, counts, &intevt) == 0);
    CHECK(field_mismatch("entry-count-imask-5", counts[1], 1U, reason, sizeof(reason)) == 0);

    current_row = "status-advance";
    CHECK(const_status_reads(&first, &second) == 0);
    CHECK(first == 0U && second == 0U); /* derived: before the SPG_LOAD store every STATUS read is 0 */
    CHECK(status_advance_mismatch(stat_rows[2].reads[0], stat_rows[2].reads[1], reason, sizeof(reason)) == 0); /* 20 then 21 around the out event */

    current_row = "order";
    CHECK(pair_a_bits(&after_out, &after_in) == 0);
    CHECK(field_mismatch("first-bit", after_out, UINT32_C(0x10), reason, sizeof(reason)) == 0); /* the out bit first, then both */
    CHECK(field_mismatch("second-bits", after_in, UINT32_C(0x18), reason, sizeof(reason)) == 0);
    return 0;
}

static const char *const control_names[SUITE_CONTROLS] = {"wrong-expected-count", "constant-status", "uncleared-source",
                                                          "wrong-level-code", "swapped-pair-order", "imask-equal-entry"};
static const char *const control_reasons[SUITE_CONTROLS] = {
    "mismatch:count-call-1 observed=0x00000000",
    "constant-status first=0x00000000 second=0x00000000",
    "excess-entries call=2",
    "mismatch:intevt observed=0x00000320",
    "mismatch:first-bit observed=0x00000010",
    "mismatch:entry-count-imask-6 observed=0x00000000"
};
static unsigned control_total;

static int group_controls(void) {
    char reasons[SUITE_CONTROLS][SUITE_REASON_BYTES];
    uint32_t counts[SUITE_GUEST_CALLS];
    uint32_t intevt = 0U;
    uint32_t first = 0U;
    uint32_t second = 0U;
    uint32_t after_out = 0U;
    uint32_t after_in = 0U;
    guest_variant variant = {-1, 0U, -1, 0U};

    /* wrong-expected-count: the true run against every expected count plus one */
    current_row = "wrong-expected-count";
    CHECK(run_variant(0, NULL, SUITE_GUEST_CALLS, counts, &intevt) == 0);
    CHECK(count_mismatch(counts, 1U, reasons[0], sizeof(reasons[0])) == 1);

    /* constant-status: the pre-LOAD guest fails the advance check */
    current_row = "constant-status";
    CHECK(const_status_reads(&first, &second) == 0);
    CHECK(status_advance_mismatch(first, second, reasons[1], sizeof(reasons[1])) == 1);

    /* uncleared-source: the handler's ISTNRM write is a nop, so the request re-enters until the call ends */
    current_row = "uncleared-source";
    CHECK(suite_handler_words[SUITE_HANDLER_CLEAR_INDEX] == UINT16_C(0x2562));
    variant.handler_index = SUITE_HANDLER_CLEAR_INDEX;
    variant.handler_value = UINT16_C(0x0009);
    CHECK(run_variant(0, &variant, 2U, counts, &intevt) == 0);
    CHECK(excess_mismatch(counts[1], guest_rows[1].count, reasons[2], sizeof(reasons[2])) == 1);

    /* wrong-level-code: the level-6 entry checked against the level-4 code */
    current_row = "wrong-level-code";
    CHECK(run_variant(0, NULL, 2U, counts, &intevt) == 0);
    CHECK(field_mismatch("intevt", intevt, SUITE_INTEVT_LEVEL4, reasons[3], sizeof(reasons[3])) == 1); /* irl-iml4-level4-intevt-360 */

    /* swapped-pair-order: bits expected in then out, the out bit comes first */
    current_row = "swapped-pair-order";
    CHECK(pair_a_bits(&after_out, &after_in) == 0);
    CHECK(field_mismatch("first-bit", after_out, UINT32_C(0x08), reasons[4], sizeof(reasons[4])) == 1);

    /* imask-equal-entry: IMASK 6 equals the level 6, so no entry, checked against one entry */
    current_row = "imask-equal-entry";
    variant.handler_index = -1;
    variant.main_index = SUITE_IMASK_PATCH_INDEX;
    variant.main_value = UINT16_C(0x0060);
    CHECK(run_variant(0, &variant, 2U, counts, &intevt) == 0);
    CHECK(field_mismatch("entry-count-imask-6", counts[1], 1U, reasons[5], sizeof(reasons[5])) == 1);

    for (unsigned i = 0U; i < SUITE_CONTROLS; ++i) {
        current_row = control_names[i];
        CHECK(strcmp(reasons[i], control_reasons[i]) == 0);
        (void)printf("CONTROL %s reason=%s\n", control_names[i], reasons[i]);
        for (unsigned j = i + 1U; j < SUITE_CONTROLS; ++j) CHECK(strcmp(reasons[i], reasons[j]) != 0);
        ++control_total;
    }
    current_row = "";
    return 0;
}

/* ---- outside group: the video profile runs the public-domain video example's executed forms and declared rules. The cited ids are the
 * rows of tests/fixtures/sh4/outside_video_literals.json; every guest word is hand-assembled from the SH7750 Hardware Manual encoding tables
 * and every expected value is typed or derived by hand, never read from the Core. A refusal leaves registers and memory unchanged. */
#define OUT_WORDS 256U
#define OUT_DATA 448U /* byte offset of the data bytes inside the 512-byte image */
#define OUT_DATA_ADDRESS (SUITE_ENTRY + OUT_DATA)
#define OUT_LITS 32U
#define OUT_STEPS 14U
#define OUT_ALIAS UINT32_C(0xAC010000) /* uncached-alias: the same RAM, upper three address bits dropped */
#define OUT_CCR UINT32_C(0xFF00001C) /* cache-control */
#define OUT_CABLE_LONG UINT32_C(0xFF80002C) /* cable-port */
#define OUT_CABLE_WORD UINT32_C(0xFF800030) /* cable-port */

typedef struct out_prog {
    uint16_t w[OUT_WORDS];
    unsigned n, nlit, at[OUT_LITS];
    uint32_t lit[OUT_LITS];
} out_prog;

typedef struct out_case {
    const char *id;
    const char *profile;
    db_stop stop; /* DB_STOP_BUDGET: the script reaches its park loop */
    int step; /* index of the refused step, or -1 */
    unsigned has_r5;
    uint32_t r5; /* r5 after the park loop: the last load of the script */
    unsigned twice; /* run again after db_reset: the same outcome */
    stop_access steps[OUT_STEPS];
} out_case;

static unsigned out_op(out_prog *p, unsigned op) {
    p->w[p->n] = (uint16_t)op;
    return p->n++;
}

/* mov.l @(disp,pc),Rn with the literal pooled after the code: the displacement is fixed when the program is sealed. */
static unsigned out_lit(out_prog *p, unsigned reg, uint32_t value) {
    p->at[p->nlit] = p->n;
    p->lit[p->nlit++] = value;
    return out_op(p, UINT32_C(0xD000) | (reg << 8U));
}

static int out_load(const char *profile, const out_prog *p, db_machine **machine) {
    uint8_t bytes[2U * OUT_WORDS];
    uint16_t w[OUT_WORDS];
    const unsigned pool = (p->n + 1U) & ~1U;
    CHECK(p->n < 120U && pool + 2U * p->nlit <= OUT_DATA / 2U);
    memcpy(w, p->w, sizeof(w));
    for (unsigned s = 0U; s < p->nlit; ++s) {
        const unsigned target = 2U * (pool + 2U * s), base = (2U * p->at[s] + 4U) & ~3U;
        CHECK(target >= base && (target - base) / 4U < 256U);
        w[p->at[s]] = (uint16_t)(w[p->at[s]] | ((target - base) / 4U));
        w[pool + 2U * s] = (uint16_t)(p->lit[s] & 0xffffU);
        w[pool + 2U * s + 1U] = (uint16_t)(p->lit[s] >> 16U);
    }
    for (unsigned i = 0U; i < OUT_WORDS; ++i) {
        bytes[2U * i] = (uint8_t)(w[i] & 0xffU);
        bytes[2U * i + 1U] = (uint8_t)(w[i] >> 8U);
    }
    bytes[OUT_DATA] = UINT8_C(0x80); /* data: a negative byte, a positive byte, then the halfword 0x9234 at offset 4 */
    bytes[OUT_DATA + 1U] = UINT8_C(0x7F);
    bytes[OUT_DATA + 4U] = UINT8_C(0x34);
    bytes[OUT_DATA + 5U] = UINT8_C(0x92);
    CHECK(db_create(profile, machine) == DB_OK && *machine != NULL);
    CHECK(db_load(*machine, bytes, sizeof(bytes), SUITE_ENTRY, SUITE_ENTRY) == DB_OK);
    return 0;
}

/* A stop at pc with the machine unchanged by the refused step: the second call retires nothing and nothing moves. */
static int out_refused(db_machine *machine, const char *profile, db_stop stop, uint32_t pc, uint32_t fault) {
    db_run_result r;
    db_snapshot a, b;
    stop_regions ra, rb;
    CHECK(db_run(machine, 5000U, &r) == DB_OK && r.stop == stop && r.pc == pc);
    if (fault != UINT32_MAX) CHECK(r.fault_address == fault);
    CHECK(db_inspect(machine, &a) == DB_OK && read_regions(machine, profile, &ra) == 0);
    CHECK(db_run(machine, 10U, &r) == DB_OK && r.stop == stop && r.retired == 0U && r.pc == pc);
    CHECK(db_inspect(machine, &b) == DB_OK && same_snapshot(&a, &b) && read_regions(machine, profile, &rb) == 0);
    CHECK(memcmp(&ra, &rb, sizeof(ra)) == 0);
    return 0;
}

/* One program, then the registers after its park loop. */
static int out_parked(db_machine *machine, db_snapshot *snap) {
    db_run_result r;
    CHECK(db_run(machine, 5000U, &r) == DB_OK && r.stop == DB_STOP_BUDGET && r.retired == 5000U);
    CHECK(db_inspect(machine, snap) == DB_OK);
    if (snap->pending_branch != 0U) { /* stopped inside the park loop's delay slot: one more instruction lands on the loop branch */
        CHECK(db_run(machine, 1U, &r) == DB_OK && r.stop == DB_STOP_BUDGET && db_inspect(machine, snap) == DB_OK);
    }
    return 0;
}

/* A script of accesses: r5 holds a sentinel, then each step is two literal loads and the access (a load goes to r5). */
static int out_script(const out_case *c) {
    out_prog p;
    db_machine *machine = NULL;
    unsigned n = 0U;
    memset(&p, 0, sizeof(p));
    current_row = c->id;
    while (n < OUT_STEPS && c->steps[n].width != 0U) ++n;
    (void)out_lit(&p, 5U, STOP_LOAD_SENTINEL);
    for (unsigned i = 0U; i < n; ++i) {
        const stop_access *s = &c->steps[i];
        (void)out_lit(&p, 6U, s->address);
        (void)out_lit(&p, 7U, s->value);
        (void)out_op(&p, (s->load != 0U ? UINT32_C(0x6560) : UINT32_C(0x2670)) + (s->width == 1U ? 0U : s->width == 2U ? 1U : 2U));
    }
    (void)out_op(&p, UINT32_C(0xAFFE)); /* park */
    (void)out_op(&p, UINT32_C(0x0009));
    CHECK(out_load(c->profile, &p, &machine) == 0);
    for (unsigned round = 0U; round < (c->twice != 0U ? 2U : 1U); ++round) {
        db_snapshot park;
        if (c->stop == DB_STOP_BUDGET) {
            const uint64_t total = 1U + 3U * (uint64_t)n;
            CHECK(c->step < 0 && run_to(machine, total) == 0);
            CHECK(db_inspect(machine, &park) == DB_OK && park.pc == SUITE_ENTRY + 2U * (uint32_t)total);
            if (c->has_r5 != 0U) CHECK(park.gpr[5] == c->r5);
        } else {
            const uint64_t retired = 3U + 3U * (uint64_t)c->step;
            const uint32_t pc = SUITE_ENTRY + 2U * (uint32_t)retired;
            CHECK(c->step >= 0 && (unsigned)c->step < n && run_to(machine, retired) == 0);
            CHECK(out_refused(machine, c->profile, c->stop, pc, c->steps[c->step].address) == 0);
            break;
        }
        CHECK(round == 1U || c->twice == 0U || db_reset(machine) == DB_OK);
    }
    db_destroy(machine);
    return 0;
}

#define SEQ_FIRST ST(0xA05F8008, 4, 0x00000000), ST(0xA05F8040, 4, 0x00000000)
#define SEQ_CTRL ST(0xA05F8044, 4, 0x00800001), ST(0xA05F8050, 4, 0x00000000) /* the display control word with the clock bit, then SOF1 */
#define SEQ_SIZE ST(0xA05F805C, 4, 0x00177D3F) /* the 640x480 size word */
#define SEQ_LAST ST(0xA05F80D0, 4, 0x00000100), ST(0xA05F80F0, 4, 0x00240024), ST(0xA05F80DC, 4, 0x00240204), ST(0xA05F80EC, 4, 0x000000A4), ST(0xA0702C00, 4, 0x00000000)
#define OUT_V SUITE_VIDEO_PROFILE

static const out_case out_cases[] = {
    /* cable-port: a long reads 0 after reset and then the last long written; the word reads 0; anything else stops */
    {"cable-long-after-reset", OUT_V, DB_STOP_BUDGET, -1, 1U, 0x00000000U, 0U, {LD(0xFF80002C, 4)}},
    {"cable-long-last-written", OUT_V, DB_STOP_BUDGET, -1, 1U, 0x000A0000U, 0U, {ST(0xFF80002C, 4, 0x000A0000), LD(0xFF80002C, 4)}},
    {"cable-long-other-value", OUT_V, DB_STOP_BUDGET, -1, 1U, 0x12345678U, 0U, {ST(0xFF80002C, 4, 0x12345678), LD(0xFF80002C, 4)}},
    {"cable-word-reads-zero", OUT_V, DB_STOP_BUDGET, -1, 1U, 0x00000000U, 0U, {LD(0xFF800030, 2)}},
    {"cable-long-cleared-by-reset", OUT_V, DB_STOP_BUDGET, -1, 1U, 0x00000000U, 1U, {LD(0xFF80002C, 4), ST(0xFF80002C, 4, 0x000A0000)}},
    {"cable-long-at-word", OUT_V, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xFF800030, 4)}},
    {"cable-word-at-long", OUT_V, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xFF80002C, 2)}},
    {"cable-neighbour-load", OUT_V, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xFF800034, 4)}},
    {"cable-word-store", OUT_V, DB_STOP_STORE_FAULT, 0, 0U, 0U, 0U, {ST(0xFF800030, 2, 0x00000000)}},
    {"cable-byte-store", OUT_V, DB_STOP_STORE_FAULT, 0, 0U, 0U, 0U, {ST(0xFF80002C, 1, 0x00000000)}},
    {"cable-scene-load", SUITE_SCENE_PROFILE, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xFF80002C, 4)}},
    {"cable-scene-word", SUITE_SCENE_PROFILE, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xFF800030, 2)}},
    {"cable-program-load", SUITE_PROGRAM_PROFILE, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xFF80002C, 4)}},
    {"cable-program-store", SUITE_PROGRAM_PROFILE, DB_STOP_STORE_FAULT, 0, 0U, 0U, 0U, {ST(0xFF80002C, 4, 0x000A0000)}},
    /* cache-control from the cached view */
    {"cache-control-from-p1", OUT_V, DB_STOP_STORE_FAULT, 0, 0U, 0U, 0U, {ST(0xFF00001C, 4, 0x0000090D)}},
    /* register-sequence: the ordered stores are accepted once and again after db_reset */
    {"sequence-accepted", OUT_V, DB_STOP_BUDGET, -1, 0U, 0U, 1U, {SEQ_FIRST, SEQ_CTRL, ST(0xA05F8054, 4, 0x00000500), SEQ_SIZE, SEQ_LAST}},
    {"sequence-border-first", OUT_V, DB_STOP_STORE_FAULT, 0, 0U, 0U, 0U, {ST(0xA05F8040, 4, 0x00000000)}},
    {"sequence-first-wrong-value", OUT_V, DB_STOP_STORE_FAULT, 0, 0U, 0U, 0U, {ST(0xA05F8008, 4, 0x00000001)}},
    {"sequence-second-wrong-value", OUT_V, DB_STOP_STORE_FAULT, 1, 0U, 0U, 0U, {ST(0xA05F8008, 4, 0x00000000), ST(0xA05F8040, 4, 0x00000001)}},
    {"sequence-first-twice", OUT_V, DB_STOP_STORE_FAULT, 1, 0U, 0U, 0U, {ST(0xA05F8008, 4, 0x00000000), ST(0xA05F8008, 4, 0x00000000)}},
    {"sequence-half-width", OUT_V, DB_STOP_STORE_FAULT, 0, 0U, 0U, 0U, {ST(0xA05F8008, 2, 0x00000000)}},
    {"sequence-sof2-before-control", OUT_V, DB_STOP_STORE_FAULT, 2, 0U, 0U, 0U, {SEQ_FIRST, ST(0xA05F8054, 4, 0x00000500)}},
    {"sequence-sof2-wrong-control", OUT_V, DB_STOP_STORE_FAULT, 4, 0U, 0U, 0U, {SEQ_FIRST, ST(0xA05F8044, 4, 0x00800005), ST(0xA05F8050, 4, 0x00000000), ST(0xA05F8054, 4, 0x00000500)}},
    {"sequence-sof2-wrong-value", OUT_V, DB_STOP_STORE_FAULT, 4, 0U, 0U, 0U, {SEQ_FIRST, SEQ_CTRL, ST(0xA05F8054, 4, 0x00000A00)}},
    {"sequence-later-word-before-size", OUT_V, DB_STOP_STORE_FAULT, 5, 0U, 0U, 0U, {SEQ_FIRST, SEQ_CTRL, ST(0xA05F8054, 4, 0x00000500), ST(0xA05F80D0, 4, 0x00000100)}},
    {"sequence-later-word-wrong-size", OUT_V, DB_STOP_STORE_FAULT, 6, 0U, 0U, 0U, {SEQ_FIRST, SEQ_CTRL, ST(0xA05F8054, 4, 0x00000500), ST(0xA05F805C, 4, 0x0013BC9F), ST(0xA05F80D0, 4, 0x00000100)}},
    {"sequence-load-of-a-word", OUT_V, DB_STOP_LOAD_FAULT, 1, 0U, 0U, 0U, {ST(0xA05F8008, 4, 0x00000000), LD(0xA05F8008, 4)}},
    {"sequence-load-after-all", OUT_V, DB_STOP_LOAD_FAULT, 10, 0U, 0U, 0U, {SEQ_FIRST, SEQ_CTRL, ST(0xA05F8054, 4, 0x00000500), SEQ_SIZE, ST(0xA05F80D0, 4, 0x00000100), ST(0xA05F80F0, 4, 0x00240024), ST(0xA05F80DC, 4, 0x00240204), ST(0xA05F80EC, 4, 0x000000A4), LD(0xA05F80D0, 4)}},
    /* every sequence word refuses a load from reset, whatever the cursor holds: resolve_memory names the address a sequence word
     * before the Holly, display and PVR lookups, and the declared rule in the comment above seq_words is "loads never" */
    {"sequence-load-reset-0", OUT_V, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xA05F8008, 4)}},
    {"sequence-load-reset-1", OUT_V, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xA05F8040, 4)}},
    {"sequence-load-reset-2", OUT_V, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xA05F8054, 4)}},
    {"sequence-load-reset-3", OUT_V, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xA05F80D0, 4)}},
    {"sequence-load-reset-4", OUT_V, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xA05F80F0, 4)}},
    {"sequence-load-reset-5", OUT_V, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xA05F80DC, 4)}},
    {"sequence-load-reset-6", OUT_V, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xA05F80EC, 4)}},
    {"sequence-load-reset-7", OUT_V, DB_STOP_LOAD_FAULT, 0, 0U, 0U, 0U, {LD(0xA0702C00, 4)}},
    /* cable-port, word store: the declared rule is "stores refused" for the word whatever its value, also after a long store */
    {"cable-word-store-vga-bits", OUT_V, DB_STOP_STORE_FAULT, 0, 0U, 0U, 0U, {ST(0xFF800030, 2, 0x00000300)}},
    {"cable-word-store-after-long", OUT_V, DB_STOP_STORE_FAULT, 1, 0U, 0U, 0U, {ST(0xFF80002C, 4, 0x000A0000), ST(0xFF800030, 2, 0x00000000)}},
    {"sequence-scene", SUITE_SCENE_PROFILE, DB_STOP_STORE_FAULT, 0, 0U, 0U, 0U, {ST(0xA05F8008, 4, 0x00000000)}},
    {"sequence-program", SUITE_PROGRAM_PROFILE, DB_STOP_STORE_FAULT, 0, 0U, 0U, 0U, {ST(0xA05F8008, 4, 0x00000000)}}
};

/* admitted-rows, first half: OR, AND, LDS and STS of PR, MOVA, CMP/GT, CMP/GE, BT/S taken and not taken, the shifts and the rotates. */
static unsigned out_build_alu(out_prog *p, unsigned *i_or, unsigned *i_mova) {
    memset(p, 0, sizeof(*p));
    (void)out_lit(p, 1U, UINT32_C(0x0000F0F1));
    (void)out_lit(p, 2U, UINT32_C(0x00FF0F00));
    *i_or = out_op(p, UINT32_C(0x221B)); /* or r1,r2: 0x00FFFFF1 */
    (void)out_lit(p, 3U, UINT32_C(0x0000FF0F));
    (void)out_op(p, UINT32_C(0x2329)); /* and r2,r3: 0x0000FF01 */
    (void)out_op(p, UINT32_C(0x432A)); /* lds r3,pr */
    (void)out_op(p, UINT32_C(0x042A)); /* sts pr,r4 */
    *i_mova = out_op(p, UINT32_C(0xC701)); /* mova @(1,pc),r0 */
    (void)out_op(p, UINT32_C(0x6703)); /* mov r0,r7 */
    (void)out_lit(p, 5U, UINT32_C(0xFFFFFFFE));
    (void)out_lit(p, 6U, UINT32_C(0x00000001));
    (void)out_op(p, UINT32_C(0x3657)); /* cmp/gt r5,r6: 1 > -2 signed, T = 1 */
    (void)out_op(p, UINT32_C(0x8D01)); /* bt/s over one instruction */
    (void)out_op(p, UINT32_C(0x7801)); /* add #1,r8 (the delay slot always runs) */
    (void)out_op(p, UINT32_C(0x7902)); /* add #2,r9 (skipped) */
    (void)out_op(p, UINT32_C(0x3563)); /* cmp/ge r6,r5: -2 >= 1 is false, T = 0 */
    (void)out_op(p, UINT32_C(0x8D01));
    (void)out_op(p, UINT32_C(0x7810)); /* add #0x10,r8 */
    (void)out_op(p, UINT32_C(0x7920)); /* add #0x20,r9 */
    (void)out_lit(p, 10U, UINT32_C(0x80000001));
    (void)out_op(p, UINT32_C(0x4A00)); /* shll: 0x00000002 */
    (void)out_op(p, UINT32_C(0x4A08)); /* shll2: 0x00000008 */
    (void)out_op(p, UINT32_C(0x4A18)); /* shll8: 0x00000800 */
    (void)out_op(p, UINT32_C(0x4A19)); /* shlr8: 0x00000008 */
    (void)out_op(p, UINT32_C(0x4A28)); /* shll16: 0x00080000 */
    (void)out_lit(p, 11U, UINT32_C(0x80000001));
    (void)out_op(p, UINT32_C(0x4B04)); /* rotl: 0x00000003 */
    (void)out_lit(p, 12U, UINT32_C(0x80000001));
    (void)out_op(p, UINT32_C(0x4C05)); /* rotr: 0xC0000000 */
    (void)out_op(p, UINT32_C(0xAFFE));
    return out_op(p, UINT32_C(0x0009));
}

/* admitted-rows, second half: the byte post-increment load, the indexed byte load, the word load with displacement, PREF to RAM,
 * JSR and BSR into subroutines that return with RTS and a delay-slot add. Words 2 to 5 are the two subroutines behind a BRA. */
static unsigned out_build_memory(out_prog *p, unsigned *i_bsr) {
    unsigned main_word;
    memset(p, 0, sizeof(*p));
    (void)out_op(p, UINT32_C(0xA004)); /* bra main */
    (void)out_op(p, UINT32_C(0x0009));
    (void)out_op(p, UINT32_C(0x000B)); /* sub1: rts */
    (void)out_op(p, UINT32_C(0x7707)); /* add #7,r7 */
    (void)out_op(p, UINT32_C(0x000B)); /* sub2: rts */
    (void)out_op(p, UINT32_C(0x7709)); /* add #9,r7 */
    main_word = p->n;
    (void)out_lit(p, 13U, OUT_DATA_ADDRESS);
    (void)out_op(p, UINT32_C(0x6ED4)); /* mov.b @r13+,r14 */
    (void)out_lit(p, 3U, OUT_DATA_ADDRESS);
    (void)out_lit(p, 0U, UINT32_C(1));
    (void)out_op(p, UINT32_C(0x043C)); /* mov.b @(r0,r3),r4 */
    (void)out_op(p, UINT32_C(0x8532)); /* mov.w @(2,r3),r0 */
    (void)out_op(p, UINT32_C(0x0383)); /* pref @r3 */
    (void)out_lit(p, 1U, SUITE_ENTRY + 4U);
    (void)out_op(p, UINT32_C(0x410B)); /* jsr @r1 */
    (void)out_op(p, UINT32_C(0x0009));
    *i_bsr = out_op(p, UINT32_C(0xB000) | ((4U - p->n - 2U) & UINT32_C(0xFFF))); /* bsr sub2 */
    (void)out_op(p, UINT32_C(0x0009));
    (void)out_op(p, UINT32_C(0x052A)); /* sts pr,r5 */
    (void)out_op(p, UINT32_C(0xAFFE));
    (void)out_op(p, UINT32_C(0x0009));
    return main_word;
}

/* A video guest that jumps to the alias of its own RAM: it loads a literal PC-relative from the alias and adds to r2; with a cache
 * control value it then stores it from the alias. */
static unsigned out_build_alias(out_prog *p, unsigned with_ccr, uint32_t ccr_value, unsigned *i_store) {
    unsigned park;
    memset(p, 0, sizeof(*p));
    (void)out_lit(p, 1U, OUT_ALIAS + 6U);
    (void)out_op(p, UINT32_C(0x412B)); /* jmp @r1 */
    (void)out_op(p, UINT32_C(0x0009));
    (void)out_lit(p, 3U, UINT32_C(0xC0FFEE11)); /* word 3, so the alias address above */
    (void)out_op(p, UINT32_C(0x725A)); /* add #0x5A,r2 */
    *i_store = 0U;
    if (with_ccr != 0U) {
        (void)out_lit(p, 6U, OUT_CCR);
        (void)out_lit(p, 7U, ccr_value);
        *i_store = out_op(p, UINT32_C(0x2672)); /* mov.l r7,@r6 */
        (void)out_op(p, UINT32_C(0x7901)); /* add #1,r9 */
    }
    park = out_op(p, UINT32_C(0xAFFE));
    (void)out_op(p, UINT32_C(0x0009));
    return park;
}

static int out_one(const char *id, const char *profile, const uint16_t *words, unsigned count, db_stop stop, uint32_t pc, uint32_t fault) {
    out_prog p;
    db_machine *machine = NULL;
    memset(&p, 0, sizeof(p));
    current_row = id;
    memcpy(p.w, words, count * sizeof(uint16_t));
    p.n = count;
    CHECK(out_load(profile, &p, &machine) == 0);
    CHECK(out_refused(machine, profile, stop, pc, fault) == 0);
    db_destroy(machine);
    return 0;
}

/* ---- data accesses at the alias. The video profile's uncached alias is also applied to the data address of the forms that take the
 * shared load and store path (load_access, store_access, and the FMOV path in execute_fmov); the older MOV.B/W/L @Rm,Rn and
 * Rm,@Rn arms (DB_OP_LOAD and DB_OP_STORE) resolve the address as written and do not. These cases pin that split as declared
 * behaviour. Each expectation is derived from reading those code paths and the data bytes of the image (0x80, 0x7F, 0, 0 read as
 * the little-endian long 0x00007F80); none is copied from a Core run. Making the forms consistent needs a Core change. */
#define OUT_ALIAS_DATA (OUT_ALIAS + OUT_DATA) /* the alias of the data bytes at SUITE_ENTRY + OUT_DATA */

static int out_alias_run(const char *id, const out_prog *p, db_snapshot *s) {
    db_machine *machine = NULL;
    current_row = id;
    CHECK(out_load(OUT_V, p, &machine) == 0 && out_parked(machine, s) == 0);
    db_destroy(machine);
    return 0;
}

static int out_alias_refused(const char *id, const out_prog *p, db_stop stop, unsigned at, uint32_t fault) {
    db_machine *machine = NULL;
    current_row = id;
    CHECK(out_load(OUT_V, p, &machine) == 0);
    CHECK(out_refused(machine, OUT_V, stop, SUITE_ENTRY + 2U * at, fault) == 0);
    db_destroy(machine);
    return 0;
}

static int out_data_alias(void) {
    out_prog p;
    db_snapshot s;
    unsigned at;
    /* used: MOV.L @Rm+,Rn goes through execute_system and load_access, which applies alias_view: r2 is the RAM long, r1 moves on by 4 */
    memset(&p, 0, sizeof(p));
    (void)out_lit(&p, 1U, OUT_ALIAS_DATA);
    (void)out_op(&p, UINT32_C(0x6216)); /* mov.l @r1+,r2 */
    (void)out_op(&p, UINT32_C(0xAFFE));
    (void)out_op(&p, UINT32_C(0x0009));
    CHECK(out_alias_run("alias-data-postinc-long", &p, &s) == 0);
    CHECK(s.gpr[2] == UINT32_C(0x00007F80) && s.gpr[1] == OUT_ALIAS_DATA + 4U);
    /* used: MOV.B @Rm+,Rn (one of the 22 listed forms) goes through load_access: sign-extended 0x80, r1 moves on by 1 */
    memset(&p, 0, sizeof(p));
    (void)out_lit(&p, 1U, OUT_ALIAS_DATA);
    (void)out_op(&p, UINT32_C(0x6214)); /* mov.b @r1+,r2 */
    (void)out_op(&p, UINT32_C(0xAFFE));
    (void)out_op(&p, UINT32_C(0x0009));
    CHECK(out_alias_run("alias-data-postinc-byte", &p, &s) == 0);
    CHECK(s.gpr[2] == UINT32_C(0xFFFFFF80) && s.gpr[1] == OUT_ALIAS_DATA + 1U);
    /* used: LDC.L @Rm+,VBR goes through execute_system and load_access; STC VBR,Rn then shows the value that was loaded */
    memset(&p, 0, sizeof(p));
    (void)out_lit(&p, 1U, OUT_ALIAS_DATA);
    (void)out_op(&p, UINT32_C(0x4127)); /* ldc.l @r1+,vbr */
    (void)out_op(&p, UINT32_C(0x0422)); /* stc vbr,r4 */
    (void)out_op(&p, UINT32_C(0xAFFE));
    (void)out_op(&p, UINT32_C(0x0009));
    CHECK(out_alias_run("alias-data-ldc-l", &p, &s) == 0);
    CHECK(s.gpr[4] == UINT32_C(0x00007F80) && s.gpr[1] == OUT_ALIAS_DATA + 4U);
    /* used: STC.L VBR,@-Rn goes through execute_system and store_access: the long lands in RAM, which a plain load at the cached
     * address reads back; Rn keeps the address as written (the alias address minus 4), not the RAM view */
    memset(&p, 0, sizeof(p));
    (void)out_lit(&p, 1U, OUT_ALIAS_DATA + 0x20U);
    (void)out_lit(&p, 5U, UINT32_C(0x12345678));
    (void)out_lit(&p, 3U, OUT_DATA_ADDRESS + 0x1CU);
    (void)out_op(&p, UINT32_C(0x452E)); /* ldc r5,vbr */
    (void)out_op(&p, UINT32_C(0x4123)); /* stc.l vbr,@-r1 */
    (void)out_op(&p, UINT32_C(0x6432)); /* mov.l @r3,r4 at the cached address of the same RAM */
    (void)out_op(&p, UINT32_C(0xAFFE));
    (void)out_op(&p, UINT32_C(0x0009));
    CHECK(out_alias_run("alias-data-stc-l", &p, &s) == 0);
    CHECK(s.gpr[4] == UINT32_C(0x12345678) && s.gpr[1] == OUT_ALIAS_DATA + 0x1CU);
    /* used: FMOV.S @Rm,FRn and FMOV.S FRm,@Rn go through execute_fmov, which applies alias_view to the base address. The load
     * copies the long into FR3 and the store writes it through the alias; a plain load at the cached address reads it back. */
    memset(&p, 0, sizeof(p));
    (void)out_lit(&p, 1U, OUT_ALIAS_DATA);
    (void)out_lit(&p, 6U, OUT_ALIAS_DATA + 0x24U);
    (void)out_lit(&p, 7U, OUT_DATA_ADDRESS + 0x24U);
    (void)out_op(&p, UINT32_C(0xF318)); /* fmov.s @r1,fr3 */
    (void)out_op(&p, UINT32_C(0xF63A)); /* fmov.s fr3,@r6 */
    (void)out_op(&p, UINT32_C(0x6872)); /* mov.l @r7,r8 at the cached address of the same RAM */
    (void)out_op(&p, UINT32_C(0xAFFE));
    (void)out_op(&p, UINT32_C(0x0009));
    CHECK(out_alias_run("alias-data-fmov", &p, &s) == 0);
    CHECK(s.gpr[8] == UINT32_C(0x00007F80));
    /* not used: MOV.L @Rm,Rn is the older DB_OP_LOAD arm, which resolves the address as written: no RAM there, a load fault at the
     * alias address (the same address the post-increment form above read) */
    memset(&p, 0, sizeof(p));
    (void)out_lit(&p, 1U, OUT_ALIAS_DATA);
    at = out_op(&p, UINT32_C(0x6212)); /* mov.l @r1,r2 */
    CHECK(out_alias_refused("alias-data-load-long", &p, DB_STOP_LOAD_FAULT, at, OUT_ALIAS_DATA) == 0);
    /* not used: MOV.L Rm,@Rn is the older DB_OP_STORE arm: a store fault at the alias address with RAM unchanged */
    memset(&p, 0, sizeof(p));
    (void)out_lit(&p, 6U, OUT_ALIAS_DATA + 0x10U);
    (void)out_lit(&p, 7U, UINT32_C(0x01020304));
    at = out_op(&p, UINT32_C(0x2672)); /* mov.l r7,@r6 */
    CHECK(out_alias_refused("alias-data-store-long", &p, DB_STOP_STORE_FAULT, at, OUT_ALIAS_DATA + 0x10U) == 0);
    return 0;
}

/* A program-only word that is not one of the 22 listed forms stops unsupported in the video profile at its first fetch. TAS.B is
 * among them: it never reaches the alias. The words are hand-assembled: DIV1 R2,R1; XOR R2,R1; MULS.W R2,R1; TAS.B @R1; MOV.W @R1+,R2;
 * MOV.L @(0,R1),R2; MOV.B R0,@(0,R1); LDS.L @R1+,PR. */
static int out_unlisted_words(void) {
    static const uint16_t words[] = {UINT16_C(0x3124), UINT16_C(0x212A), UINT16_C(0x212F), UINT16_C(0x411B), UINT16_C(0x6215), UINT16_C(0x5210),
                                     UINT16_C(0x8010), UINT16_C(0x4126)};
    for (size_t i = 0U; i < sizeof(words) / sizeof(words[0]); ++i) {
        const uint16_t two[2] = {words[i], UINT16_C(0x0009)};
        CHECK(out_one("unlisted-word", OUT_V, two, 2U, DB_STOP_UNSUPPORTED_OPCODE, SUITE_ENTRY, UINT32_MAX) == 0);
    }
    return 0;
}

static int group_outside(void) {
    out_prog p;
    db_machine *machine = NULL;
    db_snapshot s;
    unsigned i_or = 0U, i_mova = 0U, i_bsr = 0U, i_store = 0U, park = 0U;
    for (size_t i = 0U; i < sizeof(out_cases) / sizeof(out_cases[0]); ++i)
        if (out_script(&out_cases[i]) != 0) return 1;

    /* admitted-rows: every listed form executes in the video profile with the result a hand evaluation gives */
    current_row = "admitted-alu";
    park = out_build_alu(&p, &i_or, &i_mova);
    CHECK(out_load(OUT_V, &p, &machine) == 0 && out_parked(machine, &s) == 0);
    CHECK(s.gpr[2] == UINT32_C(0x00FFFFF1) && s.gpr[3] == UINT32_C(0x0000FF01) && s.gpr[4] == UINT32_C(0x0000FF01));
    CHECK(s.gpr[7] == ((SUITE_ENTRY + 2U * i_mova + 4U) & ~UINT32_C(3)) + 4U);
    CHECK(s.gpr[8] == UINT32_C(0x11) && s.gpr[9] == UINT32_C(0x20));
    CHECK(s.gpr[10] == UINT32_C(0x00080000) && s.gpr[11] == UINT32_C(3) && s.gpr[12] == UINT32_C(0xC0000000));
    CHECK(s.pc == SUITE_ENTRY + 2U * (park - 1U));
    db_destroy(machine);
    machine = NULL;
    /* the same program stops at its first program-only form, OR Rm,Rn, in the scene profile */
    CHECK(out_load(SUITE_SCENE_PROFILE, &p, &machine) == 0);
    CHECK(out_refused(machine, SUITE_SCENE_PROFILE, DB_STOP_UNSUPPORTED_OPCODE, SUITE_ENTRY + 2U * i_or, UINT32_MAX) == 0);
    db_destroy(machine);
    machine = NULL;

    current_row = "admitted-memory";
    (void)out_build_memory(&p, &i_bsr);
    CHECK(out_load(OUT_V, &p, &machine) == 0 && out_parked(machine, &s) == 0);
    CHECK(s.gpr[14] == UINT32_C(0xFFFFFF80) && s.gpr[13] == OUT_DATA_ADDRESS + 1U && s.gpr[4] == UINT32_C(0x7F));
    CHECK(s.gpr[0] == UINT32_C(0xFFFF9234) && s.gpr[7] == UINT32_C(16) && s.gpr[5] == SUITE_ENTRY + 2U * (i_bsr + 2U));
    db_destroy(machine);
    machine = NULL;

    /* a program-only row that is not listed still stops unsupported in the video profile */
    {
        const uint16_t div0u[2] = {UINT16_C(0x0019), UINT16_C(0x0009)};
        CHECK(out_one("unlisted-div0u", OUT_V, div0u, 2U, DB_STOP_UNSUPPORTED_OPCODE, SUITE_ENTRY, UINT32_MAX) == 0);
    }
    CHECK(out_unlisted_words() == 0);
    /* pref-rule: PREF into the store-queue range still stops */
    current_row = "pref-store-queue";
    memset(&p, 0, sizeof(p));
    (void)out_lit(&p, 3U, UINT32_C(0xE0000000));
    i_store = out_op(&p, UINT32_C(0x0383));
    CHECK(out_load(OUT_V, &p, &machine) == 0);
    CHECK(out_refused(machine, OUT_V, DB_STOP_UNSUPPORTED_OPCODE, SUITE_ENTRY + 2U * i_store, UINT32_MAX) == 0);
    db_destroy(machine);
    machine = NULL;

    /* exit-rule: PR is 0 in the video profile, so the last RTS and its delay slot end with a fetch fault at 0 */
    {
        const uint16_t leave[2] = {UINT16_C(0x000B), UINT16_C(0x0009)};
        db_run_result r;
        current_row = "exit-rule";
        memset(&p, 0, sizeof(p));
        memcpy(p.w, leave, sizeof(leave));
        p.n = 2U;
        CHECK(out_load(OUT_V, &p, &machine) == 0);
        CHECK(db_run(machine, 10U, &r) == DB_OK && r.stop == DB_STOP_FETCH_FAULT && r.fault_address == 0U && r.retired == 2U && r.pc == 0U);
        db_destroy(machine);
        machine = NULL;
    }

    /* uncached-alias: fetch and a PC-relative read run the RAM view in the video profile; the scene profile faults at the alias.
     * The data forms are pinned by out_data_alias, which runs last: some use the view and some do not. */
    current_row = "alias-fetch";
    park = out_build_alias(&p, 0U, 0U, &i_store);
    CHECK(out_load(OUT_V, &p, &machine) == 0 && out_parked(machine, &s) == 0);
    CHECK(s.gpr[2] == UINT32_C(0x5A) && s.gpr[3] == UINT32_C(0xC0FFEE11) && s.pc == OUT_ALIAS + 2U * park);
    db_destroy(machine);
    machine = NULL;
    CHECK(out_load(SUITE_SCENE_PROFILE, &p, &machine) == 0);
    CHECK(out_refused(machine, SUITE_SCENE_PROFILE, DB_STOP_FETCH_FAULT, OUT_ALIAS + 6U, OUT_ALIAS + 6U) == 0);
    db_destroy(machine);
    machine = NULL;

    /* cache-control: 0x090D from the alias is accepted; another value stops with the machine unchanged */
    current_row = "cache-control-accepted";
    park = out_build_alias(&p, 1U, UINT32_C(0x0000090D), &i_store);
    CHECK(out_load(OUT_V, &p, &machine) == 0 && out_parked(machine, &s) == 0);
    CHECK(s.gpr[9] == 1U && s.gpr[2] == UINT32_C(0x5A) && s.pc == OUT_ALIAS + 2U * park);
    db_destroy(machine);
    machine = NULL;
    current_row = "cache-control-other-value";
    park = out_build_alias(&p, 1U, UINT32_C(0x0000090C), &i_store);
    CHECK(out_load(OUT_V, &p, &machine) == 0);
    CHECK(out_refused(machine, OUT_V, DB_STOP_STORE_FAULT, OUT_ALIAS + 2U * i_store, OUT_CCR) == 0);
    db_destroy(machine);
    machine = NULL;
    return out_data_alias(); /* last: a mutant's first failing case stays the named one */
}

typedef struct suite_group {
    const char *name;
    int (*run)(void);
} suite_group;

static const suite_group groups[] = {
    {"tracer", group_tracer},
    {"bits", group_bits},
    {"ack", group_ack},
    {"negatives", group_negatives},
    {"stops", group_stops},
    {"profiles", group_profiles},
    {"scanout", group_scanout},
    {"video-timer", group_video_timer},
    {"latch", group_latch},
    {"levels", group_levels},
    {"accept-matrix", group_accept_matrix},
    {"entry-state", group_entry_state},
    {"slot", group_slot},
    {"reenter", group_reenter},
    {"priority", group_priority},
    {"schedule", group_schedule},
    {"status", group_status},
    {"split", group_split},
    {"determinism", group_determinism},
    {"guest", group_guest},
    {"controls", group_controls},
    {"outside", group_outside},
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
        (void)printf("PASS: holly_state video profile schedule and level-6 vblank through the public API at the declared boundaries controls=%u\n", control_total);
    return 0;
}
