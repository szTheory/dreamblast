/* Program-profile suite: the profile named dreamcast-direct-load-program, its declared boot state and the
 * declared return stop, observed through the public API. Private fields (the program flag, PR and SR) are read
 * only after public calls, and a few are set to force a state no public call can reach, the way the vector
 * judge does; the whole machine is compared byte for byte by memcmp where a refusal must change nothing.
 *
 * The boot values, the sentinel address and the sizes are project declarations, not hardware behavior. Every
 * expected number below is written here by hand from those declarations, never taken from a Core macro. The
 * guests are original: three words that return to the sentinel, and a few words that touch the stack.
 * This suite proves the stop and the counts only. A return alone is not a pass of any program.
 *
 * Groups are selected with --group NAME and each prints "GROUP NAME pass checks=N" with its counted passing
 * checks. With no argument every group runs in order and the final PASS line is printed only when every group
 * passed. Each CONTROL line is printed once, after the loop of its own refusal branch passed. */
#include "dreamblast/dreamblast.h"
#include "db_internal.h"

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

#define RAM_BYTES ((size_t)0x01000000)
#define IMAGE_BYTES ((size_t)65536)

static const char *const stop_names[] = {
    "DB_STOP_BUDGET", "DB_STOP_UNSUPPORTED_OPCODE", "DB_STOP_FETCH_FAULT", "DB_STOP_STORE_FAULT",
    "DB_STOP_LOAD_FAULT", "DB_STOP_ILLEGAL_SLOT", "DB_STOP_MAPLE_FAULT", "DB_STOP_AICA_FAULT",
    "DB_STOP_PROGRAM_RETURN", "DB_STOP_SERIAL_FULL", "DB_STOP_BIOS_VECTOR", "DB_STOP_BL1_EXCEPTION"
};

/* A run that stopped for another reason than the expected one is reported from the observed result. */
static void report_stop(const db_run_result *result) {
    (void)fprintf(stderr, "FAIL group=%s reason=stop:%s pc=0x%08lX opcode=0x%04X\n", current_group,
                  (unsigned)result->stop < ARRAY_COUNT(stop_names) ? stop_names[result->stop] : "DB_STOP_UNKNOWN",
                  (unsigned long)result->pc, (unsigned)result->opcode);
}

/* MOV #-16,R0 ; JMP @R0 ; NOP: the jump target is the declared exit address 0xFFFFFFF0. */
static const uint16_t return_guest[] = {UINT16_C(0xE0F0), UINT16_C(0x402B), UINT16_C(0x0009)};
/* MOV #18,R1 ; MOV.L R1,@-R15 ; MOV.L @R15+,R2 ; NOP: a store and a load on the declared stack. */
static const uint16_t stack_guest[] = {UINT16_C(0xE112), UINT16_C(0x2F16), UINT16_C(0x62F6), UINT16_C(0x0009)};
/* MOV #-1,R0 ; AND #15,R0 ; NOP: AND #imm,R0 is a scene integer row that is not a system row. */
static const uint16_t and_guest[] = {UINT16_C(0xE0FF), UINT16_C(0xC90F), UINT16_C(0x0009)};

static uint8_t big[131072];
static db_machine saved;
static uint8_t *saved_ram;
static uint8_t *saved_image;

static db_status load_words(db_machine *machine, const uint16_t *words, size_t count) {
    uint8_t bytes[256];
    if (count > sizeof(bytes) / 2U) return DB_INVALID_ARGUMENT;
    for (size_t i = 0U; i < count; ++i) {
        bytes[2U * i] = (uint8_t)(words[i] & UINT16_C(0xff));
        bytes[2U * i + 1U] = (uint8_t)(words[i] >> 8U);
    }
    return db_load(machine, bytes, 2U * count, UINT32_C(0x8C010000), UINT32_C(0x8C010000));
}

/* The whole machine: the struct bytes (the diagnostic buffers live inside it) and every buffer its pointers own.
 * The diagnostic profile owns none, the program profile owns RAM and image, the scene profile also video and sound RAM. */
static uint8_t *saved_vram;
static uint8_t *saved_sound;
#define VRAM_BYTES ((size_t)0x00800000)
#define SOUND_BYTES ((size_t)0x00200000)

static int save_machine(const db_machine *machine) {
    if (saved_ram == NULL) saved_ram = malloc(RAM_BYTES);
    if (saved_image == NULL) saved_image = malloc(IMAGE_BYTES);
    if (saved_vram == NULL) saved_vram = malloc(VRAM_BYTES);
    if (saved_sound == NULL) saved_sound = malloc(SOUND_BYTES);
    if (saved_ram == NULL || saved_image == NULL || saved_vram == NULL || saved_sound == NULL) return 1;
    (void)memcpy(&saved, machine, sizeof(saved));
    /* The probe counters are an observation surface, not guest-visible state: an accepted inert
     * access records its address there while changing nothing a guest can observe. */
    (void)memset(&saved.counters, 0, sizeof(saved.counters));
    if (machine->scene_ram != NULL) (void)memcpy(saved_ram, machine->scene_ram, RAM_BYTES);
    if (machine->scene_image != NULL) (void)memcpy(saved_image, machine->scene_image, IMAGE_BYTES);
    if (machine->scene_vram != NULL) (void)memcpy(saved_vram, machine->scene_vram, VRAM_BYTES);
    if (machine->scene_sound_ram != NULL) (void)memcpy(saved_sound, machine->scene_sound_ram, SOUND_BYTES);
    return 0;
}

static int machine_unchanged(const db_machine *machine) {
    db_machine observed = *machine;
    (void)memset(&observed.counters, 0, sizeof(observed.counters));
    return memcmp(&saved, &observed, sizeof(saved)) == 0 &&
        (machine->scene_ram == NULL || memcmp(saved_ram, machine->scene_ram, RAM_BYTES) == 0) &&
        (machine->scene_image == NULL || memcmp(saved_image, machine->scene_image, IMAGE_BYTES) == 0) &&
        (machine->scene_vram == NULL || memcmp(saved_vram, machine->scene_vram, VRAM_BYTES) == 0) &&
        (machine->scene_sound_ram == NULL || memcmp(saved_sound, machine->scene_sound_ram, SOUND_BYTES) == 0);
}

static void save_machine_struct(const db_machine *machine) {
    (void)memcpy(&saved, machine, sizeof(saved));
    (void)memset(&saved.counters, 0, sizeof(saved.counters));
}

static int machine_struct_unchanged(const db_machine *machine) {
    db_machine observed = *machine;
    (void)memset(&observed.counters, 0, sizeof(observed.counters));
    return memcmp(&saved, &observed, sizeof(saved)) == 0;
}

typedef struct b8_bus_event {
    char kind;
    uint32_t address;
    unsigned width;
    uint32_t value;
} b8_bus_event;

typedef struct b8_bus_trace {
    uint16_t opcode;
    uint8_t memory[3];
    uint32_t memory_base;
    unsigned count;
    b8_bus_event events[4];
} b8_bus_trace;

static void b8_record_bus(b8_bus_trace *trace, char kind, uint32_t address, unsigned width, uint32_t value) {
    if (trace->count < ARRAY_COUNT(trace->events)) {
        trace->events[trace->count].kind = kind;
        trace->events[trace->count].address = address;
        trace->events[trace->count].width = width;
        trace->events[trace->count].value = value;
    }
    ++trace->count;
}

static uint16_t b8_bus_fetch(void *context, uint32_t address) {
    const b8_bus_trace *trace = context;
    return address == UINT32_C(0x8C010000) ? trace->opcode : UINT16_C(0x0009);
}

static uint32_t b8_bus_read(void *context, uint32_t address, unsigned width) {
    b8_bus_trace *trace = context;
    uint32_t value = 0U;
    if (address >= trace->memory_base && address - trace->memory_base < ARRAY_COUNT(trace->memory))
        value = trace->memory[address - trace->memory_base];
    b8_record_bus(trace, 'R', address, width, value);
    return value;
}

static void b8_bus_write(void *context, uint32_t address, unsigned width, uint32_t value) {
    b8_bus_trace *trace = context;
    b8_record_bus(trace, 'W', address, width, value);
    if (address >= trace->memory_base && address - trace->memory_base < ARRAY_COUNT(trace->memory))
        trace->memory[address - trace->memory_base] = (uint8_t)value;
}

static int b8_prepare(db_machine *machine, uint16_t opcode, uint32_t sr, b8_bus_trace *trace,
                     const db_bus *bus) {
    trace->opcode = opcode;
    trace->count = 0U;
    machine->state.pc = UINT32_C(0x8C010000);
    machine->state.retired = 0U;
    machine->state.pending_branch = 0U;
    machine->state.branch_target = 0U;
    machine->state.t = 1U;
    for (unsigned i = 0U; i < 16U; ++i)
        machine->state.gpr[i] = UINT32_C(0x10203040) + (uint32_t)i * UINT32_C(0x01010101);
    for (unsigned i = 0U; i < 8U; ++i)
        machine->bank[i] = UINT32_C(0x8B000100) + (uint32_t)i * UINT32_C(0x100);
    machine->sr = sr;
    machine->ssr = UINT32_C(0x400002f1);
    machine->spc = UINT32_C(0x8C010400);
    machine->sgr = UINT32_C(0x8CFFFFFC);
    machine->vbr = UINT32_C(0x8C000000);
    machine->gbr = UINT32_C(0x8C002000);
    machine->mach = UINT32_C(0x89ABCDEF);
    machine->macl = UINT32_C(0x01234567);
    machine->pr = UINT32_C(0x8C010500);
    machine->bus = bus;
    return 0;
}

static int has_token(const char *list, const char *token) {
    const size_t length = strlen(token);
    const char *start = list;
    for (;;) {
        const char *end = strchr(start, ',');
        const size_t size = end != NULL ? (size_t)(end - start) : strlen(start);
        if (size == length && memcmp(start, token, length) == 0) return 1;
        if (end == NULL) return 0;
        start = end + 1;
    }
}

/* The declared boot state of a program machine whose image occupies RAM bytes [begin, end). */
static int check_boot(db_machine *machine, size_t begin, size_t end) {
    db_snapshot snapshot;
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    int zero = 1;
    for (unsigned i = 0U; i < 15U; ++i) zero = zero && snapshot.gpr[i] == 0U;
    CHECK(zero == 1);
    CHECK(snapshot.gpr[15] == UINT32_C(0x8CFFFFFC));
    CHECK(snapshot.pc == UINT32_C(0x8C010000));
    CHECK(snapshot.t == 0U && snapshot.retired == 0U);
    CHECK(snapshot.pending_branch == 0U && snapshot.branch_target == 0U);
    CHECK(machine->sr == UINT32_C(0x400000F0));
    CHECK((machine->sr & (UINT32_C(0x200) | UINT32_C(0x100))) == 0U);
    CHECK(machine->pr == UINT32_C(0xFFFFFFF0));
    CHECK(machine->program == 1U && machine->scene == 0U);
    CHECK(machine->scene_vram == NULL && machine->scene_sound_ram == NULL);
    int clean = 1;
    for (size_t i = 0U; i < RAM_BYTES; ++i)
        if ((i < begin || i >= end) && machine->scene_ram[i] != 0U) clean = 0;
    CHECK(clean == 1);
    uint8_t buffer[4];
    CHECK(db_read_memory(machine, UINT32_C(0xA5000000), buffer, sizeof(buffer)) == DB_INVALID_ARGUMENT);
    return 0;
}

static int group_boot(void) {
    static const char *const tokens[] = {
        "BIOS", "loader-state", "syscalls", "system-instructions", "interrupts", "timers", "caches", "P2-stores",
        "P2-register-loads", "serial-receive", "serial-timing", "serial-FIFO", "flow-control", "FPU", "MMU", "video",
        "audio", "input", "media", "cycles", "declared-boot-state", "declared-exit-sentinel",
        "instant-transmit-capture"
    };
    db_profile profile;
    CHECK(db_get_profile("dreamcast-direct-load-program", &profile) == DB_OK);
    CHECK(strcmp(profile.id, "dreamcast-direct-load-program") == 0);
    CHECK(strcmp(profile.work_unit, "retired-instruction") == 0);
    CHECK(profile.ram_base == UINT32_C(0x8C000000) && profile.ram_size == UINT32_C(0x01000000));
    CHECK(profile.entry == UINT32_C(0x8C010000) && profile.stack == UINT32_C(0x8CFFFFFC));
    CHECK(profile.mailbox == 0U && profile.vram_base == 0U && profile.vram_size == 0U);
    CHECK(profile.image_max == 65536U && profile.max_budget == 1000000U);
    CHECK(profile.little_endian == 1U && profile.initial_t == 0U);
    for (unsigned i = 0U; i < 16U; ++i)
        CHECK(profile.initial_gpr[i] == (i == 15U ? UINT32_C(0x8CFFFFFC) : 0U));
    for (size_t i = 0U; i < ARRAY_COUNT(tokens); ++i) CHECK(has_token(profile.unsupported, tokens[i]) == 1);
    CHECK(has_token(profile.unsupported, "boot-state") == 0);

    db_machine *machine = NULL;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
    CHECK(check_boot(machine, 0U, 0U) == 0);
    CHECK(load_words(machine, return_guest, ARRAY_COUNT(return_guest)) == DB_OK);
    CHECK(check_boot(machine, 0x10000U, 0x10006U) == 0);
    uint8_t word[2];
    CHECK(db_read_memory(machine, UINT32_C(0x8C010000), word, sizeof(word)) == DB_OK);
    CHECK(word[0] == 0xF0U && word[1] == 0xE0U);

    /* Reset restores the declared state over dirtied registers, PR and RAM. */
    db_run_result result;
    CHECK(db_run(machine, 3U, &result) == DB_OK && result.retired == 3U);
    machine->pr = 0U;
    machine->scene_ram[0] = 0xAAU;
    machine->scene_ram[0x20000] = 0xAAU;
    machine->scene_ram[RAM_BYTES - 1U] = 0xAAU;
    CHECK(db_reset(machine) == DB_OK);
    CHECK(check_boot(machine, 0x10000U, 0x10006U) == 0);

    /* A 65,536-byte image is accepted at the entry and fills exactly the cap. */
    for (size_t i = 0U; i < IMAGE_BYTES; ++i) big[i] = (uint8_t)(i * 7U + 3U);
    CHECK(db_load(machine, big, IMAGE_BYTES, UINT32_C(0x8C010000), UINT32_C(0x8C010000)) == DB_OK);
    CHECK(check_boot(machine, 0x10000U, 0x10000U + IMAGE_BYTES) == 0);
    CHECK(memcmp(machine->scene_ram + 0x10000U, big, IMAGE_BYTES) == 0);
    CHECK(machine->image_length == IMAGE_BYTES);

    /* The scene integer rows that are not system rows decode; the system rows do not. */
    CHECK(load_words(machine, stack_guest, ARRAY_COUNT(stack_guest)) == DB_OK);
    CHECK(db_run(machine, 4U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 4U);
    db_snapshot snapshot;
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[1] == 18U && snapshot.gpr[2] == 18U && snapshot.gpr[15] == UINT32_C(0x8CFFFFFC));
    CHECK(load_words(machine, and_guest, ARRAY_COUNT(and_guest)) == DB_OK);
    CHECK(db_run(machine, 3U, &result) == DB_OK && result.retired == 3U);
    CHECK(db_inspect(machine, &snapshot) == DB_OK && snapshot.gpr[0] == 15U);
    static const uint16_t system_words[] = {
        UINT16_C(0x402E), UINT16_C(0xC310), UINT16_C(0x002B), UINT16_C(0x0002), UINT16_C(0x4007)
    };
    for (size_t i = 0U; i < ARRAY_COUNT(system_words); ++i) {
        CHECK(load_words(machine, &system_words[i], 1U) == DB_OK);
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
        CHECK(result.pc == UINT32_C(0x8C010000) && result.opcode == system_words[i]);
    }

    /* Three separate refusal branches, each leaving the whole machine unchanged. */
    CHECK(load_words(machine, return_guest, ARRAY_COUNT(return_guest)) == DB_OK);
    db_run_result slot;
    CHECK(db_run(machine, 2U, &slot) == DB_OK && slot.retired == 2U);
    CHECK(machine->state.pending_branch == 1U);
    static const size_t over_lengths[] = {65538U, 65540U, 131072U};
    for (size_t i = 0U; i < ARRAY_COUNT(over_lengths); ++i)
        for (unsigned again = 0U; again < 2U; ++again) {
            CHECK(save_machine(machine) == 0);
            CHECK(db_load(machine, big, over_lengths[i], UINT32_C(0x8C010000), UINT32_C(0x8C010000)) ==
                  DB_INVALID_ARGUMENT);
            CHECK(machine_unchanged(machine) == 1);
        }
    (void)puts("CONTROL load-over-cap refused");
    static const size_t odd_lengths[] = {1U, 3U, 7U, 65535U};
    for (size_t i = 0U; i < ARRAY_COUNT(odd_lengths); ++i)
        for (unsigned again = 0U; again < 2U; ++again) {
            CHECK(save_machine(machine) == 0);
            CHECK(db_load(machine, big, odd_lengths[i], UINT32_C(0x8C010000), UINT32_C(0x8C010000)) ==
                  DB_INVALID_ARGUMENT);
            CHECK(machine_unchanged(machine) == 1);
        }
    (void)puts("CONTROL load-odd-length refused");
    static const struct { uint32_t address; size_t length; } outside[] = {
        {UINT32_C(0x8BFFFFFE), 4U}, {UINT32_C(0x8D000000), 2U}, {UINT32_C(0x8CFFFFFE), 4U},
        {UINT32_C(0x00000000), 2U}, {UINT32_C(0xFFFFFFFE), 2U}, {UINT32_C(0x8CFF0002), 65536U},
        {UINT32_C(0xA5000000), 2U}
    };
    for (size_t i = 0U; i < ARRAY_COUNT(outside); ++i)
        for (unsigned again = 0U; again < 2U; ++again) {
            CHECK(save_machine(machine) == 0);
            CHECK(db_load(machine, big, outside[i].length, outside[i].address, outside[i].address) ==
                  DB_INVALID_ARGUMENT);
            CHECK(machine_unchanged(machine) == 1);
        }
    (void)puts("CONTROL load-out-of-range refused");

    /* The device calls stay unsupported: the program profile carries no device capability. */
    db_framebuffer_snapshot frame;
    CHECK(db_copy_framebuffer(machine, big, sizeof(big), &frame) == DB_UNSUPPORTED);
    (void)puts("CONTROL framebuffer-unsupported refused");
    const db_scene_input input = {0};
    CHECK(db_submit_input(machine, &input) == DB_UNSUPPORTED);
    (void)puts("CONTROL input-unsupported refused");
    db_audio_snapshot audio;
    CHECK(db_advance_audio(machine, 4U, big, 16U, &audio) == DB_UNSUPPORTED);
    (void)puts("CONTROL audio-unsupported refused");
    db_destroy(machine);
    return 0;
}

/* One run of the return guest on a fresh program machine, as a snapshot and a result. */
static int run_split(unsigned first, db_snapshot *final, db_run_result *last) {
    db_machine *machine = NULL;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, return_guest, ARRAY_COUNT(return_guest)) == DB_OK);
    db_run_result result;
    CHECK(db_run(machine, first, &result) == DB_OK && result.retired == first);
    CHECK(db_run(machine, 3U - first, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 3U - first);
    CHECK(result.pc == UINT32_C(0xFFFFFFF0) && result.cumulative_retired == 3U);
    CHECK(db_run(machine, 1U, last) == DB_OK);
    CHECK(db_inspect(machine, final) == DB_OK);
    db_destroy(machine);
    return 0;
}

static int same_snapshot(const db_snapshot *a, const db_snapshot *b) {
    return memcmp(a->gpr, b->gpr, sizeof(a->gpr)) == 0 && a->pc == b->pc && a->loaded == b->loaded &&
        a->retired == b->retired && a->pending_branch == b->pending_branch &&
        a->branch_target == b->branch_target && a->t == b->t;
}

/* Forces the program counter to a place no public call reaches and expects a fetch fault, not the return. */
static int forced_pc(db_machine *machine, uint32_t pc, uint32_t pending) {
    for (unsigned again = 0U; again < 2U; ++again) {
        machine->state.pc = pc;
        machine->state.pending_branch = pending;
        CHECK(save_machine(machine) == 0);
        db_run_result result;
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        if (result.stop != DB_STOP_FETCH_FAULT) report_stop(&result);
        CHECK(result.stop == DB_STOP_FETCH_FAULT && result.retired == 0U && result.cumulative_retired == 3U);
        CHECK(result.pc == pc && result.fault_address == pc);
        CHECK(machine_unchanged(machine) == 1);
    }
    return 0;
}

static int group_exit(void) {
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, return_guest, ARRAY_COUNT(return_guest)) == DB_OK);
    CHECK(db_run(machine, 3U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 3U && result.pc == UINT32_C(0xFFFFFFF0));
    CHECK(result.requested == 3U && result.cumulative_retired == 3U);
    CHECK(save_machine(machine) == 0);
    for (unsigned again = 0U; again < 3U; ++again) {
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        if (result.stop != DB_STOP_PROGRAM_RETURN) report_stop(&result);
        CHECK(result.stop == DB_STOP_PROGRAM_RETURN && result.retired == 0U && result.requested == 1U);
        CHECK(result.pc == UINT32_C(0xFFFFFFF0) && result.fault_address == 0U && result.cumulative_retired == 3U);
        CHECK(machine_unchanged(machine) == 1);
    }

    /* A zero budget at the sentinel does no work and is not the return. */
    CHECK(db_run(machine, 0U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 0U);
    CHECK(machine_unchanged(machine) == 1);

    /* A fresh run with a larger budget retires the three instructions and then returns. */
    CHECK(db_reset(machine) == DB_OK);
    CHECK(db_run(machine, 10U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_PROGRAM_RETURN && result.retired == 3U && result.cumulative_retired == 3U);
    CHECK(result.pc == UINT32_C(0xFFFFFFF0) && result.fault_address == 0U);

    /* Every split of the budget gives the same final state and the same return. */
    db_snapshot whole;
    CHECK(db_inspect(machine, &whole) == DB_OK);
    for (unsigned first = 0U; first <= 3U; ++first) {
        db_snapshot split;
        db_run_result last;
        CHECK(run_split(first, &split, &last) == 0);
        CHECK(last.stop == DB_STOP_PROGRAM_RETURN && last.retired == 0U && last.pc == UINT32_C(0xFFFFFFF0));
        CHECK(last.fault_address == 0U && last.cumulative_retired == 3U);
        CHECK(same_snapshot(&split, &whole) == 1);
    }

    /* The return needs no branch pending and the exact even address; each refusal has its own control. */
    CHECK(db_reset(machine) == DB_OK);
    CHECK(db_run(machine, 2U, &result) == DB_OK && result.retired == 2U);
    CHECK(machine->state.pending_branch == 1U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(forced_pc(machine, UINT32_C(0xFFFFFFF0), 1U) == 0);
    (void)puts("CONTROL sentinel-pending-branch refused");
    CHECK(forced_pc(machine, UINT32_C(0xFFFFFFF2), 0U) == 0);
    (void)puts("CONTROL sentinel-neighbour-high refused");
    CHECK(forced_pc(machine, UINT32_C(0xFFFFFFEE), 0U) == 0);
    (void)puts("CONTROL sentinel-neighbour-low refused");
    CHECK(forced_pc(machine, UINT32_C(0xFFFFFFF1), 0U) == 0);
    (void)puts("CONTROL sentinel-odd-pc refused");
    db_destroy(machine);

    /* The diagnostic and scene profiles fault at the same address and do not know the return. */
    static const char *const older[] = {"dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"};
    for (size_t i = 0U; i < ARRAY_COUNT(older); ++i) {
        machine = NULL;
        CHECK(db_create(older[i], &machine) == DB_OK);
        CHECK(load_words(machine, return_guest, ARRAY_COUNT(return_guest)) == DB_OK);
        CHECK(db_run(machine, 10U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_FETCH_FAULT && result.retired == 3U && result.cumulative_retired == 3U);
        CHECK(result.pc == UINT32_C(0xFFFFFFF0) && result.fault_address == UINT32_C(0xFFFFFFF0));
        CHECK(machine->program == 0U && machine->pr == 0U);
        db_destroy(machine);
    }
    (void)puts("CONTROL old-profile-sentinel refused");
    return 0;
}

/* Eight register-only forms in one original guest, loaded at 0x8C010000 in the program profile. Every expected value
 * below is worked out by hand from the manual operation lines; none comes from a Core run.
 *   E10C MOV #12,R1           E20A MOV #10,R2          221B OR R1,R2 (R2 = 10 | 12 = 14)
 *   E305 MOV #5,R3            4301 SHLR R3 (R3 = 2, T = bit 0 of 5 = 1)
 *   E503 MOV #3,R5            4524 ROTCL R5 (R5 = 3 << 1 | T = 7, T = old bit 31 = 0)
 *   E403 MOV #3,R4            4428 SHLL16 R4 (R4 = 3 << 16)
 *   0019 DIV0U (M, Q, T clear) E610 MOV #16,R6         E703 MOV #3,R7
 *   3674 DIV1 R7,R6: old Q 0, Q = MSB(R6) = 0, R6 = 16 << 1 | T(0) = 32, M is 0 so R6 = 32 - 3 = 29, no borrow
 *        (29 is not above 32) so tmp1 = 0 and Q stays 0, and T = (Q == M) = 1
 *   082A STS PR,R8 (the boot PR)   E924 MOV #36,R9   492A LDS R9,PR   0A2A STS PR,R10 */
static const uint16_t registers_guest[] = {
    UINT16_C(0xE10C), UINT16_C(0xE20A), UINT16_C(0x221B), UINT16_C(0xE305), UINT16_C(0x4301),
    UINT16_C(0xE503), UINT16_C(0x4524), UINT16_C(0xE403), UINT16_C(0x4428), UINT16_C(0x0019),
    UINT16_C(0xE610), UINT16_C(0xE703), UINT16_C(0x3674), UINT16_C(0x082A), UINT16_C(0xE924),
    UINT16_C(0x492A), UINT16_C(0x0A2A)
};

/* The final registers of the 17-instruction run, as hand-written values. */
static int check_registers_final(const db_machine *machine, const db_snapshot *snapshot, const db_run_result *result) {
    CHECK(result->stop == DB_STOP_BUDGET && result->retired == 17U && result->cumulative_retired == 17U);
    CHECK(result->pc == UINT32_C(0x8C010022) && snapshot->pc == UINT32_C(0x8C010022));
    CHECK(snapshot->gpr[0] == 0U && snapshot->gpr[1] == UINT32_C(0xC) && snapshot->gpr[2] == UINT32_C(0xE));
    CHECK(snapshot->gpr[3] == 2U && snapshot->gpr[4] == UINT32_C(0x30000) && snapshot->gpr[5] == 7U);
    CHECK(snapshot->gpr[6] == UINT32_C(0x1D) && snapshot->gpr[7] == 3U);
    CHECK(snapshot->gpr[8] == UINT32_C(0xFFFFFFF0) && snapshot->gpr[9] == UINT32_C(0x24));
    CHECK(snapshot->gpr[10] == UINT32_C(0x24) && snapshot->gpr[15] == UINT32_C(0x8CFFFFFC));
    CHECK(machine->pr == UINT32_C(0x24) && snapshot->t == 1U);
    CHECK((machine->sr & UINT32_C(0x200)) == 0U && (machine->sr & UINT32_C(0x100)) == 0U);
    CHECK(snapshot->pending_branch == 0U && snapshot->retired == 17U);
    return 0;
}

static int group_forms_registers(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot snapshot;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, registers_guest, ARRAY_COUNT(registers_guest)) == DB_OK);

    /* After 5 retired: SHLR moved bit 0 of 5 into T and left 2. */
    CHECK(db_run(machine, 5U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 5U);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[3] == 2U && snapshot.t == 1U && snapshot.gpr[2] == UINT32_C(0xE));
    CHECK(snapshot.pc == UINT32_C(0x8C01000A));

    /* After 7 retired: ROTCL took T in at bit 0 and moved the old bit 31 into T. */
    CHECK(db_run(machine, 2U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 2U);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[5] == 7U && snapshot.t == 0U && snapshot.retired == 7U);

    /* After 17 retired every register, PR, T and the private M and Q bits hold the hand-written values. */
    CHECK(db_run(machine, 10U, &result) == DB_OK);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(result.retired == 10U && result.stop == DB_STOP_BUDGET && result.cumulative_retired == 17U);
    CHECK(snapshot.gpr[2] == UINT32_C(0xE) && snapshot.gpr[6] == UINT32_C(0x1D) && snapshot.t == 1U);
    CHECK(snapshot.pc == UINT32_C(0x8C010022) && machine->pr == UINT32_C(0x24));
    CHECK((machine->sr & UINT32_C(0x300)) == 0U);
    db_snapshot split = snapshot;

    /* One run of 17 after reset gives the same final state. */
    CHECK(db_reset(machine) == DB_OK);
    CHECK(db_run(machine, 17U, &result) == DB_OK);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(check_registers_final(machine, &snapshot, &result) == 0);
    CHECK(memcmp(&split, &snapshot, sizeof(split)) == 0);
    db_destroy(machine);
    return 0;
}

/* ---- the seven memory and branch forms, the slot rules, the PR rules and the decode sets ----
 * Every expected value is worked out by hand from the manual operation lines and the encodings, before the rows.
 *
 * Original guest at 0x8C010000 (offset: word, form, effect):
 *   00 0009 NOP
 *   02 C7FF MOVA #255: R0 = (0x8C010002 with the low two bits cleared) + 4 + 255 * 4 = 0x8C010400
 *   04 6103 MOV R0,R1                       06 E085 MOV #-123,R0 (R0 = 0xFFFFFF85)
 *   08 8013 MOV.B R0,@(3,R1): byte 0x85 to 0x8C010403
 *   0A 8112 MOV.W R0,@(2,R1): word 0xFF85 to 0x8C010404 (two times the displacement)
 *   0C E000 MOV #0,R0                       0E 8512 MOV.W @(2,R1),R0: R0 = 0xFFFFFF85 (sign-extended)
 *   10 6213 MOV R1,R2                       12 7203 ADD #3,R2: R2 = 0x8C010403
 *   14 6324 MOV.B @R2+,R3: R3 = 0xFFFFFF85, R2 = 0x8C010404
 *   16 6224 MOV.B @R2+,R2: the loaded value wins, so R2 = 0xFFFFFF85 and Rm is not incremented
 *   18 B002 BSR: target 0x8C010018 + 4 + 2 * 2 = 0x8C010020, PR = 0x8C01001C before the slot
 *   1A 042A STS PR,R4 (slot): R4 = 0x8C01001C
 *   1C E501 MOV #1,R5 (not run on the way out)      1E 0009 NOP
 *   20 000B RTS: returns to the PR captured before its slot, 0x8C01001C
 *   22 E609 MOV #9,R6 (slot)
 * 17 retired: the BSR and its slot (2), the RTS and its slot (2) and the MOV #1,R5 at the return address. */
static const uint16_t memory_guest[] = {
    UINT16_C(0x0009), UINT16_C(0xC7FF), UINT16_C(0x6103), UINT16_C(0xE085), UINT16_C(0x8013), UINT16_C(0x8112),
    UINT16_C(0xE000), UINT16_C(0x8512), UINT16_C(0x6213), UINT16_C(0x7203), UINT16_C(0x6324), UINT16_C(0x6224),
    UINT16_C(0xB002), UINT16_C(0x042A), UINT16_C(0xE501), UINT16_C(0x0009), UINT16_C(0x000B), UINT16_C(0xE609)
};

/* Every RAM byte outside the image and the three stored bytes is still zero. */
static int ram_only_image_and_stores(const db_machine *machine, size_t image_end) {
    for (size_t i = 0U; i < RAM_BYTES; ++i) {
        if (i >= 0x10000U && i < image_end) continue;
        if (i == 0x10403U || i == 0x10404U || i == 0x10405U) continue;
        if (machine->scene_ram[i] != 0U) return 0;
    }
    return 1;
}

/* One refused access: the guest is the setup words and the faulting word; the first run retires only the setup. */
static int fault_branch(const uint16_t *setup, size_t setup_count, uint16_t word, db_stop stop, uint32_t address,
                        uint32_t r1) {
    uint16_t guest[4];
    for (size_t i = 0U; i < setup_count; ++i) guest[i] = setup[i];
    guest[setup_count] = word;
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot snapshot;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, guest, setup_count + 1U) == DB_OK);
    if (setup_count != 0U) CHECK(db_run(machine, (uint32_t)setup_count, &result) == DB_OK && result.retired == setup_count);
    for (unsigned again = 0U; again < 2U; ++again) {
        CHECK(save_machine(machine) == 0);
        CHECK(db_run(machine, 4U, &result) == DB_OK);
        if (result.stop != stop) report_stop(&result);
        CHECK(result.stop == stop && result.retired == 0U && result.cumulative_retired == setup_count);
        CHECK(result.pc == UINT32_C(0x8C010000) + 2U * (uint32_t)setup_count && result.opcode == word);
        CHECK(result.fault_address == address);
        CHECK(machine_unchanged(machine) == 1);
    }
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[0] == 0U && snapshot.gpr[1] == r1 && snapshot.gpr[2] == 0U && snapshot.retired == setup_count);
    db_destroy(machine);
    return 0;
}

