/* Installed public-SDK consumer for the outside program image. */
#include <dreamblast/dreamblast.h>

#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REG_COUNT 9U
#define OUTPUT_CAPACITY 64U

typedef struct observation {
    uint8_t bytes[OUTPUT_CAPACITY];
    size_t count;
    db_snapshot state;
} observation;

static db_machine *owned_first;
static db_machine *owned_second;

static void cleanup(void) {
    db_destroy(owned_first);
    db_destroy(owned_second);
    owned_first = NULL;
    owned_second = NULL;
}

static int fail(const char *reason) {
    (void)printf("FAIL: outside_program %s\n", reason);
    return 1;
}

static int parse_decimal(const char *text, uint64_t maximum, uint64_t *out) {
    char *end = NULL;
    unsigned long long value;
    if (text == NULL || text[0] < '0' || text[0] > '9') return 0;
    errno = 0;
    value = strtoull(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0' || value > maximum) return 0;
    *out = (uint64_t)value;
    return 1;
}

static int parse_u32(const char *text, uint32_t *out) {
    char *end = NULL;
    unsigned long value;
    if (text == NULL || text[0] == '\0') return 0;
    errno = 0;
    value = strtoul(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0' || value > UINT32_MAX) return 0;
    *out = (uint32_t)value;
    return 1;
}

static int hex_nibble(char value) {
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    return -1;
}

static int decode_hex(const char *text, uint8_t *bytes, size_t capacity, size_t *count) {
    size_t length;
    if (text == NULL) return 0;
    length = strlen(text);
    if ((length & 1U) != 0U || length / 2U > capacity) return 0;
    for (size_t i = 0U; i < length; i += 2U) {
        int high = hex_nibble(text[i]);
        int low = hex_nibble(text[i + 1U]);
        if (high < 0 || low < 0) return 0;
        bytes[i / 2U] = (uint8_t)((unsigned)high * 16U + (unsigned)low);
    }
    *count = length / 2U;
    return 1;
}

static int same_state(const db_snapshot *actual, const uint32_t expected[REG_COUNT], uint64_t retired) {
    static const unsigned indices[6] = {0U, 1U, 2U, 4U, 14U, 15U};
    for (size_t i = 0U; i < 6U; ++i) {
        if (actual->gpr[indices[i]] != expected[i]) return 0;
    }
    return actual->t == expected[6] && actual->pc == expected[7] && expected[8] == expected[7] &&
           actual->retired == retired && actual->loaded == 1U &&
           actual->pending_branch == 0U;
}

static int drain_one(db_machine *machine, observation *seen, uint32_t expected_rate) {
    uint8_t byte = 0U;
    db_serial_snapshot serial;
    db_status status = db_drain_serial(machine, &byte, 1U, &serial);
    if (status != DB_OK || serial.copied > 1U ||
        (serial.bit_rate_register != 0U && serial.bit_rate_register != expected_rate) ||
        serial.start_offset != seen->count || serial.end_offset < serial.start_offset ||
        serial.end_offset - serial.start_offset != serial.copied + serial.pending ||
        seen->count + serial.copied > sizeof(seen->bytes)) return 0;
    if (serial.copied == 1U) seen->bytes[seen->count++] = byte;
    return 1;
}

static int drain_rest(db_machine *machine, observation *seen, uint32_t expected_rate) {
    for (;;) {
        db_serial_snapshot serial;
        uint8_t byte = 0U;
        if (db_drain_serial(machine, &byte, 1U, &serial) != DB_OK ||
            serial.copied > 1U || serial.bit_rate_register != expected_rate ||
            serial.start_offset != seen->count || serial.end_offset < serial.start_offset ||
            serial.end_offset - serial.start_offset != serial.copied + serial.pending ||
            seen->count + serial.copied > sizeof(seen->bytes)) return 0;
        if (serial.copied == 0U) return serial.pending == 0U && serial.end_offset == seen->count;
        seen->bytes[seen->count++] = byte;
    }
}

static int run_budget(db_machine *machine, uint32_t budget, uint64_t cumulative,
                      int expect_exit, db_run_result *result) {
    db_status status = db_run(machine, budget, result);
    if (status != DB_OK || result->stop != DB_STOP_BUDGET ||
        result->retired != budget || result->cumulative_retired != cumulative + budget ||
        (expect_exit != 0 && result->pc != DB_PROGRAM_EXIT)) {
        return 0;
    }
    return 1;
}

static int finish_return(db_machine *machine, uint64_t retired,
                         const uint32_t expected_registers[REG_COUNT]) {
    db_run_result result;
    return db_run(machine, 1U, &result) == DB_OK && result.stop == DB_STOP_PROGRAM_RETURN &&
           result.retired == 0U && result.cumulative_retired == retired &&
           result.pc == expected_registers[8] && expected_registers[8] == expected_registers[7];
}

static int compare_output(const observation *seen, const uint8_t *expected, size_t expected_count,
                          const uint32_t expected_registers[REG_COUNT], uint64_t retired) {
    if (seen->count != expected_count) return fail("mismatch:length observed");
    if (memcmp(seen->bytes, expected, expected_count) != 0) return fail("mismatch:greeting observed");
    if (!same_state(&seen->state, expected_registers, retired)) return fail("mismatch:registers observed");
    return 0;
}

static int run_full(db_machine *machine, observation *seen, uint32_t rate,
                    const uint32_t expected_registers[REG_COUNT], uint64_t retired) {
    db_run_result result;
    db_serial_snapshot serial;
    db_snapshot state;
    memset(seen, 0, sizeof(*seen));
    if (!run_budget(machine, (uint32_t)retired, 0U, 1, &result)) return fail("stop:DB_STOP_BUDGET pc=0xFFFFFFF0");
    if (db_inspect(machine, &state) != DB_OK || !same_state(&state, expected_registers, retired))
        return fail("mismatch:registers observed");
    seen->state = state;
    if (!finish_return(machine, retired, expected_registers)) return fail("stop:DB_STOP_PROGRAM_RETURN pc=0xFFFFFFF0");
    if (db_drain_serial(machine, seen->bytes, sizeof(seen->bytes), &serial) != DB_OK)
        return fail("stop:db_drain_serial");
    seen->count = serial.copied;
    if (serial.pending != 0U || serial.bit_rate_register != rate || serial.start_offset != 0U ||
        serial.end_offset != serial.copied) return fail("mismatch:offsets observed");
    return 0;
}

static int split_sweep(db_machine *machine, const uint8_t *image, size_t image_size,
                      const uint8_t *expected, size_t expected_count, uint32_t rate,
                      const uint32_t expected_registers[REG_COUNT], uint64_t retired) {
    observation baseline;
    if (db_reset(machine) != DB_OK) return fail("stop:split-baseline-reset");
    if (run_full(machine, &baseline, rate, expected_registers, retired) != 0) return 1;
    for (uint32_t split = 0U; split <= (uint32_t)retired; ++split) {
        observation seen;
        db_run_result result;
        if (db_reset(machine) != DB_OK || db_load(machine, image, image_size,
                DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) != DB_OK) return fail("stop:reset-or-load");
        memset(&seen, 0, sizeof(seen));
        if (!run_budget(machine, split, 0U, split == retired ? 1 : 0, &result)) return fail("stop:split-first");
        if (db_inspect(machine, &seen.state) != DB_OK || !drain_one(machine, &seen, rate))
            return fail("stop:split-drain-first");
        if (!run_budget(machine, (uint32_t)retired - split, split, 1, &result)) return fail("stop:split-second");
        if (db_inspect(machine, &seen.state) != DB_OK || !drain_one(machine, &seen, rate) ||
            !drain_rest(machine, &seen, rate)) return fail("stop:split-drain-second");
        if (!finish_return(machine, retired, expected_registers)) return fail("stop:split-return");
        if (compare_output(&seen, expected, expected_count, expected_registers, retired) != 0) return 1;
        if (memcmp(seen.bytes, baseline.bytes, expected_count) != 0 ||
            memcmp(&seen.state, &baseline.state, sizeof(seen.state)) != 0)
            return fail("mismatch:split-result");
    }
    return 0;
}

static int interleave(db_machine *first, const uint8_t *image, size_t image_size,
                      const uint8_t *expected, size_t expected_count,
                      uint32_t rate, const uint32_t expected_registers[REG_COUNT], uint64_t retired) {
    observation one, two;
    uint64_t completed_one = 0U, completed_two = 0U;
    memset(&one, 0, sizeof(one));
    memset(&two, 0, sizeof(two));
    if (db_reset(first) != DB_OK || db_load(first, image, image_size, DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) != DB_OK ||
        db_create(DB_PROGRAM_PROFILE_ID, &owned_second) != DB_OK ||
        db_load(owned_second, image, image_size, DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) != DB_OK)
        return fail("stop:interleave-create");
    while (completed_one < retired || completed_two < retired) {
        db_run_result result;
        if (completed_one < retired) {
            uint32_t budget = (uint32_t)((retired - completed_one) < 17U ? retired - completed_one : 17U);
            if (db_run(first, budget, &result) != DB_OK || result.stop != DB_STOP_BUDGET ||
                result.retired != budget) return fail("stop:interleave-first");
            completed_one += result.retired;
            if (db_inspect(first, &one.state) != DB_OK || !drain_one(first, &one, rate))
                return fail("stop:interleave-drain-first");
        }
        if (completed_two < retired) {
            uint32_t budget = (uint32_t)((retired - completed_two) < 5U ? retired - completed_two : 5U);
            if (db_run(owned_second, budget, &result) != DB_OK || result.stop != DB_STOP_BUDGET ||
                result.retired != budget) return fail("stop:interleave-second");
            completed_two += result.retired;
            if (db_inspect(owned_second, &two.state) != DB_OK || !drain_one(owned_second, &two, rate))
                return fail("stop:interleave-drain-second");
        }
    }
    if (!drain_rest(first, &one, rate) || !drain_rest(owned_second, &two, rate) ||
        !finish_return(first, retired, expected_registers) ||
        !finish_return(owned_second, retired, expected_registers)) return fail("stop:interleave-return");
    if (compare_output(&one, expected, expected_count, expected_registers, retired) != 0 ||
        compare_output(&two, expected, expected_count, expected_registers, retired) != 0) return 1;
    return memcmp(one.bytes, two.bytes, expected_count) == 0 &&
           memcmp(&one.state, &two.state, sizeof(one.state)) == 0 ? 0 : fail("mismatch:instances");
}

int main(int argc, char **argv) {
    uint64_t image_size_value, retired, rate_value;
    uint32_t expected_registers[REG_COUNT];
    uint8_t expected[OUTPUT_CAPACITY];
    uint8_t image[DB_PROGRAM_IMAGE_MAX];
    size_t expected_count = 0U;
    FILE *file;
    size_t got;
    int extra, io_error, close_error;
    int no_drain;
    observation seen;

    if (atexit(cleanup) != 0) return 74;
    if (strcmp(db_build_identity(), EXPECTED_BUILD_ID) != 0) return 73;
    if (argc != 16) return 64;
    no_drain = strcmp(argv[6], "no-drain") == 0;
    if (!no_drain && strcmp(argv[6], "positive") != 0) return 64;
    if (!parse_decimal(argv[2], DB_PROGRAM_IMAGE_MAX, &image_size_value) || image_size_value == 0U ||
        !decode_hex(argv[3], expected, sizeof(expected), &expected_count) ||
        !parse_decimal(argv[4], UINT32_MAX, &retired) || retired == 0U ||
        !parse_decimal(argv[5], UINT32_MAX, &rate_value)) return fail("arguments");
    for (size_t i = 0U; i < REG_COUNT; ++i) {
        if (!parse_u32(argv[7U + i], &expected_registers[i])) return fail("arguments");
    }
    file = fopen(argv[1], "rb");
    if (file == NULL) return fail("image-path");
    got = fread(image, 1U, (size_t)image_size_value, file);
    extra = fgetc(file);
    io_error = ferror(file);
    close_error = fclose(file);
    if (io_error != 0 || close_error != 0 || extra != EOF || got != (size_t)image_size_value)
        return fail("image-size");
    if (db_create(DB_PROGRAM_PROFILE_ID, &owned_first) != DB_OK ||
        db_load(owned_first, image, got, DB_PROGRAM_ENTRY, DB_PROGRAM_ENTRY) != DB_OK)
        return fail("stop:program-load");
    if (no_drain) {
        db_run_result result;
        if (!run_budget(owned_first, (uint32_t)retired, 0U, 1, &result) ||
            !finish_return(owned_first, retired, expected_registers))
            return fail("stop:no-drain-run");
        return fail("missing-output");
    }
    if (run_full(owned_first, &seen, (uint32_t)rate_value, expected_registers, retired) != 0) return 1;
    if (compare_output(&seen, expected, expected_count, expected_registers, retired) != 0) return 1;
    if (split_sweep(owned_first, image, got, expected, expected_count, (uint32_t)rate_value,
                    expected_registers, retired) != 0) return 1;
    if (db_reset(owned_first) != DB_OK) return fail("stop:reset-replay");
    if (run_full(owned_first, &seen, (uint32_t)rate_value, expected_registers, retired) != 0) return 1;
    if (compare_output(&seen, expected, expected_count, expected_registers, retired) != 0) return 1;
    if (interleave(owned_first, image, got, expected, expected_count,
                   (uint32_t)rate_value, expected_registers, retired) != 0) return 1;
    (void)printf("PASS: outside_program %" PRIu64 " %zu %" PRIu64 "\n", retired, expected_count, rate_value);
    return 0;
}
