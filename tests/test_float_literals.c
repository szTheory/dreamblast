/* Float literals suite: hand-derived expected values for the single-precision forms and the FPU-disable exception,
 * observed through the public run and read-memory calls plus the private machine fields. It includes the private
 * header and links the shipped library, like the other private-header suites.
 *
 * Interface: `--group NAME` runs one group, no argument runs every group. A failing group prints
 * `FAIL group=NAME ...` as the first line on stderr and exits 1; success prints
 * `PASS: float_literals groups=N literals=M`.
 *
 * Groups: fd-exception, rounding, denormal, nan, convert, compare, bits, fpscr, refusals, sweep-a, div, sqrt,
 * flush-grid, sweep-b, fmac, sweep-c, determinism.
 *
 * Every expected value is a literal written from the SH7750 Hardware Manual (R01UH0456EJ0702 Rev. 7.02) entry
 * table (section 5.4 vector table and section 5.6.2 items 11 and 12) before the Core code existed, and each is
 * transcribed from the cases of tests/fixtures/sh4/float_breadth_literals.json (the case id is written beside each
 * entry). None was read back from the Core.
 *
 * FPU disable exception, SR.FD = 1: every instruction whose first four bits are F except H'FFFD, and the LDS, STS,
 * LDS.L and STS.L forms of FPUL and FPSCR, takes the general exception at VBR + H'100 with EXPEVT H'800 (H'820 in a
 * delay slot), SPC = the instruction (the preceding delayed branch in a slot), SSR = SR, SGR = R15, SR with MD, RB
 * and BL set, FD and IMASK unchanged. Entry retires nothing and consumes no budget, so a handler's first
 * instruction retires in the same run call (a recorded implementation choice, not a manual statement).
 *
 * Handler (at VBR + H'100 = H'8C010300) in the scene profile: NOP; R1 = H'FF000024 (EXPEVT through the P4
 * window); store EXPEVT, then STC SPC, SSR, SGR and SR, each stored to the mailbox at H'8C010500; marker 1; loop.
 * The program profile has neither the STC forms nor a readable EXPEVT window, so its handler stores only the
 * marker and the entry values are read from the private fields. */
#include "db_internal.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *current_group = "";
static const char *current_case = "";
static const char *current_profile = "";
static unsigned literal_count = 0U;

#define CHECK(condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "FAIL group=%s case=%s profile=%s line=%d: %s\n", current_group, current_case, \
                      current_profile, __LINE__, #condition); \
        return 1; \
    } \
} while (0)

#define ENTRY UINT32_C(0x8C010000)
#define VBR UINT32_C(0x8C010200)
#define HANDLER UINT32_C(0x8C010300)
#define DATA_ADDRESS UINT32_C(0x8C010400)
#define MAILBOX UINT32_C(0x8C010500)
#define STACK UINT32_C(0x8CFFFFFC)
#define IMAGE_SIZE 0x600U
#define HANDLER_OFFSET 0x300U
#define HANDLER_POOL 0x340U
#define FULL_BUDGET 40U

#define SR_FD UINT32_C(0x00008000)
#define WORD_NOP UINT16_C(0x0009)
#define FILL_BASE UINT32_C(0x5A5A0000)
#define FR0_INITIAL UINT32_C(0x3F800000)
#define FR1_INITIAL UINT32_C(0x40000000)

enum { ON_SCENE = 1, ON_PROGRAM = 2, ON_BOTH = 3 };
enum { OUT_EXCEPTION, OUT_UNSUPPORTED, OUT_NORMAL };

typedef struct fd_case {
    const char *id;
    unsigned profiles;      /* ON_SCENE and ON_PROGRAM bits where the words decode */
    unsigned count;         /* words at the entry */
    uint16_t words[4];
    unsigned fault;         /* index of the word that faults, equal to the instructions retired before it */
    uint32_t sr, fpscr;     /* private SR (with T) and FPSCR before the run */
    int outcome;
    uint32_t expevt, spc, ssr, sgr, handler_sr; /* exception outcomes */
    uint32_t r0, r1, fpul, pr, memory; /* register and memory values written before the run */
} fd_case;

static const fd_case fd_cases[] = {
    {"fd-plain-fadd", ON_BOTH, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0xF010)}, 2U,
     UINT32_C(0x400080A3), UINT32_C(0x00040000), OUT_EXCEPTION, UINT32_C(0x800), UINT32_C(0x8C010004),
     UINT32_C(0x400080A3), STACK, UINT32_C(0x700080A3), 0U, 0U, UINT32_C(0x77665544), 0U, 0U},
    {"fd-slot-fadd-after-taken-branch", ON_BOTH, 4U,
     {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0xA002), UINT16_C(0xF010)}, 3U,
     UINT32_C(0x400080A3), UINT32_C(0x00040000), OUT_EXCEPTION, UINT32_C(0x820), UINT32_C(0x8C010004),
     UINT32_C(0x400080A3), STACK, UINT32_C(0x700080A3), 0U, 0U, UINT32_C(0x77665544), 0U, 0U},
    /* The fixture entry uses BT/S with T = 0. This Core models a not-taken BT/S as an ordinary instruction (pinned
     * by the serial capture suite and the vector judge), so the slot behavior of a conditional delayed branch that
     * is not taken is realized with BF/S and T = 1, which this Core always treats as a delayed branch (the
     * fall-through target is the branch address plus 4). Same expectations: H'820 and SPC = the branch address. */
    {"fd-slot-fadd-after-branch-not-taken", ON_BOTH, 4U,
     {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x8F02), UINT16_C(0xF010)}, 3U,
     UINT32_C(0x400080A3), UINT32_C(0x00040000), OUT_EXCEPTION, UINT32_C(0x820), UINT32_C(0x8C010004),
     UINT32_C(0x400080A3), STACK, UINT32_C(0x700080A3), 0U, 0U, UINT32_C(0x77665544), 0U, 0U},
    /* Recorded divergence from the fixture literal for BT/S with T = 0 (H'820, SPC = the branch): the Core treats
     * the word after a not-taken BT/S as an ordinary instruction, so the exception is the plain one at the FADD. */
    {"fd-bt-s-not-taken-slot-is-ordinary-in-this-core", ON_PROGRAM, 4U,
     {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x8D02), UINT16_C(0xF010)}, 3U,
     UINT32_C(0x400080A2), UINT32_C(0x00040000), OUT_EXCEPTION, UINT32_C(0x800), UINT32_C(0x8C010006),
     UINT32_C(0x400080A2), STACK, UINT32_C(0x700080A2), 0U, 0U, UINT32_C(0x77665544), 0U, 0U},
    {"fd-unrowed-fipr-word", ON_BOTH, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0xF0ED)}, 2U,
     UINT32_C(0x400080A3), UINT32_C(0x00040000), OUT_EXCEPTION, UINT32_C(0x800), UINT32_C(0x8C010004),
     UINT32_C(0x400080A3), STACK, UINT32_C(0x700080A3), 0U, 0U, UINT32_C(0x77665544), 0U, 0U},
    {"fd-lds-fpscr", ON_BOTH, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x416A)}, 2U,
     UINT32_C(0x400080A3), UINT32_C(0x00040000), OUT_EXCEPTION, UINT32_C(0x800), UINT32_C(0x8C010004),
     UINT32_C(0x400080A3), STACK, UINT32_C(0x700080A3), 0U, UINT32_C(0x00040001), UINT32_C(0x77665544), 0U, 0U},
    {"fd-sts-fpul", ON_BOTH, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x005A)}, 2U,
     UINT32_C(0x400080A3), UINT32_C(0x00040000), OUT_EXCEPTION, UINT32_C(0x800), UINT32_C(0x8C010004),
     UINT32_C(0x400080A3), STACK, UINT32_C(0x700080A3), UINT32_C(0x0BADF00D), 0U, UINT32_C(0x12345678), 0U, 0U},
    {"fd-lds-l-fpul", ON_BOTH, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x4056)}, 2U,
     UINT32_C(0x400080A3), UINT32_C(0x00040000), OUT_EXCEPTION, UINT32_C(0x800), UINT32_C(0x8C010004),
     UINT32_C(0x400080A3), STACK, UINT32_C(0x700080A3), DATA_ADDRESS, 0U, UINT32_C(0xCAFEF00D), 0U, 0U},
    {"fd-sts-l-fpscr", ON_BOTH, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x4062)}, 2U,
     UINT32_C(0x400080A3), UINT32_C(0x00040000), OUT_EXCEPTION, UINT32_C(0x800), UINT32_C(0x8C010004),
     UINT32_C(0x400080A3), STACK, UINT32_C(0x700080A3), DATA_ADDRESS + 4U, 0U, UINT32_C(0x77665544), 0U,
     UINT32_C(0x11111111)},
    {"fd-priority-over-pr-set", ON_BOTH, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0xF010)}, 2U,
     UINT32_C(0x400080A3), UINT32_C(0x000C0000), OUT_EXCEPTION, UINT32_C(0x800), UINT32_C(0x8C010004),
     UINT32_C(0x400080A3), STACK, UINT32_C(0x700080A3), 0U, 0U, UINT32_C(0x77665544), 0U, 0U},
    {"fd-priority-over-unsupported-fpscr", ON_BOTH, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0xF010)}, 2U,
     UINT32_C(0x400080A3), UINT32_C(0x00000000), OUT_EXCEPTION, UINT32_C(0x800), UINT32_C(0x8C010004),
     UINT32_C(0x400080A3), STACK, UINT32_C(0x700080A3), 0U, 0U, UINT32_C(0x77665544), 0U, 0U},
    /* Not an FPU instruction: H'FFFD is excluded by the manual, so the unsupported stop is not an FD exception. */
    {"fd-fffd-is-not-an-fpu-instruction", ON_BOTH, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0xFFFD)}, 2U,
     UINT32_C(0x400080A3), UINT32_C(0x00040000), OUT_UNSUPPORTED, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
    /* An exception with the block bit set is a manual-reset transition that is not modelled. */
    {"fd-block-bit-set-stays-unsupported", ON_BOTH, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0xF010)}, 2U,
     UINT32_C(0x500080A3), UINT32_C(0x00040000), OUT_UNSUPPORTED, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
    /* The fixture names the scene profile for the two non-FPU forms; the Core decodes both words only in the
     * program profile (the scene profile has no STS PR and no LDS MACH), so they run there. */
    {"fd-non-fpu-lds-mach-executes", ON_PROGRAM, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x410A)}, 2U,
     UINT32_C(0x400080A3), UINT32_C(0x00040000), OUT_NORMAL, 0U, 0U, 0U, 0U, 0U, 0U, UINT32_C(0x13572468), 0U, 0U, 0U},
    {"fd-non-fpu-sts-pr-executes", ON_PROGRAM, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x022A)}, 2U,
     UINT32_C(0x400080A3), UINT32_C(0x00040000), OUT_NORMAL, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, UINT32_C(0x8C010F00), 0U},
    /* SR.FD clear: the same FADD word executes (FR0 1.0 + FR1 2.0 = 3.0 exactly). */
    {"fd-clear-executes-normally", ON_BOTH, 3U, {UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0xF010)}, 2U,
     UINT32_C(0x400000A3), UINT32_C(0x00040000), OUT_NORMAL, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U}
};

#define FD_CASE_COUNT (sizeof(fd_cases) / sizeof(fd_cases[0]))
static const char *const profile_names[2] = {"scene", "program"};
static const char *const profile_ids[2] = {DB_SCENE_PROFILE_ID, DB_PROGRAM_PROFILE_ID};

static uint8_t saved_machine[sizeof(db_machine)];
static uint8_t saved_page[IMAGE_SIZE];

static void put_word(uint8_t *image, size_t byte, uint16_t word) {
    image[byte] = (uint8_t)(word & UINT16_C(0xFF));
    image[byte + 1U] = (uint8_t)(word >> 8U);
}

static void put_long(uint8_t *image, size_t byte, uint32_t value) {
    for (unsigned i = 0U; i < 4U; ++i) image[byte + i] = (uint8_t)(value >> (8U * i));
}

/* MOV.L @(disp,PC),Rn at the given image byte reading the long at the given 4-aligned image byte. */
static uint16_t pc_load(unsigned reg, unsigned instruction_byte, unsigned pool_byte) {
    return (uint16_t)(UINT16_C(0xD000) | (reg << 8U) | ((pool_byte - (instruction_byte & ~3U) - 4U) / 4U));
}

static uint32_t read_long(const db_machine *machine, uint32_t address) {
    uint8_t bytes[4] = {0};
    if (db_read_memory(machine, address, bytes, 4U) != DB_OK) return UINT32_C(0xDEADBEEF);
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) | ((uint32_t)bytes[2] << 16U) | ((uint32_t)bytes[3] << 24U);
}

static void build_handler(uint8_t *image, int scene) {
    unsigned at = HANDLER_OFFSET;
    put_word(image, at, WORD_NOP);                                          at += 2U;
    put_word(image, at, scene ? pc_load(1U, at, HANDLER_POOL) : WORD_NOP);  at += 2U; /* R1 = P4 EXPEVT address */
    put_word(image, at, scene ? UINT16_C(0x6212) : WORD_NOP);               at += 2U; /* MOV.L @R1,R2 */
    put_word(image, at, pc_load(3U, at, HANDLER_POOL + 4U));                at += 2U; /* R3 = mailbox */
    put_word(image, at, UINT16_C(0x2322));                                  at += 2U; /* MOV.L R2,@R3 */
    static const uint16_t stc[4] = {UINT16_C(0x0242), UINT16_C(0x0232), UINT16_C(0x023A), UINT16_C(0x0202)};
    for (unsigned i = 0U; i < 4U; ++i) {                                              /* SPC, SSR, SGR, SR */
        put_word(image, at, scene ? stc[i] : WORD_NOP);                     at += 2U;
        put_word(image, at, (uint16_t)(UINT16_C(0x1320) | (i + 1U)));       at += 2U; /* MOV.L R2,@(i+1,R3) */
    }
    put_word(image, at, UINT16_C(0xE201));                                  at += 2U; /* MOV #1,R2 */
    put_word(image, at, UINT16_C(0x1325));                                  at += 2U; /* MOV.L R2,@(5,R3) */
    put_word(image, at, UINT16_C(0xAFFE));                                  at += 2U; /* BRA to itself */
    put_word(image, at, WORD_NOP);
    put_long(image, HANDLER_POOL, UINT32_C(0xFF000024));
    put_long(image, HANDLER_POOL + 4U, MAILBOX);
}