static int group_forms_memory_branch(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot snapshot;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, memory_guest, ARRAY_COUNT(memory_guest)) == DB_OK);
    const size_t image_end = 0x10000U + 2U * ARRAY_COUNT(memory_guest);

    CHECK(db_run(machine, 8U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 8U);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[0] == UINT32_C(0xFFFFFF85) && snapshot.gpr[1] == UINT32_C(0x8C010400));
    CHECK(snapshot.pc == UINT32_C(0x8C010010) && snapshot.t == 0U);
    CHECK(machine->scene_ram[0x10403] == 0x85U && machine->scene_ram[0x10404] == 0x85U);
    CHECK(machine->scene_ram[0x10405] == 0xFFU);
    CHECK(ram_only_image_and_stores(machine, image_end) == 1);

    CHECK(db_run(machine, 3U, &result) == DB_OK && result.retired == 3U);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[2] == UINT32_C(0x8C010404) && snapshot.gpr[3] == UINT32_C(0xFFFFFF85));

    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[2] == UINT32_C(0xFFFFFF85) && snapshot.gpr[3] == UINT32_C(0xFFFFFF85));

    CHECK(db_run(machine, 5U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 5U && result.cumulative_retired == 17U);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[4] == UINT32_C(0x8C01001C) && snapshot.gpr[6] == 9U && snapshot.gpr[5] == 1U);
    CHECK(machine->pr == UINT32_C(0x8C01001C) && snapshot.pc == UINT32_C(0x8C01001E));
    CHECK(snapshot.pending_branch == 0U && snapshot.retired == 17U);
    CHECK(ram_only_image_and_stores(machine, image_end) == 1);
    db_destroy(machine);

    /* Four separate refusal branches, one counted control each; MOV #1,R1 sets the odd address. */
    static const uint16_t one_in_r1[] = {UINT16_C(0xE101)};
    CHECK(fault_branch(NULL, 0U, UINT16_C(0x8510), DB_STOP_LOAD_FAULT, 0U, 0U) == 0);
    CHECK(fault_branch(NULL, 0U, UINT16_C(0x6214), DB_STOP_LOAD_FAULT, 0U, 0U) == 0);
    (void)puts("CONTROL new-load-fault-invalid refused");
    CHECK(fault_branch(one_in_r1, 1U, UINT16_C(0x8510), DB_STOP_LOAD_FAULT, 1U, 1U) == 0);
    (void)puts("CONTROL new-load-fault-odd refused");
    CHECK(fault_branch(NULL, 0U, UINT16_C(0x8010), DB_STOP_STORE_FAULT, 0U, 0U) == 0);
    CHECK(fault_branch(NULL, 0U, UINT16_C(0x8110), DB_STOP_STORE_FAULT, 0U, 0U) == 0);
    (void)puts("CONTROL new-store-fault-invalid refused");
    CHECK(fault_branch(one_in_r1, 1U, UINT16_C(0x8110), DB_STOP_STORE_FAULT, 1U, 1U) == 0);
    (void)puts("CONTROL new-store-fault-odd refused");
    return 0;
}

/* BRA with disp 0 then a slot word: the BRA retires, then the slot word is judged. */
static int slot_branch(const char *profile, uint16_t slot_word, db_stop stop) {
    const uint16_t guest[] = {UINT16_C(0xA000), slot_word};
    db_machine *machine = NULL;
    db_run_result result;
    CHECK(db_create(profile, &machine) == DB_OK);
    CHECK(load_words(machine, guest, 2U) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U && machine->state.pending_branch == 1U);
    for (unsigned again = 0U; again < 2U; ++again) {
        CHECK(save_machine(machine) == 0);
        CHECK(db_run(machine, 4U, &result) == DB_OK);
        if (result.stop != stop) report_stop(&result);
        CHECK(result.stop == stop && result.retired == 0U && result.cumulative_retired == 1U);
        CHECK(result.pc == UINT32_C(0x8C010002) && result.opcode == slot_word && result.fault_address == 0U);
        CHECK(machine_unchanged(machine) == 1);
    }
    db_destroy(machine);
    return 0;
}

static int group_slots(void) {
    static const uint16_t slot_words[] = {UINT16_C(0xB000), UINT16_C(0x000B), UINT16_C(0xC700)};
    for (size_t i = 0U; i < ARRAY_COUNT(slot_words); ++i)
        CHECK(slot_branch("dreamcast-direct-load-program", slot_words[i], DB_STOP_ILLEGAL_SLOT) == 0);
    (void)puts("CONTROL slot-illegal-program stopped");
    static const char *const older[] = {"dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"};
    for (size_t p = 0U; p < ARRAY_COUNT(older); ++p)
        for (size_t i = 0U; i < ARRAY_COUNT(slot_words); ++i)
            CHECK(slot_branch(older[p], slot_words[i], DB_STOP_UNSUPPORTED_OPCODE) == 0);
    (void)puts("CONTROL slot-unsupported-old-profiles refused");

    /* BSR displacement 1 then STS PR,R0: PR is the BSR address plus 4 before the slot runs. */
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot snapshot;
    static const uint16_t bsr_guest[] = {UINT16_C(0xB001), UINT16_C(0x002A)};
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, bsr_guest, 2U) == DB_OK);
    CHECK(db_run(machine, 2U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 2U);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[0] == UINT32_C(0x8C010004) && snapshot.pc == UINT32_C(0x8C010006));
    CHECK(machine->pr == UINT32_C(0x8C010004) && snapshot.pending_branch == 0U);
    db_destroy(machine);

    /* MOV.L @(8,PC),R0 ; LDS R0,PR ; RTS ; LDS R1,PR (slot, R1 zero): the target is the PR before the slot. */
    static const uint16_t rts_guest[] = {
        UINT16_C(0xD002), UINT16_C(0x402A), UINT16_C(0x000B), UINT16_C(0x412A), UINT16_C(0x0009), UINT16_C(0x0009),
        UINT16_C(0x0010), UINT16_C(0x8C01), UINT16_C(0x0009)
    };
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, rts_guest, ARRAY_COUNT(rts_guest)) == DB_OK);
    CHECK(db_run(machine, 4U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 4U);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.pc == UINT32_C(0x8C010010) && snapshot.gpr[0] == UINT32_C(0x8C010010));
    CHECK(machine->pr == 0U && snapshot.gpr[1] == 0U && snapshot.pending_branch == 0U);
    db_destroy(machine);
    return 0;
}

typedef struct pattern {
    uint16_t mask, match;
} pattern;

static int in_patterns(const pattern *list, size_t count, uint32_t word) {
    for (size_t i = 0U; i < count; ++i)
        if ((word & list[i].mask) == list[i].match) return 1;
    return 0;
}

/* The 18 f0ff system words, the TRAPA row and RTE: the system rows the program profile leaves out. */
static const pattern system_patterns[] = {
    {0xF0FF, 0x400E}, {0xF0FF, 0x402E}, {0xF0FF, 0x403E}, {0xF0FF, 0x404E}, {0xF0FF, 0x4007}, {0xF0FF, 0x4027},
    {0xF0FF, 0x4037}, {0xF0FF, 0x4047}, {0xF0FF, 0x4003}, {0xF0FF, 0x4023}, {0xF0FF, 0x4033}, {0xF0FF, 0x4043},
    {0xF0FF, 0x4032}, {0xF0FF, 0x0002}, {0xF0FF, 0x0022}, {0xF0FF, 0x0032}, {0xF0FF, 0x0042}, {0xF0FF, 0x003A},
    {0xFF00, 0xC300}, {0xFFFF, 0x002B}
};
/* Program-profile forms admitted through B1–B9. */
static const pattern new_patterns[] = {
    {0xF00F, 0x200B}, {0xFFFF, 0x0019}, {0xF00F, 0x3004}, {0xF0FF, 0x4001}, {0xF0FF, 0x4028}, {0xF0FF, 0x4024},
    {0xF0FF, 0x002A}, {0xF0FF, 0x402A}, {0xF00F, 0x6004}, {0xFF00, 0x8000}, {0xFF00, 0x8100}, {0xFF00, 0x8500},
    {0xF000, 0xB000}, {0xFFFF, 0x000B}, {0xFF00, 0xC700},
    {0xFF00, 0x8400}, /* B1 tracer: MOV.B @(disp,Rm),R0 */
    {0xF0FF, 0x400B}, {0xF0FF, 0x4022}, {0xF0FF, 0x4026}, {0xFF00, 0x8D00},
    {0xF0FF, 0x0023}, {0xF0FF, 0x0003}, {0xF000, 0x5000},
    {0xF00F, 0x000C}, {0xF00F, 0x000D}, {0xF00F, 0x000E},
    {0xF00F, 0x0004}, {0xF00F, 0x0005}, {0xF00F, 0x0006},
    {0xF00F, 0x6005}, {0xF00F, 0x2004}, {0xF00F, 0x2005},
    {0xF00F, 0x3000}, {0xFF00, 0x8800}, {0xF00F, 0x3002}, {0xF00F, 0x3003},
    {0xF00F, 0x3006}, {0xF00F, 0x3007}, {0xF0FF, 0x4015}, {0xF00F, 0x200C},
    {0xF0FF, 0x4011}, {0xF0FF, 0x0029}, {0xFFFF, 0x0008}, {0xFFFF, 0x0018},
    {0xF00F, 0x3008}, {0xF00F, 0x300A}, {0xF00F, 0x300B}, {0xF00F, 0x300E}, {0xF00F, 0x300F},
    {0xF00F, 0x600B}, {0xF00F, 0x600A}, {0xF00F, 0x6007}, {0xF00F, 0x2009}, {0xF00F, 0x200A},
    {0xFF00, 0xCB00}, {0xFF00, 0xCA00}, {0xF00F, 0x200D}, {0xF00F, 0x6008}, {0xF00F, 0x6009},
    {0xF00F, 0x600E}, {0xF00F, 0x600F},
    {0xF0FF, 0x4000}, {0xF0FF, 0x4008}, {0xF0FF, 0x4018}, {0xF0FF, 0x4009},
    {0xF0FF, 0x4019}, {0xF0FF, 0x4029}, {0xF0FF, 0x4020}, {0xF0FF, 0x4021},
    {0xF00F, 0x400C}, {0xF0FF, 0x4004}, {0xF0FF, 0x4005}, {0xF0FF, 0x4025},
    {0xF00F, 0x0007}, {0xF00F, 0x200F}, {0xF00F, 0x200E}, {0xF00F, 0x300D}, {0xF00F, 0x3005},
    {0xF0FF, 0x001A}, {0xF0FF, 0x000A},
    {0xFFFF, 0x0028}, {0xF00F, 0x2007}, {0xF0FF, 0x400A}, {0xF0FF, 0x401A},
    {0xF0FF, 0x4006}, {0xF0FF, 0x4016},
    {0xF0FF, 0x4002}, {0xF0FF, 0x4012},
    {0xF0FF, 0x401E}, {0xF0FF, 0x4017}, {0xF0FF, 0x0012}, {0xF0FF, 0x4013},
    {0xFF00, 0xC400}, {0xFF00, 0xC500}, {0xFF00, 0xC600},
    {0xFF00, 0xC000}, {0xFF00, 0xC100}, {0xFF00, 0xC200},
    {0xFF00, 0xCC00}, {0xFF00, 0xCD00}, {0xFF00, 0xCE00}, {0xFF00, 0xCF00},
    {0xFFFF, 0x0048}, {0xFFFF, 0x0058}, {0xF0FF, 0x401B}, {0xF0FF, 0x0083}
};
static const pattern postinc_long[] = {{0xF00F, 0x6006}};

static int group_decode_sets(void) {
    db_machine *program = NULL, *scene = NULL, *diagnostic = NULL;
    CHECK(db_create("dreamcast-direct-load-program", &program) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-scene", &scene) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-diagnostic", &diagnostic) == DB_OK);
    unsigned program_count = 0U, scene_count = 0U, diagnostic_count = 0U, wrong = 0U, leaked = 0U;
    for (uint32_t word = 0U; word <= UINT32_C(0xFFFF); ++word) {
        const int in_scene = scene->decode[word] != 0U;
        const int is_new = in_patterns(new_patterns, ARRAY_COUNT(new_patterns), word);
        const int expected = (in_scene && !in_patterns(system_patterns, ARRAY_COUNT(system_patterns), word)) ||
            is_new || in_patterns(postinc_long, 1U, word);
        if ((program->decode[word] != 0U) != expected) ++wrong;
        if (is_new && (in_scene || diagnostic->decode[word] != 0U)) ++leaked;
        program_count += program->decode[word] != 0U;
        scene_count += in_scene;
        diagnostic_count += diagnostic->decode[word] != 0U;
    }
    CHECK(wrong == 0U && leaked == 0U);
    CHECK(program_count == 57242U && scene_count == 33876U && diagnostic_count == 14865U);
    db_destroy(program);
    db_destroy(scene);
    db_destroy(diagnostic);

    /* One word of each new form refused by the scene and the diagnostic profile, nothing changed. */
    static const uint16_t words[] = {
        UINT16_C(0x221B), UINT16_C(0x0019), UINT16_C(0x3674), UINT16_C(0x4301), UINT16_C(0x4428), UINT16_C(0x4524),
        UINT16_C(0x082A), UINT16_C(0x492A), UINT16_C(0x6324), UINT16_C(0x8013), UINT16_C(0x8112), UINT16_C(0x8512),
        UINT16_C(0xB002), UINT16_C(0x000B), UINT16_C(0xC7FF), UINT16_C(0x8433),
        UINT16_C(0x410B), UINT16_C(0x4522), UINT16_C(0x4526), UINT16_C(0x8D02),
        UINT16_C(0x0323), UINT16_C(0x0303), UINT16_C(0x5232), UINT16_C(0x023C),
        UINT16_C(0x023D), UINT16_C(0x023E), UINT16_C(0x0234), UINT16_C(0x0235),
        UINT16_C(0x0236), UINT16_C(0x6255), UINT16_C(0x2344), UINT16_C(0x2355),
        UINT16_C(0x3120), UINT16_C(0x8880), UINT16_C(0x3122), UINT16_C(0x3123), UINT16_C(0x3126), UINT16_C(0x3127),
        UINT16_C(0x4115), UINT16_C(0x212c), UINT16_C(0x4111), UINT16_C(0x0129), UINT16_C(0x0008), UINT16_C(0x0018),
        UINT16_C(0x4100), UINT16_C(0x4108), UINT16_C(0x4118), UINT16_C(0x4109), UINT16_C(0x4119), UINT16_C(0x4129),
        UINT16_C(0x4120), UINT16_C(0x4121), UINT16_C(0x412c), UINT16_C(0x4104), UINT16_C(0x4105), UINT16_C(0x4125),
        UINT16_C(0x0028), UINT16_C(0x2317), UINT16_C(0x430a), UINT16_C(0x431a),
        UINT16_C(0x4506), UINT16_C(0x4516), UINT16_C(0x4502), UINT16_C(0x4512), UINT16_C(0x0a83)
    };
    static const char *const older[] = {"dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"};
    for (size_t p = 0U; p < ARRAY_COUNT(older); ++p)
        for (size_t i = 0U; i < ARRAY_COUNT(words); ++i) {
            db_machine *machine = NULL;
            db_run_result result;
            CHECK(db_create(older[p], &machine) == DB_OK);
            CHECK(load_words(machine, &words[i], 1U) == DB_OK);
            for (unsigned again = 0U; again < 2U; ++again) {
                CHECK(save_machine(machine) == 0);
                CHECK(db_run(machine, 1U, &result) == DB_OK);
                CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
                CHECK(result.pc == UINT32_C(0x8C010000) && result.opcode == words[i]);
                CHECK(machine_unchanged(machine) == 1);
            }
            db_destroy(machine);
        }
    (void)puts("CONTROL new-forms-old-profiles refused");
    return 0;
}

/* Manual oracle: Renesas SH-4 Software Manual, §7.1 MOV.B @(disp,Rm),R0, p.150,
 * https://www.renesas.com/en/document/mas/sh-4-software-manual?language=en#page=173 — add the unscaled byte
 * displacement to Rm, then sign extend into R0. The high-bit byte sits at the final byte of the mapped 0x8C RAM
 * view; the next address is rejected. */
static int group_b1_tracer(void) {
    static const uint16_t valid_guest[] = {UINT16_C(0x8433), UINT16_C(0x0009)};
    static const uint16_t neighbor_guest[] = {UINT16_C(0x8431), UINT16_C(0x0009)};
    static const char *const older[] = {"dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"};
    const uint16_t word = UINT16_C(0x8433);
    for (size_t p = 0U; p < ARRAY_COUNT(older); ++p) {
        db_machine *machine = NULL;
        db_run_result result;
        CHECK(db_create(older[p], &machine) == DB_OK);
        CHECK(load_words(machine, &word, 1U) == DB_OK);
        for (unsigned again = 0U; again < 2U; ++again) {
            CHECK(save_machine(machine) == 0);
            CHECK(db_run(machine, 1U, &result) == DB_OK);
            CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U);
            CHECK(result.pc == UINT32_C(0x8C010000) && result.opcode == word);
            CHECK(machine_unchanged(machine) == 1);
        }
        db_destroy(machine);
    }
    (void)puts("CONTROL breadth-b1-tracer-old-profiles refused");

    db_machine *machine = NULL;
    db_run_result result;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, valid_guest, ARRAY_COUNT(valid_guest)) == DB_OK);
    machine->state.gpr[0] = UINT32_C(0x12345678);
    machine->state.gpr[3] = UINT32_C(0x8CFFFFFC);
    machine->scene_ram[RAM_BYTES - 1U] = UINT8_C(0x85);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) report_stop(&result);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == 1U);
    CHECK(result.pc == UINT32_C(0x8C010002) && machine->state.gpr[0] == UINT32_C(0xFFFFFF85));
    CHECK(machine->state.gpr[3] == UINT32_C(0x8CFFFFFC));
    CHECK(machine->scene_ram[RAM_BYTES - 1U] == UINT8_C(0x85));
    db_destroy(machine);

    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, neighbor_guest, ARRAY_COUNT(neighbor_guest)) == DB_OK);
    machine->state.gpr[0] = UINT32_C(0x12345678);
    machine->state.gpr[3] = UINT32_C(0x8CFFFFFF);
    CHECK(save_machine(machine) == 0);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_LOAD_FAULT && result.retired == 0U && result.cumulative_retired == 0U);
    CHECK(result.pc == UINT32_C(0x8C010000) && result.opcode == UINT16_C(0x8431));
    CHECK(result.fault_address == UINT32_C(0x8D000000) && machine_unchanged(machine) == 1);
    CHECK(machine->state.gpr[0] == UINT32_C(0x12345678));
    db_destroy(machine);
    (void)puts("CONTROL breadth-b1-tracer-ram-boundary held");
    return 0;
}

static size_t b1_ram_offset(uint32_t address) {
    return (size_t)(address - UINT32_C(0x8c000000));
}

static void b1_ram_write(db_machine *machine, uint32_t address, unsigned width, uint32_t value) {
    const size_t offset = b1_ram_offset(address);
    for (unsigned i = 0U; i < width; ++i)
        machine->scene_ram[offset + i] = (uint8_t)(value >> (8U * i));
}

static uint32_t b1_ram_read(const db_machine *machine, uint32_t address, unsigned width) {
    const size_t offset = b1_ram_offset(address);
    uint32_t value = 0U;
    for (unsigned i = 0U; i < width; ++i)
        value |= (uint32_t)machine->scene_ram[offset + i] << (8U * i);
    return value;
}

static int b1_guest(db_machine *machine, uint16_t opcode, uint16_t slot) {
    const uint16_t words[] = {opcode, slot, UINT16_C(0x0009), UINT16_C(0x0009)};
    CHECK(load_words(machine, words, ARRAY_COUNT(words)) == DB_OK);
    return 0;
}

static int b1_step(db_machine *machine, db_run_result *result, uint32_t pc, uint64_t retired) {
    CHECK(db_run(machine, 1U, result) == DB_OK);
    if (result->stop != DB_STOP_BUDGET) report_stop(result);
    CHECK(result->stop == DB_STOP_BUDGET && result->retired == 1U &&
          result->cumulative_retired == retired && result->pc == pc && machine->state.pc == pc);
    return 0;
}

typedef struct b2_case {
    uint16_t opcode;
    unsigned n;
    unsigned m;
    uint32_t rn;
    uint32_t rm;
    uint32_t initial_t;
    uint32_t expected_t;
    uint32_t expected_n;
    int writes_n;
} b2_case;

/* Manual-derived B2 cases are declared in 17-ORACLES.md before the Core implementation. */
static int b2_program_case(const b2_case *test) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot snapshot;
    uint32_t before[16];
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, &test->opcode, 1U) == DB_OK);
    for (unsigned i = 0U; i < ARRAY_COUNT(before); ++i) {
        before[i] = UINT32_C(0x10203040) + (uint32_t)i * UINT32_C(0x01010101);
        machine->state.gpr[i] = before[i];
    }
    if (test->n < ARRAY_COUNT(before)) {
        machine->state.gpr[test->n] = test->rn;
        before[test->n] = test->rn;
    }
    if (test->m < ARRAY_COUNT(before)) {
        machine->state.gpr[test->m] = test->rm;
        before[test->m] = test->rm;
    }
    machine->state.t = test->initial_t;
    machine->sr = UINT32_C(0x400003f0); /* IMASK plus Q and M; instruction must preserve all SR storage. */
    machine->pr = UINT32_C(0x89abcdef);

    CHECK(db_run(machine, 1U, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) report_stop(&result);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == 1U);
    CHECK(result.pc == UINT32_C(0x8C010002) && machine->state.pc == UINT32_C(0x8C010002));
    CHECK(machine->state.retired == 1U && machine->state.pending_branch == 0U);
    CHECK(machine->state.t == test->expected_t && machine->sr == UINT32_C(0x400003f0));
    CHECK((machine->sr & (UINT32_C(0x100) | UINT32_C(0x200))) == (UINT32_C(0x100) | UINT32_C(0x200)));
    CHECK(machine->pr == UINT32_C(0x89abcdef));
    CHECK(db_inspect(machine, &snapshot) == DB_OK && snapshot.pc == UINT32_C(0x8C010002));
    for (unsigned i = 0U; i < ARRAY_COUNT(before); ++i) {
        const uint32_t expected = test->writes_n && i == test->n ? test->expected_n : before[i];
        CHECK(snapshot.gpr[i] == expected);
    }
    db_destroy(machine);
    return 0;
}

