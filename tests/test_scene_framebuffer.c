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

/* Original source-built guest: 16-bit little-endian SH-4 words, followed by
 * byte-addressed 32-bit literals (low word first). The source rules are the
 * SH-4 MOV.L @(disp,PC), DT, BF and MOV.W forms checked in SCENE-CPU-VIDEO.md;
 * framebuffer/PVR addresses and RGB565 tuple follow its pinned KOS source.
 * RAM load/entry is 0x8c010000. Code and literals meet at byte 0x5c. Both BF
 * instructions use -5 halfwords back to their MOV.W.
 * Each page fill retires 4*76800=307200 instructions. The first framebuffer
 * boundary is exactly 614433 retired instructions; three more guest words
 * select byte offset 0x40000, at retired waypoint 614436. It repeats the last
 * VRAM sentinel store and writes one unrelated RAM word before PVR setup.
 * CFG2, SIZE, CFG1 and two equal FB_ADDR writes add five source writes; the two
 * VRAM fills and three sentinel writes make source_revision 153608 at page0.
 * The page1 FB_ADDR store makes 153609 at its waypoint. These counts are
 * manually derived from this word list and checked independently below. */
static const uint16_t case_two_page_guest_words[] = {
    UINT16_C(0xd016), UINT16_C(0xd117), UINT16_C(0xd217), UINT16_C(0x2011), UINT16_C(0x7002), UINT16_C(0x4210),
    UINT16_C(0x8bfb), UINT16_C(0xd013), UINT16_C(0xd315), UINT16_C(0x303c), UINT16_C(0xd115), UINT16_C(0x2011),
    UINT16_C(0xd015), UINT16_C(0xd116), UINT16_C(0xd211), UINT16_C(0x2011), UINT16_C(0x7002), UINT16_C(0x4210),
    UINT16_C(0x8bfb), UINT16_C(0xd012), UINT16_C(0xd313), UINT16_C(0x303c), UINT16_C(0xd113), UINT16_C(0x2011),
    UINT16_C(0x2011), UINT16_C(0xd013), UINT16_C(0xd113), UINT16_C(0x2012), UINT16_C(0xd013), UINT16_C(0xd114),
    UINT16_C(0x2012), UINT16_C(0xd014), UINT16_C(0xd114), UINT16_C(0x2012), UINT16_C(0xd014), UINT16_C(0xd115),
    UINT16_C(0x2012), UINT16_C(0xd015), UINT16_C(0xd115), UINT16_C(0x2012), UINT16_C(0x2012), UINT16_C(0xd115),
    UINT16_C(0xd012), UINT16_C(0x2012), UINT16_C(0xaffe), UINT16_C(0x0009), UINT16_C(0x0000), UINT16_C(0xa500),
    UINT16_C(0x1234), UINT16_C(0x0000), UINT16_C(0x2c00), UINT16_C(0x0001), UINT16_C(0x1e4a), UINT16_C(0x0000),
    UINT16_C(0xbeef), UINT16_C(0x0000), UINT16_C(0x0000), UINT16_C(0xa504), UINT16_C(0x5678), UINT16_C(0x0000),
    UINT16_C(0xc6d6), UINT16_C(0x0001), UINT16_C(0xa55a), UINT16_C(0x0000), UINT16_C(0x0000), UINT16_C(0x8c02),
    UINT16_C(0xfbad), UINT16_C(0xdeca), UINT16_C(0x8048), UINT16_C(0xa05f), UINT16_C(0x0009), UINT16_C(0x0000),
    UINT16_C(0x805c), UINT16_C(0xa05f), UINT16_C(0xbc9f), UINT16_C(0x0013), UINT16_C(0x8044), UINT16_C(0xa05f),
    UINT16_C(0x0005), UINT16_C(0x0000), UINT16_C(0x8050), UINT16_C(0xa05f), UINT16_C(0x0000), UINT16_C(0x0000),
    UINT16_C(0x0000), UINT16_C(0x0004)
};

enum {
    CASE_WORD_COUNT = sizeof(case_two_page_guest_words) / sizeof(case_two_page_guest_words[0]),
    CASE_SENTINEL0_LOW_WORD = 54,
    CASE_PAGE0_WORK = 614433,
    CASE_PAGE1_WORK = 614436,
    CASE_SOURCE_REVISION0 = 153608,
    CASE_SOURCE_REVISION1 = 153609,
    CASE_SENTINEL0_OFFSET = 0x1e4a,
    CASE_SENTINEL1_OFFSET = 0x1c6d6,
    CASE_SENTINEL0_ROW = 12,
    CASE_SENTINEL0_COLUMN = 37,
    CASE_SENTINEL1_ROW = 181,
    CASE_SENTINEL1_COLUMN = 299
};

static int guest_to_bytes(const uint16_t *words, size_t count, uint8_t *bytes,
                          size_t capacity, size_t *length) {
    if (count > capacity / 2U || count > SIZE_MAX / 2U) return 0;
    for (size_t i = 0U; i < count; ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0x00ff));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
    *length = count * 2U;
    return 1;
}

static int check_pixels(const uint8_t *frame, uint32_t vram_offset,
                        uint16_t background, uint32_t sentinel_row,
                        uint32_t sentinel_column, uint16_t sentinel,
                        char *diagnostic, size_t diagnostic_capacity) {
    for (uint32_t row = 0U; row < DB_FRAME_HEIGHT; ++row) {
        for (uint32_t column = 0U; column < DB_FRAME_WIDTH; ++column) {
            const uint16_t expected = row == sentinel_row && column == sentinel_column
                ? sentinel : background;
            const size_t at = (size_t)row * DB_FRAME_STRIDE_BYTES + (size_t)column * 2U;
            const uint16_t actual = (uint16_t)((uint16_t)frame[at] |
                ((uint16_t)frame[at + 1U] << 8U));
            if (actual != expected) {
                (void)snprintf(diagnostic, diagnostic_capacity,
                    "pixel-mismatch offset=0x%08x row=%u column=%u expected=0x%04x actual=0x%04x",
                    vram_offset, row, column, expected, actual);
                return 0;
            }
        }
    }
    diagnostic[0] = '\0';
    return 1;
}

static int check_descriptor(const db_framebuffer_snapshot *snapshot,
                            uint32_t offset, uint64_t revision, uint64_t retired) {
    return snapshot->width == DB_FRAME_WIDTH && snapshot->height == DB_FRAME_HEIGHT &&
        snapshot->stride_bytes == DB_FRAME_STRIDE_BYTES &&
        snapshot->format == DB_PIXEL_FORMAT_RGB565_LE && snapshot->valid == 1U &&
        snapshot->length_bytes == DB_FRAME_BYTES && snapshot->vram_offset == offset &&
        snapshot->source_revision == revision && snapshot->retired == retired;
}

static int same_machine_state(const db_snapshot *a, const db_snapshot *b) {
    if (memcmp(a->gpr, b->gpr, sizeof(a->gpr)) != 0) return 0;
    return a->pc == b->pc && a->loaded == b->loaded && a->retired == b->retired &&
        a->pending_branch == b->pending_branch && a->branch_target == b->branch_target &&
        a->t == b->t;
}

