/* Third-party vector harness: bounded record reader, exclusion predicates, census and judge.
 * The judge drives the shipped library through its private bus pointer; it never calls db_load or db_reset.
 * Failures print the file name, record index, reason and field name only; values are printed
 * only with --show-values, which the lane script never passes. */
#include "db_internal.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FILE_BYTES 394000U
#define RECORD_BYTES 788U
#define RECORD_COUNT 500U
#define STATE_WORDS 69U
#define STATE_HEADER_BYTES 8U
#define STATE_BYTES (STATE_HEADER_BYTES + STATE_WORDS * 4U)
#define CYCLE_COUNT 4U
#define CYCLE_BYTES 44U
#define CYCLES_HEADER_BYTES 12U
#define OPCODE_COUNT 5U
#define OPCODES_HEADER_BYTES 8U
#define MAX_FAILURES 3U

/* Format metadata read from the pinned files: the size field of a record and the header words. */
#define FORMAT_RECORD_SIZE UINT32_C(0x314)
#define FORMAT_STATE_SIZE UINT32_C(0x11c)
#define FORMAT_INITIAL_ID UINT32_C(1)
#define FORMAT_FINAL_ID UINT32_C(2)
#define FORMAT_CYCLES_HEADER_0 UINT32_C(0xbc)
#define FORMAT_CYCLES_HEADER_1 UINT32_C(3)
#define FORMAT_CYCLES_HEADER_2 UINT32_C(4)
#define FORMAT_OPCODES_HEADER_0 UINT32_C(0x1c)
#define FORMAT_OPCODES_HEADER_1 UINT32_C(4)

#define SR_MD UINT32_C(0x40000000)
#define SR_RB UINT32_C(0x20000000)

#define VECTOR_USAGE "usage: db-vector-judge --file PATH [--name NAME] [--census] [--show-values] [--reject-controls]\n" \
    "                       [--only-profile scene] [--lane float]\n" \
    "       db-vector-judge --coverage [--lane float] | --access-controls\n"

enum rule_index {
    RULE_TRAPA_NO_ENTRY = 0,
    RULE_PRIVILEGED_IN_USER,
    RULE_ENTERS_USER_MODE,
    RULE_RTE_SLOT_OLD_BANK,
    RULE_UNALIGNED_FETCH,
    RULE_ADDRESS_IN_USER,
    RULE_UNALIGNED_DATA,
    RULE_SELF_BRANCH,
    RULE_COUNT
};

static const char *const rule_names[RULE_COUNT] = {
    "trapa-no-entry", "privileged-in-user", "enters-user-mode", "rte-slot-old-bank",
    "unaligned-fetch", "address-in-user", "unaligned-data", "self-branch"
};

/* The float lane: its own ordered rule table, applied only with --lane float. */
#define SR_FD UINT32_C(0x00008000)
#define FLOAT_FPSCR_MASK UINT32_C(0x003fffff)
#define FLOAT_FPSCR_FR UINT32_C(0x00200000)
#define FLOAT_FPSCR_SZ UINT32_C(0x00100000)
#define FLOAT_FPSCR_PR UINT32_C(0x00080000)
#define FLOAT_FPSCR_DN UINT32_C(0x00040000)
#define FLOAT_FPSCR_ENABLE UINT32_C(0x00000f80)

enum float_rule_index {
    FRULE_FD_SET = 0,
    FRULE_RESERVED_RM,
    FRULE_DN_CLEAR,
    FRULE_ENABLE_BITS,
    FRULE_PR_SET,
    FRULE_SZ_PR_SET,
    FRULE_FPSCR_WRITE_REFUSED,
    FRULE_NAN_PATTERN,
    FRULE_NAN,
    FRULE_FTRC_DISAGREE,
    FRULE_UNALIGNED_DATA,
    FRULE_COUNT
};

static const char *const float_rule_names[FRULE_COUNT] = {
    "fd-set", "reserved-rm", "dn-clear", "enable-bits", "pr-set", "sz-pr-set", "fpscr-write-refused",
    "nan-pattern", "nan-operand-or-result", "ftrc-disagree", "unaligned-data"
};

#define MAX_RULE_COUNT FRULE_COUNT

static int float_lane; /* set once from the command line before any record is read */

typedef struct vector_state {
    uint32_t r[16];
    uint32_t bank[8];
    uint32_t fp0[16];
    uint32_t fp1[16];
    uint32_t pc, gbr, sr, ssr, spc, vbr, sgr, dbr, macl, mach, pr, fpscr, fpul;
} vector_state;

typedef struct vector_cycle {
    uint32_t actions, fetch_address, fetch_value, write_address;
    uint64_t write_value;
    uint32_t write_size, read_address;
    uint64_t read_value;
    uint32_t read_size;
} vector_cycle;

typedef struct vector_record {
    vector_state initial, final;
    vector_cycle cycles[CYCLE_COUNT];
    uint32_t opcodes[OPCODE_COUNT];
} vector_record;

static uint8_t file_bytes[FILE_BYTES + 1U];

static uint32_t le32(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) | ((uint32_t)bytes[2] << 16U) |
        ((uint32_t)bytes[3] << 24U);
}

static uint64_t le64(const uint8_t *bytes) {
    return (uint64_t)le32(bytes) | ((uint64_t)le32(bytes + 4U) << 32U);
}

static int read_state(const uint8_t *bytes, uint32_t id, vector_state *state) {
    if (le32(bytes) != FORMAT_STATE_SIZE || le32(bytes + 4U) != id) return 0;
    const uint8_t *word = bytes + STATE_HEADER_BYTES;
    for (unsigned i = 0U; i < 16U; ++i) state->r[i] = le32(word + 4U * i);
    for (unsigned i = 0U; i < 8U; ++i) state->bank[i] = le32(word + 64U + 4U * i);
    for (unsigned i = 0U; i < 16U; ++i) state->fp0[i] = le32(word + 96U + 4U * i);
    for (unsigned i = 0U; i < 16U; ++i) state->fp1[i] = le32(word + 160U + 4U * i);
    uint32_t *const tail[13] = {&state->pc, &state->gbr, &state->sr, &state->ssr, &state->spc,
        &state->vbr, &state->sgr, &state->dbr, &state->macl, &state->mach, &state->pr,
        &state->fpscr, &state->fpul};
    for (unsigned i = 0U; i < 13U; ++i) *tail[i] = le32(word + 224U + 4U * i);
    return 1;
}

/* Every size is checked before any index is formed: the caller proved the file is exactly
 * FILE_BYTES long, and the record offset is below RECORD_COUNT * RECORD_BYTES. */
static int read_record(const uint8_t *bytes, vector_record *record) {
    if (le32(bytes) != FORMAT_RECORD_SIZE) return 0;
    if (!read_state(bytes + 4U, FORMAT_INITIAL_ID, &record->initial)) return 0;
    if (!read_state(bytes + 4U + STATE_BYTES, FORMAT_FINAL_ID, &record->final)) return 0;
    const uint8_t *cycles = bytes + 4U + 2U * STATE_BYTES;
    if (le32(cycles) != FORMAT_CYCLES_HEADER_0 || le32(cycles + 4U) != FORMAT_CYCLES_HEADER_1 ||
        le32(cycles + 8U) != FORMAT_CYCLES_HEADER_2) return 0;
    for (unsigned i = 0U; i < CYCLE_COUNT; ++i) {
        const uint8_t *entry = cycles + CYCLES_HEADER_BYTES + (size_t)i * CYCLE_BYTES;
        vector_cycle *cycle = &record->cycles[i];
        cycle->actions = le32(entry);
        cycle->fetch_address = le32(entry + 4U);
        cycle->fetch_value = le32(entry + 8U);
        cycle->write_address = le32(entry + 12U);
        cycle->write_value = le64(entry + 16U);
        cycle->write_size = le32(entry + 24U);
        cycle->read_address = le32(entry + 28U);
        cycle->read_value = le64(entry + 32U);
        cycle->read_size = le32(entry + 40U);
    }
    const uint8_t *opcodes = cycles + CYCLES_HEADER_BYTES + (size_t)CYCLE_COUNT * CYCLE_BYTES;
    if (le32(opcodes) != FORMAT_OPCODES_HEADER_0 || le32(opcodes + 4U) != FORMAT_OPCODES_HEADER_1) return 0;
    for (unsigned i = 0U; i < OPCODE_COUNT; ++i) {
        record->opcodes[i] = le32(opcodes + OPCODES_HEADER_BYTES + 4U * i);
        if (record->opcodes[i] > UINT32_C(0xffff)) return 0;
    }
    return 1;
}

/* One bounded read of the whole file; returns 0 unless it is exactly FILE_BYTES long. */
static int read_file(const char *path) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) return 0;
    const size_t got = fread(file_bytes, 1U, FILE_BYTES + 1U, file);
    const int failed = ferror(file);
    const int closed = fclose(file);
    return failed == 0 && closed == 0 && got == FILE_BYTES;
}

/* ---- exclusion predicates: over the opcode and the initial state only, never a Core result ---- */
static int is_privileged_form(uint32_t opcode) {
    const uint32_t family = opcode & UINT32_C(0xf0ff);
    return opcode == UINT32_C(0x002b) ||
        family == UINT32_C(0x400e) || family == UINT32_C(0x402e) || family == UINT32_C(0x403e) ||
        family == UINT32_C(0x404e) || family == UINT32_C(0x4007) || family == UINT32_C(0x4027) ||
        family == UINT32_C(0x4037) || family == UINT32_C(0x4047) || family == UINT32_C(0x0002) ||
        family == UINT32_C(0x0022) || family == UINT32_C(0x0032) || family == UINT32_C(0x0042) ||
        family == UINT32_C(0x003a) || family == UINT32_C(0x4003) || family == UINT32_C(0x4023) ||
        family == UINT32_C(0x4033) || family == UINT32_C(0x4043) || family == UINT32_C(0x4032) ||
        family == UINT32_C(0x40fa) || family == UINT32_C(0x40f6) || family == UINT32_C(0x00fa) ||
        family == UINT32_C(0x40f2) || (opcode & UINT32_C(0xf08f)) == UINT32_C(0x4087) ||
        (opcode & UINT32_C(0xf08f)) == UINT32_C(0x408e) ||
        (opcode & UINT32_C(0xf08f)) == UINT32_C(0x0082) ||
        (opcode & UINT32_C(0xf08f)) == UINT32_C(0x4083) ||
        opcode == UINT32_C(0x001b) || opcode == UINT32_C(0x0038);
}