static int group_breadth_b2(void) {
    static const b2_case cases[] = {
        /* CMP/EQ Rm,Rn: equality and inequality. */
        {UINT16_C(0x3120), 1U, 2U, UINT32_C(0x80000000), UINT32_C(0x80000000), 0U, 1U, 0U, 0},
        {UINT16_C(0x3120), 1U, 2U, UINT32_C(0x7fffffff), UINT32_C(0x80000000), 1U, 0U, 0U, 0},
        /* CMP/EQ #imm,R0: #0x80 is sign-extended to 0xffffff80. */
        {UINT16_C(0x8880), 0U, 16U, UINT32_C(0xffffff80), 0U, 0U, 1U, 0U, 0},
        {UINT16_C(0x8880), 0U, 16U, UINT32_C(0x00000080), 0U, 1U, 0U, 0U, 0},
        /* CMP/HS: unsigned greater-or-equal and equality boundaries. */
        {UINT16_C(0x3122), 1U, 2U, UINT32_C(0x80000000), UINT32_C(0x7fffffff), 0U, 1U, 0U, 0},
        {UINT16_C(0x3122), 1U, 2U, UINT32_C(0x7fffffff), UINT32_C(0x80000000), 1U, 0U, 0U, 0},
        {UINT16_C(0x3122), 1U, 2U, UINT32_C(0x12345678), UINT32_C(0x12345678), 0U, 1U, 0U, 0},
        /* CMP/GE: signed greater-or-equal. */
        {UINT16_C(0x3123), 1U, 2U, UINT32_C(0x7fffffff), UINT32_C(0x80000000), 0U, 1U, 0U, 0},
        {UINT16_C(0x3123), 1U, 2U, UINT32_C(0x80000000), UINT32_C(0x7fffffff), 1U, 0U, 0U, 0},
        {UINT16_C(0x3123), 1U, 2U, UINT32_C(0x12345678), UINT32_C(0x12345678), 0U, 1U, 0U, 0},
        /* CMP/HI: unsigned strictly greater. */
        {UINT16_C(0x3126), 1U, 2U, UINT32_C(0x80000000), UINT32_C(0x7fffffff), 0U, 1U, 0U, 0},
        {UINT16_C(0x3126), 1U, 2U, UINT32_C(0x12345678), UINT32_C(0x12345678), 1U, 0U, 0U, 0},
        /* CMP/GT: signed strictly greater. */
        {UINT16_C(0x3127), 1U, 2U, UINT32_C(0x7fffffff), UINT32_C(0x80000000), 0U, 1U, 0U, 0},
        {UINT16_C(0x3127), 1U, 2U, UINT32_C(0x80000000), UINT32_C(0x7fffffff), 1U, 0U, 0U, 0},
        {UINT16_C(0x3127), 1U, 2U, UINT32_C(0x12345678), UINT32_C(0x12345678), 0U, 0U, 0U, 0},
        /* CMP/PL is > 0; CMP/PZ is >= 0. */
        {UINT16_C(0x4115), 1U, 16U, 1U, 0U, 0U, 1U, 0U, 0},
        {UINT16_C(0x4115), 1U, 16U, 0U, 0U, 1U, 0U, 0U, 0},
        {UINT16_C(0x4115), 1U, 16U, UINT32_C(0xffffffff), 0U, 0U, 0U, 0U, 0},
        /* CMP/STR: any equal byte lane sets T. */
        {UINT16_C(0x212c), 1U, 2U, UINT32_C(0x10203040), UINT32_C(0xff203040), 0U, 1U, 0U, 0},
        {UINT16_C(0x212c), 1U, 2U, UINT32_C(0x10203040), UINT32_C(0x10ff3040), 1U, 1U, 0U, 0},
        {UINT16_C(0x212c), 1U, 2U, UINT32_C(0x10203040), UINT32_C(0x1020ff40), 0U, 1U, 0U, 0},
        {UINT16_C(0x212c), 1U, 2U, UINT32_C(0x10203040), UINT32_C(0x102030ff), 1U, 1U, 0U, 0},
        {UINT16_C(0x212c), 1U, 2U, UINT32_C(0x10203040), UINT32_C(0x50607080), 1U, 0U, 0U, 0},
        {UINT16_C(0x4111), 1U, 16U, 1U, 0U, 0U, 1U, 0U, 0},
        {UINT16_C(0x4111), 1U, 16U, 0U, 0U, 1U, 1U, 0U, 0},
        {UINT16_C(0x4111), 1U, 16U, UINT32_C(0xffffffff), 0U, 0U, 0U, 0U, 0},
        {UINT16_C(0x4111), 1U, 16U, UINT32_C(0x80000000), 0U, 1U, 0U, 0U, 0},
        /* MOVT copies T to Rn and preserves T and SR. */
        {UINT16_C(0x0129), 1U, 16U, UINT32_C(0x12345678), 0U, 0U, 0U, 0U, 1},
        {UINT16_C(0x0129), 1U, 16U, UINT32_C(0x12345678), 0U, 1U, 1U, 1U, 1},
        /* CLRT and SETT accept either incoming T state and preserve other SR bits. */
        {UINT16_C(0x0008), 16U, 16U, 0U, 0U, 0U, 0U, 0U, 0},
        {UINT16_C(0x0008), 16U, 16U, 0U, 0U, 1U, 0U, 0U, 0},
        {UINT16_C(0x0018), 16U, 16U, 0U, 0U, 0U, 1U, 0U, 0},
        {UINT16_C(0x0018), 16U, 16U, 0U, 0U, 1U, 1U, 0U, 0},
    };
    static const uint16_t forms[] = {
        UINT16_C(0x3120), UINT16_C(0x8880), UINT16_C(0x3122), UINT16_C(0x3123),
        UINT16_C(0x3126), UINT16_C(0x3127), UINT16_C(0x4115), UINT16_C(0x212c),
        UINT16_C(0x4111), UINT16_C(0x0129), UINT16_C(0x0008), UINT16_C(0x0018)
    };
    static const char *const older[] = {
        "dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"
    };
    for (size_t p = 0U; p < ARRAY_COUNT(older); ++p) {
        db_machine *machine = NULL;
        CHECK(db_create(older[p], &machine) == DB_OK && machine != NULL);
        for (size_t i = 0U; i < ARRAY_COUNT(forms); ++i) {
            CHECK(load_words(machine, &forms[i], 1U) == DB_OK);
            CHECK(save_machine(machine) == 0);
            db_run_result refused;
            CHECK(db_run(machine, 1U, &refused) == DB_OK);
            CHECK(refused.stop == DB_STOP_UNSUPPORTED_OPCODE && refused.retired == 0U &&
                  refused.cumulative_retired == 0U && refused.pc == UINT32_C(0x8C010000) &&
                  refused.opcode == forms[i] && machine_unchanged(machine) == 1);
        }
        db_destroy(machine);
    }
    (void)puts("CONTROL breadth-b2-old-profiles refused");
    for (size_t i = 0U; i < ARRAY_COUNT(cases); ++i) CHECK(b2_program_case(&cases[i]) == 0);
    (void)printf("CONTROL breadth-b2 cases=%lu passed\n", (unsigned long)ARRAY_COUNT(cases));
    return 0;
}

typedef struct b3_case {
    uint16_t opcode;
    unsigned n;
    unsigned m;
    uint32_t rn;
    uint32_t rm;
    uint32_t initial_t;
    uint32_t expected_t;
    uint32_t expected_n;
} b3_case;

/* The prewritten manual expectations live in 17-ORACLES.md. */
static int b3_program_case(const b3_case *test) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot snapshot;
    uint32_t before[16];
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, &test->opcode, 1U) == DB_OK);
    for (unsigned i = 0U; i < ARRAY_COUNT(before); ++i) {
        before[i] = UINT32_C(0x10203040) + (uint32_t)i * UINT32_C(0x01010101);
        machine->state.gpr[i] = before[i];
    }
    if (test->n < ARRAY_COUNT(before)) machine->state.gpr[test->n] = test->rn;
    if (test->m < ARRAY_COUNT(before)) machine->state.gpr[test->m] = test->rm;
    (void)memcpy(before, machine->state.gpr, sizeof(before));
    machine->state.t = test->initial_t;
    machine->sr = UINT32_C(0x400003f0); /* IMASK plus Q and M; non-T SR storage is invariant here. */
    machine->pr = UINT32_C(0x89abcdef);
    CHECK(save_machine(machine) == 0);

    CHECK(db_run(machine, 1U, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) report_stop(&result);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == 1U);
    CHECK(result.pc == UINT32_C(0x8C010002) && machine->state.pc == UINT32_C(0x8C010002));
    CHECK(machine->state.retired == 1U && machine->state.pending_branch == 0U);
    CHECK(machine->state.t == test->expected_t && machine->sr == UINT32_C(0x400003f0));
    CHECK((machine->sr & (UINT32_C(0x100) | UINT32_C(0x200))) ==
          (UINT32_C(0x100) | UINT32_C(0x200)));
    CHECK(machine->pr == UINT32_C(0x89abcdef));
    CHECK(db_inspect(machine, &snapshot) == DB_OK && snapshot.pc == UINT32_C(0x8C010002) &&
          snapshot.retired == 1U && snapshot.t == test->expected_t);
    for (unsigned i = 0U; i < ARRAY_COUNT(before); ++i) {
        const uint32_t expected = i == test->n ? test->expected_n : before[i];
        CHECK(snapshot.gpr[i] == expected);
    }
    CHECK(machine->scene_ram == NULL || memcmp(saved_ram, machine->scene_ram, RAM_BYTES) == 0);
    db_destroy(machine);
    return 0;
}

/* Expectations were written and committed before the Core change from Renesas SH-4 Software Manual Rev. 6.00:
 * §9.2 ADDC p.209, §9.3 ADDV p.210, §9.4 AND p.212, §9.23 EXTS p.249, §9.66 NEG p.351, §9.67 NEGC p.352,
 * §9.69 NOT p.354, §9.73 OR p.358, §9.95 SUB p.394, §9.96 SUBC p.395, §9.97 SUBV p.396, §9.98 SWAP p.398,
 * §9.102 XOR p.406, §9.103 XTRCT p.408; §7.2 p.147 defines zero-extension of the logical immediates.
 * https://www.renesas.com/en/document/mas/sh-4-software-manual?language=en */
static int group_breadth_b3(void) {
    static const b3_case cases[] = {
        /* SUB: modulo subtraction, including a self-register operand; T is preserved. */
        {UINT16_C(0x3128), 1U, 2U, 5U, 3U, 0U, 0U, 2U},
        {UINT16_C(0x3118), 1U, 1U, UINT32_C(0x12345678), UINT32_C(0x12345678), 1U, 1U, 0U},
        /* SUBC: T is the incoming borrow and the outgoing unsigned borrow. */
        {UINT16_C(0x312a), 1U, 2U, 3U, 3U, 0U, 0U, 0U},
        {UINT16_C(0x312a), 1U, 2U, 3U, 3U, 1U, 1U, UINT32_MAX},
        {UINT16_C(0x312a), 1U, 2U, 3U, 2U, 1U, 0U, 0U},
        {UINT16_C(0x312a), 1U, 2U, 0U, UINT32_MAX, 0U, 1U, 1U},
        /* SUBV: both signed overflow directions and an ordinary result. */
        {UINT16_C(0x312b), 1U, 2U, UINT32_C(0x7fffffff), UINT32_MAX, 0U, 1U, UINT32_C(0x80000000)},
        {UINT16_C(0x312b), 1U, 2U, UINT32_C(0x80000000), 1U, 1U, 1U, UINT32_C(0x7fffffff)},
        {UINT16_C(0x312b), 1U, 2U, 7U, 5U, 1U, 0U, 2U},
        /* ADDC: carry boundary for both T inputs and self-register use. */
        {UINT16_C(0x312e), 1U, 2U, UINT32_MAX, 0U, 0U, 0U, UINT32_MAX},
        {UINT16_C(0x312e), 1U, 2U, UINT32_MAX, 0U, 1U, 1U, 0U},
        {UINT16_C(0x312e), 1U, 2U, 0U, 0U, 1U, 0U, 1U},
        {UINT16_C(0x311e), 1U, 1U, UINT32_C(0x7fffffff), UINT32_C(0x7fffffff), 1U, 0U, UINT32_MAX},
        /* ADDV: signed overflow edges, no overflow, and self-register operands. */
        {UINT16_C(0x312f), 1U, 2U, UINT32_C(0x7fffffff), 1U, 0U, 1U, UINT32_C(0x80000000)},
        {UINT16_C(0x312f), 1U, 2U, UINT32_C(0x80000000), UINT32_MAX, 1U, 1U, UINT32_C(0x7fffffff)},
        {UINT16_C(0x312f), 1U, 2U, 1U, 2U, 1U, 0U, 3U},
        {UINT16_C(0x311f), 1U, 1U, UINT32_C(0x40000000), UINT32_C(0x40000000), 0U, 1U, UINT32_C(0x80000000)},
        /* NEG leaves T unchanged; NEGC returns the borrow for 0 - Rm - T. */
        {UINT16_C(0x612b), 1U, 2U, 0U, UINT32_C(0x80000000), 1U, 1U, UINT32_C(0x80000000)},
        {UINT16_C(0x611b), 1U, 1U, UINT32_MAX, UINT32_MAX, 0U, 0U, 1U},
        {UINT16_C(0x612a), 1U, 2U, 0U, 0U, 0U, 0U, 0U},
        {UINT16_C(0x612a), 1U, 2U, 0U, 0U, 1U, 1U, UINT32_MAX},
        {UINT16_C(0x612a), 1U, 2U, 0U, 1U, 0U, 1U, UINT32_MAX},
        {UINT16_C(0x612a), 1U, 2U, 0U, UINT32_MAX, 1U, 1U, 0U},
        /* NOT, AND and XOR are register-local; XOR also clears a self-XOR operand. */
        {UINT16_C(0x6127), 1U, 2U, 0U, UINT32_C(0x12345678), 1U, 1U, UINT32_C(0xedcba987)},
        {UINT16_C(0x2129), 1U, 2U, UINT32_C(0xf0f0f0f0), UINT32_C(0x0ff00ff0), 0U, 0U,
         UINT32_C(0x00f000f0)},
        {UINT16_C(0x212a), 1U, 2U, UINT32_C(0xaaaaaaaa), UINT32_C(0xffff0000), 1U, 1U,
         UINT32_C(0x5555aaaa)},
        {UINT16_C(0x211a), 1U, 1U, UINT32_C(0x12345678), UINT32_C(0x12345678), 0U, 0U, 0U},
        /* Immediate operations use only the zero-extended low byte. */
        {UINT16_C(0xcb80), 0U, 16U, UINT32_C(0x12345600), 0U, 1U, 1U, UINT32_C(0x12345680)},
        {UINT16_C(0xca80), 0U, 16U, UINT32_C(0x12345600), 0U, 0U, 0U, UINT32_C(0x12345680)},
        /* Extract middle linked-register bits, swap bytes/halfwords and sign-extend boundaries. */
        {UINT16_C(0x212d), 1U, 2U, UINT32_C(0xaabbccdd), UINT32_C(0x11223344), 1U, 1U,
         UINT32_C(0x3344aabb)},
        {UINT16_C(0x6128), 1U, 2U, 0U, UINT32_C(0x11223344), 0U, 0U, UINT32_C(0x11224433)},
        {UINT16_C(0x6129), 1U, 2U, 0U, UINT32_C(0x11223344), 1U, 1U, UINT32_C(0x33441122)},
        {UINT16_C(0x612e), 1U, 2U, 0U, UINT32_C(0x1234567f), 0U, 0U, UINT32_C(0x0000007f)},
        {UINT16_C(0x612e), 1U, 2U, 0U, UINT32_C(0x12345680), 1U, 1U, UINT32_C(0xffffff80)},
        {UINT16_C(0x612f), 1U, 2U, 0U, UINT32_C(0x12347fff), 0U, 0U, UINT32_C(0x00007fff)},
        {UINT16_C(0x612f), 1U, 2U, 0U, UINT32_C(0x12348001), 1U, 1U, UINT32_C(0xffff8001)},
    };
    static const uint16_t forms[] = {
        UINT16_C(0x3128), UINT16_C(0x312a), UINT16_C(0x312b), UINT16_C(0x312e), UINT16_C(0x312f),
        UINT16_C(0x612b), UINT16_C(0x612a), UINT16_C(0x6127), UINT16_C(0x2129), UINT16_C(0x212a),
        UINT16_C(0xcb55), UINT16_C(0xca55), UINT16_C(0x212d), UINT16_C(0x6128), UINT16_C(0x6129),
        UINT16_C(0x612e), UINT16_C(0x612f)
    };
    static const char *const older[] = {
        "dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"
    };
    for (size_t p = 0U; p < ARRAY_COUNT(older); ++p) {
        db_machine *machine = NULL;
        CHECK(db_create(older[p], &machine) == DB_OK && machine != NULL);
        for (size_t i = 0U; i < ARRAY_COUNT(forms); ++i) {
            CHECK(load_words(machine, &forms[i], 1U) == DB_OK);
            CHECK(save_machine(machine) == 0);
            db_run_result refused;
            CHECK(db_run(machine, 1U, &refused) == DB_OK);
            CHECK(refused.stop == DB_STOP_UNSUPPORTED_OPCODE && refused.retired == 0U &&
                  refused.cumulative_retired == 0U && refused.pc == UINT32_C(0x8C010000) &&
                  refused.opcode == forms[i] && machine_unchanged(machine) == 1);
        }
        db_destroy(machine);
    }
    (void)puts("CONTROL breadth-b3-old-profiles refused");
    for (size_t i = 0U; i < ARRAY_COUNT(cases); ++i) CHECK(b3_program_case(&cases[i]) == 0);
    (void)printf("CONTROL breadth-b3 cases=%lu passed\n", (unsigned long)ARRAY_COUNT(cases));
    return 0;
}

typedef struct b4_case {
    uint16_t opcode;
    unsigned n;
    unsigned m;
    uint32_t rn;
    uint32_t rm;
    uint32_t initial_t;
    uint32_t expected_t;
    uint32_t expected_n;
} b4_case;

/* The prewritten manual expectations live in 17-ORACLES.md. */
static int b4_program_case(const b4_case *test) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot snapshot;
    uint32_t before[16];
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, &test->opcode, 1U) == DB_OK);
    for (unsigned i = 0U; i < ARRAY_COUNT(before); ++i) {
        before[i] = UINT32_C(0x10203040) + (uint32_t)i * UINT32_C(0x01010101);
        machine->state.gpr[i] = before[i];
    }
    machine->state.gpr[test->n] = test->rn;
    if (test->m < ARRAY_COUNT(before)) machine->state.gpr[test->m] = test->rm;
    (void)memcpy(before, machine->state.gpr, sizeof(before));
    machine->state.t = test->initial_t;
    machine->sr = UINT32_C(0x400003f0); /* IMASK plus Q and M; non-T SR storage is invariant here. */
    machine->pr = UINT32_C(0x89abcdef);
    CHECK(save_machine(machine) == 0);

    CHECK(db_run(machine, 1U, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) report_stop(&result);
    CHECK(result.opcode == test->opcode);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == 1U);
    CHECK(result.pc == UINT32_C(0x8C010002) && machine->state.pc == UINT32_C(0x8C010002));
    CHECK(machine->state.retired == 1U && machine->state.pending_branch == 0U);
    CHECK(machine->state.t == test->expected_t && machine->sr == UINT32_C(0x400003f0));
    CHECK((machine->sr & (UINT32_C(0x100) | UINT32_C(0x200))) ==
          (UINT32_C(0x100) | UINT32_C(0x200)));
    CHECK(machine->pr == UINT32_C(0x89abcdef));
    CHECK(db_inspect(machine, &snapshot) == DB_OK && snapshot.pc == UINT32_C(0x8C010002) &&
          snapshot.retired == 1U && snapshot.t == test->expected_t);
    for (unsigned i = 0U; i < ARRAY_COUNT(before); ++i) {
        const uint32_t expected = i == test->n ? test->expected_n : before[i];
        if (snapshot.gpr[i] != expected) {
            (void)fprintf(stderr, "B4 opcode=0x%04X R%u expected=0x%08X got=0x%08X\n",
                          (unsigned)test->opcode, i, (unsigned)expected, (unsigned)snapshot.gpr[i]);
            return 1;
        }
    }
    CHECK(machine->scene_ram == NULL || memcmp(saved_ram, machine->scene_ram, RAM_BYTES) == 0);
    db_destroy(machine);
    return 0;
}

/* Expectations were written and committed before the Core change from the Renesas SH-4 Software Manual Rev. 6.00:
 * §9.76 ROTCR p.362, §9.77 ROTL p.363, §9.78 ROTR p.364, §9.83 SHAD pp.371–372, §9.84 SHAL p.373,
 * §9.85 SHAR p.374, §9.87 SHLL p.377, §9.88 SHLLn pp.378–379 and §9.90 SHLRn pp.381–382.
 * https://www.renesas.com/en/document/mas/sh-4-software-manual?language=en */
static int group_breadth_b4(void) {
    static const b4_case cases[] = {
        /* SHLL and SHAL shift one bit and copy the old MSB to T. */
        {UINT16_C(0x4100), 1U, 16U, UINT32_C(0x80000001), 0U, 0U, 1U, 2U},
        {UINT16_C(0x4100), 1U, 16U, UINT32_C(0x7fffffff), 0U, 1U, 0U, UINT32_C(0xfffffffe)},
        {UINT16_C(0x4120), 1U, 16U, UINT32_C(0x80000001), 0U, 0U, 1U, 2U},
        {UINT16_C(0x4120), 1U, 16U, UINT32_C(0x7fffffff), 0U, 1U, 0U, UINT32_C(0xfffffffe)},
        /* Fixed multi-bit shifts discard shifted-out bits and preserve T. */
        {UINT16_C(0x4108), 1U, 16U, UINT32_C(0x12345678), 0U, 1U, 1U, UINT32_C(0x48d159e0)},
        {UINT16_C(0x4118), 1U, 16U, UINT32_C(0x12345678), 0U, 0U, 0U, UINT32_C(0x34567800)},
        {UINT16_C(0x4109), 1U, 16U, UINT32_C(0x92345678), 0U, 1U, 1U, UINT32_C(0x248d159e)},
        {UINT16_C(0x4119), 1U, 16U, UINT32_C(0x92345678), 0U, 0U, 0U, UINT32_C(0x00923456)},
        {UINT16_C(0x4129), 1U, 16U, UINT32_C(0x92345678), 0U, 1U, 1U, UINT32_C(0x00009234)},
        /* SHAR sign-fills from the old MSB and copies the old LSB to T. */
        {UINT16_C(0x4121), 1U, 16U, UINT32_C(0x80000003), 0U, 0U, 1U, UINT32_C(0xc0000001)},
        {UINT16_C(0x4121), 1U, 16U, UINT32_C(0x7ffffffe), 0U, 1U, 0U, UINT32_C(0x3fffffff)},
        /* SHAD covers zero, maximum positive, negative counts and the special negative 32-bit shift. */
        {UINT16_C(0x412c), 1U, 2U, UINT32_C(0x80000001), 0U, 0U, 0U, UINT32_C(0x80000001)},
        {UINT16_C(0x412c), 1U, 2U, UINT32_C(0xe0000001), 3U, 1U, 1U, 8U},
        {UINT16_C(0x412c), 1U, 2U, UINT32_C(0x80000001), 31U, 0U, 0U, UINT32_C(0x80000000)},
        {UINT16_C(0x412c), 1U, 2U, UINT32_C(0x80000003), UINT32_MAX, 1U, 1U, UINT32_C(0xc0000001)},
        {UINT16_C(0x412c), 1U, 2U, UINT32_C(0x80000001), UINT32_C(0xffffffe1), 0U, 0U, UINT32_MAX},
        {UINT16_C(0x412c), 1U, 2U, 1U, UINT32_C(0xffffffe0), 1U, 1U, 0U},
        {UINT16_C(0x412c), 1U, 2U, UINT32_C(0x80000001), UINT32_C(0xffffffe0), 0U, 0U, UINT32_MAX},
        {UINT16_C(0x411c), 1U, 1U, UINT32_C(0xffffffe1), UINT32_C(0xffffffe1), 1U, 1U, UINT32_MAX},
        /* ROTL and ROTR wrap their outgoing end bit and report it in T. */
        {UINT16_C(0x4104), 1U, 16U, UINT32_C(0x80000001), 0U, 0U, 1U, 3U},
        {UINT16_C(0x4105), 1U, 16U, 3U, 0U, 0U, 1U, UINT32_C(0x80000001)},
        /* ROTCR inserts the incoming T at bit 31 before reporting the old LSB. */
        {UINT16_C(0x4125), 1U, 16U, 2U, 0U, 0U, 0U, 1U},
        {UINT16_C(0x4125), 1U, 16U, 2U, 0U, 1U, 0U, UINT32_C(0x80000001)},
        {UINT16_C(0x4125), 1U, 16U, 1U, 0U, 1U, 1U, UINT32_C(0x80000000)},
    };
    static const uint16_t forms[] = {
        UINT16_C(0x4100), UINT16_C(0x4108), UINT16_C(0x4118), UINT16_C(0x4109), UINT16_C(0x4119),
        UINT16_C(0x4129), UINT16_C(0x4120), UINT16_C(0x4121), UINT16_C(0x412c), UINT16_C(0x4104),
        UINT16_C(0x4105), UINT16_C(0x4125)
    };
    static const char *const older[] = {
        "dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"
    };
    for (size_t p = 0U; p < ARRAY_COUNT(older); ++p) {
        db_machine *machine = NULL;
        CHECK(db_create(older[p], &machine) == DB_OK && machine != NULL);
        for (size_t i = 0U; i < ARRAY_COUNT(forms); ++i) {
            CHECK(load_words(machine, &forms[i], 1U) == DB_OK);
            CHECK(save_machine(machine) == 0);
            db_run_result refused;
            CHECK(db_run(machine, 1U, &refused) == DB_OK);
            CHECK(refused.stop == DB_STOP_UNSUPPORTED_OPCODE && refused.retired == 0U &&
                  refused.cumulative_retired == 0U && refused.pc == UINT32_C(0x8C010000) &&
                  refused.opcode == forms[i] && machine_unchanged(machine) == 1);
        }
        db_destroy(machine);
    }
    (void)puts("CONTROL breadth-b4-old-profiles refused");
    for (size_t i = 0U; i < ARRAY_COUNT(cases); ++i) CHECK(b4_program_case(&cases[i]) == 0);
    (void)printf("CONTROL breadth-b4 cases=%lu passed\n", (unsigned long)ARRAY_COUNT(cases));
    return 0;
}

typedef struct b5_case {
    uint16_t opcode;
    uint16_t seed_opcode;
    unsigned n;
    unsigned m;
    uint32_t rn;
    uint32_t rm;
    uint32_t expected_mach;
    uint32_t expected_macl;
    unsigned target_reg;
    uint32_t target_value;
} b5_case;

