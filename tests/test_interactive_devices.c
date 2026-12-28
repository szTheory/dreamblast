#include "dreamblast/dreamblast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
        return 1; \
    } \
} while (0)
#define CASE_RESPONSE_ADDRESS UINT32_C(0x8c800000)
#define CASE_TABLE_ADDRESS UINT32_C(0x8c700000)

typedef enum expected_input_effect {
    EXPECT_INPUT_RESPONDS = 0,
    EXPECT_INPUT_IGNORED,
    EXPECT_INPUT_UNCHANGED
} expected_input_effect;

typedef struct semantic_expectations {
    expected_input_effect input_effect;
    uint16_t pressed_pixel;
    int pressed_pixel_set;
    int16_t sample_amplitude;
} semantic_expectations;

/* Original explicit-word guest: configures one source-checked display mode and
 * AICA slot, starts one Maple GETCOND, then changes a real VRAM tile and audio
 * direct-send level from the active-low A bit. Literal expectations
 * are independently derived from the packet/source decisions and this listing. */
static const uint16_t case_interactive_guest_words[] = {
UINT16_C(0xd040), UINT16_C(0xd141), UINT16_C(0x2012), UINT16_C(0xd041), UINT16_C(0xd141), UINT16_C(0x2012),
UINT16_C(0xd041), UINT16_C(0xd142), UINT16_C(0x2012), UINT16_C(0xd042), UINT16_C(0xd142), UINT16_C(0x2012),
UINT16_C(0xd042), UINT16_C(0xd143), UINT16_C(0x2012), UINT16_C(0xd043), UINT16_C(0xd143), UINT16_C(0x2012),
UINT16_C(0xd043), UINT16_C(0xd144), UINT16_C(0x2012), UINT16_C(0xd044), UINT16_C(0xd144), UINT16_C(0x2012),
UINT16_C(0xd044), UINT16_C(0xd145), UINT16_C(0x2012), UINT16_C(0xd045), UINT16_C(0xd139), UINT16_C(0x2012),
UINT16_C(0xd044), UINT16_C(0xd145), UINT16_C(0x2012), UINT16_C(0xd045), UINT16_C(0xd145), UINT16_C(0xe232),
UINT16_C(0x2011), UINT16_C(0x7002), UINT16_C(0x4210), UINT16_C(0x8bfb), UINT16_C(0xd143), UINT16_C(0xe232),
UINT16_C(0x2011), UINT16_C(0x7002), UINT16_C(0x4210), UINT16_C(0x8bfb), UINT16_C(0xd041), UINT16_C(0xd142),
UINT16_C(0x2012), UINT16_C(0xd042), UINT16_C(0xd12e), UINT16_C(0x2012), UINT16_C(0xd041), UINT16_C(0xd142),
UINT16_C(0x2012), UINT16_C(0xd042), UINT16_C(0xd142), UINT16_C(0x2012), UINT16_C(0xd042), UINT16_C(0xd143),
UINT16_C(0x2012), UINT16_C(0xd043), UINT16_C(0xd128), UINT16_C(0x2012), UINT16_C(0xd042), UINT16_C(0xd127),
UINT16_C(0x2012), UINT16_C(0xd042), UINT16_C(0xd125), UINT16_C(0x2012), UINT16_C(0xd041), UINT16_C(0xd124),
UINT16_C(0x2012), UINT16_C(0xd041), UINT16_C(0xd141), UINT16_C(0x2012), UINT16_C(0xd041), UINT16_C(0xd142),
UINT16_C(0x2012), UINT16_C(0xd042), UINT16_C(0xd140), UINT16_C(0x2012), UINT16_C(0xd041), UINT16_C(0xd13f),
UINT16_C(0x2012), UINT16_C(0xd041), UINT16_C(0xd13d), UINT16_C(0x2012), UINT16_C(0xd040), UINT16_C(0xd13c),
UINT16_C(0x2012), UINT16_C(0xd040), UINT16_C(0xd140), UINT16_C(0x2012), UINT16_C(0xd040), UINT16_C(0xd141),
UINT16_C(0x2012), UINT16_C(0xd541), UINT16_C(0xd623), UINT16_C(0xd733), UINT16_C(0xd840), UINT16_C(0xd915),
UINT16_C(0xda40), UINT16_C(0xd441), UINT16_C(0x2562), UINT16_C(0x61a2), UINT16_C(0xe204), UINT16_C(0x2218),
UINT16_C(0x8b03), UINT16_C(0x2782), UINT16_C(0xd13e), UINT16_C(0xa004), UINT16_C(0x0009), UINT16_C(0x2792),
UINT16_C(0xd13d), UINT16_C(0xa000), UINT16_C(0x0009), UINT16_C(0xd03d), UINT16_C(0xe210), UINT16_C(0xe310),
UINT16_C(0x2011), UINT16_C(0x7002), UINT16_C(0x4310), UINT16_C(0x8bfb), UINT16_C(0x304c), UINT16_C(0x4210),
UINT16_C(0x8bf7), UINT16_C(0xafe7), UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0x8044), UINT16_C(0xa05f),
UINT16_C(0x0005), UINT16_C(0x0000), UINT16_C(0x8048), UINT16_C(0xa05f), UINT16_C(0x0009), UINT16_C(0x0000),
UINT16_C(0x805c), UINT16_C(0xa05f), UINT16_C(0xbc9f), UINT16_C(0x0013), UINT16_C(0x8050), UINT16_C(0xa05f),
UINT16_C(0x0000), UINT16_C(0x0000), UINT16_C(0x0000), UINT16_C(0x8c70), UINT16_C(0x0001), UINT16_C(0x8000),
UINT16_C(0x0004), UINT16_C(0x8c70), UINT16_C(0x0000), UINT16_C(0x0c80), UINT16_C(0x0008), UINT16_C(0x8c70),
UINT16_C(0x2009), UINT16_C(0x0100), UINT16_C(0x000c), UINT16_C(0x8c70), UINT16_C(0x0000), UINT16_C(0x0100),
UINT16_C(0x6c04), UINT16_C(0xa05f), UINT16_C(0x0000), UINT16_C(0x0c70), UINT16_C(0x6c10), UINT16_C(0xa05f),
UINT16_C(0x6c14), UINT16_C(0xa05f), UINT16_C(0x0001), UINT16_C(0x0000), UINT16_C(0x0100), UINT16_C(0xa080),
UINT16_C(0x0800), UINT16_C(0x0000), UINT16_C(0xf800), UINT16_C(0xffff), UINT16_C(0x0004), UINT16_C(0xa070),
UINT16_C(0x0100), UINT16_C(0x0000), UINT16_C(0x0008), UINT16_C(0xa070), UINT16_C(0x000c), UINT16_C(0xa070),
UINT16_C(0x0064), UINT16_C(0x0000), UINT16_C(0x0010), UINT16_C(0xa070), UINT16_C(0x001f), UINT16_C(0x0000),
UINT16_C(0x0014), UINT16_C(0xa070), UINT16_C(0x3c1f), UINT16_C(0x0000), UINT16_C(0x0018), UINT16_C(0xa070),
UINT16_C(0x001c), UINT16_C(0xa070), UINT16_C(0x0020), UINT16_C(0xa070), UINT16_C(0x0024), UINT16_C(0xa070),
UINT16_C(0x0028), UINT16_C(0xa070), UINT16_C(0x0004), UINT16_C(0x0000), UINT16_C(0x002c), UINT16_C(0xa070),
UINT16_C(0x1fff), UINT16_C(0x0000), UINT16_C(0x0030), UINT16_C(0xa070), UINT16_C(0x0034), UINT16_C(0xa070),
UINT16_C(0x0038), UINT16_C(0xa070), UINT16_C(0x003c), UINT16_C(0xa070), UINT16_C(0x2800), UINT16_C(0xa070),
UINT16_C(0x000f), UINT16_C(0x0000), UINT16_C(0x0000), UINT16_C(0xa070), UINT16_C(0xc200), UINT16_C(0x0000),
UINT16_C(0x6c18), UINT16_C(0xa05f), UINT16_C(0x0f00), UINT16_C(0x0000), UINT16_C(0x0008), UINT16_C(0x8c80),
UINT16_C(0x0260), UINT16_C(0x0000), UINT16_C(0xf800), UINT16_C(0x0000), UINT16_C(0x07e0), UINT16_C(0x0000),
UINT16_C(0xa080), UINT16_C(0xa500),
};