/* The first recorded read value: the input of LDC.L @Rm+,SR. */
static int recorded_read(const vector_record *record, uint32_t *value) {
    for (unsigned i = 0U; i < CYCLE_COUNT; ++i) {
        if ((record->cycles[i].actions & UINT32_C(1)) != 0U) {
            *value = (uint32_t)record->cycles[i].read_value;
            return 1;
        }
    }
    return 0;
}

static int effective_bank(uint32_t sr) {
    return (sr & SR_MD) != 0U && (sr & SR_RB) != 0U;
}

static int enters_user_mode(const vector_record *record) {
    const uint32_t opcode = record->opcodes[1];
    const unsigned n = (opcode >> 8U) & 15U;
    uint32_t value = 0U;
    if ((opcode & UINT32_C(0xf0ff)) == UINT32_C(0x400e)) return (record->initial.r[n] & SR_MD) == 0U;
    if ((opcode & UINT32_C(0xf0ff)) == UINT32_C(0x4007))
        return recorded_read(record, &value) != 0 && (value & SR_MD) == 0U;
    if (opcode == UINT32_C(0x002b)) return (record->initial.ssr & SR_MD) == 0U;
    return 0;
}

#define MAX_EFFECTIVE_ACCESSES 2U

typedef struct effective_access {
    int is_write;
    uint32_t address;
    unsigned size;
} effective_access;

static unsigned append_effective_access(effective_access accesses[MAX_EFFECTIVE_ACCESSES], unsigned count,
                                        int is_write, uint32_t address, unsigned size) {
    if (count >= MAX_EFFECTIVE_ACCESSES) return MAX_EFFECTIVE_ACCESSES + 1U;
    accesses[count] = (effective_access){is_write, address, size};
    return count + 1U;
}

/* Expected effective accesses come from the encoding and initial registers, never the Core trace. */
static unsigned data_accesses(const vector_record *record, effective_access accesses[MAX_EFFECTIVE_ACCESSES]) {
    const uint32_t opcode = record->opcodes[1];
    const unsigned n = (opcode >> 8U) & 15U;
    const unsigned m = (opcode >> 4U) & 15U;
    const uint32_t kind = opcode & UINT32_C(0xf00f);
    const uint32_t family = opcode & UINT32_C(0xf0ff);
    if (kind >= UINT32_C(0x2000) && kind <= UINT32_C(0x2002)) {
        return append_effective_access(accesses, 0U, 1, record->initial.r[n], 1U << (opcode & 3U));
    }
    if (kind == UINT32_C(0x2004) || kind == UINT32_C(0x2005)) {
        const unsigned size = kind == UINT32_C(0x2004) ? 1U : 2U;
        return append_effective_access(accesses, 0U, 1, record->initial.r[n] - size, size);
    }
    if ((opcode & UINT32_C(0xf000)) == UINT32_C(0x1000)) {
        return append_effective_access(accesses, 0U, 1,
                                       record->initial.r[n] + (opcode & 15U) * 4U, 4U);
    }
    if (kind == UINT32_C(0x2006)) {
        return append_effective_access(accesses, 0U, 1, record->initial.r[n] - 4U, 4U);
    }
    if (kind >= UINT32_C(0x6000) && kind <= UINT32_C(0x6002)) {
        return append_effective_access(accesses, 0U, 0, record->initial.r[m], 1U << (opcode & 3U));
    }
    if (kind == UINT32_C(0x6004) || kind == UINT32_C(0x6005) || kind == UINT32_C(0x6006)) {
        const unsigned size = kind == UINT32_C(0x6004) ? 1U : kind == UINT32_C(0x6005) ? 2U : 4U;
        return append_effective_access(accesses, 0U, 0, record->initial.r[m], size);
    }
    if (kind >= UINT32_C(0x000c) && kind <= UINT32_C(0x000e)) {
        const unsigned size = 1U << (opcode & 3U);
        return append_effective_access(accesses, 0U, 0, record->initial.r[m] + record->initial.r[0], size);
    }
    if (kind >= UINT32_C(0x0004) && kind <= UINT32_C(0x0006)) {
        const unsigned size = 1U << (opcode & 3U);
        return append_effective_access(accesses, 0U, 1, record->initial.r[n] + record->initial.r[0], size);
    }
    if ((opcode & UINT32_C(0xf000)) == UINT32_C(0x5000)) {
        return append_effective_access(accesses, 0U, 0,
                                       record->initial.r[m] + (opcode & 15U) * 4U, 4U);
    }
    /* The 8-bit-opcode forms keep the register in bits 7-4 (read here as m) and the displacement in bits 3-0. */
    if ((opcode & UINT32_C(0xff00)) == UINT32_C(0x8000)) {
        return append_effective_access(accesses, 0U, 1, record->initial.r[m] + (opcode & 15U), 1U);
    }
    if ((opcode & UINT32_C(0xff00)) == UINT32_C(0x8100)) {
        return append_effective_access(accesses, 0U, 1,
                                       record->initial.r[m] + (opcode & 15U) * 2U, 2U);
    }
    if ((opcode & UINT32_C(0xff00)) == UINT32_C(0x8500)) {
        return append_effective_access(accesses, 0U, 0,
                                       record->initial.r[m] + (opcode & 15U) * 2U, 2U);
    }
    if ((opcode & UINT32_C(0xff00)) == UINT32_C(0x8400)) {
        return append_effective_access(accesses, 0U, 0, record->initial.r[m] + (opcode & 15U), 1U);
    }
    if (family == UINT32_C(0x4007) || family == UINT32_C(0x4027) || family == UINT32_C(0x4037) ||
        family == UINT32_C(0x4047)) {
        return append_effective_access(accesses, 0U, 0, record->initial.r[n], 4U);
    }
    if (family == UINT32_C(0x4003) || family == UINT32_C(0x4023) || family == UINT32_C(0x4033) ||
        family == UINT32_C(0x4043) || family == UINT32_C(0x4032)) {
        return append_effective_access(accesses, 0U, 1, record->initial.r[n] - 4U, 4U);
    }
    if (family == UINT32_C(0x4022)) {
        return append_effective_access(accesses, 0U, 1, record->initial.r[n] - 4U, 4U);
    }
    if (family == UINT32_C(0x4026)) {
        return append_effective_access(accesses, 0U, 0, record->initial.r[n], 4U);
    }
    if (family == UINT32_C(0x4006) || family == UINT32_C(0x4016)) {
        return append_effective_access(accesses, 0U, 0, record->initial.r[n], 4U);
    }
    if (family == UINT32_C(0x4017)) {
        return append_effective_access(accesses, 0U, 0, record->initial.r[n], 4U);
    }
    if (family == UINT32_C(0x4002) || family == UINT32_C(0x4012)) {
        return append_effective_access(accesses, 0U, 1, record->initial.r[n] - 4U, 4U);
    }
    if (family == UINT32_C(0x4013)) {
        return append_effective_access(accesses, 0U, 1, record->initial.r[n] - 4U, 4U);
    }
    if (family == UINT32_C(0x00c3)) { /* MOVCA.L R0,@Rn is a longword write. */
        return append_effective_access(accesses, 0U, 1, record->initial.r[n], 4U);
    }
    if (family == UINT32_C(0x40f6) || (opcode & UINT32_C(0xf08f)) == UINT32_C(0x4087)) {
        return append_effective_access(accesses, 0U, 0, record->initial.r[n], 4U);
    }
    if (family == UINT32_C(0x40f2) || (opcode & UINT32_C(0xf08f)) == UINT32_C(0x4083)) {
        return append_effective_access(accesses, 0U, 1, record->initial.r[n] - 4U, 4U);
    }
    const uint32_t top_byte = opcode & UINT32_C(0xff00);
    if (top_byte == UINT32_C(0xc000) || top_byte == UINT32_C(0xc100) ||
        top_byte == UINT32_C(0xc200) || top_byte == UINT32_C(0xc400) ||
        top_byte == UINT32_C(0xc500) || top_byte == UINT32_C(0xc600)) {
        const unsigned size = (top_byte == UINT32_C(0xc000) || top_byte == UINT32_C(0xc400)) ? 1U :
            (top_byte == UINT32_C(0xc100) || top_byte == UINT32_C(0xc500)) ? 2U : 4U;
        const uint32_t address = record->initial.gbr + (opcode & UINT32_C(0xff)) * size;
        const int is_write = top_byte <= UINT32_C(0xc200);
        return append_effective_access(accesses, 0U, is_write, address, size);
    }
    if (top_byte == UINT32_C(0xcc00) || top_byte == UINT32_C(0xcd00) ||
        top_byte == UINT32_C(0xce00) || top_byte == UINT32_C(0xcf00)) {
        const uint32_t address = record->initial.gbr + record->initial.r[0];
        const unsigned count = append_effective_access(accesses, 0U, 0, address, 1U);
        if (top_byte == UINT32_C(0xcc00)) return count;
        return append_effective_access(accesses, count, 1, address, 1U);
    }
    if ((opcode & UINT32_C(0xf00f)) == UINT32_C(0x000f) ||
        (opcode & UINT32_C(0xf00f)) == UINT32_C(0x400f)) {
        const unsigned width = (opcode & UINT32_C(0xf000)) == UINT32_C(0x0000) ? 4U : 2U;
        unsigned count = append_effective_access(accesses, 0U, 0, record->initial.r[m], width);
        return append_effective_access(accesses, count, 0, record->initial.r[n], width);
    }
    if (family == UINT32_C(0x401b)) {
        const uint32_t address = record->initial.r[n];
        unsigned count = append_effective_access(accesses, 0U, 0, address, 1U);
        return append_effective_access(accesses, count, 1, address, 1U);
    }
    return 0U;
}

static int unaligned_data(const vector_record *record) {
    effective_access accesses[MAX_EFFECTIVE_ACCESSES];
    const unsigned count = data_accesses(record, accesses);
    if (count > MAX_EFFECTIVE_ACCESSES) return 1;
    for (unsigned i = 0U; i < count; ++i) {
        if ((accesses[i].size & (accesses[i].size - 1U)) != 0U ||
            (accesses[i].address & (accesses[i].size - 1U)) != 0U) return 1;
    }
    return 0;
}