#define B5_DMULU(n, m) ((uint16_t)(UINT16_C(0x3005) | ((uint16_t)(n) << 8U) | ((uint16_t)(m) << 4U)))
#define B5_NO_TARGET 16U

/* These cases follow the committed manual expectations in 17-ORACLES.md. MAC values are observed by
 * subsequent guest STS instructions, so the test checks the same instruction path as guest code. */
static int b5_program_case(const b5_case *test) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot snapshot;
    uint16_t words[4];
    size_t count = 0U;
    if (test->seed_opcode != 0U) words[count++] = test->seed_opcode;
    words[count++] = test->opcode;
    words[count++] = UINT16_C(0x081a); /* STS MACH,R8 */
    words[count++] = UINT16_C(0x090a); /* STS MACL,R9 */
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, words, count) == DB_OK);
    uint32_t before[16];
    for (unsigned i = 0U; i < ARRAY_COUNT(before); ++i) {
        before[i] = UINT32_C(0x10203040) + (uint32_t)i * UINT32_C(0x01010101);
        machine->state.gpr[i] = before[i];
    }
    machine->state.gpr[test->n] = test->rn;
    machine->state.gpr[test->m] = test->rm;
    (void)memcpy(before, machine->state.gpr, sizeof(before));
    machine->state.t = 1U;
    machine->sr = UINT32_C(0x400003f0);
    machine->pr = UINT32_C(0x89abcdef);
    CHECK(db_run(machine, (uint32_t)count, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) report_stop(&result);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == count && result.cumulative_retired == count);
    CHECK(result.pc == UINT32_C(0x8C010000) + (uint32_t)(2U * count));
    CHECK(machine->state.pc == result.pc && machine->state.retired == count);
    CHECK(machine->state.pending_branch == 0U && machine->state.branch_target == 0U);
    CHECK(machine->state.t == 1U && machine->sr == UINT32_C(0x400003f0));
    CHECK((machine->sr & (UINT32_C(0x100) | UINT32_C(0x200))) == (UINT32_C(0x100) | UINT32_C(0x200)));
    CHECK(machine->pr == UINT32_C(0x89abcdef));
    CHECK(db_inspect(machine, &snapshot) == DB_OK && snapshot.pc == result.pc && snapshot.t == 1U &&
          snapshot.retired == count);
    for (unsigned i = 0U; i < ARRAY_COUNT(before); ++i) {
        uint32_t expected = before[i];
        if (i == 8U) expected = test->expected_mach;
        if (i == 9U) expected = test->expected_macl;
        if (i == test->target_reg) expected = test->target_value;
        if (snapshot.gpr[i] != expected)
            (void)fprintf(stderr, "B5 opcode=0x%04X R%u expected=0x%08X got=0x%08X\n",
                          (unsigned)test->opcode, i, (unsigned)expected, (unsigned)snapshot.gpr[i]);
        CHECK(snapshot.gpr[i] == expected);
    }
    db_destroy(machine);
    return 0;
}

static int group_breadth_b5(void) {
    static const b5_case cases[] = {
        /* MUL.L writes only the low word after DMULU establishes a nonzero MACH value. */
        {UINT16_C(0x0127), B5_DMULU(1U, 2U), 1U, 2U, UINT32_MAX, 2U, 1U, UINT32_C(0xfffffffe),
         B5_NO_TARGET, 0U},
        /* Signed and unsigned low-word products ignore the upper halves of both source GPRs. */
        {UINT16_C(0x212f), B5_DMULU(1U, 2U), 1U, 2U, UINT32_C(0x12348000), UINT32_C(0xabcdffff),
         UINT32_C(0x0c37b7be), UINT32_C(0x00008000), B5_NO_TARGET, 0U},
        {UINT16_C(0x212e), B5_DMULU(1U, 2U), 1U, 2U, UINT32_C(0x1234ffff), UINT32_C(0xabcdffff),
         UINT32_C(0x0c380da5), UINT32_C(0xfffe0001), B5_NO_TARGET, 0U},
        /* Signed long multiplication covers a negative product and INT32_MIN times -1. */
        {UINT16_C(0x312d), 0U, 1U, 2U, UINT32_C(0xfffffffe), UINT32_C(0x40000001),
         UINT32_MAX, UINT32_C(0x7ffffffe), B5_NO_TARGET, 0U},
        {UINT16_C(0x312d), 0U, 1U, 2U, UINT32_C(0x80000000), UINT32_MAX,
         0U, UINT32_C(0x80000000), B5_NO_TARGET, 0U},
        /* The unsigned maximum and self-register product split into MACH:MACL. */
        {UINT16_C(0x3115), 0U, 1U, 1U, UINT32_MAX, UINT32_MAX,
         UINT32_C(0xfffffffe), 1U, B5_NO_TARGET, 0U},
        /* STS reads each original MAC half into the explicitly selected guest register. */
        {UINT16_C(0x031a), B5_DMULU(1U, 1U), 1U, 1U, UINT32_MAX, UINT32_MAX,
         UINT32_C(0xfffffffe), 1U, 3U, UINT32_C(0xfffffffe)},
        {UINT16_C(0x030a), B5_DMULU(1U, 1U), 1U, 1U, UINT32_MAX, UINT32_MAX,
         UINT32_C(0xfffffffe), 1U, 3U, 1U},
    };
    static const uint16_t forms[] = {
        UINT16_C(0x0127), UINT16_C(0x212f), UINT16_C(0x212e), UINT16_C(0x312d),
        UINT16_C(0x3115), UINT16_C(0x031a), UINT16_C(0x020a)
    };
    static const char *const older[] = {
        "dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"
    };
    for (size_t p = 0U; p < ARRAY_COUNT(older); ++p) {
        db_machine *machine = NULL;
        CHECK(db_create(older[p], &machine) == DB_OK && machine != NULL);
        for (size_t i = 0U; i < ARRAY_COUNT(forms); ++i) {
            CHECK(load_words(machine, &forms[i], 1U) == DB_OK);
            CHECK(save_machine(machine) == 0);
            db_run_result refused;
            CHECK(db_run(machine, 1U, &refused) == DB_OK);
            CHECK(refused.stop == DB_STOP_UNSUPPORTED_OPCODE && refused.retired == 0U &&
                  refused.cumulative_retired == 0U && refused.pc == UINT32_C(0x8C010000) &&
                  refused.opcode == forms[i] && machine_unchanged(machine) == 1);
        }
        db_destroy(machine);
    }
    (void)puts("CONTROL breadth-b5-old-profiles refused");
    for (size_t i = 0U; i < ARRAY_COUNT(cases); ++i) CHECK(b5_program_case(&cases[i]) == 0);
    (void)printf("CONTROL breadth-b5 cases=%lu passed\n", (unsigned long)ARRAY_COUNT(cases));
    (void)puts("CONTROL breadth-b5-manual-oracle forms=2");

    /* db_load and db_reset clear both private MAC words; STS observes the reset without field reads. */
    {
        db_machine *machine = NULL;
        db_run_result result;
        static const uint16_t product_guest[] = {UINT16_C(0x3115), UINT16_C(0x081a), UINT16_C(0x090a)};
        static const uint16_t read_guest[] = {UINT16_C(0x081a), UINT16_C(0x090a)};
        CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, product_guest, ARRAY_COUNT(product_guest)) == DB_OK);
        machine->state.gpr[1] = UINT32_MAX;
        CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
        CHECK(db_reset(machine) == DB_OK);
        machine->state.pc = UINT32_C(0x8C010002);
        CHECK(db_run(machine, 2U, &result) == DB_OK && result.retired == 2U);
        CHECK(machine->state.gpr[8] == 0U && machine->state.gpr[9] == 0U);
        CHECK(load_words(machine, product_guest, ARRAY_COUNT(product_guest)) == DB_OK);
        machine->state.gpr[1] = UINT32_MAX;
        CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
        CHECK(load_words(machine, read_guest, ARRAY_COUNT(read_guest)) == DB_OK);
        CHECK(db_run(machine, 2U, &result) == DB_OK && result.retired == 2U);
        CHECK(machine->state.gpr[8] == 0U && machine->state.gpr[9] == 0U);
        db_destroy(machine);
    }

    /* A second instance starts with zero MAC state and cannot change the first instance's product. */
    {
        db_machine *first = NULL, *second = NULL;
        db_run_result result;
        static const uint16_t first_guest[] = {UINT16_C(0x3115), UINT16_C(0x081a), UINT16_C(0x090a)};
        static const uint16_t second_guest[] = {UINT16_C(0x081a), UINT16_C(0x090a)};
        CHECK(db_create("dreamcast-direct-load-program", &first) == DB_OK && first != NULL);
        CHECK(db_create("dreamcast-direct-load-program", &second) == DB_OK && second != NULL);
        CHECK(load_words(first, first_guest, ARRAY_COUNT(first_guest)) == DB_OK);
        CHECK(load_words(second, second_guest, ARRAY_COUNT(second_guest)) == DB_OK);
        first->state.gpr[1] = UINT32_MAX;
        CHECK(db_run(first, 1U, &result) == DB_OK && result.retired == 1U);
        CHECK(db_run(second, 2U, &result) == DB_OK && result.retired == 2U);
        CHECK(second->state.gpr[8] == 0U && second->state.gpr[9] == 0U);
        CHECK(db_run(first, 2U, &result) == DB_OK && result.retired == 2U);
        CHECK(first->state.gpr[8] == UINT32_C(0xfffffffe) && first->state.gpr[9] == 1U);
        db_destroy(first);
        db_destroy(second);
    }
    return 0;
}

#define B6_DIV0S(n, m) ((uint16_t)(UINT16_C(0x2007) | ((uint16_t)(n) << 8U) | ((uint16_t)(m) << 4U)))

static void b6_seed_gprs(db_machine *machine, uint32_t before[16]) {
    for (unsigned i = 0U; i < 16U; ++i) {
        before[i] = UINT32_C(0x10203040) + (uint32_t)i * UINT32_C(0x01010101);
        machine->state.gpr[i] = before[i];
    }
}

static int b6_gprs_match(const db_machine *machine, const uint32_t before[16], unsigned changed_reg,
                         uint32_t changed_value) {
    for (unsigned i = 0U; i < 16U; ++i) {
        const uint32_t expected = i == changed_reg ? changed_value : before[i];
        if (machine->state.gpr[i] != expected) return 0;
    }
    return 1;
}

/* These expected values follow the prewritten Renesas manual cases in 17-ORACLES.md. */
static int group_breadth_b6(void) {
    db_machine *machine = NULL;
    db_run_result result;
    uint32_t before[16];
    static const char *const older[] = {
        "dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"
    };
    static const uint16_t forms[] = {
        UINT16_C(0x0028), B6_DIV0S(1U, 2U), UINT16_C(0x430a), UINT16_C(0x431a),
        UINT16_C(0x4506), UINT16_C(0x4516), UINT16_C(0x4502), UINT16_C(0x4512)
    };

    /* CLRMAC clears both private halves without changing flags, registers, or retirement semantics. */
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
    CHECK(load_words(machine, &forms[0], 1U) == DB_OK);
    b6_seed_gprs(machine, before);
    machine->mach = UINT32_C(0x89abcdef);
    machine->macl = UINT32_C(0x01234567);
    machine->sr = UINT32_C(0x400003f0);
    machine->state.t = 1U;
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == 1U &&
          result.pc == UINT32_C(0x8C010002));
    CHECK(machine->mach == 0U && machine->macl == 0U && machine->sr == UINT32_C(0x400003f0) &&
          machine->state.t == 1U && b6_gprs_match(machine, before, B5_NO_TARGET, 0U) == 1);
    db_destroy(machine);
    machine = NULL;

    /* DIV0S overwrites Q, M and T from every sign pairing and preserves all other SR bits. */
    for (unsigned q = 0U; q <= 1U; ++q) for (unsigned m = 0U; m <= 1U; ++m) {
        const uint16_t opcode = B6_DIV0S(1U, 2U);
        const uint32_t rn = q != 0U ? UINT32_C(0x80000001) : UINT32_C(0x7fffffff);
        const uint32_t rm = m != 0U ? UINT32_C(0x80000002) : UINT32_C(0x7ffffffe);
        const uint32_t initial_sr = UINT32_C(0x400003f0);
        const uint32_t expected_sr = (initial_sr & ~UINT32_C(0x300)) |
            (q != 0U ? UINT32_C(0x100) : 0U) | (m != 0U ? UINT32_C(0x200) : 0U);
        CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, &opcode, 1U) == DB_OK);
        b6_seed_gprs(machine, before);
        machine->state.gpr[1] = rn;
        machine->state.gpr[2] = rm;
        (void)memcpy(before, machine->state.gpr, sizeof(before));
        machine->sr = initial_sr;
        machine->state.t = 1U;
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == 1U &&
              result.pc == UINT32_C(0x8C010002));
        CHECK(machine->sr == expected_sr && machine->state.t == (q ^ m));
        CHECK(b6_gprs_match(machine, before, B5_NO_TARGET, 0U) == 1);
        db_destroy(machine);
        machine = NULL;
    }

    /* LDS Rm,MACH/MACL and STS MACH/MACL,Rn transfer exactly one 32-bit half. */
    for (unsigned half = 0U; half < 2U; ++half) {
        const uint32_t initial_mach = UINT32_C(0x89abcdef);
        const uint32_t initial_macl = UINT32_C(0x01234567);
        const uint32_t source = UINT32_C(0x80000000) + half;
        const uint16_t lds = half == 0U ? UINT16_C(0x430a) : UINT16_C(0x431a);
        const uint16_t sts = half == 0U ? UINT16_C(0x031a) : UINT16_C(0x030a);
        CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, &lds, 1U) == DB_OK);
        b6_seed_gprs(machine, before);
        machine->mach = initial_mach;
        machine->macl = initial_macl;
        machine->state.gpr[3] = source;
        (void)memcpy(before, machine->state.gpr, sizeof(before));
        machine->sr = UINT32_C(0x400002f0);
        machine->state.t = 1U;
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.pc == UINT32_C(0x8C010002));
        CHECK(machine->mach == (half == 0U ? source : initial_mach) &&
              machine->macl == (half == 1U ? source : initial_macl));
        CHECK(b6_gprs_match(machine, before, B5_NO_TARGET, 0U) == 1 &&
              machine->sr == UINT32_C(0x400002f0) && machine->state.t == 1U);
        db_destroy(machine);

        CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, &sts, 1U) == DB_OK);
        b6_seed_gprs(machine, before);
        machine->mach = initial_mach;
        machine->macl = initial_macl;
        machine->state.gpr[3] = UINT32_C(0xfeedface);
        (void)memcpy(before, machine->state.gpr, sizeof(before));
        machine->sr = UINT32_C(0x400002f0);
        machine->state.t = 1U;
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.pc == UINT32_C(0x8C010002));
        CHECK(b6_gprs_match(machine, before, 3U, half == 0U ? initial_mach : initial_macl) == 1);
        CHECK(machine->mach == initial_mach && machine->macl == initial_macl &&
              machine->sr == UINT32_C(0x400002f0) && machine->state.t == 1U);
        db_destroy(machine);
    }

    /* LDS.L @Rm+ and STS.L MAC,@-Rn use checked longword accesses and commit address updates last. */
    for (unsigned half = 0U; half < 2U; ++half) {
        const uint32_t loaded = half == 0U ? UINT32_C(0x89abcdef) : UINT32_C(0x01234567);
        const uint32_t other = UINT32_C(0x76543210);
        const uint16_t lds_l = half == 0U ? UINT16_C(0x4506) : UINT16_C(0x4516);
        const uint16_t sts_l = half == 0U ? UINT16_C(0x4502) : UINT16_C(0x4512);
        CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, &lds_l, 1U) == DB_OK);
        b6_seed_gprs(machine, before);
        machine->mach = other;
        machine->macl = other;
        machine->state.gpr[5] = UINT32_C(0x8C002200);
        (void)memcpy(before, machine->state.gpr, sizeof(before));
        machine->sr = UINT32_C(0x400002f0);
        machine->state.t = 1U;
        b1_ram_write(machine, UINT32_C(0x8C002200), 4U, loaded);
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        if (result.stop != DB_STOP_BUDGET) report_stop(&result);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.pc == UINT32_C(0x8C010002));
        CHECK(machine->mach == (half == 0U ? loaded : other) && machine->macl == (half == 1U ? loaded : other));
        CHECK(b6_gprs_match(machine, before, 5U, UINT32_C(0x8C002204)) == 1 &&
              machine->sr == UINT32_C(0x400002f0) && machine->state.t == 1U &&
              b1_ram_read(machine, UINT32_C(0x8C002200), 4U) == loaded);
        db_destroy(machine);

        CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, &sts_l, 1U) == DB_OK);
        b6_seed_gprs(machine, before);
        machine->mach = UINT32_C(0x89abcdef);
        machine->macl = UINT32_C(0x01234567);
        machine->state.gpr[5] = UINT32_C(0x8C002304);
        (void)memcpy(before, machine->state.gpr, sizeof(before));
        machine->sr = UINT32_C(0x400002f0);
        machine->state.t = 1U;
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.pc == UINT32_C(0x8C010002));
        CHECK(b6_gprs_match(machine, before, 5U, UINT32_C(0x8C002300)) == 1 &&
              machine->sr == UINT32_C(0x400002f0) && machine->state.t == 1U);
        CHECK(b1_ram_read(machine, UINT32_C(0x8C002300), 4U) == (half == 0U ? UINT32_C(0x89abcdef) : UINT32_C(0x01234567)));
        CHECK(b1_ram_read(machine, UINT32_C(0x8C0022fc), 4U) == 0U &&
              b1_ram_read(machine, UINT32_C(0x8C002304), 4U) == 0U);
        db_destroy(machine);
    }

    /* Failed transfers of both MAC halves stop without changing the selected half, address or RAM. */
    for (unsigned half = 0U; half < 2U; ++half) {
        const uint16_t opcode = forms[4U + half];
        CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, &opcode, 1U) == DB_OK);
        b6_seed_gprs(machine, before);
        machine->mach = UINT32_C(0x89abcdef);
        machine->macl = UINT32_C(0x01234567);
        machine->state.gpr[5] = UINT32_C(0x8C002301);
        machine->sr = UINT32_C(0x400002f0);
        machine->state.t = 1U;
        CHECK(save_machine(machine) == 0);
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_LOAD_FAULT && result.retired == 0U && result.cumulative_retired == 0U &&
              result.pc == UINT32_C(0x8C010000) && result.opcode == opcode &&
              result.fault_address == UINT32_C(0x8C002301) && machine_unchanged(machine) == 1);
        CHECK(machine->mach == UINT32_C(0x89abcdef) && machine->macl == UINT32_C(0x01234567));
        db_destroy(machine);
    }

    for (unsigned half = 0U; half < 2U; ++half) for (unsigned boundary = 0U; boundary < 2U; ++boundary) {
        const uint16_t opcode = forms[6U + half];
        const uint32_t base = boundary == 0U ? UINT32_C(0x8C002d03) : UINT32_C(0x8D000004);
        const uint32_t fault_address = boundary == 0U ? UINT32_C(0x8C002cff) : UINT32_C(0x8D000000);
        CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK && machine != NULL);
        CHECK(load_words(machine, &opcode, 1U) == DB_OK);
        b6_seed_gprs(machine, before);
        machine->mach = UINT32_C(0x89abcdef);
        machine->macl = UINT32_C(0x01234567);
        machine->state.gpr[5] = base;
        machine->sr = UINT32_C(0x400002f0);
        machine->state.t = 1U;
        CHECK(save_machine(machine) == 0);
        CHECK(db_run(machine, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_STORE_FAULT && result.retired == 0U && result.cumulative_retired == 0U &&
              result.pc == UINT32_C(0x8C010000) && result.opcode == opcode &&
              result.fault_address == fault_address && machine_unchanged(machine) == 1);
        CHECK(machine->mach == UINT32_C(0x89abcdef) && machine->macl == UINT32_C(0x01234567));
        db_destroy(machine);
    }
    (void)puts("CONTROL breadth-b6-memory-faults held");

    /* Every newly admitted form is refused by both older profiles before it changes guest state. */
    for (size_t p = 0U; p < ARRAY_COUNT(older); ++p) {
        CHECK(db_create(older[p], &machine) == DB_OK && machine != NULL);
        for (size_t i = 0U; i < ARRAY_COUNT(forms); ++i) {
            CHECK(load_words(machine, &forms[i], 1U) == DB_OK);
            CHECK(save_machine(machine) == 0);
            CHECK(db_run(machine, 1U, &result) == DB_OK);
            CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U &&
                  result.cumulative_retired == 0U && result.pc == UINT32_C(0x8C010000) &&
                  result.opcode == forms[i] && machine_unchanged(machine) == 1);
        }
        db_destroy(machine);
    }
    (void)puts("CONTROL breadth-b6-old-profiles refused");
    (void)puts("CONTROL breadth-b6 cases=8 passed");
    return 0;
}

static int group_breadth_b7(void) {
    db_machine *program = NULL, *other_program = NULL, *scene = NULL, *diagnostic = NULL;
    db_run_result result;
    uint32_t before[16];
    static const uint32_t base = UINT32_C(0x8C002200);
    static const uint32_t expected_values[] = {
        UINT32_C(0x89abcdef), UINT32_C(0x89abcdef), UINT32_C(0x89abcdef), UINT32_C(0x89abcdef),
        UINT32_C(0xffffff80), UINT32_C(0xffff8001), UINT32_C(0x89abcdef),
        UINT32_C(0x12345678), UINT32_C(0x12345678), UINT32_C(0x12345678),
        UINT32_C(0xa5), UINT32_C(0x00), UINT32_C(0xff), UINT32_C(0xff)
    };
    static const uint16_t forms[] = {
        UINT16_C(0x431e), UINT16_C(0x4617), UINT16_C(0x0412), UINT16_C(0x4513),
        UINT16_C(0xc403), UINT16_C(0xc502), UINT16_C(0xc603), UINT16_C(0xc003),
        UINT16_C(0xc102), UINT16_C(0xc203), UINT16_C(0xcc5a), UINT16_C(0xcd5a),
        UINT16_C(0xce5a), UINT16_C(0xcf5a)
    };
    CHECK(db_create("dreamcast-direct-load-program", &program) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-program", &other_program) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-scene", &scene) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-diagnostic", &diagnostic) == DB_OK);
    CHECK(program->gbr == 0U && other_program->gbr == 0U && scene->gbr == 0U && diagnostic->gbr == 0U);
    CHECK(load_words(program, &forms[0], 1U) == DB_OK);
    CHECK(db_run(program, 1U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 1U);
    CHECK(program->gbr == 0U);
    program->gbr = UINT32_C(0x12345678);
    other_program->gbr = UINT32_C(0xfeedface);
    CHECK(db_reset(program) == DB_OK && program->gbr == 0U && other_program->gbr == UINT32_C(0xfeedface));

    for (size_t i = 0U; i < ARRAY_COUNT(forms); ++i) {
        CHECK(program->decode[forms[i]] != 0U);
        CHECK(scene->decode[forms[i]] == 0U && diagnostic->decode[forms[i]] == 0U);

        CHECK(load_words(program, &forms[i], 1U) == DB_OK);
        CHECK(program->gbr == 0U);
        b6_seed_gprs(program, before);
        program->gbr = base;
        program->sr = UINT32_C(0x400002f0);
        program->state.t = 0U;
        unsigned changed_reg = 16U;
        uint32_t changed_value = 0U;
        uint32_t expected_gbr = base;
        if (i == 0U) {
            program->state.gpr[3] = UINT32_C(0x89abcdef);
            changed_reg = 3U;
            changed_value = UINT32_C(0x89abcdef);
            expected_gbr = UINT32_C(0x89abcdef);
        } else if (i == 1U) {
            program->state.gpr[6] = base;
            b1_ram_write(program, base, 4U, UINT32_C(0x89abcdef));
            changed_reg = 6U;
            changed_value = base + 4U;
            expected_gbr = UINT32_C(0x89abcdef);
        } else if (i == 2U) {
            expected_gbr = UINT32_C(0x89abcdef);
            program->gbr = expected_gbr;
            changed_reg = 4U;
            changed_value = expected_gbr;
        } else if (i == 3U) {
            expected_gbr = UINT32_C(0x89abcdef);
            program->gbr = expected_gbr;
            program->state.gpr[5] = base + UINT32_C(0x104);
            changed_reg = 5U;
            changed_value = base + UINT32_C(0x100);
        } else if (i >= 4U && i <= 6U) {
            const unsigned width = i == 4U ? 1U : i == 5U ? 2U : 4U;
            const uint32_t address = base + (i == 4U ? 3U : i == 5U ? 4U : 12U);
            b1_ram_write(program, address, width, expected_values[i]);
            changed_reg = 0U;
            changed_value = expected_values[i];
        } else if (i >= 7U && i <= 9U) {
            const unsigned width = i == 7U ? 1U : i == 8U ? 2U : 4U;
            program->state.gpr[0] = UINT32_C(0x12345678);
            const uint32_t address = base + (i == 7U ? 3U : i == 8U ? 4U : 12U);
            b1_ram_write(program, address - 1U, 1U, UINT32_C(0xa1));
            b1_ram_write(program, address + width, 1U, UINT32_C(0xb2));
            b1_ram_write(program, address, width, 0U);
            changed_reg = 0U;
            changed_value = UINT32_C(0x12345678);
        } else {
            program->state.gpr[0] = 3U;
            b1_ram_write(program, base + 2U, 1U, UINT32_C(0xa1));
            b1_ram_write(program, base + 3U, 1U, UINT32_C(0xa5));
            b1_ram_write(program, base + 4U, 1U, UINT32_C(0xb2));
        }
        (void)memcpy(before, program->state.gpr, sizeof(before));
        CHECK(db_run(program, 1U, &result) == DB_OK);
        if (result.stop != DB_STOP_BUDGET) report_stop(&result);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == 1U &&
              result.pc == UINT32_C(0x8C010002) && program->state.retired == 1U);
        CHECK(program->gbr == expected_gbr && program->sr == UINT32_C(0x400002f0) &&
              program->state.t == (i == 10U ? 1U : 0U));
        for (unsigned reg = 0U; reg < 16U; ++reg)
            CHECK(program->state.gpr[reg] == (reg == changed_reg ? changed_value : before[reg]));
        if (i == 1U) CHECK(b1_ram_read(program, base, 4U) == UINT32_C(0x89abcdef));
        if (i == 3U) {
            CHECK(b1_ram_read(program, base + UINT32_C(0x100), 4U) == UINT32_C(0x89abcdef));
            CHECK(b1_ram_read(program, base + UINT32_C(0xfc), 4U) == 0U &&
                  b1_ram_read(program, base + UINT32_C(0x104), 4U) == 0U);
        }
        if (i >= 7U && i <= 9U) {
            const unsigned width = i == 7U ? 1U : i == 8U ? 2U : 4U;
            const uint32_t address = base + (i == 7U ? 3U : i == 8U ? 4U : 12U);
            CHECK(b1_ram_read(program, address, width) == (expected_values[i] &
                  (width == 1U ? UINT32_C(0xff) : width == 2U ? UINT32_C(0xffff) : UINT32_MAX)));
            CHECK(b1_ram_read(program, address - 1U, 1U) == UINT32_C(0xa1) &&
                  b1_ram_read(program, address + width, 1U) == UINT32_C(0xb2));
        }
        if (i >= 4U && i <= 6U) {
            const unsigned width = i == 4U ? 1U : i == 5U ? 2U : 4U;
            const uint32_t mask = width == 1U ? UINT32_C(0xff) :
                width == 2U ? UINT32_C(0xffff) : UINT32_MAX;
            CHECK(b1_ram_read(program, base + (i == 4U ? 3U : i == 5U ? 4U : 12U), width) ==
                  (expected_values[i] & mask));
        }
        if (i >= 10U) {
            CHECK(b1_ram_read(program, base + 2U, 1U) == UINT32_C(0xa1) &&
                  b1_ram_read(program, base + 3U, 1U) == expected_values[i] &&
                  b1_ram_read(program, base + 4U, 1U) == UINT32_C(0xb2));
        }
    }
    (void)puts("CONTROL breadth-b7-profile-decode verified");

    static const uint32_t bad_address[] = {
        UINT32_C(0x8C002201), UINT32_C(0x8D000000), UINT32_C(0x8D000000),
        UINT32_C(0x8C002200), UINT32_C(0x8C002200), UINT32_C(0x8C002201)
    };
    static const uint32_t bad_fault[] = {
        UINT32_C(0x8C002205), UINT32_C(0x8D00000c), UINT32_C(0x8D000000),
        UINT32_C(0x8D000000), UINT32_C(0x8D000000), UINT32_C(0x8C00220d)
    };
    static const uint16_t bad_opcode[] = {
        UINT16_C(0xc502), UINT16_C(0xc203), UINT16_C(0xcd5a), UINT16_C(0x4617),
        UINT16_C(0x4513), UINT16_C(0xc203)
    };
    static const db_stop bad_stop[] = {
        DB_STOP_LOAD_FAULT, DB_STOP_STORE_FAULT, DB_STOP_LOAD_FAULT, DB_STOP_LOAD_FAULT,
        DB_STOP_STORE_FAULT, DB_STOP_STORE_FAULT
    };
    for (size_t i = 0U; i < ARRAY_COUNT(bad_opcode); ++i) {
        CHECK(load_words(program, &bad_opcode[i], 1U) == DB_OK);
        b6_seed_gprs(program, before);
        program->gbr = bad_address[i];
        program->sr = UINT32_C(0x400002f0);
        program->state.t = 1U;
        if (i == 1U) program->state.gpr[0] = UINT32_C(0x89abcdef);
        if (i == 2U) program->state.gpr[0] = 0U;
        if (i == 3U) program->state.gpr[6] = UINT32_C(0x8D000000);
        if (i == 4U) program->state.gpr[5] = UINT32_C(0x8D000004);
        if (i == 5U) program->state.gpr[0] = UINT32_C(0x12345678);
        (void)memcpy(before, program->state.gpr, sizeof(before));
        CHECK(save_machine(program) == 0);
        CHECK(db_run(program, 1U, &result) == DB_OK);
        CHECK(result.stop == bad_stop[i] && result.retired == 0U && result.cumulative_retired == 0U &&
              result.pc == UINT32_C(0x8C010000) && result.opcode == bad_opcode[i] &&
              result.fault_address == bad_fault[i] && machine_unchanged(program) == 1);
    }
    (void)puts("CONTROL breadth-b7-memory-faults held");
    CHECK(db_reset(program) == DB_OK && program->gbr == 0U && other_program->gbr == UINT32_C(0xfeedface));
    db_destroy(program);
    db_destroy(other_program);

    static const char *const older[] = {
        "dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"
    };
    for (size_t p = 0U; p < ARRAY_COUNT(older); ++p) {
        db_machine *old = p == 0U ? scene : diagnostic;
        for (size_t i = 0U; i < ARRAY_COUNT(forms); ++i) {
            CHECK(load_words(old, &forms[i], 1U) == DB_OK);
            CHECK(save_machine(old) == 0);
            CHECK(db_run(old, 1U, &result) == DB_OK);
            CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U &&
                  result.cumulative_retired == 0U && result.pc == UINT32_C(0x8C010000) &&
                  result.opcode == forms[i] && machine_unchanged(old) == 1);
        }
    }
    (void)puts("CONTROL breadth-b7-old-profiles refused");
    (void)puts("CONTROL breadth-b7 cases=14 passed");
    db_destroy(scene);
    db_destroy(diagnostic);
    return 0;
}

