/* Fixed-work throughput workloads over the public API. Not a test: it prints one JSON line and is timed
 * from outside by tools/throughput.py. Every call must retire exactly the requested budget. */
#include "dreamblast/dreamblast.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define THROUGHPUT_FAILURE 1
#define THROUGHPUT_USAGE 3
#define THROUGHPUT_INSTRUCTIONS_MAX UINT64_C(10000000000)
#define THROUGHPUT_BRANCH_BYTES 4U
#define THROUGHPUT_FORM_WORDS 10U
#define THROUGHPUT_HASH_CHUNK 4096U
#define THROUGHPUT_FNV_OFFSET UINT64_C(0xcbf29ce484222325)
#define THROUGHPUT_FNV_PRIME UINT64_C(0x100000001b3)

typedef enum workload_kind { WORKLOAD_BRANCH, WORKLOAD_GUEST, WORKLOAD_FORMS } workload_kind;

static uint8_t guest_image[(size_t)DB_SCENE_IMAGE_MAX + 1U];

/* Explicit little-endian domain tags and FNV-1a-64 state serialization, never raw struct bytes. */
static const uint8_t hash_domain_tag[8] = { 'D', 'B', 'S', 'T', 'A', 'T', 'E', '1' };
static const uint8_t hash_ram_tag[4] = { 'R', 'A', 'M', 0U };
static const uint8_t hash_vram_tag[4] = { 'V', 'R', 'A', 'M' };

static uint64_t fnv_update(uint64_t state, const uint8_t *bytes, size_t length) {
    for (size_t index = 0U; index < length; ++index) {
        state ^= (uint64_t)bytes[index];
        state *= THROUGHPUT_FNV_PRIME;
    }
    return state;
}

static uint64_t fnv_uint32(uint64_t state, uint32_t value) {
    uint8_t bytes[4];
    for (unsigned index = 0U; index < 4U; ++index) bytes[index] = (uint8_t)(value >> (8U * index));
    return fnv_update(state, bytes, sizeof(bytes));
}

static uint64_t fnv_uint64(uint64_t state, uint64_t value) {
    uint8_t bytes[8];
    for (unsigned index = 0U; index < 8U; ++index) bytes[index] = (uint8_t)(value >> (8U * index));
    return fnv_update(state, bytes, sizeof(bytes));
}

/* FNV-1a-64 over db_snapshot plus the profile's RAM and, when non-empty, VRAM, read only through the public API. */
static int final_state_hash(const db_machine *machine, const char *profile, const db_snapshot *state, uint64_t *out) {
    static uint8_t chunk[THROUGHPUT_HASH_CHUNK];
    db_profile info;
    if (db_get_profile(profile, &info) != DB_OK) return 0;
    uint64_t hash = fnv_update(THROUGHPUT_FNV_OFFSET, hash_domain_tag, sizeof(hash_domain_tag));
    for (unsigned index = 0U; index < 16U; ++index) hash = fnv_uint32(hash, state->gpr[index]);
    hash = fnv_uint32(hash, state->pc);
    hash = fnv_uint32(hash, state->loaded);
    hash = fnv_uint64(hash, state->retired);
    hash = fnv_uint32(hash, state->pending_branch);
    hash = fnv_uint32(hash, state->branch_target);
    hash = fnv_uint32(hash, state->t);
    hash = fnv_update(hash, hash_ram_tag, sizeof(hash_ram_tag));
    hash = fnv_uint32(hash, info.ram_size);
    for (uint32_t offset = 0U; offset < info.ram_size; offset += THROUGHPUT_HASH_CHUNK) {
        const uint32_t remaining = info.ram_size - offset;
        const size_t length = remaining < THROUGHPUT_HASH_CHUNK ? (size_t)remaining : (size_t)THROUGHPUT_HASH_CHUNK;
        if (db_read_memory(machine, info.ram_base + offset, chunk, length) != DB_OK) return 0;
        hash = fnv_update(hash, chunk, length);
    }
    if (info.vram_size != 0U) {
        hash = fnv_update(hash, hash_vram_tag, sizeof(hash_vram_tag));
        hash = fnv_uint32(hash, info.vram_size);
        for (uint32_t offset = 0U; offset < info.vram_size; offset += THROUGHPUT_HASH_CHUNK) {
            const uint32_t remaining = info.vram_size - offset;
            const size_t length = remaining < THROUGHPUT_HASH_CHUNK ? (size_t)remaining : (size_t)THROUGHPUT_HASH_CHUNK;
            if (db_read_memory(machine, info.vram_base + offset, chunk, length) != DB_OK) return 0;
            hash = fnv_update(hash, chunk, length);
        }
    }
    *out = hash;
    return 1;
}

static int usage(const char *reason) {
    (void)fprintf(stderr, "usage: dreamblast-throughput --workload diagnostic-branch|interactive-neutral|system-forms "
                  "--instructions N [--guest PATH]: %s\n", reason);
    return THROUGHPUT_USAGE;
}

static int parse_count(const char *text, uint64_t *out) {
    if (text[0] < '0' || text[0] > '9') return 0;
    uint64_t value = 0U;
    for (const char *cursor = text; *cursor != '\0'; ++cursor) {
        if (*cursor < '0' || *cursor > '9') return 0;
        const uint64_t digit = (uint64_t)(*cursor - '0');
        if (value > (THROUGHPUT_INSTRUCTIONS_MAX - digit) / 10U) return 0;
        value = value * 10U + digit;
    }
    if (value == 0U) return 0;
    *out = value;
    return 1;
}