static int branch_fetch_target(const vector_record *record, uint32_t *target) {
    const uint32_t opcode = record->opcodes[1];
    const uint32_t pc = record->initial.pc;
    const unsigned m = (opcode >> 8U) & 15U;
    const unsigned t = record->initial.sr & 1U;
    int32_t displacement = 0;
    int taken = 0;
    if ((opcode & UINT32_C(0xff00)) == UINT32_C(0x8d00) ||
        (opcode & UINT32_C(0xff00)) == UINT32_C(0x8900)) taken = t != 0U;
    else if ((opcode & UINT32_C(0xff00)) == UINT32_C(0x8f00) ||
             (opcode & UINT32_C(0xff00)) == UINT32_C(0x8b00)) taken = t == 0U;
    if (taken) {
        displacement = (int32_t)(opcode & UINT32_C(0xff));
        if ((displacement & 0x80) != 0) displacement -= 0x100;
        *target = pc + 4U + (uint32_t)(displacement * 2);
        return 1;
    }
    if ((opcode & UINT32_C(0xf000)) == UINT32_C(0xa000) ||
        (opcode & UINT32_C(0xf000)) == UINT32_C(0xb000)) {
        displacement = (int32_t)(opcode & UINT32_C(0x0fff));
        if ((displacement & 0x0800) != 0) displacement -= 0x1000;
        *target = pc + 4U + (uint32_t)(displacement * 2);
        return 1;
    }
    if ((opcode & UINT32_C(0xf0ff)) == UINT32_C(0x0023) ||
        (opcode & UINT32_C(0xf0ff)) == UINT32_C(0x0003)) {
        *target = pc + 4U + record->initial.r[m];
        return 1;
    }
    if ((opcode & UINT32_C(0xf0ff)) == UINT32_C(0x402b) ||
        (opcode & UINT32_C(0xf0ff)) == UINT32_C(0x400b)) {
        *target = record->initial.r[m];
        return 1;
    }
    if (opcode == UINT32_C(0x000b)) {
        *target = record->initial.pr;
        return 1;
    }
    if (opcode == UINT32_C(0x002b)) {
        *target = record->initial.spc;
        return 1;
    }
    return 0;
}

static int odd_fetch(const vector_record *record) {
    uint32_t target = 0U;
    if ((record->initial.pc & 1U) != 0U) return 1;
    return branch_fetch_target(record, &target) && (target & 1U) != 0U;
}

static int self_branch(const vector_record *record) {
    const uint32_t opcode = record->opcodes[1];
    const uint32_t family = opcode & UINT32_C(0xff00);
    const unsigned t = record->initial.sr & UINT32_C(1);
    return ((family == UINT32_C(0x8f00) && t == 0U) ||
            (family == UINT32_C(0x8d00) && t != 0U)) &&
        (opcode & UINT32_C(0xff)) == UINT32_C(0xfe);
}

/* User mode can address U0 and the store-queue window; the other P-area addresses are errors.
 * OCB operations use Rn to select a cache block, so do not impose data-transfer alignment on them. */
static int address_in_user(const vector_record *record) {
    const uint32_t opcode = record->opcodes[1];
    const uint32_t family = opcode & UINT32_C(0xf0ff);
    const unsigned n = (opcode >> 8U) & 15U;
    const uint32_t address = record->initial.r[n];
    const int address_form = family == UINT32_C(0x00c3) || family == UINT32_C(0x0093) ||
        family == UINT32_C(0x00a3) || family == UINT32_C(0x00b3);
    return address_form && (record->initial.sr & SR_MD) == 0U && address >= UINT32_C(0x80000000) &&
        (address < UINT32_C(0xe0000000) || address >= UINT32_C(0xe4000000));
}

/* First-match rule index, or -1 when the record is admitted. */
static int classify(const vector_record *record) {
    const uint32_t opcode = record->opcodes[1];
    if ((opcode & UINT32_C(0xff00)) == UINT32_C(0xc300)) return RULE_TRAPA_NO_ENTRY;
    if ((record->initial.sr & SR_MD) == 0U && is_privileged_form(opcode)) return RULE_PRIVILEGED_IN_USER;
    if (enters_user_mode(record)) return RULE_ENTERS_USER_MODE;
    if (opcode == UINT32_C(0x002b) &&
        effective_bank(record->initial.sr) != effective_bank(record->initial.ssr)) return RULE_RTE_SLOT_OLD_BANK;
    if (odd_fetch(record)) return RULE_UNALIGNED_FETCH;
    if (address_in_user(record)) return RULE_ADDRESS_IN_USER;
    if (unaligned_data(record)) return RULE_UNALIGNED_DATA;
    if (self_branch(record)) return RULE_SELF_BRANCH;
    return -1;
}

/* ---- float lane predicates: over the opcode and the initial state, and for arithmetic the recorded result ---- */
/* A binary32 NaN of either kind: exponent all ones, fraction not zero. Written here from the encoding. */
static int float_is_nan(uint32_t bits) {
    return (bits & UINT32_C(0x7f800000)) == UINT32_C(0x7f800000) && (bits & UINT32_C(0x007fffff)) != 0U;
}

/* An FPSCR value an LDS would store: only the low 22 bits are kept, and PR, rounding mode 2 or 3, DN clear or
 * an enable bit make the value unsupported. */
static int float_fpscr_refused(uint32_t value) {
    const uint32_t kept = value & FLOAT_FPSCR_MASK;
    return (kept & FLOAT_FPSCR_PR) != 0U || (kept & 3U) >= 2U || (kept & FLOAT_FPSCR_DN) == 0U ||
        (kept & FLOAT_FPSCR_ENABLE) != 0U;
}

/* The data access of the float memory forms, from the encoding and the initial registers (never the Core): the
 * plain, post-increment, pre-decrement and R0-indexed FMOV forms. Single forms move 4 bytes and are aligned at a
 * multiple of 4; with SZ set they move a pair of 8 bytes aligned at a multiple of 8. Pre-decrement stores use
 * the register minus the size. FMOV between registers, FRCHG and FSCHG have no access. */
static unsigned float_data_accesses(const vector_record *record, effective_access accesses[MAX_EFFECTIVE_ACCESSES]) {
    const uint32_t opcode = record->opcodes[1];
    const unsigned n = (opcode >> 8U) & 15U;
    const unsigned m = (opcode >> 4U) & 15U;
    const unsigned size = (record->initial.fpscr & FLOAT_FPSCR_SZ) != 0U ? 8U : 4U;
    /* FPUL and FPSCR memory transfers: post-increment loads read at Rm, pre-decrement stores write at Rn minus 4.
     * The register forms (LDS and STS without a memory operand) have no access. */
    if ((opcode & UINT32_C(0xf0ff)) == UINT32_C(0x4056) || (opcode & UINT32_C(0xf0ff)) == UINT32_C(0x4066))
        return append_effective_access(accesses, 0U, 0, record->initial.r[n], 4U);
    if ((opcode & UINT32_C(0xf0ff)) == UINT32_C(0x4052) || (opcode & UINT32_C(0xf0ff)) == UINT32_C(0x4062))
        return append_effective_access(accesses, 0U, 1, record->initial.r[n] - 4U, 4U);
    if ((opcode & UINT32_C(0xf000)) != UINT32_C(0xf000)) return 0U;
    switch (opcode & UINT32_C(0xf)) {
    case 6U: return append_effective_access(accesses, 0U, 0, record->initial.r[m] + record->initial.r[0], size);
    case 7U: return append_effective_access(accesses, 0U, 1, record->initial.r[n] + record->initial.r[0], size);
    case 8U: case 9U: return append_effective_access(accesses, 0U, 0, record->initial.r[m], size);
    case 10U: return append_effective_access(accesses, 0U, 1, record->initial.r[n], size);
    case 11U: return append_effective_access(accesses, 0U, 1, record->initial.r[n] - size, size);
    default: return 0U;
    }
}

/* The word the recorded post-increment load of an FPSCR value read: the first recorded 4-byte read. A record with
 * no read leaves the value at zero, which the access check then reports as a missing access. */
static uint32_t float_recorded_load(const vector_record *record) {
    for (unsigned i = 0U; i < CYCLE_COUNT; ++i)
        if ((record->cycles[i].actions & UINT32_C(1)) != 0U && record->cycles[i].read_size == 4U)
            return (uint32_t)record->cycles[i].read_value;
    return UINT32_C(0x00040000);
}

/* First-match float rule index, or -1 when the record is admitted. The front register view is fp1. */
static int classify_float(const vector_record *record) {
    const uint32_t opcode = record->opcodes[1];
    const uint32_t fpscr = record->initial.fpscr;
    const unsigned n = (opcode >> 8U) & 15U;
    const unsigned m = (opcode >> 4U) & 15U;
    if ((record->initial.sr & SR_FD) != 0U) return FRULE_FD_SET;
    if ((fpscr & 3U) >= 2U) return FRULE_RESERVED_RM;
    if ((fpscr & FLOAT_FPSCR_DN) == 0U) return FRULE_DN_CLEAR;
    if ((fpscr & FLOAT_FPSCR_ENABLE) != 0U) return FRULE_ENABLE_BITS;
    if ((fpscr & FLOAT_FPSCR_PR) != 0U) return (fpscr & FLOAT_FPSCR_SZ) != 0U ? FRULE_SZ_PR_SET : FRULE_PR_SET;
    if ((opcode & UINT32_C(0xf0ff)) == UINT32_C(0x406a) && float_fpscr_refused(record->initial.r[n]))
        return FRULE_FPSCR_WRITE_REFUSED;
    if ((opcode & UINT32_C(0xf0ff)) == UINT32_C(0x4066) && float_fpscr_refused(float_recorded_load(record)))
        return FRULE_FPSCR_WRITE_REFUSED;
    const int is_fdiv = (opcode & UINT32_C(0xf00f)) == UINT32_C(0xf003);
    const int is_fsqrt = (opcode & UINT32_C(0xf0ff)) == UINT32_C(0xf06d);
    const int is_fmac = (opcode & UINT32_C(0xf00f)) == UINT32_C(0xf00e);
    const uint32_t recorded = record->final.fp1[n];
    /* The manual fixes the canonical quiet NaN H'7FBFFFFF as the invalid-operation result of FDIV, FSQRT and FMAC;
     * a recorded NaN with another pattern is excluded, never rewritten. */
    if ((is_fdiv || is_fsqrt || is_fmac) && float_is_nan(recorded) && recorded != UINT32_C(0x7fbfffff))
        return FRULE_NAN_PATTERN;
    if ((opcode & UINT32_C(0xf00c)) == UINT32_C(0xf000) && (opcode & UINT32_C(0x3)) != 3U &&
        (float_is_nan(record->initial.fp1[n]) || float_is_nan(record->initial.fp1[m]) || float_is_nan(recorded)))
        return FRULE_NAN;
    if ((is_fdiv && (float_is_nan(record->initial.fp1[n]) || float_is_nan(record->initial.fp1[m]) ||
                     float_is_nan(recorded))) ||
        (is_fsqrt && (float_is_nan(record->initial.fp1[n]) || float_is_nan(recorded))) ||
        (is_fmac && (float_is_nan(record->initial.fp1[0]) || float_is_nan(record->initial.fp1[m]) ||
                     float_is_nan(record->initial.fp1[n]) || float_is_nan(recorded)))) return FRULE_NAN;
    /* FTRC: a positive source of at least 2^31 (exponent field 158 or more, or +INF) has the manual result +MAX
     * (H'7FFFFFFF); a record with another FPUL is listed and never compared. The source is FRm in bits 11..8. */
    if ((opcode & UINT32_C(0xf0ff)) == UINT32_C(0xf03d)) {
        const uint32_t source = record->initial.fp1[n];
        const uint32_t exponent = (source >> 23U) & UINT32_C(0xff);
        const int positive_overflow = (source & UINT32_C(0x80000000)) == 0U &&
            ((exponent >= 158U && exponent < 255U) || source == UINT32_C(0x7f800000));
        if (positive_overflow && record->final.fpul != UINT32_C(0x7fffffff)) return FRULE_FTRC_DISAGREE;
    }
    effective_access accesses[MAX_EFFECTIVE_ACCESSES];
    const unsigned count = float_data_accesses(record, accesses);
    for (unsigned i = 0U; i < count && i < MAX_EFFECTIVE_ACCESSES; ++i)
        if ((accesses[i].address & (accesses[i].size - 1U)) != 0U) return FRULE_UNALIGNED_DATA;
    return -1;
}