enum {
    CASE_POLL_WORD = 104,
    CASE_SETUP_WORDS = 104,
    CASE_SETUP_WORK = CASE_SETUP_WORDS + 392,
    CASE_POLL_ITERATION_WORK = 1101,
    CASE_PIXEL_OFFSET = 0x0000a080,
    CASE_TILE_SIZE = 16,
    CASE_PVR_WRITES = 4,
    CASE_EXPECTED_SOURCE_REVISION = CASE_PVR_WRITES + CASE_TILE_SIZE * CASE_TILE_SIZE,
};

static int image_from_words(const uint16_t *words, size_t count,
                            uint8_t *bytes, size_t capacity, size_t *length) {
    if (count > capacity / 2U) return 0;
    for (size_t i = 0U; i < count; ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0x00ff));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
    *length = count * 2U;
    return 1;
}

static int read_fixture(const char *path, uint8_t *bytes, size_t capacity, size_t *length) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) return 0;
    const size_t count = fread(bytes, 1U, capacity, file);
    const int failed = ferror(file);
    const int closed = fclose(file);
    if (failed != 0 || closed != 0 || count == 0U || count >= capacity) return 0;
    *length = count;
    return 1;
}

static int run_to_poll(db_machine *machine, uint64_t expected_work) {
    db_snapshot initial;
    if (db_inspect(machine, &initial) != DB_OK) return 0;
    for (uint32_t i = 0U; i < 4096U; ++i) {
        db_snapshot state;
        if (db_inspect(machine, &state) != DB_OK) return 0;
        if (state.pc == DB_SCENE_ENTRY + CASE_POLL_WORD * 2U &&
            state.retired > initial.retired) {
            if (state.retired == expected_work && state.pending_branch == 0U) return 1;
        }
        db_run_result result;
        if (db_run(machine, 1U, &result) != DB_OK || result.stop != DB_STOP_BUDGET ||
            result.retired != 1U) {
            (void)fprintf(stderr, "guest-stop:%u pc:%08x fault:%08x opcode:%04x retired:%u\n",
                (unsigned)result.stop, result.pc, result.fault_address,
                (unsigned)result.opcode, result.retired);
            return 0;
        }
    }
    db_snapshot last;
    if (db_inspect(machine, &last) == DB_OK)
        (void)fprintf(stderr, "guest-timeout pc:%08x retired:%llu\n", last.pc,
            (unsigned long long)last.retired);
    return 0;
}

static int run_pair_to_poll(db_machine *left, db_machine *right, uint64_t expected_work) {
    db_machine *machines[2] = {left, right};
    int reached[2] = {0, 0};
    for (uint32_t i = 0U; i < 4096U; ++i) {
        for (size_t instance = 0U; instance < 2U; ++instance) {
            if (reached[instance] != 0) continue;
            db_snapshot state;
            if (db_inspect(machines[instance], &state) != DB_OK) return 0;
            if (state.pc == DB_SCENE_ENTRY + CASE_POLL_WORD * 2U &&
                state.retired == expected_work && state.pending_branch == 0U) {
                reached[instance] = 1;
                continue;
            }
            db_run_result result;
            if (db_run(machines[instance], 1U, &result) != DB_OK ||
                result.stop != DB_STOP_BUDGET || result.retired != 1U) return 0;
        }
        if (reached[0] != 0 && reached[1] != 0) return 1;
    }
    return 0;
}

static int check_frame(const uint8_t *frame, uint16_t color) {
    for (size_t offset = 0U; offset < DB_FRAME_BYTES; offset += 2U) {
        const size_t pixel = offset / 2U;
        const size_t x = pixel % DB_FRAME_WIDTH;
        const size_t y = pixel / DB_FRAME_WIDTH;
        const int inside = x >= 64U && x < 64U + CASE_TILE_SIZE &&
            y >= 64U && y < 64U + CASE_TILE_SIZE;
        const uint16_t expected = inside != 0 ? color : 0U;
        const uint16_t actual = (uint16_t)((uint16_t)frame[offset] |
            ((uint16_t)frame[offset + 1U] << 8U));
        if (actual != expected) return 0;
    }
    return 1;
}

static int check_packet(const db_machine *machine, int pressed) {
    static const uint8_t neutral[16] = {
        0x08U,0x00U,0x20U,0x03U, 0x00U,0x00U,0x00U,0x01U,
        0xffU,0xffU,0x00U,0x00U,0x80U,0x80U,0x80U,0x80U
    };
    static const uint8_t button_a[16] = {
        0x08U,0x00U,0x20U,0x03U, 0x00U,0x00U,0x00U,0x01U,
        0xfbU,0xffU,0x00U,0x00U,0x80U,0x80U,0x80U,0x80U
    };
    uint8_t actual[sizeof(neutral)];
    const uint8_t *expected = pressed != 0 ? button_a : neutral;
    if (db_read_memory(machine, CASE_RESPONSE_ADDRESS, actual, sizeof(actual)) != DB_OK ||
        memcmp(actual, expected, sizeof(actual)) != 0) {
        (void)fprintf(stderr, "semantic-input-packet-mismatch pressed:%d actual:", pressed);
        for (size_t i = 0U; i < sizeof(actual); ++i)
            (void)fprintf(stderr, "%02x", actual[i]);
        uint8_t status[4];
        if (db_read_memory(machine, UINT32_C(0xa05f6c18), status, sizeof(status)) == DB_OK)
            (void)fprintf(stderr, " mdst:%02x%02x%02x%02x", status[3],status[2],status[1],status[0]);
        (void)fprintf(stderr, "\n");
        return 0;
    }
    return 1;
}

static int check_packet_asymmetric(const db_machine *machine) {
    static const uint8_t expected[16] = {
        0x08U,0x00U,0x20U,0x03U, 0x00U,0x00U,0x00U,0x01U,
        0xfbU,0xffU,0x12U,0xe7U,0x35U,0xc1U,0x80U,0x80U
    };
    uint8_t actual[sizeof(expected)];
    return db_read_memory(machine, CASE_RESPONSE_ADDRESS, actual, sizeof(actual)) == DB_OK &&
        memcmp(actual, expected, sizeof(expected)) == 0;
}

