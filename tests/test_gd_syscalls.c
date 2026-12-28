#include "db_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "gd_syscalls:%d: %s\n", __LINE__, #condition); \
        exit(EXIT_FAILURE); \
    } \
} while (0)

#define PARAMS (DB_PROGRAM_ENTRY + 0x100U)
#define RAM_END (DB_SCENE_RAM_BASE + DB_SCENE_RAM_SIZE)
#define GD_VECTOR 0xBCU
#define WRONG_CONTROL "CONTROL planted wrong GD result rejected"
#define INCOMPLETE_CONTROL "CONTROL incomplete GD groups rejected"
#define POLLING_CONTROL "CONTROL queued GD request stayed pending at budget stop"
#define LAYOUT_CONTROL "CONTROL malformed GD layouts rejected with previous layout intact"
#define READER_CONTROL "CONTROL GD reader failures preserved the entire destination"
#define MISSING_CONTROL "CONTROL missing GD guest call rejected"
#define STATUS (PARAMS + 0x20U)
#define DESTINATION (PARAMS + 0x100U)

static const db_disc_layout sample_layout = {
    3U, {{1U, 0U, 32U, 1U}, {3U, 100U, 50U, 0U}, {5U, 45000U, 32U, 1U}}
};

static unsigned cases;

static uint8_t *ram(db_machine *machine, uint32_t address) {
    return machine->scene_ram + (address & 0xFFFFFFU);
}

static void put_word(db_machine *machine, uint32_t address, uint32_t value) {
    uint8_t *p = ram(machine, address);
    for (unsigned i = 0; i < 4U; ++i) {
        p[i] = (uint8_t)value;
        value >>= 8U;
    }
}

static uint32_t word(db_machine *machine, uint32_t address) {
    return load_u32(ram(machine, address));
}

static db_sector_status unused_reader(void *context, uint32_t lba, db_sector_form form,
                                     uint8_t *output, size_t capacity) {
    (void)context;
    (void)lba;
    (void)form;
    (void)output;
    (void)capacity;
    REQUIRE(0);
    return DB_SECTOR_IO_ERROR;
}

static db_machine *make_machine(const char *profile) {
    static const uint8_t stub[] = {0x0B, 0x41, 0x09, 0x00}; /* jsr @r1; nop */
    db_machine *machine = NULL;
    REQUIRE(db_create(profile, &machine) == DB_OK);
    REQUIRE(db_load(machine, stub, sizeof(stub), DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) == DB_OK);
    return machine;
}

static void prepare_call(db_machine *machine, uint32_t sentinel, uint32_t super, uint32_t function,
                         uint32_t arg1, uint32_t arg2) {
    machine->state.pc = DB_PROGRAM_ENTRY;
    machine->state.pending_branch = 0U;
    machine->state.t = 1U;
    machine->pr = 0U;
    for (unsigned i = 0; i < 16U; ++i) machine->state.gpr[i] = 0xC0010000U + i;
    machine->state.gpr[1] = sentinel;
    machine->state.gpr[4] = arg1;
    machine->state.gpr[5] = arg2;
    machine->state.gpr[6] = super;
    machine->state.gpr[7] = function;
}

static db_run_result run(db_machine *machine, uint32_t budget) {
    db_run_result result;
    REQUIRE(db_run(machine, budget, &result) == DB_OK);
    return result;
}

static db_run_result probe(db_machine *machine, unsigned vector, uint32_t super, uint32_t function,
                           uint32_t arg1, uint32_t arg2) {
    prepare_call(machine, word(machine, vector), super, function, arg1, arg2);
    uint32_t before[16];
    memcpy(before, machine->state.gpr, sizeof(before));
    const db_run_result result = run(machine, 3U);
    REQUIRE(memcmp(before + 1, machine->state.gpr + 1, 14U * sizeof(before[0])) == 0);
    REQUIRE(machine->state.t == 1U && machine->pr == DB_PROGRAM_ENTRY + 4U);
    return result;
}

static int called(db_machine *machine, db_run_result result, uint32_t expected) {
    return result.stop == DB_STOP_BUDGET && result.retired == 3U &&
           machine->state.pc == DB_PROGRAM_ENTRY + 4U && machine->state.gpr[0] == expected;
}