/* PC-relative literal whose address does not fit 32 bits: the Core faults there, so a count above
 * zero stops the lane for a decision. */
static int literal_over_32_bits(const vector_record *record) {
    const uint32_t opcode = record->opcodes[1];
    const uint64_t pc = record->initial.pc;
    uint64_t address = 0U;
    if ((opcode & UINT32_C(0xf000)) == UINT32_C(0x9000)) address = pc + 4U + (uint64_t)(opcode & 0xffU) * 2U;
    else if ((opcode & UINT32_C(0xf000)) == UINT32_C(0xd000))
        address = ((pc + 4U) & ~UINT64_C(3)) + (uint64_t)(opcode & 0xffU) * 4U;
    return address > UINT32_MAX;
}

/* ---- judge: one instance, private state set per record, every access answered from the record ---- */
#define MAX_ACCESSES 8U
#define RUN_BUDGET 4U

typedef struct recorded_access {
    int is_write;
    uint32_t address;
    unsigned size;
    uint64_t value;
} recorded_access;

typedef struct judge_context {
    const vector_record *record;
    recorded_access expected[MAX_ACCESSES];
    unsigned expected_count;
    unsigned next;
    unsigned extra_index;
    unsigned mismatch_index;
    unsigned access_error;
    int extra;
    int mismatch;
    uint32_t fetch_expected[CYCLE_COUNT];
    unsigned fetch_expected_count;
    uint32_t fetch_seen[MAX_ACCESSES];
    unsigned fetch_seen_count;
} judge_context;

enum access_error {
    ACCESS_ERROR_NONE = 0U,
    ACCESS_ERROR_INVALID_SIZE,
    ACCESS_ERROR_OVERFLOW
};

static uint32_t width_mask(unsigned width) {
    return width >= 4U ? UINT32_MAX : (UINT32_C(1) << (8U * width)) - 1U;
}

static int valid_access_size(unsigned size) {
    /* The current Core bus returns uint32_t; this integer lane judges byte, word and long accesses. */
    return size == 1U || size == 2U || size == 4U;
}

static int append_expected_access(judge_context *judge, const recorded_access *access) {
    if (float_lane && access->size == 8U) {
        /* The corpus records a pair as one 8-byte cycle: the low word sits at the recorded address and the high
         * word four bytes above it. The Core performs two 4-byte accesses, so the record is read as two. */
        const recorded_access low = {access->is_write, access->address, 4U, access->value & UINT32_MAX};
        const recorded_access high = {access->is_write, access->address + 4U, 4U, access->value >> 32U};
        return append_expected_access(judge, &low) && append_expected_access(judge, &high);
    }
    if (!valid_access_size(access->size)) {
        judge->access_error = ACCESS_ERROR_INVALID_SIZE;
        return 0;
    }
    if (judge->expected_count >= MAX_ACCESSES) {
        judge->access_error = ACCESS_ERROR_OVERFLOW;
        return 0;
    }
    judge->expected[judge->expected_count++] = *access;
    return 1;
}

static uint16_t bus_fetch(void *context, uint32_t address) {
    judge_context *judge = context;
    const uint32_t offset = address - judge->record->initial.pc;
    if (judge->fetch_seen_count < MAX_ACCESSES) judge->fetch_seen[judge->fetch_seen_count] = address;
    ++judge->fetch_seen_count;
    if (offset < 8U && (offset & 1U) == 0U) return (uint16_t)judge->record->opcodes[offset / 2U];
    return (uint16_t)judge->record->opcodes[4];
}

static const recorded_access *next_access(judge_context *judge) {
    if (judge->next >= judge->expected_count) {
        if (!judge->extra) judge->extra_index = judge->next;
        judge->extra = 1;
        ++judge->next;
        return NULL;
    }
    return &judge->expected[judge->next++];
}

static uint32_t bus_read(void *context, uint32_t address, unsigned width) {
    judge_context *judge = context;
    const unsigned index = judge->next;
    const recorded_access *access = next_access(judge);
    if (access == NULL) return 0U;
    if (access->is_write || access->address != address || access->size != width) {
        if (!judge->mismatch) judge->mismatch_index = index;
        judge->mismatch = 1;
        return 0U;
    }
    return (uint32_t)access->value & width_mask(width);
}

static void bus_write(void *context, uint32_t address, unsigned width, uint32_t value) {
    judge_context *judge = context;
    const unsigned index = judge->next;
    const recorded_access *access = next_access(judge);
    if (access == NULL) return;
    if (!access->is_write || access->address != address || access->size != width ||
        ((uint32_t)access->value & width_mask(width)) != (value & width_mask(width))) {
        if (!judge->mismatch) judge->mismatch_index = index;
        judge->mismatch = 1;
    }
}

static void expect_accesses(judge_context *judge, const vector_record *record) {
    judge->record = record;
    judge->expected_count = 0U;
    judge->fetch_expected_count = 0U;
    judge->access_error = ACCESS_ERROR_NONE;
    /* Cycle records are chronological bus observations. Accesses can trail their opcode fetch by one
     * cycle, so never pair cycle i with opcode i. A same-cycle read/write is emitted read-first, the
     * required order for the read-modify-write forms represented by both fields. */
    for (unsigned i = 0U; i < CYCLE_COUNT; ++i) {
        const vector_cycle *cycle = &record->cycles[i];
        if ((cycle->actions & UINT32_C(4)) != 0U) judge->fetch_expected[judge->fetch_expected_count++] = cycle->fetch_address;
        if ((cycle->actions & UINT32_C(1)) != 0U) {
            const recorded_access read = {0, cycle->read_address, cycle->read_size, cycle->read_value};
            if (!append_expected_access(judge, &read)) break;
        }
        if ((cycle->actions & UINT32_C(2)) != 0U) {
            const recorded_access write = {1, cycle->write_address, cycle->write_size, cycle->write_value};
            if (!append_expected_access(judge, &write)) break;
        }
    }
    judge->next = judge->extra_index = judge->mismatch_index = 0U;
    judge->extra = judge->mismatch = 0;
    judge->fetch_seen_count = 0U;
}

static void load_state(db_machine *machine, const vector_state *state) {
    memcpy(machine->state.gpr, state->r, sizeof(machine->state.gpr));
    memcpy(machine->bank, state->bank, sizeof(machine->bank));
    machine->state.pc = state->pc;
    machine->gbr = state->gbr;
    machine->state.t = state->sr & UINT32_C(1);
    machine->sr = state->sr & ~UINT32_C(1);
    machine->ssr = state->ssr;
    machine->spc = state->spc;
    machine->sgr = state->sgr;
    machine->vbr = state->vbr;
    machine->pr = state->pr;
    machine->mach = state->mach;
    machine->macl = state->macl;
    machine->state.retired = 0U;
    machine->state.pending_branch = 0U;
    machine->state.branch_target = 0U;
    machine->state.loaded = 1U;
    machine->tmu_wake = UINT64_MAX;
}

/* Float lane state: the recorded fp1 is the front (FR) register view and fp0 the back (XF) view, whatever FPSCR.FR
 * holds; FPSCR.FR only names the physical bank behind each view. FPSCR keeps its low 22 bits. */
static unsigned front_base(uint32_t fpscr) {
    return (fpscr & FLOAT_FPSCR_FR) != 0U ? 16U : 0U;
}

static void load_float_state(db_machine *machine, const vector_state *state) {
    const unsigned front = front_base(state->fpscr);
    memcpy(&machine->fr[front], state->fp1, sizeof(state->fp1));
    memcpy(&machine->fr[front ^ 16U], state->fp0, sizeof(state->fp0));
    machine->fpscr = state->fpscr & FLOAT_FPSCR_MASK;
    machine->fpul = state->fpul;
}

typedef struct verdict {
    const char *reason;
    char field[24];
    uint32_t expected, actual;
} verdict;

static void set_verdict(verdict *out, const char *reason, const char *prefix, unsigned index, uint32_t expected,
                        uint32_t actual) {
    out->reason = reason;
    (void)snprintf(out->field, sizeof(out->field), "%s%u", prefix, index);
    out->expected = expected;
    out->actual = actual;
}

static int differs(verdict *out, const char *prefix, unsigned index, uint32_t expected, uint32_t actual) {
    if (expected == actual) return 0;
    set_verdict(out, "wrong_register", prefix, index, expected, actual);
    return 1;
}

static int check_registers(verdict *out, const db_machine *machine, const vector_state *want) {
    for (unsigned i = 0U; i < 16U; ++i) if (differs(out, "r", i, want->r[i], machine->state.gpr[i])) return 1;
    for (unsigned i = 0U; i < 8U; ++i) if (differs(out, "bank", i, want->bank[i], machine->bank[i])) return 1;
    if (differs(out, "pc", 0U, want->pc, machine->state.pc)) return 1;
    if (differs(out, "gbr", 0U, want->gbr, machine->gbr)) return 1;
    if (differs(out, "sr", 0U, want->sr, machine->sr | (machine->state.t & 1U))) return 1;
    if (differs(out, "pr", 0U, want->pr, machine->pr)) return 1;
    if (differs(out, "mach", 0U, want->mach, machine->mach)) return 1;
    if (differs(out, "macl", 0U, want->macl, machine->macl)) return 1;
    return differs(out, "ssr", 0U, want->ssr, machine->ssr) || differs(out, "spc", 0U, want->spc, machine->spc) ||
        differs(out, "sgr", 0U, want->sgr, machine->sgr) || differs(out, "vbr", 0U, want->vbr, machine->vbr);
}