static int check_audio(const uint8_t *bytes, size_t frames, size_t first_sample,
                       int16_t amplitude, int active) {
    for (size_t i = 0U; i < frames; ++i) {
        const int32_t value = active != 0 ?
            (((first_sample + i) % 100U) < 50U ? (int32_t)amplitude : -(int32_t)amplitude) : 0;
        const uint16_t sample = (uint16_t)(int16_t)value;
        const size_t at = i * 4U;
        const uint8_t low = (uint8_t)sample;
        const uint8_t high = (uint8_t)(sample >> 8U);
        if (bytes[at] != low || bytes[at + 1U] != high ||
            bytes[at + 2U] != low || bytes[at + 3U] != high)
            return 0;
    }
    return 1;
}

static uint32_t read_u32le(const uint8_t *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) |
        ((uint32_t)bytes[2] << 16U) | ((uint32_t)bytes[3] << 24U);
}

static void write_u32le(uint8_t *bytes, uint32_t value) {
    bytes[0] = (uint8_t)value;
    bytes[1] = (uint8_t)(value >> 8U);
    bytes[2] = (uint8_t)(value >> 16U);
    bytes[3] = (uint8_t)(value >> 24U);
}

static int replace_guest_literal(uint8_t *image, size_t length,
                                 uint32_t previous, uint32_t replacement) {
    size_t found = SIZE_MAX;
    for (size_t offset = 0U; offset + 4U <= length; offset += 4U) {
        if (read_u32le(image + offset) == previous) {
            if (found != SIZE_MAX) return 0;
            found = offset;
        }
    }
    if (found == SIZE_MAX) return 0;
    write_u32le(image + found, replacement);
    return 1;
}

static int redirect_guest_literal(uint8_t *image, size_t length,
                                  size_t instruction_word, uint32_t replacement) {
    const size_t instruction_offset = instruction_word * 2U;
    if (instruction_offset + 2U > length) return 0;
    const uint16_t instruction = (uint16_t)((uint16_t)image[instruction_offset] |
        ((uint16_t)image[instruction_offset + 1U] << 8U));
    if ((instruction & UINT16_C(0xf000)) != UINT16_C(0xd000)) return 0;
    const size_t pc = instruction_offset;
    const size_t pc_base = (pc + 4U) & ~(size_t)3U;
    const size_t original_target = pc_base + (size_t)(instruction & UINT16_C(0x00ff)) * 4U;
    if (original_target + 4U > length) return 0;
    size_t replacement_target = SIZE_MAX;
    for (size_t offset = 0U; offset + 4U <= length; offset += 4U) {
        if (read_u32le(image + offset) == replacement) {
            if (replacement_target != SIZE_MAX) return 0;
            replacement_target = offset;
        }
    }
    if (replacement_target == SIZE_MAX || replacement_target < pc_base ||
        ((replacement_target - pc_base) & 3U) != 0U ||
        (replacement_target - pc_base) / 4U > UINT8_MAX) return 0;
    const uint16_t updated = (uint16_t)((instruction & UINT16_C(0xff00)) |
        (uint16_t)((replacement_target - pc_base) / 4U));
    image[instruction_offset] = (uint8_t)updated;
    image[instruction_offset + 1U] = (uint8_t)(updated >> 8U);
    return 1;
}

static int same_snapshot(const db_snapshot *left, const db_snapshot *right) {
    for (unsigned i = 0U; i < 16U; ++i)
        if (left->gpr[i] != right->gpr[i]) return 0;
    return left->pc == right->pc && left->loaded == right->loaded &&
        left->retired == right->retired && left->pending_branch == right->pending_branch &&
        left->branch_target == right->branch_target && left->t == right->t;
}

static int same_audio_snapshot(const db_audio_snapshot *left, const db_audio_snapshot *right) {
    return left->format == right->format && left->sample_rate == right->sample_rate &&
        left->channels == right->channels && left->frames == right->frames &&
        left->bytes == right->bytes && left->start_sample == right->start_sample &&
        left->end_sample == right->end_sample;
}

static int check_direct_send(const db_machine *machine, int active) {
    uint8_t bytes[4];
    if (db_read_memory(machine, UINT32_C(0xa0700024), bytes, sizeof(bytes)) != DB_OK)
        return 0;
    const uint32_t expected = active != 0 ? UINT32_C(0x00000f00) : 0U;
    if (read_u32le(bytes) != expected) {
        fputs("semantic-input-mismatch: direct-send state differs\n", stderr);
        return 0;
    }
    return 1;
}

static int check_semantic_frame(const uint8_t *frame, uint16_t color) {
    if (check_frame(frame, color)) return 1;
    fputs("semantic-pixel-mismatch: full RGB565 frame differs\n", stderr);
    return 0;
}

static int check_semantic_audio(const uint8_t *bytes, size_t frames,
                               size_t first_sample, int16_t amplitude, int active) {
    if (check_audio(bytes, frames, first_sample, amplitude, active)) return 1;
    fputs("semantic-sample-mismatch: PCM16 stereo samples differ\n", stderr);
    return 0;
}

static int run_maple_fault_case(const uint8_t *image, size_t length,
                                uint32_t expected_fault_address) {
    db_machine *machine = NULL;
    db_snapshot before, after;
    uint8_t response_before[16], response_after[16];
    uint8_t mdstar_before[4], mdtsel_before[4], mden_before[4], mdst_before[4];
    uint8_t mdstar_after[4], mdtsel_after[4], mden_after[4], mdst_after[4];
    db_scene_input input = {0U, 0U, 0U, 128U, 128U};
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(db_load(machine, image, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_submit_input(machine, &input) == DB_OK);
    CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_before, sizeof(response_before)) == DB_OK);
    int stopped = 0;
    for (uint32_t i = 0U; i < 4096U; ++i) {
        db_run_result run;
        CHECK(db_inspect(machine, &before) == DB_OK);
        CHECK(db_read_memory(machine, UINT32_C(0xa05f6c04), mdstar_before, sizeof(mdstar_before)) == DB_OK);
        CHECK(db_read_memory(machine, UINT32_C(0xa05f6c10), mdtsel_before, sizeof(mdtsel_before)) == DB_OK);
        CHECK(db_read_memory(machine, UINT32_C(0xa05f6c14), mden_before, sizeof(mden_before)) == DB_OK);
        CHECK(db_read_memory(machine, UINT32_C(0xa05f6c18), mdst_before, sizeof(mdst_before)) == DB_OK);
        CHECK(db_run(machine, 1U, &run) == DB_OK);
        if (run.stop == DB_STOP_BUDGET) {
            CHECK(run.retired == 1U);
            continue;
        }
        CHECK(run.stop == DB_STOP_MAPLE_FAULT && run.fault_address == expected_fault_address &&
            run.retired == 0U && run.cumulative_retired == before.retired && run.pc == before.pc);
        CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));
        CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_after, sizeof(response_after)) == DB_OK &&
            memcmp(response_before, response_after, sizeof(response_before)) == 0);
        CHECK(db_read_memory(machine, UINT32_C(0xa05f6c04), mdstar_after, sizeof(mdstar_after)) == DB_OK);
        CHECK(db_read_memory(machine, UINT32_C(0xa05f6c10), mdtsel_after, sizeof(mdtsel_after)) == DB_OK);
        CHECK(db_read_memory(machine, UINT32_C(0xa05f6c14), mden_after, sizeof(mden_after)) == DB_OK);
        CHECK(db_read_memory(machine, UINT32_C(0xa05f6c18), mdst_after, sizeof(mdst_after)) == DB_OK);
        CHECK(read_u32le(mdst_before) == 0U);
        CHECK(memcmp(mdstar_before, mdstar_after, sizeof(mdstar_before)) == 0 &&
            memcmp(mdtsel_before, mdtsel_after, sizeof(mdtsel_before)) == 0 &&
            memcmp(mden_before, mden_after, sizeof(mden_before)) == 0 &&
            memcmp(mdst_before, mdst_after, sizeof(mdst_before)) == 0);
        stopped = 1;
        break;
    }
    CHECK(stopped != 0);
    db_destroy(machine);
    return 0;
}