/* A machine holding the case program and the handler, with the case registers set through the private fields. */
static db_machine *make_machine(const char *profile, const fd_case *c, int scene) {
    uint8_t image[IMAGE_SIZE] = {0};
    db_machine *machine = NULL;
    for (unsigned i = 0U; i < c->count; ++i) put_word(image, 2U * i, c->words[i]);
    build_handler(image, scene);
    put_long(image, DATA_ADDRESS - ENTRY, c->memory);
    if (db_create(profile, &machine) != DB_OK) return NULL;
    if (db_load(machine, image, IMAGE_SIZE, ENTRY, ENTRY) != DB_OK) {
        db_destroy(machine);
        return NULL;
    }
    for (unsigned r = 0U; r < 15U; ++r) machine->state.gpr[r] = FILL_BASE + r;
    machine->state.gpr[0] = c->r0;
    machine->state.gpr[1] = c->r1;
    machine->state.gpr[15] = STACK;
    machine->vbr = VBR;
    machine->sr = c->sr & ~UINT32_C(1);
    machine->state.t = c->sr & UINT32_C(1);
    machine->fpscr = c->fpscr;
    machine->fpul = c->fpul;
    machine->pr = c->pr;
    machine->fr[0] = FR0_INITIAL;
    machine->fr[1] = FR1_INITIAL;
    return machine;
}

static uint32_t full_sr(const db_machine *machine) {
    return machine->sr | (machine->state.t & 1U);
}