static int b8_expect_unsupported(db_machine *machine, uint16_t opcode, uint32_t sr,
                                 b8_bus_trace *trace, const db_bus *bus) {
    db_run_result result;
    CHECK(b8_prepare(machine, opcode, sr, trace, bus) == 0);
    CHECK(machine->decode[opcode] == 0U);
    save_machine_struct(machine);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U &&
          result.cumulative_retired == 0U && result.pc == UINT32_C(0x8C010000) && result.opcode == opcode);
    CHECK(trace->count == 0U && machine_struct_unchanged(machine) == 1);
    return 0;
}

/* Expectations were committed before Core from the Renesas manual in 17-ORACLES.md. */
static int group_breadth_b8(void) {
    static const uint32_t b8_base = UINT32_C(0x8C002200);
    static const uint16_t admitted[] = {UINT16_C(0x0048), UINT16_C(0x0058), UINT16_C(0x431b)};
    static const uint32_t mode_sr[] = {UINT32_C(0x000083f0), UINT32_C(0x400083f0)};
    db_machine *program = NULL, *scene = NULL, *diagnostic = NULL;
    db_run_result result;
    b8_bus_trace trace = {0};
    db_bus bus = {b8_bus_fetch, b8_bus_read, b8_bus_write, &trace};
    uint32_t before[16];

    CHECK(db_create("dreamcast-direct-load-program", &program) == DB_OK && program != NULL);
    CHECK(db_create("dreamcast-direct-load-scene", &scene) == DB_OK && scene != NULL);
    CHECK(db_create("dreamcast-direct-load-diagnostic", &diagnostic) == DB_OK && diagnostic != NULL);
    CHECK(load_words(program, (const uint16_t[]){UINT16_C(0x0009)}, 1U) == DB_OK);
    CHECK(load_words(scene, (const uint16_t[]){UINT16_C(0x0009)}, 1U) == DB_OK);
    CHECK(load_words(diagnostic, (const uint16_t[]){UINT16_C(0x0009)}, 1U) == DB_OK);

    for (size_t i = 0U; i < ARRAY_COUNT(admitted); ++i) {
        CHECK(program->decode[admitted[i]] != 0U);
        CHECK(scene->decode[admitted[i]] == 0U && diagnostic->decode[admitted[i]] == 0U);
    }

    for (unsigned i = 0U; i < 2U; ++i) {
        const uint16_t opcode = admitted[i];
        const uint32_t initial_sr = i == 0U ? mode_sr[0] | UINT32_C(2) : mode_sr[0];
        const uint32_t initial_t = i == 0U ? 1U : 0U;
        CHECK(b8_prepare(program, opcode, initial_sr, &trace, &bus) == 0);
        program->state.t = initial_t;
        (void)memcpy(before, program->state.gpr, sizeof(before));
        CHECK(db_run(program, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == 1U &&
              result.pc == UINT32_C(0x8C010002) && program->state.pc == UINT32_C(0x8C010002));
        CHECK(program->sr == (i == 0U ? initial_sr & ~UINT32_C(2) : initial_sr | UINT32_C(2)) &&
              program->state.t == initial_t);
        CHECK(memcmp(before, program->state.gpr, sizeof(before)) == 0 && trace.count == 0U);
    }

    /* TAS.B reads one byte, writes bit 7 back to the same byte, and derives T from the old byte. */
    static const uint8_t tas_old[] = {0U, UINT8_C(0x7f), UINT8_C(0x80), UINT8_C(0xff)};
    for (size_t i = 0U; i < ARRAY_COUNT(tas_old); ++i) {
        const uint32_t address = b8_base + UINT32_C(3);
        CHECK(b8_prepare(program, admitted[2], UINT32_C(0x000083f0), &trace, &bus) == 0);
        trace.memory_base = address - 1U;
        trace.memory[0] = UINT8_C(0xa1);
        trace.memory[1] = tas_old[i];
        trace.memory[2] = UINT8_C(0xb2);
        program->state.gpr[3] = address;
        program->state.t = tas_old[i] == 0U ? 0U : 1U;
        (void)memcpy(before, program->state.gpr, sizeof(before));
        CHECK(db_run(program, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == 1U &&
              result.pc == UINT32_C(0x8C010002) && program->state.pc == UINT32_C(0x8C010002));
        CHECK(program->sr == UINT32_C(0x000083f0) && program->state.t == (tas_old[i] == 0U ? 1U : 0U));
        CHECK(memcmp(before, program->state.gpr, sizeof(before)) == 0 && trace.count == 2U);
        CHECK(trace.events[0].kind == 'R' && trace.events[0].address == address &&
              trace.events[0].width == 1U && trace.events[0].value == tas_old[i]);
        CHECK(trace.events[1].kind == 'W' && trace.events[1].address == address &&
              trace.events[1].width == 1U && trace.events[1].value == (uint8_t)(tas_old[i] | UINT8_C(0x80)));
        CHECK(trace.memory[0] == UINT8_C(0xa1) &&
              trace.memory[1] == (uint8_t)(tas_old[i] | UINT8_C(0x80)) && trace.memory[2] == UINT8_C(0xb2));
    }
    (void)puts("CONTROL breadth-b8-ordered-tas verified");

    /* An unreadable TAS byte faults before T, PC, retirement or memory can change. */
    CHECK(b8_prepare(program, admitted[2], UINT32_C(0x000083f0), &trace, NULL) == 0);
    b1_ram_write(program, UINT32_C(0x8C010000), 2U, admitted[2]);
    program->state.gpr[3] = UINT32_C(0x8D000000);
    program->state.t = 1U;
    CHECK(save_machine(program) == 0);
    CHECK(db_run(program, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_LOAD_FAULT && result.retired == 0U && result.cumulative_retired == 0U &&
          result.pc == UINT32_C(0x8C010000) && result.fault_address == UINT32_C(0x8D000000) &&
          program->state.t == 1U && machine_unchanged(program) == 1);

    /* The ten unsupported forms cover each DBR/SGR register and every GPR/bank pair for Rn_BANK. */
    for (size_t mode = 0U; mode < ARRAY_COUNT(mode_sr); ++mode) {
        for (unsigned reg = 0U; reg < 16U; ++reg) {
            CHECK(b8_expect_unsupported(program, (uint16_t)(UINT16_C(0x40fa) | (reg << 8U)),
                                        mode_sr[mode], &trace, &bus) == 0);
            CHECK(b8_expect_unsupported(program, (uint16_t)(UINT16_C(0x40f6) | (reg << 8U)),
                                        mode_sr[mode], &trace, &bus) == 0);
            CHECK(b8_expect_unsupported(program, (uint16_t)(UINT16_C(0x00fa) | (reg << 8U)),
                                        mode_sr[mode], &trace, &bus) == 0);
            CHECK(b8_expect_unsupported(program, (uint16_t)(UINT16_C(0x40f2) | (reg << 8U)),
                                        mode_sr[mode], &trace, &bus) == 0);
            CHECK(b8_expect_unsupported(program, (uint16_t)(UINT16_C(0x403a) | (reg << 8U)),
                                        mode_sr[mode], &trace, &bus) == 0);
            CHECK(b8_expect_unsupported(program, (uint16_t)(UINT16_C(0x4036) | (reg << 8U)),
                                        mode_sr[mode], &trace, &bus) == 0);
            for (unsigned bank_index = 0U; bank_index < 8U; ++bank_index) {
                CHECK(b8_expect_unsupported(program,
                    (uint16_t)(UINT16_C(0x408e) | (reg << 8U) | (bank_index << 4U)),
                    mode_sr[mode], &trace, &bus) == 0);
                CHECK(b8_expect_unsupported(program,
                    (uint16_t)(UINT16_C(0x4087) | (reg << 8U) | (bank_index << 4U)),
                    mode_sr[mode], &trace, &bus) == 0);
                CHECK(b8_expect_unsupported(program,
                    (uint16_t)(UINT16_C(0x0082) | (reg << 8U) | (bank_index << 4U)),
                    mode_sr[mode], &trace, &bus) == 0);
                CHECK(b8_expect_unsupported(program,
                    (uint16_t)(UINT16_C(0x4083) | (reg << 8U) | (bank_index << 4U)),
                    mode_sr[mode], &trace, &bus) == 0);
            }
        }
    }
    (void)puts("CONTROL breadth-b8-unsupported-stops held");

    /* These inherited system forms stay outside the frozen B8 candidate count. */
    static const uint16_t inherited[] = {
        UINT16_C(0xc312), UINT16_C(0x002b), UINT16_C(0x430e), UINT16_C(0x4307)
    };
    for (size_t i = 0U; i < ARRAY_COUNT(inherited); ++i)
        CHECK(b8_expect_unsupported(program, inherited[i], mode_sr[1], &trace, &bus) == 0);
    (void)puts("CONTROL breadth-b8-inherited-program-refusals held");

    /* Scene-profile SGR reads retain their old behavior. */
    CHECK(b8_prepare(scene, UINT16_C(0x043a), UINT32_C(0x400083f0), &trace, NULL) == 0);
    b1_ram_write(scene, UINT32_C(0x8C010000), 2U, UINT16_C(0x043a));
    scene->sgr = UINT32_C(0x89abcdef);
    CHECK(db_run(scene, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && scene->state.gpr[4] == UINT32_C(0x89abcdef));
    CHECK(b8_prepare(scene, UINT16_C(0x4532), UINT32_C(0x400083f0), &trace, NULL) == 0);
    b1_ram_write(scene, UINT32_C(0x8C010000), 2U, UINT16_C(0x4532));
    scene->sgr = UINT32_C(0x89abcdef);
    scene->state.gpr[5] = b8_base + UINT32_C(4);
    CHECK(db_run(scene, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && scene->state.gpr[5] == b8_base);
    CHECK(b1_ram_read(scene, b8_base, 4U) == UINT32_C(0x89abcdef) &&
          b1_ram_read(scene, b8_base - 4U, 4U) == 0U && b1_ram_read(scene, b8_base + 4U, 4U) == 0U);
    (void)puts("CONTROL breadth-b8-scene-sgr-retained verified");

    /* Newly admitted forms stay refused and unchanged in scene and diagnostic profiles. */
    static const char *const older_names[] = {
        "dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"
    };
    for (size_t p = 0U; p < ARRAY_COUNT(older_names); ++p) {
        db_machine *old = p == 0U ? scene : diagnostic;
        for (size_t i = 0U; i < ARRAY_COUNT(admitted); ++i) {
            CHECK(b8_prepare(old, admitted[i], mode_sr[1], &trace, &bus) == 0);
            CHECK(old->decode[admitted[i]] == 0U);
            save_machine_struct(old);
            CHECK(db_run(old, 1U, &result) == DB_OK);
            CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U &&
                  result.cumulative_retired == 0U && result.pc == UINT32_C(0x8C010000) &&
                  result.opcode == admitted[i] && trace.count == 0U && machine_struct_unchanged(old) == 1);
        }
    }
    (void)puts("CONTROL breadth-b8-old-profiles refused");
    (void)puts("CONTROL breadth-b8 cases=13 passed");
    db_destroy(program);
    db_destroy(scene);
    db_destroy(diagnostic);
    return 0;
}

/* PREF is a cache hint, so cacheable RAM needs no data access and no architectural state change.
 * The store queue is a separate transfer path and remains explicitly unsupported. */
static int group_breadth_b9(void) {
    static const uint32_t mode_sr[] = {UINT32_C(0x000083f0), UINT32_C(0x400083f0)};
    static const uint32_t ram_addresses[] = {
        UINT32_C(0x8c000000), UINT32_C(0x8cffffff), UINT32_C(0xac000000),
        UINT32_C(0xacffffff), UINT32_C(0x8c002203), UINT32_C(0xac002203)
    };
    static const uint32_t sq_edges[] = {
        UINT32_C(0xdfffffff), UINT32_C(0xe0000000), UINT32_C(0xe3ffffff), UINT32_C(0xe4000000)
    };
    db_machine *program = NULL, *scene = NULL, *diagnostic = NULL;
    db_run_result result;
    b8_bus_trace trace = {0};
    db_bus bus = {b8_bus_fetch, b8_bus_read, b8_bus_write, &trace};

    CHECK(db_create("dreamcast-direct-load-program", &program) == DB_OK && program != NULL);
    CHECK(db_create("dreamcast-direct-load-scene", &scene) == DB_OK && scene != NULL);
    CHECK(db_create("dreamcast-direct-load-diagnostic", &diagnostic) == DB_OK && diagnostic != NULL);
    CHECK(load_words(program, (const uint16_t[]){UINT16_C(0x0009)}, 1U) == DB_OK);
    CHECK(load_words(scene, (const uint16_t[]){UINT16_C(0x0009)}, 1U) == DB_OK);
    CHECK(load_words(diagnostic, (const uint16_t[]){UINT16_C(0x0009)}, 1U) == DB_OK);

    /* Every Rn encoding runs in the program profile, including P0/P1 endpoints and unaligned hints. */
    for (unsigned reg = 0U; reg < 16U; ++reg) {
        const uint16_t opcode = (uint16_t)(UINT16_C(0x0083) | (reg << 8U));
        const uint32_t address = ram_addresses[reg % ARRAY_COUNT(ram_addresses)];
        CHECK(program->decode[opcode] != 0U && scene->decode[opcode] == 0U && diagnostic->decode[opcode] == 0U);
        CHECK(b8_prepare(program, opcode, mode_sr[reg & 1U], &trace, &bus) == 0);
        b1_ram_write(program, UINT32_C(0x8c010000), 2U, opcode);
        program->state.gpr[reg] = address;
        CHECK(save_machine(program) == 0);
        saved.state.pc += 2U;
        saved.state.retired += 1U;
        CHECK(db_run(program, 1U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == 1U &&
              result.pc == UINT32_C(0x8c010002) && result.opcode == opcode);
        CHECK(program->bus == &bus && trace.count == 0U && machine_unchanged(program) == 1);
    }
    (void)puts("CONTROL breadth-b9-pref-ram-noop verified");

    /* The two endpoints inside the unmodeled store queue stop unchanged; immediately adjacent addresses
     * retain the manual's no-effect cache-hint behavior. */
    for (size_t i = 0U; i < ARRAY_COUNT(sq_edges); ++i) {
        const uint16_t opcode = UINT16_C(0x0483);
        const uint32_t address = sq_edges[i];
        CHECK(b8_prepare(program, opcode, mode_sr[1], &trace, &bus) == 0);
        b1_ram_write(program, UINT32_C(0x8c010000), 2U, opcode);
        program->state.gpr[4] = address;
        if (address >= UINT32_C(0xe0000000) && address <= UINT32_C(0xe3ffffff)) {
            CHECK(save_machine(program) == 0);
            CHECK(db_run(program, 1U, &result) == DB_OK);
            CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U &&
                  result.cumulative_retired == 0U && result.pc == UINT32_C(0x8c010000) &&
                  result.opcode == opcode && trace.count == 0U && machine_unchanged(program) == 1);
        } else {
            CHECK(save_machine(program) == 0);
            saved.state.pc += 2U;
            saved.state.retired += 1U;
            CHECK(db_run(program, 1U, &result) == DB_OK);
            CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == 1U &&
                  result.pc == UINT32_C(0x8c010002) && result.opcode == opcode &&
                  machine_unchanged(program) == 1);
        }
        CHECK(trace.count == 0U);
    }
    (void)puts("CONTROL breadth-b9-pref-store-queue-boundary held");

    /* All operands of unsupported MAC forms are checked in user and supervisor mode. */
    for (size_t mode = 0U; mode < ARRAY_COUNT(mode_sr); ++mode) {
        for (unsigned n = 0U; n < 16U; ++n) {
            for (unsigned m = 0U; m < 16U; ++m) {
                CHECK(b8_expect_unsupported(program,
                    (uint16_t)((n << 8U) | (m << 4U) | UINT16_C(0x000f)),
                    mode_sr[mode], &trace, &bus) == 0);
                CHECK(b8_expect_unsupported(program,
                    (uint16_t)(UINT16_C(0x400f) | (n << 8U) | (m << 4U)),
                    mode_sr[mode], &trace, &bus) == 0);
            }
            CHECK(b8_expect_unsupported(program, (uint16_t)(UINT16_C(0x00c3) | (n << 8U)),
                                        mode_sr[mode], &trace, &bus) == 0);
            CHECK(b8_expect_unsupported(program, (uint16_t)(UINT16_C(0x0093) | (n << 8U)),
                                        mode_sr[mode], &trace, &bus) == 0);
            CHECK(b8_expect_unsupported(program, (uint16_t)(UINT16_C(0x00a3) | (n << 8U)),
                                        mode_sr[mode], &trace, &bus) == 0);
            CHECK(b8_expect_unsupported(program, (uint16_t)(UINT16_C(0x00b3) | (n << 8U)),
                                        mode_sr[mode], &trace, &bus) == 0);
        }
        CHECK(b8_expect_unsupported(program, UINT16_C(0x001b), mode_sr[mode], &trace, &bus) == 0);
        CHECK(b8_expect_unsupported(program, UINT16_C(0x0038), mode_sr[mode], &trace, &bus) == 0);
    }
    (void)puts("CONTROL breadth-b9-unsupported-stops held");

    /* PREF is newly admitted only in the program profile. Older profiles refuse with no mutation. */
    for (size_t p = 0U; p < 2U; ++p) {
        db_machine *old = p == 0U ? scene : diagnostic;
        for (unsigned reg = 0U; reg < 16U; ++reg) {
            const uint16_t opcode = (uint16_t)(UINT16_C(0x0083) | (reg << 8U));
            CHECK(b8_prepare(old, opcode, mode_sr[1], &trace, &bus) == 0);
            CHECK(old->decode[opcode] == 0U);
            save_machine_struct(old);
            CHECK(db_run(old, 1U, &result) == DB_OK);
            CHECK(result.stop == DB_STOP_UNSUPPORTED_OPCODE && result.retired == 0U &&
                  result.cumulative_retired == 0U && result.pc == UINT32_C(0x8c010000) &&
                  result.opcode == opcode && trace.count == 0U && machine_struct_unchanged(old) == 1);
        }
    }
    (void)puts("CONTROL breadth-b9-old-profiles refused");
    (void)puts("CONTROL breadth-b9 cases=4 passed");
    db_destroy(program);
    db_destroy(scene);
    db_destroy(diagnostic);
    return 0;
}

/* Expectations were written before the Core rows from the Renesas SH-4 Software Manual Rev. 6.00:
 * §7 Table 7.3 p.150 for the transfer widths, scaling, sign extension and register updates; §7 Table 7.7 p.156
 * for delayed branches and PC/PR values. The post-increment same-register rule is explicit in the Renesas SH-2E
 * Software Manual §7 Instruction Descriptions p.113 (MOV.W @Rm+,Rn increments only when n != m).
 * SH-4 manual: https://www.renesas.com/en/document/mas/sh-4-software-manual?language=en#page=172
 * SH-2E manual: https://www.renesas.com/en/document/mas/sh-2e-software-manual#page=127 */
static int group_breadth_b1(void) {
    static const uint16_t b1_words[] = {
        UINT16_C(0x8433), UINT16_C(0x410B), UINT16_C(0x4522), UINT16_C(0x4526), UINT16_C(0x8D02),
        UINT16_C(0x0323), UINT16_C(0x0303), UINT16_C(0x5232), UINT16_C(0x003C), UINT16_C(0x003D),
        UINT16_C(0x033E), UINT16_C(0x0234), UINT16_C(0x0235), UINT16_C(0x0236), UINT16_C(0x6255),
        UINT16_C(0x2344), UINT16_C(0x2355)
    };
    static const char *const older[] = {"dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"};
    for (size_t p = 0U; p < ARRAY_COUNT(older); ++p) {
        db_machine *machine = NULL;
        CHECK(db_create(older[p], &machine) == DB_OK);
        for (size_t i = 0U; i < ARRAY_COUNT(b1_words); ++i) {
            CHECK(load_words(machine, &b1_words[i], 1U) == DB_OK);
            CHECK(save_machine(machine) == 0);
            db_run_result refused;
            CHECK(db_run(machine, 1U, &refused) == DB_OK);
            CHECK(refused.stop == DB_STOP_UNSUPPORTED_OPCODE && refused.retired == 0U &&
                  refused.cumulative_retired == 0U && refused.pc == UINT32_C(0x8C010000) &&
                  refused.opcode == b1_words[i] && machine_unchanged(machine) == 1);
        }
        db_destroy(machine);
    }
    (void)puts("CONTROL breadth-b1-old-profiles refused");

    db_machine *machine = NULL;
    db_run_result result;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);

    /* JSR captures R1 and writes PC+4 to PR before the slot. The slot overwrites R1, but the saved target wins. */
    CHECK(b1_guest(machine, UINT16_C(0x410B), UINT16_C(0xE120)) == 0);
    machine->state.gpr[1] = UINT32_C(0x8C010008);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->pr == UINT32_C(0x8C010004) && machine->state.gpr[1] == UINT32_C(0x8C010008));
    CHECK(machine->state.pending_branch == 1U && machine->state.branch_target == UINT32_C(0x8C010008));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010008), 2U) == 0);
    CHECK(machine->state.gpr[1] == 32U && machine->state.pending_branch == 0U);

    /* BSRF computes PC+4+Rm. STS PR in the slot observes the call's return address. */
    CHECK(b1_guest(machine, UINT16_C(0x0303), UINT16_C(0x022A)) == 0);
    machine->state.gpr[3] = 4U;
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->pr == UINT32_C(0x8C010004) && machine->state.branch_target == UINT32_C(0x8C010008));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010008), 2U) == 0);
    CHECK(machine->state.gpr[2] == UINT32_C(0x8C010004));

    /* BRAF accepts a negative register displacement; the slot runs before the backward target is installed. */
    CHECK(b1_guest(machine, UINT16_C(0x0323), UINT16_C(0xE207)) == 0);
    machine->state.gpr[3] = UINT32_C(0xFFFFFFFC);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.branch_target == UINT32_C(0x8C010000));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010000), 2U) == 0);
    CHECK(machine->state.gpr[2] == 7U);

    /* Taken BT/S has a delay slot and uses PC+4+2*sign_extend(disp); this one branches forward. */
    CHECK(b1_guest(machine, UINT16_C(0x8D02), UINT16_C(0xE405)) == 0);
    machine->state.t = 1U;
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.pending_branch == 1U && machine->state.branch_target == UINT32_C(0x8C010008));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010008), 2U) == 0);
    CHECK(machine->state.gpr[4] == 5U && machine->state.t == 1U);

    /* The negative BT/S displacement returns to the branch after the slot. */
    CHECK(b1_guest(machine, UINT16_C(0x8DFE), UINT16_C(0xE607)) == 0);
    machine->state.t = 1U;
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.branch_target == UINT32_C(0x8C010000));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010000), 2U) == 0);
    CHECK(machine->state.gpr[6] == 7U && machine->state.t == 1U);

    /* Not-taken BT/S is a NOP; the following BRAF is an instruction, not an illegal delay slot. */
    {
        const uint16_t words[] = {UINT16_C(0x8D02), UINT16_C(0x0323), UINT16_C(0xE707), UINT16_C(0x0009)};
        CHECK(load_words(machine, words, ARRAY_COUNT(words)) == DB_OK);
    }
    machine->state.t = 0U;
    machine->state.gpr[3] = 2U;
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.pending_branch == 0U);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010004), 2U) == 0);
    CHECK(machine->state.pending_branch == 1U && machine->state.branch_target == UINT32_C(0x8C010008));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010008), 3U) == 0);
    CHECK(machine->state.gpr[7] == 7U && machine->state.t == 0U);

    /* A control transfer in a taken call slot is rejected without changing its pending target. */
    CHECK(b1_guest(machine, UINT16_C(0x410B), UINT16_C(0x0323)) == 0);
    machine->state.gpr[1] = UINT32_C(0x8C010008);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(save_machine(machine) == 0);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_ILLEGAL_SLOT && result.retired == 0U && result.cumulative_retired == 1U &&
          result.pc == UINT32_C(0x8C010002) && result.opcode == UINT16_C(0x0323) && machine_unchanged(machine) == 1);
    (void)puts("CONTROL breadth-b1-illegal-slot held");

    /* A fault in the slot preserves the call's pending target and leaves the load destination and base intact. */
    CHECK(b1_guest(machine, UINT16_C(0x410B), UINT16_C(0x6255)) == 0);
    machine->state.gpr[1] = UINT32_C(0x8C010008);
    machine->state.gpr[5] = UINT32_C(0x8C002001);
    machine->state.gpr[2] = UINT32_C(0x12345678);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(save_machine(machine) == 0);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_LOAD_FAULT && result.retired == 0U && result.cumulative_retired == 1U &&
          result.pc == UINT32_C(0x8C010002) && result.fault_address == UINT32_C(0x8C002001) &&
          machine_unchanged(machine) == 1);
    (void)puts("CONTROL breadth-b1-faulting-slot held");

    /* STS.L PR,@-R5 stores the old PR at R5-4 and commits R5 only after the write. */
    CHECK(b1_guest(machine, UINT16_C(0x4522), UINT16_C(0x0009)) == 0);
    machine->pr = UINT32_C(0x89ABCDEF);
    machine->state.gpr[5] = UINT32_C(0x8C002010);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.gpr[5] == UINT32_C(0x8C00200C));
    CHECK(b1_ram_read(machine, UINT32_C(0x8C00200C), 4U) == UINT32_C(0x89ABCDEF));

    /* LDS.L @R5+,PR loads first and advances the address register by one longword. */
    CHECK(b1_guest(machine, UINT16_C(0x4526), UINT16_C(0x0009)) == 0);
    machine->state.gpr[5] = UINT32_C(0x8C002100);
    b1_ram_write(machine, UINT32_C(0x8C002100), 4U, UINT32_C(0xFEDCBA98));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->pr == UINT32_C(0xFEDCBA98) && machine->state.gpr[5] == UINT32_C(0x8C002104));

    /* MOV.L @(disp,R3),R2 uses a four-byte scaled displacement and preserves all source registers. */
    CHECK(b1_guest(machine, UINT16_C(0x5232), UINT16_C(0x0009)) == 0);
    machine->state.gpr[3] = UINT32_C(0x8C002000);
    machine->state.gpr[2] = UINT32_C(0x11111111);
    b1_ram_write(machine, UINT32_C(0x8C002008), 4U, UINT32_C(0x89ABCDEF));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.gpr[2] == UINT32_C(0x89ABCDEF) && machine->state.gpr[3] == UINT32_C(0x8C002000));

    /* Indexed byte and word loads use the original R0 as the byte offset, even when R0 is the destination. */
    CHECK(b1_guest(machine, UINT16_C(0x003C), UINT16_C(0x0009)) == 0);
    machine->state.gpr[0] = 4U;
    machine->state.gpr[3] = UINT32_C(0x8C002200);
    b1_ram_write(machine, UINT32_C(0x8C002204), 1U, UINT32_C(0x81));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.gpr[0] == UINT32_C(0xFFFFFF81));

    CHECK(b1_guest(machine, UINT16_C(0x003D), UINT16_C(0x0009)) == 0);
    machine->state.gpr[0] = 4U;
    machine->state.gpr[3] = UINT32_C(0x8C002300);
    b1_ram_write(machine, UINT32_C(0x8C002304), 2U, UINT32_C(0x8001));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.gpr[0] == UINT32_C(0xFFFF8001));

    /* MOV.L @(R0,R3),R3 forms the address from the old R3 before replacing that same register. */
    CHECK(b1_guest(machine, UINT16_C(0x033E), UINT16_C(0x0009)) == 0);
    machine->state.gpr[0] = 4U;
    machine->state.gpr[3] = UINT32_C(0x8C002400);
    b1_ram_write(machine, UINT32_C(0x8C002404), 4U, UINT32_C(0x76543210));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.gpr[3] == UINT32_C(0x76543210) && machine->state.gpr[0] == 4U);

    /* Indexed stores use R0+Rn and mask the source to the selected width. */
    CHECK(b1_guest(machine, UINT16_C(0x0234), UINT16_C(0x0009)) == 0);
    machine->state.gpr[0] = 3U;
    machine->state.gpr[2] = UINT32_C(0x8C002500);
    machine->state.gpr[3] = UINT32_C(0x123456AB);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(b1_ram_read(machine, UINT32_C(0x8C002503), 1U) == UINT32_C(0xAB));

    CHECK(b1_guest(machine, UINT16_C(0x0235), UINT16_C(0x0009)) == 0);
    machine->state.gpr[0] = 2U;
    machine->state.gpr[2] = UINT32_C(0x8C002600);
    machine->state.gpr[3] = UINT32_C(0x1234ABCD);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(b1_ram_read(machine, UINT32_C(0x8C002602), 2U) == UINT32_C(0xABCD));

    CHECK(b1_guest(machine, UINT16_C(0x0236), UINT16_C(0x0009)) == 0);
    machine->state.gpr[0] = 4U;
    machine->state.gpr[2] = UINT32_C(0x8C002700);
    machine->state.gpr[3] = UINT32_C(0x12345678);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(b1_ram_read(machine, UINT32_C(0x8C002704), 4U) == UINT32_C(0x12345678));

    /* Indexed stores use the same P1 data alias as loads and write the shared RAM backing. */
    CHECK(b1_guest(machine, UINT16_C(0x0236), UINT16_C(0x0009)) == 0);
    machine->state.gpr[0] = 4U;
    machine->state.gpr[2] = UINT32_C(0xAC003000);
    machine->state.gpr[3] = UINT32_C(0x87654321);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(b1_ram_read(machine, UINT32_C(0x8C003004), 4U) == UINT32_C(0x87654321));

    /* MOV.W @R5+,R2 sign extends and increments only after the checked load. */
    CHECK(b1_guest(machine, UINT16_C(0x6255), UINT16_C(0x0009)) == 0);
    machine->state.gpr[5] = UINT32_C(0x8C002800);
    b1_ram_write(machine, UINT32_C(0x8C002800), 2U, UINT32_C(0x8123));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.gpr[2] == UINT32_C(0xFFFF8123) && machine->state.gpr[5] == UINT32_C(0x8C002802));

    /* When Rm=Rn, the loaded value wins and post-increment is suppressed. */
    CHECK(b1_guest(machine, UINT16_C(0x6555), UINT16_C(0x0009)) == 0);
    machine->state.gpr[5] = UINT32_C(0x8C002900);
    b1_ram_write(machine, UINT32_C(0x8C002900), 2U, UINT32_C(0xFEDC));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.gpr[5] == UINT32_C(0xFFFFFEDC));

    /* Byte and word pre-decrement stores use the decremented address; the old source is stored for Rm=Rn. */
    CHECK(b1_guest(machine, UINT16_C(0x2344), UINT16_C(0x0009)) == 0);
    machine->state.gpr[3] = UINT32_C(0x8C002A01);
    machine->state.gpr[4] = UINT32_C(0xCAFE8B20);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.gpr[3] == UINT32_C(0x8C002A00));
    CHECK(b1_ram_read(machine, UINT32_C(0x8C002A00), 1U) == UINT32_C(0x20));

    CHECK(b1_guest(machine, UINT16_C(0x2355), UINT16_C(0x0009)) == 0);
    machine->state.gpr[3] = UINT32_C(0x8C002B02);
    machine->state.gpr[5] = UINT32_C(0xCAFEABCD);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.gpr[3] == UINT32_C(0x8C002B00));
    CHECK(b1_ram_read(machine, UINT32_C(0x8C002B00), 2U) == UINT32_C(0xABCD));

    CHECK(b1_guest(machine, UINT16_C(0x2555), UINT16_C(0x0009)) == 0);
    machine->state.gpr[5] = UINT32_C(0x8C002C02);
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.gpr[5] == UINT32_C(0x8C002C00));
    CHECK(b1_ram_read(machine, UINT32_C(0x8C002C00), 2U) == UINT32_C(0x2C02));

    /* The P1 alias resolves the final longword of RAM; the adjacent alias and a wrapped 32-bit address fault. */
    CHECK(b1_guest(machine, UINT16_C(0x5231), UINT16_C(0x0009)) == 0);
    machine->state.gpr[3] = UINT32_C(0xACFFFFF8);
    machine->state.gpr[2] = UINT32_C(0x11111111);
    b1_ram_write(machine, UINT32_C(0x8CFFFFFC), 4U, UINT32_C(0xA1B2C3D4));
    CHECK(b1_step(machine, &result, UINT32_C(0x8C010002), 1U) == 0);
    CHECK(machine->state.gpr[2] == UINT32_C(0xA1B2C3D4));

    CHECK(b1_guest(machine, UINT16_C(0x5231), UINT16_C(0x0009)) == 0);
    machine->state.gpr[3] = UINT32_C(0xACFFFFFC);
    machine->state.gpr[2] = UINT32_C(0x11111111);
    CHECK(save_machine(machine) == 0);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_LOAD_FAULT && result.retired == 0U && result.pc == UINT32_C(0x8C010000) &&
          result.fault_address == UINT32_C(0xAD000000) && machine_unchanged(machine) == 1);

    CHECK(b1_guest(machine, UINT16_C(0x5231), UINT16_C(0x0009)) == 0);
    machine->state.gpr[3] = UINT32_C(0xFFFFFFFC);
    machine->state.gpr[2] = UINT32_C(0x11111111);
    CHECK(save_machine(machine) == 0);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_LOAD_FAULT && result.retired == 0U && result.pc == UINT32_C(0x8C010000) &&
          result.fault_address == 0U && machine_unchanged(machine) == 1);
    (void)puts("CONTROL breadth-b1-memory-boundaries held");

    /* Misaligned word pre-decrement and indexed stores fail before changing the base or RAM. */
    CHECK(b1_guest(machine, UINT16_C(0x2355), UINT16_C(0x0009)) == 0);
    machine->state.gpr[3] = UINT32_C(0x8C002D03);
    machine->state.gpr[5] = UINT32_C(0x0000ABCD);
    CHECK(save_machine(machine) == 0);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_STORE_FAULT && result.retired == 0U &&
          result.fault_address == UINT32_C(0x8C002D01) && machine_unchanged(machine) == 1);

    CHECK(b1_guest(machine, UINT16_C(0x0235), UINT16_C(0x0009)) == 0);
    machine->state.gpr[0] = 1U;
    machine->state.gpr[2] = UINT32_C(0x8C002E00);
    machine->state.gpr[3] = UINT32_C(0x0000ABCD);
    CHECK(save_machine(machine) == 0);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_STORE_FAULT && result.retired == 0U &&
          result.fault_address == UINT32_C(0x8C002E01) && machine_unchanged(machine) == 1);

    CHECK(b1_guest(machine, UINT16_C(0x6255), UINT16_C(0x0009)) == 0);
    machine->state.gpr[5] = UINT32_C(0x8C002F01);
    machine->state.gpr[2] = UINT32_C(0x12345678);
    CHECK(save_machine(machine) == 0);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_LOAD_FAULT && result.retired == 0U &&
          result.fault_address == UINT32_C(0x8C002F01) && machine_unchanged(machine) == 1);

    db_destroy(machine);
    return 0;
}