static int test_maple_refusals(const uint8_t *image, size_t length) {
    static const struct {
        uint32_t previous;
        uint32_t replacement;
        uint32_t fault_address;
    } cases[] = {
        {UINT32_C(0x80000001), UINT32_C(0x80000002), UINT32_C(0xa05f6c18)},
        {UINT32_C(0x80000001), UINT32_C(0x00000001), UINT32_C(0xa05f6c18)},
        {UINT32_C(0x01002009), UINT32_C(0x01002008), UINT32_C(0xa05f6c18)},
        {UINT32_C(0x01002009), UINT32_C(0x01003009), UINT32_C(0xa05f6c18)},
        {UINT32_C(0x01000000), UINT32_C(0x00000001), UINT32_C(0xa05f6c18)},
        {UINT32_C(0x0c800000), UINT32_C(0x0c800004), UINT32_C(0xa05f6c18)},
        {UINT32_C(0x0c800000), UINT32_C(0x8c800000), UINT32_C(0xa05f6c18)},
        {UINT32_C(0x0c800000), UINT32_C(0x0c700000), UINT32_C(0xa05f6c18)},
        {UINT32_C(0x0c800000), UINT32_C(0x0d000000), UINT32_C(0xa05f6c18)},
        {UINT32_C(0x0c700000), UINT32_C(0x0c700004), UINT32_C(0xa05f6c18)},
        {UINT32_C(0x0c700000), UINT32_C(0x0d000000), UINT32_C(0xa05f6c18)},
    };
    uint8_t variant[DB_SCENE_IMAGE_MAX];
    for (size_t i = 0U; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        memcpy(variant, image, length);
        CHECK(replace_guest_literal(variant, length, cases[i].previous, cases[i].replacement));
        CHECK(run_maple_fault_case(variant, length, cases[i].fault_address) == 0);
    }
    memcpy(variant, image, length);
    CHECK(redirect_guest_literal(variant, length, 28U, 1U)); /* Unsupported trigger mode. */
    CHECK(run_maple_fault_case(variant, length, UINT32_C(0xa05f6c18)) == 0);
    memcpy(variant, image, length);
    CHECK(redirect_guest_literal(variant, length, 31U, 0U)); /* Disabled MDEN. */
    CHECK(run_maple_fault_case(variant, length, UINT32_C(0xa05f6c18)) == 0);
    memcpy(variant, image, length);
    CHECK(replace_guest_literal(variant, length, UINT32_C(0xa05f6c18), UINT32_C(0xa05f6c19)));
    CHECK(run_maple_fault_case(variant, length, UINT32_C(0xa05f6c19)) == 0);
    memcpy(variant, image, length);
    variant[CASE_POLL_WORD * 2U] = (uint8_t)((variant[CASE_POLL_WORD * 2U] & UINT8_C(0xf0)) | UINT8_C(1));
    CHECK(run_maple_fault_case(variant, length, UINT32_C(0xa05f6c18)) == 0);
    return 0;
}

static int run_aica_fault_case(const uint8_t *image, size_t length,
                               const db_scene_input *input, uint32_t expected_fault,
                               uint32_t stable_register, uint32_t stable_value) {
    db_machine *machine = NULL;
    db_snapshot before, after;
    uint8_t response_before[16], response_after[16], register_bytes[4];
    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(db_load(machine, image, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_submit_input(machine, input) == DB_OK);
    int stopped = 0;
    for (uint32_t i = 0U; i < 4096U; ++i) {
        db_run_result run;
        CHECK(db_inspect(machine, &before) == DB_OK);
        CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_before, sizeof(response_before)) == DB_OK);
        CHECK(db_run(machine, 1U, &run) == DB_OK);
        if (run.stop == DB_STOP_BUDGET) {
            CHECK(run.retired == 1U);
            continue;
        }
        CHECK(run.stop == DB_STOP_AICA_FAULT && run.fault_address == expected_fault &&
            run.retired == 0U && run.cumulative_retired == before.retired && run.pc == before.pc);
        CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));
        CHECK(db_read_memory(machine, stable_register, register_bytes, sizeof(register_bytes)) == DB_OK &&
            read_u32le(register_bytes) == stable_value);
        CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_after, sizeof(response_after)) == DB_OK &&
            memcmp(response_before, response_after, sizeof(response_before)) == 0);
        stopped = 1;
        break;
    }
    CHECK(stopped != 0);
    db_destroy(machine);
    return 0;
}

static int test_aica_refusals(const uint8_t *image, size_t length) {
    uint8_t variant[DB_SCENE_IMAGE_MAX];
    const db_scene_input neutral = {0U, 0U, 0U, 128U, 128U};
    const db_scene_input pressed = {DB_SCENE_BUTTON_A, 0U, 0U, 128U, 128U};
    memcpy(variant, image, length);
    CHECK(redirect_guest_literal(variant, length, 68U, 1U)); /* Nonzero TL word. */
    CHECK(run_aica_fault_case(variant, length, &neutral, UINT32_C(0xa0700020),
        UINT32_C(0xa0700020), 0U) == 0);
    memcpy(variant, image, length);
    CHECK(replace_guest_literal(variant, length, UINT32_C(4), UINT32_C(0x104))); /* High TL candidate. */
    CHECK(run_aica_fault_case(variant, length, &neutral, UINT32_C(0xa0700028),
        UINT32_C(0xa0700028), 0U) == 0);
    memcpy(variant, image, length);
    CHECK(replace_guest_literal(variant, length, UINT32_C(0xf00), UINT32_C(1)));
    CHECK(run_aica_fault_case(variant, length, &pressed, UINT32_C(0xa0700024),
        UINT32_C(0xa0700024), 0U) == 0);
    memcpy(variant, image, length);
    CHECK(replace_guest_literal(variant, length, UINT32_C(0xa0800100), UINT32_C(0xa0a00000)));
    CHECK(run_aica_fault_case(variant, length, &neutral, UINT32_C(0xa0a00000),
        UINT32_C(0xa0800100), 0U) == 0);
    return 0;
}

typedef struct test_guest_builder {
    uint16_t words[256];
    size_t count;
    struct { size_t word; uint8_t reg; uint32_t value; } loads[96];
    size_t load_count;
} test_guest_builder;

