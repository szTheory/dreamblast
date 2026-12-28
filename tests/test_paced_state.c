/* Paced-guest decode suite: the two SH-4 forms an original compiled timer-paced guest executes that the
 * scene profile did not decode, AND #imm,R0 and SHLD Rm,Rn, observed only through the public API.
 * Guest words are hand-assembled from the Renesas SH7750 Hardware Manual (R01UH0456EJ0702 Rev. 7.02)
 * instruction tables and the forms the scene profile already decodes, never from assembler or compiler
 * output. Expected values are literal constants derived from the operation descriptions cited in
 * tests/fixtures/sh4/paced_literals.json (ids in the comments), not Core macros. The compiler decided only
 * which encodings are needed; the literals decide what each one does.
 *
 * Every executed row observes the whole machine, not only its operands: a marker prefix loads a distinct
 * non-zero value into R0-R14, the word under test runs, and a four-word tail stores SR, VBR, SSR and SPC on the
 * stack with STC.L. All sixteen general registers, T, the program counter and the four stored system registers
 * are compared with literals, so a decode that writes any other register or system register fails.
 *
 * Groups are selected with --group NAME and each prints "GROUP NAME pass checks=N" with its counted passing
 * checks; with no argument every group runs in order and the final PASS line is printed only when every
 * group passed. A guest stop that is not a budget stop prints one line naming the group, the stop, the
 * program counter and the opcode. Guest arrays used by this suite are suite_paced_*_words. */
#include "dreamblast/dreamblast.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))

static const char *current_group = "none";
static unsigned checks;

/* Every CHECK that passes is counted; a group prints the count on its GROUP line. */
#define CHECK(condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "FAIL group=%s %s:%d: %s\n", current_group, __FILE__, __LINE__, #condition); \
        return 1; \
    } \
    ++checks; \
} while (0)

#define SUITE_ENTRY UINT32_C(0x8C010000)
#define SUITE_DIGEST_SIZE UINT32_C(0x20000)

static const char *const stop_names[] = {
    "DB_STOP_BUDGET", "DB_STOP_UNSUPPORTED_OPCODE", "DB_STOP_FETCH_FAULT", "DB_STOP_STORE_FAULT",
    "DB_STOP_LOAD_FAULT", "DB_STOP_ILLEGAL_SLOT", "DB_STOP_MAPLE_FAULT", "DB_STOP_AICA_FAULT",
    "DB_STOP_PROGRAM_RETURN", "DB_STOP_SERIAL_FULL", "DB_STOP_BIOS_VECTOR", "DB_STOP_BL1_EXCEPTION"
};

/* A run that stopped on anything but its budget is reported from the observed result and ends the group. */
static int report_stop(const db_run_result *result) {
    (void)fprintf(stderr, "FAIL group=%s reason=stop:%s pc=0x%08lX opcode=0x%04X\n", current_group,
                  (unsigned)result->stop < ARRAY_COUNT(stop_names) ? stop_names[result->stop] : "DB_STOP_UNKNOWN",
                  (unsigned long)result->pc, (unsigned)result->opcode);
    return 1;
}

/* Marker prefix, run before every guest. Fifteen MOV #imm,Rn words put a distinct non-zero value in each of
 * R0-R14 (the 8-bit immediate is sign-extended, so R(n) holds 0xFFFFFF90 plus n) and a NOP pads the prefix to a
 * four-byte multiple, so the PC-relative literal loads of the guest that follows keep their displacements. R15
 * keeps the profile stack pointer, which the readback tail uses. suite_paced_markers holds the literal values. */
static const uint16_t suite_paced_marker_words[] = {
    UINT16_C(0xE090), /* core:mov-imm | mov #-112,r0 */
    UINT16_C(0xE191), /* core:mov-imm | mov #-111,r1 */
    UINT16_C(0xE292), /* core:mov-imm | mov #-110,r2 */
    UINT16_C(0xE393), /* core:mov-imm | mov #-109,r3 */
    UINT16_C(0xE494), /* core:mov-imm | mov #-108,r4 */
    UINT16_C(0xE595), /* core:mov-imm | mov #-107,r5 */
    UINT16_C(0xE696), /* core:mov-imm | mov #-106,r6 */
    UINT16_C(0xE797), /* core:mov-imm | mov #-105,r7 */
    UINT16_C(0xE898), /* core:mov-imm | mov #-104,r8 */
    UINT16_C(0xE999), /* core:mov-imm | mov #-103,r9 */
    UINT16_C(0xEA9A), /* core:mov-imm | mov #-102,r10 */
    UINT16_C(0xEB9B), /* core:mov-imm | mov #-101,r11 */
    UINT16_C(0xEC9C), /* core:mov-imm | mov #-100,r12 */
    UINT16_C(0xED9D), /* core:mov-imm | mov #-99,r13 */
    UINT16_C(0xEE9E), /* core:mov-imm | mov #-98,r14 */
    UINT16_C(0x0009), /* core:nop | nop */
};
#define MARKER_COUNT ARRAY_COUNT(suite_paced_marker_words)
#define MARKER_REGISTERS 15U
static const uint32_t suite_paced_markers[] = {
    UINT32_C(0xFFFFFF90), UINT32_C(0xFFFFFF91), UINT32_C(0xFFFFFF92), UINT32_C(0xFFFFFF93), UINT32_C(0xFFFFFF94),
    UINT32_C(0xFFFFFF95), UINT32_C(0xFFFFFF96), UINT32_C(0xFFFFFF97), UINT32_C(0xFFFFFF98), UINT32_C(0xFFFFFF99),
    UINT32_C(0xFFFFFF9A), UINT32_C(0xFFFFFF9B), UINT32_C(0xFFFFFF9C), UINT32_C(0xFFFFFF9D), UINT32_C(0xFFFFFF9E),
};