/* ---- the uncached alias, the device registers and the capture drain ----
 * Every expected value below is worked out by hand from the manual pages and from the gate record's accept table (each
 * row is cited by its address), before the Core code that satisfies it. The guests are original. Instruction words,
 * hand assembled: Dnxx MOV.L @(xx,PC),Rn (the literal is at (pc + 4, low two bits cleared) + 4 * xx); 9nxx MOV.W
 * @(xx,PC),Rn (at pc + 4 + 2 * xx); Enxx MOV #xx,Rn; 7nxx ADD #xx,Rn; 2nm0, 2nm1, 2nm2 MOV.B, MOV.W, MOV.L Rm,@Rn;
 * 6nm0, 6nm1, 6nm2 MOV.B, MOV.W, MOV.L @Rm,Rn; 4n2B JMP @Rn; 4n10 DT Rn; 8Bxx BF; 0009 NOP. */
#define A_CCR UINT32_C(0xFF00001C)
#define A_SCSMR2 UINT32_C(0xFFE80000)
#define A_SCBRR2 UINT32_C(0xFFE80004)
#define A_SCSCR2 UINT32_C(0xFFE80008)
#define A_SCFTDR2 UINT32_C(0xFFE8000C)
#define A_SCFSR2 UINT32_C(0xFFE80010)
#define A_SCFCR2 UINT32_C(0xFFE80018)
#define A_SCSPTR2 UINT32_C(0xFFE80020)
#define A_SCLSR2 UINT32_C(0xFFE80024)

/* A setup store run before the access: width bytes of value to address, through R4 and R5. */
typedef struct {
    uint32_t address, value;
    unsigned width;
} setup_store;

/* SCSCR2 0x0030 (transmit enable and receive enable) then SCFCR2 0x0008 (FIFO reset released): capture is open. */
static const setup_store ready_steps[] = {{A_SCSCR2, 0x30U, 2U}, {A_SCFCR2, 0x08U, 2U}};
/* SCFCR2 0x000C holds the transmit FIFO reset bit set. */
static const setup_store reset_steps[] = {{A_SCSCR2, 0x30U, 2U}, {A_SCFCR2, 0x0CU, 2U}};
/* Capture opened and then transmit enable cleared again. */
static const setup_store cleared_steps[] = {{A_SCSCR2, 0x30U, 2U}, {A_SCFCR2, 0x08U, 2U}, {A_SCSCR2, 0x00U, 2U}};
/* The FIFO reset released but transmit enable never set. */
static const setup_store disabled_steps[] = {{A_SCFCR2, 0x08U, 2U}};

/* One access (a store of value or a load) of width bytes at address, run from P1 or from the uncached alias, after
 * the setup stores. */
typedef struct {
    uint32_t address, value;
    unsigned width;
    int is_load, alias;
    const setup_store *steps;
    size_t step_count;
} access_case;

#define ST(a, w, v) {(a), (v), (w), 0, 0, NULL, 0U}
#define LD(a, w) {(a), 0U, (w), 1, 0, NULL, 0U}
#define AST(a, w, v) {(a), (v), (w), 0, 1, NULL, 0U}
#define ALD(a, w) {(a), 0U, (w), 1, 1, NULL, 0U}
#define RST(a, w, v, s) {(a), (v), (w), 0, 0, (s), ARRAY_COUNT(s)}
#define RLD(a, w, s) {(a), 0U, (w), 1, 0, (s), ARRAY_COUNT(s)}

typedef struct {
    uint16_t words[128];
    size_t count;
    uint32_t before; /* instructions retired before the access */
    uint32_t pc;     /* the access word's own address */
    uint16_t access;
} guest_image;

/* Emits MOV.L @(disp,PC),Rreg whose literal is the next slot of the long-word pool at pool_offset. */
static void emit_literal(guest_image *g, unsigned reg, uint32_t value, uint32_t *pool, size_t *used,
                         size_t pool_offset) {
    const size_t at = 2U * g->count;
    const size_t target = pool_offset + 4U * *used;
    g->words[g->count++] = (uint16_t)(UINT16_C(0xD000) | (reg << 8U) | ((target - ((at + 4U) & ~(size_t)3U)) / 4U));
    pool[(*used)++] = value;
}

/* Layout: per setup store D4 D5 and 2450 or 2451; then D1 (address), D2 (value), E3FF (R3 = -1); from the alias
 * D7 (target), 472B JMP @R7 and a NOP slot; then the access word, a NOP, and the long-word pool. */
static void build_access(guest_image *g, const access_case *c) {
    uint32_t pool[16];
    size_t used = 0U;
    const size_t code = 3U * c->step_count + 3U + (c->alias != 0 ? 3U : 0U) + 2U;
    const size_t pool_offset = (2U * code + 3U) & ~(size_t)3U;
    g->count = 0U;
    for (size_t i = 0U; i < c->step_count; ++i) {
        emit_literal(g, 4U, c->steps[i].address, pool, &used, pool_offset);
        emit_literal(g, 5U, c->steps[i].value, pool, &used, pool_offset);
        g->words[g->count++] = (uint16_t)(UINT16_C(0x2450) | (c->steps[i].width >> 1U));
    }
    emit_literal(g, 1U, c->address, pool, &used, pool_offset);
    emit_literal(g, 2U, c->value, pool, &used, pool_offset);
    g->words[g->count++] = UINT16_C(0xE3FF);
    if (c->alias != 0) {
        emit_literal(g, 7U, UINT32_C(0xAC010000) + 2U * (uint32_t)(g->count + 3U), pool, &used, pool_offset);
        g->words[g->count++] = UINT16_C(0x472B);
        g->words[g->count++] = UINT16_C(0x0009);
    }
    g->before = (uint32_t)g->count;
    g->pc = (c->alias != 0 ? UINT32_C(0xAC010000) : UINT32_C(0x8C010000)) + 2U * g->before;
    g->access = (uint16_t)((c->is_load != 0 ? UINT16_C(0x6310) : UINT16_C(0x2120)) | (c->width >> 1U));
    g->words[g->count++] = g->access;
    g->words[g->count++] = UINT16_C(0x0009);
    if (2U * g->count < pool_offset) g->words[g->count++] = UINT16_C(0x0009);
    for (size_t i = 0U; i < used; ++i) {
        g->words[g->count++] = (uint16_t)(pool[i] & UINT32_C(0xFFFF));
        g->words[g->count++] = (uint16_t)(pool[i] >> 16U);
    }
}

/* A fresh program machine with the access guest loaded and everything before the access retired. */
static const char *access_profile = "dreamcast-direct-load-program";

static int start_access(db_machine **machine, const guest_image *g) {
    db_run_result result;
    CHECK(db_create(access_profile, machine) == DB_OK);
    CHECK(load_words(*machine, g->words, g->count) == DB_OK);
    CHECK(db_run(*machine, g->before, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) report_stop(&result);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == g->before && result.pc == g->pc);
    return 0;
}

/* The access stops with the matching fault at the address, retires nothing and changes nothing, twice in a row. */
static int refused(const access_case *c) {
    guest_image g;
    db_machine *machine = NULL;
    db_run_result result;
    build_access(&g, c);
    CHECK(start_access(&machine, &g) == 0);
    const db_stop stop = c->is_load != 0 ? DB_STOP_LOAD_FAULT : DB_STOP_STORE_FAULT;
    for (unsigned again = 0U; again < 2U; ++again) {
        CHECK(save_machine(machine) == 0);
        CHECK(db_run(machine, 4U, &result) == DB_OK);
        if (result.stop != stop) report_stop(&result);
        CHECK(result.stop == stop && result.retired == 0U && result.cumulative_retired == g.before);
        CHECK(result.pc == g.pc && result.opcode == g.access && result.fault_address == c->address);
        CHECK(machine_unchanged(machine) == 1);
    }
    db_destroy(machine);
    return 0;
}

static int refuse_all(const access_case *list, size_t count) {
    for (size_t i = 0U; i < count; ++i) CHECK(refused(&list[i]) == 0);
    return 0;
}

/* One accepted access: exactly one instruction retires and, for an inert row, nothing else changes. The serial state is
 * observed through the drain: pending bytes (one at most here), the stored bit rate register and the offsets. */
static int accepted(const access_case *c, uint32_t r3, uint32_t rate, uint32_t pending, int inert) {
    guest_image g;
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot snapshot;
    db_serial_snapshot snap;
    uint8_t byte = UINT8_C(0xA5);
    build_access(&g, c);
    CHECK(start_access(&machine, &g) == 0);
    CHECK(save_machine(machine) == 0);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) report_stop(&result);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 1U && result.cumulative_retired == g.before + 1U);
    CHECK(result.pc == g.pc + 2U);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[1] == c->address && snapshot.gpr[2] == c->value);
    CHECK(snapshot.gpr[3] == (c->is_load != 0 ? r3 : UINT32_C(0xFFFFFFFF)));
    CHECK(snapshot.pc == g.pc + 2U && snapshot.retired == g.before + 1U && snapshot.pending_branch == 0U);
    if (inert != 0) {
        saved.state.pc += 2U;
        saved.state.retired += 1U;
        if (c->is_load != 0) saved.state.gpr[3] = r3;
        CHECK(machine_unchanged(machine) == 1);
    }
    CHECK(db_drain_serial(machine, NULL, 0U, &snap) == DB_OK);
    CHECK(snap.copied == 0U && snap.pending == pending && snap.bit_rate_register == rate);
    CHECK(snap.start_offset == 0U && snap.end_offset == pending);
    if (pending != 0U) {
        CHECK(db_drain_serial(machine, &byte, 1U, &snap) == DB_OK);
        CHECK(snap.copied == 1U && snap.pending == 0U && byte == (uint8_t)c->value);
    }
    db_destroy(machine);
    return 0;
}

/* Every device and alias address is out of reach of the observer, at every width. */
static int observer_refused(const uint32_t *addresses, size_t count) {
    static const size_t lengths[] = {1U, 2U, 4U};
    db_machine *machine = NULL;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, return_guest, ARRAY_COUNT(return_guest)) == DB_OK);
    for (size_t i = 0U; i < count; ++i)
        for (size_t l = 0U; l < ARRAY_COUNT(lengths); ++l) {
            uint8_t sink[4] = {UINT8_C(0xA5), UINT8_C(0xA5), UINT8_C(0xA5), UINT8_C(0xA5)};
            CHECK(db_read_memory(machine, addresses[i], sink, lengths[l]) == DB_INVALID_ARGUMENT);
            CHECK(sink[0] == 0xA5U && sink[1] == 0xA5U && sink[2] == 0xA5U && sink[3] == 0xA5U);
        }
    db_destroy(machine);
    return 0;
}

/* MOV.L @(3,PC),R0 ; JMP @R0 ; NOP (slot) and then target-sized filler: three instructions leave the pc at target. */
static int jump_to(const char *profile, uint32_t target, db_stop stop) {
    uint16_t guest[10] = {UINT16_C(0xD003), UINT16_C(0x402B), UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x0009),
                          UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x0009), 0U, 0U};
    db_machine *machine = NULL;
    db_run_result result;
    guest[8] = (uint16_t)(target & UINT32_C(0xFFFF));
    guest[9] = (uint16_t)(target >> 16U);
    CHECK(db_create(profile, &machine) == DB_OK);
    CHECK(load_words(machine, guest, ARRAY_COUNT(guest)) == DB_OK);
    CHECK(db_run(machine, 3U, &result) == DB_OK && result.retired == 3U && result.pc == target);
    for (unsigned again = 0U; again < 2U; ++again) {
        CHECK(save_machine(machine) == 0);
        CHECK(db_run(machine, 4U, &result) == DB_OK);
        if (result.stop != stop) report_stop(&result);
        CHECK(result.stop == stop && result.retired == 0U && result.cumulative_retired == 3U);
        CHECK(result.pc == target && result.opcode == 0U);
        CHECK(result.fault_address == (stop == DB_STOP_FETCH_FAULT ? target : 0U));
        CHECK(machine_unchanged(machine) == 1);
    }
    db_destroy(machine);
    return 0;
}

/* Hand-derived: the long literal at +16 is 0xAC010008, the alias view of image offset 8.
 *   +0  D003 R0 = 0xAC010008     +2 402B JMP @R0     +4 0009 slot NOP     +6 0009 skipped filler
 *   +8  E105 MOV #5,R1           +10 E207 MOV #7,R2  (5 retired, pc 0xAC01000C, all fetched through the alias)
 *   +12 D301 MOV.L @(1,PC),R3: literal at (0xAC01000C + 4) + 4 = 0xAC010014, the RAM long at +20 = 0x12348678
 *   +14 9501 MOV.W @(1,PC),R5: literal at 0xAC01000E + 4 + 2 = 0xAC010014, the word 0x8678, sign extended
 *   +16 literal 0x0008 0xAC01     +20 literal 0x8678 0x1234 */
static const uint16_t alias_guest[] = {
    UINT16_C(0xD003), UINT16_C(0x402B), UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0xE105), UINT16_C(0xE207),
    UINT16_C(0xD301), UINT16_C(0x9501), UINT16_C(0x0008), UINT16_C(0xAC01), UINT16_C(0x8678), UINT16_C(0x1234)
};

static const access_case alias_loads[] = {
    LD(UINT32_C(0xAC010000), 1U), LD(UINT32_C(0xAC010000), 2U), LD(UINT32_C(0xAC010000), 4U),
    LD(UINT32_C(0xACFFFFFC), 4U), LD(UINT32_C(0xAC000000), 4U), ALD(UINT32_C(0xAC010000), 4U),
    ALD(UINT32_C(0xAC010000), 1U)
};
static const access_case alias_stores[] = {
    ST(UINT32_C(0xAC010000), 1U, 0x5AU), ST(UINT32_C(0xAC010000), 2U, 0x5A5AU),
    ST(UINT32_C(0xAC010000), 4U, 0x5A5A5A5AU), ST(UINT32_C(0xACFFFFFC), 4U, 0x5A5A5A5AU),
    ST(UINT32_C(0xAC000000), 4U, 0x5A5A5A5AU), AST(UINT32_C(0xAC010000), 4U, 0x5A5A5A5AU),
    AST(UINT32_C(0xAC010000), 1U, 0x5AU)
};
#define NEIGHBOUR_PAIR(a) ST((a), 4U, 0x5A5A5A5AU), LD((a), 4U)
static const access_case alias_neighbours[] = {
    NEIGHBOUR_PAIR(UINT32_C(0xAD000000)), NEIGHBOUR_PAIR(UINT32_C(0xABFFFFFC)), NEIGHBOUR_PAIR(UINT32_C(0xA0000000)),
    NEIGHBOUR_PAIR(UINT32_C(0x0C010000)), NEIGHBOUR_PAIR(UINT32_C(0xBC010000))
};
static const uint32_t alias_observed[] = {
    UINT32_C(0xAC010000), UINT32_C(0xAC000000), UINT32_C(0xACFFFFFC), UINT32_C(0xAC010004), UINT32_C(0xAD000000)
};