/* Registers the Core does not model must be unchanged by the recorded instruction. */
static int check_unmodelled(verdict *out, const vector_record *record) {
    const vector_state *a = &record->initial;
    const vector_state *b = &record->final;
    if (float_lane) {
        if (a->dbr == b->dbr) return 0;
        set_verdict(out, "unmodelled_register_changed", "dbr", 0U, a->dbr, b->dbr);
        return 1;
    }
    for (unsigned i = 0U; i < 16U; ++i) {
        if (a->fp0[i] != b->fp0[i]) { set_verdict(out, "unmodelled_register_changed", "fp0_", i, a->fp0[i], b->fp0[i]); return 1; }
        if (a->fp1[i] != b->fp1[i]) { set_verdict(out, "unmodelled_register_changed", "fp1_", i, a->fp1[i], b->fp1[i]); return 1; }
    }
    const struct { const char *name; uint32_t before, after; } singles[] = {
        {"dbr", a->dbr, b->dbr},
        {"fpscr", a->fpscr, b->fpscr}, {"fpul", a->fpul, b->fpul}
    };
    for (unsigned i = 0U; i < sizeof(singles) / sizeof(singles[0]); ++i) {
        if (singles[i].before != singles[i].after) {
            set_verdict(out, "unmodelled_register_changed", singles[i].name, 0U, singles[i].before, singles[i].after);
            return 1;
        }
    }
    return 0;
}

/* Float lane: the whole float register file, FPSCR (the masked value the Core must hold) and FPUL. */
static int check_float_registers(verdict *out, const db_machine *machine, const vector_state *want) {
    const unsigned front = front_base(want->fpscr);
    for (unsigned i = 0U; i < 16U; ++i) if (differs(out, "fr", i, want->fp1[i], machine->fr[front + i])) return 1;
    for (unsigned i = 0U; i < 16U; ++i) if (differs(out, "xf", i, want->fp0[i], machine->fr[(front ^ 16U) + i])) return 1;
    if (differs(out, "fpscr", 0U, want->fpscr & FLOAT_FPSCR_MASK, machine->fpscr)) return 1;
    return differs(out, "fpul", 0U, want->fpul, machine->fpul);
}

/* The first failing reason of one admitted record, in the fixed order: profile_mismatch, core_stop,
 * missing_access, extra_access, access_mismatch, fetch_mismatch, wrong_register, unmodelled_register_changed.
 * profile_mismatch means the machine given to the judge has no decode row for the word under test. */
static int judge_record(db_machine *machine, judge_context *judge, const vector_record *record, verdict *out) {
    db_run_result result = {0};
    if (machine->decode[record->opcodes[1]] == 0U) {
        set_verdict(out, "profile_mismatch", "opcode", 1U, 0U, 0U);
        return 1;
    }
    expect_accesses(judge, record);
    if (judge->access_error == ACCESS_ERROR_INVALID_SIZE) {
        set_verdict(out, "invalid_access_size", "access", 0U, 0U, 0U);
        return 1;
    }
    if (judge->access_error == ACCESS_ERROR_OVERFLOW) {
        set_verdict(out, "access_overflow", "access", judge->expected_count, MAX_ACCESSES,
                    judge->expected_count + 1U);
        return 1;
    }
    load_state(machine, &record->initial);
    if (float_lane) load_float_state(machine, &record->initial);
    const db_status status = db_run(machine, RUN_BUDGET, &result);
    if (status != DB_OK || result.stop != DB_STOP_BUDGET || result.retired != RUN_BUDGET) {
        set_verdict(out, "core_stop", "stop", (unsigned)result.stop, RUN_BUDGET, result.retired);
        return 1;
    }
    if (judge->next < judge->expected_count) {
        set_verdict(out, "missing_access", "access", judge->next, judge->expected_count, judge->next);
        return 1;
    }
    if (judge->extra) {
        set_verdict(out, "extra_access", "access", judge->extra_index, judge->expected_count, judge->next);
        return 1;
    }
    if (judge->mismatch) {
        set_verdict(out, "access_mismatch", "access", judge->mismatch_index, 0U, 0U);
        return 1;
    }
    unsigned compared = judge->fetch_seen_count < judge->fetch_expected_count ? judge->fetch_seen_count : judge->fetch_expected_count;
    if (judge->fetch_seen_count != judge->fetch_expected_count) {
        set_verdict(out, "fetch_mismatch", "fetch", compared, judge->fetch_expected_count, judge->fetch_seen_count);
        return 1;
    }
    for (unsigned i = 0U; i < compared; ++i) {
        if (judge->fetch_seen[i] != judge->fetch_expected[i]) {
            set_verdict(out, "fetch_mismatch", "fetch", i, judge->fetch_expected[i], judge->fetch_seen[i]);
            return 1;
        }
    }
    if (check_registers(out, machine, &record->final)) return 1;
    if (float_lane && check_float_registers(out, machine, &record->final)) return 1;
    return check_unmodelled(out, record);
}

typedef struct options {
    const char *path;
    const char *name;
    int census;
    int show_values;
    int coverage;
    int reject_controls;
    int access_controls;
    int only_scene;
    int float_lane;
} options;

static db_bus judge_bus;
static judge_context judge_state;

/* The machine that decodes the word under test: the scene machine when its table has a row for it (every form
 * judged before the program profile), otherwise the program machine. --only-profile scene never falls back. */
typedef struct machine_pair {
    db_machine *scene;
    db_machine *program;
    int only_scene;
} machine_pair;

static db_machine *pick_machine(const machine_pair *pair, uint32_t opcode) {
    if (pair->only_scene || pair->scene->decode[opcode & UINT32_C(0xffff)] != 0U) return pair->scene;
    return pair->program;
}

static void attach_judge_bus(db_machine *machine) {
    judge_bus.fetch = bus_fetch;
    judge_bus.read = bus_read;
    judge_bus.write = bus_write;
    judge_bus.context = &judge_state;
    machine->bus = &judge_bus;
}

/* ---- coverage: which of the 65536 words does the Core decode? ---- */
#define COVERAGE_PC UINT32_C(0x8c000100)
#define COVERAGE_BASE UINT32_C(0x40100000)
#define COVERAGE_WORDS_PER_LINE 32U

static uint32_t coverage_word;

static uint16_t coverage_fetch(void *context, uint32_t address) {
    (void)context;
    return address == COVERAGE_PC ? (uint16_t)coverage_word : UINT16_C(0x0009);
}

static uint32_t coverage_read(void *context, uint32_t address, unsigned width) {
    (void)context;
    (void)address;
    /* In the float lane the value also carries DN, so an FPSCR memory load of it is accepted. */
    return (SR_MD | UINT32_C(0x00100000) | (float_lane ? FLOAT_FPSCR_DN : 0U)) & width_mask(width);
}

static void coverage_write(void *context, uint32_t address, unsigned width, uint32_t value) {
    (void)context;
    (void)address;
    (void)width;
    (void)value;
}

/* A benign private state: MD set, BL clear, even SPC, aligned registers that carry the MD bit. */
static void benign_state(vector_state *state) {
    memset(state, 0, sizeof(*state));
    for (unsigned i = 0U; i < 16U; ++i) state->r[i] = COVERAGE_BASE + 0x1000U * i;
    for (unsigned i = 0U; i < 8U; ++i) state->bank[i] = COVERAGE_BASE + 0x20000U + 0x1000U * i;
    state->pc = COVERAGE_PC;
    state->sr = SR_MD;
    state->ssr = SR_MD;
    state->spc = COVERAGE_PC + UINT32_C(0x100);
    state->vbr = UINT32_C(0x8c000000);
}

static int run_coverage(void) {
    db_machine *machine = NULL, *program = NULL;
    static db_bus bus;
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK) return 2;
    if (db_create(DB_PROGRAM_PROFILE_ID, &program) != DB_OK) {
        db_destroy(machine);
        return 2;
    }
    bus.fetch = coverage_fetch;
    bus.read = coverage_read;
    bus.write = coverage_write;
    machine->bus = &bus;
    program->bus = &bus;
    vector_state state;
    benign_state(&state);
    if (float_lane) {
        /* Float coverage: registers that carry DN so an FPSCR load is accepted, and the initial FPSCR. */
        for (unsigned i = 0U; i < 16U; ++i) state.r[i] |= FLOAT_FPSCR_DN;
        state.fpscr = DB_FPSCR_INITIAL;
    }
    unsigned decoded = 0U, line = 0U;
    for (uint32_t word = 0U; word <= UINT32_C(0xffff); ++word) {
        db_run_result result;
        coverage_word = word;
        load_state(machine, &state);
        if (float_lane) load_float_state(machine, &state);
        const db_status status = db_run(machine, 1U, &result);
        if (status == DB_OK && result.stop == DB_STOP_UNSUPPORTED_OPCODE) {
            /* The union of both machines: a word the scene machine refuses may still decode in the program machine. */
            load_state(program, &state);
            if (float_lane) load_float_state(program, &state);
            if (db_run(program, 1U, &result) != DB_OK || result.stop == DB_STOP_UNSUPPORTED_OPCODE) continue;
        }
        (void)printf("%s %04x", line == 0U ? "WORDS" : "", (unsigned)word);
        if (line + 1U == COVERAGE_WORDS_PER_LINE) (void)fputc('\n', stdout);
        line = (line + 1U) % COVERAGE_WORDS_PER_LINE;
        ++decoded;
    }
    if (line != 0U) (void)fputc('\n', stdout);
    db_destroy(machine);
    db_destroy(program);
    (void)printf("DECODED %u\n", decoded);
    return 0;
}

/* ---- reject controls: three wrong expectations on in-memory copies of one admitted load record ---- */
static int has_read(const vector_record *record) {
    for (unsigned i = 0U; i < CYCLE_COUNT; ++i) if ((record->cycles[i].actions & UINT32_C(1)) != 0U) return 1;
    return 0;
}

static int control_expect(db_machine *machine, const vector_record *copy, const char *reason) {
    verdict verdict_value;
    if (!judge_record(machine, &judge_state, copy, &verdict_value) || strcmp(verdict_value.reason, reason) != 0) {
        (void)fprintf(stderr, "CONTROL %s not rejected for its own reason\n", reason);
        return 0;
    }
    (void)printf("CONTROL %s rejected\n", reason);
    return 1;
}

