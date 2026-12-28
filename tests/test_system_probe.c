/* Same-source private boundary probe: no public state setter or test ABI. It includes the Core
 * source and reads the hidden system fields directly, so it is an implementation-aware
 * regression and atomicity check of this Core, not an independent oracle (the literal oracle
 * is tests/test_system_state.c). It checks three things the public API cannot see:
 *   1. a refused or faulting instruction leaves the whole machine struct and scene memory
 *      byte for byte unchanged, twice in a row;
 *   2. the hidden SR/SSR/SPC/SGR/VBR/EXPEVT/INTEVT/TRA registers and the inactive bank are equal
 *      after run(k)+run(n-k) and run(n) for every k;
 *   3. db_reset and db_load reinitialise every new field. */
#include "../src/dreamblast.c"
#include <stdio.h>
#include "../src/db_cpu.c"
#include "../src/db_fpu.c"
#include "../src/db_holly.c"
#include "../src/db_gd_sys.c"
#include "../src/db_gd_g1.c"
#include "../src/db_boot.c"
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

#define ENTRY UINT32_C(0x8C010000)

static int load_words(db_machine *machine, const uint16_t *words, size_t count) {
    uint8_t bytes[512];
    if (count * 2U > sizeof(bytes)) return 0;
    for (size_t i = 0U; i < count; ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0xFF));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
    return db_load(machine, bytes, count * 2U, ENTRY, ENTRY) == DB_OK;
}

typedef struct refusal {
    const char *name;
    uint16_t words[8];
    size_t count;
    uint32_t prefix;
    db_stop stop;
} refusal;

static const refusal refusals[] = {
    {"ldc-sr-md0", {UINT16_C(0xE800), UINT16_C(0x480E)}, 2U, 1U, DB_STOP_UNSUPPORTED_OPCODE},
    {"ldc-l-sr-md0", {UINT16_C(0x4F07)}, 1U, 0U, DB_STOP_UNSUPPORTED_OPCODE},
    {"rte-ssr-md0", {UINT16_C(0x002B)}, 1U, 0U, DB_STOP_UNSUPPORTED_OPCODE},
    {"trapa-bl1", {UINT16_C(0xD801), UINT16_C(0x480E), UINT16_C(0xC301), 0U, 0U, UINT16_C(0x5000)}, 6U, 2U,
     DB_STOP_UNSUPPORTED_OPCODE},
    {"stc-l-store-fault", {UINT16_C(0xE800), UINT16_C(0x4803)}, 2U, 1U, DB_STOP_STORE_FAULT},
    {"ldc-l-load-fault", {UINT16_C(0xE800), UINT16_C(0x4807)}, 2U, 1U, DB_STOP_LOAD_FAULT},
    {"postinc-load-fault", {UINT16_C(0xE800), UINT16_C(0x6286)}, 2U, 1U, DB_STOP_LOAD_FAULT},
    {"slot-trapa", {UINT16_C(0xA000), UINT16_C(0xC315)}, 2U, 1U, DB_STOP_ILLEGAL_SLOT},
    {"sgr-load", {UINT16_C(0x413A)}, 1U, 0U, DB_STOP_UNSUPPORTED_OPCODE},
    {"sleep", {UINT16_C(0x001B)}, 1U, 0U, DB_STOP_UNSUPPORTED_OPCODE},
    {"p4-neighbour-load", {UINT16_C(0xD101), UINT16_C(0x6212), UINT16_C(0x0009), 0U, UINT16_C(0x001C),
                           UINT16_C(0xFF00)}, 6U, 1U, DB_STOP_LOAD_FAULT},
    {"p4-neighbour-store", {UINT16_C(0xD101), UINT16_C(0x2122), UINT16_C(0x0009), 0U, UINT16_C(0x002C),
                            UINT16_C(0xFF00)}, 6U, 1U, DB_STOP_STORE_FAULT},
    {"p4-byte-store", {UINT16_C(0xD101), UINT16_C(0x2120), UINT16_C(0x0009), 0U, UINT16_C(0x0024),
                       UINT16_C(0xFF00)}, 6U, 1U, DB_STOP_STORE_FAULT},
    /* R1 is loaded from the literal; the form then faults and the whole struct must not change. */
    {"ldc-l-unaligned", {UINT16_C(0xD101), UINT16_C(0x4107), UINT16_C(0x0009), 0U, UINT16_C(0x0002),
                         UINT16_C(0x8C02)}, 6U, 1U, DB_STOP_LOAD_FAULT},
    {"postinc-maple-hole", {UINT16_C(0xD101), UINT16_C(0x6216), UINT16_C(0x0009), 0U, UINT16_C(0x6C1C),
                            UINT16_C(0xA05F)}, 6U, 1U, DB_STOP_MAPLE_FAULT},
    {"stc-l-maple-mdst-rejected", {UINT16_C(0xD101), UINT16_C(0x4123), UINT16_C(0x0009), 0U, UINT16_C(0x6C1C),
                                   UINT16_C(0xA05F)}, 6U, 1U, DB_STOP_MAPLE_FAULT},
    {"stc-l-aica-register-rejected", {UINT16_C(0xD101), UINT16_C(0x4123), UINT16_C(0x0009), 0U,
                                      UINT16_C(0x0014), UINT16_C(0xA070)}, 6U, 1U, DB_STOP_AICA_FAULT}
};