/* Readback tail: STC.L SR, VBR, SSR and SPC,@-R15 store the four system registers below the profile stack top
 * UINT32_C(0x8CFFFFFC), one longword each, so R15 ends 16 bytes lower, at 0x8CFFFFEC. Reading them back costs no
 * general register, so a clobber of R0-R14 cannot be overwritten by the readback. */
#define TAIL_STACK UINT32_C(0x8CFFFFEC)
#define SR_INITIAL UINT32_C(0x400000F0)

/* Value guest. Four loads put R0-R3 from a pool, a TST #imm,R0 sets T to a chosen value, the word under test
 * runs, then the readback tail. TST #0,R0 (0xC800) always sets T; TST #0xFF,R0 (0xC8FF) clears T when the low
 * byte of R0 is not zero. Pool halfwords at words 10-17 are patched per row (R0, R1, R2, R3 low then high); the
 * TST slot (word 4) and the word under test (word 5) are patched per row. */
static const uint16_t suite_paced_value_words[] = {
    UINT16_C(0xD004), /* core:mov-l-pcrel | mov.l .+20,r0 */
    UINT16_C(0xD105), /* core:mov-l-pcrel | mov.l .+22,r1 */
    UINT16_C(0xD205), /* core:mov-l-pcrel | mov.l .+24,r2 */
    UINT16_C(0xD306), /* core:mov-l-pcrel | mov.l .+26,r3 */
    UINT16_C(0xC800), /* core:tst-imm | tst #0,r0 */
    UINT16_C(0xC900), /* and-imm-r0 | and #0,r0 */
    UINT16_C(0x4F03), /* core:stc-l | stc.l sr,@-r15 */
    UINT16_C(0x4F23), /* core:stc-l | stc.l vbr,@-r15 */
    UINT16_C(0x4F33), /* core:stc-l | stc.l ssr,@-r15 */
    UINT16_C(0x4F43), /* core:stc-l | stc.l spc,@-r15 */
    UINT16_C(0x0000), /* data:r0-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:r0-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:r1-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:r1-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:r2-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:r2-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:r3-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:r3-hi | .word 0x0000 */
};
#define VALUE_SETTER_INDEX 4U
#define VALUE_LISTED_INDEX 5U
#define VALUE_POOL_INDEX 10U
#define VALUE_BUDGET 26U /* the 16-word prefix, four loads, TST, the word under test and the four-word tail */
#define VALUE_END_PC UINT32_C(0x8C010034)
#define TST_SET_T UINT16_C(0xC800)
#define TST_CLEAR_T UINT16_C(0xC8FF)

/* High-register guest: R0 and R1 are loaded, copied to R12 and R13, then the word under test runs on R12 and R13,
 * then the readback tail. */
static const uint16_t suite_paced_high_words[] = {
    UINT16_C(0xD004), /* core:mov-l-pcrel | mov.l .+20,r0 */
    UINT16_C(0xD105), /* core:mov-l-pcrel | mov.l .+22,r1 */
    UINT16_C(0x6C03), /* core:mov-reg | mov r0,r12 */
    UINT16_C(0x6D13), /* core:mov-reg | mov r1,r13 */
    UINT16_C(0x4CDD), /* shld | shld r13,r12 */
    UINT16_C(0x4F03), /* core:stc-l | stc.l sr,@-r15 */
    UINT16_C(0x4F23), /* core:stc-l | stc.l vbr,@-r15 */
    UINT16_C(0x4F33), /* core:stc-l | stc.l ssr,@-r15 */
    UINT16_C(0x4F43), /* core:stc-l | stc.l spc,@-r15 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x0000), /* data:r0-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:r0-hi | .word 0x0000 */
    UINT16_C(0x0000), /* data:r1-lo | .word 0x0000 */
    UINT16_C(0x0000), /* data:r1-hi | .word 0x0000 */
};
#define HIGH_LISTED_INDEX 4U
#define HIGH_POOL_INDEX 10U
#define HIGH_BUDGET 25U /* the 16-word prefix, two loads, two copies, the word under test and the four-word tail */
#define HIGH_END_PC UINT32_C(0x8C010032)

/* Delay-slot guest: R0 = 85 and R3 = 5, then BRA with a one-word skip; the word under test is the slot and the
 * branch target is the readback tail. */