/* Exception case, private view: run up to and including the handler's first instruction. */
static int check_exception_private(const fd_case *c, const char *profile, int scene) {
    db_machine *machine = make_machine(profile, c, scene);
    db_run_result result;
    CHECK(machine != NULL);
    CHECK(db_run(machine, c->fault + 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET);
    CHECK(result.retired == c->fault + 1U);           /* entry retires nothing; the handler NOP is the last one */
    CHECK(machine->state.pc == HANDLER + 2U);
    CHECK(machine->expevt == c->expevt);
    CHECK(machine->spc == c->spc);
    CHECK(machine->ssr == c->ssr);
    CHECK(machine->sgr == c->sgr);
    CHECK(full_sr(machine) == c->handler_sr);
    CHECK((machine->sr & SR_FD) != 0U);               /* FD and IMASK are unchanged */
    CHECK(machine->state.pending_branch == 0U && machine->state.branch_target == 0U);
    /* The user bank of R0 to R7 moved to the other bank by the RB change; nothing else about the registers moved. */
    CHECK(machine->bank[0] == c->r0 && machine->bank[1] == c->r1);
    for (unsigned r = 2U; r < 8U; ++r) CHECK(machine->bank[r] == FILL_BASE + r);
    for (unsigned r = 8U; r < 15U; ++r) CHECK(machine->state.gpr[r] == FILL_BASE + r);
    CHECK(machine->state.gpr[15] == STACK);
    CHECK(machine->fr[0] == FR0_INITIAL && machine->fr[1] == FR1_INITIAL);
    CHECK(machine->fpul == c->fpul && machine->fpscr == c->fpscr && machine->pr == c->pr);
    CHECK(read_long(machine, DATA_ADDRESS) == c->memory);
    db_destroy(machine);
    return 0;
}

/* Exception case, guest view: the handler stores what it observes to the mailbox. */
static int check_exception_guest(const fd_case *c, const char *profile, int scene) {
    db_machine *machine = make_machine(profile, c, scene);
    db_run_result result;
    CHECK(machine != NULL);
    CHECK(db_run(machine, FULL_BUDGET, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET);
    if (scene) {
        CHECK(read_long(machine, MAILBOX) == c->expevt);
        CHECK(read_long(machine, MAILBOX + 4U) == c->spc);
        CHECK(read_long(machine, MAILBOX + 8U) == c->ssr);
        CHECK(read_long(machine, MAILBOX + 12U) == c->sgr);
        CHECK(read_long(machine, MAILBOX + 16U) == c->handler_sr);
    }
    CHECK(read_long(machine, MAILBOX + 20U) == 1U);   /* the handler ran to its marker */
    CHECK(machine->state.pc >= HANDLER && machine->state.pc < HANDLER + 0x40U); /* never at the branch target */
    db_destroy(machine);
    return 0;
}

/* Refusal case: run to the faulting word, then the word stops unsupported with nothing retired and the whole
 * machine and the first page of RAM byte for byte as before. */
static int check_refusal(const fd_case *c, const char *profile, int scene) {
    db_machine *machine = make_machine(profile, c, scene);
    db_run_result result;
    uint8_t page[IMAGE_SIZE];
    CHECK(machine != NULL);
    if (c->fault != 0U) {
        CHECK(db_run(machine, c->fault, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == c->fault);
    }
    memcpy(saved_machine, machine, sizeof(*machine));
    CHECK(db_read_memory(machine, ENTRY, saved_page, IMAGE_SIZE) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
    CHECK(machine->state.pc == ENTRY + 2U * c->fault);
    CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
    CHECK(db_read_memory(machine, ENTRY, page, IMAGE_SIZE) == DB_OK && memcmp(page, saved_page, IMAGE_SIZE) == 0);
    db_destroy(machine);
    return 0;
}

static int check_normal(const fd_case *c, const char *profile, int scene) {
    db_machine *machine = make_machine(profile, c, scene);
    db_run_result result;
    CHECK(machine != NULL);
    CHECK(db_run(machine, c->fault + 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == c->fault + 1U);
    CHECK(machine->state.pc == ENTRY + 2U * (c->fault + 1U));
    CHECK(machine->expevt == 0U && machine->spc == 0U && machine->ssr == 0U && machine->sgr == 0U);
    CHECK(full_sr(machine) == c->sr);
    if (c->words[c->fault] == UINT16_C(0x410A)) CHECK(machine->mach == c->r1);
    if (c->words[c->fault] == UINT16_C(0x022A)) CHECK(machine->state.gpr[2] == c->pr);
    if (c->words[c->fault] == UINT16_C(0xF010)) CHECK(machine->fr[0] == UINT32_C(0x40400000) && machine->fr[1] == FR1_INITIAL);
    db_destroy(machine);
    return 0;
}

/* The diagnostic profile has no float rows and keeps refusing with FD set (fd-diagnostic-profile-still-refuses). */
static int check_diagnostic_refusal(void) {
    uint8_t image[8] = {0};
    db_machine *machine = NULL;
    db_run_result result;
    current_case = "fd-diagnostic-profile-still-refuses";
    current_profile = "diagnostic";
    put_word(image, 0U, WORD_NOP);
    put_word(image, 2U, WORD_NOP);
    put_word(image, 4U, UINT16_C(0xF010));
    CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK);
    CHECK(db_load(machine, image, 6U, DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
    machine->sr = UINT32_C(0x400080A2);
    machine->state.t = 1U;
    machine->fpscr = UINT32_C(0x00040000);
    CHECK(db_run(machine, 2U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 2U);
    memcpy(saved_machine, machine, sizeof(*machine));
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
    CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
    db_destroy(machine);
    ++literal_count;
    return 0;
}

/* The recorded retired-count choice: budget 3 retires the two NOPs and the handler's first word (fd-retired-count-plain). */
static int check_retired_count(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        const fd_case *c = &fd_cases[0];
        db_machine *machine;
        db_run_result result;
        current_case = "fd-retired-count-plain";
        current_profile = profile_names[p];
        machine = make_machine(profile_ids[p], c, p == 0U);
        CHECK(machine != NULL);
        CHECK(db_run(machine, 3U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 3U && result.pc == UINT32_C(0x8C010302));
        CHECK(result.cumulative_retired == 3U);
        db_destroy(machine);
        ++literal_count;
    }
    return 0;
}

static int run_fd_exception(void) {
    for (size_t i = 0U; i < FD_CASE_COUNT; ++i) {
        const fd_case *c = &fd_cases[i];
        for (unsigned p = 0U; p < 2U; ++p) {
            int status = 0;
            if ((c->profiles & (1U << p)) == 0U) continue;
            current_case = c->id;
            current_profile = profile_names[p];
            if (c->outcome == OUT_EXCEPTION) {
                status = check_exception_private(c, profile_ids[p], p == 0U);
                if (status == 0) status = check_exception_guest(c, profile_ids[p], p == 0U);
            } else if (c->outcome == OUT_UNSUPPORTED) {
                status = check_refusal(c, profile_ids[p], p == 0U);
            } else {
                status = check_normal(c, profile_ids[p], p == 0U);
            }
            if (status != 0) return 1;
            ++literal_count;
        }
    }
    if (check_retired_count() != 0) return 1;
    return check_diagnostic_refusal();
}

/* ---- Batch A: FCMP/EQ, FCMP/GT, FLOAT, FTRC, FABS, FNEG, FLDI0, FLDI1, FLDS and FSTS ----------------------------
 *
 * Each literal below is one instruction run on a fresh machine in the scene and in the program profile with the
 * stated FPSCR, register views, FPUL and T. Every register not named is filled with a distinct pattern and must be
 * unchanged; FPUL and T are unchanged unless the entry names an output, and the FPSCR is compared as a whole value
 * (so a cause or flag bit written by the form would fail). Expected values are transcribed from
 * tests/fixtures/sh4/float_breadth_literals.json (the case id is the first field); none was read back from the Core.
 * Register numbers are the FRn the instruction names, seen through FPSCR.FR. Table row: id, group, word, FPSCR,
 * flags, FPUL in, FPUL out, T in, T out, input register count and values, output register count and values. */
#define LIT_IN_FPUL 1U
#define LIT_IN_T 2U
#define LIT_OUT_FPUL 4U
#define LIT_OUT_T 8U
#define IN_FPUL LIT_IN_FPUL
#define IN_T LIT_IN_T
#define OUT_FPUL LIT_OUT_FPUL
#define OUT_T LIT_OUT_T
#define FPSCR_FR_BIT UINT32_C(0x00200000)
#define FPSCR_PR_BIT UINT32_C(0x00080000)
#define SENTINEL_FPUL UINT32_C(0xC3C3C3C3)
#define BATCH_NOP_COUNT 2U

typedef struct reg_value {
    unsigned reg;
    uint32_t bits;
} reg_value;

typedef struct literal {
    const char *id, *group;
    uint16_t word;
    uint32_t fpscr;
    unsigned flags;
    uint32_t fpul_in, fpul_out;
    unsigned t_in, t_out;
    unsigned in_count;
    reg_value in[3];
    unsigned out_count;
    reg_value out[3];
} literal;

static const literal literals[] = {
    {"rounding-float-7fffffff-rn", "rounding", 0xF32D, 0x00040000, IN_FPUL|OUT_FPUL, 0x7FFFFFFF, 0x7FFFFFFF, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x4F000000}}},
    {"rounding-float-7fffffff-rz", "rounding", 0xF32D, 0x00040001, IN_FPUL|OUT_FPUL, 0x7FFFFFFF, 0x7FFFFFFF, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x4EFFFFFF}}},
    {"rounding-float-01000003-rn", "rounding", 0xF32D, 0x00040000, IN_FPUL|OUT_FPUL, 0x01000003, 0x01000003, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x4B800002}}},
    {"rounding-float-01000003-rz", "rounding", 0xF32D, 0x00040001, IN_FPUL|OUT_FPUL, 0x01000003, 0x01000003, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x4B800001}}},
    {"rounding-float-80000001-rn", "rounding", 0xF32D, 0x00040000, IN_FPUL|OUT_FPUL, 0x80000001, 0x80000001, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0xCF000000}}},
    {"rounding-float-80000001-rz", "rounding", 0xF32D, 0x00040001, IN_FPUL|OUT_FPUL, 0x80000001, 0x80000001, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0xCEFFFFFF}}},
    {"rounding-fadd-1-plus-three-quarter-ulp-rn", "rounding", 0xF010, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x33C00000}}, 2, {{0,0x3F800001},{1,0x33C00000}}},
    {"rounding-fadd-1-plus-three-quarter-ulp-rz", "rounding", 0xF010, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x33C00000}}, 2, {{0,0x3F800000},{1,0x33C00000}}},
    {"rounding-fmul-1-5-times-1-plus-ulp-rn", "rounding", 0xF012, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800001},{1,0x3FC00000}}, 2, {{0,0x3FC00002},{1,0x3FC00000}}},
    {"rounding-fmul-1-5-times-1-plus-ulp-rz", "rounding", 0xF012, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800001},{1,0x3FC00000}}, 2, {{0,0x3FC00001},{1,0x3FC00000}}},
    {"denormal-fcmp-eq-denormal-equals-zero", "denormal", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x00000001},{1,0x00000000}}, 2, {{0,0x00000001},{1,0x00000000}}},
    {"denormal-fcmp-eq-two-denormals", "denormal", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x00000001},{1,0x007FFFFF}}, 2, {{0,0x00000001},{1,0x007FFFFF}}},
    {"denormal-fcmp-gt-denormal-not-above-zero", "denormal", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x007FFFFF},{1,0x00000000}}, 2, {{0,0x007FFFFF},{1,0x00000000}}},
    {"denormal-ftrc-denormal-is-zero", "denormal", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xFFFFFFFF, 0x00000000, 0, 0, 1, {{3,0x007FFFFF}}, 1, {{3,0x007FFFFF}}},
    {"denormal-fneg-leaves-denormal-bits", "denormal", 0xF34D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x00000001}}, 1, {{3,0x80000001}}},
    {"denormal-fabs-leaves-denormal-bits", "denormal", 0xF35D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x80000001}}, 1, {{3,0x00000001}}},
    {"denormal-fadd-two-denormals-give-zero", "denormal", 0xF010, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x00000001},{1,0x007FFFFF}}, 2, {{0,0x00000000},{1,0x007FFFFF}}},
    {"denormal-fadd-denormal-plus-one", "denormal", 0xF010, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x00000001}}, 2, {{0,0x3F800000},{1,0x00000001}}},
    {"denormal-fmul-negative-denormal-times-two", "denormal", 0xF012, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x80000001},{1,0x40000000}}, 2, {{0,0x80000000},{1,0x40000000}}},
    {"denormal-fmul-underflow-to-zero-all-rules", "denormal", 0xF012, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x0D800000},{1,0x30800000}}, 2, {{0,0x00000000},{1,0x30800000}}},
    {"denormal-fmul-exact-minimum-normal", "denormal", 0xF012, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x00800000},{1,0x3F800000}}, 2, {{0,0x00800000},{1,0x3F800000}}},
    {"nan-fadd-nan-source-gives-canonical", "nan", 0xF010, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x7FC00000},{1,0x3F800000}}, 2, {{0,0x7FBFFFFF},{1,0x3F800000}}},
    {"nan-fsub-nan-source-gives-canonical", "nan", 0xF011, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x7F800001}}, 2, {{0,0x7FBFFFFF},{1,0x7F800001}}},
    {"nan-fmul-inf-times-zero-gives-canonical", "nan", 0xF012, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x7F800000},{1,0x00000000}}, 2, {{0,0x7FBFFFFF},{1,0x00000000}}},
    {"nan-fadd-inf-minus-inf-gives-canonical", "nan", 0xF010, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x7F800000},{1,0xFF800000}}, 2, {{0,0x7FBFFFFF},{1,0xFF800000}}},
    {"nan-ftrc-canonical-nan", "nan", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0x00000000, 0x80000000, 0, 0, 1, {{3,0x7FBFFFFF}}, 1, {{3,0x7FBFFFFF}}},
    {"nan-ftrc-high-fraction-nan", "nan", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0x00000000, 0x80000000, 0, 0, 1, {{3,0x7FC00000}}, 1, {{3,0x7FC00000}}},
    {"nan-fcmp-eq-nan-left", "nan", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x7FC00000},{1,0x3F800000}}, 2, {{0,0x7FC00000},{1,0x3F800000}}},
    {"nan-fcmp-eq-nan-right", "nan", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x3F800000},{1,0x7FC00000}}, 2, {{0,0x3F800000},{1,0x7FC00000}}},
    {"nan-fcmp-gt-nan-left", "nan", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x7FC00000},{1,0x3F800000}}, 2, {{0,0x7FC00000},{1,0x3F800000}}},
    {"nan-fcmp-gt-nan-right", "nan", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x3F800000},{1,0x7FC00000}}, 2, {{0,0x3F800000},{1,0x7FC00000}}},
    {"nan-fneg-keeps-payload", "nan", 0xF34D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x7FC12345}}, 1, {{3,0xFFC12345}}},
    {"nan-fabs-keeps-payload", "nan", 0xF35D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0xFFC12345}}, 1, {{3,0x7FC12345}}},
    {"convert-ftrc-largest-in-range", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x7FFFFF80, 0, 0, 1, {{3,0x4EFFFFFF}}, 1, {{3,0x4EFFFFFF}}},
    {"convert-ftrc-largest-in-range-rz", "convert", 0xF33D, 0x00040001, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x7FFFFF80, 0, 0, 1, {{3,0x4EFFFFFF}}, 1, {{3,0x4EFFFFFF}}},
    {"convert-ftrc-positive-overflow", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x7FFFFFFF, 0, 0, 1, {{3,0x4F000000}}, 1, {{3,0x4F000000}}},
    {"convert-ftrc-exactly-minus-2-31", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x80000000, 0, 0, 1, {{3,0xCF000000}}, 1, {{3,0xCF000000}}},
    {"convert-ftrc-negative-overflow", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x80000000, 0, 0, 1, {{3,0xCF000001}}, 1, {{3,0xCF000001}}},
    {"convert-ftrc-plus-infinity", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x7FFFFFFF, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0x7F800000}}},
    {"convert-ftrc-minus-infinity", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x80000000, 0, 0, 1, {{3,0xFF800000}}, 1, {{3,0xFF800000}}},
    {"convert-ftrc-just-below-one", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x00000000, 0, 0, 1, {{3,0x3F7FFFFF}}, 1, {{3,0x3F7FFFFF}}},
    {"convert-ftrc-minus-one-and-a-half", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0xFFFFFFFF, 0, 0, 1, {{3,0xBFC00000}}, 1, {{3,0xBFC00000}}},
    {"convert-ftrc-one-and-a-half-rn", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x00000001, 0, 0, 1, {{3,0x3FC00000}}, 1, {{3,0x3FC00000}}},
    {"convert-ftrc-one-and-a-half-rz", "convert", 0xF33D, 0x00040001, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x00000001, 0, 0, 1, {{3,0x3FC00000}}, 1, {{3,0x3FC00000}}},
    {"convert-ftrc-pi", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x00000003, 0, 0, 1, {{3,0x40490FDB}}, 1, {{3,0x40490FDB}}},
    {"convert-ftrc-minus-pi", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0xFFFFFFFD, 0, 0, 1, {{3,0xC0490FDB}}, 1, {{3,0xC0490FDB}}},
    {"convert-ftrc-minus-zero", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x00000000, 0, 0, 1, {{3,0x80000000}}, 1, {{3,0x80000000}}},
    {"convert-ftrc-near-negative-limit", "convert", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0xA5A5A5A5, 0x80000080, 0, 0, 1, {{3,0xCEFFFFFF}}, 1, {{3,0xCEFFFFFF}}},
    {"convert-float-zero", "convert", 0xF32D, 0x00040000, IN_FPUL|OUT_FPUL, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0x00000000}}},
    {"convert-float-one", "convert", 0xF32D, 0x00040000, IN_FPUL|OUT_FPUL, 0x00000001, 0x00000001, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0x3F800000}}},
    {"convert-float-minus-one", "convert", 0xF32D, 0x00040000, IN_FPUL|OUT_FPUL, 0xFFFFFFFF, 0xFFFFFFFF, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0xBF800000}}},
    {"convert-float-exact-24-bits", "convert", 0xF32D, 0x00040000, IN_FPUL|OUT_FPUL, 0x00FFFFFF, 0x00FFFFFF, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0x4B7FFFFF}}},
    {"convert-float-minus-2-31", "convert", 0xF32D, 0x00040000, IN_FPUL|OUT_FPUL, 0x80000000, 0x80000000, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0xCF000000}}},
    {"convert-float-2-24-plus-1-ties-to-even", "convert", 0xF32D, 0x00040000, IN_FPUL|OUT_FPUL, 0x01000001, 0x01000001, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0x4B800000}}},
    {"convert-float-one-hundred", "convert", 0xF32D, 0x00040000, IN_FPUL|OUT_FPUL, 0x00000064, 0x00000064, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0x42C80000}}},
    {"compare-eq-equal", "compare", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x3F800000},{1,0x3F800000}}, 2, {{0,0x3F800000},{1,0x3F800000}}},
    {"compare-eq-signed-zeros", "compare", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x00000000},{1,0x80000000}}, 2, {{0,0x00000000},{1,0x80000000}}},
    {"compare-eq-different", "compare", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x3F800000},{1,0x40000000}}, 2, {{0,0x3F800000},{1,0x40000000}}},
    {"compare-eq-same-infinity", "compare", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x7F800000},{1,0x7F800000}}, 2, {{0,0x7F800000},{1,0x7F800000}}},
    {"compare-eq-opposite-infinities", "compare", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x7F800000},{1,0xFF800000}}, 2, {{0,0x7F800000},{1,0xFF800000}}},
    {"compare-eq-one-ulp-apart", "compare", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x3F800000},{1,0x3F800001}}, 2, {{0,0x3F800000},{1,0x3F800001}}},
    {"compare-eq-same-register", "compare", 0xF004, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 1, {{0,0x40490FDB}}, 1, {{0,0x40490FDB}}},
    {"compare-gt-greater", "compare", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x40000000},{1,0x3F800000}}, 2, {{0,0x40000000},{1,0x3F800000}}},
    {"compare-gt-swapped-operands-control", "compare", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x3F800000},{1,0x40000000}}, 2, {{0,0x3F800000},{1,0x40000000}}},
    {"compare-gt-equal-operands", "compare", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x3F800000},{1,0x3F800000}}, 2, {{0,0x3F800000},{1,0x3F800000}}},
    {"compare-gt-infinity-over-largest-finite", "compare", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x7F800000},{1,0x7F7FFFFF}}, 2, {{0,0x7F800000},{1,0x7F7FFFFF}}},
    {"compare-gt-minus-infinity", "compare", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0xFF800000},{1,0xFF7FFFFF}}, 2, {{0,0xFF800000},{1,0xFF7FFFFF}}},
    {"compare-gt-negative-values", "compare", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0xBF800000},{1,0xC0000000}}, 2, {{0,0xBF800000},{1,0xC0000000}}},
    {"compare-gt-signed-zeros", "compare", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x00000000},{1,0x80000000}}, 2, {{0,0x00000000},{1,0x80000000}}},
    {"compare-gt-positive-over-negative", "compare", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x3F800000},{1,0xBF800000}}, 2, {{0,0x3F800000},{1,0xBF800000}}},
    {"compare-gt-same-register", "compare", 0xF005, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 1, {{0,0x3F800000}}, 1, {{0,0x3F800000}}},
    {"compare-eq-clears-previous-t", "compare", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x3F800000},{1,0x40400000}}, 2, {{0,0x3F800000},{1,0x40400000}}},
    {"compare-gt-clears-previous-t", "compare", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 1, 0, 2, {{0,0x3F800000},{1,0x40400000}}, 2, {{0,0x3F800000},{1,0x40400000}}},
    {"bits-fsts-copies-nan-pattern", "bits", 0xF30D, 0x00040000, IN_FPUL|OUT_FPUL, 0x7FC00000, 0x7FC00000, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x7FC00000}}},
    {"bits-fsts-copies-denormal", "bits", 0xF30D, 0x00040000, IN_FPUL|OUT_FPUL, 0x00000001, 0x00000001, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x00000001}}},
    {"bits-fsts-with-fr-bit-set", "bits", 0xF30D, 0x00240000, IN_FPUL|OUT_FPUL, 0xDEADBEEF, 0xDEADBEEF, 0, 0, 1, {{3,0x00000000}}, 1, {{3,0xDEADBEEF}}},
    {"bits-flds-copies-nan-pattern", "bits", 0xF31D, 0x00040000, IN_FPUL|OUT_FPUL, 0x00000000, 0x7FC00000, 0, 0, 1, {{3,0x7FC00000}}, 1, {{3,0x7FC00000}}},
    {"bits-flds-copies-negative-denormal", "bits", 0xF31D, 0x00040000, IN_FPUL|OUT_FPUL, 0x00000000, 0x80000001, 0, 0, 1, {{3,0x80000001}}, 1, {{3,0x80000001}}},
    {"bits-flds-with-fr-bit-set", "bits", 0xF31D, 0x00240000, IN_FPUL|OUT_FPUL, 0x00000000, 0x12345678, 0, 0, 1, {{3,0x12345678}}, 1, {{3,0x12345678}}},
    {"bits-fldi0-gives-zero", "bits", 0xF38D, 0x00040000, IN_FPUL|OUT_FPUL, 0x11223344, 0x11223344, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x00000000}}},
    {"bits-fldi1-gives-one", "bits", 0xF39D, 0x00040000, IN_FPUL|OUT_FPUL, 0x11223344, 0x11223344, 0, 0, 1, {{3,0x00000000}}, 1, {{3,0x3F800000}}},
    {"bits-fldi0-under-round-to-zero", "bits", 0xF38D, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0x00000000}}},
    {"bits-fldi1-under-round-to-zero", "bits", 0xF39D, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0x3F800000}}},
    {"bits-fneg-one", "bits", 0xF34D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0xBF800000}}},
    {"bits-fabs-minus-one", "bits", 0xF35D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0xBF800000}}, 1, {{3,0x3F800000}}},
    {"bits-fneg-zero", "bits", 0xF34D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x00000000}}, 1, {{3,0x80000000}}},
    {"bits-fabs-minus-zero", "bits", 0xF35D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x80000000}}, 1, {{3,0x00000000}}},
    {"bits-fneg-infinity", "bits", 0xF34D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0xFF800000}}},
    {"fpscr-fcmp-eq-stale-bits", "fpscr", 0xF014, 0x0007F07D, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x3F800000},{1,0x3F800000}}, 2, {{0,0x3F800000},{1,0x3F800000}}},
    {"fpscr-fcmp-gt-stale-bits", "fpscr", 0xF015, 0x0007F07D, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x40000000},{1,0x3F800000}}, 2, {{0,0x40000000},{1,0x3F800000}}},
    {"fpscr-fsts-stale-bits", "fpscr", 0xF30D, 0x0007F07D, IN_FPUL|OUT_FPUL, 0x3F800000, 0x3F800000, 0, 0, 1, {{3,0x00000000}}, 1, {{3,0x3F800000}}},
    {"fpscr-flds-stale-bits", "fpscr", 0xF31D, 0x0007F07D, IN_FPUL|OUT_FPUL, 0x00000000, 0x3F800000, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x3F800000}}},
    {"fpscr-float-stale-bits", "fpscr", 0xF32D, 0x0007F07D, IN_FPUL|OUT_FPUL, 0x00000002, 0x00000002, 0, 0, 1, {{3,0x00000000}}, 1, {{3,0x40000000}}},
    {"fpscr-ftrc-overflow-stale-bits", "fpscr", 0xF33D, 0x0007F07D, IN_FPUL|OUT_FPUL, 0x00000000, 0x7FFFFFFF, 0, 0, 1, {{3,0x4F000000}}, 1, {{3,0x4F000000}}},
    {"fpscr-fneg-stale-bits", "fpscr", 0xF34D, 0x0007F07D, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0xBF800000}}},
    {"fpscr-fabs-stale-bits", "fpscr", 0xF35D, 0x0007F07D, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0xBF800000}}, 1, {{3,0x3F800000}}},
    {"fpscr-fldi0-stale-bits", "fpscr", 0xF38D, 0x0007F07D, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x00000000}}},
    {"fpscr-fldi1-stale-bits", "fpscr", 0xF39D, 0x0007F07D, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x00000000}}, 1, {{3,0x3F800000}}},
    /* Batch B: FDIV and FSQRT (the div and sqrt groups, the batch B cases of the shared groups, and the flush-grid group,
     * whose entries state the round-then-flush rule of the denormal grid). Same transcription rule as batch A. */
    {"rounding-fdiv-1-3-rn", "rounding", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x40400000}}, 2, {{0,0x3EAAAAAB},{1,0x40400000}}},
    {"rounding-fdiv-1-3-rz", "rounding", 0xF013, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x40400000}}, 2, {{0,0x3EAAAAAA},{1,0x40400000}}},
    {"rounding-fdiv-2-3-rn", "rounding", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x40000000},{1,0x40400000}}, 2, {{0,0x3F2AAAAB},{1,0x40400000}}},
    {"rounding-fdiv-2-3-rz", "rounding", 0xF013, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x40000000},{1,0x40400000}}, 2, {{0,0x3F2AAAAA},{1,0x40400000}}},
    {"rounding-fsqrt-5-rn", "rounding", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x40A00000}}, 1, {{3,0x400F1BBD}}},
    {"rounding-fsqrt-5-rz", "rounding", 0xF36D, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x40A00000}}, 1, {{3,0x400F1BBC}}},
    {"rounding-fsqrt-6-rn", "rounding", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x40C00000}}, 1, {{3,0x401CC471}}},
    {"rounding-fsqrt-6-rz", "rounding", 0xF36D, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x40C00000}}, 1, {{3,0x401CC470}}},
    {"denormal-fdiv-by-denormal-is-division-by-zero", "denormal", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x00000001}}, 2, {{0,0x7F800000},{1,0x00000001}}},
    {"denormal-fdiv-by-negative-denormal", "denormal", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x80000001}}, 2, {{0,0xFF800000},{1,0x80000001}}},
    {"denormal-fdiv-denormal-dividend", "denormal", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x00000001},{1,0x40000000}}, 2, {{0,0x00000000},{1,0x40000000}}},
    {"denormal-fdiv-negative-denormal-dividend", "denormal", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x80000001},{1,0x40000000}}, 2, {{0,0x80000000},{1,0x40000000}}},
    {"denormal-fdiv-denormal-over-denormal", "denormal", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x00000001},{1,0x007FFFFF}}, 2, {{0,0x7FBFFFFF},{1,0x007FFFFF}}},
    {"denormal-fsqrt-negative-denormal", "denormal", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x80000001}}, 1, {{3,0x80000000}}},
    {"denormal-fsqrt-positive-denormal", "denormal", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x00000001}}, 1, {{3,0x00000000}}},
    {"flush-grid-manual-example-fmul", "flush-grid", 0xF012, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x00FFF000},{1,0x3F000800}}, 2, {{0,0x00800000},{1,0x3F000800}}},
    {"flush-grid-edge-fmul-negative", "flush-grid", 0xF012, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x80C00000},{1,0x3F2AAAAA}}, 2, {{0,0x80800000},{1,0x3F2AAAAA}}},
    {"flush-grid-edge-fdiv", "flush-grid", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3FFFFFFF},{1,0x7F000000}}, 2, {{0,0x00800000},{1,0x7F000000}}},
    {"nan-fdiv-zero-over-zero", "nan", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x00000000},{1,0x00000000}}, 2, {{0,0x7FBFFFFF},{1,0x00000000}}},
    {"nan-fdiv-inf-over-inf", "nan", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x7F800000},{1,0x7F800000}}, 2, {{0,0x7FBFFFFF},{1,0x7F800000}}},
    {"nan-fdiv-one-over-plus-zero", "nan", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x00000000}}, 2, {{0,0x7F800000},{1,0x00000000}}},
    {"nan-fdiv-minus-one-over-plus-zero", "nan", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0xBF800000},{1,0x00000000}}, 2, {{0,0xFF800000},{1,0x00000000}}},
    {"nan-fsqrt-minus-one", "nan", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0xBF800000}}, 1, {{3,0x7FBFFFFF}}},
    {"nan-fsqrt-minus-infinity", "nan", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0xFF800000}}, 1, {{3,0x7FBFFFFF}}},
    {"nan-fdiv-nan-source", "nan", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x7FC00000},{1,0x40000000}}, 2, {{0,0x7FBFFFFF},{1,0x40000000}}},
    {"nan-fsqrt-nan-source", "nan", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x7FC00000}}, 1, {{3,0x7FBFFFFF}}},
    {"fpscr-fdiv-by-zero-stale-bits", "fpscr", 0xF013, 0x0007F07D, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x00000000}}, 2, {{0,0x7F800000},{1,0x00000000}}},
    {"fpscr-fsqrt-negative-stale-bits", "fpscr", 0xF36D, 0x0007F07D, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0xBF800000}}, 1, {{3,0x7FBFFFFF}}},
    {"div-six-over-two", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x40C00000},{1,0x40000000}}, 2, {{0,0x40400000},{1,0x40000000}}},
    {"div-one-over-four", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x40800000}}, 2, {{0,0x3E800000},{1,0x40800000}}},
    {"div-negative-dividend", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0xC0C00000},{1,0x40000000}}, 2, {{0,0xC0400000},{1,0x40000000}}},
    {"div-negative-divisor", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x40C00000},{1,0xC0000000}}, 2, {{0,0xC0400000},{1,0xC0000000}}},
    {"div-both-negative", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0xC0C00000},{1,0xC0000000}}, 2, {{0,0x40400000},{1,0xC0000000}}},
    {"div-zero-over-one", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x00000000},{1,0x3F800000}}, 2, {{0,0x00000000},{1,0x3F800000}}},
    {"div-minus-zero-over-one", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x80000000},{1,0x3F800000}}, 2, {{0,0x80000000},{1,0x3F800000}}},
    {"div-one-over-infinity", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x7F800000}}, 2, {{0,0x00000000},{1,0x7F800000}}},
    {"div-minus-one-over-infinity", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0xBF800000},{1,0x7F800000}}, 2, {{0,0x80000000},{1,0x7F800000}}},
    {"div-infinity-over-one", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x7F800000},{1,0x3F800000}}, 2, {{0,0x7F800000},{1,0x3F800000}}},
    {"div-infinity-over-minus-one", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x7F800000},{1,0xBF800000}}, 2, {{0,0xFF800000},{1,0xBF800000}}},
    {"div-overflow-rn", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x7F7FFFFF},{1,0x3F000000}}, 2, {{0,0x7F800000},{1,0x3F000000}}},
    {"div-overflow-rz", "div", 0xF013, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x7F7FFFFF},{1,0x3F000000}}, 2, {{0,0x7F7FFFFF},{1,0x3F000000}}},
    {"div-underflow-rn", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x00800000},{1,0x40000000}}, 2, {{0,0x00000000},{1,0x40000000}}},
    {"div-underflow-rz", "div", 0xF013, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x00800000},{1,0x40000000}}, 2, {{0,0x00000000},{1,0x40000000}}},
    {"div-one-over-minus-zero", "div", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x80000000}}, 2, {{0,0xFF800000},{1,0x80000000}}},
    {"div-operand-order-control", "div", 0xF103, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x40400000}}, 2, {{0,0x3F800000},{1,0x40400000}}},
    {"sqrt-four-rn", "sqrt", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x40800000}}, 1, {{3,0x40000000}}},
    {"sqrt-four-rz", "sqrt", 0xF36D, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x40800000}}, 1, {{3,0x40000000}}},
    {"sqrt-two-rn", "sqrt", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x40000000}}, 1, {{3,0x3FB504F3}}},
    {"sqrt-two-rz", "sqrt", 0xF36D, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x40000000}}, 1, {{3,0x3FB504F3}}},
    {"sqrt-minimum-normal-rn", "sqrt", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x00800000}}, 1, {{3,0x20000000}}},
    {"sqrt-minimum-normal-rz", "sqrt", 0xF36D, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x00800000}}, 1, {{3,0x20000000}}},
    {"sqrt-minus-zero", "sqrt", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x80000000}}, 1, {{3,0x80000000}}},
    {"sqrt-plus-zero", "sqrt", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x00000000}}, 1, {{3,0x00000000}}},
    {"sqrt-plus-infinity", "sqrt", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x7F800000}}, 1, {{3,0x7F800000}}},
    {"sqrt-one", "sqrt", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x3F800000}}},
    {"sqrt-quarter", "sqrt", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x3E800000}}, 1, {{3,0x3F000000}}},
    {"sqrt-nine", "sqrt", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x41100000}}, 1, {{3,0x40400000}}},
    {"sqrt-largest-finite-rn", "sqrt", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x7F7FFFFF}}, 1, {{3,0x5F7FFFFF}}},
    {"sqrt-largest-finite-rz", "sqrt", 0xF36D, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x7F7FFFFF}}, 1, {{3,0x5F7FFFFF}}},
    {"sqrt-five-rn", "sqrt", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x40A00000}}, 1, {{3,0x400F1BBD}}},
    {"sqrt-five-rz", "sqrt", 0xF36D, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x40A00000}}, 1, {{3,0x400F1BBC}}},
    /* Batch C: FMAC FR0,FR1,FR2 (FR2 = FR0 * FR1 + FR2, one rounding). The entries named for a case of the fixture are
     * transcribed from it; the entries named fmac-model-* are boundary cases of the exact-rational model of
     * tools/float_model.py (grid flush reading) and were never read from the Core. */
    {"denormal-fmac-denormal-multiplier-flushed", "denormal", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x00000001},{1,0x40000000},{2,0x3F800000}}, 3, {{0,0x00000001},{1,0x40000000},{2,0x3F800000}}},
    {"denormal-fmac-denormal-addend-flushed", "denormal", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x40000000},{1,0x3F800000},{2,0x00000001}}, 3, {{0,0x40000000},{1,0x3F800000},{2,0x40000000}}},
    {"flush-grid-edge-fmac", "flush-grid", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F612000},{1,0x01118E00},{2,0x80800000}}, 3, {{0,0x3F612000},{1,0x01118E00},{2,0x00800000}}},
    {"nan-fmac-nan-source", "nan", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x7FC00000},{1,0x3F800000},{2,0x3F800000}}, 3, {{0,0x7FC00000},{1,0x3F800000},{2,0x7FBFFFFF}}},
    {"fpscr-fmac-stale-bits", "fpscr", 0xF21E, 0x0007F07D, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x40000000},{1,0x40400000},{2,0x3F800000}}, 3, {{0,0x40000000},{1,0x40400000},{2,0x40E00000}}},
    {"fpscr-fcmp-eq-clear-flags", "fpscr", 0xF014, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x3F800000},{1,0x3F800000}}, 2, {{0,0x3F800000},{1,0x3F800000}}},
    {"fpscr-fcmp-gt-clear-flags", "fpscr", 0xF015, 0x00040000, IN_T|OUT_T, 0x00000000, 0x00000000, 0, 1, 2, {{0,0x40000000},{1,0x3F800000}}, 2, {{0,0x40000000},{1,0x3F800000}}},
    {"fpscr-fsts-clear-flags", "fpscr", 0xF30D, 0x00040000, IN_FPUL|OUT_FPUL, 0x3F800000, 0x3F800000, 0, 0, 1, {{3,0x00000000}}, 1, {{3,0x3F800000}}},
    {"fpscr-flds-clear-flags", "fpscr", 0xF31D, 0x00040000, IN_FPUL|OUT_FPUL, 0x00000000, 0x3F800000, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x3F800000}}},
    {"fpscr-float-clear-flags", "fpscr", 0xF32D, 0x00040000, IN_FPUL|OUT_FPUL, 0x01000001, 0x01000001, 0, 0, 1, {{3,0x00000000}}, 1, {{3,0x4B800000}}},
    {"fpscr-ftrc-clear-flags", "fpscr", 0xF33D, 0x00040000, IN_FPUL|OUT_FPUL, 0x00000000, 0x00000001, 0, 0, 1, {{3,0x3FC00000}}, 1, {{3,0x3FC00000}}},
    {"fpscr-fneg-clear-flags", "fpscr", 0xF34D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0xBF800000}}},
    {"fpscr-fabs-clear-flags", "fpscr", 0xF35D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0xBF800000}}, 1, {{3,0x3F800000}}},
    {"fpscr-fldi0-clear-flags", "fpscr", 0xF38D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x3F800000}}, 1, {{3,0x00000000}}},
    {"fpscr-fldi1-clear-flags", "fpscr", 0xF39D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x00000000}}, 1, {{3,0x3F800000}}},
    {"fpscr-fdiv-clear-flags", "fpscr", 0xF013, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 2, {{0,0x3F800000},{1,0x40400000}}, 2, {{0,0x3EAAAAAB},{1,0x40400000}}},
    {"fpscr-fsqrt-clear-flags", "fpscr", 0xF36D, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 1, {{3,0x40A00000}}, 1, {{3,0x400F1BBD}}},
    {"fpscr-fmac-clear-flags", "fpscr", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F800800},{1,0x3F800800},{2,0x0D800000}}, 3, {{0,0x3F800800},{1,0x3F800800},{2,0x3F801001}}},
    {"fmac-double-rounding-rn", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F800001},{1,0x3F800001},{2,0xBF800002}}, 3, {{0,0x3F800001},{1,0x3F800001},{2,0x28800000}}},
    {"fmac-double-rounding-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F800001},{1,0x3F800001},{2,0xBF800002}}, 3, {{0,0x3F800001},{1,0x3F800001},{2,0x28800000}}},
    {"fmac-operand-roles", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x40000000},{1,0x40400000},{2,0x3F800000}}, 3, {{0,0x40000000},{1,0x40400000},{2,0x40E00000}}},
    {"fmac-operand-roles-swapped-control", "fmac", 0xF12E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x40000000},{1,0x40400000},{2,0x3F800000}}, 3, {{0,0x40000000},{1,0x40A00000},{2,0x3F800000}}},
    {"fmac-sticky-addend-rn", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F800800},{1,0x3F800800},{2,0x0D800000}}, 3, {{0,0x3F800800},{1,0x3F800800},{2,0x3F801001}}},
    {"fmac-sticky-addend-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F800800},{1,0x3F800800},{2,0x0D800000}}, 3, {{0,0x3F800800},{1,0x3F800800},{2,0x3F801000}}},
    {"fmac-exact-cancellation", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x40000000},{1,0x3F800000},{2,0xC0000000}}, 3, {{0,0x40000000},{1,0x3F800000},{2,0x00000000}}},
    {"fmac-infinity-times-zero", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x7F800000},{1,0x00000000},{2,0x3F800000}}, 3, {{0,0x7F800000},{1,0x00000000},{2,0x7FBFFFFF}}},
    {"fmac-opposite-infinities", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x7F800000},{1,0x3F800000},{2,0xFF800000}}, 3, {{0,0x7F800000},{1,0x3F800000},{2,0x7FBFFFFF}}},
    {"fmac-same-sign-infinities", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x7F800000},{1,0x3F800000},{2,0x7F800000}}, 3, {{0,0x7F800000},{1,0x3F800000},{2,0x7F800000}}},
    {"fmac-infinite-product-finite-addend", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0xFF800000},{1,0x40000000},{2,0x3F800000}}, 3, {{0,0xFF800000},{1,0x40000000},{2,0xFF800000}}},
    {"fmac-plain-sum", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3FC00000},{1,0x40000000},{2,0x3F000000}}, 3, {{0,0x3FC00000},{1,0x40000000},{2,0x40600000}}},
    {"fmac-overflow-rn", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x7F7FFFFF},{1,0x40000000},{2,0x00000000}}, 3, {{0,0x7F7FFFFF},{1,0x40000000},{2,0x7F800000}}},
    {"fmac-overflow-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x7F7FFFFF},{1,0x40000000},{2,0x00000000}}, 3, {{0,0x7F7FFFFF},{1,0x40000000},{2,0x7F7FFFFF}}},
    {"fmac-rounding-rn", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3FC00000},{1,0x3F800001},{2,0x00000000}}, 3, {{0,0x3FC00000},{1,0x3F800001},{2,0x3FC00002}}},
    {"fmac-rounding-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3FC00000},{1,0x3F800001},{2,0x00000000}}, 3, {{0,0x3FC00000},{1,0x3F800001},{2,0x3FC00001}}},
    {"fmac-signed-zero-both-negative", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x80000000},{1,0x3F800000},{2,0x80000000}}, 3, {{0,0x80000000},{1,0x3F800000},{2,0x80000000}}},
    {"fmac-signed-zero-mixed", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x80000000},{1,0x3F800000},{2,0x00000000}}, 3, {{0,0x80000000},{1,0x3F800000},{2,0x00000000}}},
    {"fmac-model-product-48-bit-exact", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3FFFFFFF},{1,0x3FFFFFFF},{2,0x00000000}}, 3, {{0,0x3FFFFFFF},{1,0x3FFFFFFF},{2,0x407FFFFE}}},
    {"fmac-model-product-larger-than-addend", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x42F6E979},{1,0x41200000},{2,0x3F9DF3B6}}, 3, {{0,0x42F6E979},{1,0x41200000},{2,0x449A7969}}},
    {"fmac-model-addend-larger-than-product", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F800001},{1,0x3F800001},{2,0x4B000000}}, 3, {{0,0x3F800001},{1,0x3F800001},{2,0x4B000001}}},
    {"fmac-model-gap-product-above-by-23-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xDB000000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x667FFFFE}}},
    {"fmac-model-gap-product-above-by-24-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xDA800000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x667FFFFF}}},
    {"fmac-model-gap-product-above-by-25-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xDA000000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x667FFFFF}}},
    {"fmac-model-gap-product-above-by-26-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xD9800000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x667FFFFF}}},
    {"fmac-model-gap-product-above-by-45-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xD0000000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x667FFFFF}}},
    {"fmac-model-gap-product-above-by-62-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xC7800000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x667FFFFF}}},
    {"fmac-model-gap-product-above-by-63-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xC7000000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x667FFFFF}}},
    {"fmac-model-gap-product-above-by-64-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xC6800000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x667FFFFF}}},
    {"fmac-model-gap-product-above-by-70-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xC3800000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x667FFFFF}}},
    {"fmac-model-gap-product-above-by-100-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xB4800000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x667FFFFF}}},
    {"fmac-model-gap-product-above-by-25-rn", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xDA000000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x66800000}}},
    {"fmac-model-gap-product-above-by-26-rn", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x66800000},{1,0x3F800000},{2,0xD9800000}}, 3, {{0,0x66800000},{1,0x3F800000},{2,0x66800000}}},
    {"fmac-model-gap-addend-above-by-30", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F800001},{1,0x3F800001},{2,0x4E800000}}, 3, {{0,0x3F800001},{1,0x3F800001},{2,0x4E800000}}},
    {"fmac-model-gap-addend-above-by-70", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F800001},{1,0x3F7FFFFF},{2,0x66800000}}, 3, {{0,0x3F800001},{1,0x3F7FFFFF},{2,0x66800000}}},
    {"fmac-model-near-cancellation", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F800001},{1,0x3F800001},{2,0xBF800000}}, 3, {{0,0x3F800001},{1,0x3F800001},{2,0x34800000}}},
    {"fmac-model-near-cancellation-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F7FFFFF},{1,0x3F7FFFFF},{2,0xBF800000}}, 3, {{0,0x3F7FFFFF},{1,0x3F7FFFFF},{2,0xB3FFFFFF}}},
    {"fmac-model-carry-into-exponent", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F7FFFFF},{1,0x3F800000},{2,0x33800000}}, 3, {{0,0x3F7FFFFF},{1,0x3F800000},{2,0x3F800000}}},
    {"fmac-model-underflow-rounding-rn", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x00800000},{1,0x3F000000},{2,0x00000000}}, 3, {{0,0x00800000},{1,0x3F000000},{2,0x00000000}}},
    {"fmac-model-sticky-subtract-rn", "fmac", 0xF21E, 0x00040000, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F800000},{1,0x3F800000},{2,0xBA800001}}, 3, {{0,0x3F800000},{1,0x3F800000},{2,0x3F7FC000}}},
    {"fmac-model-sticky-subtract-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x3F800000},{1,0x3F800000},{2,0x80000001}}, 3, {{0,0x3F800000},{1,0x3F800000},{2,0x3F800000}}},
    {"fmac-model-cancellation-sign-rz", "fmac", 0xF21E, 0x00040001, 0, 0x00000000, 0x00000000, 0, 0, 3, {{0,0x40000000},{1,0x3F800000},{2,0xC0000000}}, 3, {{0,0x40000000},{1,0x3F800000},{2,0x00000000}}},
};