static int group_alias(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot snapshot;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, alias_guest, ARRAY_COUNT(alias_guest)) == DB_OK);
    CHECK(db_run(machine, 5U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 5U);
    CHECK(result.pc == UINT32_C(0xAC01000C) && result.cumulative_retired == 5U);
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[0] == UINT32_C(0xAC010008) && snapshot.gpr[1] == 5U && snapshot.gpr[2] == 7U);
    CHECK(snapshot.pc == UINT32_C(0xAC01000C) && snapshot.pending_branch == 0U && snapshot.retired == 5U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U && result.pc == UINT32_C(0xAC01000E));
    CHECK(db_inspect(machine, &snapshot) == DB_OK && snapshot.gpr[3] == UINT32_C(0x12348678));
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U && result.pc == UINT32_C(0xAC010010));
    CHECK(db_inspect(machine, &snapshot) == DB_OK);
    CHECK(snapshot.gpr[5] == UINT32_C(0xFFFF8678) && snapshot.retired == 7U && snapshot.gpr[15] == UINT32_C(0x8CFFFFFC));
    uint8_t word[4];
    CHECK(db_read_memory(machine, UINT32_C(0x8C010014), word, sizeof(word)) == DB_OK);
    CHECK(word[0] == 0x78U && word[1] == 0x86U && word[2] == 0x34U && word[3] == 0x12U);
    db_destroy(machine);

    /* The scene profile has no alias: the same jump ends in a fetch fault at the alias address. */
    CHECK(jump_to("dreamcast-direct-load-scene", UINT32_C(0xAC010008), DB_STOP_FETCH_FAULT) == 0);

    CHECK(refuse_all(alias_loads, ARRAY_COUNT(alias_loads)) == 0);
    (void)puts("CONTROL alias-register-load refused");
    CHECK(refuse_all(alias_stores, ARRAY_COUNT(alias_stores)) == 0);
    (void)puts("CONTROL alias-store refused");
    /* Outside the alias: the area above, the area below, the uncached area itself and the other cached aliases. */
    CHECK(jump_to("dreamcast-direct-load-program", UINT32_C(0xAD000000), DB_STOP_FETCH_FAULT) == 0);
    CHECK(jump_to("dreamcast-direct-load-program", UINT32_C(0xABFFFFFE), DB_STOP_FETCH_FAULT) == 0);
    CHECK(jump_to("dreamcast-direct-load-program", UINT32_C(0xA0000000), DB_STOP_FETCH_FAULT) == 0);
    /* The last word of the alias reaches RAM, which holds zero there: an unsupported word, not a fault. */
    CHECK(jump_to("dreamcast-direct-load-program", UINT32_C(0xACFFFFFE), DB_STOP_UNSUPPORTED_OPCODE) == 0);
    CHECK(refuse_all(alias_neighbours, ARRAY_COUNT(alias_neighbours)) == 0);
    (void)puts("CONTROL alias-neighbour refused");
    CHECK(observer_refused(alias_observed, ARRAY_COUNT(alias_observed)) == 0);
    (void)puts("CONTROL observer-alias refused");
    return 0;
}

/* The accepted rows of the gate record's accept table, one store or load each. A load row gives the value in R3. */
typedef struct {
    access_case access;
    uint32_t r3, rate, pending;
    int inert;
} accept_row;

static const accept_row accept_rows[] = {
    {ST(A_SCSMR2, 2U, 0x0000U), 0U, 0U, 0U, 1},
    {ST(A_SCBRR2, 1U, 0x1AU), 0U, 26U, 0U, 0},
    {ST(A_SCSCR2, 2U, 0x0000U), 0U, 0U, 0U, 1},
    {ST(A_SCSCR2, 2U, 0x0030U), 0U, 0U, 0U, 0},
    {ST(A_SCFSR2, 2U, 0x0060U), 0U, 0U, 0U, 1},
    {ST(A_SCFSR2, 2U, 0x0000U), 0U, 0U, 0U, 1},
    {ST(A_SCFSR2, 2U, 0x0020U), 0U, 0U, 0U, 1},
    {ST(A_SCFCR2, 2U, 0x000CU), 0U, 0U, 0U, 0},
    {ST(A_SCFCR2, 2U, 0x0008U), 0U, 0U, 0U, 0},
    {ST(A_SCSPTR2, 2U, 0x0000U), 0U, 0U, 0U, 1},
    {ST(A_SCLSR2, 2U, 0x0000U), 0U, 0U, 0U, 1},
    {RST(A_SCFTDR2, 1U, 0x41U, ready_steps), 0U, 0U, 1U, 0},
    {RST(A_SCFTDR2, 1U, 0x180U, ready_steps), 0U, 0U, 1U, 0},
    {LD(A_SCFSR2, 2U), 0x60U, 0U, 0U, 1},
    {LD(A_SCLSR2, 2U), 0U, 0U, 0U, 1},
    {AST(A_CCR, 4U, 0x090DU), 0U, 0U, 0U, 1}
};

static const access_case ccr_values[] = {
    AST(A_CCR, 4U, 0x0000090CU), AST(A_CCR, 4U, 0x0000890DU), AST(A_CCR, 4U, 0x00000000U),
    AST(A_CCR, 4U, 0x0001090DU), AST(A_CCR, 4U, 0xFFFFFFFFU)
};
static const access_case ccr_from_p1[] = {ST(A_CCR, 4U, 0x090DU), RST(A_CCR, 4U, 0x090DU, ready_steps)};
static const access_case ccr_widths[] = {
    AST(A_CCR, 1U, 0x0DU), AST(A_CCR, 2U, 0x090DU), AST(UINT32_C(0xFF00001E), 2U, 0x090DU),
    AST(UINT32_C(0xFF00001D), 1U, 0x09U)
};
static const access_case ccr_reads[] = {
    ALD(A_CCR, 1U), ALD(A_CCR, 2U), ALD(A_CCR, 4U), LD(A_CCR, 1U), LD(A_CCR, 2U), LD(A_CCR, 4U)
};
/* Every width, as a store of zero and as a load, at an address next to a listed register. */
#define ALL_WIDTHS(a) ST((a), 1U, 0U), ST((a), 2U, 0U), ST((a), 4U, 0U), LD((a), 1U), LD((a), 2U), LD((a), 4U)
static const access_case serial_neighbours[] = {
    AST(UINT32_C(0xFF000018), 4U, 0x090DU), ALD(UINT32_C(0xFF000018), 4U),
    AST(UINT32_C(0xFF000020), 4U, 0x090DU), ALD(UINT32_C(0xFF000020), 4U),
    AST(UINT32_C(0xFF000024), 4U, 0x090DU), ALD(UINT32_C(0xFF000024), 4U),
    AST(UINT32_C(0x1F00001C), 4U, 0x090DU), ALD(UINT32_C(0x1F00001C), 4U),
    ALL_WIDTHS(UINT32_C(0xFFE80002)), ALL_WIDTHS(UINT32_C(0xFFE80014)), ALL_WIDTHS(UINT32_C(0xFFE8001C)),
    ALL_WIDTHS(UINT32_C(0xFFE80028)),
    RST(UINT32_C(0x1FE8000C), 1U, 0x41U, ready_steps), RLD(UINT32_C(0x1FE8000C), 1U, ready_steps),
    ST(UINT32_C(0x1FE80010), 2U, 0U), LD(UINT32_C(0x1FE80010), 2U),
    ST(UINT32_C(0x1FE80000), 2U, 0U), LD(UINT32_C(0x1FE80000), 2U)
};
static const access_case serial_widths[] = {
    ST(A_SCSMR2, 1U, 0U), ST(A_SCSMR2, 4U, 0U), ST(A_SCBRR2, 2U, 0x1AU), ST(A_SCBRR2, 4U, 0x1AU),
    ST(A_SCSCR2, 1U, 0U), ST(A_SCSCR2, 4U, 0U),
    RST(A_SCFTDR2, 2U, 0x41U, ready_steps), RST(A_SCFTDR2, 4U, 0x41U, ready_steps),
    ST(A_SCFSR2, 1U, 0U), ST(A_SCFSR2, 4U, 0U), LD(A_SCFSR2, 1U), LD(A_SCFSR2, 4U),
    ST(A_SCFCR2, 1U, 0x08U), ST(A_SCFCR2, 4U, 0x08U), ST(A_SCSPTR2, 1U, 0U), ST(A_SCSPTR2, 4U, 0U),
    ST(A_SCLSR2, 1U, 0U), ST(A_SCLSR2, 4U, 0U), LD(A_SCLSR2, 1U), LD(A_SCLSR2, 4U)
};
static const access_case serial_values[] = {
    ST(A_SCSMR2, 2U, 0x0001U), ST(A_SCSMR2, 2U, 0x0080U),
    ST(A_SCBRR2, 1U, 0x00U), ST(A_SCBRR2, 1U, 0x19U), ST(A_SCBRR2, 1U, 0x1BU), ST(A_SCBRR2, 1U, 0xFFU),
    ST(A_SCSCR2, 2U, 0x0020U), ST(A_SCSCR2, 2U, 0x0010U), ST(A_SCSCR2, 2U, 0x0038U), ST(A_SCSCR2, 2U, 0x0001U),
    ST(A_SCFSR2, 2U, 0x0040U), ST(A_SCFSR2, 2U, 0x0001U), ST(A_SCFSR2, 2U, 0x00FFU),
    ST(A_SCFCR2, 2U, 0x0004U), ST(A_SCFCR2, 2U, 0x000DU), ST(A_SCFCR2, 2U, 0x0000U),
    ST(A_SCSPTR2, 2U, 0x0001U), ST(A_SCSPTR2, 2U, 0x0080U), ST(A_SCLSR2, 2U, 0x0001U), ST(A_SCLSR2, 2U, 0x0002U)
};
static const access_case serial_reads[] = {
    LD(A_SCSMR2, 2U), LD(A_SCBRR2, 1U), LD(A_SCSCR2, 2U), LD(A_SCFTDR2, 1U), LD(A_SCFCR2, 2U), LD(A_SCSPTR2, 2U),
    RLD(A_SCFTDR2, 1U, ready_steps), RLD(A_SCSCR2, 2U, ready_steps), RLD(A_SCFCR2, 2U, ready_steps)
};
static const access_case transmit_disabled[] = {
    ST(A_SCFTDR2, 1U, 0x41U), RST(A_SCFTDR2, 1U, 0x41U, cleared_steps), RST(A_SCFTDR2, 1U, 0x41U, disabled_steps)
};
static const access_case fifo_reset[] = {RST(A_SCFTDR2, 1U, 0x41U, reset_steps)};
static const uint32_t device_observed[] = {
    A_CCR, A_SCSMR2, A_SCBRR2, A_SCSCR2, A_SCFTDR2, A_SCFSR2, A_SCFCR2, A_SCSPTR2, A_SCLSR2,
    UINT32_C(0xFF000018), UINT32_C(0xFF000020), UINT32_C(0xFFE80002), UINT32_C(0xFFE80014), UINT32_C(0xFFE8001C),
    UINT32_C(0xFFE80028), UINT32_C(0x1F00001C), UINT32_C(0x1FE8000C), UINT32_C(0x1FE80010)
};

static int group_registers(void) {
    for (size_t i = 0U; i < ARRAY_COUNT(accept_rows); ++i)
        CHECK(accepted(&accept_rows[i].access, accept_rows[i].r3, accept_rows[i].rate, accept_rows[i].pending,
                       accept_rows[i].inert) == 0);
    CHECK(refuse_all(ccr_values, ARRAY_COUNT(ccr_values)) == 0);
    (void)puts("CONTROL ccr-value refused");
    CHECK(refuse_all(ccr_from_p1, ARRAY_COUNT(ccr_from_p1)) == 0);
    (void)puts("CONTROL ccr-from-p1 refused");
    CHECK(refuse_all(ccr_widths, ARRAY_COUNT(ccr_widths)) == 0);
    (void)puts("CONTROL ccr-width refused");
    CHECK(refuse_all(ccr_reads, ARRAY_COUNT(ccr_reads)) == 0);
    (void)puts("CONTROL ccr-read refused");
    CHECK(refuse_all(serial_neighbours, ARRAY_COUNT(serial_neighbours)) == 0);
    (void)puts("CONTROL serial-neighbour refused");
    CHECK(refuse_all(serial_widths, ARRAY_COUNT(serial_widths)) == 0);
    (void)puts("CONTROL serial-width refused");
    CHECK(refuse_all(serial_values, ARRAY_COUNT(serial_values)) == 0);
    (void)puts("CONTROL serial-value refused");
    CHECK(refuse_all(serial_reads, ARRAY_COUNT(serial_reads)) == 0);
    (void)puts("CONTROL serial-read refused");
    CHECK(refuse_all(transmit_disabled, ARRAY_COUNT(transmit_disabled)) == 0);
    (void)puts("CONTROL transmit-disabled refused");
    CHECK(refuse_all(fifo_reset, ARRAY_COUNT(fifo_reset)) == 0);
    (void)puts("CONTROL fifo-reset refused");
    CHECK(observer_refused(device_observed, ARRAY_COUNT(device_observed)) == 0);
    (void)puts("CONTROL observer-serial refused");
    return 0;
}

/* Original unrolled writer, 17 bytes. Word offsets and values are hand assembled; the pool starts at +84.
 *   +0 D114 R1 = 0xFFE8000C (SCFTDR2, pool +84)  +2 D415 R4 = 0xFFE80008 (SCSCR2, +88)  +4 D615 R6 = 0xFFE80018 (+92)
 *   +6 E530 R5 = 0x30     +8 E708 R7 = 8    +10 2451 MOV.W R5,@R4 (SCSCR2 = 0x0030)   +12 2671 MOV.W R7,@R6 (SCFCR2 = 8)
 * That is 7 setup instructions. Then for each byte k from 1: MOV #byte,R3 and MOV.B R3,@R1 (2130), so the store of byte k
 * is retired instruction 7 + 2k, and after r >= 7 retired the number of captured bytes is (r - 7) / 2 rounded down. */
static const uint8_t writer_bytes[17] = {
    UINT8_C(0x44), UINT8_C(0x72), UINT8_C(0x65), UINT8_C(0x61), UINT8_C(0x6D), UINT8_C(0x00), UINT8_C(0x80),
    UINT8_C(0xFF), UINT8_C(0x7F), UINT8_C(0x0D), UINT8_C(0x0A), UINT8_C(0x01), UINT8_C(0xFE), UINT8_C(0x20),
    UINT8_C(0x5A), UINT8_C(0xA5), UINT8_C(0x33)
};

static size_t build_writer(uint16_t *words) {
    static const uint16_t setup[7] = {
        UINT16_C(0xD114), UINT16_C(0xD415), UINT16_C(0xD615), UINT16_C(0xE530), UINT16_C(0xE708), UINT16_C(0x2451),
        UINT16_C(0x2671)
    };
    static const uint16_t pool[6] = {
        UINT16_C(0x000C), UINT16_C(0xFFE8), UINT16_C(0x0008), UINT16_C(0xFFE8), UINT16_C(0x0018), UINT16_C(0xFFE8)
    };
    size_t n = 0U;
    for (size_t i = 0U; i < ARRAY_COUNT(setup); ++i) words[n++] = setup[i];
    for (size_t k = 0U; k < ARRAY_COUNT(writer_bytes); ++k) {
        words[n++] = (uint16_t)(UINT16_C(0xE300) | writer_bytes[k]);
        words[n++] = UINT16_C(0x2130);
    }
    words[n++] = UINT16_C(0x0009); /* +82 pad */
    for (size_t i = 0U; i < ARRAY_COUNT(pool); ++i) words[n++] = pool[i];
    return n;
}

/* Original loop writer of 4,097 bytes. +0..+12 as the writer above with pool +28, +32, +36 (D106 D407 D607), then
 *   +14 D206 R2 = 4097 (pool +40)   +16 2130 MOV.B R3,@R1   +18 7301 ADD #1,R3   +20 4210 DT R2
 *   +22 8BFB BF to +16 (22 + 4 - 10)   +24 0009 NOP
 * Setup and the counter are 8 instructions; iteration k is retired instructions 8 + 4(k - 1) + 1 to 8 + 4k with the store
 * first. Byte k is the low byte of k - 1. */
static const uint16_t loop_guest[] = {
    UINT16_C(0xD106), UINT16_C(0xD407), UINT16_C(0xD607), UINT16_C(0xE530), UINT16_C(0xE708), UINT16_C(0x2451),
    UINT16_C(0x2671), UINT16_C(0xD206), UINT16_C(0x2130), UINT16_C(0x7301), UINT16_C(0x4210), UINT16_C(0x8BFB),
    UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x000C), UINT16_C(0xFFE8), UINT16_C(0x0008), UINT16_C(0xFFE8),
    UINT16_C(0x0018), UINT16_C(0xFFE8), UINT16_C(0x1001), UINT16_C(0x0000)
};

static int snap_is(const db_serial_snapshot *s, uint32_t copied, uint32_t pending, uint32_t rate, uint64_t start,
                   uint64_t end) {
    return s->copied == copied && s->pending == pending && s->bit_rate_register == rate &&
        s->start_offset == start && s->end_offset == end;
}

static int same_serial_snapshot(const db_serial_snapshot *a, const db_serial_snapshot *b) {
    return snap_is(a, b->copied, b->pending, b->bit_rate_register, b->start_offset, b->end_offset);
}

static int run_exactly(db_machine *machine, uint32_t count) {
    db_run_result result;
    CHECK(db_run(machine, count, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) report_stop(&result);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == count);
    return 0;
}

static int query_serial(db_machine *machine, db_serial_snapshot *snap) {
    CHECK(db_drain_serial(machine, NULL, 0U, snap) == DB_OK);
    return 0;
}

/* The argument and profile refusals leave the destination, the output and the machine as they were. */
static int drain_refusal(db_machine *machine, int pass_machine, uint8_t *destination, size_t capacity, int pass_out,
                         db_status expected) {
    uint8_t sink[8];
    db_serial_snapshot out = {1U, 2U, 3U, 4U, 5U};
    db_serial_snapshot before;
    (void)memset(sink, 0xA5, sizeof(sink));
    (void)memcpy(&before, &out, sizeof(out));
    CHECK(save_machine(machine) == 0);
    CHECK(db_drain_serial(pass_machine != 0 ? machine : NULL, destination != NULL ? sink : NULL, capacity,
                          pass_out != 0 ? &out : NULL) == expected);
    CHECK(same_serial_snapshot(&out, &before));
    for (size_t i = 0U; i < sizeof(sink); ++i) CHECK(sink[i] == 0xA5U);
    CHECK(machine_unchanged(machine) == 1);
    return 0;
}

static int group_drain(void) {
    uint16_t words[64];
    uint8_t dest[32];
    uint8_t collected[32];
    db_serial_snapshot snap;
    db_snapshot whole, split;
    const size_t word_count = build_writer(words);
    CHECK(word_count == 48U);

    db_machine *machine = NULL;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, words, word_count) == DB_OK);
    CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, 0U, 0U, 0U));
    CHECK(run_exactly(machine, 7U) == 0 && query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, 0U, 0U, 0U));
    CHECK(run_exactly(machine, 2U) == 0 && query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 1U, 0U, 0U, 1U));
    CHECK(run_exactly(machine, 1U) == 0 && query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 1U, 0U, 0U, 1U));
    CHECK(run_exactly(machine, 1U) == 0 && query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 2U, 0U, 0U, 2U));
    CHECK(run_exactly(machine, 10U) == 0 && query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 7U, 0U, 0U, 7U));
    (void)memset(dest, 0xA5, sizeof(dest));
    CHECK(db_drain_serial(machine, dest, 1U, &snap) == DB_OK && snap_is(&snap, 1U, 6U, 0U, 0U, 7U));
    CHECK(dest[0] == 0x44U && dest[1] == 0xA5U);
    CHECK(run_exactly(machine, 20U) == 0 && query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 16U, 0U, 1U, 17U));
    (void)memset(dest, 0xA5, sizeof(dest));
    CHECK(db_drain_serial(machine, dest, 15U, &snap) == DB_OK && snap_is(&snap, 15U, 1U, 0U, 1U, 17U));
    CHECK(memcmp(dest, &writer_bytes[1], 15U) == 0 && dest[15] == 0xA5U);
    (void)memset(dest, 0xA5, sizeof(dest));
    CHECK(db_drain_serial(machine, dest, sizeof(dest), &snap) == DB_OK && snap_is(&snap, 1U, 0U, 0U, 16U, 17U));
    CHECK(dest[0] == 0x33U && dest[1] == 0xA5U);
    CHECK(db_drain_serial(machine, dest, sizeof(dest), &snap) == DB_OK && snap_is(&snap, 0U, 0U, 0U, 17U, 17U));
    CHECK(db_inspect(machine, &whole) == DB_OK);
    CHECK(whole.gpr[3] == 0x33U && whole.pc == UINT32_C(0x8C010052) && whole.retired == 41U);
    db_destroy(machine);

    /* Drain timing does not change guest-visible state or the captured bytes: one instruction at a time, drained at once. */
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, words, word_count) == DB_OK);
    size_t total = 0U;
    for (unsigned step = 0U; step < 41U; ++step) {
        CHECK(run_exactly(machine, 1U) == 0);
        CHECK(db_drain_serial(machine, &collected[total], 3U, &snap) == DB_OK && snap.pending == 0U);
        total += snap.copied;
    }
    CHECK(total == 17U && memcmp(collected, writer_bytes, 17U) == 0);
    CHECK(db_inspect(machine, &split) == DB_OK && same_snapshot(&split, &whole) == 1);
    db_destroy(machine);

    /* A bit rate store is reported and survives drains; reset clears it with everything else. */
    {
        const access_case rate_store = ST(A_SCBRR2, 1U, 0x1AU);
        guest_image g;
        build_access(&g, &rate_store);
        CHECK(start_access(&machine, &g) == 0 && run_exactly(machine, 1U) == 0);
        CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, 26U, 0U, 0U));
        CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, 26U, 0U, 0U));
        CHECK(db_reset(machine) == DB_OK && query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, 0U, 0U, 0U));
        db_destroy(machine);
    }

    /* Reset, a successful load and a refused load. */
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, words, word_count) == DB_OK);
    CHECK(run_exactly(machine, 21U) == 0 && query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 7U, 0U, 0U, 7U));
    CHECK(db_reset(machine) == DB_OK && query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, 0U, 0U, 0U));
    CHECK(run_exactly(machine, 9U) == 0 && query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 1U, 0U, 0U, 1U));
    CHECK(run_exactly(machine, 12U) == 0 && query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 7U, 0U, 0U, 7U));
    CHECK(db_drain_serial(machine, dest, 2U, &snap) == DB_OK && snap_is(&snap, 2U, 5U, 0U, 0U, 7U));
    db_serial_snapshot kept;
    CHECK(query_serial(machine, &kept) == 0 && snap_is(&kept, 0U, 5U, 0U, 2U, 7U));
    CHECK(save_machine(machine) == 0);
    CHECK(db_load(machine, big, 65538U, UINT32_C(0x8C010000), UINT32_C(0x8C010000)) == DB_INVALID_ARGUMENT);
    CHECK(machine_unchanged(machine) == 1);
    CHECK(query_serial(machine, &snap) == 0 && same_serial_snapshot(&snap, &kept));
    CHECK(load_words(machine, words, word_count) == DB_OK);
    CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, 0U, 0U, 0U));
    db_destroy(machine);

    /* Arguments. */
    {
        db_machine *unloaded = NULL;
        uint8_t buffer[8];
        CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
        CHECK(db_create("dreamcast-direct-load-program", &unloaded) == DB_OK);
        CHECK(load_words(machine, return_guest, ARRAY_COUNT(return_guest)) == DB_OK);
        CHECK(drain_refusal(machine, 0, buffer, 4U, 1, DB_INVALID_ARGUMENT) == 0);
        CHECK(drain_refusal(machine, 1, buffer, 4U, 0, DB_INVALID_ARGUMENT) == 0);
        CHECK(drain_refusal(machine, 1, NULL, 4U, 1, DB_INVALID_ARGUMENT) == 0);
        CHECK(drain_refusal(unloaded, 1, buffer, 4U, 1, DB_INVALID_ARGUMENT) == 0);
        CHECK(drain_refusal(unloaded, 1, NULL, 0U, 1, DB_INVALID_ARGUMENT) == 0);
        db_destroy(unloaded);
        db_destroy(machine);
        (void)puts("CONTROL drain-invalid refused");
    }
    static const char *const older[] = {"dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"};
    for (size_t i = 0U; i < ARRAY_COUNT(older); ++i) {
        uint8_t buffer[8];
        CHECK(db_create(older[i], &machine) == DB_OK);
        CHECK(drain_refusal(machine, 1, buffer, 4U, 1, DB_UNSUPPORTED) == 0);
        CHECK(drain_refusal(machine, 1, NULL, 0U, 1, DB_UNSUPPORTED) == 0);
        CHECK(load_words(machine, return_guest, ARRAY_COUNT(return_guest)) == DB_OK);
        CHECK(drain_refusal(machine, 1, buffer, 4U, 1, DB_UNSUPPORTED) == 0);
        CHECK(drain_refusal(machine, 1, NULL, 0U, 1, DB_UNSUPPORTED) == 0);
        db_destroy(machine);
    }
    (void)puts("CONTROL drain-other-profile refused");

    /* A guest that writes 4,097 bytes: the store of the last byte needs a full buffer and stops without retiring. */
    static uint8_t everything[4097];
    db_run_result result;
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, loop_guest, ARRAY_COUNT(loop_guest)) == DB_OK);
    CHECK(db_run(machine, 20000U, &result) == DB_OK);
    if (result.stop != DB_STOP_SERIAL_FULL) report_stop(&result);
    CHECK(result.stop == DB_STOP_SERIAL_FULL && result.retired == 16392U && result.cumulative_retired == 16392U);
    CHECK(result.pc == UINT32_C(0x8C010010) && result.opcode == UINT16_C(0x2130));
    CHECK(result.fault_address == A_SCFTDR2);
    CHECK(db_inspect(machine, &whole) == DB_OK);
    CHECK(whole.gpr[1] == A_SCFTDR2 && whole.gpr[2] == 1U && whole.gpr[3] == 4096U && whole.t == 0U);
    CHECK(whole.retired == 16392U && whole.pc == UINT32_C(0x8C010010) && whole.pending_branch == 0U);
    CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 4096U, 0U, 0U, 4096U));
    for (unsigned again = 0U; again < 2U; ++again) {
        CHECK(save_machine(machine) == 0);
        CHECK(db_run(machine, 4U, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_SERIAL_FULL && result.retired == 0U && result.cumulative_retired == 16392U);
        CHECK(result.pc == UINT32_C(0x8C010010) && result.fault_address == A_SCFTDR2);
        CHECK(machine_unchanged(machine) == 1);
    }
    CHECK(db_drain_serial(machine, everything, 4096U, &snap) == DB_OK && snap_is(&snap, 4096U, 0U, 0U, 0U, 4096U));
    CHECK(db_run(machine, 5U, &result) == DB_OK && result.stop == DB_STOP_BUDGET && result.retired == 5U);
    CHECK(result.cumulative_retired == 16397U && result.pc == UINT32_C(0x8C01001A));
    CHECK(db_inspect(machine, &whole) == DB_OK);
    CHECK(whole.gpr[2] == 0U && whole.gpr[3] == 4097U && whole.t == 1U);
    CHECK(db_drain_serial(machine, &everything[4096], 8U, &snap) == DB_OK && snap_is(&snap, 1U, 0U, 0U, 4096U, 4097U));
    unsigned wrong = 0U;
    for (size_t i = 0U; i < sizeof(everything); ++i) wrong += everything[i] != (uint8_t)(i & 255U);
    CHECK(wrong == 0U && everything[4096] == 0U);
    db_destroy(machine);
    (void)puts("CONTROL serial-full stopped");
    return 0;
}

/* ---- splits, reset and two instances on original 15-byte guests, and the older profiles ----
 * Both guests are original and hand assembled. Each stores the one accepted bit rate (26), opens capture and writes 15 bytes through the
 * serial registers, then returns to the declared exit address. Words, by byte offset (R4 holds SCBRR2, 0xFFE80004):
 *   +0  D413 MOV.L @(19,PC),R4   literal at (0 + 4) + 4 * 19 = +80, the long 0xFFE80004
 *   +2  E0rr MOV #rate,R0        +4  8040 MOV.B R0,@(0,R4)   SCBRR2 = rate        (retired instruction 3)
 *   +6  E030 MOV #0x30,R0        +8  8142 MOV.W R0,@(2,R4)   SCSCR2 at R4 + 4 = 0x0030 (transmit and receive enable)
 *   +10 E008 MOV #8,R0           +12 814A MOV.W R0,@(10,R4)  SCFCR2 at R4 + 20 = 0x0008 (FIFO reset released)
 * That is 7 setup instructions. Then for each byte k from 0 to 14, at +14 + 4k and +16 + 4k:
 *   E0bb MOV #byte,R0            8048 MOV.B R0,@(8,R4)       SCFTDR2 at R4 + 8 = 0xFFE8000C
 * so the store of byte k is retired instruction 7 + 2k + 2 = 9 + 2k, and after r retired the captured count is
 * (r - 7) / 2 rounded down for 9 <= r, at most 15, and 0 before. Then the tail at +74, +76 and +78:
 *   E0F0 MOV #-16,R0             402B JMP @R0                0009 NOP (slot)
 * 7 + 30 + 3 = 40 retired in all; the jump and its slot leave the pc at 0xFFFFFFF0, so run(40) is BUDGET there and the
 * next call is the return. The long literal 0xFFE80004 sits at +80 (words 0x0004, 0xFFE8). */