static int guest_emit(test_guest_builder *builder, uint16_t word) {
    if (builder->count >= sizeof(builder->words) / sizeof(builder->words[0])) return 0;
    builder->words[builder->count++] = word;
    return 1;
}

static int guest_literal(test_guest_builder *builder, unsigned reg, uint32_t value) {
    if (builder->load_count >= sizeof(builder->loads) / sizeof(builder->loads[0])) return 0;
    const size_t word = builder->count;
    if (!guest_emit(builder, (uint16_t)(UINT16_C(0xd000) | (uint16_t)(reg << 8U)))) return 0;
    builder->loads[builder->load_count].word = word;
    builder->loads[builder->load_count].reg = (uint8_t)reg;
    builder->loads[builder->load_count].value = value;
    ++builder->load_count;
    return 1;
}

static int guest_store32(test_guest_builder *builder, uint32_t address, uint32_t value) {
    return guest_literal(builder, 0U, address) && guest_literal(builder, 1U, value) &&
        guest_emit(builder, UINT16_C(0x2012));
}

static int guest_store16(test_guest_builder *builder, uint32_t address, uint32_t value) {
    return guest_literal(builder, 0U, address) && guest_literal(builder, 1U, value) &&
        guest_emit(builder, UINT16_C(0x2011));
}

static int build_audio_guest(const uint32_t *samples, size_t sample_count,
                             uint32_t lsa, uint32_t lea, int loop,
                             uint8_t *image, size_t capacity, size_t *length,
                             uint32_t *instruction_count) {
    test_guest_builder builder = {0};
    uint32_t literal_values[96];
    size_t literal_words[96];
    size_t literal_count = 0U;
    if (samples == NULL || sample_count == 0U || image == NULL || length == NULL ||
        instruction_count == NULL || sample_count > 128U) return 0;
    for (size_t i = 0U; i < sample_count; ++i) {
        if (!guest_store16(&builder, UINT32_C(0xa0800200) + (uint32_t)(i * 2U), samples[i]))
            return 0;
    }
    static const uint32_t addresses[] = {
        UINT32_C(0xa0700004), UINT32_C(0xa0700008), UINT32_C(0xa070000c),
        UINT32_C(0xa0700010), UINT32_C(0xa0700014), UINT32_C(0xa0700018),
        UINT32_C(0xa070001c), UINT32_C(0xa0700020), UINT32_C(0xa0700024),
        UINT32_C(0xa0700028), UINT32_C(0xa070002c), UINT32_C(0xa0700030),
        UINT32_C(0xa0700034), UINT32_C(0xa0700038), UINT32_C(0xa070003c),
        UINT32_C(0xa0702800), UINT32_C(0xa0700000)
    };
    const uint32_t values[] = {
        UINT32_C(0x200), lsa, lea, UINT32_C(0x1f), UINT32_C(0x3c1f),
        0U, 0U, 0U, UINT32_C(0xf00), UINT32_C(4),
        UINT32_C(0x1fff), UINT32_C(0x1fff), UINT32_C(0x1fff),
        UINT32_C(0x1fff), UINT32_C(0x1fff), UINT32_C(0x0f),
        loop != 0 ? UINT32_C(0xc200) : UINT32_C(0xc000)
    };
    for (size_t i = 0U; i < sizeof(addresses) / sizeof(addresses[0]); ++i)
        if (!guest_store32(&builder, addresses[i], values[i])) return 0;
    if ((builder.count & 1U) != 0U && !guest_emit(&builder, UINT16_C(0x0009))) return 0;
    *instruction_count = (uint32_t)builder.count;
    const size_t pool_start = builder.count;
    for (size_t i = 0U; i < builder.load_count; ++i) {
        size_t index = 0U;
        while (index < literal_count && literal_values[index] != builder.loads[i].value) ++index;
        if (index == literal_count) {
            if (literal_count >= sizeof(literal_values) / sizeof(literal_values[0]) ||
                builder.count + 2U > sizeof(builder.words) / sizeof(builder.words[0])) return 0;
            literal_values[literal_count] = builder.loads[i].value;
            literal_words[literal_count] = builder.count;
            builder.words[builder.count++] = (uint16_t)builder.loads[i].value;
            builder.words[builder.count++] = (uint16_t)(builder.loads[i].value >> 16U);
            ++literal_count;
        }
        const size_t pc_base = (builder.loads[i].word * 2U + 4U) & ~(size_t)3U;
        const size_t target = literal_words[index] * 2U;
        if (target < pc_base || ((target - pc_base) & 3U) != 0U ||
            (target - pc_base) / 4U > UINT8_MAX) return 0;
        builder.words[builder.loads[i].word] = (uint16_t)(UINT16_C(0xd000) |
            (uint16_t)((unsigned)builder.loads[i].reg << 8U) |
            (uint16_t)((target - pc_base) / 4U));
    }
    (void)pool_start;
    if (builder.count * 2U > capacity) return 0;
    for (size_t i = 0U; i < builder.count; ++i) {
        image[i * 2U] = (uint8_t)builder.words[i];
        image[i * 2U + 1U] = (uint8_t)(builder.words[i] >> 8U);
    }
    *length = builder.count * 2U;
    return 1;
}

static int advance_audio_guest(const uint32_t *samples, size_t sample_count,
                               uint32_t lsa, uint32_t lea, int loop,
                               uint32_t frames, uint8_t *output, size_t output_size,
                               db_audio_snapshot *metadata, db_snapshot *state) {
    uint8_t image[2048];
    uint8_t maximum_output[DB_AUDIO_MAX_FRAMES * 4U];
    size_t image_length = 0U;
    uint32_t instruction_count = 0U;
    db_machine *machine = NULL;
    db_run_result run;
    db_audio_snapshot maximum_metadata;
    db_audio_snapshot split_first;
    db_snapshot before_audio, after_audio;
    if (!build_audio_guest(samples, sample_count, lsa, lea, loop, image, sizeof(image),
                           &image_length, &instruction_count)) return 0;
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL) return 0;
    if (db_load(machine, image, image_length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK ||
        db_run(machine, instruction_count, &run) != DB_OK || run.stop != DB_STOP_BUDGET ||
        run.retired != instruction_count || db_inspect(machine, &before_audio) != DB_OK) {
        db_destroy(machine);
        return 0;
    }
    int audio_ok = 0;
    if (loop != 0 && frames == 8U && output_size >= 32U) {
        audio_ok = db_advance_audio(machine, 3U, output, 12U, &split_first) == DB_OK &&
            split_first.frames == 3U && split_first.bytes == 12U &&
            split_first.start_sample == 0U && split_first.end_sample == 3U &&
            db_advance_audio(machine, 5U, output + 12U, output_size - 12U, metadata) == DB_OK &&
            metadata->frames == 5U && metadata->bytes == 20U &&
            metadata->start_sample == 3U && metadata->end_sample == 8U;
    } else {
        audio_ok = db_advance_audio(machine, frames, output, output_size, metadata) == DB_OK;
    }
    if (audio_ok == 0 || db_inspect(machine, &after_audio) != DB_OK ||
        !same_snapshot(&before_audio, &after_audio)) {
        db_destroy(machine);
        return 0;
    }
    if (state != NULL) *state = after_audio;
    if (db_advance_audio(machine, DB_AUDIO_MAX_FRAMES, maximum_output,
        sizeof(maximum_output), &maximum_metadata) != DB_OK ||
        maximum_metadata.frames != DB_AUDIO_MAX_FRAMES ||
        maximum_metadata.bytes != sizeof(maximum_output) ||
        maximum_metadata.start_sample != frames ||
        maximum_metadata.end_sample != (uint64_t)frames + DB_AUDIO_MAX_FRAMES ||
        (loop != 0 && (maximum_output[0] != 0x2cU || maximum_output[1] != 0x01U)) ||
        (loop == 0 && (maximum_output[0] != 0U || maximum_output[1] != 0U))) {
        db_destroy(machine);
        return 0;
    }
    db_destroy(machine);
    return 1;
}