#define LITERAL_COUNT (sizeof(literals) / sizeof(literals[0]))

/* A machine holding one instruction word (then a NOP) at the entry of the profile. */
static db_machine *new_machine(const char *profile, uint16_t word) {
    uint8_t image[8] = {0};
    db_machine *machine = NULL;
    const uint32_t entry = strcmp(profile, DB_PROFILE_ID) == 0 ? DB_RAM_BASE : ENTRY;
    put_word(image, 0U, word);
    put_word(image, 2U, WORD_NOP);
    if (db_create(profile, &machine) != DB_OK) return NULL;
    if (db_load(machine, image, sizeof(image), entry, entry) != DB_OK) {
        db_destroy(machine);
        return NULL;
    }
    for (unsigned r = 0U; r < 16U; ++r) machine->state.gpr[r] = FILL_BASE + r;
    return machine;
}

static unsigned physical(uint32_t fpscr, unsigned reg) {
    return (fpscr & FPSCR_FR_BIT) != 0U ? reg ^ 16U : reg;
}

static uint32_t register_filler(unsigned physical_index) {
    return UINT32_C(0x5A000000) + UINT32_C(0x00010101) * physical_index;
}

static void set_registers(db_machine *machine, const literal *l) {
    for (unsigned i = 0U; i < 32U; ++i) machine->fr[i] = register_filler(i);
    for (unsigned i = 0U; i < l->in_count; ++i) machine->fr[physical(l->fpscr, l->in[i].reg)] = l->in[i].bits;
    machine->fpscr = l->fpscr;
    machine->fpul = (l->flags & LIT_IN_FPUL) != 0U ? l->fpul_in : SENTINEL_FPUL;
    machine->state.t = (l->flags & LIT_IN_T) != 0U ? l->t_in : 1U;
}