/* Float refusals: FPSCR selections through LDS and LDS.L, an approximate form and PR=1. R1 is loaded from the
 * literal at word 6. The last row runs with the private FPSCR field set directly to PR=1, since no LDS can set it. */
static const refusal float_refusals[] = {
    /* LDS R1,FPSCR selects PR=1 (H'000C0001). */
    {"fpscr-lds-pr1", {UINT16_C(0xD102), UINT16_C(0x416A), 0U, 0U, 0U, 0U, UINT16_C(0x0001), UINT16_C(0x000C)}, 8U, 1U,
     DB_STOP_UNSUPPORTED_OPCODE},
    /* LDS.L @R1+,FPSCR reads the literal's own address as the value: H'8C01000C masks to H'0001000C (DN clear). */
    {"fpscr-lds-l-dn0", {UINT16_C(0xD102), UINT16_C(0x4116), 0U, 0U, 0U, 0U, UINT16_C(0x000C), UINT16_C(0x8C01)}, 8U, 1U,
     DB_STOP_UNSUPPORTED_OPCODE},
    {"fipr", {UINT16_C(0xF0ED)}, 1U, 0U, DB_STOP_UNSUPPORTED_OPCODE},
    /* SR.FD=1 is not a refusal row: the FPU disable exception behavior is covered by the float literals suite. */
    {"lds-fpul-pr1", {UINT16_C(0x415A)}, 1U, 0U, DB_STOP_UNSUPPORTED_OPCODE}

};
static const uint32_t float_fpscr[sizeof(float_refusals) / sizeof(float_refusals[0])] = {0U, 0U, 0U, UINT32_C(0x000C0001)};

/* Scene RAM, VRAM and sound RAM, copied before and compared after each refusal. */
static uint8_t saved_machine[sizeof(db_machine)];
static uint8_t saved_ram[DB_SCENE_RAM_SIZE];
static uint8_t saved_vram[DB_SCENE_VRAM_SIZE];
static uint8_t saved_sound[DB_AICA_SOUND_SIZE];

static int memory_unchanged(const db_machine *machine) {
    return memcmp(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE) == 0 &&
        memcmp(saved_vram, machine->scene_vram, DB_SCENE_VRAM_SIZE) == 0 &&
        memcmp(saved_sound, machine->scene_sound_ram, DB_AICA_SOUND_SIZE) == 0;
}

static int run_refusal(db_machine *machine, const refusal *row, uint32_t fpscr) {
    db_run_result result;
    CHECK(load_words(machine, row->words, row->count));
    if (fpscr != 0U) machine->fpscr = fpscr;
    if (row->prefix != 0U) {
        memcpy(saved_machine, machine, sizeof(*machine));
        CHECK(db_run(machine, row->prefix, &result) == DB_OK && result.retired == row->prefix);
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) != 0); /* the check can see a change */
    }
    memcpy(saved_machine, machine, sizeof(*machine));
    memcpy(saved_ram, machine->scene_ram, DB_SCENE_RAM_SIZE);
    memcpy(saved_vram, machine->scene_vram, DB_SCENE_VRAM_SIZE);
    memcpy(saved_sound, machine->scene_sound_ram, DB_AICA_SOUND_SIZE);
    for (unsigned repeat = 0U; repeat < 2U; ++repeat) {
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        if (result.stop != row->stop || result.retired != 0U) {
            fprintf(stderr, "%s: stop=%d retired=%u\n", row->name, (int)result.stop, (unsigned)result.retired);
            return 1;
        }
        CHECK(memcmp(saved_machine, machine, sizeof(*machine)) == 0);
        CHECK(memory_unchanged(machine));
    }
    return 0;
}

