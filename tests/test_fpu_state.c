/* Single-precision float state suite: reset values, FPSCR writes and refusals, FMOV.S load and store,
 * and FADD, observed through the public run and read-memory calls plus the private machine fields.
 * It includes the private header and links the shipped library, like the vector harness.
 *
 * Every expected value is a literal written before the Core code existed. Each came from a hand
 * derivation in the comment beside it, from the SH7750 Hardware Manual (R01UH0456EJ0702 Rev. 7.02)
 * encodings, or from the independent exact-rational reference tools/float_model.py (checked by
 * tests/test_float_model.py); none was read back from the Core.
 *
 * Words (instruction forms, field roles as pinned in the float pins fixture): bits 11..8 are the
 * destination or address register field n and bits 7..4 the source field m.
 *   LDS R1,FPSCR  0x416A     FMOV.S @R2,FR0  0xF028     FMOV.S @R3,FR1  0xF138
 *   FADD FR1,FR0  0xF010     FMOV.S FR0,@R4  0xF40A     FADD FR0,FR1    0xF100 (swapped control)
 * FADD FRm,FRn computes FRn = FRn + FRm, so 0xF010 writes FR0 and the control word 0xF100 writes FR1. */
#include "db_internal.h"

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

#define ENTRY UINT32_C(0x8C010000)
#define RESULT_ADDRESS (ENTRY + UINT32_C(0x200))
#define POOL_BYTE 20U
#define TRACER_BUDGET 9U

#define WORD_LDS_FPSCR_R1 UINT16_C(0x416A)
#define WORD_LOAD_FR0 UINT16_C(0xF028)
#define WORD_LOAD_FR1 UINT16_C(0xF138)
#define WORD_FADD_FR1_FR0 UINT16_C(0xF010)
#define WORD_STORE_FR0 UINT16_C(0xF40A)
#define WORD_FADD_FR0_FR1 UINT16_C(0xF100)
#define WORD_NOP UINT16_C(0x0009)

/* FPSCR layout (manual section 6.2.3): FR bit 21, SZ 20, PR 19, DN 18, cause 17..12, enable 11..7,
 * flag 6..2, RM 1..0. Reset H'00040001: DN set, round toward zero. */
#define FPSCR_RESET UINT32_C(0x00040001)
#define FPSCR_RN UINT32_C(0x00040000)
#define FPSCR_RZ UINT32_C(0x00040001)

static const char *const profiles[2] = {DB_SCENE_PROFILE_ID, DB_PROGRAM_PROFILE_ID};

static void put_word(uint8_t *image, size_t index, uint16_t word) {
    image[index * 2U] = (uint8_t)(word & UINT16_C(0xFF));
    image[index * 2U + 1U] = (uint8_t)(word >> 8U);
}

static void put_long(uint8_t *image, size_t offset, uint32_t value) {
    for (unsigned i = 0U; i < 4U; ++i) image[offset + i] = (uint8_t)(value >> (8U * i));
}

/* MOV.L @(disp,PC),Rn at the given instruction index reading the long at the given image byte. */
static uint16_t pc_load(unsigned reg, unsigned instruction, unsigned pool_byte) {
    const unsigned disp = (pool_byte - ((instruction * 2U) & ~3U) - 4U) / 4U;
    return (uint16_t)(UINT16_C(0xD000) | (reg << 8U) | disp);
}

typedef struct tracer_run {
    db_machine *machine;
    db_run_result result;
    uint32_t stored;
} tracer_run;

typedef struct tracer_case {
    uint32_t fpscr, a, b;
    uint16_t add_word;
    uint32_t a_skew, result_skew; /* added to the operand A and the result addresses (misalignment cases) */
} tracer_case;

/* Hand-assembled image: R1 = FPSCR value, R2 = operand A address, R3 = operand B address, R4 = result
 * address, then LDS, load, load, FADD, store, and a pool holding the values and the two operands. */
static int run_tracer(const char *profile, const tracer_case *c, tracer_run *out) {
    uint8_t image[64] = {0};
    out->machine = NULL;
    if (db_create(profile, &out->machine) != DB_OK) return 1;
    put_word(image, 0U, pc_load(1U, 0U, POOL_BYTE));
    put_word(image, 1U, pc_load(2U, 1U, POOL_BYTE + 4U));
    put_word(image, 2U, pc_load(3U, 2U, POOL_BYTE + 8U));
    put_word(image, 3U, pc_load(4U, 3U, POOL_BYTE + 12U));
    put_word(image, 4U, WORD_LDS_FPSCR_R1);
    put_word(image, 5U, WORD_LOAD_FR0);
    put_word(image, 6U, WORD_LOAD_FR1);
    put_word(image, 7U, c->add_word);
    put_word(image, 8U, WORD_STORE_FR0);
    put_word(image, 9U, WORD_NOP);
    put_long(image, POOL_BYTE, c->fpscr);
    put_long(image, POOL_BYTE + 4U, ENTRY + POOL_BYTE + 16U + c->a_skew);
    put_long(image, POOL_BYTE + 8U, ENTRY + POOL_BYTE + 20U);
    put_long(image, POOL_BYTE + 12U, RESULT_ADDRESS + c->result_skew);
    put_long(image, POOL_BYTE + 16U, c->a);
    put_long(image, POOL_BYTE + 20U, c->b);
    if (db_load(out->machine, image, POOL_BYTE + 24U, ENTRY, ENTRY) != DB_OK) return 1;
    if (db_run(out->machine, TRACER_BUDGET, &out->result) != DB_OK) return 1;
    uint8_t bytes[4] = {0};
    if (db_read_memory(out->machine, RESULT_ADDRESS, bytes, 4U) != DB_OK) return 1;
    out->stored = (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) | ((uint32_t)bytes[2] << 16U) |
        ((uint32_t)bytes[3] << 24U);
    return 0;
}

static int fresh_float_state(const db_machine *machine) {
    static const uint32_t zero[32] = {0U};
    return memcmp(machine->fr, zero, sizeof(zero)) == 0 && machine->fpscr == FPSCR_RESET && machine->fpul == 0U;
}

/* One arithmetic word on two operands (FR0 = a, FR1 = b, the word names FR1 as source and FR0 as destination) in
 * both profiles: the program ends on budget and the stored word is expected. */
static int check_op(const char *name, uint16_t word, uint32_t fpscr, uint32_t a, uint32_t b, uint32_t expected) {
    for (unsigned p = 0U; p < 2U; ++p) {
        tracer_run run;
        const tracer_case c = {fpscr, a, b, word, 0U, 0U};
        if (run_tracer(profiles[p], &c, &run) != 0 || run.result.stop != DB_STOP_BUDGET ||
            run.result.retired != TRACER_BUDGET || run.stored != expected) {
            (void)fprintf(stderr, "%s (%s): stop=%d retired=%u stored=%08X expected=%08X\n", name, profiles[p],
                          (int)run.result.stop, (unsigned)run.result.retired, (unsigned)run.stored, (unsigned)expected);
            return 1;
        }
        db_destroy(run.machine);
    }
    return 0;
}

static int check_sum(const char *name, uint32_t fpscr, uint32_t a, uint32_t b, uint32_t expected) {
    return check_op(name, WORD_FADD_FR1_FR0, fpscr, a, b, expected);
}

/* Case 2: rounding mode through the public path. 1.0 plus 0x33C00000 (1.5 * 2^-24, which is 0.75 of the
 * spacing 2^-23 above 1.0): round to nearest goes up to 0x3F800001, round toward zero stays at 0x3F800000. */
static int test_rounding_modes(void) {
    CHECK(check_sum("rn", FPSCR_RN, UINT32_C(0x3F800000), UINT32_C(0x33C00000), UINT32_C(0x3F800001)) == 0);
    CHECK(check_sum("rz", FPSCR_RZ, UINT32_C(0x3F800000), UINT32_C(0x33C00000), UINT32_C(0x3F800000)) == 0);
    return 0;
}

/* Case 3: the destination field. 1.0 + 2.0 = 3.0 = 0x40400000. FADD FR1,FR0 (0xF010) writes FR0 and leaves
 * FR1 at 2.0 (0x40000000); the swapped word 0xF100 (FADD FR0,FR1) writes FR1 and leaves FR0 at 1.0. A
 * round-toward-zero check alone would not tell them apart, so this case is the one that does. */
static int test_destination_field(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        tracer_run run;
        tracer_case c = {FPSCR_RZ, UINT32_C(0x3F800000), UINT32_C(0x40000000), WORD_FADD_FR1_FR0, 0U, 0U};
        CHECK(run_tracer(profiles[p], &c, &run) == 0 && run.result.stop == DB_STOP_BUDGET);
        CHECK(run.stored == UINT32_C(0x40400000));
        CHECK(run.machine->fr[0] == UINT32_C(0x40400000) && run.machine->fr[1] == UINT32_C(0x40000000));
        db_destroy(run.machine);
        c.add_word = WORD_FADD_FR0_FR1;
        CHECK(run_tracer(profiles[p], &c, &run) == 0 && run.result.stop == DB_STOP_BUDGET);
        CHECK(run.machine->fr[0] == UINT32_C(0x3F800000) && run.machine->fr[1] == UINT32_C(0x40400000));
        CHECK(run.stored == UINT32_C(0x3F800000)); /* the store reads FR0, which this word left alone */
        db_destroy(run.machine);
    }
    return 0;
}

/* FPSCR.FR = 1 (bit 21, value 0x00240001) makes physical bank 1 the register view: FR0..FR15 are
 * physical entries 16..31 and bank 0 is untouched. 1.0 + 2.0 lands in entry 16. */
static int test_register_view(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        tracer_run run;
        const tracer_case c = {UINT32_C(0x00240001), UINT32_C(0x3F800000), UINT32_C(0x40000000),
                               WORD_FADD_FR1_FR0, 0U, 0U};
        CHECK(run_tracer(profiles[p], &c, &run) == 0 && run.result.stop == DB_STOP_BUDGET);
        CHECK(run.stored == UINT32_C(0x40400000));
        CHECK(run.machine->fr[16] == UINT32_C(0x40400000) && run.machine->fr[17] == UINT32_C(0x40000000));
        for (unsigned i = 0U; i < 16U; ++i) CHECK(run.machine->fr[i] == 0U);
        CHECK(run.machine->fpscr == UINT32_C(0x00240001));
        db_destroy(run.machine);
    }
    return 0;
}

/* Memory faults of the FMOV.S forms: a misaligned address stops with the load or store fault and commits
 * nothing for that instruction. The load of operand A is the sixth instruction, the store the ninth. */
static int test_access_faults(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        tracer_run run;
        tracer_case c = {FPSCR_RZ, UINT32_C(0x3F800000), UINT32_C(0x40000000), WORD_FADD_FR1_FR0, 2U, 0U};
        CHECK(run_tracer(profiles[p], &c, &run) == 0);
        CHECK(run.result.stop == DB_STOP_LOAD_FAULT && run.result.retired == 5U);
        CHECK(run.machine->fr[0] == 0U && run.stored == 0U);
        db_destroy(run.machine);
        c.a_skew = 0U;
        c.result_skew = 2U;
        CHECK(run_tracer(profiles[p], &c, &run) == 0);
        CHECK(run.result.stop == DB_STOP_STORE_FAULT && run.result.retired == 8U);
        CHECK(run.machine->fr[0] == UINT32_C(0x40400000) && run.stored == 0U);
        db_destroy(run.machine);
    }
    return 0;
}

/* Case 1: reset state. Float registers and FPUL are zero and FPSCR is 0x00040001 after create, load and
 * reset; a run that changes them is undone by reset and by a fresh load. */
static int test_reset_state(void) {
    const char *const all[3] = {DB_PROFILE_ID, DB_SCENE_PROFILE_ID, DB_PROGRAM_PROFILE_ID};
    for (unsigned p = 0U; p < 3U; ++p) {
        db_machine *machine = NULL;
        const uint8_t nop[2] = {UINT8_C(0x09), UINT8_C(0x00)};
        CHECK(db_create(all[p], &machine) == DB_OK && fresh_float_state(machine));
        CHECK(db_load(machine, nop, 2U, ENTRY, ENTRY) == DB_OK && fresh_float_state(machine));
        for (unsigned i = 0U; i < 32U; ++i) machine->fr[i] = UINT32_C(0xA5A5A5A5) + i;
        machine->fpscr = UINT32_C(0x003FFFFF);
        machine->fpul = UINT32_C(0xC3C3C3C3);
        CHECK(!fresh_float_state(machine));
        CHECK(db_reset(machine) == DB_OK && fresh_float_state(machine));
        machine->fr[7] = 1U;
        machine->fpscr = 0U;
        machine->fpul = 1U;
        CHECK(db_load(machine, nop, 2U, ENTRY, ENTRY) == DB_OK && fresh_float_state(machine));
        db_destroy(machine);
    }
    for (unsigned p = 0U; p < 2U; ++p) {
        tracer_run run;
        const tracer_case c = {FPSCR_RN, UINT32_C(0x3F800000), UINT32_C(0x40000000), WORD_FADD_FR1_FR0, 0U, 0U};
        CHECK(run_tracer(profiles[p], &c, &run) == 0 && !fresh_float_state(run.machine));
        CHECK(run.machine->fpscr == FPSCR_RN && run.machine->fr[1] == UINT32_C(0x40000000));
        CHECK(db_reset(run.machine) == DB_OK && fresh_float_state(run.machine));
        db_destroy(run.machine);
    }
    return 0;
}