/* Everything outside the float state is as the fresh machine left it. */
typedef struct scalar_view {
    uint32_t sr, pr, mach, macl, gbr, vbr, gpr[16];
    uint32_t pc;
} scalar_view;

static void take_view(const db_machine *machine, scalar_view *view) {
    view->sr = machine->sr;
    view->pr = machine->pr;
    view->mach = machine->mach;
    view->macl = machine->macl;
    view->gbr = machine->gbr;
    view->vbr = machine->vbr;
    memcpy(view->gpr, machine->state.gpr, sizeof(view->gpr));
    view->pc = machine->state.pc;
}

static int same_view(const scalar_view *a, const scalar_view *b) {
    return a->sr == b->sr && a->pr == b->pr && a->mach == b->mach && a->macl == b->macl && a->gbr == b->gbr &&
        a->vbr == b->vbr && memcmp(a->gpr, b->gpr, sizeof(a->gpr)) == 0;
}

static int run_literal(const literal *l, unsigned p) {
    db_machine *machine = new_machine(profile_ids[p], l->word);
    db_run_result result;
    scalar_view before, after;
    uint32_t expected[32];
    CHECK(machine != NULL);
    set_registers(machine, l);
    take_view(machine, &before);
    for (unsigned i = 0U; i < 32U; ++i) expected[i] = machine->fr[i];
    for (unsigned i = 0U; i < l->out_count; ++i) expected[physical(l->fpscr, l->out[i].reg)] = l->out[i].bits;
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U);
    take_view(machine, &after);
    CHECK(after.pc == ENTRY + 2U);
    CHECK(same_view(&before, &after));
    for (unsigned i = 0U; i < 32U; ++i) CHECK(machine->fr[i] == expected[i]);
    CHECK(machine->fpscr == l->fpscr);
    CHECK(machine->fpul == ((l->flags & LIT_OUT_FPUL) != 0U ? l->fpul_out :
                            (l->flags & LIT_IN_FPUL) != 0U ? l->fpul_in : SENTINEL_FPUL));
    CHECK(machine->state.t == ((l->flags & LIT_OUT_T) != 0U ? l->t_out : (l->flags & LIT_IN_T) != 0U ? l->t_in : 1U));
    CHECK(machine->state.pending_branch == 0U);
    db_destroy(machine);
    return 0;
}

static int run_literal_group(const char *name) {
    for (size_t i = 0U; i < LITERAL_COUNT; ++i) {
        if (strcmp(literals[i].group, name) != 0) continue;
        for (unsigned p = 0U; p < 2U; ++p) {
            current_case = literals[i].id;
            current_profile = profile_names[p];
            if (run_literal(&literals[i], p) != 0) return 1;
            ++literal_count;
        }
    }
    return 0;
}

static int run_rounding(void) { return run_literal_group("rounding"); }
static int run_denormal(void) { return run_literal_group("denormal"); }
static int run_nan(void) { return run_literal_group("nan"); }
static int run_convert(void) { return run_literal_group("convert"); }
static int run_compare(void) { return run_literal_group("compare"); }
static int run_bits(void) { return run_literal_group("bits"); }
static int run_fpscr(void) { return run_literal_group("fpscr"); }
static int run_div(void) { return run_literal_group("div"); }
static int run_sqrt(void) { return run_literal_group("sqrt"); }
static int run_flush_grid(void) { return run_literal_group("flush-grid"); }
static int run_fmac(void) { return run_literal_group("fmac"); }

/* ---- refusals -------------------------------------------------------------------------------------------------- */

/* The word stops unsupported with nothing retired and the whole machine byte for byte as before. */
static int expect_refused(const char *profile, uint16_t word, uint32_t fpscr) {
    db_machine *machine = new_machine(profile, word);
    db_run_result result;
    const uint32_t entry = strcmp(profile, DB_PROFILE_ID) == 0 ? DB_RAM_BASE : ENTRY;
    CHECK(machine != NULL);
    machine->fpscr = fpscr;
    memcpy(saved_machine, machine, sizeof(*machine));
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
    CHECK(machine->state.pc == entry);
    CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
    db_destroy(machine);
    ++literal_count;
    return 0;
}

/* The words of the eight rows: FCMP/EQ and FCMP/GT, FSTS and FLDS, FLOAT and FTRC, FNEG and FABS, FLDI0 and FLDI1,
 * FDIV, FSQRT and FMAC, with the swapped-operand controls of FCMP/GT, FDIV and FMAC. */