static int test_whole_struct_atomicity(void) {
    db_machine *machine = NULL;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK);
    for (size_t i = 0U; i < sizeof(refusals) / sizeof(refusals[0]); ++i)
        if (run_refusal(machine, &refusals[i], 0U) != 0) return 1;
    for (size_t i = 0U; i < sizeof(float_refusals) / sizeof(float_refusals[0]); ++i)
        if (run_refusal(machine, &float_refusals[i], float_fpscr[i]) != 0) return 1;
    db_destroy(machine);
    return 0;
}

/* TRAPA at word 3 with handler words at VBR 0x8C010000 + 0x100 (word 128): the handler writes
 * bank 1 R2, RTE restores SR and the bank, and its slot writes bank 0 R3. */
static const uint16_t probe_trap_words[131] = {
    [0] = UINT16_C(0xD803), [1] = UINT16_C(0x482E), [2] = UINT16_C(0xE011), [3] = UINT16_C(0xC315),
    [4] = UINT16_C(0xE122), [5] = UINT16_C(0xAFFE), [6] = UINT16_C(0x0009),
    [8] = UINT16_C(0x0000), [9] = UINT16_C(0x8C01),
    [128] = UINT16_C(0xE233), [129] = UINT16_C(0x002B), [130] = UINT16_C(0xE344)
};

static int hidden_equal(const db_machine *a, const db_machine *b) {
    return a->sr == b->sr && a->ssr == b->ssr && a->spc == b->spc && a->sgr == b->sgr &&
        a->vbr == b->vbr && a->expevt == b->expevt && a->intevt == b->intevt && a->tra == b->tra &&
        memcmp(a->bank, b->bank, sizeof(a->bank)) == 0 &&
        memcmp(&a->state, &b->state, sizeof(a->state)) == 0;
}

static int test_hidden_split_equality(void) {
    const uint32_t budget = 40U;
    db_machine *whole = NULL, *split = NULL;
    db_run_result result;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &whole) == DB_OK && db_create(DB_SCENE_PROFILE_ID, &split) == DB_OK);
    CHECK(load_words(whole, probe_trap_words, 131U));
    CHECK(db_run(whole, budget, &result) == DB_OK && result.retired == budget);
    /* The reference run really exercised the hidden state. */
    CHECK(whole->spc == UINT32_C(0x8C010008) && whole->tra == UINT32_C(0x54) && whole->expevt == UINT32_C(0x160) &&
          whole->vbr == ENTRY && whole->ssr == UINT32_C(0x400000F0) && whole->sgr == DB_SCENE_STACK &&
          whole->bank[2] == UINT32_C(0x33) && whole->state.gpr[3] == UINT32_C(0x44));
    for (uint32_t k = 0U; k <= budget; ++k) {
        CHECK(load_words(split, probe_trap_words, 131U));
        CHECK(db_run(split, k, &result) == DB_OK && db_run(split, budget - k, &result) == DB_OK);
        CHECK(hidden_equal(whole, split));
    }
    db_destroy(whole);
    db_destroy(split);
    return 0;
}

static int hidden_fresh(const db_machine *machine) {
    static const uint32_t zero[8] = {0U};
    return machine->sr == UINT32_C(0x400000F0) && machine->ssr == 0U && machine->spc == 0U &&
        machine->sgr == 0U && machine->vbr == 0U && machine->expevt == 0U && machine->intevt == 0U &&
        machine->tra == 0U && memcmp(machine->bank, zero, sizeof(zero)) == 0;
}

static void scribble(db_machine *machine) {
    machine->sr = machine->ssr = machine->spc = machine->sgr = machine->vbr = UINT32_C(0xA5A5A5A5);
    machine->expevt = machine->intevt = machine->tra = UINT32_C(0x5A5A5A5A);
    for (unsigned i = 0U; i < 8U; ++i) machine->bank[i] = UINT32_C(0xC3C3C3C3);
}