static void call(db_machine *machine, uint32_t function, uint32_t arg1, uint32_t arg2, uint32_t expected) {
    const db_run_result result = probe(machine, GD_VECTOR, 0U, function, arg1, arg2);
    REQUIRE(called(machine, result, expected));
    ++cases;
}

static void stopped(db_run_result result, uint32_t address, uint32_t function) {
    REQUIRE(result.stop == DB_STOP_BIOS_VECTOR && result.retired == 2U);
    REQUIRE(result.fault_address == address && result.opcode == (uint16_t)function);
}

static unsigned vector_matrix(db_machine *machine) {
    static const unsigned vectors[] = {0xB0U, 0xB4U, 0xB8U, 0xBCU, 0xC0U, 0xE0U};
    static const uint32_t supers[] = {0U, UINT32_MAX, 1U};
    static const unsigned supported[] = {0U, 1U, 2U, 3U, 4U, 10U};
    unsigned probes = 0U;
    for (unsigned v = 0; v < sizeof(vectors) / sizeof(vectors[0]); ++v) {
        for (unsigned s = 0; s < sizeof(supers) / sizeof(supers[0]); ++s) {
            for (unsigned function = 0; function < 16U; ++function) {
                int is_supported = 0;
                for (unsigned i = 0; i < sizeof(supported) / sizeof(supported[0]); ++i)
                    if (vectors[v] == GD_VECTOR && supers[s] == 0U && function == supported[i])
                        is_supported = 1;
                put_word(machine, PARAMS, 1U);
                const uint32_t arg1 = function == 0U ? 24U : (function < 3U ? 0U : PARAMS);
                const db_run_result result = probe(machine, vectors[v], supers[s], function, arg1, 0U);
                if (is_supported) REQUIRE(called(machine, result, 0U));
                else stopped(result, 0xFFFFFF00U | vectors[v], function);
                ++probes;
            }
        }
    }
    stopped(probe(machine, GD_VECTOR, 0U, 0x12345678U, 0U, 0U), 0xFFFFFFBCU, 0x12345678U);
    ++cases;
    return probes;
}

static void mode_get(db_machine *machine, uint32_t part, uint32_t type, uint32_t bytes) {
    put_word(machine, PARAMS, 1U);
    call(machine, 10U, PARAMS, 0U, 0U);
    REQUIRE(word(machine, PARAMS) == 1U && word(machine, PARAMS + 4U) == part &&
            word(machine, PARAMS + 8U) == type && word(machine, PARAMS + 12U) == bytes);
}

static void status_and_mode(db_machine *machine) {
    static const db_disc_layout layout = {1U, {{1U, 0U, 32U, 1U}}};
    call(machine, 4U, PARAMS, 0U, 0U);
    REQUIRE(word(machine, PARAMS) == 7U && word(machine, PARAMS + 4U) == 0U);
    REQUIRE(db_set_sector_reader(machine, unused_reader, NULL, &layout) == DB_OK);
    const uint32_t forms[] = {0x0C000000U, 0x8C000000U, 0xAC000000U};
    for (unsigned i = 0; i < sizeof(forms) / sizeof(forms[0]); ++i) {
        call(machine, 4U, forms[i] | (PARAMS & 0xFFFFFFU), 0U, 0U);
        REQUIRE(word(machine, PARAMS) == 2U && word(machine, PARAMS + 4U) == 0x80U);
    }
    put_word(machine, RAM_END - 4U, 0x12345678U);
    call(machine, 4U, RAM_END - 4U, 0U, UINT32_MAX);
    call(machine, 4U, RAM_END, 0U, UINT32_MAX);
    call(machine, 4U, UINT32_MAX - 3U, 0U, UINT32_MAX);
    REQUIRE(word(machine, RAM_END - 4U) == 0x12345678U);
    mode_get(machine, 0x2000U, 0U, 2048U);
    const uint32_t parts[] = {0x2000U, 0x1000U, 0U};
    const uint32_t sizes[] = {2048U, 2352U, UINT32_MAX};
    const uint32_t types[] = {0U, 1024U, 1U};
    uint32_t part = 0x2000U, size = 2048U, type = 0U;
    for (unsigned p = 0; p < 3U; ++p) {
        for (unsigned s = 0; s < 3U; ++s) {
            for (unsigned t = 0; t < 3U; ++t) {
                const int valid = p < 2U && s == p && t < 2U;
                put_word(machine, PARAMS, 0U);
                put_word(machine, PARAMS + 4U, parts[p]);
                put_word(machine, PARAMS + 8U, types[t]);
                put_word(machine, PARAMS + 12U, sizes[s]);
                call(machine, 10U, PARAMS, 0U, valid ? 0U : UINT32_MAX);
                if (valid) {
                    part = parts[p];
                    type = types[t];
                    size = sizes[s];
                }
                mode_get(machine, part, type, size);
            }
        }
    }
    put_word(machine, PARAMS, 2U);
    call(machine, 10U, PARAMS, 0U, UINT32_MAX);
    call(machine, 3U, 0U, 0U, 0U);
    REQUIRE(machine->gd.ready == 1U && machine->gd.next_id == 1U);
    mode_get(machine, 0x2000U, 0U, 2048U);
    const db_run_result result = probe(machine, GD_VECTOR, 0U, 4U, PARAMS, 0U);
    REQUIRE(called(machine, result, 0U) && !called(machine, result, 1U));
    (void)puts(WRONG_CONTROL);
}