#define MESSAGE_BYTES 15U
#define MESSAGE_RETIRED 40U
#define RATE_A 26U
#define RATE_B 26U /* the accept table admits exactly 0x1A at SCBRR2, so both guests write 26 */
static const uint8_t message_a[MESSAGE_BYTES] = {
    UINT8_C(0x44), UINT8_C(0x72), UINT8_C(0x65), UINT8_C(0x61), UINT8_C(0x6D), UINT8_C(0x00), UINT8_C(0x80),
    UINT8_C(0xFF), UINT8_C(0x7F), UINT8_C(0x0D), UINT8_C(0x0A), UINT8_C(0x01), UINT8_C(0xFE), UINT8_C(0x20),
    UINT8_C(0x5A)
};
static const uint8_t message_b[MESSAGE_BYTES] = {
    UINT8_C(0x42), UINT8_C(0x6C), UINT8_C(0x61), UINT8_C(0x73), UINT8_C(0x74), UINT8_C(0xA5), UINT8_C(0x5A),
    UINT8_C(0x00), UINT8_C(0xFF), UINT8_C(0x01), UINT8_C(0x7E), UINT8_C(0x80), UINT8_C(0x0A), UINT8_C(0x0D),
    UINT8_C(0x21)
};

static size_t build_message(uint16_t *words, const uint8_t *bytes, uint16_t rate) {
    size_t n = 0U;
    words[n++] = UINT16_C(0xD413);
    words[n++] = (uint16_t)(UINT16_C(0xE000) | rate);
    words[n++] = UINT16_C(0x8040);
    words[n++] = UINT16_C(0xE030);
    words[n++] = UINT16_C(0x8142);
    words[n++] = UINT16_C(0xE008);
    words[n++] = UINT16_C(0x814A);
    for (size_t k = 0U; k < MESSAGE_BYTES; ++k) {
        words[n++] = (uint16_t)(UINT16_C(0xE000) | bytes[k]);
        words[n++] = UINT16_C(0x8048);
    }
    words[n++] = UINT16_C(0xE0F0);
    words[n++] = UINT16_C(0x402B);
    words[n++] = UINT16_C(0x0009);
    words[n++] = UINT16_C(0x0004);
    words[n++] = UINT16_C(0xFFE8);
    return n;
}

/* The hand formula: captured bytes after r retired, and the bit rate register once its store (instruction 3) retired. */
static uint32_t visible_after(uint32_t r) {
    const uint32_t count = r < 9U ? 0U : (r - 7U) / 2U;
    return count > 15U ? 15U : count;
}

static uint32_t rate_after(uint32_t r, uint32_t rate) {
    return r >= 3U ? rate : 0U;
}

/* The final machine state of either guest at 0xFFFFFFF0: R0 = -16, R4 = SCBRR2, the declared stack, nothing pending. */
static int check_message_final(const db_snapshot *s) {
    for (unsigned i = 0U; i < 15U; ++i) {
        const uint32_t expected = i == 0U ? UINT32_C(0xFFFFFFF0) : i == 4U ? UINT32_C(0xFFE80004) : 0U;
        CHECK(s->gpr[i] == expected);
    }
    CHECK(s->gpr[15] == UINT32_C(0x8CFFFFFC) && s->pc == UINT32_C(0xFFFFFFF0));
    CHECK(s->retired == MESSAGE_RETIRED && s->t == 0U && s->pending_branch == 0U);
    return 0;
}

/* After 40 retired: the return, then the rest of the bytes drained in one call. drained bytes are already in got. */
static int finish_message(db_machine *machine, uint8_t *got, size_t drained, const uint8_t *message, uint32_t rate) {
    db_serial_snapshot snap;
    db_run_result result;
    CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 15U - (uint32_t)drained, rate, drained, 15U));
    CHECK(db_run(machine, 5U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_PROGRAM_RETURN && result.retired == 0U && result.cumulative_retired == 40U);
    CHECK(result.pc == UINT32_C(0xFFFFFFF0));
    CHECK(db_drain_serial(machine, &got[drained], 32U, &snap) == DB_OK);
    CHECK(snap_is(&snap, 15U - (uint32_t)drained, 0U, rate, drained, 15U));
    CHECK(memcmp(got, message, MESSAGE_BYTES) == 0);
    CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, rate, 15U, 15U));
    return 0;
}

static int split_case(unsigned first, unsigned limit) {
    uint16_t words[48];
    uint8_t got[32];
    db_machine *machine = NULL;
    db_run_result result;
    db_serial_snapshot snap;
    db_snapshot snapshot;
    (void)memset(got, 0xA5, sizeof(got));
    const size_t count = build_message(words, message_a, RATE_A);
    CHECK(count == 42U);
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, words, count) == DB_OK);
    CHECK(db_run(machine, first, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == first && result.cumulative_retired == first);
    CHECK(query_serial(machine, &snap) == 0);
    CHECK(snap_is(&snap, 0U, visible_after(first), rate_after(first, RATE_A), 0U, visible_after(first)));
    size_t drained = 0U;
    if (limit != 0U) {
        const uint32_t held = visible_after(first);
        const uint32_t take = held < limit ? held : limit;
        CHECK(db_drain_serial(machine, got, limit, &snap) == DB_OK);
        CHECK(snap_is(&snap, take, held - take, rate_after(first, RATE_A), 0U, held));
        CHECK(memcmp(got, message_a, take) == 0);
        drained = take;
    }
    if (first < MESSAGE_RETIRED) {
        CHECK(db_run(machine, MESSAGE_RETIRED - first, &result) == DB_OK);
        CHECK(result.stop == DB_STOP_BUDGET && result.retired == MESSAGE_RETIRED - first);
        CHECK(result.cumulative_retired == MESSAGE_RETIRED);
    }
    CHECK(result.pc == UINT32_C(0xFFFFFFF0));
    CHECK(db_inspect(machine, &snapshot) == DB_OK && check_message_final(&snapshot) == 0);
    CHECK(finish_message(machine, got, drained, message_a, RATE_A) == 0);
    db_destroy(machine);
    return 0;
}

static int group_splits(void) {
    static const unsigned limits[] = {0U, 1U, 15U};
    uint16_t words[48];
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot whole;
    const size_t count = build_message(words, message_a, RATE_A);
    CHECK(count == 42U);
    /* The whole run: 40 retired reach the sentinel, the next call is the return, 15 bytes in order. */
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, words, count) == DB_OK);
    CHECK(db_run(machine, 1000U, &result) == DB_OK);
    CHECK(result.stop == DB_STOP_PROGRAM_RETURN && result.retired == 40U && result.pc == UINT32_C(0xFFFFFFF0));
    CHECK(db_inspect(machine, &whole) == DB_OK && check_message_final(&whole) == 0);
    db_destroy(machine);
    /* Every split k of the budget, each with no drain, a drain of at most 1 byte and a drain of at most 15 bytes. */
    for (unsigned first = 1U; first <= MESSAGE_RETIRED; ++first)
        for (size_t p = 0U; p < ARRAY_COUNT(limits); ++p) CHECK(split_case(first, limits[p]) == 0);
    return 0;
}

typedef struct {
    db_machine *machine;
    uint16_t words[48];
    size_t count;
    const uint8_t *message;
    uint32_t rate, retired;
} instance;

static int start_instance(instance *inst, const uint8_t *message, uint16_t rate) {
    inst->message = message;
    inst->rate = rate;
    inst->retired = 0U;
    inst->count = build_message(inst->words, message, rate);
    CHECK(db_create("dreamcast-direct-load-program", &inst->machine) == DB_OK);
    CHECK(load_words(inst->machine, inst->words, inst->count) == DB_OK);
    return 0;
}

static int check_instance(instance *inst) {
    db_serial_snapshot snap;
    const uint32_t held = visible_after(inst->retired);
    CHECK(query_serial(inst->machine, &snap) == 0);
    CHECK(snap_is(&snap, 0U, held, rate_after(inst->retired, inst->rate), 0U, held));
    return 0;
}

static int step_instance(instance *inst, uint32_t slice) {
    const uint32_t n = inst->retired + slice > MESSAGE_RETIRED ? MESSAGE_RETIRED - inst->retired : slice;
    if (n == 0U) return 0;
    CHECK(run_exactly(inst->machine, n) == 0);
    inst->retired += n;
    return check_instance(inst);
}

/* Two instances, different guests and bit rates, in alternating slices of 3 and 7. With reset_at nonzero the first
 * instance is reset once, as soon as it has retired at least that many, and the second must not notice. */
static int two_instances(uint32_t reset_at) {
    instance a, b;
    uint8_t got[32];
    db_snapshot alone, after;
    db_serial_snapshot before_b, now_b;
    int reset_done = 0;
    CHECK(start_instance(&a, message_a, RATE_A) == 0);
    CHECK(start_instance(&b, message_b, RATE_B) == 0);
    while (a.retired < MESSAGE_RETIRED || b.retired < MESSAGE_RETIRED) {
        CHECK(step_instance(&a, 3U) == 0);
        CHECK(step_instance(&b, 7U) == 0);
        if (reset_at != 0U && reset_done == 0 && a.retired >= reset_at) {
            CHECK(query_serial(b.machine, &before_b) == 0 && db_inspect(b.machine, &alone) == DB_OK);
            CHECK(db_reset(a.machine) == DB_OK);
            a.retired = 0U;
            CHECK(check_instance(&a) == 0);
            CHECK(query_serial(b.machine, &now_b) == 0 && same_serial_snapshot(&before_b, &now_b));
            CHECK(db_inspect(b.machine, &after) == DB_OK && same_snapshot(&alone, &after) == 1);
            reset_done = 1;
        }
    }
    CHECK(reset_at == 0U || reset_done == 1);
    CHECK(db_inspect(a.machine, &after) == DB_OK && check_message_final(&after) == 0);
    CHECK(db_inspect(b.machine, &after) == DB_OK && check_message_final(&after) == 0);
    (void)memset(got, 0xA5, sizeof(got));
    CHECK(finish_message(a.machine, got, 0U, message_a, RATE_A) == 0);
    (void)memset(got, 0xA5, sizeof(got));
    CHECK(finish_message(b.machine, got, 0U, message_b, RATE_B) == 0);
    db_destroy(a.machine);
    db_destroy(b.machine);
    return 0;
}

/* Every new path in the older profiles: a store to SCFTDR2, SCSMR2 and CCR, a load of SCFSR2, a jump into the alias. */
static const access_case serial_old_cases[] = {
    ST(A_SCFTDR2, 1U, 0x41U), ST(A_SCSMR2, 1U, 0x00U), ST(A_CCR, 4U, 0x0909U), LD(A_SCFSR2, 2U)
};

/* The diagnostic profile has no PC-relative load and boots with R15 = 0x8C0100FC, the last long word of its 256-byte
 * window, so a guest there fetches its address from a literal stored in that last long word:
 *   +0 60F3 MOV R15,R0   +2 6102 MOV.L @R0,R1 (R1 = the literal at +252)   +4 the access   +6 0009 NOP
 * Two instructions retire before the access, which sits at 0x8C010004. */
static int refused_diagnostic(const access_case *c) {
    uint16_t words[128];
    db_machine *machine = NULL;
    db_run_result result;
    (void)memset(words, 0, sizeof(words));
    words[0] = UINT16_C(0x60F3);
    words[1] = UINT16_C(0x6102);
    words[2] = (uint16_t)((c->is_load != 0 ? UINT16_C(0x6310) : UINT16_C(0x2130)) | (c->width >> 1U));
    words[3] = UINT16_C(0x0009);
    words[126] = (uint16_t)(c->address & UINT32_C(0xFFFF));
    words[127] = (uint16_t)(c->address >> 16U);
    CHECK(db_create("dreamcast-direct-load-diagnostic", &machine) == DB_OK);
    CHECK(load_words(machine, words, ARRAY_COUNT(words)) == DB_OK);
    CHECK(db_run(machine, 2U, &result) == DB_OK);
    if (result.stop != DB_STOP_BUDGET) report_stop(&result);
    CHECK(result.stop == DB_STOP_BUDGET && result.retired == 2U && result.pc == UINT32_C(0x8C010004));
    for (unsigned again = 0U; again < 2U; ++again) {
        CHECK(save_machine(machine) == 0);
        CHECK(db_run(machine, 4U, &result) == DB_OK);
        if (result.stop != (c->is_load != 0 ? DB_STOP_LOAD_FAULT : DB_STOP_STORE_FAULT)) report_stop(&result);
        CHECK(result.stop == (c->is_load != 0 ? DB_STOP_LOAD_FAULT : DB_STOP_STORE_FAULT));
        CHECK(result.retired == 0U && result.cumulative_retired == 2U && result.pc == UINT32_C(0x8C010004));
        CHECK(result.opcode == words[2] && result.fault_address == c->address);
        CHECK(machine_unchanged(machine) == 1);
    }
    db_destroy(machine);
    return 0;
}

/* The same jump into the alias from the diagnostic profile: MOV R15,R0 ; MOV.L @R0,R0 ; JMP @R0 ; NOP, four retired. */
static int jump_diagnostic(void) {
    uint16_t words[128];
    db_machine *machine = NULL;
    db_run_result result;
    (void)memset(words, 0, sizeof(words));
    words[0] = UINT16_C(0x60F3);
    words[1] = UINT16_C(0x6002);
    words[2] = UINT16_C(0x402B);
    words[3] = UINT16_C(0x0009);
    words[126] = UINT16_C(0x0008);
    words[127] = UINT16_C(0xAC01);
    CHECK(db_create("dreamcast-direct-load-diagnostic", &machine) == DB_OK);
    CHECK(load_words(machine, words, ARRAY_COUNT(words)) == DB_OK);
    CHECK(db_run(machine, 4U, &result) == DB_OK && result.retired == 4U && result.pc == UINT32_C(0xAC010008));
    for (unsigned again = 0U; again < 2U; ++again) {
        CHECK(save_machine(machine) == 0);
        CHECK(db_run(machine, 4U, &result) == DB_OK);
        if (result.stop != DB_STOP_FETCH_FAULT) report_stop(&result);
        CHECK(result.stop == DB_STOP_FETCH_FAULT && result.retired == 0U && result.cumulative_retired == 4U);
        CHECK(result.pc == UINT32_C(0xAC010008) && result.fault_address == UINT32_C(0xAC010008));
        CHECK(machine_unchanged(machine) == 1);
    }
    db_destroy(machine);
    return 0;
}

static int group_reset_isolation(void) {
    uint16_t words[48];
    uint8_t got[32];
    db_machine *machine = NULL;
    db_serial_snapshot snap, kept;
    db_snapshot snapshot;
    db_run_result result;
    const size_t count = build_message(words, message_a, RATE_A);
    CHECK(count == 42U);

    /* Reset after 20 retired: by the formula (20 - 7) / 2 = 6 bytes are held; a drain of 2 moves the offsets. */
    (void)memset(got, 0xA5, sizeof(got));
    CHECK(db_create("dreamcast-direct-load-program", &machine) == DB_OK);
    CHECK(load_words(machine, words, count) == DB_OK);
    CHECK(run_exactly(machine, 20U) == 0);
    CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 6U, 26U, 0U, 6U));
    CHECK(db_drain_serial(machine, got, 2U, &snap) == DB_OK && snap_is(&snap, 2U, 4U, 26U, 0U, 6U));
    CHECK(memcmp(got, message_a, 2U) == 0);
    CHECK(db_reset(machine) == DB_OK);
    CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, 0U, 0U, 0U));
    CHECK(db_inspect(machine, &snapshot) == DB_OK && snapshot.retired == 0U && snapshot.pc == UINT32_C(0x8C010000));
    CHECK(run_exactly(machine, 40U) == 0);
    (void)memset(got, 0xA5, sizeof(got));
    CHECK(finish_message(machine, got, 0U, message_a, RATE_A) == 0);
    /* A reset after the whole run clears the drained offsets too and the rerun gives the same bytes. */
    CHECK(db_reset(machine) == DB_OK);
    CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, 0U, 0U, 0U));
    CHECK(run_exactly(machine, 40U) == 0);
    (void)memset(got, 0xA5, sizeof(got));
    CHECK(finish_message(machine, got, 0U, message_a, RATE_A) == 0);

    /* A successful load clears the buffer, a refused load keeps it. */
    CHECK(db_reset(machine) == DB_OK && run_exactly(machine, 20U) == 0);
    CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 6U, 26U, 0U, 6U));
    CHECK(load_words(machine, words, count) == DB_OK);
    CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, 0U, 0U, 0U));
    CHECK(run_exactly(machine, 20U) == 0);
    CHECK(db_drain_serial(machine, got, 2U, &snap) == DB_OK && snap_is(&snap, 2U, 4U, 26U, 0U, 6U));
    CHECK(query_serial(machine, &kept) == 0 && snap_is(&kept, 0U, 4U, 26U, 2U, 6U));
    CHECK(save_machine(machine) == 0);
    CHECK(db_load(machine, big, 65538U, UINT32_C(0x8C010000), UINT32_C(0x8C010000)) == DB_INVALID_ARGUMENT);
    CHECK(machine_unchanged(machine) == 1);
    CHECK(query_serial(machine, &snap) == 0 && same_serial_snapshot(&snap, &kept));
    {
        uint16_t other[48];
        const size_t other_count = build_message(other, message_b, RATE_B);
        CHECK(load_words(machine, other, other_count) == DB_OK);
        CHECK(query_serial(machine, &snap) == 0 && snap_is(&snap, 0U, 0U, 0U, 0U, 0U));
        CHECK(run_exactly(machine, 40U) == 0);
        (void)memset(got, 0xA5, sizeof(got));
        CHECK(finish_message(machine, got, 0U, message_b, RATE_B) == 0);
    }
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.stop == DB_STOP_PROGRAM_RETURN);
    db_destroy(machine);

    /* Two instances in alternating slices, then again with the first reset in the middle. */
    CHECK(two_instances(0U) == 0);
    CHECK(two_instances(20U) == 0);

    /* The diagnostic and scene profiles refuse every new path with the old fault and change nothing. */
    static const char *const older[] = {"dreamcast-direct-load-scene", "dreamcast-direct-load-diagnostic"};
    for (size_t p = 0U; p < ARRAY_COUNT(older); ++p) {
        access_profile = older[p];
        for (size_t i = 0U; i < ARRAY_COUNT(serial_old_cases); ++i)
            CHECK((p == 0U ? refused(&serial_old_cases[i]) : refused_diagnostic(&serial_old_cases[i])) == 0);
        access_profile = "dreamcast-direct-load-program";
        uint8_t buffer[8];
        CHECK(db_create(older[p], &machine) == DB_OK);
        CHECK(load_words(machine, return_guest, ARRAY_COUNT(return_guest)) == DB_OK);
        CHECK(drain_refusal(machine, 1, buffer, 4U, 1, DB_UNSUPPORTED) == 0);
        db_destroy(machine);
    }
    (void)puts("CONTROL serial-old-profiles refused");
    CHECK(jump_to(older[0], UINT32_C(0xAC010008), DB_STOP_FETCH_FAULT) == 0);
    CHECK(jump_diagnostic() == 0);
    (void)puts("CONTROL alias-old-profiles refused");
    return 0;
}

/* The four pinned float rows: 784 words decode in the program and scene profiles and none in the diagnostic profile. */
static int group_float_tracer(void) {
    static const pattern float_rows[] = {{0xF0FF, 0x406A}, {0xF00F, 0xF008}, {0xF00F, 0xF00A}, {0xF00F, 0xF000}};
    db_machine *program = NULL, *scene = NULL, *diagnostic = NULL;
    CHECK(db_create("dreamcast-direct-load-program", &program) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-scene", &scene) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-diagnostic", &diagnostic) == DB_OK);
    unsigned program_count = 0U, scene_count = 0U, diagnostic_count = 0U, leaked = 0U;
    for (uint32_t word = 0U; word <= UINT32_C(0xFFFF); ++word) {
        const int is_float = in_patterns(float_rows, ARRAY_COUNT(float_rows), word);
        if (!is_float) continue;
        program_count += program->decode[word] != 0U;
        scene_count += scene->decode[word] != 0U;
        diagnostic_count += diagnostic->decode[word] != 0U;
        if (diagnostic->decode[word] != 0U) ++leaked;
    }
    CHECK(program_count == 784U && scene_count == 784U && diagnostic_count == 0U && leaked == 0U);
    db_destroy(program);
    db_destroy(scene);
    db_destroy(diagnostic);
    return 0;
}

/* The seven pinned move rows: 1282 words decode in the program and scene profiles and none in the diagnostic profile. */
static int group_float_moves(void) {
    static const pattern move_rows[] = {{0xF00F, 0xF00C}, {0xF00F, 0xF009}, {0xF00F, 0xF00B}, {0xF00F, 0xF006},
                                        {0xF00F, 0xF007}, {0xFFFF, 0xFBFD}, {0xFFFF, 0xF3FD}};
    db_machine *program = NULL, *scene = NULL, *diagnostic = NULL;
    CHECK(db_create("dreamcast-direct-load-program", &program) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-scene", &scene) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-diagnostic", &diagnostic) == DB_OK);
    unsigned program_count = 0U, scene_count = 0U, diagnostic_count = 0U;
    for (uint32_t word = 0U; word <= UINT32_C(0xFFFF); ++word) {
        if (!in_patterns(move_rows, ARRAY_COUNT(move_rows), word)) continue;
        program_count += program->decode[word] != 0U;
        scene_count += scene->decode[word] != 0U;
        diagnostic_count += diagnostic->decode[word] != 0U;
    }
    CHECK(program_count == 1282U && scene_count == 1282U && diagnostic_count == 0U);
    db_destroy(program);
    db_destroy(scene);
    db_destroy(diagnostic);
    return 0;
}

/* The five pinned breadth rows of batch A (FCMP, FSTS and FLDS, FLOAT and FTRC, FNEG and FABS, FLDI0 and FLDI1):
 * 512 + 4 * 32 = 640 words decode in the program and scene profiles and none in the diagnostic profile. */
static int group_float_breadth_a(void) {
    static const pattern breadth_rows[] = {{0xF00E, 0xF004}, {0xF0EF, 0xF00D}, {0xF0EF, 0xF02D}, {0xF0EF, 0xF04D},
                                           {0xF0EF, 0xF08D}};
    db_machine *program = NULL, *scene = NULL, *diagnostic = NULL;
    CHECK(db_create("dreamcast-direct-load-program", &program) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-scene", &scene) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-diagnostic", &diagnostic) == DB_OK);
    unsigned program_count = 0U, scene_count = 0U, diagnostic_count = 0U;
    for (uint32_t word = 0U; word <= UINT32_C(0xFFFF); ++word) {
        if (!in_patterns(breadth_rows, ARRAY_COUNT(breadth_rows), word)) continue;
        program_count += program->decode[word] != 0U;
        scene_count += scene->decode[word] != 0U;
        diagnostic_count += diagnostic->decode[word] != 0U;
    }
    CHECK(program_count == 640U && scene_count == 640U && diagnostic_count == 0U);
    db_destroy(program);
    db_destroy(scene);
    db_destroy(diagnostic);
    return 0;
}

/* The two pinned breadth rows of batch B (FDIV and FSQRT): 256 + 16 = 272 words decode in the program and scene profiles
 * and none in the diagnostic profile. */
static int group_float_breadth_b(void) {
    static const pattern breadth_rows[] = {{0xF00F, 0xF003}, {0xF0FF, 0xF06D}};
    db_machine *program = NULL, *scene = NULL, *diagnostic = NULL;
    CHECK(db_create("dreamcast-direct-load-program", &program) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-scene", &scene) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-diagnostic", &diagnostic) == DB_OK);
    unsigned program_count = 0U, scene_count = 0U, diagnostic_count = 0U;
    for (uint32_t word = 0U; word <= UINT32_C(0xFFFF); ++word) {
        if (!in_patterns(breadth_rows, ARRAY_COUNT(breadth_rows), word)) continue;
        program_count += program->decode[word] != 0U;
        scene_count += scene->decode[word] != 0U;
        diagnostic_count += diagnostic->decode[word] != 0U;
    }
    CHECK(program_count == 272U && scene_count == 272U && diagnostic_count == 0U);
    db_destroy(program);
    db_destroy(scene);
    db_destroy(diagnostic);
    return 0;
}

/* The pinned breadth row of batch C (FMAC): 256 words decode in the program and scene profiles and none in the
 * diagnostic profile. */
static int group_float_breadth_c(void) {
    static const pattern breadth_rows[] = {{0xF00F, 0xF00E}};
    db_machine *program = NULL, *scene = NULL, *diagnostic = NULL;
    CHECK(db_create("dreamcast-direct-load-program", &program) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-scene", &scene) == DB_OK);
    CHECK(db_create("dreamcast-direct-load-diagnostic", &diagnostic) == DB_OK);
    unsigned program_count = 0U, scene_count = 0U, diagnostic_count = 0U;
    for (uint32_t word = 0U; word <= UINT32_C(0xFFFF); ++word) {
        if (!in_patterns(breadth_rows, ARRAY_COUNT(breadth_rows), word)) continue;
        program_count += program->decode[word] != 0U;
        scene_count += scene->decode[word] != 0U;
        diagnostic_count += diagnostic->decode[word] != 0U;
    }
    CHECK(program_count == 256U && scene_count == 256U && diagnostic_count == 0U);
    db_destroy(program);
    db_destroy(scene);
    db_destroy(diagnostic);
    return 0;
}

static const struct {
    const char *name;
    int (*run)(void);
} groups[] = {
    {"boot", group_boot}, {"exit", group_exit}, {"forms-registers", group_forms_registers},
    {"forms-memory-branch", group_forms_memory_branch}, {"slots", group_slots}, {"decode-sets", group_decode_sets}, {"float-tracer", group_float_tracer}, {"float-moves", group_float_moves}, {"float-breadth-a", group_float_breadth_a}, {"float-breadth-b", group_float_breadth_b}, {"float-breadth-c", group_float_breadth_c},
    {"breadth-b1-tracer", group_b1_tracer}, {"breadth-b1", group_breadth_b1},
    {"breadth-b2", group_breadth_b2}, {"breadth-b3", group_breadth_b3},
    {"breadth-b4", group_breadth_b4}, {"breadth-b5", group_breadth_b5},
    {"breadth-b6", group_breadth_b6},
    {"breadth-b7", group_breadth_b7},
    {"breadth-b8", group_breadth_b8},
    {"breadth-b9", group_breadth_b9},
    {"alias", group_alias}, {"registers", group_registers}, {"drain", group_drain},
    {"splits", group_splits}, {"reset-isolation", group_reset_isolation},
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
        (void)puts("PASS: serial_capture transmit capture, the program profile, its exit stop and its refusals hold through the public API");
    return 0;
}