static int same_framebuffer_metadata(const db_framebuffer_snapshot *a,
                                    const db_framebuffer_snapshot *b) {
    return a->width == b->width && a->height == b->height &&
        a->stride_bytes == b->stride_bytes && a->format == b->format &&
        a->valid == b->valid && a->length_bytes == b->length_bytes &&
        a->vram_offset == b->vram_offset && a->source_revision == b->source_revision &&
        a->retired == b->retired;
}

static int refused_copy_preserves(const db_machine *machine, db_status expected,
                                  size_t capacity) {
    uint8_t output[DB_FRAME_BYTES + 16U];
    uint8_t output_before[sizeof(output)];
    db_framebuffer_snapshot metadata, metadata_before;
    db_snapshot state_before, state_after;
    memset(output, 0xa5, sizeof(output));
    memcpy(output_before, output, sizeof(output));
    memset(&metadata, 0x5a, sizeof(metadata));
    metadata_before = metadata;
    if (db_inspect(machine, &state_before) != DB_OK) return 0;
    if (db_copy_framebuffer(machine, output, capacity, &metadata) != expected) return 0;
    if (memcmp(output, output_before, sizeof(output)) != 0 ||
        !same_framebuffer_metadata(&metadata, &metadata_before)) return 0;
    if (db_inspect(machine, &state_after) != DB_OK ||
        !same_machine_state(&state_before, &state_after)) return 0;
    return 1;
}

static const uint16_t case_pvr_setup_words[] = {
    UINT16_C(0xd005), UINT16_C(0xd106), UINT16_C(0x2012),
    UINT16_C(0xd006), UINT16_C(0xd106), UINT16_C(0x2012),
    UINT16_C(0xd006), UINT16_C(0xd107), UINT16_C(0x2012),
    UINT16_C(0xd007), UINT16_C(0xd107), UINT16_C(0x2012),
    UINT16_C(0x8044), UINT16_C(0xa05f), UINT16_C(0x0005), UINT16_C(0x0000),
    UINT16_C(0x8048), UINT16_C(0xa05f), UINT16_C(0x0009), UINT16_C(0x0000),
    UINT16_C(0x805c), UINT16_C(0xa05f), UINT16_C(0xbc9f), UINT16_C(0x0013),
    UINT16_C(0x8050), UINT16_C(0xa05f), UINT16_C(0x0000), UINT16_C(0x0000)
};

static void set_word_pair(uint16_t *words, size_t low_word, uint32_t value) {
    words[low_word] = (uint16_t)(value & UINT32_C(0xffff));
    words[low_word + 1U] = (uint16_t)(value >> 16U);
}