/* Float lane reject controls on in-memory copies of one admitted record. An arithmetic file gets three wrong
 * expectations (the sum recorded in the source register instead of the destination, a wrong FPSCR, a result one
 * unit in the last place off); a memory file gets a missing access and an extra access. Each must be rejected for
 * its own reason and at its own field. */
static int float_control(db_machine *machine, const vector_record *copy, const char *label, const char *reason,
                         const char *field_prefix) {
    verdict value;
    if (!judge_record(machine, &judge_state, copy, &value) || strcmp(value.reason, reason) != 0 ||
        strncmp(value.field, field_prefix, strlen(field_prefix)) != 0) {
        (void)fprintf(stderr, "CONTROL %s not rejected for its own reason\n", label);
        return 0;
    }
    (void)printf("CONTROL %s rejected\n", label);
    return 1;
}

static int run_float_reject_controls(db_machine *machine, const char *name) {
    static vector_record chosen, copy;
    int found = 0;
    for (unsigned index = 0U; index < RECORD_COUNT && !found; ++index) {
        if (!read_record(file_bytes + (size_t)index * RECORD_BYTES, &chosen)) {
            (void)fprintf(stderr, "FORMAT file=%s index=%u reason=bad_magic\n", name, index);
            return 2;
        }
        if (classify_float(&chosen) >= 0) continue;
        if ((chosen.opcodes[1] & UINT32_C(0xf00f)) == UINT32_C(0xf000)) {
            const unsigned n = (chosen.opcodes[1] >> 8U) & 15U;
            const unsigned m = (chosen.opcodes[1] >> 4U) & 15U;
            found = n != m && chosen.final.fp1[n] != chosen.initial.fp1[n];
        } else if ((chosen.opcodes[1] & UINT32_C(0xf0ff)) == UINT32_C(0xf03d) ||
                   (chosen.opcodes[1] & UINT32_C(0xf00f)) == UINT32_C(0xf005) ||
                   (chosen.opcodes[1] & UINT32_C(0xf00f)) == UINT32_C(0xf003) ||
                   (chosen.opcodes[1] & UINT32_C(0xf00f)) == UINT32_C(0xf00e)) {
            found = 1; /* FTRC, FCMP/GT, FDIV and FMAC: the first admitted record carries the expected FPUL, T bit or FRn */
        } else {
            found = has_read(&chosen);
        }
    }
    if (!found) {
        (void)fprintf(stderr, "CONTROL file=%s has no admitted record for the float controls\n", name);
        return 1;
    }
    verdict unaltered;
    copy = chosen;
    if (judge_record(machine, &judge_state, &copy, &unaltered)) {
        (void)fputs("CONTROL the unaltered record was refused\n", stderr);
        return 1;
    }
    if ((chosen.opcodes[1] & UINT32_C(0xf0ff)) == UINT32_C(0xf03d)) {
        copy = chosen; /* an expected FPUL one unit off */
        copy.final.fpul += 1U;
        return float_control(machine, &copy, "ftrc_wrong_fpul", "wrong_register", "fpul") ? 0 : 1;
    }
    if ((chosen.opcodes[1] & UINT32_C(0xf00f)) == UINT32_C(0xf005)) {
        copy = chosen; /* the T bit expected the other way */
        copy.final.sr ^= UINT32_C(1);
        return float_control(machine, &copy, "fcmp_gt_wrong_t", "wrong_register", "sr") ? 0 : 1;
    }
    if ((chosen.opcodes[1] & UINT32_C(0xf00f)) == UINT32_C(0xf003)) {
        const unsigned n = (chosen.opcodes[1] >> 8U) & 15U;
        copy = chosen; /* the quotient expected one ulp off */
        copy.final.fp1[n] += 1U;
        return float_control(machine, &copy, "fdiv_wrong_fr", "wrong_register", "fr") ? 0 : 1;
    }
    if ((chosen.opcodes[1] & UINT32_C(0xf00f)) == UINT32_C(0xf00e)) {
        const unsigned n = (chosen.opcodes[1] >> 8U) & 15U;
        copy = chosen; /* the fused result expected one ulp off */
        copy.final.fp1[n] += 1U;
        return float_control(machine, &copy, "fmac_wrong_fr", "wrong_register", "fr") ? 0 : 1;
    }
    if ((chosen.opcodes[1] & UINT32_C(0xf00f)) == UINT32_C(0xf000)) {
        const unsigned n = (chosen.opcodes[1] >> 8U) & 15U;
        const unsigned m = (chosen.opcodes[1] >> 4U) & 15U;
        copy = chosen; /* the sum is expected in FRm and FRn is expected unchanged: destination and source swapped */
        copy.final.fp1[m] = chosen.final.fp1[n];
        copy.final.fp1[n] = chosen.initial.fp1[n];
        if (!float_control(machine, &copy, "wrong_register", "wrong_register", "fr")) return 1;
        copy = chosen;
        copy.final.fpscr ^= UINT32_C(4);
        if (!float_control(machine, &copy, "wrong_fpscr", "wrong_register", "fpscr")) return 1;
        copy = chosen;
        copy.final.fp1[n] += 1U;
        return float_control(machine, &copy, "wrong_result", "wrong_register", "fr") ? 0 : 1;
    }
    copy = chosen;
    for (unsigned i = CYCLE_COUNT; i-- > 0U;) {
        if ((copy.cycles[i].actions & UINT32_C(2)) == 0U) {
            copy.cycles[i].actions |= UINT32_C(2);
            copy.cycles[i].write_address = UINT32_C(0x0c000000);
            copy.cycles[i].write_size = 4U;
            copy.cycles[i].write_value = 0U;
            break;
        }
    }
    if (!float_control(machine, &copy, "missing_access", "missing_access", "access")) return 1;
    copy = chosen;
    for (unsigned i = 0U; i < CYCLE_COUNT; ++i) copy.cycles[i].actions &= ~UINT32_C(1);
    return float_control(machine, &copy, "extra_access", "extra_access", "access") ? 0 : 1;
}

static int run_reject_controls(db_machine *machine, const char *name) {
    if (float_lane) return run_float_reject_controls(machine, name);
    static vector_record chosen, copy;
    int found = 0;
    for (unsigned index = 0U; index < RECORD_COUNT && !found; ++index) {
        if (!read_record(file_bytes + (size_t)index * RECORD_BYTES, &chosen)) {
            (void)fprintf(stderr, "FORMAT file=%s index=%u reason=bad_magic\n", name, index);
            return 2;
        }
        found = classify(&chosen) < 0 && has_read(&chosen);
    }
    if (!found) {
        (void)fprintf(stderr, "CONTROL file=%s has no admitted load record\n", name);
        return 1;
    }
    verdict verdict_value;
    copy = chosen;
    if (judge_record(machine, &judge_state, &copy, &verdict_value)) {
        (void)fputs("CONTROL the unaltered record was refused\n", stderr);
        return 1;
    }
    copy = chosen;
    copy.final.r[0] ^= UINT32_C(1);
    if (!control_expect(machine, &copy, "wrong_register")) return 1;
    copy = chosen;
    for (unsigned i = CYCLE_COUNT; i-- > 0U;) {
        if ((copy.cycles[i].actions & UINT32_C(2)) == 0U) {
            copy.cycles[i].actions |= UINT32_C(2);
            copy.cycles[i].write_address = UINT32_C(0x0c000000);
            copy.cycles[i].write_size = 4U;
            copy.cycles[i].write_value = 0U;
            break;
        }
    }
    if (!control_expect(machine, &copy, "missing_access")) return 1;
    copy = chosen;
    for (unsigned i = 0U; i < CYCLE_COUNT; ++i) copy.cycles[i].actions &= ~UINT32_C(1);
    return control_expect(machine, &copy, "extra_access") ? 0 : 1;
}

static void init_synthetic_record(vector_record *record, uint32_t second_opcode) {
    memset(record, 0, sizeof(*record));
    record->initial.pc = UINT32_C(0x8c000100);
    record->initial.sr = SR_MD;
    record->initial.r[3] = UINT32_C(0x0c020000);
    record->initial.r[4] = UINT32_C(0x0c030000);
    record->opcodes[0] = UINT32_C(0x0009);
    record->opcodes[1] = UINT32_C(0x6236); /* MOV.L @R3+,R2 */
    record->opcodes[2] = second_opcode;
    record->opcodes[3] = UINT32_C(0x0009);
    record->opcodes[4] = UINT32_C(0x0009);
    for (unsigned i = 0U; i < CYCLE_COUNT; ++i) {
        record->cycles[i].actions = UINT32_C(4);
        record->cycles[i].fetch_address = record->initial.pc + i * 2U;
    }
}

static int expect_synthetic(db_machine *machine, const vector_record *record, const char *label,
                            const char *expected_reason) {
    verdict result;
    const int rejected = judge_record(machine, &judge_state, record, &result);
    if ((expected_reason == NULL && rejected) ||
        (expected_reason != NULL && (!rejected || strcmp(result.reason, expected_reason) != 0))) {
        (void)fprintf(stderr, "CONTROL %s failed reason=%s\n", label,
                      rejected ? result.reason : "accepted");
        return 0;
    }
    (void)printf("CONTROL %s %s\n", label, expected_reason == NULL ? "accepted" : "rejected");
    return 1;
}