/* Reads at most DB_SCENE_IMAGE_MAX bytes; the read itself is bounded by one extra byte. */
static int read_guest(const char *path, size_t *length) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) return 0;
    const size_t got = fread(guest_image, 1U, sizeof(guest_image), file);
    const int failed = ferror(file);
    const int closed = fclose(file);
    if (failed != 0 || closed != 0 || got == 0U || got > (size_t)DB_SCENE_IMAGE_MAX) return 0;
    *length = got;
    return 1;
}

/* Little-endian words of late-chain system forms: STC SR,R1; STC VBR,R2; LDC R2,VBR; STC SSR,R3; LDC R3,SSR;
 * STC SPC,R4; LDC R4,SPC; STC SGR,R5; BRA to the start; NOP. */
static const uint16_t system_form_words[THROUGHPUT_FORM_WORDS] = {
    UINT16_C(0x0102), UINT16_C(0x0222), UINT16_C(0x422E), UINT16_C(0x0332), UINT16_C(0x433E),
    UINT16_C(0x0442), UINT16_C(0x444E), UINT16_C(0x053A), UINT16_C(0xAFF6), UINT16_C(0x0009)
};

static int run_chunks(db_machine *machine, uint64_t instructions, uint64_t *calls) {
    uint64_t completed = 0U;
    *calls = 0U;
    while (completed < instructions) {
        const uint64_t remaining = instructions - completed;
        const uint32_t budget = remaining < (uint64_t)DB_MAX_BUDGET ? (uint32_t)remaining : DB_MAX_BUDGET;
        db_run_result result;
        if (db_run(machine, budget, &result) != DB_OK || result.requested != budget || result.retired != budget ||
            result.cumulative_retired != completed + budget || result.stop != DB_STOP_BUDGET) return 0;
        completed += budget;
        ++*calls;
    }
    return 1;
}

int main(int argc, char **argv) {
    const char *workload = NULL;
    const char *guest_path = NULL;
    uint64_t instructions = 0U;
    for (int index = 1; index < argc; index += 2) {
        if (index + 1 >= argc) return usage("option without a value");
        if (strcmp(argv[index], "--workload") == 0 && workload == NULL) workload = argv[index + 1];
        else if (strcmp(argv[index], "--instructions") == 0 && instructions == 0U) {
            if (!parse_count(argv[index + 1], &instructions)) return usage("instruction count out of range");
        } else if (strcmp(argv[index], "--guest") == 0 && guest_path == NULL) guest_path = argv[index + 1];
        else return usage("unknown or repeated option");
    }
    if (workload == NULL || instructions == 0U) return usage("missing required option");
    workload_kind kind = WORKLOAD_BRANCH;
    if (strcmp(workload, "diagnostic-branch") == 0) kind = WORKLOAD_BRANCH;
    else if (strcmp(workload, "interactive-neutral") == 0) kind = WORKLOAD_GUEST;
    else if (strcmp(workload, "system-forms") == 0) kind = WORKLOAD_FORMS;
    else return usage("unknown workload");
    if ((kind == WORKLOAD_GUEST) != (guest_path != NULL)) return usage("--guest belongs to interactive-neutral only");

    const char *profile = kind == WORKLOAD_BRANCH ? DB_PROFILE_ID : DB_SCENE_PROFILE_ID;
    const uint32_t base = kind == WORKLOAD_BRANCH ? DB_RAM_BASE : DB_SCENE_ENTRY;
    size_t length = 0U;
    if (kind == WORKLOAD_BRANCH) {
        static const uint8_t program[THROUGHPUT_BRANCH_BYTES] = { 0xfeU, 0xafU, 0x09U, 0x00U };
        memcpy(guest_image, program, sizeof(program));
        length = sizeof(program);
    } else if (kind == WORKLOAD_FORMS) {
        for (size_t word = 0U; word < THROUGHPUT_FORM_WORDS; ++word) {
            guest_image[word * 2U] = (uint8_t)(system_form_words[word] & 0xffU);
            guest_image[word * 2U + 1U] = (uint8_t)(system_form_words[word] >> 8U);
        }
        length = (size_t)THROUGHPUT_FORM_WORDS * 2U;
    } else if (!read_guest(guest_path, &length)) return THROUGHPUT_FAILURE;

    db_machine *machine = NULL;
    uint64_t calls = 0U;
    if (db_create(profile, &machine) != DB_OK) return THROUGHPUT_FAILURE;
    if (db_load(machine, guest_image, length, base, base) != DB_OK || !run_chunks(machine, instructions, &calls)) {
        db_destroy(machine);
        return THROUGHPUT_FAILURE;
    }
    db_snapshot state;
    const int inspected = db_inspect(machine, &state) == DB_OK;
    if (!inspected || state.retired != instructions) {
        db_destroy(machine);
        return THROUGHPUT_FAILURE;
    }
    uint64_t hash = 0U;
    const int hashed = final_state_hash(machine, profile, &state, &hash);
    db_destroy(machine);
    if (!hashed) return THROUGHPUT_FAILURE;
    (void)printf("{\"schema\":2,\"workload\":\"%s\",\"build_identity\":\"%s\",\"api_revision\":%" PRIu32
                 ",\"instructions\":%" PRIu64 ",\"calls\":%" PRIu64 ",\"retired\":%" PRIu64
                 ",\"final_state_hash\":\"%016" PRIx64 "\"}\n",
                 workload, db_build_identity(), DB_API_REVISION, instructions, calls, state.retired, hash);
    return 0;
}