static int test_audio_vectors(void) {
    static const uint32_t one_shot_samples[] = {
        UINT32_C(0xffff8000), UINT32_C(0xffffffff), 0U, 1U,
        UINT32_C(12345), UINT32_C(0xffffcfc7), UINT32_C(32767)
    };
    static const uint8_t one_shot_expected[40] = {
        0x00,0x80,0x00,0x80, 0xff,0xff,0xff,0xff,
        0x00,0x00,0x00,0x00, 0x01,0x00,0x01,0x00,
        0x39,0x30,0x39,0x30, 0xc7,0xcf,0xc7,0xcf,
        0xff,0x7f,0xff,0x7f, 0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00, 0x00,0x00,0x00,0x00
    };
    static const uint32_t loop_samples[] = {100U,200U,300U,400U,500U,600U};
    static const uint8_t loop_expected[32] = {
        0x64,0x00,0x64,0x00, 0xc8,0x00,0xc8,0x00,
        0x2c,0x01,0x2c,0x01, 0x90,0x01,0x90,0x01,
        0xf4,0x01,0xf4,0x01, 0x2c,0x01,0x2c,0x01,
        0x90,0x01,0x90,0x01, 0xf4,0x01,0xf4,0x01
    };
    uint8_t output[DB_AUDIO_MAX_FRAMES * 4U];
    db_audio_snapshot metadata;
    db_snapshot before, after;
    memset(output, 0xa5, sizeof(output));
    CHECK(advance_audio_guest(one_shot_samples, 7U, 0U, 7U, 0, 10U,
        output, 40U, &metadata, &before));
    CHECK(metadata.format == DB_AUDIO_FORMAT_PCM16_LE && metadata.sample_rate == 44100U &&
        metadata.channels == 2U && metadata.frames == 10U && metadata.bytes == 40U &&
        metadata.start_sample == 0U && metadata.end_sample == 10U &&
        memcmp(output, one_shot_expected, sizeof(one_shot_expected)) == 0);
    memset(output, 0xa5, sizeof(output));
    CHECK(advance_audio_guest(loop_samples, 6U, 2U, 5U, 1, 8U,
        output, sizeof(loop_expected), &metadata, &after));
    if (memcmp(output, loop_expected, sizeof(loop_expected)) != 0) {
        (void)fprintf(stderr, "loop-audio-actual:");
        for (size_t i = 0U; i < sizeof(loop_expected); ++i) (void)fprintf(stderr, "%02x", output[i]);
        (void)fprintf(stderr, "\n");
    }
    CHECK(metadata.frames == 5U && metadata.bytes == 20U &&
        metadata.start_sample == 3U && metadata.end_sample == 8U &&
        memcmp(output, loop_expected, sizeof(loop_expected)) == 0);
    return 0;
}