static void boundaries(db_machine *machine) {
    prepare_call(machine, word(machine, GD_VECTOR), 0U, 4U, PARAMS, 0U);
    const uint64_t start = machine->state.retired;
    for (unsigned i = 0; i < 3U; ++i) {
        const db_run_result result = run(machine, 1U);
        REQUIRE(result.stop == DB_STOP_BUDGET && result.retired == 1U);
    }
    REQUIRE(machine->state.retired - start == 3U && machine->state.pc == DB_PROGRAM_ENTRY + 4U);
    REQUIRE(machine->state.gpr[0] == 0U && word(machine, PARAMS) == 2U);
    machine->state.pc = word(machine, GD_VECTOR);
    machine->state.pending_branch = 1U;
    const db_run_result pending = run(machine, 1U);
    REQUIRE(pending.stop == DB_STOP_FETCH_FAULT && pending.retired == 0U);
    db_machine *program = make_machine(DB_PROGRAM_PROFILE_ID);
    REQUIRE(word(program, GD_VECTOR) == 0U);
    program->state.pc = 0xFFFFFFBCU;
    const db_run_result non_disc = run(program, 1U);
    REQUIRE(non_disc.stop == DB_STOP_FETCH_FAULT && non_disc.retired == 0U);
    db_destroy(program);
    ++cases;
}

static void check_request(db_machine *machine, uint32_t id, uint32_t result, uint32_t error, uint32_t size) {
    for (unsigned i = 0U; i < 4U; ++i) put_word(machine, STATUS + i * 4U, UINT32_MAX);
    call(machine, 1U, id, STATUS, result);
    REQUIRE(word(machine, STATUS) == error && word(machine, STATUS + 4U) == 0U);
    REQUIRE(word(machine, STATUS + 8U) == size && word(machine, STATUS + 12U) == 0U);
}

static void queue_toc(db_machine *machine, uint32_t id, uint32_t area, uint32_t destination) {
    put_word(machine, PARAMS, area);
    put_word(machine, PARAMS + 4U, destination);
    call(machine, 0U, 19U, PARAMS, id);
}

static void check_toc(db_machine *machine, const db_disc_layout *layout, uint32_t area) {
    uint32_t expected[102];
    for (unsigned i = 0U; i < 102U; ++i) expected[i] = UINT32_MAX;
    for (unsigned i = 0U; i < layout->track_count; ++i) {
        const db_disc_track track = layout->tracks[i];
        if ((track.start_lba < 45000U ? 0U : 1U) != area) continue;
        const uint32_t high = (track.data ? 0x41000000U : 0x01000000U);
        expected[track.number - 1U] = high + track.start_lba + 150U;
        if (expected[99] == UINT32_MAX) expected[99] = high + track.number * 65536U;
        expected[100] = high + track.number * 65536U;
        expected[101] = high + track.start_lba + track.sector_count + 150U;
    }
    for (unsigned i = 0U; i < 102U; ++i)
        REQUIRE(word(machine, DESTINATION + i * 4U) == expected[i]);
}