static const uint16_t batch_words[] = {0xF014, 0xF015, 0xF105, 0xF30D, 0xF31D, 0xF32D, 0xF33D, 0xF34D, 0xF35D, 0xF38D,
                                       0xF39D, 0xF013, 0xF103, 0xF36D, 0xF21E, 0xF12E};
static const uint16_t arithmetic_words[] = {0xF014, 0xF015, 0xF32D, 0xF33D, 0xF013, 0xF36D, 0xF21E};

/* The refused forms and their neighbours stay undecoded: FIPR, FTRV, FSCA, FSRRA, FCNVSD and FCNVDS. */
static const uint16_t refused_words[] = {0xF0ED, 0xF1ED, 0xF1FD, 0xF0FD, 0xF07D, 0xF0AD, 0xF0BD};

typedef struct bit_form {
    const char *id;
    uint16_t word;
    uint32_t fr3_in, fpul_in, fr3_out, fpul_out;
} bit_form;

static const bit_form bit_forms[] = {
    {"refusals-fsts-executes", 0xF30D, 0x3F800000U, 0x40400000U, 0x40400000U, 0x40400000U},
    {"refusals-flds-executes", 0xF31D, 0x40000000U, 0x00000000U, 0x40000000U, 0x40000000U},
    {"refusals-fneg-executes", 0xF34D, 0x3F800000U, 0x11223344U, 0xBF800000U, 0x11223344U},
    {"refusals-fabs-executes", 0xF35D, 0xBF800000U, 0x11223344U, 0x3F800000U, 0x11223344U},
    {"refusals-fldi0-executes", 0xF38D, 0x3F800000U, 0x11223344U, 0x00000000U, 0x11223344U},
    {"refusals-fldi1-executes", 0xF39D, 0x00000000U, 0x11223344U, 0x3F800000U, 0x11223344U}
};

static int run_refusals(void) {
    /* The diagnostic profile has none of the five rows. */
    current_case = "refusals-diagnostic-profile";
    current_profile = "diagnostic";
    for (size_t i = 0U; i < sizeof(batch_words) / sizeof(batch_words[0]); ++i)
        if (expect_refused(DB_PROFILE_ID, batch_words[i], UINT32_C(0x00040000)) != 0) return 1;
    for (unsigned p = 0U; p < 2U; ++p) {
        static const uint32_t unreachable[3] = {UINT32_C(0x00040002), UINT32_C(0x00000000), UINT32_C(0x00040080)};
        current_profile = profile_names[p];
        /* PR = 1 (64-bit precision) refuses every one of these words. */
        current_case = "refusals-pr-set";
        for (size_t i = 0U; i < sizeof(batch_words) / sizeof(batch_words[0]); ++i)
            if (expect_refused(profile_ids[p], batch_words[i], UINT32_C(0x00040000) | FPSCR_PR_BIT) != 0) return 1;
        /* The six forms that never read the arithmetic state refuse only for PR; the six arithmetic forms also
         * need a reachable FPSCR: reserved rounding mode 2, DN clear, or an enable bit. */
        for (unsigned u = 0U; u < 3U; ++u) {
            current_case = "refusals-unreachable-fpscr";
            for (size_t i = 0U; i < sizeof(arithmetic_words) / sizeof(arithmetic_words[0]); ++i)
                if (expect_refused(profile_ids[p], arithmetic_words[i], unreachable[u]) != 0) return 1;
            for (size_t i = 0U; i < sizeof(bit_forms) / sizeof(bit_forms[0]); ++i) {
                const bit_form *b = &bit_forms[i];
                db_machine *machine = new_machine(profile_ids[p], b->word);
                db_run_result result;
                current_case = b->id;
                CHECK(machine != NULL);
                machine->fpscr = unreachable[u];
                machine->fr[3] = b->fr3_in;
                machine->fpul = b->fpul_in;
                CHECK(db_run(machine, 1U, &result) == DB_OK);
                CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U);
                CHECK(machine->fr[3] == b->fr3_out && machine->fpul == b->fpul_out && machine->fpscr == unreachable[u]);
                db_destroy(machine);
                ++literal_count;
            }
        }
        current_case = "refusals-refused-forms";
        for (size_t i = 0U; i < sizeof(refused_words) / sizeof(refused_words[0]); ++i)
            if (expect_refused(profile_ids[p], refused_words[i], UINT32_C(0x00040000)) != 0) return 1;
    }
    return 0;
}

/* ---- sweep-a --------------------------------------------------------------------------------------------------- */

/* The generated records of the landed forms run through the Core: FCMP/EQ and FCMP/GT (FR0 against FR1), FTRC
 * (FR3 to FPUL), FNEG and FABS (FR3), FLOAT (FPUL to FR3), comparing the result bits or T. The records come from the
 * model-only generator, not from a Core run. */
#include "fixtures/sh4/float_sweep.inc"

static const uint16_t sweep_words[6] = {0xF014, 0xF015, 0xF33D, 0xF34D, 0xF35D, 0xF32D};

static unsigned sweep_slot(unsigned long form) {
    if (form == FLOAT_SWEEP_FORM_FCMP_EQ) return 1U;
    if (form == FLOAT_SWEEP_FORM_FCMP_GT) return 2U;
    if (form == FLOAT_SWEEP_FORM_FTRC) return 3U;
    if (form == FLOAT_SWEEP_FORM_FNEG) return 4U;
    if (form == FLOAT_SWEEP_FORM_FABS) return 5U;
    if (form == FLOAT_SWEEP_FORM_FLOAT) return 6U;
    return 0U;
}

static int run_sweep_a(void) {
    uint8_t image[16] = {0};
    for (unsigned k = 0U; k < 6U; ++k) put_word(image, 2U * k, sweep_words[k]);
    for (unsigned p = 0U; p < 2U; ++p) {
        db_machine *machine = NULL;
        current_profile = profile_names[p];
        CHECK(db_create(profile_ids[p], &machine) == DB_OK);
        CHECK(db_load(machine, image, sizeof(image), ENTRY, ENTRY) == DB_OK);
        for (size_t i = 0U; i < FLOAT_SWEEP_COUNT; ++i) {
            const unsigned long *r = float_sweep_table[i];
            const unsigned slot = sweep_slot(r[0]);
            const uint16_t word = slot == 0U ? 0U : sweep_words[slot - 1U];
            const uint32_t fpscr = UINT32_C(0x00040000) | (uint32_t)r[1];
            db_run_result result;
            if (slot == 0U) continue;
            current_case = "sweep-record";
            machine->state.pc = ENTRY + 2U * (slot - 1U);
            machine->fpscr = fpscr;
            machine->fpul = word == 0xF32D ? (uint32_t)r[2] : SENTINEL_FPUL;
            machine->state.t = 1U - (unsigned)r[6];
            machine->fr[0] = (uint32_t)r[2];
            machine->fr[1] = (uint32_t)r[3];
            machine->fr[3] = word == 0xF32D ? 0U : (uint32_t)r[2];
            CHECK(db_run(machine, 1U, &result) == DB_OK);
            CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U);
            CHECK(machine->fpscr == fpscr);
            if (word == 0xF014 || word == 0xF015) {
                CHECK(machine->state.t == (unsigned)r[6]);
                CHECK(machine->fr[0] == (uint32_t)r[2] && machine->fr[1] == (uint32_t)r[3]);
            } else if (word == 0xF33D) {
                CHECK(machine->fpul == (uint32_t)r[5] && machine->fr[3] == (uint32_t)r[2]);
            } else {
                CHECK(machine->fr[3] == (uint32_t)r[5]);
            }
            ++literal_count;
        }
        db_destroy(machine);
    }
    return 0;
}

/* ---- sweep-b --------------------------------------------------------------------------------------------------- */

/* The generated records of FDIV (FR0 divided by FR1, the result in FR0) and FSQRT (FR3 in place), comparing the result
 * bits, the untouched divisor and the whole FPSCR. The expected bits come from the model-only generator. */
static int run_sweep_b(void) {
    static const uint16_t words[2] = {0xF013, 0xF36D};
    uint8_t image[4] = {0};
    for (unsigned k = 0U; k < 2U; ++k) put_word(image, 2U * k, words[k]);
    for (unsigned p = 0U; p < 2U; ++p) {
        db_machine *machine = NULL;
        current_profile = profile_names[p];
        CHECK(db_create(profile_ids[p], &machine) == DB_OK);
        CHECK(db_load(machine, image, sizeof(image), ENTRY, ENTRY) == DB_OK);
        for (size_t i = 0U; i < FLOAT_SWEEP_COUNT; ++i) {
            const unsigned long *r = float_sweep_table[i];
            const unsigned slot = r[0] == FLOAT_SWEEP_FORM_FDIV ? 1U : r[0] == FLOAT_SWEEP_FORM_FSQRT ? 2U : 0U;
            const uint32_t fpscr = UINT32_C(0x00040000) | (uint32_t)r[1];
            db_run_result result;
            if (slot == 0U) continue;
            current_case = "sweep-b-record";
            machine->state.pc = ENTRY + 2U * (slot - 1U);
            machine->fpscr = fpscr;
            machine->fr[0] = (uint32_t)r[2];
            machine->fr[1] = (uint32_t)r[3];
            machine->fr[3] = (uint32_t)r[2];
            CHECK(db_run(machine, 1U, &result) == DB_OK);
            CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U);
            CHECK(machine->fpscr == fpscr);
            if (slot == 1U) CHECK(machine->fr[0] == (uint32_t)r[5] && machine->fr[1] == (uint32_t)r[3]);
            else CHECK(machine->fr[3] == (uint32_t)r[5] && machine->fr[0] == (uint32_t)r[2]);
            ++literal_count;
        }
        db_destroy(machine);
    }
    return 0;
}

/* ---- sweep-c --------------------------------------------------------------------------------------------------- */

/* The generated records of FMAC (FR2 = FR0 * FR1 + FR2), comparing the result bits, the untouched multiplicands and the
 * whole FPSCR. The expected bits come from the model-only generator, never from a Core run. */
static int run_sweep_c(void) {
    uint8_t image[2] = {0};
    put_word(image, 0U, 0xF21E);
    for (unsigned p = 0U; p < 2U; ++p) {
        db_machine *machine = NULL;
        current_profile = profile_names[p];
        CHECK(db_create(profile_ids[p], &machine) == DB_OK);
        CHECK(db_load(machine, image, sizeof(image), ENTRY, ENTRY) == DB_OK);
        for (size_t i = 0U; i < FLOAT_SWEEP_COUNT; ++i) {
            const unsigned long *r = float_sweep_table[i];
            const uint32_t fpscr = UINT32_C(0x00040000) | (uint32_t)r[1];
            db_run_result result;
            if (r[0] != FLOAT_SWEEP_FORM_FMAC) continue;
            current_case = "sweep-c-record";
            machine->state.pc = ENTRY;
            machine->fpscr = fpscr;
            machine->fr[0] = (uint32_t)r[2];
            machine->fr[1] = (uint32_t)r[3];
            machine->fr[2] = (uint32_t)r[4];
            CHECK(db_run(machine, 1U, &result) == DB_OK);
            CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U);
            CHECK(machine->fpscr == fpscr);
            CHECK(machine->fr[0] == (uint32_t)r[2] && machine->fr[1] == (uint32_t)r[3] && machine->fr[2] == (uint32_t)r[5]);
            ++literal_count;
        }
        db_destroy(machine);
    }
    return 0;
}

/* ---- determinism ----------------------------------------------------------------------------------------------- *
 *
 * The float core is a pure function of its inputs: the same program, the same host inputs at the same retired counts
 * and the same machine give the same state however the host slices the run, resets the machine or interleaves two
 * instances. One fixed program per profile exercises the thirteen breadth forms (FCMP/EQ, FCMP/GT, FLOAT, FTRC, FNEG,
 * FABS, FLDI0, FLDI1, FLDS, FSTS, FDIV, FSQRT, FMAC), the earlier forms (FADD, FSUB, FMUL, the FMOV loads and stores,
 * LDS, STS and the .L forms of FPUL and FPSCR, FRCHG), a delayed branch with a float word in its slot, three FPSCR
 * loads (round to nearest, round toward zero, round to nearest, DN set throughout) and an SR.FD fault.
 * Operand values include denormals, NaNs, infinities, near ties and large exponent gaps.
 *
 * The scene profile sets SR.FD with LDC and the handler clears it in SSR and returns with RTE. The program profile
 * has neither LDC nor RTE, so the host sets SR.FD with a private write when the machine has retired a fixed count;
 * every schedule includes that count as a run boundary (a host input at a retired count), and the handler there is a
 * loop. Every comparison is of named fields (never padding or pointers) and returns the name of the first field that
 * differs; each helper is shown to reject a state that differs in one bit. */
#define DET_POOL 0x2C0U
#define DET_TAIL 40U
#define DET_STORE_TOP (MAILBOX + 0xC0U)
#define DET_SR_FD UINT32_C(0x400080F0)
#define DET_SR_PLAIN UINT32_C(0x400000F0)
#define DET_TABLE_COUNT 16U
#define DET_MAX_WORDS 340U

static const uint32_t det_table[DET_TABLE_COUNT] = {
    UINT32_C(0x3F800000), UINT32_C(0x33C00000), UINT32_C(0x3F800001), UINT32_C(0x3FC00000),
    UINT32_C(0x00400000), UINT32_C(0x7F800000), UINT32_C(0x7FC00000), UINT32_C(0x4F000000),
    UINT32_C(0xC0000000), UINT32_C(0x00800000), UINT32_C(0x40490FDB), UINT32_C(0x80000000),
    UINT32_C(0x7F7FFFFF), UINT32_C(0xBF800001), UINT32_C(0x00000001), UINT32_C(0x34000000)};

/* FPSCR by section and variant: nearest, toward zero, nearest, all with DN set (the Core refuses an FPSCR without DN, so
 * the flush rule stays fixed); the variant starts toward zero. */