static int run_access_controls(db_machine *machine) {
    static vector_record load_store, copy, two_reads;
    const uint32_t read_value = UINT32_C(0x80402010);
    init_synthetic_record(&load_store, UINT32_C(0x2422)); /* MOV.L R2,@R4 */
    load_store.initial.r[2] = UINT32_C(0x13579bdf);
    load_store.final = load_store.initial;
    load_store.final.r[2] = read_value;
    load_store.final.r[3] += 4U;
    load_store.final.pc += 8U;
    load_store.cycles[2].actions |= UINT32_C(1);
    load_store.cycles[2].read_address = load_store.initial.r[3];
    load_store.cycles[2].read_size = 4U;
    load_store.cycles[2].read_value = read_value;
    load_store.cycles[3].actions |= UINT32_C(2);
    load_store.cycles[3].write_address = load_store.initial.r[4];
    load_store.cycles[3].write_size = 4U;
    load_store.cycles[3].write_value = read_value;
    if (!expect_synthetic(machine, &load_store, "ordered-load-store", NULL)) return 1;

    copy = load_store;
    copy.cycles[2].read_address += 4U;
    if (!expect_synthetic(machine, &copy, "wrong-access-address", "access_mismatch")) return 1;
    copy = load_store;
    copy.cycles[2].read_size = 2U;
    if (!expect_synthetic(machine, &copy, "wrong-access-width", "access_mismatch")) return 1;
    copy = load_store;
    copy.cycles[2].read_value ^= UINT64_C(1);
    if (!expect_synthetic(machine, &copy, "propagated-read-value", "access_mismatch")) return 1;
    copy = load_store;
    copy.cycles[3].write_value ^= UINT64_C(1);
    if (!expect_synthetic(machine, &copy, "wrong-write-value", "access_mismatch")) return 1;
    copy = load_store;
    copy.cycles[2].actions &= ~UINT32_C(1);
    copy.cycles[2].actions |= UINT32_C(2);
    copy.cycles[2].write_address = load_store.cycles[2].read_address;
    copy.cycles[2].write_size = load_store.cycles[2].read_size;
    copy.cycles[2].write_value = load_store.cycles[2].read_value;
    if (!expect_synthetic(machine, &copy, "wrong-access-direction", "access_mismatch")) return 1;
    copy = load_store;
    copy.cycles[1].fetch_address += 2U;
    if (!expect_synthetic(machine, &copy, "wrong-fetch-address", "fetch_mismatch")) return 1;
    copy = load_store;
    copy.cycles[2].read_size = 3U;
    if (!expect_synthetic(machine, &copy, "invalid-access-size", "invalid_access_size")) return 1;

    init_synthetic_record(&two_reads, UINT32_C(0x6546)); /* MOV.L @R4+,R5 */
    two_reads.initial.r[5] = UINT32_C(0x2468ace0);
    two_reads.final = two_reads.initial;
    two_reads.final.r[2] = UINT32_C(0x11223344);
    two_reads.final.r[3] += 4U;
    two_reads.final.r[4] += 4U;
    two_reads.final.r[5] = UINT32_C(0x55667788);
    two_reads.final.pc += 8U;
    two_reads.cycles[2].actions |= UINT32_C(1);
    two_reads.cycles[2].read_address = two_reads.initial.r[3];
    two_reads.cycles[2].read_size = 4U;
    two_reads.cycles[2].read_value = UINT64_C(0x11223344);
    two_reads.cycles[3].actions |= UINT32_C(1);
    two_reads.cycles[3].read_address = two_reads.initial.r[4];
    two_reads.cycles[3].read_size = 4U;
    two_reads.cycles[3].read_value = UINT64_C(0x55667788);
    if (!expect_synthetic(machine, &two_reads, "ordered-two-reads", NULL)) return 1;
    copy = two_reads;
    copy.cycles[2].read_address = two_reads.cycles[3].read_address;
    copy.cycles[2].read_value = two_reads.cycles[3].read_value;
    copy.cycles[3].read_address = two_reads.cycles[2].read_address;
    copy.cycles[3].read_value = two_reads.cycles[2].read_value;
    if (!expect_synthetic(machine, &copy, "reversed-access-order", "access_mismatch")) return 1;

    judge_context full = {0};
    const recorded_access dummy = {0, 0U, 4U, 0U};
    full.expected_count = MAX_ACCESSES;
    if (append_expected_access(&full, &dummy) || full.access_error != ACCESS_ERROR_OVERFLOW) {
        (void)fputs("CONTROL access-overflow was accepted\n", stderr);
        return 1;
    }
    (void)puts("CONTROL access-overflow rejected");

    vector_record classifier = {0};
    classifier.initial.pc = UINT32_C(0x8c000100);
    classifier.initial.sr = SR_MD;
    classifier.initial.r[3] = UINT32_C(0x0c020000);
    classifier.initial.r[2] = UINT32_C(0x0c030002);
    classifier.opcodes[1] = UINT32_C(0x023f); /* MAC.L @R3+,@R2+: second read is misaligned */
    if (classify(&classifier) != RULE_UNALIGNED_DATA) {
        (void)fputs("CONTROL second-effective-access alignment was missed\n", stderr);
        return 1;
    }
    (void)puts("CONTROL classifier-second-access-misaligned refused");

    classifier = (vector_record){0};
    classifier.initial.pc = UINT32_C(0x8c000100);
    classifier.opcodes[1] = UINT32_C(0x8d02); /* BT/S +2 */
    uint32_t target = 0U;
    if (branch_fetch_target(&classifier, &target)) {
        (void)fputs("CONTROL conditional-branch-not-taken was followed\n", stderr);
        return 1;
    }
    (void)puts("CONTROL conditional-branch-not-taken ignored");
    classifier.initial.sr = 1U;
    if (!branch_fetch_target(&classifier, &target) || target != classifier.initial.pc + 8U) {
        (void)fputs("CONTROL conditional-branch-taken target differs\n", stderr);
        return 1;
    }
    (void)puts("CONTROL conditional-branch-taken target-checked");

    classifier.opcodes[1] = UINT32_C(0x8dfe); /* BT/S -2: taken destination is its own instruction. */
    if (classify(&classifier) != RULE_SELF_BRANCH) {
        (void)fputs("CONTROL taken BT/S self-branch was not excluded\n", stderr);
        return 1;
    }
    (void)puts("CONTROL taken-bt-s-self-branch excluded");
    classifier.opcodes[1] = UINT32_C(0x8dfe);
    classifier.initial.sr = SR_MD;
    if (classify(&classifier) == RULE_SELF_BRANCH) {
        (void)fputs("CONTROL not-taken BT/S self-branch was excluded\n", stderr);
        return 1;
    }
    (void)puts("CONTROL not-taken-bt-s-self-branch admitted");

    classifier.initial.sr = SR_MD;
    classifier.initial.r[3] = 1U;
    classifier.opcodes[1] = UINT32_C(0x0323); /* BRAF R3 */
    if (classify(&classifier) != RULE_UNALIGNED_FETCH) {
        (void)fputs("CONTROL indirect-branch-odd-target was missed\n", stderr);
        return 1;
    }
    (void)puts("CONTROL indirect-branch-odd-target refused");

    vector_record gbr = {0};
    effective_access gbr_accesses[MAX_EFFECTIVE_ACCESSES];
    gbr.initial.pc = UINT32_C(0x8c000100);
    gbr.initial.gbr = UINT32_C(0x00001000);
    gbr.initial.r[0] = UINT32_C(0x00000201);
    gbr.initial.r[3] = UINT32_C(0x00001000);
    gbr.initial.sr = 0U; /* GBR control-register transfers are legal in user mode. */
    const uint32_t unprivileged_gbr_words[] = {UINT32_C(0x431e), UINT32_C(0x4317),
        UINT32_C(0x0312), UINT32_C(0x4313)};
    for (unsigned i = 0U; i < sizeof(unprivileged_gbr_words) / sizeof(unprivileged_gbr_words[0]); ++i) {
        gbr.opcodes[1] = unprivileged_gbr_words[i];
        if (classify(&gbr) != -1) {
            (void)fputs("CONTROL GBR user-mode forms were excluded\n", stderr);
            return 1;
        }
    }
    gbr.opcodes[1] = UINT32_C(0xc502); /* MOV.W @(2,GBR),R0: GBR + 2*2. */
    unsigned gbr_count = data_accesses(&gbr, gbr_accesses);
    if (gbr_count != 1U || gbr_accesses[0].is_write != 0 ||
        gbr_accesses[0].address != UINT32_C(0x00001004) || gbr_accesses[0].size != 2U) {
        (void)fputs("CONTROL GBR word displacement or read shape differs\n", stderr);
        return 1;
    }
    gbr.opcodes[1] = UINT32_C(0xc203); /* MOV.L R0,@(3,GBR): GBR + 3*4. */
    gbr_count = data_accesses(&gbr, gbr_accesses);
    if (gbr_count != 1U || gbr_accesses[0].is_write != 1 ||
        gbr_accesses[0].address != UINT32_C(0x0000100c) || gbr_accesses[0].size != 4U) {
        (void)fputs("CONTROL GBR long displacement or write shape differs\n", stderr);
        return 1;
    }
    gbr.opcodes[1] = UINT32_C(0xcd5a); /* AND.B: byte read then same-address byte write. */
    gbr_count = data_accesses(&gbr, gbr_accesses);
    if (gbr_count != 2U || gbr_accesses[0].is_write != 0 || gbr_accesses[1].is_write != 1 ||
        gbr_accesses[0].address != UINT32_C(0x00001201) ||
        gbr_accesses[1].address != gbr_accesses[0].address ||
        gbr_accesses[0].size != 1U || gbr_accesses[1].size != 1U || classify(&gbr) != -1) {
        (void)fputs("CONTROL GBR byte read-modify-write order differs\n", stderr);
        return 1;
    }
    gbr.opcodes[1] = UINT32_C(0xcc5a); /* TST.B: byte read only, even at an odd address. */
    gbr_count = data_accesses(&gbr, gbr_accesses);
    if (gbr_count != 1U || gbr_accesses[0].is_write != 0 ||
        gbr_accesses[0].address != UINT32_C(0x00001201) || gbr_accesses[0].size != 1U || classify(&gbr) != -1) {
        (void)fputs("CONTROL GBR byte test read-only shape differs\n", stderr);
        return 1;
    }
    gbr.initial.gbr = UINT32_C(0x00001001);
    gbr.opcodes[1] = UINT32_C(0xc502);
    if (classify(&gbr) != RULE_UNALIGNED_DATA) {
        (void)fputs("CONTROL GBR scaled word alignment was missed\n", stderr);
        return 1;
    }
    (void)puts("CONTROL b7-gbr-access-shapes verified");

    vector_record b8 = {0};
    effective_access b8_accesses[MAX_EFFECTIVE_ACCESSES];
    b8.initial.pc = UINT32_C(0x8c000100);
    b8.initial.sr = 0U;
    b8.initial.r[2] = UINT32_C(0x00001000);
    b8.initial.r[3] = UINT32_C(0x00001004);
    static const uint16_t privileged_words[] = {
        UINT16_C(0x42fa), UINT16_C(0x42f6), UINT16_C(0x02fa), UINT16_C(0x42f2),
        UINT16_C(0x42b7), UINT16_C(0x42be), UINT16_C(0x03a2), UINT16_C(0x43a3),
        UINT16_C(0x001b), UINT16_C(0x0038)
    };
    for (unsigned i = 0U; i < sizeof(privileged_words) / sizeof(privileged_words[0]); ++i) {
        b8.initial.sr = 0U;
        b8.opcodes[1] = privileged_words[i];
        if (classify(&b8) != RULE_PRIVILEGED_IN_USER) {
            (void)fputs("CONTROL B8 control-register form escaped user-mode privilege classification\n", stderr);
            return 1;
        }
    }
    static const uint16_t long_words[] = {UINT16_C(0x42f6), UINT16_C(0x42b7), UINT16_C(0x43f2), UINT16_C(0x43a3)};
    for (unsigned i = 0U; i < sizeof(long_words) / sizeof(long_words[0]); ++i) {
        b8.initial.sr = SR_MD;
        b8.opcodes[1] = long_words[i];
        const unsigned count = data_accesses(&b8, b8_accesses);
        const int is_write = i >= 2U;
        const uint32_t expected_address = is_write ? UINT32_C(0x00001000) : UINT32_C(0x00001000);
        if (count != 1U || b8_accesses[0].is_write != is_write || b8_accesses[0].address != expected_address ||
            b8_accesses[0].size != 4U || classify(&b8) != -1) {
            (void)fputs("CONTROL B8 long control-register transfer shape differs\n", stderr);
            return 1;
        }
        if (is_write) b8.initial.r[3] = UINT32_C(0x00001005);
        else b8.initial.r[2] = UINT32_C(0x00001001);
        if (classify(&b8) != RULE_UNALIGNED_DATA) {
            (void)fputs("CONTROL B8 long control-register alignment was missed\n", stderr);
            return 1;
        }
        b8.initial.r[2] = UINT32_C(0x00001000);
        b8.initial.r[3] = UINT32_C(0x00001004);
    }
    b8.initial.sr = 0U;
    b8.opcodes[1] = UINT16_C(0x0048); /* CLRS is legal in user mode. */
    if (classify(&b8) != -1) {
        (void)fputs("CONTROL CLRS was incorrectly treated as privileged\n", stderr);
        return 1;
    }
    b8.opcodes[1] = UINT16_C(0x0058); /* SETS is legal in user mode. */
    if (classify(&b8) != -1) {
        (void)fputs("CONTROL SETS was incorrectly treated as privileged\n", stderr);
        return 1;
    }
    b8.initial.r[3] = UINT32_C(0x00001001);
    b8.opcodes[1] = UINT16_C(0x431b); /* TAS.B: byte read then same-address byte write. */
    const unsigned tas_count = data_accesses(&b8, b8_accesses);
    if (tas_count != 2U || b8_accesses[0].is_write != 0 || b8_accesses[1].is_write != 1 ||
        b8_accesses[0].address != UINT32_C(0x00001001) || b8_accesses[1].address != b8_accesses[0].address ||
        b8_accesses[0].size != 1U || b8_accesses[1].size != 1U || classify(&b8) != -1) {
        (void)fputs("CONTROL TAS byte read-modify-write shape differs\n", stderr);
        return 1;
    }

    vector_record b9 = {0};
    effective_access b9_accesses[MAX_EFFECTIVE_ACCESSES];
    b9.initial.pc = UINT32_C(0x8c000100);
    b9.initial.r[1] = UINT32_C(0x00001001);
    b9.initial.sr = SR_MD;
    b9.opcodes[1] = UINT16_C(0x01c3); /* MOVCA.L R0,@R1. */
    const unsigned movca_count = data_accesses(&b9, b9_accesses);
    if (movca_count != 1U || b9_accesses[0].is_write != 1 || b9_accesses[0].address != UINT32_C(0x00001001) ||
        b9_accesses[0].size != 4U || classify(&b9) != RULE_UNALIGNED_DATA) {
        (void)fputs("CONTROL MOVCA.L longword write or alignment differs\n", stderr);
        return 1;
    }
    b9.initial.sr = 0U;
    b9.initial.r[1] = UINT32_C(0x80000000);
    static const uint16_t cache_words[] = {UINT16_C(0x0193), UINT16_C(0x01a3), UINT16_C(0x01b3)};
    for (unsigned i = 0U; i < sizeof(cache_words) / sizeof(cache_words[0]); ++i) {
        b9.opcodes[1] = cache_words[i];
        if (classify(&b9) != RULE_ADDRESS_IN_USER) {
            (void)fputs("CONTROL B9 cache operation missed user-mode address error\n", stderr);
            return 1;
        }
        b9.initial.r[1] = UINT32_C(0x00001001);
        if (classify(&b9) != -1) {
            (void)fputs("CONTROL B9 cache block address was incorrectly alignment-filtered\n", stderr);
            return 1;
        }
        b9.initial.r[1] = UINT32_C(0x80000000);
    }
    b9.opcodes[1] = UINT16_C(0x01c3);
    if (classify(&b9) != RULE_ADDRESS_IN_USER) {
        (void)fputs("CONTROL MOVCA.L missed user-mode address error\n", stderr);
        return 1;
    }
    (void)puts("CONTROL b9-address-predicates accepted");
    (void)puts("CONTROL b8-register-census-shapes verified");
    (void)puts("PASS: vector_access_controls positives=8 negatives=9");
    return 0;
}