static void request_lifecycle(db_machine *machine) {
    REQUIRE(db_set_sector_reader(machine, unused_reader, NULL, &sample_layout) == DB_OK);
    call(machine, 0U, 24U, 0U, 0U);
    call(machine, 3U, 0U, 0U, 0U);
    call(machine, 0U, 19U, RAM_END - 4U, 0U);
    call(machine, 0U, 24U, 0U, 1U);
    for (unsigned command = 0U; command < 64U; ++command)
        if (command != 16U && command != 19U && command != 24U)
            stopped(probe(machine, GD_VECTOR, 0U, 0U, command, 0U), 0xFFFFFFBCU, 0U);
    check_request(machine, 2U, 0U, 0U, 0U);
    check_request(machine, 1U, 1U, 0U, 0U);
    call(machine, 0U, 24U, 0U, 0U);

    /* jsr @r1; nop; bra back to jsr; nop */
    uint8_t *stub = ram(machine, DB_PROGRAM_ENTRY + 4U);
    const uint8_t branch[] = {0xFC, 0xAF, 0x09, 0x00};
    memcpy(stub, branch, sizeof(branch));
    prepare_call(machine, word(machine, GD_VECTOR), 0U, 1U, 1U, STATUS);
    const db_run_result polling = run(machine, 253U);
    REQUIRE(polling.stop == DB_STOP_BUDGET && polling.retired == 253U && machine->state.gpr[0] == 1U);
    memset(stub, 0, sizeof(branch));
    (void)puts(POLLING_CONTROL);

    call(machine, 2U, 0U, 0U, 0U);
    call(machine, 0U, 24U, 0U, 0U);
    call(machine, 1U, 1U, RAM_END - 4U, UINT32_MAX);
    check_request(machine, 1U, 2U, 0U, 0U);
    check_request(machine, 1U, 0U, 0U, 0U);
    call(machine, 0U, 24U, 0U, 2U);
    REQUIRE(db_set_sector_reader(machine, unused_reader, NULL, &sample_layout) == DB_OK);
    check_request(machine, 2U, 0U, 0U, 0U);
    call(machine, 3U, 0U, 0U, 0U);
    call(machine, 0U, 24U, 0U, 1U);
    REQUIRE(db_set_sector_reader(machine, NULL, NULL, NULL) == DB_OK);
    check_request(machine, 1U, 0U, 0U, 0U);
    call(machine, 3U, 0U, 0U, 0U);
    queue_toc(machine, 1U, 0U, DESTINATION);
    call(machine, 2U, 0U, 0U, 0U);
    check_request(machine, 1U, UINT32_MAX, 6U, 0U);
    check_request(machine, 1U, 0U, 0U, 0U);
}

static void toc_cases(db_machine *machine) {
    static const db_disc_layout layouts[] = {
        {1U, {{1U, 0U, 32U, 1U}}},
        {2U, {{1U, 0U, 32U, 0U}, {4U, 32U, 8U, 1U}}},
        {3U, {{1U, 0U, 32U, 1U}, {3U, 44999U, 1U, 0U}, {5U, 45000U, 32U, 1U}}}
    };
    for (unsigned i = 0U; i < sizeof(layouts) / sizeof(layouts[0]); ++i) {
        REQUIRE(db_set_sector_reader(machine, unused_reader, NULL, &layouts[i]) == DB_OK);
        call(machine, 3U, 0U, 0U, 0U);
        put_word(machine, DESTINATION - 4U, 0xAABBCCDDU);
        put_word(machine, DESTINATION + 408U, 0xDDCCBBAAU);
        for (unsigned area = 0U; area <= 1U; ++area) {
            const unsigned id = area + 1U;
            queue_toc(machine, id, area, DESTINATION);
            check_request(machine, id, 1U, 0U, 0U);
            call(machine, 2U, 0U, 0U, 0U);
            call(machine, 2U, 0U, 0U, 0U);
            check_request(machine, id, 2U, 0U, 408U);
            check_toc(machine, &layouts[i], area);
            REQUIRE(word(machine, DESTINATION - 4U) == 0xAABBCCDDU);
            REQUIRE(word(machine, DESTINATION + 408U) == 0xDDCCBBAAU);
        }
    }

    put_word(machine, RAM_END - 4U, 0xDEADBEEFU);
    queue_toc(machine, 3U, 0U, RAM_END - 4U);
    call(machine, 2U, 0U, 0U, 0U);
    check_request(machine, 3U, UINT32_MAX, 2U, 0U);
    REQUIRE(word(machine, RAM_END - 4U) == 0xDEADBEEFU);
    queue_toc(machine, 4U, 2U, DESTINATION);
    call(machine, 2U, 0U, 0U, 0U);
    check_request(machine, 4U, UINT32_MAX, 2U, 0U);
    check_toc(machine, &layouts[2], 1U);

    db_disc_layout invalid = layouts[2];
    invalid.tracks[1].number = 1U;
    REQUIRE(db_set_sector_reader(machine, unused_reader, NULL, &invalid) == DB_INVALID_ARGUMENT);
    invalid = layouts[2];
    invalid.tracks[1].start_lba = 31U;
    REQUIRE(db_set_sector_reader(machine, unused_reader, NULL, &invalid) == DB_INVALID_ARGUMENT);
    invalid.track_count = 100U;
    REQUIRE(db_set_sector_reader(machine, unused_reader, NULL, &invalid) == DB_INVALID_ARGUMENT);
    queue_toc(machine, 5U, 0U, DESTINATION);
    call(machine, 2U, 0U, 0U, 0U);
    check_request(machine, 5U, 2U, 0U, 408U);
    check_toc(machine, &layouts[2], 0U);
    (void)puts(LAYOUT_CONTROL);
}