static int test_replay_pair(const uint8_t *image, size_t image_length) {
    db_machine *left = NULL, *right = NULL;
    db_framebuffer_snapshot left_meta, right_meta;
    db_audio_snapshot left_audio_meta, right_audio_meta;
    db_snapshot before, after;
    uint8_t left_frame[DB_FRAME_BYTES], right_frame[DB_FRAME_BYTES];
    uint8_t left_audio[16U * 4U], right_audio[16U * 4U];
    db_scene_input input = {0U, 0U, 0U, 128U, 128U};
    CHECK(db_create(DB_SCENE_PROFILE_ID, &left) == DB_OK &&
        db_create(DB_SCENE_PROFILE_ID, &right) == DB_OK);
    CHECK(db_load(left, image, image_length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK &&
        db_load(right, image, image_length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_submit_input(left, &input) == DB_OK && db_submit_input(right, &input) == DB_OK);
    CHECK(run_pair_to_poll(left, right, CASE_SETUP_WORK + CASE_POLL_ITERATION_WORK));
    CHECK(check_packet(left, 0) && check_packet(right, 0));
    CHECK(db_copy_framebuffer(left, left_frame, sizeof(left_frame), &left_meta) == DB_OK &&
        db_copy_framebuffer(right, right_frame, sizeof(right_frame), &right_meta) == DB_OK &&
        memcmp(left_frame, right_frame, sizeof(left_frame)) == 0 && check_frame(left_frame, 0x07e0U) &&
        left_meta.retired == right_meta.retired && left_meta.source_revision == right_meta.source_revision);
    input.pressed_buttons = DB_SCENE_BUTTON_A;
    input.right_trigger = 0x12U;
    input.left_trigger = 0xe7U;
    input.stick_x = 0x35U;
    input.stick_y = 0xc1U;
    CHECK(db_submit_input(left, &input) == DB_OK && db_submit_input(right, &input) == DB_OK);
    CHECK(run_pair_to_poll(left, right, CASE_SETUP_WORK + 2U * CASE_POLL_ITERATION_WORK));
    CHECK(check_packet_asymmetric(left) && check_packet_asymmetric(right));
    CHECK(db_copy_framebuffer(left, left_frame, sizeof(left_frame), &left_meta) == DB_OK &&
        db_copy_framebuffer(right, right_frame, sizeof(right_frame), &right_meta) == DB_OK &&
        memcmp(left_frame, right_frame, sizeof(left_frame)) == 0 && check_frame(left_frame, 0xf800U));
    CHECK(db_advance_audio(left, 16U, left_audio, sizeof(left_audio), &left_audio_meta) == DB_OK &&
        db_advance_audio(right, 16U, right_audio, sizeof(right_audio), &right_audio_meta) == DB_OK &&
        memcmp(left_audio, right_audio, sizeof(left_audio)) == 0 &&
        check_audio(left_audio, 16U, 0U, INT16_C(2048), 1) &&
        left_audio_meta.start_sample == 0U && right_audio_meta.end_sample == 16U);
    CHECK(db_inspect(right, &before) == DB_OK);
    CHECK(db_reset(left) == DB_OK);
    db_destroy(left);
    left = NULL;
    CHECK(db_inspect(right, &after) == DB_OK && same_snapshot(&before, &after));
    CHECK(db_reset(right) == DB_OK && db_copy_framebuffer(right, right_frame,
        sizeof(right_frame), &right_meta) == DB_NO_OUTPUT);
    db_destroy(right);
    return 0;
}

static int test_guest(const uint8_t *image, size_t image_length,
                      const semantic_expectations *expectations) {
    db_machine *machine = NULL;
    db_snapshot before, after;
    db_framebuffer_snapshot frame_meta;
    db_audio_snapshot audio_meta, audio_preserved;
    uint8_t frame[DB_FRAME_BYTES];
    uint8_t audio[204U * 4U];
    uint8_t load_copy[DB_SCENE_IMAGE_MAX];
    uint8_t response_before[16], response_after[16];
    uint8_t refusal_output[8];
    db_scene_input input = {0U, 0U, 0U, 128U, 128U};
    const int input_ignored = expectations->input_effect == EXPECT_INPUT_IGNORED;
    const int input_unchanged = expectations->input_effect == EXPECT_INPUT_UNCHANGED;
    const int first_audio_active = input_unchanged;
    const int second_audio_active = !input_ignored;
    const uint16_t neutral_pixel = input_unchanged ? expectations->pressed_pixel : UINT16_C(0x07e0);
    const uint16_t pressed_pixel = expectations->pressed_pixel_set ? expectations->pressed_pixel :
        (input_ignored ? UINT16_C(0x07e0) : UINT16_C(0xf800));

    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(db_submit_input(machine, &input) == DB_INVALID_ARGUMENT);
    memset(&audio_meta, 0x5a, sizeof(audio_meta));
    CHECK(db_advance_audio(machine, 0U, NULL, 0U, &audio_meta) == DB_INVALID_ARGUMENT);
    memcpy(load_copy, image, image_length);
    CHECK(db_load(machine, load_copy, image_length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    memset(load_copy, 0, image_length); /* db_load owns an image copy. */
    CHECK(db_inspect(machine, &before) == DB_OK && before.retired == 0U);
    CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_before, sizeof(response_before)) == DB_OK);
    db_scene_input invalid_input = input;
    invalid_input.pressed_buttons = (uint16_t)~DB_SCENE_BUTTON_MASK;
    CHECK(db_submit_input(machine, &invalid_input) == DB_INVALID_ARGUMENT);
    memset(refusal_output, 0xa5, sizeof(refusal_output));
    memset(&audio_meta, 0x5a, sizeof(audio_meta));
    audio_preserved = audio_meta;
    CHECK(db_advance_audio(machine, 1U, NULL, 0U, &audio_meta) == DB_INVALID_ARGUMENT &&
        same_audio_snapshot(&audio_meta, &audio_preserved));
    CHECK(db_advance_audio(machine, 1U, refusal_output, 3U, &audio_meta) == DB_RESOURCE_EXHAUSTED &&
        same_audio_snapshot(&audio_meta, &audio_preserved));
    CHECK(refusal_output[0] == 0xa5U && refusal_output[1] == 0xa5U && refusal_output[2] == 0xa5U);
    CHECK(db_advance_audio(machine, DB_AUDIO_MAX_FRAMES + 1U, refusal_output,
        sizeof(refusal_output), &audio_meta) == DB_LIMIT_EXCEEDED &&
        same_audio_snapshot(&audio_meta, &audio_preserved) && refusal_output[0] == 0xa5U);
    CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));
    CHECK(db_submit_input(machine, &input) == DB_OK);
    input.pressed_buttons = DB_SCENE_BUTTON_A; /* Submission owns a copy. */
    CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));
    CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_after, sizeof(response_after)) == DB_OK &&
        memcmp(response_before, response_after, sizeof(response_before)) == 0);
    CHECK(db_copy_framebuffer(machine, frame, sizeof(frame), &frame_meta) == DB_NO_OUTPUT);
    CHECK(db_advance_audio(machine, 0U, NULL, 0U, &audio_meta) == DB_OK &&
        audio_meta.frames == 0U && audio_meta.bytes == 0U &&
        audio_meta.start_sample == 0U && audio_meta.end_sample == 0U);

    CHECK(run_to_poll(machine, (CASE_SETUP_WORK + CASE_POLL_ITERATION_WORK)));
    if (input_unchanged) {
        CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_after, sizeof(response_after)) == DB_OK &&
            memcmp(response_before, response_after, sizeof(response_before)) == 0);
    } else if (!check_packet(machine, 0)) {
        db_destroy(machine);
        return 1;
    }
    CHECK(db_read_memory(machine, CASE_TABLE_ADDRESS, response_after, 12U) == DB_OK &&
        response_after[0] == 0x01U && response_after[1] == 0x00U &&
        response_after[2] == 0x00U && response_after[3] == 0x80U);
    CHECK(db_copy_framebuffer(machine, frame, sizeof(frame), &frame_meta) == DB_OK &&
        frame_meta.vram_offset == 0U && frame_meta.source_revision == CASE_EXPECTED_SOURCE_REVISION &&
        frame_meta.retired == (CASE_SETUP_WORK + CASE_POLL_ITERATION_WORK));
    if (!check_direct_send(machine, first_audio_active) || !check_semantic_frame(frame, neutral_pixel)) {
        db_destroy(machine);
        return 1;
    }
    uint8_t muted[16];
    memset(muted, 0xa5, sizeof(muted));
    CHECK(db_inspect(machine, &before) == DB_OK);
    CHECK(db_advance_audio(machine, 4U, muted, sizeof(muted), &audio_meta) == DB_OK &&
        audio_meta.start_sample == 0U && audio_meta.end_sample == 4U);
    CHECK(check_semantic_audio(muted, 4U, 0U, expectations->sample_amplitude, first_audio_active));
    CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));

    /* Input submission does not write the previous guest response or advance
     * instruction/audio state. The next GETCOND poll is the first observer. */
    CHECK(db_inspect(machine, &before) == DB_OK);
    CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_before, sizeof(response_before)) == DB_OK);
    input.pressed_buttons = DB_SCENE_BUTTON_A;
    input.right_trigger = 0x12U;
    input.left_trigger = 0xe7U;
    input.stick_x = 0x35U;
    input.stick_y = 0xc1U;
    CHECK(db_submit_input(machine, &input) == DB_OK);
    CHECK(db_inspect(machine, &after) == DB_OK && after.retired == before.retired && after.pc == before.pc);
    CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_after, sizeof(response_after)) == DB_OK &&
        memcmp(response_before, response_after, sizeof(response_before)) == 0);
    CHECK(run_to_poll(machine, (CASE_SETUP_WORK + CASE_POLL_ITERATION_WORK) + CASE_POLL_ITERATION_WORK));
    if (input_unchanged) {
        CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_after, sizeof(response_after)) == DB_OK &&
            memcmp(response_before, response_after, sizeof(response_before)) == 0);
    } else if (!check_packet_asymmetric(machine)) {
        db_destroy(machine);
        return 1;
    }
    CHECK(db_copy_framebuffer(machine, frame, sizeof(frame), &frame_meta) == DB_OK &&
        frame_meta.retired == (CASE_SETUP_WORK + CASE_POLL_ITERATION_WORK) + CASE_POLL_ITERATION_WORK &&
        frame_meta.source_revision == CASE_PVR_WRITES + 2U * CASE_TILE_SIZE * CASE_TILE_SIZE);
    if (!check_direct_send(machine, second_audio_active) || !check_semantic_frame(frame, pressed_pixel)) {
        db_destroy(machine);
        return 1;
    }
    CHECK(db_inspect(machine, &before) == DB_OK);
    memset(audio, 0xa5, sizeof(audio));
    CHECK(db_advance_audio(machine, 204U, audio, sizeof(audio), &audio_meta) == DB_OK &&
        audio_meta.format == DB_AUDIO_FORMAT_PCM16_LE && audio_meta.sample_rate == 44100U &&
        audio_meta.channels == 2U && audio_meta.frames == 204U && audio_meta.bytes == sizeof(audio) &&
        audio_meta.start_sample == 4U && audio_meta.end_sample == 208U &&
        check_semantic_audio(audio, 204U, 4U, expectations->sample_amplitude, second_audio_active));
    CHECK(db_inspect(machine, &after) == DB_OK && after.retired == before.retired && after.pc == before.pc);
    CHECK(db_copy_framebuffer(machine, response_after, 16U, &frame_meta) == DB_RESOURCE_EXHAUSTED);
    uint8_t invalid_image = 0U;
    CHECK(db_inspect(machine, &before) == DB_OK);
    CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_before, sizeof(response_before)) == DB_OK);
    CHECK(db_load(machine, &invalid_image, 1U, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_INVALID_ARGUMENT);
    CHECK(db_inspect(machine, &after) == DB_OK && same_snapshot(&before, &after));
    CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_after, sizeof(response_after)) == DB_OK &&
        memcmp(response_before, response_after, sizeof(response_before)) == 0);
    CHECK(db_copy_framebuffer(machine, frame, sizeof(frame), &frame_meta) == DB_OK &&
        check_frame(frame, pressed_pixel));
    CHECK(db_reset(machine) == DB_OK);
    CHECK(db_inspect(machine, &after) == DB_OK && after.loaded == 1U && after.retired == 0U &&
        after.pc == DB_SCENE_ENTRY && after.pending_branch == 0U && after.branch_target == 0U);
    CHECK(db_copy_framebuffer(machine, frame, sizeof(frame), &frame_meta) == DB_NO_OUTPUT);
    CHECK(db_read_memory(machine, CASE_RESPONSE_ADDRESS, response_after, sizeof(response_after)) == DB_OK);
    for (size_t i = 0U; i < sizeof(response_after); ++i) CHECK(response_after[i] == 0U);
    CHECK(db_read_memory(machine, UINT32_C(0xa0800100), audio, 16U) == DB_OK);
    for (size_t i = 0U; i < 16U; ++i) CHECK(audio[i] == 0U);
    CHECK(db_read_memory(machine, UINT32_C(0xa05f6c18), response_after, 4U) == DB_OK &&
        read_u32le(response_after) == 0U);
    CHECK(db_advance_audio(machine, 0U, NULL, 0U, &audio_meta) == DB_OK &&
        audio_meta.start_sample == 0U && audio_meta.end_sample == 0U);
    if (expectations->input_effect == EXPECT_INPUT_RESPONDS &&
        expectations->pressed_pixel_set == 0 && expectations->sample_amplitude == INT16_C(2048)) {
        CHECK(run_to_poll(machine, CASE_SETUP_WORK + CASE_POLL_ITERATION_WORK));
        CHECK(check_packet(machine, 0));
        CHECK(db_copy_framebuffer(machine, frame, sizeof(frame), &frame_meta) == DB_OK &&
            frame_meta.retired == CASE_SETUP_WORK + CASE_POLL_ITERATION_WORK && check_frame(frame, 0x07e0U));
        CHECK(test_maple_refusals(image, image_length) == 0);
        CHECK(test_aica_refusals(image, image_length) == 0);
        CHECK(test_audio_vectors() == 0);
        CHECK(test_replay_pair(image, image_length) == 0);
    }
    db_destroy(machine);
    return 0;
}