static int parse_options(int argc, char **argv, options *parsed) {
    memset(parsed, 0, sizeof(*parsed));
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--file") == 0 && i + 1 < argc && parsed->path == NULL) parsed->path = argv[++i];
        else if (strcmp(argv[i], "--name") == 0 && i + 1 < argc && parsed->name == NULL) parsed->name = argv[++i];
        else if (strcmp(argv[i], "--census") == 0 && parsed->census == 0) parsed->census = 1;
        else if (strcmp(argv[i], "--show-values") == 0 && parsed->show_values == 0) parsed->show_values = 1;
        else if (strcmp(argv[i], "--coverage") == 0 && parsed->coverage == 0) parsed->coverage = 1;
        else if (strcmp(argv[i], "--reject-controls") == 0 && parsed->reject_controls == 0) parsed->reject_controls = 1;
        else if (strcmp(argv[i], "--access-controls") == 0 && parsed->access_controls == 0) parsed->access_controls = 1;
        else if (strcmp(argv[i], "--only-profile") == 0 && i + 1 < argc && parsed->only_scene == 0 &&
                 strcmp(argv[i + 1], "scene") == 0) {
            parsed->only_scene = 1;
            ++i;
        }
        else if (strcmp(argv[i], "--lane") == 0 && i + 1 < argc && parsed->float_lane == 0 &&
                 strcmp(argv[i + 1], "float") == 0) {
            parsed->float_lane = 1;
            ++i;
        }
        else return 0;
    }
    if (parsed->coverage)
        return parsed->path == NULL && parsed->name == NULL && !parsed->census && !parsed->show_values &&
            !parsed->reject_controls && !parsed->access_controls && !parsed->only_scene;
    if (parsed->access_controls)
        return parsed->path == NULL && parsed->name == NULL && !parsed->census && !parsed->show_values &&
            !parsed->coverage && !parsed->reject_controls && !parsed->only_scene && !parsed->float_lane;
    if (parsed->reject_controls && parsed->census) return 0;
    if (parsed->path == NULL) return 0;
    if (parsed->name == NULL) parsed->name = parsed->path;
    return 1;
}

int main(int argc, char **argv) {
    options parsed;
    if (!parse_options(argc, argv, &parsed)) {
        (void)fputs(VECTOR_USAGE, stderr);
        return 2;
    }
    float_lane = parsed.float_lane;
    if (parsed.coverage) return run_coverage();
    if (parsed.access_controls) {
        db_machine *machine = NULL;
        if (db_create(DB_PROGRAM_PROFILE_ID, &machine) != DB_OK) return 2;
        attach_judge_bus(machine);
        const int outcome = run_access_controls(machine);
        db_destroy(machine);
        return outcome;
    }
    if (!read_file(parsed.path)) {
        (void)fprintf(stderr, "FORMAT file=%s reason=bad_size\n", parsed.name);
        return 2;
    }
    machine_pair pair = {NULL, NULL, parsed.only_scene};
    if (!parsed.census) {
        if (db_create(DB_SCENE_PROFILE_ID, &pair.scene) != DB_OK) return 2;
        if (db_create(DB_PROGRAM_PROFILE_ID, &pair.program) != DB_OK) {
            db_destroy(pair.scene);
            return 2;
        }
        attach_judge_bus(pair.scene);
        attach_judge_bus(pair.program);
    }
    if (parsed.reject_controls) {
        const int outcome = run_reject_controls(pair.scene, parsed.name);
        db_destroy(pair.scene);
        db_destroy(pair.program);
        return outcome;
    }
    const unsigned rule_total = float_lane ? (unsigned)FRULE_COUNT : (unsigned)RULE_COUNT;
    const char *const *const names = float_lane ? float_rule_names : rule_names;
    unsigned counts[MAX_RULE_COUNT] = {0U};
    unsigned admitted = 0U, over_32_bits = 0U, failed = 0U, printed = 0U;
    static vector_record record;
    char failures[MAX_FAILURES][160];
    for (unsigned index = 0U; index < RECORD_COUNT; ++index) {
        if (!read_record(file_bytes + (size_t)index * RECORD_BYTES, &record)) {
            (void)fprintf(stderr, "FORMAT file=%s index=%u reason=bad_magic\n", parsed.name, index);
            db_destroy(pair.scene);
            db_destroy(pair.program);
            return 2;
        }
        const int rule = float_lane ? classify_float(&record) : classify(&record);
        over_32_bits += (unsigned)literal_over_32_bits(&record);
        if (rule >= 0) {
            ++counts[rule];
            continue;
        }
        ++admitted;
        verdict verdict_value;
        if (!parsed.census && judge_record(pick_machine(&pair, record.opcodes[1]), &judge_state, &record, &verdict_value)) {
            ++failed;
            if (printed < MAX_FAILURES) {
                (void)snprintf(failures[printed], sizeof(failures[printed]), "FAIL file=%s index=%u reason=%s field=%s",
                               parsed.name, index, verdict_value.reason, verdict_value.field);
                ++printed;
            }
            if (parsed.show_values)
                (void)fprintf(stderr, "VALUE index=%u field=%s expected=0x%08x actual=0x%08x\n", index,
                              verdict_value.field, (unsigned)verdict_value.expected, (unsigned)verdict_value.actual);
        }
    }
    db_destroy(pair.scene);
    db_destroy(pair.program);
    unsigned excluded = 0U;
    for (unsigned rule = 0U; rule < rule_total; ++rule) excluded += counts[rule];
    (void)printf("FILE %s total=%u admitted=%u excluded=%u failed=%u\n", parsed.name, RECORD_COUNT, admitted, excluded, failed);
    for (unsigned rule = 0U; rule < rule_total; ++rule) (void)printf("RULE %s %u\n", names[rule], counts[rule]);
    (void)printf("LITERAL32 %u\n", over_32_bits);
    for (unsigned i = 0U; i < printed; ++i) (void)printf("%s\n", failures[i]);
    return failed == 0U ? 0 : 1;
}