typedef struct {
    unsigned count, fail_at;
    uint32_t lbas[16];
    db_sector_form forms[16];
    db_sector_status failure;
    int raw_available;
    db_machine *nested;
} sector_log;

static uint8_t sector_byte(uint32_t lba, size_t offset) {
    return (uint8_t)((lba * 17U) ^ (offset + offset / 256U));
}

static db_sector_status read_sector(void *context, uint32_t lba, db_sector_form form,
                                   uint8_t *output, size_t capacity) {
    sector_log *log = context;
    REQUIRE(log->count < 16U);
    log->lbas[log->count] = lba;
    log->forms[log->count] = form;
    ++log->count;
    if (log->nested != NULL)
        REQUIRE(db_set_sector_reader(log->nested, NULL, NULL, NULL) == DB_INVALID_ARGUMENT);
    if (log->count == log->fail_at) return log->failure;
    if (form == DB_SECTOR_RAW_2352 && !log->raw_available) return DB_SECTOR_NO_RAW;
    REQUIRE(capacity == (form == DB_SECTOR_RAW_2352 ? 2352U : 2048U));
    for (size_t i = 0U; i < capacity; ++i) output[i] = sector_byte(lba, i);
    return DB_SECTOR_OK;
}

static void pio_request(db_machine *machine, uint32_t id, uint32_t fad, uint32_t count,
                        uint32_t destination, uint32_t is_test, uint32_t bytes, uint32_t error) {
    const uint32_t params[] = {fad, count, destination, is_test};
    for (unsigned i = 0U; i < 4U; ++i) put_word(machine, PARAMS + i * 4U, params[i]);
    call(machine, 0U, 16U, PARAMS, id);
    check_request(machine, id, 1U, 0U, 0U);
    call(machine, 2U, 0U, 0U, 0U);
    call(machine, 1U, id, RAM_END - 4U, UINT32_MAX);
    check_request(machine, id, error == 0U ? 2U : UINT32_MAX, error, bytes);
    check_request(machine, id, 0U, 0U, 0U);
}

static void expect_sectors(db_machine *machine, const sector_log *log, uint32_t destination,
                           uint32_t lba, unsigned count, db_sector_form form) {
    REQUIRE(log->count == count);
    const unsigned bytes = form == DB_SECTOR_RAW_2352 ? 2352U : 2048U;
    for (unsigned i = 0U; i < count; ++i) {
        REQUIRE(log->lbas[i] == lba + i && log->forms[i] == form);
        for (unsigned j = 0U; j < bytes; ++j)
            REQUIRE(ram(machine, destination)[i * bytes + j] == sector_byte(lba + i, j));
    }
}