static int parse_pixel(const char *text, uint16_t *value) {
    if (text == NULL || strlen(text) != 6U || text[0] != '0' || text[1] != 'x') return 0;
    unsigned parsed = 0U;
    for (size_t i = 2U; i < 6U; ++i) {
        const char digit = text[i];
        unsigned nibble;
        if (digit >= '0' && digit <= '9') nibble = (unsigned)(digit - '0');
        else if (digit >= 'a' && digit <= 'f') nibble = (unsigned)(digit - 'a') + 10U;
        else if (digit >= 'A' && digit <= 'F') nibble = (unsigned)(digit - 'A') + 10U;
        else return 0;
        parsed = (parsed << 4U) | nibble;
    }
    *value = (uint16_t)parsed;
    return 1;
}

static int parse_sample(const char *text, int16_t *value) {
    if (text == NULL || text[0] == '\0') return 0;
    unsigned parsed = 0U;
    for (const char *at = text; *at != '\0'; ++at) {
        if (*at < '0' || *at > '9') return 0;
        const unsigned digit = (unsigned)(*at - '0');
        if (parsed > (32767U - digit) / 10U) return 0;
        parsed = parsed * 10U + digit;
    }
    *value = (int16_t)parsed;
    return 1;
}

int main(int argc, char **argv) {
    uint8_t image[DB_SCENE_IMAGE_MAX + 1U];
    size_t length = 0U;
    const char *fixture = NULL;
    semantic_expectations expectations = {EXPECT_INPUT_RESPONDS, UINT16_C(0), 0, INT16_C(2048)};
    int input_seen = 0, pixel_seen = 0, sample_seen = 0;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--fixture") == 0 && i + 1 < argc && fixture == NULL) {
            fixture = argv[++i];
        } else if (strcmp(argv[i], "--expect-input") == 0 && i + 1 < argc && input_seen == 0) {
            const char *value = argv[++i];
            if (strcmp(value, "responds") == 0) expectations.input_effect = EXPECT_INPUT_RESPONDS;
            else if (strcmp(value, "ignored") == 0) expectations.input_effect = EXPECT_INPUT_IGNORED;
            else if (strcmp(value, "unchanged") == 0) expectations.input_effect = EXPECT_INPUT_UNCHANGED;
            else goto usage;
            input_seen = 1;
        } else if (strcmp(argv[i], "--expect-pixel") == 0 && i + 1 < argc && pixel_seen == 0) {
            if (!parse_pixel(argv[++i], &expectations.pressed_pixel)) goto usage;
            expectations.pressed_pixel_set = 1;
            pixel_seen = 1;
        } else if (strcmp(argv[i], "--expect-sample") == 0 && i + 1 < argc && sample_seen == 0) {
            if (!parse_sample(argv[++i], &expectations.sample_amplitude)) goto usage;
            sample_seen = 1;
        } else {
            goto usage;
        }
    }
    if (expectations.input_effect == EXPECT_INPUT_UNCHANGED &&
        (pixel_seen == 0 || sample_seen == 0)) goto usage;
    if (fixture != NULL) {
        if (!read_fixture(fixture, image, sizeof(image), &length)) {
            fputs("fixture-read-failed\n", stderr);
            return 1;
        }
    } else {
        CHECK(image_from_words(case_interactive_guest_words,
            sizeof(case_interactive_guest_words) / sizeof(case_interactive_guest_words[0]),
            image, sizeof(image), &length));
    }
    CHECK(length <= DB_SCENE_IMAGE_MAX);
    CHECK(test_guest(image, length, &expectations) == 0);
    puts("PASS: original guest receives Maple GETCOND and drives VRAM plus PCM through separate APIs");
    return 0;

usage:
    (void)fprintf(stderr, "usage: %s [--fixture PATH [--expect-input responds|ignored|unchanged] [--expect-pixel 0xNNNN] [--expect-sample 0..32767]]\n", argv[0]);
    return 2;
}