static int create_configured_machine(uint32_t cfg1, uint32_t cfg2, uint32_t size,
                                     uint32_t address, db_machine **out) {
    uint16_t words[sizeof(case_pvr_setup_words) / sizeof(case_pvr_setup_words[0])];
    uint8_t bytes[sizeof(words)];
    size_t length = 0U;
    memcpy(words, case_pvr_setup_words, sizeof(words));
    set_word_pair(words, 14U, cfg1);
    set_word_pair(words, 18U, cfg2);
    set_word_pair(words, 22U, size);
    set_word_pair(words, 26U, address);
    if (!guest_to_bytes(words, sizeof(words) / sizeof(words[0]), bytes, sizeof(bytes), &length))
        return 0;
    if (db_create(DB_SCENE_PROFILE_ID, out) != DB_OK || *out == NULL) return 0;
    if (db_load(*out, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK) return 0;
    db_run_result result;
    if (db_run(*out, 12U, &result) != DB_OK || result.stop != DB_STOP_BUDGET ||
        result.retired != 12U) return 0;
    return 1;
}

static int test_snapshot_refusals(void) {
    db_machine *machine = NULL;
    uint8_t output[DB_FRAME_BYTES + 16U];
    uint8_t output_before[sizeof(output)];
    db_framebuffer_snapshot metadata, metadata_before;

    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(refused_copy_preserves(machine, DB_NO_OUTPUT, sizeof(output)));
    memset(output, 0x33, sizeof(output));
    memcpy(output_before, output, sizeof(output));
    memset(&metadata, 0x71, sizeof(metadata));
    metadata_before = metadata;
    CHECK(db_copy_framebuffer(machine, output, sizeof(output), NULL) == DB_INVALID_ARGUMENT);
    CHECK(memcmp(output, output_before, sizeof(output)) == 0);
    CHECK(db_copy_framebuffer(machine, NULL, sizeof(output), &metadata) == DB_INVALID_ARGUMENT);
    CHECK(same_framebuffer_metadata(&metadata, &metadata_before));
    CHECK(db_copy_framebuffer(NULL, output, sizeof(output), &metadata) == DB_INVALID_ARGUMENT);
    CHECK(db_copy_framebuffer(NULL, output, sizeof(output), &metadata) == DB_INVALID_ARGUMENT);
    db_destroy(machine);

    CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(refused_copy_preserves(machine, DB_UNSUPPORTED, sizeof(output)));
    db_destroy(machine);

    CHECK(create_configured_machine(5U, 9U, UINT32_C(0x0013bc9f), 0U, &machine));
    CHECK(refused_copy_preserves(machine, DB_RESOURCE_EXHAUSTED, 0U));
    CHECK(refused_copy_preserves(machine, DB_RESOURCE_EXHAUSTED, DB_FRAME_BYTES - 1U));
    memset(output, 0xa5, sizeof(output));
    CHECK(db_copy_framebuffer(machine, output, DB_FRAME_BYTES, &metadata) == DB_OK);
    CHECK(check_descriptor(&metadata, 0U, 4U, 12U));
    CHECK(output[DB_FRAME_BYTES] == 0xa5U && output[DB_FRAME_BYTES + 15U] == 0xa5U);
    db_destroy(machine);

    const struct {
        uint32_t cfg1, cfg2, size, address;
        db_status status;
    } refusals[] = {
        {4U, 9U, UINT32_C(0x0013bc9f), 0U, DB_NO_OUTPUT},
        {7U, 9U, UINT32_C(0x0013bc9f), 0U, DB_UNSUPPORTED},
        {5U, 8U, UINT32_C(0x0013bc9f), 0U, DB_UNSUPPORTED},
        {5U, 9U, 0U, 0U, DB_UNSUPPORTED},
        {5U, 9U, UINT32_C(0x0013bc9f), 2U, DB_UNSUPPORTED},
        {5U, 9U, UINT32_C(0x0013bc9f), DB_SCENE_VRAM_SIZE, DB_UNSUPPORTED},
        {5U, 9U, UINT32_C(0x0013bc9f), DB_SCENE_VRAM_SIZE - DB_FRAME_BYTES + 4U, DB_UNSUPPORTED},
        {5U, 9U, UINT32_C(0x0013bc9f), UINT32_C(0xfffffffc), DB_UNSUPPORTED}
    };
    for (size_t i = 0U; i < sizeof(refusals) / sizeof(refusals[0]); ++i) {
        machine = NULL;
        CHECK(create_configured_machine(refusals[i].cfg1, refusals[i].cfg2,
            refusals[i].size, refusals[i].address, &machine));
        CHECK(refused_copy_preserves(machine, refusals[i].status, sizeof(output)));
        db_destroy(machine);
    }
    return 0;
}

static void put_word(uint8_t *bytes, size_t offset, uint16_t word) {
    bytes[offset] = (uint8_t)(word & UINT16_C(0x00ff));
    bytes[offset + 1U] = (uint8_t)(word >> 8U);
}

static void put_u32(uint8_t *bytes, size_t offset, uint32_t value) {
    for (unsigned i = 0U; i < 4U; ++i) bytes[offset + i] = (uint8_t)(value >> (8U * i));
}

static int create_loaded_scene(db_machine **machine, const uint8_t *image,
                               size_t length, uint32_t address, uint32_t entry) {
    if (db_create(DB_SCENE_PROFILE_ID, machine) != DB_OK || *machine == NULL) return 0;
    return db_load(*machine, image, length, address, entry) == DB_OK;
}

static int build_single_memory_guest(uint32_t address, uint32_t value,
                                     unsigned width, uint8_t *bytes,
                                     size_t capacity, size_t *length) {
    uint16_t words[8] = {
        UINT16_C(0xd101), UINT16_C(0xd202), UINT16_C(0x0009), UINT16_C(0x0009),
        0U, 0U, 0U, 0U
    };
    if (width != 1U && width != 2U && width != 4U) return 0;
    words[2] = (uint16_t)(UINT16_C(0x2120) | (uint16_t)(width == 1U ? 0U : width == 2U ? 1U : 2U));
    words[4] = (uint16_t)(address & UINT32_C(0xffff));
    words[5] = (uint16_t)(address >> 16U);
    words[6] = (uint16_t)(value & UINT32_C(0xffff));
    words[7] = (uint16_t)(value >> 16U);
    return guest_to_bytes(words, sizeof(words) / sizeof(words[0]), bytes, capacity, length);
}

static int build_fault_after_pvr_guest(uint32_t bad_address, unsigned width,
                                       uint8_t *bytes, size_t capacity,
                                       size_t *length) {
    uint16_t words[36] = {0};
    const uint32_t literals[10] = {
        DB_PVR_FB_CFG_1, 5U, DB_PVR_FB_CFG_2, 9U,
        DB_PVR_FB_SIZE, UINT32_C(0x0013bc9f), DB_PVR_FB_ADDR, 0U,
        bad_address, UINT32_C(0xdeadbeef)
    };
    const size_t literal_start = 32U;
    const unsigned width_code = width == 1U ? 0U : width == 2U ? 1U : 2U;
    if (width != 1U && width != 2U && width != 4U) return 0;
    for (size_t i = 0U; i < 4U; ++i) {
        const size_t address_index = i * 3U;
        const size_t value_index = address_index + 1U;
        const uint32_t address_base = (uint32_t)(((address_index * 2U + 4U) & ~(size_t)3U));
        const uint32_t value_base = (uint32_t)(((value_index * 2U + 4U) & ~(size_t)3U));
        words[address_index] = (uint16_t)(UINT16_C(0xd000) |
            (uint16_t)((literal_start + i * 8U - address_base) / 4U));
        words[value_index] = (uint16_t)(UINT16_C(0xd100) |
            (uint16_t)((literal_start + i * 8U + 4U - value_base) / 4U));
        words[address_index + 2U] = UINT16_C(0x2012);
    }
    const size_t bad_address_index = 12U;
    const size_t bad_value_index = 13U;
    const uint32_t bad_address_base = (uint32_t)(((bad_address_index * 2U + 4U) & ~(size_t)3U));
    const uint32_t bad_value_base = (uint32_t)(((bad_value_index * 2U + 4U) & ~(size_t)3U));
    words[bad_address_index] = (uint16_t)(UINT16_C(0xd100) |
        (uint16_t)((literal_start + 8U * 4U - bad_address_base) / 4U));
    words[bad_value_index] = (uint16_t)(UINT16_C(0xd200) |
        (uint16_t)((literal_start + 9U * 4U - bad_value_base) / 4U));
    words[14] = (uint16_t)(UINT16_C(0x2120) | width_code);
    for (size_t i = 0U; i < 10U; ++i) set_word_pair(words, 16U + i * 2U, literals[i]);
    return guest_to_bytes(words, sizeof(words) / sizeof(words[0]), bytes, capacity, length);
}

static int test_cpu_scene_subset(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot state, before, after;
    uint8_t bytes[2048];
    size_t length = 0U;

    /* A PC literal at PC%4==0 and one at PC%4==2 share the aligned base. */
    const uint16_t aligned_literals[] = {
        UINT16_C(0xd101), UINT16_C(0xd201), UINT16_C(0x0009), UINT16_C(0x0009),
        UINT16_C(0x5678), UINT16_C(0x1234)
    };
    CHECK(guest_to_bytes(aligned_literals, 6U, bytes, sizeof(bytes), &length));
    CHECK(create_loaded_scene(&machine, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY));
    CHECK(db_run(machine, 2U, &result) == DB_OK && result.retired == 2U);
    CHECK(db_inspect(machine, &state) == DB_OK && state.gpr[1] == UINT32_C(0x12345678) &&
        state.gpr[2] == UINT32_C(0x12345678) && state.pc == DB_SCENE_ENTRY + 4U);

    /* Displacement zero and the largest encodable positive displacement. */
    const uint16_t displacement_zero[] = {
        UINT16_C(0xd100), UINT16_C(0x0009), UINT16_C(0x89ab), UINT16_C(0xcdef)
    };
    CHECK(guest_to_bytes(displacement_zero, 4U, bytes, sizeof(bytes), &length));
    CHECK(db_load(machine, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(db_inspect(machine, &state) == DB_OK && state.gpr[1] == UINT32_C(0xcdef89ab));
    memset(bytes, 0, sizeof(bytes));
    put_word(bytes, 0U, UINT16_C(0xd1ff));
    put_u32(bytes, 1024U, UINT32_C(0xdeadbeef));
    CHECK(db_load(machine, bytes, 1028U, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(db_inspect(machine, &state) == DB_OK && state.gpr[1] == UINT32_C(0xdeadbeef));

    /* A literal at the end of mapped RAM faults before register/PC/work changes. */
    const uint8_t literal_fault[] = {0x00U, 0xd1U};
    const uint32_t literal_pc = DB_SCENE_RAM_BASE + DB_SCENE_RAM_SIZE - 2U;
    CHECK(db_load(machine, literal_fault, sizeof(literal_fault), literal_pc, literal_pc) == DB_OK);
    CHECK(db_inspect(machine, &before) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.stop == DB_STOP_LOAD_FAULT &&
        result.retired == 0U && result.fault_address == DB_SCENE_RAM_BASE + DB_SCENE_RAM_SIZE);
    CHECK(db_inspect(machine, &after) == DB_OK && same_machine_state(&before, &after));

    /* MOV.L @(disp,PC),Rn is explicitly refused in an occupied delay slot. */
    const uint16_t literal_delay[] = {UINT16_C(0xa000), UINT16_C(0xd100), UINT16_C(0x0009)};
    CHECK(guest_to_bytes(literal_delay, 3U, bytes, sizeof(bytes), &length));
    CHECK(db_load(machine, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(db_inspect(machine, &before) == DB_OK && before.pending_branch == 1U &&
        before.branch_target == DB_SCENE_ENTRY + 4U && before.pc == DB_SCENE_ENTRY + 2U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.stop == DB_STOP_ILLEGAL_SLOT && result.retired == 0U);
    CHECK(db_inspect(machine, &after) == DB_OK && same_machine_state(&before, &after));

    /* DT decrements modulo 2^32; T is normalized and each budget boundary is visible. */
    const uint16_t dt_words[] = {
        UINT16_C(0xe102), UINT16_C(0x4110), UINT16_C(0xe101),
        UINT16_C(0x4110), UINT16_C(0xe100), UINT16_C(0x4110)
    };
    CHECK(guest_to_bytes(dt_words, 6U, bytes, sizeof(bytes), &length));
    CHECK(db_load(machine, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && db_inspect(machine, &state) == DB_OK &&
        state.gpr[1] == 2U && state.t == 0U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && db_inspect(machine, &state) == DB_OK &&
        state.gpr[1] == 1U && state.t == 0U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && db_inspect(machine, &state) == DB_OK &&
        state.gpr[1] == 1U && state.t == 0U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && db_inspect(machine, &state) == DB_OK &&
        state.gpr[1] == 0U && state.t == 1U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && db_inspect(machine, &state) == DB_OK &&
        state.gpr[1] == 0U && state.t == 1U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && db_inspect(machine, &state) == DB_OK &&
        state.gpr[1] == UINT32_MAX && state.t == 0U);

    /* BF taken/no-delay, not taken/T preservation, and a negative signed displacement. */
    const uint16_t bf_words[] = {
        UINT16_C(0xe100), UINT16_C(0x8b00), UINT16_C(0xe263), UINT16_C(0xe101),
        UINT16_C(0x4110), UINT16_C(0x8b01), UINT16_C(0xe307)
    };
    CHECK(guest_to_bytes(bf_words, 7U, bytes, sizeof(bytes), &length));
    CHECK(db_load(machine, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && db_inspect(machine, &state) == DB_OK &&
        state.pc == DB_SCENE_ENTRY + 6U && state.gpr[2] == 0U && state.t == 0U &&
        state.pending_branch == 0U && state.branch_target == 0U);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && db_inspect(machine, &state) == DB_OK &&
        state.gpr[1] == 0U && state.t == 1U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && db_inspect(machine, &state) == DB_OK &&
        state.pc == DB_SCENE_ENTRY + 12U && state.t == 1U && state.pending_branch == 0U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && db_inspect(machine, &state) == DB_OK && state.gpr[3] == 7U);
    const uint16_t bf_negative[] = {UINT16_C(0xe100), UINT16_C(0x4110), UINT16_C(0x8bfc)};
    CHECK(guest_to_bytes(bf_negative, 3U, bytes, sizeof(bytes), &length));
    CHECK(db_load(machine, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(machine, 3U, &result) == DB_OK && result.retired == 3U);
    CHECK(db_inspect(machine, &state) == DB_OK && state.pc == DB_SCENE_ENTRY &&
        state.gpr[1] == UINT32_MAX && state.t == 0U && state.pending_branch == 0U);

    /* Conditional control flow in an occupied delayed slot is rejected atomically. */
    const uint16_t branch_delay[] = {UINT16_C(0xa000), UINT16_C(0x8b00), UINT16_C(0x0009)};
    CHECK(guest_to_bytes(branch_delay, 3U, bytes, sizeof(bytes), &length));
    CHECK(db_load(machine, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(db_inspect(machine, &before) == DB_OK && before.pending_branch == 1U);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.stop == DB_STOP_ILLEGAL_SLOT && result.retired == 0U);
    CHECK(db_inspect(machine, &after) == DB_OK && same_machine_state(&before, &after));
    db_destroy(machine);

    /* Scene-only instructions do not silently expand the diagnostic CPU profile. */
    CHECK(db_create(DB_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    const uint8_t scene_only[] = {0x00U, 0xd1U};
    CHECK(db_load(machine, scene_only, sizeof(scene_only), DB_RAM_BASE, DB_RAM_BASE) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.stop == DB_STOP_UNSUPPORTED_OPCODE &&
        result.retired == 0U);
    db_destroy(machine);
    return 0;
}

static int test_bus_and_load_bounds(void) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot before, after;
    uint8_t bytes[DB_SCENE_IMAGE_MAX + 2U];
    uint8_t check[8];
    size_t length = 0U;

    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    memset(check, 0xa5, sizeof(check));
    CHECK(db_read_memory(machine, DB_SCENE_RAM_BASE, check, 1U) == DB_OK && check[0] == 0U);
    CHECK(db_read_memory(machine, DB_SCENE_RAM_BASE + DB_SCENE_RAM_SIZE - 1U, check, 1U) == DB_OK && check[0] == 0U);
    CHECK(db_read_memory(machine, DB_SCENE_RAM_BASE + DB_SCENE_RAM_SIZE, check, 1U) == DB_INVALID_ARGUMENT && check[0] == 0U);
    CHECK(db_read_memory(machine, UINT32_MAX, check, SIZE_MAX) == DB_INVALID_ARGUMENT && check[0] == 0U);
    CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE, check, 1U) == DB_OK && check[0] == 0U);
    CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE + DB_SCENE_VRAM_SIZE - 1U, check, 1U) == DB_OK && check[0] == 0U);
    CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE + DB_SCENE_VRAM_SIZE, check, 1U) == DB_INVALID_ARGUMENT && check[0] == 0U);

    /* The image cap is inclusive; every rejected replacement preserves state and RAM. */
    memset(bytes, 0, sizeof(bytes));
    put_word(bytes, 0U, UINT16_C(0x0009));
    CHECK(db_load(machine, bytes, DB_SCENE_IMAGE_MAX, DB_SCENE_RAM_BASE, DB_SCENE_RAM_BASE) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    for (unsigned i = 0U; i < 8U; ++i) check[i] = (uint8_t)(0x80U + i);
    const struct {
        const uint8_t *bytes;
        size_t length;
        uint32_t address, entry;
    } bad_loads[] = {
        {bytes, 0U, DB_SCENE_RAM_BASE, DB_SCENE_RAM_BASE},
        {bytes, 1U, DB_SCENE_RAM_BASE, DB_SCENE_RAM_BASE},
        {bytes, DB_SCENE_IMAGE_MAX + 2U, DB_SCENE_RAM_BASE, DB_SCENE_RAM_BASE},
        {bytes, 2U, DB_SCENE_RAM_BASE + 1U, DB_SCENE_RAM_BASE + 1U},
        {bytes, 2U, DB_SCENE_RAM_BASE, DB_SCENE_RAM_BASE + 1U},
        {bytes, 2U, DB_SCENE_RAM_BASE, DB_SCENE_RAM_BASE + 2U},
        {bytes, 4U, DB_SCENE_RAM_BASE + DB_SCENE_RAM_SIZE - 2U, DB_SCENE_RAM_BASE + DB_SCENE_RAM_SIZE - 2U},
        {bytes, 4U, UINT32_MAX - 1U, UINT32_MAX - 1U}
    };
    for (size_t i = 0U; i < sizeof(bad_loads) / sizeof(bad_loads[0]); ++i) {
        CHECK(db_inspect(machine, &before) == DB_OK);
        CHECK(db_read_memory(machine, DB_SCENE_RAM_BASE, check, sizeof(check)) == DB_OK);
        const uint8_t original[sizeof(check)] = {0x09U, 0x00U, 0U, 0U, 0U, 0U, 0U, 0U};
        CHECK(memcmp(check, original, sizeof(check)) == 0);
        CHECK(db_load(machine, bad_loads[i].bytes, bad_loads[i].length,
            bad_loads[i].address, bad_loads[i].entry) == DB_INVALID_ARGUMENT);
        CHECK(db_inspect(machine, &after) == DB_OK && same_machine_state(&before, &after));
        CHECK(db_read_memory(machine, DB_SCENE_RAM_BASE, check, sizeof(check)) == DB_OK &&
            memcmp(check, original, sizeof(check)) == 0);
    }
    CHECK(db_load(machine, NULL, 2U, DB_SCENE_RAM_BASE, DB_SCENE_RAM_BASE) == DB_INVALID_ARGUMENT);

    /* Byte/word/longword accesses are little-endian; the last in-range longword works. */
    CHECK(build_single_memory_guest(DB_SCENE_VRAM_BASE + DB_SCENE_VRAM_SIZE - 4U,
        UINT32_C(0x89abcdef), 4U, bytes, sizeof(bytes), &length));
    CHECK(db_load(machine, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(machine, 3U, &result) == DB_OK && result.retired == 3U);
    CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE + DB_SCENE_VRAM_SIZE - 4U,
        check, 4U) == DB_OK && check[0] == 0xefU && check[1] == 0xcdU &&
        check[2] == 0xabU && check[3] == 0x89U);

    const uint16_t byte_word_stores[] = {
        UINT16_C(0xd103), UINT16_C(0xe2ab), UINT16_C(0x2120), UINT16_C(0x7101),
        UINT16_C(0xd202), UINT16_C(0x2121), UINT16_C(0x0009), UINT16_C(0x0000),
        UINT16_C(0x0001), UINT16_C(0xa500), UINT16_C(0xcdef), UINT16_C(0x0000)
    };
    CHECK(guest_to_bytes(byte_word_stores, 12U, bytes, sizeof(bytes), &length));
    CHECK(db_load(machine, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(machine, 6U, &result) == DB_OK && result.retired == 6U);
    CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE, check, 5U) == DB_OK &&
        check[0] == 0U && check[1] == 0xabU && check[2] == 0xefU &&
        check[3] == 0xcdU && check[4] == 0U);

    /* Faulting unaligned, one-past-VRAM, wrong-width-PVR and unknown-PVR stores do not retire. */
    const struct {
        uint32_t address;
        uint32_t value;
        unsigned width;
    } bad_stores[] = {
        {DB_SCENE_VRAM_BASE + 1U, UINT32_C(0x1234), 2U},
        {DB_SCENE_VRAM_BASE + DB_SCENE_VRAM_SIZE, UINT32_C(0x12345678), 4U},
        {DB_PVR_FB_CFG_1, 5U, 2U},
        {DB_PVR_BASE, UINT32_C(0x12345678), 4U},
        {DB_PVR_FB_CFG_1 + 1U, 5U, 4U}
    };
    for (size_t i = 0U; i < sizeof(bad_stores) / sizeof(bad_stores[0]); ++i) {
        CHECK(build_single_memory_guest(bad_stores[i].address, bad_stores[i].value,
            bad_stores[i].width, bytes, sizeof(bytes), &length));
        CHECK(db_load(machine, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
        CHECK(db_run(machine, 2U, &result) == DB_OK && result.retired == 2U);
        CHECK(db_inspect(machine, &before) == DB_OK);
        CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 0U &&
            result.stop == DB_STOP_STORE_FAULT && result.pc == before.pc &&
            result.fault_address == bad_stores[i].address);
        CHECK(db_inspect(machine, &after) == DB_OK && same_machine_state(&before, &after));
    }

    /* Bus-load faults preserve the destination register and the faulting PC. */
    uint16_t load_words[8] = {
        UINT16_C(0xd101), UINT16_C(0x6212), UINT16_C(0x0009), UINT16_C(0x0009),
        0U, 0U, 0U, 0U
    };
    load_words[4] = (uint16_t)((DB_SCENE_VRAM_BASE + DB_SCENE_VRAM_SIZE) & UINT32_C(0xffff));
    load_words[5] = (uint16_t)((DB_SCENE_VRAM_BASE + DB_SCENE_VRAM_SIZE) >> 16U);
    CHECK(guest_to_bytes(load_words, 8U, bytes, sizeof(bytes), &length));
    CHECK(db_load(machine, bytes, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK);
    CHECK(db_inspect(machine, &before) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.stop == DB_STOP_LOAD_FAULT && result.retired == 0U);
    CHECK(db_inspect(machine, &after) == DB_OK && same_machine_state(&before, &after));

    /* A final valid halfword fetch is followed by a precise one-past-end fetch stop. */
    const uint8_t last_nop[] = {0x09U, 0x00U};
    const uint32_t last_pc = DB_SCENE_RAM_BASE + DB_SCENE_RAM_SIZE - 2U;
    CHECK(db_load(machine, last_nop, sizeof(last_nop), last_pc, last_pc) == DB_OK);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(db_inspect(machine, &before) == DB_OK && before.pc == DB_SCENE_RAM_BASE + DB_SCENE_RAM_SIZE);
    CHECK(db_run(machine, 1U, &result) == DB_OK && result.stop == DB_STOP_FETCH_FAULT && result.retired == 0U);
    CHECK(db_inspect(machine, &after) == DB_OK && same_machine_state(&before, &after));
    db_destroy(machine);

    /* Recognized PVR registers expose only aligned 32-bit reads. */
    CHECK(create_configured_machine(5U, 9U, UINT32_C(0x0013bc9f), 0U, &machine));
    memset(check, 0xa5, sizeof(check));
    CHECK(db_read_memory(machine, DB_PVR_FB_CFG_1, check, 4U) == DB_OK &&
        check[0] == 5U && check[1] == 0U && check[2] == 0U && check[3] == 0U);
    memset(check, 0xa5, sizeof(check));
    CHECK(db_read_memory(machine, DB_PVR_FB_CFG_1, check, 2U) == DB_INVALID_ARGUMENT &&
        check[0] == 0xa5U && check[1] == 0xa5U);
    CHECK(db_read_memory(machine, DB_PVR_BASE, check, 4U) == DB_INVALID_ARGUMENT && check[0] == 0xa5U);
    CHECK(db_read_memory(machine, DB_PVR_FB_CFG_1 + 1U, check, 4U) == DB_INVALID_ARGUMENT && check[0] == 0xa5U);
    db_destroy(machine);
    return 0;
}

static int test_reset_and_instances(void) {
    db_machine *a = NULL, *b = NULL, *c = NULL, *d = NULL;
    db_run_result result;
    db_snapshot b_before, b_after, state;
    db_framebuffer_snapshot first_metadata, reset_metadata, after_reject_metadata;
    uint8_t image[CASE_WORD_COUNT * 2U], original[CASE_WORD_COUNT * 2U];
    uint8_t other_image[] = {0x02U, 0xe1U, 0x10U, 0x41U};
    uint8_t nop[] = {0x09U, 0x00U};
    uint8_t sample[16], frame_before[DB_FRAME_BYTES], frame_after[DB_FRAME_BYTES];
    size_t image_length = 0U;

    CHECK(guest_to_bytes(case_two_page_guest_words, CASE_WORD_COUNT,
        image, sizeof(image), &image_length));
    memcpy(original, image, image_length);
    CHECK(db_create(DB_SCENE_PROFILE_ID, &a) == DB_OK && a != NULL);
    CHECK(db_create(DB_SCENE_PROFILE_ID, &b) == DB_OK && b != NULL);
    CHECK(db_load(a, image, image_length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_load(b, other_image, sizeof(other_image), DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    memset(image, 0xff, image_length); /* Both machines retain their own accepted copies. */
    CHECK(db_inspect(b, &b_before) == DB_OK && b_before.loaded == 1U && b_before.retired == 0U);
    CHECK(db_run(a, CASE_PAGE0_WORK, &result) == DB_OK && result.retired == CASE_PAGE0_WORK);
    CHECK(db_inspect(b, &b_after) == DB_OK && same_machine_state(&b_before, &b_after));
    CHECK(db_read_memory(b, DB_SCENE_VRAM_BASE, sample, 4U) == DB_OK &&
        sample[0] == 0U && sample[1] == 0U && sample[2] == 0U && sample[3] == 0U);
    CHECK(db_copy_framebuffer(a, frame_before, sizeof(frame_before), &first_metadata) == DB_OK);
    CHECK(check_descriptor(&first_metadata, 0U, CASE_SOURCE_REVISION0, CASE_PAGE0_WORK));

    /* Rejected replacement leaves the running guest and accepted image intact. */
    CHECK(db_inspect(a, &state) == DB_OK);
    CHECK(db_load(a, image, 0U, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_INVALID_ARGUMENT);
    CHECK(db_inspect(a, &b_after) == DB_OK && same_machine_state(&state, &b_after));
    CHECK(db_copy_framebuffer(a, frame_after, sizeof(frame_after), &after_reject_metadata) == DB_OK &&
        same_framebuffer_metadata(&first_metadata, &after_reject_metadata) &&
        memcmp(frame_before, frame_after, sizeof(frame_before)) == 0);

    CHECK(db_reset(a) == DB_OK);
    CHECK(db_inspect(a, &state) == DB_OK && state.pc == DB_SCENE_ENTRY && state.loaded == 1U &&
        state.retired == 0U && state.t == 0U && state.pending_branch == 0U && state.branch_target == 0U);
    CHECK(refused_copy_preserves(a, DB_NO_OUTPUT, DB_FRAME_BYTES));
    CHECK(db_read_memory(a, DB_SCENE_ENTRY, sample, sizeof(sample)) == DB_OK &&
        memcmp(sample, original, sizeof(sample)) == 0);
    CHECK(db_read_memory(a, DB_SCENE_VRAM_BASE, sample, 4U) == DB_OK &&
        sample[0] == 0U && sample[1] == 0U && sample[2] == 0U && sample[3] == 0U);
    CHECK(db_read_memory(a, DB_PVR_FB_CFG_1, sample, 4U) == DB_OK &&
        sample[0] == 0U && sample[1] == 0U && sample[2] == 0U && sample[3] == 0U);
    CHECK(db_run(a, CASE_PAGE0_WORK, &result) == DB_OK && result.retired == CASE_PAGE0_WORK);
    CHECK(db_copy_framebuffer(a, frame_after, sizeof(frame_after), &reset_metadata) == DB_OK &&
        check_descriptor(&reset_metadata, 0U, CASE_SOURCE_REVISION0, CASE_PAGE0_WORK) &&
        same_framebuffer_metadata(&first_metadata, &reset_metadata) &&
        memcmp(frame_before, frame_after, sizeof(frame_before)) == 0);

    /* Running and destroying either instance never borrows another's storage. */
    CHECK(db_run(b, 1U, &result) == DB_OK && db_inspect(b, &state) == DB_OK && state.gpr[1] == 2U);
    db_destroy(a);
    CHECK(db_run(b, 1U, &result) == DB_OK && db_inspect(b, &state) == DB_OK &&
        state.gpr[1] == 1U && state.t == 0U);
    db_destroy(b);

    CHECK(db_create(DB_SCENE_PROFILE_ID, &c) == DB_OK && c != NULL);
    CHECK(db_create(DB_SCENE_PROFILE_ID, &d) == DB_OK && d != NULL);
    CHECK(db_load(c, nop, sizeof(nop), DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_load(d, nop, sizeof(nop), DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    db_destroy(d);
    CHECK(db_run(c, 1U, &result) == DB_OK && result.retired == 1U);
    CHECK(db_reset(c) == DB_OK);
    CHECK(db_run(c, 1U, &result) == DB_OK && result.retired == 1U);
    db_destroy(c);
    return 0;
}

static int test_fault_revision_postconditions(void) {
    const struct {
        uint32_t address;
        unsigned width;
    } faults[] = {
        {DB_SCENE_VRAM_BASE + DB_SCENE_VRAM_SIZE, 4U},
        {DB_PVR_BASE, 4U},
        {DB_PVR_FB_CFG_1, 2U}
    };
    for (size_t i = 0U; i < sizeof(faults) / sizeof(faults[0]); ++i) {
        db_machine *machine = NULL;
        db_run_result result;
        db_snapshot before, after;
        db_framebuffer_snapshot metadata;
        uint8_t image[128], frame[DB_FRAME_BYTES], register_bytes[4];
        size_t length = 0U;
        CHECK(build_fault_after_pvr_guest(faults[i].address, faults[i].width,
            image, sizeof(image), &length));
        CHECK(create_loaded_scene(&machine, image, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY));
        CHECK(db_run(machine, 14U, &result) == DB_OK && result.retired == 14U &&
            result.cumulative_retired == 14U);
        CHECK(db_inspect(machine, &before) == DB_OK && before.pc == DB_SCENE_ENTRY + 28U);
        CHECK(db_run(machine, 1U, &result) == DB_OK && result.stop == DB_STOP_STORE_FAULT &&
            result.retired == 0U && result.fault_address == faults[i].address);
        CHECK(db_inspect(machine, &after) == DB_OK && same_machine_state(&before, &after));
        CHECK(db_copy_framebuffer(machine, frame, sizeof(frame), &metadata) == DB_OK &&
            check_descriptor(&metadata, 0U, 4U, 14U));
        CHECK(frame[0] == 0U && frame[DB_FRAME_BYTES - 1U] == 0U);
        CHECK(db_read_memory(machine, DB_PVR_FB_CFG_1, register_bytes,
            sizeof(register_bytes)) == DB_OK && register_bytes[0] == 5U &&
            register_bytes[1] == 0U && register_bytes[2] == 0U && register_bytes[3] == 0U);
        db_destroy(machine);
    }
    return 0;
}

static int run_guest(const uint8_t *image, size_t image_length, int wrong_expectation,
                     int test_mutant, int mutated_expectation) {
    db_machine *machine = NULL;
    db_run_result result;
    db_snapshot before_copy, after_copy;
    db_framebuffer_snapshot snapshot0, snapshot1;
    uint8_t frame0[DB_FRAME_BYTES + 16U];
    uint8_t frame1[DB_FRAME_BYTES + 16U];
    uint8_t samples[4];
    char diagnostic[160];
    const uint16_t sentinel0_expectation = mutated_expectation != 0
        ? UINT16_C(0x7e57) : UINT16_C(0xbeef);

    CHECK(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK && machine != NULL);
    CHECK(db_load(machine, image, image_length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    CHECK(db_run(machine, CASE_PAGE0_WORK, &result) == DB_OK &&
        result.stop == DB_STOP_BUDGET && result.requested == CASE_PAGE0_WORK &&
        result.retired == CASE_PAGE0_WORK && result.cumulative_retired == CASE_PAGE0_WORK);
    CHECK(db_inspect(machine, &before_copy) == DB_OK &&
        before_copy.retired == CASE_PAGE0_WORK && before_copy.t == 1U &&
        before_copy.pending_branch == 0U);

    /* Independent guest-memory checks prove stores reached raw P2 VRAM before
     * snapshots are consulted; neither expected pixels nor pixels come from host drawing. */
    CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE, samples, sizeof(samples)) == DB_OK &&
        samples[0] == 0x34U && samples[1] == 0x12U &&
        samples[2] == 0x34U && samples[3] == 0x12U);
    CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE + CASE_SENTINEL0_OFFSET,
        samples, 2U) == DB_OK);
    if (mutated_expectation != 0) {
        CHECK(samples[0] == (uint8_t)(sentinel0_expectation & UINT16_C(0x00ff)) &&
            samples[1] == (uint8_t)(sentinel0_expectation >> 8U));
    }
    CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE + UINT32_C(0x40000),
        samples, 2U) == DB_OK && samples[0] == 0x78U && samples[1] == 0x56U);
    CHECK(db_read_memory(machine, DB_SCENE_VRAM_BASE + UINT32_C(0x40000) + CASE_SENTINEL1_OFFSET,
        samples, 2U) == DB_OK && samples[0] == 0x5aU && samples[1] == 0xa5U);
    CHECK(db_read_memory(machine, DB_SCENE_RAM_BASE + UINT32_C(0x20000),
        samples, sizeof(samples)) == DB_OK && samples[0] == 0xadU && samples[1] == 0xfbU &&
        samples[2] == 0xcaU && samples[3] == 0xdeU);

    memset(frame0, 0xa5, sizeof(frame0));
    memset(&snapshot0, 0x5a, sizeof(snapshot0));
    const db_status page0_status = db_copy_framebuffer(machine, frame0, sizeof(frame0), &snapshot0);
    CHECK(db_inspect(machine, &after_copy) == DB_OK &&
        memcmp(&before_copy, &after_copy, sizeof(before_copy)) == 0);

    /* Continue the same guest to its independently derived second page-select
     * waypoint even when page0 output is missing, so both public calls execute in RED. */
    CHECK(db_run(machine, 3U, &result) == DB_OK && result.stop == DB_STOP_BUDGET &&
        result.retired == 3U && result.cumulative_retired == CASE_PAGE1_WORK);
    CHECK(db_inspect(machine, &before_copy) == DB_OK && before_copy.t == 1U &&
        before_copy.pc == DB_SCENE_ENTRY + UINT32_C(88));
    memset(frame1, 0xa5, sizeof(frame1));
    memset(&snapshot1, 0x5a, sizeof(snapshot1));
    const db_status page1_status = db_copy_framebuffer(machine, frame1, sizeof(frame1), &snapshot1);
    CHECK(db_inspect(machine, &after_copy) == DB_OK &&
        memcmp(&before_copy, &after_copy, sizeof(before_copy)) == 0);
    if (page0_status != DB_OK || page1_status != DB_OK) {
        (void)fprintf(stderr,
            "snapshot-red after real guest writes: page0=%d page1=%d; expected DB_OK twice\n",
            (int)page0_status, (int)page1_status);
        db_destroy(machine);
        return 1;
    }
    CHECK(check_descriptor(&snapshot0, 0U, CASE_SOURCE_REVISION0, CASE_PAGE0_WORK));
    CHECK(check_descriptor(&snapshot1, UINT32_C(0x40000), CASE_SOURCE_REVISION1, CASE_PAGE1_WORK));
    CHECK(frame0[DB_FRAME_BYTES] == 0xa5U && frame0[DB_FRAME_BYTES + 15U] == 0xa5U);
    CHECK(frame1[DB_FRAME_BYTES] == 0xa5U && frame1[DB_FRAME_BYTES + 15U] == 0xa5U);
    if (!check_pixels(frame0, 0U, UINT16_C(0x1234), CASE_SENTINEL0_ROW,
            CASE_SENTINEL0_COLUMN, sentinel0_expectation, diagnostic, sizeof(diagnostic))) {
        (void)fprintf(stderr, "%s\n", diagnostic);
        db_destroy(machine);
        return 1;
    }
    if (!check_pixels(frame1, UINT32_C(0x40000), UINT16_C(0x5678), CASE_SENTINEL1_ROW,
            CASE_SENTINEL1_COLUMN, UINT16_C(0xa55a), diagnostic, sizeof(diagnostic))) {
        (void)fprintf(stderr, "%s\n", diagnostic);
        db_destroy(machine);
        return 1;
    }
    uint8_t repeated_frame[DB_FRAME_BYTES + 16U];
    db_framebuffer_snapshot repeated_snapshot;
    memset(repeated_frame, 0xa5, sizeof(repeated_frame));
    CHECK(db_run(machine, 0U, &result) == DB_OK && result.retired == 0U &&
        result.cumulative_retired == CASE_PAGE1_WORK);
    CHECK(db_copy_framebuffer(machine, repeated_frame, sizeof(repeated_frame),
        &repeated_snapshot) == DB_OK &&
        same_framebuffer_metadata(&repeated_snapshot, &snapshot1) &&
        memcmp(repeated_frame, frame1, DB_FRAME_BYTES) == 0 &&
        repeated_frame[DB_FRAME_BYTES] == 0xa5U && repeated_frame[DB_FRAME_BYTES + 15U] == 0xa5U);
    if (wrong_expectation != 0) {
        if (check_pixels(frame0, 0U, UINT16_C(0x1234), CASE_SENTINEL0_ROW,
                CASE_SENTINEL0_COLUMN, UINT16_C(0x7777), diagnostic, sizeof(diagnostic))) {
            (void)fprintf(stderr, "wrong-expectation control unexpectedly matched\n");
            db_destroy(machine);
            return 1;
        }
        (void)fprintf(stderr, "%s\n", diagnostic);
        db_destroy(machine);
        return 1;
    }

    db_destroy(machine);
    if (test_mutant != 0) {
        uint16_t mutant_words[CASE_WORD_COUNT];
        uint8_t mutant_image[CASE_WORD_COUNT * 2U];
        db_machine *mutant = NULL;
        db_framebuffer_snapshot mutant_snapshot;
        uint8_t mutant_frame[DB_FRAME_BYTES];
        memcpy(mutant_words, case_two_page_guest_words, sizeof(mutant_words));
        mutant_words[CASE_SENTINEL0_LOW_WORD] = UINT16_C(0x7e57);
        size_t mutant_length = 0U;
        CHECK(guest_to_bytes(mutant_words, CASE_WORD_COUNT, mutant_image,
            sizeof(mutant_image), &mutant_length));
        CHECK(db_create(DB_SCENE_PROFILE_ID, &mutant) == DB_OK && mutant != NULL);
        CHECK(db_load(mutant, mutant_image, mutant_length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
        CHECK(db_run(mutant, CASE_PAGE0_WORK, &result) == DB_OK &&
            result.stop == DB_STOP_BUDGET && result.cumulative_retired == CASE_PAGE0_WORK);
        CHECK(db_copy_framebuffer(mutant, mutant_frame, sizeof(mutant_frame),
            &mutant_snapshot) == DB_OK);
        CHECK(check_descriptor(&mutant_snapshot, 0U, CASE_SOURCE_REVISION0, CASE_PAGE0_WORK));
        if (!check_pixels(mutant_frame, 0U, UINT16_C(0x1234), CASE_SENTINEL0_ROW,
                CASE_SENTINEL0_COLUMN, UINT16_C(0x7e57), diagnostic, sizeof(diagnostic))) {
            (void)fprintf(stderr, "%s\n", diagnostic);
            db_destroy(mutant);
            return 1;
        }
        CHECK(frame0[(size_t)CASE_SENTINEL0_ROW * DB_FRAME_STRIDE_BYTES +
            (size_t)CASE_SENTINEL0_COLUMN * 2U] == 0xefU);
        CHECK(mutant_frame[(size_t)CASE_SENTINEL0_ROW * DB_FRAME_STRIDE_BYTES +
            (size_t)CASE_SENTINEL0_COLUMN * 2U] == 0x57U);
        size_t changed_pixels = 0U;
        for (size_t offset = 0U; offset < DB_FRAME_BYTES; offset += 2U) {
            if (frame0[offset] != mutant_frame[offset] || frame0[offset + 1U] != mutant_frame[offset + 1U]) {
                ++changed_pixels;
                CHECK(offset == (size_t)CASE_SENTINEL0_ROW * DB_FRAME_STRIDE_BYTES +
                    (size_t)CASE_SENTINEL0_COLUMN * 2U);
            }
        }
        CHECK(changed_pixels == 1U);
        db_destroy(mutant);
    }
    return 0;
}

static int read_fixture(const char *path, uint8_t *bytes, size_t capacity, size_t *length) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        (void)fprintf(stderr, "fixture-open-failed: %s\n", path);
        return 0;
    }
    const size_t count = fread(bytes, 1U, capacity, file);
    const int failed = ferror(file);
    const int closed = fclose(file);
    if (failed != 0 || closed != 0) {
        (void)fprintf(stderr, "fixture-read-failed: %s\n", path);
        return 0;
    }
    if (count > DB_SCENE_IMAGE_MAX) {
        (void)fprintf(stderr, "fixture-too-large: maximum is %u bytes\n", DB_SCENE_IMAGE_MAX);
        return 0;
    }
    *length = count;
    return 1;
}

int main(int argc, char **argv) {
    const char *fixture_path = NULL;
    int wrong_expectation = 0;
    int mutated_expectation = 0;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--fixture") == 0 && i + 1 < argc && fixture_path == NULL) {
            fixture_path = argv[++i];
        } else if (strcmp(argv[i], "--wrong-expectation") == 0 && wrong_expectation == 0) {
            wrong_expectation = 1;
        } else if (strcmp(argv[i], "--mutated-sentinel-expectation") == 0 && mutated_expectation == 0) {
            mutated_expectation = 1;
        } else {
            (void)fprintf(stderr,
                "usage: %s [--fixture PATH] [--wrong-expectation | --mutated-sentinel-expectation]\n",
                argv[0]);
            return 2;
        }
    }
    if (wrong_expectation != 0 && mutated_expectation != 0) return 2;

    db_profile scene, diagnostic;
    CHECK(db_get_profile(DB_SCENE_PROFILE_ID, &scene) == DB_OK);
    CHECK(strcmp(scene.id, DB_SCENE_PROFILE_ID) == 0 &&
        scene.ram_base == DB_SCENE_RAM_BASE && scene.ram_size == DB_SCENE_RAM_SIZE &&
        scene.entry == DB_SCENE_ENTRY && scene.stack == DB_SCENE_STACK &&
        scene.vram_base == DB_SCENE_VRAM_BASE && scene.vram_size == DB_SCENE_VRAM_SIZE &&
        scene.image_max == DB_SCENE_IMAGE_MAX && scene.initial_t == 0U &&
        scene.max_budget == DB_MAX_BUDGET);
    CHECK(db_get_profile(DB_PROFILE_ID, &diagnostic) == DB_OK &&
        diagnostic.ram_base == DB_RAM_BASE && diagnostic.ram_size == DB_RAM_SIZE &&
        diagnostic.mailbox == DB_MAILBOX && diagnostic.initial_gpr[0] == DB_MAILBOX);
    CHECK(test_snapshot_refusals() == 0);
    CHECK(test_cpu_scene_subset() == 0);
    CHECK(test_bus_and_load_bounds() == 0);
    CHECK(test_reset_and_instances() == 0);
    CHECK(test_fault_revision_postconditions() == 0);

    uint8_t image[DB_SCENE_IMAGE_MAX + 1U];
    size_t image_length = 0U;
    if (fixture_path != NULL) {
        if (!read_fixture(fixture_path, image, sizeof(image), &image_length)) return 1;
    } else if (!guest_to_bytes(case_two_page_guest_words, CASE_WORD_COUNT,
                   image, sizeof(image), &image_length)) {
        fputs("fixture-encoding-failed\n", stderr);
        return 1;
    }

    const int status = run_guest(image, image_length, wrong_expectation,
                                 fixture_path == NULL && wrong_expectation == 0 && mutated_expectation == 0,
                                 mutated_expectation);
    if (status == 0) puts("PASS: original guest writes and selects two RGB565 VRAM pages through the public snapshot API");
    return status;
}