static int test_initialize_resets_every_field(void) {
    db_machine *machine = NULL;
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && hidden_fresh(machine));
    CHECK(load_words(machine, probe_trap_words, 131U) && hidden_fresh(machine));
    scribble(machine);
    CHECK(!hidden_fresh(machine));
    CHECK(db_reset(machine) == DB_OK && hidden_fresh(machine));
    scribble(machine);
    CHECK(load_words(machine, probe_trap_words, 131U) && hidden_fresh(machine));
    db_destroy(machine);
    return 0;
}

/* The decode table: rows never overlap in a profile, the expected counts hold, an instance index
 * equals the table for every word, and the overlap counter can see an overlap. */
#define TABLE_ROW_COUNT (sizeof(db_rows) / sizeof(db_rows[0]))

static unsigned rows_matching(const db_row *rows, size_t count, unsigned profile, uint32_t word) {
    unsigned matches = 0U;
    for (size_t i = 0U; i < count; ++i)
        if ((rows[i].profiles & profile) != 0U && (word & rows[i].mask) == rows[i].match) ++matches;
    return matches;
}

/* Words matched by more than one row, summed over both profiles. */
static unsigned count_overlaps(const db_row *rows, size_t count) {
    unsigned overlaps = 0U;
    for (unsigned profile = DB_ROW_DIAGNOSTIC; profile <= DB_ROW_SCENE; profile <<= 1U)
        for (uint32_t word = 0U; word <= UINT32_C(0xffff); ++word)
            if (rows_matching(rows, count, profile, word) > 1U) ++overlaps;
    return overlaps;
}

static unsigned count_decoded(unsigned profile) {
    unsigned decoded = 0U;
    for (uint32_t word = 0U; word <= UINT32_C(0xffff); ++word)
        if (rows_matching(db_rows, TABLE_ROW_COUNT, profile, word) != 0U) ++decoded;
    return decoded;
}

static int index_equals_rows(const char *profile_id, unsigned profile) {
    db_machine *machine = NULL;
    CHECK(db_create(profile_id, &machine) == DB_OK);
    for (uint32_t word = 0U; word <= UINT32_C(0xffff); ++word) {
        unsigned expected = 0U;
        for (size_t i = 0U; i < TABLE_ROW_COUNT; ++i)
            if ((db_rows[i].profiles & profile) != 0U && (word & db_rows[i].mask) == db_rows[i].match)
                expected = (unsigned)(i + 1U);
        CHECK(machine->decode[word] == expected);
    }
    db_destroy(machine);
    return 0;
}

static int test_decode_table(void) {
    CHECK(count_overlaps(db_rows, TABLE_ROW_COUNT) == 0U);
    puts("CONTROL table-rows-disjoint verified");
    CHECK(TABLE_ROW_COUNT == 182U);
    CHECK(count_decoded(DB_ROW_DIAGNOSTIC) == 14865U);
    CHECK(count_decoded(DB_ROW_SCENE) == 33876U);
    puts("CONTROL table-counts verified");
    if (index_equals_rows(DB_PROFILE_ID, DB_ROW_DIAGNOSTIC) != 0) return 1;
    if (index_equals_rows(DB_SCENE_PROFILE_ID, DB_ROW_SCENE) != 0) return 1;
    puts("CONTROL table-index-equals-rows verified");
    static const db_row overlapping[2] = {
        {UINT16_C(0xf000), UINT16_C(0xe000), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_MOV_IMM},
        {UINT16_C(0xff00), UINT16_C(0xe100), DB_ROW_DIAGNOSTIC | DB_ROW_SCENE, 0U, DB_OP_ADD_IMM}
    };
    CHECK(count_overlaps(overlapping, 2U) != 0U);
    puts("CONTROL table-overlap-detected refused");
    return 0;
}

int main(void) {
    if (test_whole_struct_atomicity() != 0) return 1;
    if (test_hidden_split_equality() != 0) return 1;
    if (test_initialize_resets_every_field() != 0) return 1;
    if (test_decode_table() != 0) return 1;
    puts("PASS: system_state_probe refusals leave the whole machine unchanged, hidden state is split-equal and initialize resets every field");
    return 0;
}