static void pio_cases(db_machine *machine) {
    sector_log log = {0};
    log.raw_available = 1;
    REQUIRE(db_set_sector_reader(machine, read_sector, &log, &sample_layout) == DB_OK);
    call(machine, 3U, 0U, 0U, 0U);
    call(machine, 0U, 16U, RAM_END - 12U, 0U);
    uint32_t id = 1U;
    for (unsigned raw = 0U; raw <= 1U; ++raw) {
        const uint32_t bytes = raw ? 2352U : 2048U;
        const db_sector_form form = raw ? DB_SECTOR_RAW_2352 : DB_SECTOR_USER_2048;
        put_word(machine, PARAMS, 0U);
        put_word(machine, PARAMS + 4U, raw ? 0x1000U : 0x2000U);
        put_word(machine, PARAMS + 8U, 0U);
        put_word(machine, PARAMS + 12U, bytes);
        call(machine, 10U, PARAMS, 0U, 0U);
        const uint32_t addresses[] = {0x0C020000U, 0x8C020000U, 0xAC020000U};
        for (unsigned i = 0U; i < 3U; ++i) {
            log.count = 0U;
            const uint32_t count = i == 1U ? 16U : 1U;
            pio_request(machine, id++, 152U, count, addresses[i], 0U, count * bytes, 0U);
            expect_sectors(machine, &log, addresses[i], 2U, count, form);
        }
        log.count = 0U;
        pio_request(machine, id++, 150U, 1U, RAM_END - bytes, 0U, bytes, 0U);
        expect_sectors(machine, &log, RAM_END - bytes, 0U, 1U, form);
    }

    static const struct { uint32_t fad, count, destination, test, error; } rejected[] = {
        {150U, 0U, DESTINATION, 0U, 2U}, {150U, 17U, DESTINATION, 0U, 2U},
        {150U, UINT32_MAX, DESTINATION, 0U, 2U}, {150U, 1U, DESTINATION, 1U, 1U},
        {149U, 1U, DESTINATION, 0U, 2U}, {150U, 1U, RAM_END - 2351U, 0U, 2U},
        {150U, 1U, UINT32_MAX - 1U, 0U, 2U}, {182U, 1U, DESTINATION, 0U, 2U},
        {181U, 2U, DESTINATION, 0U, 2U}, {250U, 1U, DESTINATION, 0U, 3U},
        {UINT32_MAX, 16U, DESTINATION, 0U, 2U}, {UINT32_MAX - 15U, 16U, DESTINATION, 0U, 2U}
    };
    log.count = 0U;
    memset(ram(machine, DESTINATION), 0xC5, 37632U);
    for (unsigned i = 0U; i < sizeof(rejected) / sizeof(rejected[0]); ++i) {
        pio_request(machine, id++, rejected[i].fad, rejected[i].count, rejected[i].destination,
                    rejected[i].test, 0U, rejected[i].error);
        REQUIRE(log.count == 0U);
    }
    log.raw_available = 0;
    pio_request(machine, id++, 150U, 1U, DESTINATION, 0U, 0U, 4U);
    REQUIRE(log.count == 1U);
    log.raw_available = 1;
    static const db_sector_status failures[] = {
        DB_SECTOR_OUT_OF_RANGE, DB_SECTOR_NOT_DATA, DB_SECTOR_NO_RAW, DB_SECTOR_IO_ERROR,
        DB_SECTOR_INVALID_ARGUMENT, (db_sector_status)99
    };
    static const uint32_t errors[] = {2U, 3U, 4U, 5U, 5U, 5U};
    const unsigned positions[] = {1U, 8U, 16U};
    for (unsigned i = 0U; i < sizeof(failures) / sizeof(failures[0]); ++i) {
        log.failure = failures[i];
        for (unsigned position = 0U; position < 3U; ++position) {
            log.count = 0U;
            log.fail_at = positions[position];
            pio_request(machine, id++, 150U, 16U, DESTINATION, 0U, 0U, errors[i]);
            REQUIRE(log.count == log.fail_at);
            for (unsigned byte = 0U; byte < 37632U; ++byte)
                REQUIRE(ram(machine, DESTINATION)[byte] == 0xC5U);
        }
    }
    (void)puts(READER_CONTROL);
    log.count = log.fail_at = 0U;
    log.nested = machine;
    pio_request(machine, id, 150U, 1U, DESTINATION, 0U, 2352U, 0U);
    expect_sectors(machine, &log, DESTINATION, 0U, 1U, DB_SECTOR_RAW_2352);
    REQUIRE(machine->gd.read == read_sector && machine->gd.context == &log &&
            machine->gd.layout.track_count == sample_layout.track_count && machine->gd.in_reader == 0U);

    prepare_call(machine, word(machine, GD_VECTOR), 0U, 4U, PARAMS, 0U);
    machine->state.pc = DB_PROGRAM_EXIT;
    const db_run_result missing = run(machine, 3U);
    REQUIRE(missing.stop == DB_STOP_PROGRAM_RETURN && missing.retired == 0U);
    REQUIRE(machine->state.gpr[0] == 0xC0010000U && !called(machine, missing, 0U));
    (void)puts(MISSING_CONTROL);
    REQUIRE(db_set_sector_reader(machine, NULL, NULL, NULL) == DB_OK);
}