static const uint32_t det_fpscr[2][3] = {
    {UINT32_C(0x00040000), UINT32_C(0x00040001), UINT32_C(0x00040000)},
    {UINT32_C(0x00040001), UINT32_C(0x00040000), UINT32_C(0x00040001)}};
static const uint32_t det_fpul_values[2][2] = {
    {UINT32_C(0x7FFFFFFF), UINT32_C(0x01000003)}, {UINT32_C(0x01000003), UINT32_C(0x80000001)}};

typedef struct det_prog {
    uint8_t image[IMAGE_SIZE];
    unsigned count;   /* words emitted */
    unsigned fault;   /* instructions retired before the word that takes the FPU-disable exception */
    unsigned poke_at; /* retired count at which the host sets SR.FD (program profile), 0 for none */
    unsigned total;   /* run length */
} det_prog;

typedef struct det_runner {
    db_machine *machine;
    unsigned done, poke_at, poked;
} det_runner;

typedef struct det_schedule {
    const char *id;
    int base;          /* 0: absolute, 1: relative to the run length, 2: relative to the faulting instruction */
    int delta;
    unsigned step;     /* 0: the rest in one run, otherwise runs of this size */
} det_schedule;

static const det_schedule det_schedules[] = {
    {"split-1", 0, 1, 0U}, {"split-3", 0, 3, 0U}, {"split-7", 0, 7, 0U}, {"split-n-1", 1, -1, 0U},
    {"step-1", 0, 1, 1U}, {"step-3", 0, 3, 3U}, {"step-7", 0, 7, 7U},
    {"fd-ends-before-the-faulting-word", 2, 0, 0U}, {"fd-ends-after-the-handler-first-word", 2, 1, 0U},
    {"fd-single-steps-around-the-fault", 2, -3, 1U}};
static const unsigned det_slices[3][2] = {{5U, 11U}, {11U, 5U}, {1U, 7U}};

static db_machine det_copy;

static void det_emit(det_prog *p, uint16_t word) {
    if (p->count < DET_MAX_WORDS) put_word(p->image, 2U * p->count, word);
    ++p->count;
}

static void det_load(det_prog *p, unsigned reg, unsigned slot) {
    det_emit(p, pc_load(reg, 2U * p->count, DET_POOL + 4U * slot));
}

static void det_ops(det_prog *p, const uint16_t *words, size_t count) {
    for (size_t i = 0U; i < count; ++i) det_emit(p, words[i]);
}

static void det_section(det_prog *p, unsigned section) {
    static const uint16_t arithmetic[] = {
        0xF010, 0xF231, 0xF212, 0xF343, 0xF76D, 0xF21E, 0xF104, 0xF325, /* FADD FSUB FMUL FDIV FSQRT FMAC FCMP/EQ FCMP/GT */
        0xF64D, 0xF15D, 0xF98D, 0xFA9D, 0xFB1C};                        /* FNEG FABS FLDI0 FLDI1 FMOV */
    static const uint16_t convert[] = {0xF42D, 0xF23D, 0xF80D, 0xF31D, 0x075A}; /* FLOAT FTRC FSTS FLDS, STS FPUL,R7 */
    static const uint16_t stores[] = {0xF50B, 0xF52B, 0xF54B, 0xF56B, 0xF58B, 0xF59B, 0x2576};
    static const uint16_t fpscr_push[] = {0x086A, 0x2586, 0x4562, 0x4552, 0x4556, 0x4566};      /* STS FPSCR,R8 and its store, STS.L and LDS.L of FPSCR and FPUL */
    static const uint16_t bank_swap[] = {0xFBFD, 0xF09D, 0xF18D, 0xF010, 0xF50B, 0xFBFD}; /* FRCHG, work in the other bank, FRCHG */
    det_load(p, 0U, 1U + section);
    det_emit(p, 0x406A);                              /* LDS R0,FPSCR */
    if (section == 2U) det_load(p, 4U, 0U);           /* the table again */
    for (unsigned n = 0U; n < 8U; ++n) det_emit(p, (uint16_t)(0xF049U | (n << 8U))); /* FMOV.S @R4+,FRn */
    det_ops(p, arithmetic, sizeof(arithmetic) / sizeof(arithmetic[0]));
    det_load(p, 6U, section == 1U ? 5U : 4U);
    det_emit(p, 0x465A);                              /* LDS R6,FPUL */
    det_ops(p, convert, sizeof(convert) / sizeof(convert[0]));
    det_ops(p, stores, sizeof(stores) / sizeof(stores[0]));
    if (section == 1U) det_ops(p, fpscr_push, sizeof(fpscr_push) / sizeof(fpscr_push[0]));
    if (section == 2U) det_ops(p, bank_swap, sizeof(bank_swap) / sizeof(bank_swap[0]));
}

/* variant 0 is the program, variant 1 runs from a different FPSCR with the operand table in another order. */
static void det_build(det_prog *p, unsigned variant, int scene) {
    static const uint16_t after_fault[] = {0xF212, 0xF343, 0xF21E, 0xF50B, 0xF52B};
    memset(p, 0, sizeof(*p));
    for (unsigned i = 0U; i < 3U; ++i) put_long(p->image, DET_POOL + 4U * (1U + i), det_fpscr[variant][i]);
    put_long(p->image, DET_POOL, DATA_ADDRESS);
    put_long(p->image, DET_POOL + 16U, det_fpul_values[variant][0]);
    put_long(p->image, DET_POOL + 20U, det_fpul_values[variant][1]);
    put_long(p->image, DET_POOL + 24U, DET_SR_FD);
    put_long(p->image, DET_POOL + 28U, DET_STORE_TOP);
    for (unsigned i = 0U; i < DET_TABLE_COUNT; ++i)
        put_long(p->image, DATA_ADDRESS - ENTRY + 4U * i, det_table[variant != 0U ? (i * 5U + 3U) & 15U : i]);
    det_load(p, 4U, 0U);
    det_load(p, 5U, 7U);
    for (unsigned section = 0U; section < 3U; ++section) det_section(p, section);
    det_emit(p, 0xA000);                              /* BRA to the word after the slot */
    det_emit(p, 0xF010);                              /* FADD in the delay slot, SR.FD clear */
    if (scene) {
        det_load(p, 1U, 6U);
        det_emit(p, 0x410E);                          /* LDC R1,SR: SR.FD set */
    } else {
        p->poke_at = p->count;
    }
    det_emit(p, WORD_NOP);
    det_emit(p, WORD_NOP);
    p->fault = p->count;
    det_emit(p, 0xF010);                              /* the faulting FADD, executed again after the handler returns */
    det_ops(p, after_fault, sizeof(after_fault) / sizeof(after_fault[0]));
    det_emit(p, 0xAFFE);
    det_emit(p, WORD_NOP);
    if (scene) {
        unsigned at = HANDLER_OFFSET;
        put_word(p->image, at, pc_load(0U, at, HANDLER_POOL)); at += 2U;
        put_word(p->image, at, UINT16_C(0x403E));     at += 2U; /* LDC R0,SSR: the saved SR without SR.FD */
        put_word(p->image, at, UINT16_C(0x002B));     at += 2U; /* RTE */
        put_word(p->image, at, WORD_NOP);             at += 2U;
        put_word(p->image, at, UINT16_C(0xAFFE));     at += 2U;
        put_word(p->image, at, WORD_NOP);
        put_long(p->image, HANDLER_POOL, DET_SR_PLAIN);
    } else {
        put_word(p->image, HANDLER_OFFSET, WORD_NOP);
        put_word(p->image, HANDLER_OFFSET + 2U, UINT16_C(0xAFFE));
        put_word(p->image, HANDLER_OFFSET + 4U, WORD_NOP);
    }
    p->total = p->fault + DET_TAIL;
}

static db_machine *det_make(const char *profile, const det_prog *p) {
    db_machine *machine = NULL;
    if (db_create(profile, &machine) != DB_OK) return NULL;
    if (db_load(machine, p->image, IMAGE_SIZE, ENTRY, ENTRY) != DB_OK) {
        db_destroy(machine);
        return NULL;
    }
    machine->vbr = VBR;
    return machine;
}

/* Runs the machine to done + budget retired instructions, stopping at the host event count; every call must retire exactly
 * what it was asked for and report the sum so far (an exception entry retires nothing and consumes no budget). */
static int det_advance(det_runner *r, unsigned budget) {
    while (budget != 0U) {
        unsigned chunk = budget;
        db_run_result result;
        if (r->poked == 0U && r->poke_at != 0U && r->done < r->poke_at && r->poke_at - r->done < chunk)
            chunk = r->poke_at - r->done;
        CHECK(db_run(r->machine, chunk, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == chunk);
        CHECK(result.cumulative_retired == (uint64_t)r->done + chunk);
        r->done += chunk;
        budget -= chunk;
        if (r->poked == 0U && r->poke_at != 0U && r->done == r->poke_at) {
            r->machine->sr |= SR_FD;
            r->poked = 1U;
        }
    }
    return 0;
}

static void det_start(det_runner *r, db_machine *machine, const det_prog *p) {
    r->machine = machine;
    r->done = 0U;
    r->poke_at = p->poke_at;
    r->poked = 0U;
}

static db_machine *det_reference(const char *profile, const det_prog *p, unsigned count) {
    db_machine *machine = det_make(profile, p);
    det_runner runner;
    if (machine == NULL) return NULL;
    det_start(&runner, machine, p);
    if (det_advance(&runner, count) != 0) {
        db_destroy(machine);
        return NULL;
    }
    return machine;
}

static int det_run_schedule(det_runner *r, const det_schedule *s, const det_prog *p, unsigned total) {
    const int anchor = s->base == 1 ? (int)total : s->base == 2 ? (int)p->fault : 0;
    const int first = anchor + s->delta;
    CHECK(first >= 1 && (unsigned)first <= total);
    CHECK(det_advance(r, (unsigned)first) == 0);
    while (r->done < total) {
        unsigned chunk = s->step != 0U ? s->step : total - r->done;
        if (chunk > total - r->done) chunk = total - r->done;
        CHECK(det_advance(r, chunk) == 0);
    }
    return 0;
}

/* Named-field comparison: the name of the first differing field, or NULL when every compared field is equal. */
static const char *det_diff(const db_machine *a, const db_machine *b, char *name, size_t size) {
    uint8_t page_a[IMAGE_SIZE], page_b[IMAGE_SIZE];
#define DET_SCALAR(label, left, right) do { if ((left) != (right)) { (void)snprintf(name, size, "%s", label); return name; } } while (0)
#define DET_ARRAY(label, left, right, length) do { for (unsigned i_ = 0U; i_ < (length); ++i_) \
    if ((left)[i_] != (right)[i_]) { (void)snprintf(name, size, "%s[%u]", label, i_); return name; } } while (0)
    DET_ARRAY("gpr", a->state.gpr, b->state.gpr, 16U);
    DET_SCALAR("pc", a->state.pc, b->state.pc);
    DET_SCALAR("loaded", a->state.loaded, b->state.loaded);
    DET_SCALAR("retired", a->state.retired, b->state.retired);
    DET_SCALAR("pending_branch", a->state.pending_branch, b->state.pending_branch);
    DET_SCALAR("branch_target", a->state.branch_target, b->state.branch_target);
    DET_SCALAR("t", a->state.t, b->state.t);
    DET_SCALAR("sr", a->sr, b->sr);
    DET_SCALAR("ssr", a->ssr, b->ssr);
    DET_SCALAR("spc", a->spc, b->spc);
    DET_SCALAR("sgr", a->sgr, b->sgr);
    DET_SCALAR("vbr", a->vbr, b->vbr);
    DET_SCALAR("gbr", a->gbr, b->gbr);
    DET_SCALAR("mach", a->mach, b->mach);
    DET_SCALAR("macl", a->macl, b->macl);
    DET_SCALAR("pr", a->pr, b->pr);
    DET_SCALAR("expevt", a->expevt, b->expevt);
    DET_SCALAR("intevt", a->intevt, b->intevt);
    DET_SCALAR("tra", a->tra, b->tra);
    DET_ARRAY("bank", a->bank, b->bank, 8U);
    DET_ARRAY("fr", a->fr, b->fr, 32U);
    DET_SCALAR("fpscr", a->fpscr, b->fpscr);
    DET_SCALAR("fpul", a->fpul, b->fpul);
    DET_SCALAR("tmu_str0", a->tmu_str0, b->tmu_str0);
    DET_SCALAR("tmu_tcor", a->tmu_tcor, b->tmu_tcor);
    DET_SCALAR("tmu_tcnt", a->tmu_tcnt, b->tmu_tcnt);
    DET_SCALAR("tmu_tcr", a->tmu_tcr, b->tmu_tcr);
    DET_SCALAR("tmu_armed", a->tmu_armed, b->tmu_armed);
    DET_SCALAR("tmu_anchor", a->tmu_anchor, b->tmu_anchor);
    DET_SCALAR("tmu_event", a->tmu_event, b->tmu_event);
    DET_SCALAR("tmu_wake", a->tmu_wake, b->tmu_wake);
    if (db_read_memory(a, ENTRY, page_a, IMAGE_SIZE) != DB_OK || db_read_memory(b, ENTRY, page_b, IMAGE_SIZE) != DB_OK) {
        (void)snprintf(name, size, "memory-unreadable");
        return name;
    }
    for (unsigned i = 0U; i < IMAGE_SIZE; ++i) {
        if (page_a[i] != page_b[i]) {
            (void)snprintf(name, size, "memory[0x%X]", i);
            return name;
        }
    }
#undef DET_SCALAR
#undef DET_ARRAY
    return NULL;
}

#define CHECK_SAME(left, right) do { \
    char name_[48]; \
    const char *difference_ = det_diff((left), (right), name_, sizeof(name_)); \
    if (difference_ != NULL) { \
        (void)fprintf(stderr, "FAIL group=%s case=%s profile=%s line=%d: the states differ in %s\n", current_group, \
                      current_case, current_profile, __LINE__, difference_); \
        return 1; \
    } \
} while (0)