static const uint16_t suite_paced_slot_words[] = {
    UINT16_C(0xE055), /* core:mov-imm | mov #85,r0 */
    UINT16_C(0xE305), /* core:mov-imm | mov #5,r3 */
    UINT16_C(0xA001), /* core:bra | bra .+6 */
    UINT16_C(0xC900), /* and-imm-r0 | and #0,r0 */
    UINT16_C(0x0009), /* core:nop | nop */
    UINT16_C(0x4F03), /* core:stc-l | stc.l sr,@-r15 */
    UINT16_C(0x4F23), /* core:stc-l | stc.l vbr,@-r15 */
    UINT16_C(0x4F33), /* core:stc-l | stc.l ssr,@-r15 */
    UINT16_C(0x4F43), /* core:stc-l | stc.l spc,@-r15 */
    UINT16_C(0x0009), /* core:nop | nop */
};
#define SLOT_LISTED_INDEX 3U
#define SLOT_BUDGET 24U /* the 16-word prefix, two moves, BRA, its slot and the four-word tail */
#define SLOT_END_PC UINT32_C(0x8C010032)
#define SLOT_ILLEGAL_PC UINT32_C(0x8C010026)
#define SLOT_ILLEGAL_RETIRED 19U /* the 16-word prefix, two moves and BRA */

static int load_words(db_machine *machine, const uint16_t *words, size_t count, uint32_t address) {
    uint8_t bytes[256];
    if (count > sizeof(bytes) / 2U) return 0;
    for (size_t i = 0U; i < count; ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0x00FF));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
    return db_load(machine, bytes, count * 2U, address, address) == DB_OK;
}

static void patch_long(uint16_t *words, size_t index, uint32_t value) {
    words[index] = (uint16_t)(value & UINT32_C(0xFFFF));
    words[index + 1U] = (uint16_t)(value >> 16U);
}

/* The marker prefix followed by one guest array; returns the word count of the whole program. Guest indexes
 * (setter, listed word, pool) are offset by MARKER_COUNT. */
static size_t build_program(uint16_t *program, const uint16_t *guest, size_t count) {
    memcpy(program, suite_paced_marker_words, sizeof(suite_paced_marker_words));
    memcpy(program + MARKER_COUNT, guest, count * sizeof(guest[0]));
    return MARKER_COUNT + count;
}

/* The register file every row starts from once the prefix ran: R0-R14 hold their markers and R15 holds the
 * stack pointer the readback tail leaves behind. A row replaces only the registers it is allowed to change. */
static void marker_registers(uint32_t expected[16]) {
    for (size_t i = 0U; i < MARKER_REGISTERS; ++i) expected[i] = suite_paced_markers[i];
    expected[15] = TAIL_STACK;
}

/* All sixteen general registers, one counted check each; the first difference is reported by register. */
static int compare_registers(const db_snapshot *state, const uint32_t expected[16]) {
    for (unsigned i = 0U; i < 16U; ++i) {
        if (state->gpr[i] != expected[i]) {
            (void)fprintf(stderr, "FAIL group=%s reason=register r%u observed=0x%08lX expected=0x%08lX\n", current_group, i,
                          (unsigned long)state->gpr[i], (unsigned long)expected[i]);
            return 1;
        }
        ++checks;
    }
    return 0;
}

static uint32_t stored_word(const uint8_t *bytes, size_t index) {
    return (uint32_t)bytes[index * 4U] | ((uint32_t)bytes[index * 4U + 1U] << 8U) |
        ((uint32_t)bytes[index * 4U + 2U] << 16U) | ((uint32_t)bytes[index * 4U + 3U] << 24U);
}