/* Case 4: FPSCR writes. A two-instruction image loads the value into R1 and runs LDS R1,FPSCR. */
static int run_fpscr(const char *profile, uint32_t value, db_machine **machine) {
    uint8_t image[16] = {0};
    if (db_create(profile, machine) != DB_OK) return 1;
    put_word(image, 0U, pc_load(1U, 0U, 8U));
    put_word(image, 1U, WORD_LDS_FPSCR_R1);
    put_long(image, 8U, value);
    if (db_load(*machine, image, 12U, ENTRY, ENTRY) != DB_OK) return 1;
    db_run_result first;
    return db_run(*machine, 1U, &first) == DB_OK && first.retired == 1U ? 0 : 1;
}

static uint8_t saved_machine[sizeof(db_machine)];

static int test_fpscr_writes(void) {
    /* Accepted: the value is masked with 0x003FFFFF and the cause (17..12) and flag (6..2) bits are kept.
     * 0xFFC40001 & 0x003FFFFF = 0x00040001; 0x0004103D is DN, cause bit 12, flag bits 5..2 and RM 1;
     * 0x00140001 is SZ with PR clear; 0x00240001 is FR. */
    static const uint32_t accepted[][2] = {
        {UINT32_C(0xFFC40001), UINT32_C(0x00040001)}, {UINT32_C(0x0004103D), UINT32_C(0x0004103D)},
        {UINT32_C(0x00040000), UINT32_C(0x00040000)}, {UINT32_C(0x00140001), UINT32_C(0x00140001)},
        {UINT32_C(0x00240001), UINT32_C(0x00240001)}
    };
    /* Refused: PR set, SZ with PR, RM 2, RM 3, DN clear, and each of the five enable bits (11..7). */
    static const uint32_t refused[] = {
        UINT32_C(0x000C0001), UINT32_C(0x001C0001), UINT32_C(0x00040002), UINT32_C(0x00040003),
        UINT32_C(0x00000001), UINT32_C(0x00040081), UINT32_C(0x00040101), UINT32_C(0x00040201),
        UINT32_C(0x00040401), UINT32_C(0x00040801)
    };
    for (unsigned p = 0U; p < 2U; ++p) {
        for (size_t i = 0U; i < sizeof(accepted) / sizeof(accepted[0]); ++i) {
            db_machine *machine = NULL;
            CHECK(run_fpscr(profiles[p], accepted[i][0], &machine) == 0);
            db_run_result result;
            CHECK(db_run(machine, 1U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 1U);
            CHECK(machine->fpscr == accepted[i][1]);
            db_destroy(machine);
        }
        for (size_t i = 0U; i < sizeof(refused) / sizeof(refused[0]); ++i) {
            db_machine *machine = NULL;
            CHECK(run_fpscr(profiles[p], refused[i], &machine) == 0);
            memcpy(saved_machine, machine, sizeof(*machine));
            for (unsigned repeat = 0U; repeat < 2U; ++repeat) {
                db_run_result result;
                CHECK(db_run(machine, 1U, &result) == DB_OK);
                if (result.stop != DB_STOP_UNSUPPORTED_OPCODE || result.retired != 0U) {
                    (void)fprintf(stderr, "refused %08X (%s): stop=%d retired=%u\n", (unsigned)refused[i], profiles[p],
                                  (int)result.stop, (unsigned)result.retired);
                    return 1;
                }
                CHECK(machine->fpscr == FPSCR_RESET);
                CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
            }
            db_destroy(machine);
        }
    }
    return 0;
}

/* Case 5: the diagnostic profile refuses each of the five float words (the four row forms plus the
 * pinned control form) with nothing retired and nothing changed. */
static int test_diagnostic_refuses(void) {
    static const uint16_t words[] = {WORD_LDS_FPSCR_R1, WORD_LOAD_FR0, WORD_LOAD_FR1, WORD_FADD_FR1_FR0,
                                     WORD_STORE_FR0, WORD_FADD_FR0_FR1};
    for (size_t i = 0U; i < sizeof(words) / sizeof(words[0]); ++i) {
        db_machine *machine = NULL;
        uint8_t image[2];
        put_word(image, 0U, words[i]);
        CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK);
        CHECK(db_load(machine, image, 2U, DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
        memcpy(saved_machine, machine, sizeof(*machine));
        db_run_result result;
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        db_destroy(machine);
    }
    return 0;
}

/* FADD special values. Each row is (a, b, result under round to nearest, result under round toward zero), and
 * each was derived by hand (comment) and agrees with tools/float_model.py add(). Both orders of operands are run.
 * The SH-4 encoding with DN set is modelled: a denormal operand acts as a zero of its own sign, a denormal
 * result becomes a zero of its own sign, and a NaN operand or an invalid operation gives 0x7FBFFFFF. A NaN is
 * signalling when fraction bit 22 is set (0x7FC00000) and quiet otherwise (0x7FA00000); both give the same word. */
typedef struct add_case {
    const char *name;
    uint32_t a, b, nearest, toward_zero;
} add_case;

static const add_case add_cases[] = {
    /* max finite doubled is 2^129 - 2^105, at or above 2^128: infinity when rounding to nearest, max finite toward zero */
    {"overflow-positive", UINT32_C(0x7F7FFFFF), UINT32_C(0x7F7FFFFF), UINT32_C(0x7F800000), UINT32_C(0x7F7FFFFF)},
    {"overflow-negative", UINT32_C(0xFF7FFFFF), UINT32_C(0xFF7FFFFF), UINT32_C(0xFF800000), UINT32_C(0xFF7FFFFF)},
    /* signed zeros: opposite zeros and an exact cancellation give +0, two negative zeros give -0 */
    {"zero-plus-minus", UINT32_C(0x00000000), UINT32_C(0x80000000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"zero-minus-minus", UINT32_C(0x80000000), UINT32_C(0x80000000), UINT32_C(0x80000000), UINT32_C(0x80000000)},
    {"zero-plus-plus", UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"x-minus-x", UINT32_C(0x3F800000), UINT32_C(0xBF800000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"zero-plus-one", UINT32_C(0x80000000), UINT32_C(0x3F800000), UINT32_C(0x3F800000), UINT32_C(0x3F800000)},
    /* a denormal operand is a same-signed zero: 0x00400000 is 2^-127 */
    {"denormal-input", UINT32_C(0x00400000), UINT32_C(0x3F800000), UINT32_C(0x3F800000), UINT32_C(0x3F800000)},
    {"denormal-and-negative-zero", UINT32_C(0x80400000), UINT32_C(0x80000000), UINT32_C(0x80000000), UINT32_C(0x80000000)},
    /* 0x00800001 minus the minimum normal 0x00800000 is exactly 2^-149, far below the minimum normal 2^-126 */
    {"denormal-result-positive", UINT32_C(0x00800001), UINT32_C(0x80800000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"denormal-result-negative", UINT32_C(0x80800001), UINT32_C(0x00800000), UINT32_C(0x80000000), UINT32_C(0x80000000)},
    /* invalid operations, NaN operands and infinities */
    {"inf-minus-inf", UINT32_C(0x7F800000), UINT32_C(0xFF800000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"nan-signalling", UINT32_C(0x7FC00000), UINT32_C(0x3F800000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"nan-quiet", UINT32_C(0x7FA00000), UINT32_C(0x3F800000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"nan-both", UINT32_C(0x7FA00000), UINT32_C(0x7FC00000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"inf-plus-inf", UINT32_C(0x7F800000), UINT32_C(0x7F800000), UINT32_C(0x7F800000), UINT32_C(0x7F800000)},
    {"inf-plus-finite", UINT32_C(0x7F800000), UINT32_C(0x3F800000), UINT32_C(0x7F800000), UINT32_C(0x7F800000)},
    {"finite-minus-inf", UINT32_C(0x3F800000), UINT32_C(0xFF800000), UINT32_C(0xFF800000), UINT32_C(0xFF800000)},
    /* rounding: 1.0 + 2^-24 is a tie to even (down to 1.0); 0x3F800001 + 2^-24 is a tie to even (up to 0x3F800002);
     * toward zero truncates; -1.0 plus -1.5*2^-24 is 0.75 spacing above in magnitude */
    {"tie-to-even-down", UINT32_C(0x3F800000), UINT32_C(0x33800000), UINT32_C(0x3F800000), UINT32_C(0x3F800000)},
    {"tie-to-even-up", UINT32_C(0x3F800001), UINT32_C(0x33800000), UINT32_C(0x3F800002), UINT32_C(0x3F800001)},
    {"negative-rounding", UINT32_C(0xBF800000), UINT32_C(0xB3C00000), UINT32_C(0xBF800001), UINT32_C(0xBF800000)},
    /* exact: 3.0 - 2.0 = 1.0, and 0x3F800001 - 1.0 = 2^-23 = 0x34000000 */
    {"subtraction-exact", UINT32_C(0x40400000), UINT32_C(0xC0000000), UINT32_C(0x3F800000), UINT32_C(0x3F800000)},
    {"cancellation-exact", UINT32_C(0x3F800001), UINT32_C(0xBF800000), UINT32_C(0x34000000), UINT32_C(0x34000000)}
};

/* The edge where the flush orders differ (an exact value just below the minimum normal that rounds up to it) follows the
 * grid rule (round on the denormal grid, then flush a result that is still denormal); the multiply pair in mul_cases and
 * the flush-grid group of the literals suite pin it. A sum is exact on the grid, so no sum reaches the edge. */
static int test_special_values(void) {
    for (size_t i = 0U; i < sizeof(add_cases) / sizeof(add_cases[0]); ++i) {
        const add_case *c = &add_cases[i];
        CHECK(check_sum(c->name, FPSCR_RN, c->a, c->b, c->nearest) == 0);
        CHECK(check_sum(c->name, FPSCR_RZ, c->a, c->b, c->toward_zero) == 0);
        CHECK(check_sum(c->name, FPSCR_RN, c->b, c->a, c->nearest) == 0);
        CHECK(check_sum(c->name, FPSCR_RZ, c->b, c->a, c->toward_zero) == 0);
    }
    return 0;
}

/* ---- FMOV family, register banks and register pairs -------------------------------------------------
 * Every word is assembled by one helper: the match bits OR n shifted left 8 OR m shifted left 4 (n is bits 11..8,
 * m is bits 7..4). The first case checks the helper against words worked out by hand, so a field mistake cannot
 * hide inside a test. Physical register banks (manual section 6.3.1): FRn is physical n with FPSCR.FR clear and
 * physical n + 16 with it set; XFn (the XD pairs with SZ set) is the other bank. With SZ set the same words move
 * pairs: an even field names DRn, an odd field names the XD pair of the even field below it (manual FMOV pages,
 * section 6.3.2 for SZ). The even register of a pair holds the word at the lower address (the corpus census, 6000
 * of 6000 pair-move records). The manual text on pair alignment was not re-read for these cases: a pair access is
 * aligned only at a multiple of 8 and a single access only at a multiple of 4 by the exclusion rule recorded with
 * the census, because the corpus performs unaligned accesses and so cannot decide the rule. */
#define MV_REG UINT16_C(0xF00C)
#define MV_LOAD UINT16_C(0xF008)
#define MV_POST UINT16_C(0xF009)
#define MV_STORE UINT16_C(0xF00A)
#define MV_PRE UINT16_C(0xF00B)
#define MV_LIDX UINT16_C(0xF006)
#define MV_SIDX UINT16_C(0xF007)
#define MV_FRCHG UINT16_C(0xFBFD)
#define MV_FSCHG UINT16_C(0xF3FD)
#define FPSCR_FR0 UINT32_C(0x00040001)
#define FPSCR_FR1 UINT32_C(0x00240001)
#define FPSCR_SZ0 UINT32_C(0x00140001)
#define FPSCR_SZ1 UINT32_C(0x00340001)
#define POOL (ENTRY + UINT32_C(0x100))
#define SCRATCH (ENTRY + UINT32_C(0x180))
#define SCRATCH_WORDS 16U

static uint16_t mv_word(unsigned match, unsigned n, unsigned m) {
    return (uint16_t)(match | (n << 8U) | (m << 4U));
}

/* Pool words: 1.0, 2.0, 3.0, 4.0, -5.0, -6.0, 7.0, 8.0 then eight more, so every pair has distinct halves. */
static uint32_t pool_word(unsigned k) {
    static const uint32_t words[16] = {
        UINT32_C(0x3F800000), UINT32_C(0x40000000), UINT32_C(0x40400000), UINT32_C(0x40800000),
        UINT32_C(0xC0A00000), UINT32_C(0xC0C00000), UINT32_C(0x40E00000), UINT32_C(0x41000000),
        UINT32_C(0x41100000), UINT32_C(0x41200000), UINT32_C(0x41300000), UINT32_C(0x41400000),
        UINT32_C(0x41500000), UINT32_C(0x41600000), UINT32_C(0x41700000), UINT32_C(0x41800000)};
    return words[k];
}

/* A machine holding the given words at the entry point and the pool at POOL, FPSCR set, scratch all zero except
 * its first word, which holds the seed. */
static db_machine *mv_make_seeded(const char *profile, const uint16_t *words, unsigned count, uint32_t fpscr,
                                  uint32_t seed) {
    uint8_t image[0x200] = {0};
    db_machine *machine = NULL;
    for (unsigned i = 0U; i < count; ++i) put_word(image, i, words[i]);
    put_long(image, 0x180U, seed);
    for (unsigned k = 0U; k < 16U; ++k) put_long(image, 0x100U + 4U * k, pool_word(k));
    if (db_create(profile, &machine) != DB_OK) return NULL;
    if (db_load(machine, image, sizeof(image), ENTRY, ENTRY) != DB_OK) {
        db_destroy(machine);
        return NULL;
    }
    machine->fpscr = fpscr;
    return machine;
}

static db_machine *mv_make(const char *profile, const uint16_t *words, unsigned count, uint32_t fpscr) {
    return mv_make_seeded(profile, words, count, fpscr, 0U);
}

static uint32_t mv_read(const db_machine *machine, uint32_t address) {
    uint8_t bytes[4] = {0};
    if (db_read_memory(machine, address, bytes, 4U) != DB_OK) return UINT32_C(0xDEADBEEF);
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) | ((uint32_t)bytes[2] << 16U) | ((uint32_t)bytes[3] << 24U);
}

static int scratch_clear(const db_machine *machine) {
    for (unsigned k = 0U; k < SCRATCH_WORDS; ++k)
        if (mv_read(machine, SCRATCH + 4U * k) != 0U) return 0;
    return 1;
}

/* Run count instructions and require that all retired. */
static int mv_ok(db_machine *machine, unsigned count) {
    db_run_result result;
    return db_run(machine, count, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == count;
}

/* Run one instruction that must stop with the given fault at the given address, retiring nothing. */
static int mv_fault(db_machine *machine, db_stop stop, uint32_t address) {
    db_run_result result;
    if (db_run(machine, 1U, &result) != DB_OK || result.stop != stop || result.retired != 0U ||
        result.fault_address != address) {
        (void)fprintf(stderr, "fault: stop=%d retired=%u address=%08X expected stop=%d address=%08X\n",
                      (int)result.stop, (unsigned)result.retired, (unsigned)result.fault_address, (int)stop,
                      (unsigned)address);
        return 0;
    }
    return 1;
}

/* Case: the helper against hand-derived words. FMOV.S @R2+,FR5 is F009 + (5 << 8) + (2 << 4) = F529;
 * FMOV.S FR5,@-R2 is F00B + (2 << 8) + (5 << 4) = F25B; FMOV.S @(R0,R2),FR5 is F006 + 0x520 = F526;
 * FMOV.S FR5,@(R0,R2) is F007 + 0x250 = F257; FMOV FR5,FR3 is F00C + 0x350 = F35C; FMOV DR4,DR2 is F00C + 0x240 = F24C;
 * FMOV DR4,XD2 (destination field 3 is odd) is F00C + 0x340 = F34C; FMOV XD4,DR2 (source field 5 is odd) is
 * F00C + 0x250 = F25C. FRCHG and FSCHG have no fields. */
static int test_move_words(void) {
    CHECK(mv_word(MV_POST, 5U, 2U) == UINT16_C(0xF529));
    CHECK(mv_word(MV_PRE, 2U, 5U) == UINT16_C(0xF25B));
    CHECK(mv_word(MV_LIDX, 5U, 2U) == UINT16_C(0xF526));
    CHECK(mv_word(MV_SIDX, 2U, 5U) == UINT16_C(0xF257));
    CHECK(mv_word(MV_REG, 3U, 5U) == UINT16_C(0xF35C));
    CHECK(mv_word(MV_REG, 2U, 4U) == UINT16_C(0xF24C));
    CHECK(mv_word(MV_REG, 3U, 4U) == UINT16_C(0xF34C));
    CHECK(mv_word(MV_REG, 2U, 5U) == UINT16_C(0xF25C));
    CHECK(MV_FRCHG == UINT16_C(0xFBFD) && MV_FSCHG == UINT16_C(0xF3FD));
    return 0;
}

/* Case: FMOV FRm,FRn copies one register in the front bank for FR clear and set; the other bank is untouched. */
static int test_move_register(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        for (unsigned fr = 0U; fr < 2U; ++fr) {
            const unsigned front = fr * 16U, back = 16U - front;
            const uint16_t words[1] = {mv_word(MV_REG, 5U, 3U)};
            db_machine *machine = mv_make(profiles[p], words, 1U, fr != 0U ? FPSCR_FR1 : FPSCR_FR0);
            CHECK(machine != NULL);
            machine->fr[front + 3U] = UINT32_C(0xAAAA0003);
            machine->fr[back + 3U] = UINT32_C(0x11110003);
            CHECK(mv_ok(machine, 1U));
            CHECK(machine->fr[front + 5U] == UINT32_C(0xAAAA0003) && machine->fr[front + 3U] == UINT32_C(0xAAAA0003));
            CHECK(machine->fr[back + 3U] == UINT32_C(0x11110003) && machine->fr[back + 5U] == 0U);
            CHECK(machine->fpscr == (fr != 0U ? FPSCR_FR1 : FPSCR_FR0));
            db_destroy(machine);
        }
    }
    return 0;
}

/* Case: FRCHG moves no data. Under FR=1 a copy lands in physical 21; after FRCHG the front bank is physical 0..15,
 * so physical 21 is untouched by a later move and a move from physical 5 writes physical 6. */
static int test_bank_switch(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        const uint16_t words[3] = {mv_word(MV_REG, 5U, 3U), MV_FRCHG, mv_word(MV_REG, 6U, 5U)};
        db_machine *machine = mv_make(profiles[p], words, 3U, FPSCR_FR1);
        CHECK(machine != NULL);
        machine->fr[19] = UINT32_C(0x0000A019);
        machine->fr[5] = UINT32_C(0x0000B005);
        CHECK(mv_ok(machine, 1U));
        CHECK(machine->fr[21] == UINT32_C(0x0000A019) && machine->fr[19] == UINT32_C(0x0000A019));
        CHECK(mv_ok(machine, 1U));
        CHECK(machine->fpscr == FPSCR_FR0 && machine->fr[21] == UINT32_C(0x0000A019) && machine->fr[5] == UINT32_C(0x0000B005));
        CHECK(mv_ok(machine, 1U));
        CHECK(machine->fr[6] == UINT32_C(0x0000B005) && machine->fr[22] == 0U && machine->fr[21] == UINT32_C(0x0000A019));
        db_destroy(machine);
    }
    return 0;
}

/* Case: FRCHG flips bit 21 and FSCHG bit 20 of FPSCR and nothing else. 0x0004103D is DN, cause bit 12, flag bits 5..2
 * and RM 1; once each it becomes 0x0024103D and 0x0014103D, twice each it returns, and no register moves. */
static int test_toggles(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        const uint16_t one[1] = {MV_FRCHG}, two[1] = {MV_FSCHG}, both[4] = {MV_FRCHG, MV_FRCHG, MV_FSCHG, MV_FSCHG};
        const uint16_t *const programs[3] = {one, two, both};
        const unsigned lengths[3] = {1U, 1U, 4U};
        const uint32_t expected[3] = {UINT32_C(0x0024103D), UINT32_C(0x0014103D), UINT32_C(0x0004103D)};
        for (unsigned i = 0U; i < 3U; ++i) {
            db_machine *machine = mv_make(profiles[p], programs[i], lengths[i], UINT32_C(0x0004103D));
            CHECK(machine != NULL);
            for (unsigned r = 0U; r < 32U; ++r) machine->fr[r] = UINT32_C(0xC0DE0000) + r;
            CHECK(mv_ok(machine, lengths[i]));
            CHECK(machine->fpscr == expected[i]);
            for (unsigned r = 0U; r < 32U; ++r) CHECK(machine->fr[r] == UINT32_C(0xC0DE0000) + r);
            db_destroy(machine);
        }
        {
            const uint16_t from_pairs[1] = {MV_FSCHG};
            db_machine *machine = mv_make(profiles[p], from_pairs, 1U, FPSCR_SZ0);
            CHECK(machine != NULL && mv_ok(machine, 1U) && machine->fpscr == FPSCR_FR0);
            db_destroy(machine);
        }
    }
    return 0;
}

/* Case: single memory forms in both banks. Post-increment adds 4 after the load, pre-decrement subtracts 4 and
 * commits after the store, the indexed forms add R0 and the register. Pool word k is pool_word(k). */
static int test_move_single_memory(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        for (unsigned fr = 0U; fr < 2U; ++fr) {
            const unsigned front = fr * 16U;
            const uint32_t fpscr = fr != 0U ? FPSCR_FR1 : FPSCR_FR0;
            const uint16_t post[1] = {mv_word(MV_POST, 5U, 2U)}, pre[1] = {mv_word(MV_PRE, 2U, 5U)};
            const uint16_t lidx[1] = {mv_word(MV_LIDX, 5U, 2U)}, sidx[1] = {mv_word(MV_SIDX, 2U, 5U)};
            db_machine *machine = mv_make(profiles[p], post, 1U, fpscr);
            CHECK(machine != NULL);
            machine->state.gpr[2] = POOL + 4U;
            CHECK(mv_ok(machine, 1U) && machine->fr[front + 5U] == pool_word(1U) && machine->state.gpr[2] == POOL + 8U);
            db_destroy(machine);
            machine = mv_make(profiles[p], pre, 1U, fpscr);
            CHECK(machine != NULL);
            machine->state.gpr[2] = SCRATCH + 8U;
            machine->fr[front + 5U] = UINT32_C(0x12345678);
            CHECK(mv_ok(machine, 1U) && machine->state.gpr[2] == SCRATCH + 4U);
            CHECK(mv_read(machine, SCRATCH + 4U) == UINT32_C(0x12345678) && mv_read(machine, SCRATCH + 8U) == 0U);
            CHECK(mv_read(machine, SCRATCH) == 0U);
            db_destroy(machine);
            machine = mv_make(profiles[p], lidx, 1U, fpscr);
            CHECK(machine != NULL);
            machine->state.gpr[0] = 8U;
            machine->state.gpr[2] = POOL;
            CHECK(mv_ok(machine, 1U) && machine->fr[front + 5U] == pool_word(2U) && machine->state.gpr[2] == POOL);
            db_destroy(machine);
            machine = mv_make(profiles[p], sidx, 1U, fpscr);
            CHECK(machine != NULL);
            machine->state.gpr[0] = 0x10U;
            machine->state.gpr[2] = SCRATCH;
            machine->fr[front + 5U] = UINT32_C(0x9ABCDEF0);
            CHECK(mv_ok(machine, 1U) && mv_read(machine, SCRATCH + 0x10U) == UINT32_C(0x9ABCDEF0));
            CHECK(mv_read(machine, SCRATCH + 0x0CU) == 0U && machine->state.gpr[2] == SCRATCH);
            db_destroy(machine);
        }
    }
    return 0;
}

/* Case: single faults commit nothing. A misaligned post-increment load leaves Rm and FRn alone; a misaligned or
 * unmapped pre-decrement store leaves Rn and memory alone; the indexed forms fault the same way. */
static int test_move_single_faults(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        const uint16_t post[1] = {mv_word(MV_POST, 5U, 2U)}, pre[1] = {mv_word(MV_PRE, 2U, 5U)};
        const uint16_t lidx[1] = {mv_word(MV_LIDX, 5U, 2U)}, sidx[1] = {mv_word(MV_SIDX, 2U, 5U)};
        db_machine *machine = mv_make(profiles[p], post, 1U, FPSCR_FR0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = POOL + 2U;
        machine->fr[5] = UINT32_C(0x5A5A5A5A);
        CHECK(mv_fault(machine, DB_STOP_LOAD_FAULT, POOL + 2U));
        CHECK(machine->state.gpr[2] == POOL + 2U && machine->fr[5] == UINT32_C(0x5A5A5A5A));
        db_destroy(machine);
        machine = mv_make(profiles[p], pre, 1U, FPSCR_FR0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = SCRATCH + 6U;
        machine->fr[5] = UINT32_C(0x12345678);
        CHECK(mv_fault(machine, DB_STOP_STORE_FAULT, SCRATCH + 2U));
        CHECK(machine->state.gpr[2] == SCRATCH + 6U && scratch_clear(machine));
        db_destroy(machine);
        machine = mv_make(profiles[p], pre, 1U, FPSCR_FR0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = 0x10U;
        CHECK(mv_fault(machine, DB_STOP_STORE_FAULT, 0x0CU));
        CHECK(machine->state.gpr[2] == 0x10U && scratch_clear(machine));
        db_destroy(machine);
        machine = mv_make(profiles[p], lidx, 1U, FPSCR_FR0);
        CHECK(machine != NULL);
        machine->state.gpr[0] = 2U;
        machine->state.gpr[2] = POOL;
        machine->fr[5] = UINT32_C(0x5A5A5A5A);
        CHECK(mv_fault(machine, DB_STOP_LOAD_FAULT, POOL + 2U) && machine->fr[5] == UINT32_C(0x5A5A5A5A));
        db_destroy(machine);
        machine = mv_make(profiles[p], sidx, 1U, FPSCR_FR0);
        CHECK(machine != NULL);
        machine->state.gpr[0] = 2U;
        machine->state.gpr[2] = SCRATCH;
        CHECK(mv_fault(machine, DB_STOP_STORE_FAULT, SCRATCH + 2U) && scratch_clear(machine));
        db_destroy(machine);
    }
    return 0;
}

/* Case: pair register moves with SZ set. Physical indexes for FR=0: DR4 is 4,5 and the XD pairs are in 16..31
 * (XD4 is 20,21); with FR=1 the two banks swap roles. Fields: even is DR, odd is the XD pair of the even field below. */
static int test_move_pair_registers(void) {
    static const struct {
        unsigned n, m;      /* destination and source fields */
        unsigned dst, src;  /* register index inside the bank views: 0 front, 1 back, then the even base */
        unsigned dst_back, src_back;
    } forms[4] = {
        {2U, 4U, 2U, 4U, 0U, 0U}, /* DR4 to DR2 */
        {3U, 4U, 2U, 4U, 1U, 0U}, /* DR4 to XD2 */
        {2U, 5U, 2U, 4U, 0U, 1U}, /* XD4 to DR2 */
        {3U, 5U, 2U, 4U, 1U, 1U}  /* XD4 to XD2 */
    };
    for (unsigned p = 0U; p < 2U; ++p) {
        for (unsigned fr = 0U; fr < 2U; ++fr) {
            for (unsigned f = 0U; f < 4U; ++f) {
                const unsigned front = fr * 16U, back = 16U - front;
                const unsigned dst = (forms[f].dst_back != 0U ? back : front) + forms[f].dst;
                const unsigned src = (forms[f].src_back != 0U ? back : front) + forms[f].src;
                const uint16_t words[1] = {mv_word(MV_REG, forms[f].n, forms[f].m)};
                db_machine *machine = mv_make(profiles[p], words, 1U, fr != 0U ? FPSCR_SZ1 : FPSCR_SZ0);
                CHECK(machine != NULL);
                for (unsigned r = 0U; r < 32U; ++r) machine->fr[r] = UINT32_C(0xB0000000) + r;
                CHECK(mv_ok(machine, 1U));
                for (unsigned r = 0U; r < 32U; ++r) {
                    const uint32_t want = r == dst ? UINT32_C(0xB0000000) + src : r == dst + 1U ?
                        UINT32_C(0xB0000000) + src + 1U : UINT32_C(0xB0000000) + r;
                    if (machine->fr[r] != want) {
                        (void)fprintf(stderr, "pair move %u fr=%u (%s): register %u is %08X expected %08X\n", f, fr,
                                      profiles[p], r, (unsigned)machine->fr[r], (unsigned)want);
                        return 1;
                    }
                }
                db_destroy(machine);
            }
        }
    }
    return 0;
}

/* Case: pair memory forms. The even register holds the lower-address word. Loads into DR4 (field 4) and XD4
 * (field 5); post-increment adds 8; stores from DR4 and XD4 with the plain, pre-decrement (subtract 8) and indexed
 * forms. FR=0: DR4 is physical 4,5 and XD4 is 20,21; FR=1 swaps them. */
static int test_move_pair_memory(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        for (unsigned fr = 0U; fr < 2U; ++fr) {
            const unsigned front = fr * 16U, back = 16U - front;
            const uint32_t fpscr = fr != 0U ? FPSCR_SZ1 : FPSCR_SZ0;
            for (unsigned xd = 0U; xd < 2U; ++xd) {
                const unsigned base = (xd != 0U ? back : front) + 4U;
                const unsigned field = 4U + xd;
                const uint16_t load[1] = {mv_word(MV_LOAD, field, 2U)}, post[1] = {mv_word(MV_POST, field, 2U)};
                const uint16_t lidx[1] = {mv_word(MV_LIDX, field, 2U)};
                const uint16_t store[1] = {mv_word(MV_STORE, 2U, field)}, pre[1] = {mv_word(MV_PRE, 2U, field)};
                const uint16_t sidx[1] = {mv_word(MV_SIDX, 2U, field)};
                db_machine *machine = mv_make(profiles[p], load, 1U, fpscr);
                CHECK(machine != NULL);
                machine->state.gpr[2] = POOL;
                CHECK(mv_ok(machine, 1U));
                CHECK(machine->fr[base] == pool_word(0U) && machine->fr[base + 1U] == pool_word(1U));
                for (unsigned r = 0U; r < 32U; ++r) CHECK(r == base || r == base + 1U ? 1 : machine->fr[r] == 0U);
                CHECK(machine->state.gpr[2] == POOL);
                db_destroy(machine);
                machine = mv_make(profiles[p], post, 1U, fpscr);
                CHECK(machine != NULL);
                machine->state.gpr[2] = POOL + 8U;
                CHECK(mv_ok(machine, 1U) && machine->state.gpr[2] == POOL + 16U);
                CHECK(machine->fr[base] == pool_word(2U) && machine->fr[base + 1U] == pool_word(3U));
                db_destroy(machine);
                machine = mv_make(profiles[p], lidx, 1U, fpscr);
                CHECK(machine != NULL);
                machine->state.gpr[0] = 0x10U;
                machine->state.gpr[2] = POOL;
                CHECK(mv_ok(machine, 1U));
                CHECK(machine->fr[base] == pool_word(4U) && machine->fr[base + 1U] == pool_word(5U));
                db_destroy(machine);
                machine = mv_make(profiles[p], store, 1U, fpscr);
                CHECK(machine != NULL);
                machine->state.gpr[2] = SCRATCH;
                machine->fr[base] = UINT32_C(0x01234567);
                machine->fr[base + 1U] = UINT32_C(0x89ABCDEF);
                CHECK(mv_ok(machine, 1U));
                CHECK(mv_read(machine, SCRATCH) == UINT32_C(0x01234567) && mv_read(machine, SCRATCH + 4U) == UINT32_C(0x89ABCDEF));
                CHECK(mv_read(machine, SCRATCH + 8U) == 0U && machine->state.gpr[2] == SCRATCH);
                db_destroy(machine);
                machine = mv_make(profiles[p], pre, 1U, fpscr);
                CHECK(machine != NULL);
                machine->state.gpr[2] = SCRATCH + 16U;
                machine->fr[base] = UINT32_C(0x0A0B0C0D);
                machine->fr[base + 1U] = UINT32_C(0x0E0F1011);
                CHECK(mv_ok(machine, 1U) && machine->state.gpr[2] == SCRATCH + 8U);
                CHECK(mv_read(machine, SCRATCH + 8U) == UINT32_C(0x0A0B0C0D) && mv_read(machine, SCRATCH + 12U) == UINT32_C(0x0E0F1011));
                CHECK(mv_read(machine, SCRATCH + 16U) == 0U && mv_read(machine, SCRATCH + 4U) == 0U);
                db_destroy(machine);
                machine = mv_make(profiles[p], sidx, 1U, fpscr);
                CHECK(machine != NULL);
                machine->state.gpr[0] = 0x18U;
                machine->state.gpr[2] = SCRATCH;
                machine->fr[base] = UINT32_C(0x21222324);
                machine->fr[base + 1U] = UINT32_C(0x25262728);
                CHECK(mv_ok(machine, 1U));
                CHECK(mv_read(machine, SCRATCH + 0x18U) == UINT32_C(0x21222324) && mv_read(machine, SCRATCH + 0x1CU) == UINT32_C(0x25262728));
                db_destroy(machine);
            }
        }
    }
    return 0;
}

/* Case: pair faults. A pair address that is a multiple of 4 but not of 8 faults with nothing committed (the
 * exclusion rule above). The AICA register window ends with a lone word at offset 0x2800, so a pair there has a
 * valid first word and an invalid second word: the access faults and neither the registers, memory nor Rn change.
 * The scene profile maps the AICA and Maple windows to those device faults; the program profile has no device
 * model and reports the generic load or store fault, matching the legacy arms. */
static int test_move_pair_faults(void) {
    const uint32_t straddle = DB_AICA_REGISTER_BASE + UINT32_C(0x2800);
    for (unsigned p = 0U; p < 2U; ++p) {
        const uint16_t load[1] = {mv_word(MV_LOAD, 4U, 2U)}, store[1] = {mv_word(MV_STORE, 2U, 4U)};
        const uint16_t pre[1] = {mv_word(MV_PRE, 2U, 4U)}, post[1] = {mv_word(MV_POST, 4U, 2U)};
        db_machine *machine = mv_make(profiles[p], load, 1U, FPSCR_SZ0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = POOL + 4U;
        machine->fr[4] = UINT32_C(0x5A5A5A04);
        machine->fr[5] = UINT32_C(0x5A5A5A05);
        CHECK(mv_fault(machine, DB_STOP_LOAD_FAULT, POOL + 4U));
        CHECK(machine->fr[4] == UINT32_C(0x5A5A5A04) && machine->fr[5] == UINT32_C(0x5A5A5A05));
        db_destroy(machine);
        machine = mv_make(profiles[p], post, 1U, FPSCR_SZ0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = POOL + 12U;
        CHECK(mv_fault(machine, DB_STOP_LOAD_FAULT, POOL + 12U) && machine->state.gpr[2] == POOL + 12U);
        db_destroy(machine);
        machine = mv_make(profiles[p], store, 1U, FPSCR_SZ0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = SCRATCH + 4U;
        machine->fr[4] = UINT32_C(0x01020304);
        CHECK(mv_fault(machine, DB_STOP_STORE_FAULT, SCRATCH + 4U) && scratch_clear(machine));
        db_destroy(machine);
        machine = mv_make(profiles[p], pre, 1U, FPSCR_SZ0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = SCRATCH + 12U;
        machine->fr[4] = UINT32_C(0x01020304);
        CHECK(mv_fault(machine, DB_STOP_STORE_FAULT, SCRATCH + 4U) && machine->state.gpr[2] == SCRATCH + 12U);
        CHECK(scratch_clear(machine));
        db_destroy(machine);
        machine = mv_make(profiles[p], store, 1U, FPSCR_SZ0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = straddle;
        machine->fr[4] = UINT32_C(0x01020304);
        machine->fr[5] = UINT32_C(0x05060708);
        memcpy(saved_machine, machine, sizeof(*machine));
        CHECK(mv_fault(machine, p == 0U ? DB_STOP_AICA_FAULT : DB_STOP_STORE_FAULT, straddle));
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0 && scratch_clear(machine));
        db_destroy(machine);
        machine = mv_make(profiles[p], load, 1U, FPSCR_SZ0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = straddle;
        memcpy(saved_machine, machine, sizeof(*machine));
        CHECK(mv_fault(machine, p == 0U ? DB_STOP_AICA_FAULT : DB_STOP_LOAD_FAULT, straddle));
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        db_destroy(machine);
    }
    return 0;
}

/* Case: pair stores to the device window and video memory. A pair store takes only memory whose writes cannot
 * refuse: RAM, bus, sound RAM and video memory with room in the revision counter for both writes. A PVR
 * register has no 8-byte aligned neighbour that is also a register, so a pair there faults on its invalid second
 * word; the Maple registers MDTSEL and MDEN are adjacent and aligned and still fault, as a device register. A pair
 * store to video memory succeeds and counts two writes, and one counter step short of room it faults unchanged. */
static int test_move_pair_devices(void) {
    const uint32_t pvr = DB_PVR_FB_CFG_2;
    const uint32_t maple = UINT32_C(0xA05F6C10);
    const uint16_t store[1] = {mv_word(MV_STORE, 2U, 4U)};
    for (unsigned p = 0U; p < 2U; ++p) {
        db_machine *machine = mv_make(profiles[p], store, 1U, FPSCR_SZ0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = pvr;
        machine->fr[4] = UINT32_C(0x01020304);
        machine->fr[5] = UINT32_C(0x05060708);
        memcpy(saved_machine, machine, sizeof(*machine));
        CHECK(mv_fault(machine, DB_STOP_STORE_FAULT, pvr));
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        db_destroy(machine);
        machine = mv_make(profiles[p], store, 1U, FPSCR_SZ0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = maple;
        machine->fr[4] = UINT32_C(0x01020304);
        memcpy(saved_machine, machine, sizeof(*machine));
        CHECK(mv_fault(machine, p == 0U ? DB_STOP_MAPLE_FAULT : DB_STOP_STORE_FAULT, maple));
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        db_destroy(machine);
        if (p != 0U) continue; /* video memory exists only in the scene profile */
        machine = mv_make(profiles[p], store, 1U, FPSCR_SZ0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = DB_SCENE_VRAM_BASE + UINT32_C(0x40);
        machine->fr[4] = UINT32_C(0x11223344);
        machine->fr[5] = UINT32_C(0x55667788);
        const uint64_t before = machine->source_revision;
        CHECK(mv_ok(machine, 1U));
        CHECK(mv_read(machine, DB_SCENE_VRAM_BASE + UINT32_C(0x40)) == UINT32_C(0x11223344));
        CHECK(mv_read(machine, DB_SCENE_VRAM_BASE + UINT32_C(0x44)) == UINT32_C(0x55667788));
        CHECK(machine->source_revision == before + 2U);
        db_destroy(machine);
        machine = mv_make(profiles[p], store, 1U, FPSCR_SZ0);
        CHECK(machine != NULL);
        machine->state.gpr[2] = DB_SCENE_VRAM_BASE + UINT32_C(0x40);
        machine->fr[4] = UINT32_C(0x11223344);
        machine->source_revision = UINT64_MAX - 1U;
        memcpy(saved_machine, machine, sizeof(*machine));
        CHECK(mv_fault(machine, DB_STOP_STORE_FAULT, DB_SCENE_VRAM_BASE + UINT32_C(0x40)));
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        CHECK(mv_read(machine, DB_SCENE_VRAM_BASE + UINT32_C(0x40)) == 0U);
        db_destroy(machine);
    }
    return 0;
}

/* Case: FSCHG switches the same words from single to pair moves. With SZ clear FMOV DR4,DR2 (word F24C) moves one
 * register (FR2 from FR4); after FSCHG it moves two. */
static int test_move_after_schg(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        const uint16_t with_switch[2] = {MV_FSCHG, mv_word(MV_REG, 2U, 4U)};
        const uint16_t without[1] = {mv_word(MV_REG, 2U, 4U)};
        db_machine *machine = mv_make(profiles[p], with_switch, 2U, FPSCR_FR0);
        CHECK(machine != NULL);
        machine->fr[4] = UINT32_C(0xA4);
        machine->fr[5] = UINT32_C(0xA5);
        CHECK(mv_ok(machine, 2U));
        CHECK(machine->fpscr == FPSCR_SZ0 && machine->fr[2] == UINT32_C(0xA4) && machine->fr[3] == UINT32_C(0xA5));
        db_destroy(machine);
        machine = mv_make(profiles[p], without, 1U, FPSCR_FR0);
        CHECK(machine != NULL);
        machine->fr[4] = UINT32_C(0xA4);
        machine->fr[5] = UINT32_C(0xA5);
        CHECK(mv_ok(machine, 1U) && machine->fr[2] == UINT32_C(0xA4) && machine->fr[3] == 0U);
        db_destroy(machine);
    }
    return 0;
}

/* Case: the diagnostic profile refuses every move word with nothing retired and nothing changed. */
static int test_move_diagnostic_refuses(void) {
    const uint16_t words[7] = {mv_word(MV_REG, 5U, 3U), mv_word(MV_POST, 5U, 2U), mv_word(MV_PRE, 2U, 5U),
                               mv_word(MV_LIDX, 5U, 2U), mv_word(MV_SIDX, 2U, 5U), MV_FRCHG, MV_FSCHG};
    for (size_t i = 0U; i < 7U; ++i) {
        db_machine *machine = NULL;
        uint8_t image[2];
        put_word(image, 0U, words[i]);
        CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK);
        CHECK(db_load(machine, image, 2U, DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
        memcpy(saved_machine, machine, sizeof(*machine));
        db_run_result result;
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        db_destroy(machine);
    }
    return 0;
}

/* ---- FPUL and FPSCR transfers, FSUB and FMUL -------------------------------------------------------
 * Transfer words use the same helper: match bits OR the register field n shifted left 8 (the field m is zero).
 * Hand-derived from the SH7750 encodings with the register number in bits 11..8:
 *   LDS R3,FPUL H'435A, LDS.L @R3+,FPUL H'4356, STS FPUL,R4 H'045A, STS.L FPUL,@-R4 H'4452,
 *   LDS.L @R3+,FPSCR H'4366, STS FPSCR,R4 H'046A, STS.L FPSCR,@-R4 H'4462,
 *   FSUB FR1,FR0 H'F011 (match F001, m = 1), FMUL FR1,FR0 H'F012 (match F002, m = 1).
 * FPUL moves are plain 32-bit copies. FPSCR loads are masked with H'003FFFFF and screened by the refusal predicate
 * before the base register changes; FPSCR stores read the stored 22-bit value. Cause and flag bits written by a load
 * are kept and arithmetic never sets or clears them (the project's stated policy for this slice). */
#define TF_LDS_FPUL UINT16_C(0x405A)
#define TF_LDSL_FPUL UINT16_C(0x4056)
#define TF_STS_FPUL UINT16_C(0x005A)
#define TF_STSL_FPUL UINT16_C(0x4052)
#define TF_LDSL_FPSCR UINT16_C(0x4066)
#define TF_STS_FPSCR UINT16_C(0x006A)
#define TF_STSL_FPSCR UINT16_C(0x4062)
#define TF_FSUB UINT16_C(0xF001)
#define TF_FMUL UINT16_C(0xF002)
#define TF_FADD UINT16_C(0xF000)
#define TF_LDS_FPSCR UINT16_C(0x406A)

static int test_transfer_words(void) {
    CHECK(mv_word(TF_LDS_FPUL, 3U, 0U) == UINT16_C(0x435A));
    CHECK(mv_word(TF_LDSL_FPUL, 3U, 0U) == UINT16_C(0x4356));
    CHECK(mv_word(TF_STS_FPUL, 4U, 0U) == UINT16_C(0x045A));
    CHECK(mv_word(TF_STSL_FPUL, 4U, 0U) == UINT16_C(0x4452));
    CHECK(mv_word(TF_LDSL_FPSCR, 3U, 0U) == UINT16_C(0x4366));
    CHECK(mv_word(TF_STS_FPSCR, 4U, 0U) == UINT16_C(0x046A));
    CHECK(mv_word(TF_STSL_FPSCR, 4U, 0U) == UINT16_C(0x4462));
    CHECK(mv_word(TF_FSUB, 0U, 1U) == UINT16_C(0xF011));
    CHECK(mv_word(TF_FMUL, 0U, 1U) == UINT16_C(0xF012));
    return 0;
}

/* FPUL: LDS then STS round trip an arbitrary pattern unmasked; the post-increment load adds 4 to Rm and loads pool
 * word 1 (2.0, H'40000000); the pre-decrement store writes at Rn - 4 and Rn is committed after the store. */
static int test_fpul_transfers(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        const uint16_t round_trip[2] = {mv_word(TF_LDS_FPUL, 3U, 0U), mv_word(TF_STS_FPUL, 4U, 0U)};
        const uint16_t load[1] = {mv_word(TF_LDSL_FPUL, 3U, 0U)}, store[1] = {mv_word(TF_STSL_FPUL, 4U, 0U)};
        db_machine *machine = mv_make(profiles[p], round_trip, 2U, FPSCR_RESET);
        CHECK(machine != NULL);
        machine->state.gpr[3] = UINT32_C(0xDEADBEEF);
        CHECK(mv_ok(machine, 2U));
        CHECK(machine->fpul == UINT32_C(0xDEADBEEF) && machine->state.gpr[4] == UINT32_C(0xDEADBEEF));
        CHECK(machine->state.gpr[3] == UINT32_C(0xDEADBEEF) && machine->fpscr == FPSCR_RESET);
        db_destroy(machine);
        machine = mv_make(profiles[p], load, 1U, FPSCR_RESET);
        CHECK(machine != NULL);
        machine->state.gpr[3] = POOL + 4U;
        CHECK(mv_ok(machine, 1U) && machine->fpul == pool_word(1U) && machine->state.gpr[3] == POOL + 8U);
        db_destroy(machine);
        machine = mv_make(profiles[p], store, 1U, FPSCR_RESET);
        CHECK(machine != NULL);
        machine->state.gpr[4] = SCRATCH + 8U;
        machine->fpul = UINT32_C(0x12345678);
        CHECK(mv_ok(machine, 1U) && machine->state.gpr[4] == SCRATCH + 4U && machine->fpul == UINT32_C(0x12345678));
        CHECK(mv_read(machine, SCRATCH + 4U) == UINT32_C(0x12345678) && mv_read(machine, SCRATCH + 8U) == 0U);
        CHECK(mv_read(machine, SCRATCH) == 0U);
        db_destroy(machine);
    }
    return 0;
}

/* FPSCR transfers. After reset STS FPSCR,R4 reads H'00040001 and STS.L stores the same; a value with cause and flag
 * bits (H'0004103D) reads back unchanged; the load masks H'FFC40001 to H'00040001 and H'FF34103D to H'0034103D
 * (FR and SZ set, cause bit 12, flag bits 5..2, RM 1) and advances Rm by 4. */
static int test_fpscr_transfers(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        const uint16_t read[1] = {mv_word(TF_STS_FPSCR, 4U, 0U)}, store[1] = {mv_word(TF_STSL_FPSCR, 4U, 0U)};
        const uint16_t load[1] = {mv_word(TF_LDSL_FPSCR, 3U, 0U)};
        static const uint32_t kept[2] = {UINT32_C(0x00040001), UINT32_C(0x0004103D)};
        for (unsigned k = 0U; k < 2U; ++k) {
            db_machine *machine = mv_make(profiles[p], read, 1U, kept[k]);
            CHECK(machine != NULL);
            CHECK(mv_ok(machine, 1U) && machine->state.gpr[4] == kept[k] && machine->fpscr == kept[k]);
            db_destroy(machine);
            machine = mv_make(profiles[p], store, 1U, kept[k]);
            CHECK(machine != NULL);
            machine->state.gpr[4] = SCRATCH + 8U;
            CHECK(mv_ok(machine, 1U) && machine->state.gpr[4] == SCRATCH + 4U);
            CHECK(mv_read(machine, SCRATCH + 4U) == kept[k] && machine->fpscr == kept[k]);
            db_destroy(machine);
        }
        db_machine *machine = mv_make_seeded(profiles[p], load, 1U, FPSCR_RESET, UINT32_C(0xFFC40001));
        CHECK(machine != NULL);
        machine->state.gpr[3] = SCRATCH;
        CHECK(mv_ok(machine, 1U) && machine->fpscr == UINT32_C(0x00040001) && machine->state.gpr[3] == SCRATCH + 4U);
        db_destroy(machine);
        machine = mv_make_seeded(profiles[p], load, 1U, FPSCR_RESET, UINT32_C(0xFF34103D));
        CHECK(machine != NULL);
        machine->state.gpr[3] = SCRATCH;
        CHECK(mv_ok(machine, 1U) && machine->fpscr == UINT32_C(0x0034103D) && machine->state.gpr[3] == SCRATCH + 4U);
        db_destroy(machine);
    }
    return 0;
}

/* A refused FPSCR value through LDS.L (the same set as the register form, plus values whose mask leaves a refused
 * word) stops with the unsupported stop and the whole machine, Rm included, is unchanged. A load fault of either
 * LDS.L (misaligned Rm) and a store fault of either STS.L (misaligned or unmapped Rn) also leave everything alone. */
static int test_transfer_refusals_and_faults(void) {
    static const uint32_t refused[] = {
        UINT32_C(0x000C0001), UINT32_C(0x001C0001), UINT32_C(0x00040002), UINT32_C(0x00040003),
        UINT32_C(0x00000001), UINT32_C(0x00040081), UINT32_C(0x00040101), UINT32_C(0x00040201),
        UINT32_C(0x00040401), UINT32_C(0x00040801), UINT32_C(0xFFC00001), UINT32_C(0xFFCC0001)
    };
    for (unsigned p = 0U; p < 2U; ++p) {
        const uint16_t lds_fpscr[1] = {mv_word(TF_LDSL_FPSCR, 3U, 0U)}, lds_fpul[1] = {mv_word(TF_LDSL_FPUL, 3U, 0U)};
        const uint16_t sts_fpscr[1] = {mv_word(TF_STSL_FPSCR, 4U, 0U)}, sts_fpul[1] = {mv_word(TF_STSL_FPUL, 4U, 0U)};
        for (size_t i = 0U; i < sizeof(refused) / sizeof(refused[0]); ++i) {
            db_machine *machine = mv_make_seeded(profiles[p], lds_fpscr, 1U, FPSCR_RESET, refused[i]);
            CHECK(machine != NULL);
            machine->state.gpr[3] = SCRATCH;
            memcpy(saved_machine, machine, sizeof(*machine));
            db_run_result result;
            CHECK(db_run(machine, 1U, &result) == DB_OK);
            if (result.stop != DB_STOP_UNSUPPORTED_OPCODE || result.retired != 0U) {
                (void)fprintf(stderr, "refused load %08X (%s): stop=%d retired=%u\n", (unsigned)refused[i], profiles[p],
                              (int)result.stop, (unsigned)result.retired);
                return 1;
            }
            CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0 && machine->state.gpr[3] == SCRATCH);
            db_destroy(machine);
        }
        for (unsigned k = 0U; k < 2U; ++k) {
            db_machine *machine = mv_make_seeded(profiles[p], k != 0U ? lds_fpul : lds_fpscr, 1U, FPSCR_RESET, 1U);
            CHECK(machine != NULL);
            machine->state.gpr[3] = SCRATCH + 2U;
            memcpy(saved_machine, machine, sizeof(*machine));
            CHECK(mv_fault(machine, DB_STOP_LOAD_FAULT, SCRATCH + 2U));
            CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
            db_destroy(machine);
            machine = mv_make(profiles[p], k != 0U ? sts_fpul : sts_fpscr, 1U, FPSCR_RESET);
            CHECK(machine != NULL);
            machine->fpul = UINT32_C(0x0BADF00D);
            machine->state.gpr[4] = SCRATCH + 6U;
            memcpy(saved_machine, machine, sizeof(*machine));
            CHECK(mv_fault(machine, DB_STOP_STORE_FAULT, SCRATCH + 2U));
            CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0 && scratch_clear(machine));
            db_destroy(machine);
            machine = mv_make(profiles[p], k != 0U ? sts_fpul : sts_fpscr, 1U, FPSCR_RESET);
            CHECK(machine != NULL);
            machine->state.gpr[4] = 0x10U;
            memcpy(saved_machine, machine, sizeof(*machine));
            CHECK(mv_fault(machine, DB_STOP_STORE_FAULT, 0x0CU));
            CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
            db_destroy(machine);
        }
    }
    return 0;
}

/* Stale bits: LDS keeps cause and flag bits and arithmetic neither sets nor clears them. H'00050001 (DN, cause bit 16,
 * round toward zero) and H'0004007D (all five flag bits, RM 1) survive FADD, FSUB and FMUL of finite values and read
 * back unchanged. From the clean reset value, an overflow and an invalid operation also leave the word at H'00040001. */
static int test_stale_bits(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        static const uint32_t stale[2] = {UINT32_C(0x00050001), UINT32_C(0x0004007D)};
        const uint16_t program[5] = {mv_word(TF_LDS_FPSCR, 1U, 0U), mv_word(TF_FADD, 0U, 1U),
                                     mv_word(TF_FSUB, 0U, 1U), mv_word(TF_FMUL, 0U, 1U), mv_word(TF_STS_FPSCR, 4U, 0U)};
        for (unsigned k = 0U; k < 2U; ++k) {
            db_machine *machine = mv_make(profiles[p], program, 5U, FPSCR_RESET);
            CHECK(machine != NULL);
            machine->state.gpr[1] = stale[k];
            machine->fr[0] = UINT32_C(0x3F800000); /* 1.0 */
            machine->fr[1] = UINT32_C(0x40000000); /* 2.0 */
            CHECK(mv_ok(machine, 5U));
            /* 1.0 + 2.0 = 3.0, 3.0 - 2.0 = 1.0, 1.0 * 2.0 = 2.0 */
            CHECK(machine->fr[0] == UINT32_C(0x40000000) && machine->state.gpr[4] == stale[k] && machine->fpscr == stale[k]);
            db_destroy(machine);
        }
        {
            static const uint32_t operands[2][2] = {
                {UINT32_C(0x7F7FFFFF), UINT32_C(0x40000000)}, /* max finite times 2.0 overflows */
                {UINT32_C(0x7F800000), UINT32_C(0x7F800000)}  /* infinity minus infinity is invalid */
            };
            const uint16_t words[2] = {mv_word(TF_FMUL, 0U, 1U), mv_word(TF_FSUB, 0U, 1U)};
            for (unsigned k = 0U; k < 2U; ++k) {
                db_machine *machine = mv_make(profiles[p], &words[k], 1U, FPSCR_RESET);
                CHECK(machine != NULL);
                machine->fr[0] = operands[k][0];
                machine->fr[1] = operands[k][1];
                CHECK(mv_ok(machine, 1U) && machine->fpscr == FPSCR_RESET);
                db_destroy(machine);
            }
        }
    }
    return 0;
}

/* FSUB FRm,FRn computes FRn minus FRm. With FR0 = 3.0 (H'40400000) and FR1 = 1.0 (H'3F800000) the word H'F011 leaves
 * FR0 = 2.0 (H'40000000) and FR1 alone; the swapped word H'F101 leaves FR0 alone and writes FR1 = 1.0 - 3.0 = -2.0
 * (H'C0000000). FMUL FR1,FR0 (H'F012) writes FR0 = 3.0 * 1.0 and FMUL FR0,FR1 (H'F102) writes FR1 instead. */
static int test_operand_order(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        static const struct {
            uint16_t word;
            uint32_t fr0, fr1;
        } cases[4] = {
            {UINT16_C(0xF011), UINT32_C(0x40000000), UINT32_C(0x3F800000)},
            {UINT16_C(0xF101), UINT32_C(0x40400000), UINT32_C(0xC0000000)},
            {UINT16_C(0xF012), UINT32_C(0x40400000), UINT32_C(0x3F800000)},
            {UINT16_C(0xF102), UINT32_C(0x40400000), UINT32_C(0x40400000)}
        };
        for (unsigned k = 0U; k < 4U; ++k) {
            const uint16_t words[1] = {cases[k].word};
            db_machine *machine = mv_make(profiles[p], words, 1U, FPSCR_RESET);
            CHECK(machine != NULL);
            machine->fr[0] = UINT32_C(0x40400000);
            machine->fr[1] = UINT32_C(0x3F800000);
            CHECK(mv_ok(machine, 1U));
            CHECK(machine->fr[0] == cases[k].fr0 && machine->fr[1] == cases[k].fr1);
            db_destroy(machine);
        }
    }
    return 0;
}

/* FSUB and FMUL special values. Each row is (a, b, result under round to nearest, result under round toward zero)
 * with FR0 = a and FR1 = b, so FSUB gives a - b. Each was derived by hand (comment) and agrees with
 * tools/float_model.py sub() and mul(). A subtraction is an addition with the second operand's sign flipped (a NaN
 * second operand stays a NaN); a product has the sign of the signs' exclusive-or. */
static const add_case sub_cases[] = {
    /* max finite minus negative max finite is 2^129 - 2^105: infinity to nearest, max finite toward zero */
    {"sub-overflow-positive", UINT32_C(0x7F7FFFFF), UINT32_C(0xFF7FFFFF), UINT32_C(0x7F800000), UINT32_C(0x7F7FFFFF)},
    {"sub-overflow-negative", UINT32_C(0xFF7FFFFF), UINT32_C(0x7F7FFFFF), UINT32_C(0xFF800000), UINT32_C(0xFF7FFFFF)},
    /* signed zeros: +0 - +0 is +0 + -0 = +0; -0 - +0 is -0 + -0 = -0; +0 - -0 = +0; -0 - -0 = +0; x - x = +0 */
    {"sub-zero-zero", UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"sub-negzero-zero", UINT32_C(0x80000000), UINT32_C(0x00000000), UINT32_C(0x80000000), UINT32_C(0x80000000)},
    {"sub-zero-negzero", UINT32_C(0x00000000), UINT32_C(0x80000000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"sub-negzero-negzero", UINT32_C(0x80000000), UINT32_C(0x80000000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"sub-x-minus-x", UINT32_C(0x40400000), UINT32_C(0x40400000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    /* a denormal operand is a same-signed zero: 0 - 1.0 = -1.0 and 1.0 - 0 = 1.0 */
    {"sub-denormal-first", UINT32_C(0x00400000), UINT32_C(0x3F800000), UINT32_C(0xBF800000), UINT32_C(0xBF800000)},
    {"sub-denormal-second", UINT32_C(0x3F800000), UINT32_C(0x00400000), UINT32_C(0x3F800000), UINT32_C(0x3F800000)},
    /* H'00800001 - H'00800000 is exactly 2^-149, below the minimum normal: a zero of its own sign */
    {"sub-denormal-result", UINT32_C(0x00800001), UINT32_C(0x00800000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"sub-denormal-result-negative", UINT32_C(0x80800001), UINT32_C(0x80800000), UINT32_C(0x80000000), UINT32_C(0x80000000)},
    /* 1.0 - 1.5 * 2^-24 lies midway between H'3F7FFFFE and H'3F7FFFFF (spacing 2^-24 below 1.0): nearest even is
     * H'3F7FFFFE, toward zero is the same; 1.0 - (-1.5 * 2^-24) is 0.75 spacing above 1.0 (up to nearest only);
     * 1.0 - 2^-24 is exact */
    {"sub-round-below", UINT32_C(0x3F800000), UINT32_C(0x33C00000), UINT32_C(0x3F7FFFFE), UINT32_C(0x3F7FFFFE)},
    {"sub-round-above", UINT32_C(0x3F800000), UINT32_C(0xB3C00000), UINT32_C(0x3F800001), UINT32_C(0x3F800000)},
    {"sub-exact-below", UINT32_C(0x3F800000), UINT32_C(0x33800000), UINT32_C(0x3F7FFFFF), UINT32_C(0x3F7FFFFF)},
    /* infinities and NaNs */
    {"sub-inf-inf", UINT32_C(0x7F800000), UINT32_C(0x7F800000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"sub-inf-neginf", UINT32_C(0x7F800000), UINT32_C(0xFF800000), UINT32_C(0x7F800000), UINT32_C(0x7F800000)},
    {"sub-finite-inf", UINT32_C(0x3F800000), UINT32_C(0x7F800000), UINT32_C(0xFF800000), UINT32_C(0xFF800000)},
    {"sub-nan-signalling", UINT32_C(0x7FC00000), UINT32_C(0x3F800000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"sub-nan-quiet-second", UINT32_C(0x3F800000), UINT32_C(0x7FA00000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"sub-nan-both", UINT32_C(0x7FA00000), UINT32_C(0x7FC00000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"sub-nan-negative-second", UINT32_C(0x3F800000), UINT32_C(0xFFC00000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)}
};

static const add_case mul_cases[] = {
    /* max finite times 2.0 is 2^129 - 2^105, at or above 2^128; the sign is the exclusive-or of the signs */
    {"mul-overflow-positive", UINT32_C(0x7F7FFFFF), UINT32_C(0x40000000), UINT32_C(0x7F800000), UINT32_C(0x7F7FFFFF)},
    {"mul-overflow-negative", UINT32_C(0xFF7FFFFF), UINT32_C(0x40000000), UINT32_C(0xFF800000), UINT32_C(0xFF7FFFFF)},
    {"mul-overflow-both-negative", UINT32_C(0xFF7FFFFF), UINT32_C(0xC0000000), UINT32_C(0x7F800000), UINT32_C(0x7F7FFFFF)},
    /* H'3FC00000 is 1.5; 1.5 * (1 + 2^-23) = 1.5 + 1.5 * 2^-23, so the last place of H'3FC00000 (2^-23) is hit
     * 1.5 times: nearest rounds the 1.5 to 2 (H'3FC00002), toward zero truncates to 1 (H'3FC00001). The same with
     * 1.75 (H'3FE00000) gives 1.75 + 1.75 * 2^-23, 1.75 places: nearest 2, toward zero 1; the sign follows. */
    {"mul-round-1.5", UINT32_C(0x3FC00000), UINT32_C(0x3F800001), UINT32_C(0x3FC00002), UINT32_C(0x3FC00001)},
    {"mul-round-1.75", UINT32_C(0x3FE00000), UINT32_C(0x3F800001), UINT32_C(0x3FE00002), UINT32_C(0x3FE00001)},
    {"mul-round-negative", UINT32_C(0xBFE00000), UINT32_C(0x3F800001), UINT32_C(0xBFE00002), UINT32_C(0xBFE00001)},
    /* signed zeros: +0 * -1.0 = -0, -0 * -1.0 = +0, 3.0 * -0 = -0 */
    {"mul-zero-negative", UINT32_C(0x00000000), UINT32_C(0xBF800000), UINT32_C(0x80000000), UINT32_C(0x80000000)},
    {"mul-negzero-negative", UINT32_C(0x80000000), UINT32_C(0xBF800000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"mul-finite-negzero", UINT32_C(0x40400000), UINT32_C(0x80000000), UINT32_C(0x80000000), UINT32_C(0x80000000)},
    /* a denormal operand is a same-signed zero, and a product below the minimum normal is a zero of its own sign:
     * 2^-126 * 0.5 = 2^-127, 2^-126 * 2^-126 = 2^-252, a negative factor gives a negative zero */
    {"mul-denormal-operand", UINT32_C(0x00400000), UINT32_C(0x40000000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"mul-denormal-operand-negative", UINT32_C(0x80400000), UINT32_C(0x40000000), UINT32_C(0x80000000), UINT32_C(0x80000000)},
    {"mul-denormal-product", UINT32_C(0x00800000), UINT32_C(0x3F000000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"mul-denormal-product-negative", UINT32_C(0x80800000), UINT32_C(0x3F000000), UINT32_C(0x80000000), UINT32_C(0x80000000)},
    {"mul-tiny-tiny", UINT32_C(0x00800000), UINT32_C(0x00800000), UINT32_C(0x00000000), UINT32_C(0x00000000)},
    {"mul-tiny-tiny-negative", UINT32_C(0x80800000), UINT32_C(0x00800000), UINT32_C(0x80000000), UINT32_C(0x80000000)},
    /* zero times infinity (a denormal counts as zero) is invalid; infinity times a finite value keeps the sign rule */
    {"mul-zero-inf", UINT32_C(0x00000000), UINT32_C(0x7F800000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"mul-neginf-negzero", UINT32_C(0xFF800000), UINT32_C(0x80000000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"mul-denormal-inf", UINT32_C(0x00000001), UINT32_C(0x7F800000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"mul-neginf-finite", UINT32_C(0xFF800000), UINT32_C(0x40000000), UINT32_C(0xFF800000), UINT32_C(0xFF800000)},
    {"mul-neginf-neg", UINT32_C(0xFF800000), UINT32_C(0xC0000000), UINT32_C(0x7F800000), UINT32_C(0x7F800000)},
    /* NaN operands of either kind give the same word */
    {"mul-nan-signalling", UINT32_C(0x7FC00000), UINT32_C(0x40000000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"mul-nan-quiet", UINT32_C(0x7FA00000), UINT32_C(0x40000000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    {"mul-nan-second", UINT32_C(0x3F800000), UINT32_C(0xFFC00000), UINT32_C(0x7FBFFFFF), UINT32_C(0x7FBFFFFF)},
    /* exact products: 3.0 * 1.0, -3.0 * -1.0, 2.0 * 2.0 = 4.0; 0.33333334 * 3.0 = 1.00000003 rounds to 1.0 */
    {"mul-exact-plain", UINT32_C(0x40400000), UINT32_C(0x3F800000), UINT32_C(0x40400000), UINT32_C(0x40400000)},
    {"mul-exact-negatives", UINT32_C(0xC0400000), UINT32_C(0xBF800000), UINT32_C(0x40400000), UINT32_C(0x40400000)},
    {"mul-exact-four", UINT32_C(0x40000000), UINT32_C(0x40000000), UINT32_C(0x40800000), UINT32_C(0x40800000)},
    {"mul-third-times-three", UINT32_C(0x3EAAAAAB), UINT32_C(0x40400000), UINT32_C(0x3F800000), UINT32_C(0x3F800000)},
    /* The tie below the minimum normal, (2^24 - 1) * 2^-150 exactly (the manual's worked example and its negative edge):
     * nearest rounds the tie to even up to 2^-126 on the denormal grid and keeps it, toward zero truncates to a
     * denormal that is flushed. */
    {"mul-grid-tie-manual-example", UINT32_C(0x00FFF000), UINT32_C(0x3F000800), UINT32_C(0x00800000), UINT32_C(0x00000000)},
    {"mul-grid-tie-negative", UINT32_C(0x80C00000), UINT32_C(0x3F2AAAAA), UINT32_C(0x80800000), UINT32_C(0x80000000)}
};

/* The denormal-edge pair where the flush orders differ is the last two entries of mul_cases (grid rule). */
static int test_sub_and_mul_values(void) {
    for (size_t i = 0U; i < sizeof(sub_cases) / sizeof(sub_cases[0]); ++i) {
        const add_case *c = &sub_cases[i];
        CHECK(check_op(c->name, mv_word(TF_FSUB, 0U, 1U), FPSCR_RN, c->a, c->b, c->nearest) == 0);
        CHECK(check_op(c->name, mv_word(TF_FSUB, 0U, 1U), FPSCR_RZ, c->a, c->b, c->toward_zero) == 0);
    }
    for (size_t i = 0U; i < sizeof(mul_cases) / sizeof(mul_cases[0]); ++i) {
        const add_case *c = &mul_cases[i];
        CHECK(check_op(c->name, mv_word(TF_FMUL, 0U, 1U), FPSCR_RN, c->a, c->b, c->nearest) == 0);
        CHECK(check_op(c->name, mv_word(TF_FMUL, 0U, 1U), FPSCR_RZ, c->a, c->b, c->toward_zero) == 0);
        CHECK(check_op(c->name, mv_word(TF_FMUL, 0U, 1U), FPSCR_RN, c->b, c->a, c->nearest) == 0);
        CHECK(check_op(c->name, mv_word(TF_FMUL, 0U, 1U), FPSCR_RZ, c->b, c->a, c->toward_zero) == 0);
    }
    return 0;
}

/* The diagnostic profile refuses one word per new row with nothing retired and nothing changed. */
static int test_transfer_diagnostic_refuses(void) {
    const uint16_t words[9] = {mv_word(TF_LDS_FPUL, 3U, 0U), mv_word(TF_LDSL_FPUL, 3U, 0U), mv_word(TF_STS_FPUL, 4U, 0U),
                               mv_word(TF_STSL_FPUL, 4U, 0U), mv_word(TF_LDSL_FPSCR, 3U, 0U),
                               mv_word(TF_STS_FPSCR, 4U, 0U), mv_word(TF_STSL_FPSCR, 4U, 0U),
                               mv_word(TF_FSUB, 0U, 1U), mv_word(TF_FMUL, 0U, 1U)};
    for (size_t i = 0U; i < 9U; ++i) {
        db_machine *machine = NULL;
        uint8_t image[2];
        put_word(image, 0U, words[i]);
        CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK);
        CHECK(db_load(machine, image, 2U, DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
        memcpy(saved_machine, machine, sizeof(*machine));
        db_run_result result;
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        db_destroy(machine);
    }
    return 0;
}

/* Refusals: the machine-state guards (PR=1, SR.FD=1) and the sweeps of every word the float rows do not decode.
 * Every expectation is a literal or derives from the pinned mask and match pairs below, which copy the 20 rows of
 * the float pins fixture (tracer 4, moves 7, transfers 9); nothing is read back from the Core decode table. A
 * refusal is DB_STOP_UNSUPPORTED_OPCODE with nothing retired and a byte-identical machine struct. SR.FD=1 is not a
 * refusal: every pinned row word takes the FPU disable exception (SH7750 Hardware Manual 5.6.2 item 11), checked in
 * test_fd_policy from the manual entry state and, in full, by the float literals suite. */
#define RF_SR_FD UINT32_C(0x00008000)
#define RF_PR UINT32_C(0x000C0001)
#define RF_PR_SZ UINT32_C(0x001C0001)
#define RF_PAGE UINT32_C(0x200)

static const uint16_t pinned_rows[20][2] = {
    {UINT16_C(0xF0FF), UINT16_C(0x406A)}, {UINT16_C(0xF00F), UINT16_C(0xF008)}, {UINT16_C(0xF00F), UINT16_C(0xF00A)},
    {UINT16_C(0xF00F), UINT16_C(0xF000)}, {UINT16_C(0xF00F), UINT16_C(0xF00C)}, {UINT16_C(0xF00F), UINT16_C(0xF009)},
    {UINT16_C(0xF00F), UINT16_C(0xF00B)}, {UINT16_C(0xF00F), UINT16_C(0xF006)}, {UINT16_C(0xF00F), UINT16_C(0xF007)},
    {UINT16_C(0xFFFF), UINT16_C(0xFBFD)}, {UINT16_C(0xFFFF), UINT16_C(0xF3FD)}, {UINT16_C(0xF0FF), UINT16_C(0x405A)},
    {UINT16_C(0xF0FF), UINT16_C(0x4056)}, {UINT16_C(0xF0FF), UINT16_C(0x005A)}, {UINT16_C(0xF0FF), UINT16_C(0x4052)},
    {UINT16_C(0xF0FF), UINT16_C(0x4066)}, {UINT16_C(0xF0FF), UINT16_C(0x006A)}, {UINT16_C(0xF0FF), UINT16_C(0x4062)},
    {UINT16_C(0xF00F), UINT16_C(0xF001)}, {UINT16_C(0xF00F), UINT16_C(0xF002)}
};

/* The eight rows of breadth batches A, B and C (FCMP; FSTS and FLDS; FLOAT and FTRC; FNEG and FABS; FLDI0 and FLDI1;
 * FDIV; FSQRT; FMAC), copied from tests/fixtures/sh4/float_breadth_pins.json in its pinned order: 512 + 4 * 32 = 640 words
 * for batch A, 256 + 16 = 272 for batch B and 256 for batch C. They join the row sweeps below as pinned rows; nothing is read back from the Core
 * decode table. */
#define RF_BREADTH_ROWS 8U
#define RF_ROWS (20U + RF_BREADTH_ROWS)
static const uint16_t breadth_rows[RF_BREADTH_ROWS][2] = {
    {UINT16_C(0xF00E), UINT16_C(0xF004)}, {UINT16_C(0xF0EF), UINT16_C(0xF00D)}, {UINT16_C(0xF0EF), UINT16_C(0xF02D)},
    {UINT16_C(0xF0EF), UINT16_C(0xF04D)}, {UINT16_C(0xF0EF), UINT16_C(0xF08D)}, {UINT16_C(0xF00F), UINT16_C(0xF003)},
    {UINT16_C(0xF0FF), UINT16_C(0xF06D)}, {UINT16_C(0xF00F), UINT16_C(0xF00E)}
};

static const uint16_t *rf_pinned(size_t row) {
    return row < 20U ? pinned_rows[row] : breadth_rows[row - 20U];
}

/* Six refused forms. FIPR 1111nnmm11101101, FTRV 1111nn0111111101, FSCA 1111nnn011111101, FSRRA 1111nnnn01111101,
 * FCNVSD 1111nnn010101101 and FCNVDS 1111mmm010111101 (SH-4 Software Manual instruction pages; bit 8 is fixed zero
 * for the last two). The field argument takes the values 0 to 7 and is spread over the free bits of each form. */
static uint16_t rf_pin_word(unsigned form, unsigned field) {
    switch (form) {
    case 0U: return (uint16_t)(UINT16_C(0xF0ED) | ((field & 3U) << 10U) | (((field >> 1U) & 3U) << 8U));
    case 1U: return (uint16_t)(UINT16_C(0xF1FD) | ((field & 3U) << 10U));
    case 2U: return (uint16_t)(UINT16_C(0xF0FD) | (field << 9U));
    case 3U: return (uint16_t)(UINT16_C(0xF07D) | (field << 8U));
    case 4U: return (uint16_t)(UINT16_C(0xF0AD) | (field << 9U));
    default: return (uint16_t)(UINT16_C(0xF0BD) | (field << 9U));
    }
}

/* A machine that holds one word at the entry with a harmless register file: R0 is zero and every other register
 * points into mapped, aligned scratch so only the guard under test can be the cause of a refusal. */
static db_machine *rf_machine(const char *profile, uint32_t fpscr, uint32_t sr_bits) {
    const uint16_t nop[1] = {WORD_NOP};
    db_machine *machine = mv_make(profile, nop, 1U, fpscr);
    if (machine == NULL) return NULL;
    machine->state.gpr[0] = 0U;
    for (unsigned r = 1U; r < 16U; ++r) machine->state.gpr[r] = SCRATCH + 8U;
    machine->sr |= sr_bits;
    return machine;
}

/* Put a word at the entry through the private RAM and run it: it must stop unsupported, nothing retired, and the
 * machine struct plus the first page of RAM must be byte for byte as they were with the word in place. */
static int rf_refuses(db_machine *machine, uint16_t word) {
    uint8_t *ram = machine->scene_ram + (size_t)(ENTRY - DB_SCENE_RAM_BASE);
    uint8_t before[RF_PAGE];
    db_run_result result;
    ram[0] = (uint8_t)(word & UINT16_C(0xFF));
    ram[1] = (uint8_t)(word >> 8U);
    machine->state.pc = ENTRY;
    memcpy(saved_machine, machine, sizeof(*machine));
    memcpy(before, ram, sizeof(before));
    if (db_run(machine, 1U, &result) != DB_OK || result.stop != DB_STOP_UNSUPPORTED_OPCODE || result.retired != 0U) {
        (void)fprintf(stderr, "word %04X not refused: stop=%d retired=%u\n", (unsigned)word, (int)result.stop,
                      (unsigned)result.retired);
        return 0;
    }
    if (memcmp(saved_machine, machine, sizeof(*machine)) != 0 || memcmp(before, ram, sizeof(before)) != 0) {
        (void)fprintf(stderr, "word %04X refused but the machine changed\n", (unsigned)word);
        return 0;
    }
    return 1;
}

static int rf_row_matches(uint16_t word) {
    for (size_t i = 0U; i < RF_ROWS; ++i)
        if ((word & rf_pinned(i)[0]) == rf_pinned(i)[1]) return 1;
    return 0;
}

/* The words of one pinned row: its free register fields take each of five (n,m) pairs, and a fully fixed row is one
 * word. Returns the word count written (at most five). */
static unsigned rf_row_words(size_t row, uint16_t *out) {
    static const unsigned pairs[5][2] = {{3U, 5U}, {4U, 2U}, {7U, 9U}, {15U, 1U}, {1U, 15U}};
    const uint16_t mask = rf_pinned(row)[0], match = rf_pinned(row)[1];
    unsigned count = 0U;
    for (unsigned k = 0U; k < 5U; ++k) {
        const uint16_t word = (uint16_t)(match | (((pairs[k][0] << 8U) & ~(unsigned)mask) & 0x0F00U) |
                                         (((pairs[k][1] << 4U) & ~(unsigned)mask) & 0x00F0U));
        unsigned seen = 0U;
        for (unsigned j = 0U; j < count; ++j) seen |= out[j] == word;
        if (seen == 0U) out[count++] = word;
    }
    return count;
}

/* Case: the six named words, with a field that changes the pattern, decode to no pinned row (so they cannot be a
 * supported form) and stop unsupported with the machine unchanged in both profiles. */
static int test_named_refusals(void) {
    CHECK(rf_pin_word(1U, 0U) == UINT16_C(0xF1FD) && rf_pin_word(2U, 0U) == UINT16_C(0xF0FD));
    CHECK(rf_pin_word(3U, 0U) == UINT16_C(0xF07D) && rf_pin_word(4U, 0U) == UINT16_C(0xF0AD));
    CHECK(rf_pin_word(5U, 0U) == UINT16_C(0xF0BD) && rf_pin_word(0U, 0U) == UINT16_C(0xF0ED));
    CHECK(rf_pin_word(4U, 3U) == UINT16_C(0xF6AD) && rf_pin_word(5U, 3U) == UINT16_C(0xF6BD));
    for (unsigned p = 0U; p < 2U; ++p) {
        db_machine *machine = rf_machine(profiles[p], FPSCR_RESET, 0U);
        CHECK(machine != NULL);
        for (unsigned form = 0U; form < 6U; ++form) {
            for (unsigned field = 0U; field < 8U; ++field) {
                const uint16_t word = rf_pin_word(form, field);
                CHECK(!rf_row_matches(word));
                CHECK(rf_refuses(machine, word));
            }
        }
        /* The odd-field words of FCNVSD and FCNVDS are no defined instruction either. */
        for (unsigned form = 4U; form < 6U; ++form)
            for (unsigned field = 0U; field < 4U; ++field) {
                const uint16_t word = (uint16_t)(rf_pin_word(form, field) | UINT16_C(0x0100));
                CHECK(!rf_row_matches(word) && rf_refuses(machine, word));
            }
        db_destroy(machine);
    }
    return 0;
}

/* Case: every F word the rows do not decode is refused in the scene and program profiles. Four row stages cover
 * 768 + 1282 + 512 = 2562 F-prefixed words (fmov-s-load, fmov-s-store, fadd; fmov, four indexed and postincrement
 * moves, frchg, fschg; fsub, fmul) and the breadth rows of batch A add 512 + 4 * 32 = 640 (fcmp; fsts and flds; float
 * and ftrc; fneg and fabs; fldi0 and fldi1), the rows of batch B add 256 + 16 = 272 (fdiv; fsqrt) and the row of
 * batch C adds 256 (fmac), so 4096 - 2562 - 640 - 272 - 256 = 366 words remain and every one is refused. */
static int test_nonrow_f_words(void) {
    unsigned remaining = 0U;
    for (unsigned p = 0U; p < 2U; ++p) {
        db_machine *machine = rf_machine(profiles[p], FPSCR_RESET, 0U);
        CHECK(machine != NULL);
        remaining = 0U;
        for (uint32_t word = UINT32_C(0xF000); word <= UINT32_C(0xFFFF); ++word) {
            if (rf_row_matches((uint16_t)word)) continue;
            ++remaining;
            CHECK(rf_refuses(machine, (uint16_t)word));
        }
        CHECK(remaining == 366U);
        db_destroy(machine);
    }
    return 0;
}

/* Case: PR=1 (FPSCR H'000C0001) and SZ=1 with PR=1 (H'001C0001). The private field is set directly, as the vector
 * harness does, since an LDS can no longer set it. All 28 pinned row words (up to five register choices each) refuse, and
 * so do all 4,096 F words and the six named words, in both profiles. */
static int test_pr_sweep(void) {
    static const uint32_t states[2] = {RF_PR, RF_PR_SZ};
    for (unsigned p = 0U; p < 2U; ++p) {
        for (unsigned s = 0U; s < 2U; ++s) {
            db_machine *machine = rf_machine(profiles[p], states[s], 0U);
            CHECK(machine != NULL);
            for (size_t row = 0U; row < RF_ROWS; ++row) {
                uint16_t words[5];
                const unsigned count = rf_row_words(row, words);
                for (unsigned k = 0U; k < count; ++k) {
                    if (!rf_refuses(machine, words[k])) {
                        (void)fprintf(stderr, "row %u state %08X (%s)\n", (unsigned)row, (unsigned)states[s], profiles[p]);
                        return 1;
                    }
                }
            }
            for (uint32_t word = UINT32_C(0xF000); word <= UINT32_C(0xFFFF); ++word) CHECK(rf_refuses(machine, (uint16_t)word));
            for (unsigned form = 0U; form < 6U; ++form)
                for (unsigned field = 0U; field < 8U; ++field) CHECK(rf_refuses(machine, rf_pin_word(form, field)));
            db_destroy(machine);
        }
    }
    return 0;
}

/* One word with SR.FD=1 takes the FPU disable exception at once (manual 5.6.2 item 11 entry state): the pc is the
 * vector base plus H'100 (VBR is zero here, outside RAM, so the next fetch faults), EXPEVT H'800, SPC the word's
 * address, SSR the SR before, SGR R15 before, MD, RB and BL set with FD and IMASK unchanged, nothing retired, and
 * nothing else changed: the registers R0 to R7 sit in the other bank, FR, FPUL, FPSCR and the first RAM page are as
 * before. The machine is restored afterwards, so the caller can reuse it. */
static int rf_fd_enters(db_machine *machine, uint16_t word) {
    uint8_t *ram = machine->scene_ram + (size_t)(ENTRY - DB_SCENE_RAM_BASE);
    uint8_t before[RF_PAGE];
    uint8_t after[RF_PAGE];
    uint32_t gpr[16];
    uint32_t fr[32];
    db_run_result result;
    ram[0] = (uint8_t)(word & UINT16_C(0xFF));
    ram[1] = (uint8_t)(word >> 8U);
    machine->state.pc = ENTRY;
    memcpy(saved_machine, machine, sizeof(*machine));
    memcpy(before, ram, sizeof(before));
    memcpy(gpr, machine->state.gpr, sizeof(gpr));
    memcpy(fr, machine->fr, sizeof(fr));
    const uint32_t sr_before = machine->sr | machine->state.t;
    const uint32_t fpscr = machine->fpscr, fpul = machine->fpul;
    if (db_run(machine, 1U, &result) != DB_OK || result.stop != DB_STOP_FETCH_FAULT || result.retired != 0U) return 0;
    memcpy(after, ram, sizeof(after));
    int ok = machine->state.pc == UINT32_C(0x100) && machine->expevt == UINT32_C(0x800) && machine->spc == ENTRY &&
        machine->ssr == sr_before && machine->sgr == gpr[15] &&
        (machine->sr | machine->state.t) == (sr_before | UINT32_C(0x70000000)) &&
        memcmp(machine->fr, fr, sizeof(fr)) == 0 && machine->fpscr == fpscr && machine->fpul == fpul &&
        memcmp(before, after, sizeof(before)) == 0;
    for (unsigned r = 0U; r < 8U; ++r) ok = ok && machine->bank[r] == gpr[r];
    for (unsigned r = 8U; r < 16U; ++r) ok = ok && machine->state.gpr[r] == gpr[r];
    if (!ok) (void)fprintf(stderr, "word %04X: FD entry state wrong\n", (unsigned)word);
    memcpy(machine, saved_machine, sizeof(*machine));
    return ok;
}

/* Case: SR.FD=1 (H'8000): every pinned row word takes the exception with nothing else changed, then clearing FD
 * restores execution of four representative forms (LDS FPSCR, FMOV.S load, FADD, STS FPUL). */
static int test_fd_policy(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        db_machine *machine = rf_machine(profiles[p], FPSCR_RESET, RF_SR_FD);
        CHECK(machine != NULL);
        for (size_t row = 0U; row < RF_ROWS; ++row) {
            uint16_t words[5];
            const unsigned count = rf_row_words(row, words);
            for (unsigned k = 0U; k < count; ++k) CHECK(rf_fd_enters(machine, words[k]));
        }
        db_destroy(machine);
        static const uint16_t forms[4] = {UINT16_C(0x416A), UINT16_C(0xF028), UINT16_C(0xF010), UINT16_C(0x045A)};
        for (unsigned k = 0U; k < 4U; ++k) {
            machine = rf_machine(profiles[p], FPSCR_RESET, RF_SR_FD);
            CHECK(machine != NULL);
            machine->state.gpr[1] = FPSCR_RESET;
            machine->state.gpr[2] = POOL;
            CHECK(rf_fd_enters(machine, forms[k]));
            machine->sr &= ~RF_SR_FD;
            CHECK((machine->sr & RF_SR_FD) == 0U && mv_ok(machine, 1U));
            db_destroy(machine);
        }
    }
    return 0;
}

/* Case: arithmetic re-checks FPSCR. No guest sequence can reach an unsupported FPSCR (loads refuse it), so the
 * state is poked in privately: rounding mode 2 and 3, DN clear and an enable bit each stop FADD, FSUB and FMUL as
 * unsupported with nothing retired and the machine unchanged. */
static int test_arithmetic_fpscr_recheck(void) {
    static const uint32_t bad[4] = {UINT32_C(0x00040002), UINT32_C(0x00040003), UINT32_C(0x00000001), UINT32_C(0x00040080)};
    static const uint16_t words[3] = {UINT16_C(0xF010), UINT16_C(0xF011), UINT16_C(0xF012)};
    for (unsigned p = 0U; p < 2U; ++p) {
        for (unsigned k = 0U; k < 4U; ++k) {
            db_machine *machine = rf_machine(profiles[p], bad[k], 0U);
            CHECK(machine != NULL);
            machine->fr[0] = UINT32_C(0x3F800000);
            machine->fr[1] = UINT32_C(0x40000000);
            for (unsigned w = 0U; w < 3U; ++w) CHECK(rf_refuses(machine, words[w]));
            db_destroy(machine);
        }
    }
    return 0;
}

/* Case: the diagnostic profile refuses all 4,096 F words and the seven FPUL and FPSCR transfer words. */
static int test_diagnostic_sweep(void) {
    static const uint16_t transfers[7] = {UINT16_C(0x435A), UINT16_C(0x4356), UINT16_C(0x045A), UINT16_C(0x4452),
                                          UINT16_C(0x4366), UINT16_C(0x046A), UINT16_C(0x4462)};
    db_machine *machine = NULL;
    uint32_t word;
    CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK);
    for (unsigned k = 0U; k < 4096U + 7U; ++k) {
        uint8_t image[2];
        db_run_result result;
        word = k < 4096U ? UINT32_C(0xF000) + k : transfers[k - 4096U];
        put_word(image, 0U, (uint16_t)word);
        CHECK(db_load(machine, image, 2U, DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
        memcpy(saved_machine, machine, sizeof(*machine));
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
    }
    db_destroy(machine);
    return 0;
}

int main(void) {
    if (test_reset_state() != 0) return 1;
    if (test_rounding_modes() != 0) return 1;
    if (test_destination_field() != 0) return 1;
    if (test_register_view() != 0) return 1;
    if (test_access_faults() != 0) return 1;
    if (test_fpscr_writes() != 0) return 1;
    if (test_special_values() != 0) return 1;
    if (test_diagnostic_refuses() != 0) return 1;
    if (test_move_words() != 0) return 1;
    if (test_move_register() != 0) return 1;
    if (test_bank_switch() != 0) return 1;
    if (test_toggles() != 0) return 1;
    if (test_move_single_memory() != 0) return 1;
    if (test_move_single_faults() != 0) return 1;
    if (test_move_pair_registers() != 0) return 1;
    if (test_move_pair_memory() != 0) return 1;
    if (test_move_pair_faults() != 0) return 1;
    if (test_move_pair_devices() != 0) return 1;
    if (test_move_after_schg() != 0) return 1;
    if (test_move_diagnostic_refuses() != 0) return 1;
    if (test_transfer_words() != 0) return 1;
    if (test_fpul_transfers() != 0) return 1;
    if (test_fpscr_transfers() != 0) return 1;
    if (test_transfer_refusals_and_faults() != 0) return 1;
    if (test_stale_bits() != 0) return 1;
    if (test_operand_order() != 0) return 1;
    if (test_sub_and_mul_values() != 0) return 1;
    if (test_transfer_diagnostic_refuses() != 0) return 1;
    if (test_named_refusals() != 0) return 1;
    if (test_nonrow_f_words() != 0) return 1;
    if (test_pr_sweep() != 0) return 1;
    if (test_fd_policy() != 0) return 1;
    if (test_arithmetic_fpscr_recheck() != 0) return 1;
    if (test_diagnostic_sweep() != 0) return 1;
    puts("PASS: fpu_state reset, FPSCR writes and refusals, FMOV.S, FADD destination field, rounding modes, special values, FMOV forms, register pairs, bank switches, FPUL and FPSCR transfers, FSUB and FMUL, refused forms, PR and FD guards");
    return 0;
}