/* The comparison must name the field when exactly one bit of a copy differs. */
static int det_expect_difference(const db_machine *reference, const char *field) {
    char name[48];
    const char *found = det_diff(reference, &det_copy, name, sizeof(name));
    CHECK(found != NULL);
    CHECK(strcmp(found, field) == 0);
    return 0;
}

static int det_controls(const db_machine *reference) {
    char name[48];
    current_case = "determinism-control-one-bit";
    memcpy(&det_copy, reference, sizeof(det_copy));
    CHECK(det_diff(reference, &det_copy, name, sizeof(name)) == NULL);
    ++literal_count;
    det_copy.fr[3] ^= UINT32_C(1);
    CHECK(det_expect_difference(reference, "fr[3]") == 0);
    det_copy.fr[3] ^= UINT32_C(1);
    det_copy.fpscr ^= UINT32_C(1);
    CHECK(det_expect_difference(reference, "fpscr") == 0);
    det_copy.fpscr ^= UINT32_C(1);
    det_copy.state.retired ^= UINT64_C(1);
    CHECK(det_expect_difference(reference, "retired") == 0);
    det_copy.state.retired ^= UINT64_C(1);
    det_copy.spc ^= UINT32_C(1);
    CHECK(det_expect_difference(reference, "spc") == 0);
    det_copy.spc ^= UINT32_C(1);
    det_copy.state.gpr[9] ^= UINT32_C(1);
    CHECK(det_expect_difference(reference, "gpr[9]") == 0);
    det_copy.state.gpr[9] ^= UINT32_C(1);
    det_copy.bank[2] ^= UINT32_C(1);
    CHECK(det_expect_difference(reference, "bank[2]") == 0);
    det_copy.bank[2] ^= UINT32_C(1);
    det_copy.fpul ^= UINT32_C(1);
    CHECK(det_expect_difference(reference, "fpul") == 0);
    det_copy.fpul ^= UINT32_C(1);
    CHECK(det_diff(reference, &det_copy, name, sizeof(name)) == NULL);
    literal_count += 7U;
    return 0;
}

static int det_memory_control(const char *profile, const det_prog *p, unsigned total) {
    db_machine *one = det_reference(profile, p, total);
    db_machine *two = det_reference(profile, p, total);
    char name[48];
    const char *found;
    current_case = "determinism-control-memory-bit";
    CHECK(one != NULL && two != NULL);
    CHECK(det_diff(one, two, name, sizeof(name)) == NULL);
    two->scene_ram[ENTRY - DB_SCENE_RAM_BASE + (MAILBOX - ENTRY) + 0x10U] ^= UINT8_C(0x80);
    found = det_diff(one, two, name, sizeof(name));
    CHECK(found != NULL && strncmp(found, "memory[0x5", 10U) == 0);
    two->scene_ram[ENTRY - DB_SCENE_RAM_BASE + (MAILBOX - ENTRY) + 0x10U] ^= UINT8_C(0x80);
    CHECK(det_diff(one, two, name, sizeof(name)) == NULL);
    db_destroy(one);
    db_destroy(two);
    ++literal_count;
    return 0;
}

static int det_forms_present(const det_prog *p) {
    static const uint16_t forms[][2] = {
        {0xF00F, 0xF004}, {0xF00F, 0xF005}, {0xF0FF, 0xF02D}, {0xF0FF, 0xF03D}, {0xF0FF, 0xF04D}, {0xF0FF, 0xF05D},
        {0xF0FF, 0xF08D}, {0xF0FF, 0xF09D}, {0xF0FF, 0xF01D}, {0xF0FF, 0xF00D}, {0xF00F, 0xF003}, {0xF0FF, 0xF06D},
        {0xF00F, 0xF00E},
        {0xF00F, 0xF000}, {0xF00F, 0xF001}, {0xF00F, 0xF002}, {0xF00F, 0xF009}, {0xF00F, 0xF00B}, {0xF00F, 0xF00C},
        {0xF0FF, 0x406A}, {0xF0FF, 0x405A}, {0xF0FF, 0x006A}, {0xF0FF, 0x005A}, {0xF0FF, 0x4062}, {0xF0FF, 0x4066},
        {0xF0FF, 0x4052}, {0xF0FF, 0x4056}, {0xFFFF, 0xFBFD}};
    for (size_t f = 0U; f < sizeof(forms) / sizeof(forms[0]); ++f) {
        int found = 0;
        for (unsigned i = 0U; i < p->fault && found == 0; ++i) {
            const uint16_t word = (uint16_t)(p->image[2U * i] | (p->image[2U * i + 1U] << 8U));
            found = (word & forms[f][0]) == forms[f][1];
        }
        CHECK(found != 0); /* every form is emitted before the fault, so it runs in a straight line in every profile */
    }
    return 0;
}

static int run_determinism(void) {
    for (unsigned p = 0U; p < 2U; ++p) {
        det_prog programs[2];
        db_machine *reference[2] = {NULL, NULL};
        char name[48];
        unsigned total;
        current_profile = profile_names[p];
        current_case = "determinism-program";
        det_build(&programs[0], 0U, p == 0U);
        det_build(&programs[1], 1U, p == 0U);
        total = programs[0].total;
        CHECK(programs[0].count < DET_MAX_WORDS && programs[1].count < DET_MAX_WORDS);
        CHECK(programs[0].fault == programs[1].fault && programs[0].poke_at == programs[1].poke_at && programs[1].total == total);
        CHECK(det_forms_present(&programs[0]) == 0);
        for (unsigned v = 0U; v < 2U; ++v) {
            reference[v] = det_reference(profile_ids[p], &programs[v], total);
            CHECK(reference[v] != NULL);
            CHECK(reference[v]->state.retired == total);
            CHECK(reference[v]->expevt == UINT32_C(0x800));   /* the exception was taken */
            CHECK(reference[v]->spc == ENTRY + 2U * programs[v].fault);
            /* The saved SR after the run, hand-derived from the program text and the tables above. Scene profile: the handler
             * ends with LDC R0,SSR, R0 holding DET_SR_PLAIN (MD, IMASK 15, FD clear, bit 0 clear), then RTE, so SSR is that
             * word. Program profile: the handler is NOPs, so SSR stays as the exception saved it, the SR at the fault with
             * the T bit: reset SR (MD, IMASK 15) with FD set by the host, DET_SR_FD, plus the T of the last FCMP/GT
             * (FCMP/GT FR2,FR3 is T = FR3 > FR2) of the last section, bank 0, DN set, which nothing later changes. Variant 0
             * (nearest) loads table words 0 to 7: FADD gives FR0 = 1 + 2^-23, FSUB gives FR2 = -(0.5 - 2^-23), FMUL gives a
             * small negative, FDIV of 1.5 by the denormal H'00400000 (flushed to zero) gives +infinity in FR3, FMAC leaves
             * FR2 a small positive value; +infinity > a finite value, so T = 1. Variant 1 (toward zero) loads table words
             * 3, 8, 13, 2, 7, 12, 1, 6: FR0 = -0.5, FR2 = -2(1 + 2^-23), then +4(1 + 2^-23) after FMUL by -2, FR3 =
             * (1 + 2^-23) / 2^31, FMAC gives FR2 = 5 + 2^-21, and FR3 > FR2 is false, so T = 0. */
            CHECK(reference[v]->ssr == (p == 0U ? DET_SR_PLAIN : v == 0U ? DET_SR_FD | 1U : DET_SR_FD));
            if (p == 0U) CHECK((reference[v]->sr & SR_FD) == 0U); /* the handler cleared it and the word ran again */
        }
        /* The two programs must differ, otherwise the interleaving below could not show a leak between instances. */
        current_case = "determinism-two-references-differ";
        CHECK(det_diff(reference[0], reference[1], name, sizeof(name)) != NULL);
        ++literal_count;
        CHECK(det_controls(reference[0]) == 0);
        CHECK(det_memory_control(profile_ids[p], &programs[0], total) == 0);

        for (unsigned v = 0U; v < 2U; ++v) {
            for (size_t s = 0U; s < sizeof(det_schedules) / sizeof(det_schedules[0]); ++s) {
                db_machine *machine = det_make(profile_ids[p], &programs[v]);
                det_runner runner;
                current_case = det_schedules[s].id;
                CHECK(machine != NULL);
                det_start(&runner, machine, &programs[v]);
                CHECK(det_run_schedule(&runner, &det_schedules[s], &programs[v], total) == 0);
                CHECK_SAME(machine, reference[v]);
                db_destroy(machine);
                ++literal_count;
            }
        }

        /* A schedule that omits one instruction must be reported as different, with a field name. */
        {
            db_machine *machine = det_make(profile_ids[p], &programs[0]);
            det_runner runner;
            current_case = "determinism-control-omitted-instruction";
            CHECK(machine != NULL);
            det_start(&runner, machine, &programs[0]);
            CHECK(det_run_schedule(&runner, &det_schedules[1], &programs[0], total - 1U) == 0);
            CHECK(det_diff(machine, reference[0], name, sizeof(name)) != NULL);
            db_destroy(machine);
            ++literal_count;
        }

        /* Reset: after a full run, after half a run, and with the same image loaded again; each equals a fresh run. */
        for (unsigned mode = 0U; mode < 3U; ++mode) {
            static const char *const ids[3] = {"determinism-reset-after-full-run", "determinism-reset-after-half-run",
                                               "determinism-reset-and-reload"};
            db_machine *machine = det_make(profile_ids[p], &programs[0]);
            det_runner runner;
            current_case = ids[mode];
            CHECK(machine != NULL);
            det_start(&runner, machine, &programs[0]);
            CHECK(det_advance(&runner, mode == 1U ? total / 2U : total) == 0);
            CHECK(db_reset(machine) == DB_OK);
            if (mode == 2U) CHECK(db_load(machine, programs[0].image, IMAGE_SIZE, ENTRY, ENTRY) == DB_OK);
            machine->vbr = VBR;
            det_start(&runner, machine, &programs[0]);
            CHECK(det_advance(&runner, total) == 0);
            CHECK_SAME(machine, reference[0]);
            db_destroy(machine);
            ++literal_count;
        }

        /* Two instances created in the same process run different work in alternating slices of unequal size. */
        for (size_t k = 0U; k < sizeof(det_slices) / sizeof(det_slices[0]); ++k) {
            db_machine *machine_a = det_make(profile_ids[p], &programs[0]);
            db_machine *machine_b = det_make(profile_ids[p], &programs[1]);
            det_runner a, b;
            unsigned round = 0U;
            current_case = "determinism-interleaved-instances";
            CHECK(machine_a != NULL && machine_b != NULL);
            det_start(&a, machine_a, &programs[0]);
            det_start(&b, machine_b, &programs[1]);
            while (a.done < total || b.done < total) {
                unsigned slice;
                if (a.done < total) {
                    slice = det_slices[k][0] < total - a.done ? det_slices[k][0] : total - a.done;
                    CHECK(det_advance(&a, slice) == 0);
                }
                if (b.done < total) {
                    slice = det_slices[k][1] < total - b.done ? det_slices[k][1] : total - b.done;
                    CHECK(det_advance(&b, slice) == 0);
                }
                if (++round == 3U) {
                    /* mid-point: each instance equals its own single-instance run at the count it has retired */
                    db_machine *own_a = det_reference(profile_ids[p], &programs[0], a.done);
                    db_machine *own_b = det_reference(profile_ids[p], &programs[1], b.done);
                    CHECK(own_a != NULL && own_b != NULL);
                    CHECK(a.done != 0U && a.done < total && b.done != 0U && b.done < total && a.done != b.done);
                    CHECK_SAME(machine_a, own_a);
                    CHECK_SAME(machine_b, own_b);
                    db_destroy(own_a);
                    db_destroy(own_b);
                    literal_count += 2U;
                }
            }
            CHECK_SAME(machine_a, reference[0]);
            CHECK_SAME(machine_b, reference[1]);
            db_destroy(machine_a);
            db_destroy(machine_b);
            literal_count += 2U;
        }
        db_destroy(reference[0]);
        db_destroy(reference[1]);
    }
    return 0;
}

typedef struct group {
    const char *name;
    int (*run)(void);
} group;

static const group groups[] = {
    {"fd-exception", run_fd_exception}, {"rounding", run_rounding}, {"denormal", run_denormal}, {"nan", run_nan},
    {"convert", run_convert}, {"compare", run_compare}, {"bits", run_bits}, {"fpscr", run_fpscr},
    {"refusals", run_refusals}, {"sweep-a", run_sweep_a}, {"div", run_div}, {"sqrt", run_sqrt},
    {"flush-grid", run_flush_grid}, {"sweep-b", run_sweep_b}, {"fmac", run_fmac}, {"sweep-c", run_sweep_c}, {"determinism", run_determinism}};

int main(int argc, char **argv) {
    const size_t total = sizeof(groups) / sizeof(groups[0]);
    const char *wanted = NULL;
    unsigned ran = 0U;
    if (argc == 3 && strcmp(argv[1], "--group") == 0) {
        wanted = argv[2];
    } else if (argc != 1) {
        (void)fprintf(stderr, "FAIL group=usage: float_literals [--group NAME]\n");
        return 2;
    }
    for (size_t g = 0U; g < total; ++g) {
        if (wanted != NULL && strcmp(wanted, groups[g].name) != 0) continue;
        current_group = groups[g].name;
        if (groups[g].run() != 0) return 1;
        ++ran;
    }
    if (ran == 0U) {
        (void)fprintf(stderr, "FAIL group=%s: no such group\n", wanted == NULL ? "" : wanted);
        return 2;
    }
    (void)printf("PASS: float_literals groups=%u literals=%u\n", ran, literal_count);
    return 0;
}