/* The system registers the tail stored: SPC, SSR, VBR and SR from the lowest address up. SR carries T. */
static int check_system_registers(const db_machine *machine, unsigned t) {
    uint8_t bytes[16];
    CHECK(db_read_memory(machine, TAIL_STACK, bytes, sizeof(bytes)) == DB_OK);
    CHECK(stored_word(bytes, 0U) == UINT32_C(0));
    CHECK(stored_word(bytes, 1U) == UINT32_C(0));
    CHECK(stored_word(bytes, 2U) == UINT32_C(0));
    CHECK(stored_word(bytes, 3U) == (SR_INITIAL | t));
    return 0;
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

/* A refused word stops at its own address with nothing retired and nothing changed, and repeats identically. */
static int stable_refusal(db_machine *machine, uint16_t opcode, uint32_t span) {
    db_snapshot before, after;
    db_run_result first, second, zero;
    const uint64_t digest = region_digest(machine, SUITE_ENTRY, span);
    CHECK(digest != 0U);
    CHECK(db_inspect(machine, &before) == DB_OK);
    CHECK(db_run(machine, 1U, &first) == DB_OK);
    CHECK(first.stop == DB_STOP_UNSUPPORTED_OPCODE);
    CHECK(first.retired == 0U);
    CHECK(first.opcode == opcode);
    CHECK(first.pc == before.pc);
    CHECK(first.fault_address == 0U);
    CHECK(first.cumulative_retired == before.retired);
    CHECK(db_inspect(machine, &after) == DB_OK);
    CHECK(same_state(&before, &after));
    CHECK(region_digest(machine, SUITE_ENTRY, span) == digest);
    CHECK(db_run(machine, 1U, &second) == DB_OK);
    CHECK(second.stop == first.stop);
    CHECK(second.retired == 0U);
    CHECK(second.opcode == first.opcode);
    CHECK(second.pc == first.pc);
    CHECK(second.cumulative_retired == first.cumulative_retired);
    CHECK(db_run(machine, 0U, &zero) == DB_OK);
    CHECK(zero.retired == 0U);
    CHECK(zero.stop == DB_STOP_BUDGET);
    CHECK(db_inspect(machine, &after) == DB_OK);
    CHECK(same_state(&before, &after));
    return 0;
}

/* ---- group literals: every operand-dependent case of the two operation descriptions ---- */

/* AND #imm,R0 (id and-imm-r0): R0 & zero-extended 8-bit immediate -> R0, no other register, no T change.
 * SHLD Rm,Rn (id shld): the low five bits of Rm give the amount; Rm >= 0 shifts Rn left (amount 0 leaves it
 * unchanged, so Rm = 32 is no shift); Rm < 0 shifts Rn right logically by 32 minus the amount, and a zero
 * amount with Rm < 0 gives 0. No T change. The TST word picks the T value before the word under test. */
typedef struct value_row {
    const char *name;
    uint16_t word;
    unsigned t_before;
    uint32_t in[4];
    uint32_t out[4];
} value_row;

#define PAD1 UINT32_C(0x11111111)
#define PAD2 UINT32_C(0x22222222)
#define PAD3 UINT32_C(0x33333333)
static const value_row suite_paced_value_rows[] = {
    /* AND #imm,R0: zero, all-ones, mixed masks, zero extension of the immediate, zero register */
    {"and-zero-mask", UINT16_C(0xC900), 0U, {UINT32_C(0xFFFFFFFF), PAD1, PAD2, PAD3}, {UINT32_C(0x00000000), PAD1, PAD2, PAD3}},
    {"and-all-ones-mask", UINT16_C(0xC9FF), 1U, {UINT32_C(0xA5C3F0E1), PAD1, PAD2, PAD3}, {UINT32_C(0x000000E1), PAD1, PAD2, PAD3}},
    {"and-low-nibble", UINT16_C(0xC90F), 0U, {UINT32_C(0xA5C3F0E1), PAD1, PAD2, PAD3}, {UINT32_C(0x00000001), PAD1, PAD2, PAD3}},
    {"and-high-nibble", UINT16_C(0xC9F0), 1U, {UINT32_C(0xA5C3F0E1), PAD1, PAD2, PAD3}, {UINT32_C(0x000000E0), PAD1, PAD2, PAD3}},
    {"and-mixed-mask", UINT16_C(0xC95A), 0U, {UINT32_C(0xFFFFFFFF), PAD1, PAD2, PAD3}, {UINT32_C(0x0000005A), PAD1, PAD2, PAD3}},
    {"and-disjoint-bits", UINT16_C(0xC9A5), 1U, {UINT32_C(0x5A5A5A5A), PAD1, PAD2, PAD3}, {UINT32_C(0x00000000), PAD1, PAD2, PAD3}},
    {"and-top-bit-immediate", UINT16_C(0xC980), 0U, {UINT32_C(0xFFFFFF80), PAD1, PAD2, PAD3}, {UINT32_C(0x00000080), PAD1, PAD2, PAD3}},
    {"and-zero-register", UINT16_C(0xC9FF), 1U, {UINT32_C(0x00000000), PAD1, PAD2, PAD3}, {UINT32_C(0x00000000), PAD1, PAD2, PAD3}},
    {"and-low-bits-kept", UINT16_C(0xC903), 0U, {UINT32_C(0x00000003), PAD1, PAD2, PAD3}, {UINT32_C(0x00000003), PAD1, PAD2, PAD3}},
    /* SHLD R3,R0: positive, negative, zero and full-width amounts */
    {"shld-left-5", UINT16_C(0x403D), 0U, {UINT32_C(0x00000007), PAD1, PAD2, UINT32_C(0x00000005)}, {UINT32_C(0x000000E0), PAD1, PAD2, UINT32_C(0x00000005)}},
    {"shld-left-31", UINT16_C(0x403D), 1U, {UINT32_C(0x00000003), PAD1, PAD2, UINT32_C(0x0000001F)}, {UINT32_C(0x80000000), PAD1, PAD2, UINT32_C(0x0000001F)}},
    {"shld-left-low-five-bits", UINT16_C(0x403D), 0U, {UINT32_C(0x00000001), PAD1, PAD2, UINT32_C(0x00000025)}, {UINT32_C(0x00000020), PAD1, PAD2, UINT32_C(0x00000025)}},
    {"shld-left-by-32-is-no-shift", UINT16_C(0x403D), 1U, {UINT32_C(0x12345678), PAD1, PAD2, UINT32_C(0x00000020)}, {UINT32_C(0x12345678), PAD1, PAD2, UINT32_C(0x00000020)}},
    {"shld-zero", UINT16_C(0x403D), 0U, {UINT32_C(0x89ABCDEF), PAD1, PAD2, UINT32_C(0x00000000)}, {UINT32_C(0x89ABCDEF), PAD1, PAD2, UINT32_C(0x00000000)}},
    {"shld-right-3-fills-zero", UINT16_C(0x403D), 1U, {UINT32_C(0x80000010), PAD1, PAD2, UINT32_C(0xFFFFFFFD)}, {UINT32_C(0x10000002), PAD1, PAD2, UINT32_C(0xFFFFFFFD)}},
    {"shld-right-1", UINT16_C(0x403D), 0U, {UINT32_C(0x80000001), PAD1, PAD2, UINT32_C(0xFFFFFFFF)}, {UINT32_C(0x40000000), PAD1, PAD2, UINT32_C(0xFFFFFFFF)}},
    {"shld-right-31", UINT16_C(0x403D), 1U, {UINT32_C(0x80000000), PAD1, PAD2, UINT32_C(0xFFFFFFE1)}, {UINT32_C(0x00000001), PAD1, PAD2, UINT32_C(0xFFFFFFE1)}},
    {"shld-right-32-gives-zero", UINT16_C(0x403D), 0U, {UINT32_C(0xDEADBEEF), PAD1, PAD2, UINT32_C(0xFFFFFFE0)}, {UINT32_C(0x00000000), PAD1, PAD2, UINT32_C(0xFFFFFFE0)}},
    {"shld-sign-bit-count-gives-zero", UINT16_C(0x403D), 1U, {UINT32_C(0xFFFFFFFF), PAD1, PAD2, UINT32_C(0x80000000)}, {UINT32_C(0x00000000), PAD1, PAD2, UINT32_C(0x80000000)}},
    /* SHLD with other register pairs: R1 into R2, R3 into R3, R1 into R0, R3 into R2 */
    {"shld-r1-into-r2", UINT16_C(0x421D), 0U, {UINT32_C(0x00000001), UINT32_C(0x00000004), UINT32_C(0x0000F00F), PAD3}, {UINT32_C(0x00000001), UINT32_C(0x00000004), UINT32_C(0x000F00F0), PAD3}},
    {"shld-same-register-right", UINT16_C(0x433D), 1U, {UINT32_C(0x00000001), PAD1, PAD2, UINT32_C(0xFFFFFFFC)}, {UINT32_C(0x00000001), PAD1, PAD2, UINT32_C(0x0FFFFFFF)}},
    {"shld-same-register-left", UINT16_C(0x433D), 0U, {UINT32_C(0x00000001), PAD1, PAD2, UINT32_C(0x00000004)}, {UINT32_C(0x00000001), PAD1, PAD2, UINT32_C(0x00000040)}},
    {"shld-r1-into-r0", UINT16_C(0x401D), 0U, {UINT32_C(0x000000FF), UINT32_C(0x00000008), PAD2, PAD3}, {UINT32_C(0x0000FF00), UINT32_C(0x00000008), PAD2, PAD3}},
    {"shld-r3-into-r2-right", UINT16_C(0x423D), 1U, {UINT32_C(0x00000000), PAD1, UINT32_C(0xFF000000), UINT32_C(0xFFFFFFF8)}, {UINT32_C(0x00000000), PAD1, UINT32_C(0x00FF0000), UINT32_C(0xFFFFFFF8)}},
};

static int run_value_row(db_machine *machine, const value_row *row) {
    uint16_t words[MARKER_COUNT + ARRAY_COUNT(suite_paced_value_words)];
    uint32_t expected[16];
    db_snapshot state;
    db_run_result result;
    const size_t total = build_program(words, suite_paced_value_words, ARRAY_COUNT(suite_paced_value_words));
    words[MARKER_COUNT + VALUE_SETTER_INDEX] = row->t_before != 0U ? TST_SET_T : TST_CLEAR_T;
    words[MARKER_COUNT + VALUE_LISTED_INDEX] = row->word;
    for (size_t i = 0U; i < 4U; ++i) patch_long(words, MARKER_COUNT + VALUE_POOL_INDEX + 2U * i, row->in[i]);
    CHECK(load_words(machine, words, total, SUITE_ENTRY));
    CHECK(db_run(machine, VALUE_BUDGET, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) return report_stop(&result);
    CHECK(result.retired == VALUE_BUDGET);
    CHECK(result.cumulative_retired == VALUE_BUDGET);
    CHECK(db_inspect(machine, &state) == DB_OK);
    marker_registers(expected);
    for (size_t i = 0U; i < 4U; ++i) expected[i] = row->out[i];
    if (compare_registers(&state, expected) != 0) return 1;
    CHECK(state.t == row->t_before);
    CHECK(state.pc == VALUE_END_PC);
    CHECK(state.pending_branch == 0U);
    return check_system_registers(machine, row->t_before);
}

/* High-register rows: R12 and R13 are the operands. */
typedef struct high_row {
    const char *name;
    uint16_t word;
    uint32_t r0, r1;
    uint32_t out12, out13;
} high_row;

static const high_row suite_paced_high_rows[] = {
    {"shld-r13-into-r12", UINT16_C(0x4CDD), UINT32_C(0x00000003), UINT32_C(0x00000004), UINT32_C(0x00000030), UINT32_C(0x00000004)},
    {"shld-r12-into-r13-right", UINT16_C(0x4DCD), UINT32_C(0xFFFFFFFF), UINT32_C(0x80000001), UINT32_C(0xFFFFFFFF), UINT32_C(0x40000000)},
};

static int run_high_row(db_machine *machine, const high_row *row) {
    uint16_t words[MARKER_COUNT + ARRAY_COUNT(suite_paced_high_words)];
    uint32_t expected[16];
    db_snapshot state;
    db_run_result result;
    const size_t total = build_program(words, suite_paced_high_words, ARRAY_COUNT(suite_paced_high_words));
    words[MARKER_COUNT + HIGH_LISTED_INDEX] = row->word;
    patch_long(words, MARKER_COUNT + HIGH_POOL_INDEX, row->r0);
    patch_long(words, MARKER_COUNT + HIGH_POOL_INDEX + 2U, row->r1);
    CHECK(load_words(machine, words, total, SUITE_ENTRY));
    CHECK(db_run(machine, HIGH_BUDGET, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) return report_stop(&result);
    CHECK(result.retired == HIGH_BUDGET);
    CHECK(db_inspect(machine, &state) == DB_OK);
    marker_registers(expected);
    expected[0] = row->r0;
    expected[1] = row->r1;
    expected[12] = row->out12;
    expected[13] = row->out13;
    if (compare_registers(&state, expected) != 0) return 1;
    CHECK(state.t == 0U);
    CHECK(state.pc == HIGH_END_PC);
    CHECK(state.pending_branch == 0U);
    return check_system_registers(machine, 0U);
}

static int group_literals(void) {
    db_machine *machine = NULL;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t i = 0U; i < ARRAY_COUNT(suite_paced_value_rows); ++i) {
        if (run_value_row(machine, &suite_paced_value_rows[i]) != 0) {
            db_destroy(machine);
            return 1;
        }
    }
    for (size_t i = 0U; i < ARRAY_COUNT(suite_paced_high_rows); ++i) {
        if (run_high_row(machine, &suite_paced_high_rows[i]) != 0) {
            db_destroy(machine);
            return 1;
        }
    }
    db_destroy(machine);
    return 0;
}

/* ---- group neighbours: words next to the listed encodings keep their behavior ---- */

typedef struct word_row {
    const char *name;
    uint16_t word;
} word_row;

/* Words that are not decoded: the logic family around AND #imm,R0 (Table 7.5 and the 0xC000 byte family),
 * single-bit flips of the fixed bits of both encodings, and the shift family around SHLD (Table 7.6). */
static const word_row suite_paced_refused_rows[] = {
    {"mova-pcrel-r0", UINT16_C(0xC70F)}, {"xor-imm-r0", UINT16_C(0xCA0F)}, {"or-imm-r0", UINT16_C(0xCB0F)},
    {"tst-b-gbr", UINT16_C(0xCC0F)}, {"and-b-gbr", UINT16_C(0xCD0F)}, {"xor-b-gbr", UINT16_C(0xCE0F)},
    {"or-b-gbr", UINT16_C(0xCF0F)}, {"and-reg", UINT16_C(0x2019)}, {"and-flip-bit-15", UINT16_C(0x490F)},
    {"and-flip-bit-11", UINT16_C(0xC10F)}, {"shad", UINT16_C(0x403C)}, {"mac-w", UINT16_C(0x403F)},
    {"mov-w-r0-indexed", UINT16_C(0x003D)}, {"xtrct", UINT16_C(0x203D)}, {"mov-l-disp-load", UINT16_C(0x503D)},
    {"mov-b-r0-gbr", UINT16_C(0xC03D)}, {"shld-flip-bit-2", UINT16_C(0x4039)}, {"shld-flip-bit-3", UINT16_C(0x4035)},
    {"shll", UINT16_C(0x4000)}, {"shlr", UINT16_C(0x4001)}, {"rotl", UINT16_C(0x4004)}, {"rotr", UINT16_C(0x4005)},
    {"shll2", UINT16_C(0x4008)}, {"shlr2", UINT16_C(0x4009)}, {"shll8", UINT16_C(0x4018)}, {"shlr8", UINT16_C(0x4019)},
    {"shal", UINT16_C(0x4020)}, {"shar", UINT16_C(0x4021)}, {"rotcl", UINT16_C(0x4024)}, {"rotcr", UINT16_C(0x4025)},
    {"shll16", UINT16_C(0x4028)}, {"shlr16", UINT16_C(0x4029)},
};

/* Words at the extremes of the listed encodings must execute: the decode boundary is inside the mask. */
static const word_row suite_paced_anchor_rows[] = {
    {"and-imm-min", UINT16_C(0xC900)}, {"and-imm-max", UINT16_C(0xC9FF)}, {"shld-r0-r0", UINT16_C(0x400D)},
    {"shld-r15-r15", UINT16_C(0x4FFD)}, {"shld-r15-into-r0", UINT16_C(0x40FD)}, {"shld-r0-into-r15", UINT16_C(0x4F0D)},
};

/* Decoded neighbours keep their results. Each program is run to its end and compared with literal results. */
typedef struct decoded_row {
    const char *name;
    uint16_t words[4];
    size_t count;
    uint32_t pc;
    unsigned reg;
    uint32_t value;
    unsigned t;
} decoded_row;

static const decoded_row suite_paced_decoded_rows[] = {
    /* tst #imm,r0 (core:tst-imm): R0 = 15 & 15 is not zero, so T clears; R0 = 16 & 15 is zero, so T sets. */
    {"tst-imm-clears-t", {UINT16_C(0xE00F), UINT16_C(0xC80F), 0U, 0U}, 2U, UINT32_C(0x8C010004), 0U, UINT32_C(0x0000000F), 0U},
    {"tst-imm-sets-t", {UINT16_C(0xE010), UINT16_C(0xC80F), 0U, 0U}, 2U, UINT32_C(0x8C010004), 0U, UINT32_C(0x00000010), 1U},
    /* mov #imm,r9 (core:mov-imm): one flip of bit 13 of AND #imm,R0 */
    {"mov-imm-r9", {UINT16_C(0xE90F), 0U, 0U, 0U}, 1U, UINT32_C(0x8C010002), 9U, UINT32_C(0x0000000F), 0U},
    /* extu.w r3,r0 (core:extu-w): one flip of bit 13 of SHLD */
    {"extu-w", {UINT16_C(0xE3FF), UINT16_C(0x603D), 0U, 0U}, 2U, UINT32_C(0x8C010004), 0U, UINT32_C(0x0000FFFF), 0U},
    /* bt (core:bt): one flip of bit 14 of AND #imm,R0; taken when T is set */
    {"bt-taken", {UINT16_C(0xC800), UINT16_C(0x890F), 0U, 0U}, 2U, UINT32_C(0x8C010024), 0U, UINT32_C(0x00000000), 1U},
    {"bt-not-taken", {UINT16_C(0xE001), UINT16_C(0xC801), UINT16_C(0x890F), 0U}, 3U, UINT32_C(0x8C010006), 0U, UINT32_C(0x00000001), 0U},
};

static int run_decoded_row(db_machine *machine, const decoded_row *row) {
    db_snapshot state;
    db_run_result result;
    CHECK(load_words(machine, row->words, row->count, SUITE_ENTRY));
    CHECK(db_run(machine, (uint32_t)row->count, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) return report_stop(&result);
    CHECK(result.retired == (uint32_t)row->count);
    CHECK(db_inspect(machine, &state) == DB_OK);
    CHECK(state.pc == row->pc);
    CHECK(state.gpr[row->reg] == row->value);
    CHECK(state.t == row->t);
    CHECK(state.pending_branch == 0U);
    return 0;
}

/* mov.l @(15,pc),r9 (core:mov-l-pcrel): one flip of bit 12 of AND #imm,R0; the pool word is at byte 0x40. */
static int run_pcrel_neighbour(db_machine *machine) {
    uint16_t words[34];
    db_snapshot state;
    db_run_result result;
    memset(words, 0, sizeof(words));
    words[0] = UINT16_C(0xD90F);
    words[32] = UINT16_C(0xCAFE);
    words[33] = UINT16_C(0xBABE);
    CHECK(load_words(machine, words, ARRAY_COUNT(words), SUITE_ENTRY));
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET);
    CHECK(result.retired == 1U);
    CHECK(db_inspect(machine, &state) == DB_OK);
    CHECK(state.gpr[9] == UINT32_C(0xBABECAFE));
    CHECK(state.pc == UINT32_C(0x8C010002));
    return 0;
}

static int run_anchor(db_machine *machine, const word_row *row) {
    const uint16_t words[2] = {row->word, UINT16_C(0x0009)};
    db_run_result result;
    db_snapshot state;
    CHECK(load_words(machine, words, 2U, SUITE_ENTRY));
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) return report_stop(&result);
    CHECK(result.retired == 1U);
    CHECK(db_inspect(machine, &state) == DB_OK);
    CHECK(state.pc == UINT32_C(0x8C010002));
    return 0;
}

static int group_neighbours(void) {
    db_machine *machine = NULL;
    int failed = 0;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t i = 0U; i < ARRAY_COUNT(suite_paced_anchor_rows) && failed == 0; ++i)
        failed = run_anchor(machine, &suite_paced_anchor_rows[i]);
    for (size_t i = 0U; i < ARRAY_COUNT(suite_paced_refused_rows) && failed == 0; ++i) {
        const uint16_t words[2] = {suite_paced_refused_rows[i].word, UINT16_C(0x0009)};
        failed = !load_words(machine, words, 2U, SUITE_ENTRY) ||
            stable_refusal(machine, suite_paced_refused_rows[i].word, SUITE_DIGEST_SIZE);
        if (failed != 0) (void)fprintf(stderr, "FAIL group=%s row=%s\n", current_group, suite_paced_refused_rows[i].name);
    }
    for (size_t i = 0U; i < ARRAY_COUNT(suite_paced_decoded_rows) && failed == 0; ++i) {
        failed = run_decoded_row(machine, &suite_paced_decoded_rows[i]);
        if (failed != 0) (void)fprintf(stderr, "FAIL group=%s row=%s\n", current_group, suite_paced_decoded_rows[i].name);
    }
    if (failed == 0) failed = run_pcrel_neighbour(machine);
    db_destroy(machine);
    return failed;
}