static void drive_lifecycle(db_machine *machine) {
    REQUIRE(db_set_sector_reader(machine, unused_reader, NULL, &sample_layout) == DB_OK);
    call(machine, 3U, 0U, 0U, 0U);
    call(machine, 0U, 24U, 0U, 1U);
    put_word(machine, GD_VECTOR, 0U);
    REQUIRE(db_reset(machine) == DB_OK && word(machine, GD_VECTOR) == 0xFFFFFFBCU);
    check_request(machine, 1U, 0U, 0U, 0U);
    call(machine, 4U, PARAMS, 0U, 0U);
    REQUIRE(word(machine, PARAMS) == 2U && word(machine, PARAMS + 4U) == 0x80U);

    put_word(machine, GD_VECTOR, 0U);
    static const uint8_t stub[] = {0x0B, 0x41, 0x09, 0x00};
    REQUIRE(db_load(machine, stub, sizeof(stub), DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) == DB_OK);
    REQUIRE(word(machine, GD_VECTOR) == 0xFFFFFFBCU);
    call(machine, 3U, 0U, 0U, 0U);
    queue_toc(machine, 1U, 1U, DESTINATION);
    db_machine *other = make_machine(DB_DISC_PROFILE_ID);
    check_request(other, 1U, 0U, 0U, 0U);
    call(other, 4U, PARAMS, 0U, 0U);
    REQUIRE(word(other, PARAMS) == 7U && word(other, PARAMS + 4U) == 0U);
    call(machine, 2U, 0U, 0U, 0U);
    check_request(machine, 1U, 2U, 0U, 408U);
    db_destroy(other);

    REQUIRE(db_set_sector_reader(machine, NULL, NULL, NULL) == DB_OK);
    call(machine, 4U, PARAMS, 0U, 0U);
    REQUIRE(word(machine, PARAMS) == 7U && word(machine, PARAMS + 4U) == 0U);
}

enum {
    MATRIX_GROUP = 1U, MODE_GROUP = 2U, BOUNDARY_GROUP = 4U,
    REQUEST_GROUP = 8U, TOC_GROUP = 16U, PIO_GROUP = 32U, LIFECYCLE_GROUP = 64U
};

static int groups_complete(unsigned groups) {
    return groups == (MATRIX_GROUP | MODE_GROUP | BOUNDARY_GROUP | REQUEST_GROUP | TOC_GROUP |
                      PIO_GROUP | LIFECYCLE_GROUP);
}

void test_gd_g1(void);

int main(void) {
    db_machine *machine = make_machine(DB_DISC_PROFILE_ID);
    unsigned groups = 0U;
    const unsigned probes = vector_matrix(machine);
    groups |= MATRIX_GROUP;
    REQUIRE(probes == 288U);
    status_and_mode(machine);
    groups |= MODE_GROUP;
    boundaries(machine);
    groups |= BOUNDARY_GROUP;
    request_lifecycle(machine);
    groups |= REQUEST_GROUP;
    toc_cases(machine);
    groups |= TOC_GROUP;
    pio_cases(machine);
    groups |= PIO_GROUP;
    drive_lifecycle(machine);
    groups |= LIFECYCLE_GROUP;
    REQUIRE(!groups_complete(groups & ~BOUNDARY_GROUP));
    (void)puts(INCOMPLETE_CONTROL);
    REQUIRE(groups_complete(groups));
    db_destroy(machine);
    test_gd_g1();
    (void)printf("PASS: gd_syscalls cases=%u unsupported_probes=%u\n", cases, probes);
    return EXIT_SUCCESS;
}