/* ---- group diagnostic: the diagnostic profile still refuses every listed word ---- */

static const word_row suite_paced_listed_rows[] = {
    {"and-imm-min", UINT16_C(0xC900)}, {"and-imm-low-nibble", UINT16_C(0xC90F)}, {"and-imm-max", UINT16_C(0xC9FF)},
    {"shld-r3-into-r0", UINT16_C(0x403D)}, {"shld-r0-r0", UINT16_C(0x400D)}, {"shld-r15-r15", UINT16_C(0x4FFD)},
};

static int group_diagnostic(void) {
    db_machine *machine = NULL;
    int failed = 0;
    CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t i = 0U; i < ARRAY_COUNT(suite_paced_listed_rows) && failed == 0; ++i) {
        const uint16_t words[2] = {suite_paced_listed_rows[i].word, UINT16_C(0x0009)};
        failed = !load_words(machine, words, 2U, SUITE_ENTRY) ||
            stable_refusal(machine, suite_paced_listed_rows[i].word, DB_RAM_SIZE);
        if (failed != 0) (void)fprintf(stderr, "FAIL group=%s row=%s\n", current_group, suite_paced_listed_rows[i].name);
    }
    db_destroy(machine);
    return failed;
}

/* ---- group slot: a listed word in a delay slot retires, a branch in the slot is refused ---- */

typedef struct slot_row {
    const char *name;
    uint16_t word;
    uint32_t r0;
} slot_row;

/* R0 = 85 and R3 = 5 before the BRA: AND #15 leaves 5, AND #0 leaves 0, SHLD R3,R0 gives 85 << 5. */
static const slot_row suite_paced_slot_rows[] = {
    {"and-imm-in-slot", UINT16_C(0xC90F), UINT32_C(0x00000005)},
    {"and-zero-in-slot", UINT16_C(0xC900), UINT32_C(0x00000000)},
    {"shld-in-slot", UINT16_C(0x403D), UINT32_C(0x00000AA0)},
};

static int run_slot_row(db_machine *machine, const slot_row *row) {
    uint16_t words[MARKER_COUNT + ARRAY_COUNT(suite_paced_slot_words)];
    uint32_t expected[16];
    db_snapshot state;
    db_run_result result;
    const size_t total = build_program(words, suite_paced_slot_words, ARRAY_COUNT(suite_paced_slot_words));
    words[MARKER_COUNT + SLOT_LISTED_INDEX] = row->word;
    CHECK(load_words(machine, words, total, SUITE_ENTRY));
    CHECK(db_run(machine, SLOT_BUDGET, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) return report_stop(&result);
    CHECK(result.retired == SLOT_BUDGET);
    CHECK(db_inspect(machine, &state) == DB_OK);
    marker_registers(expected);
    expected[0] = row->r0;
    expected[3] = 5U;
    if (compare_registers(&state, expected) != 0) return 1;
    CHECK(state.t == 0U);
    CHECK(state.pc == SLOT_END_PC);
    CHECK(state.pending_branch == 0U);
    return check_system_registers(machine, 0U);
}

/* Control: a branch in the same slot is the illegal-slot stop with the BRA still pending. */
static int run_slot_control(db_machine *machine) {
    uint16_t words[MARKER_COUNT + ARRAY_COUNT(suite_paced_slot_words)];
    db_snapshot state;
    db_run_result result;
    const size_t total = build_program(words, suite_paced_slot_words, ARRAY_COUNT(suite_paced_slot_words));
    words[MARKER_COUNT + SLOT_LISTED_INDEX] = UINT16_C(0xA000); /* core:bra | bra .+4 */
    CHECK(load_words(machine, words, total, SUITE_ENTRY));
    CHECK(db_run(machine, SLOT_BUDGET, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_ILLEGAL_SLOT);
    CHECK(result.retired == SLOT_ILLEGAL_RETIRED);
    CHECK(result.pc == SLOT_ILLEGAL_PC);
    CHECK(result.opcode == UINT16_C(0xA000));
    CHECK(db_inspect(machine, &state) == DB_OK);
    CHECK(state.pending_branch == 1U);
    return 0;
}

static int group_slot(void) {
    db_machine *machine = NULL;
    int failed = 0;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    for (size_t i = 0U; i < ARRAY_COUNT(suite_paced_slot_rows) && failed == 0; ++i) {
        failed = run_slot_row(machine, &suite_paced_slot_rows[i]);
        if (failed != 0) (void)fprintf(stderr, "FAIL group=%s row=%s\n", current_group, suite_paced_slot_rows[i].name);
    }
    if (failed == 0) failed = run_slot_control(machine);
    db_destroy(machine);
    return failed;
}

static const struct {
    const char *name;
    int (*run)(void);
} groups[] = {
    {"literals", group_literals}, {"neighbours", group_neighbours}, {"diagnostic", group_diagnostic},
    {"slot", group_slot},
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
    for (size_t i = 0U; i < ARRAY_COUNT(groups); ++i) {
        if (only != NULL && strcmp(only, groups[i].name) != 0) continue;
        current_group = groups[i].name;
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
        (void)puts("PASS: paced_state the listed scene decodes, their neighbours, the diagnostic refusals and the delay-slot rules hold through the public API");
    return 0;
}
