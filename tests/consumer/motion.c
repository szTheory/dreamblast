/* Independent public-SDK motion oracle for the original compiled C motion card. */
#include <dreamblast/dreamblast.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define REQUIRE(condition) do { \
    if (!(condition)) { \
        (void)fprintf(stderr, "semantic_mismatch: line %d %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (0)
#define SLICE_BUDGET UINT32_C(65536)
#define BAR_ROW 120U
#define PROBE_X 0U
#define PROBE_Y 238U
#define MARKER_X 319U
#define MARKER_Y 239U

static uint16_t pixel(const uint8_t *frame, unsigned x, unsigned y)
{
    const size_t offset = ((size_t)y * (size_t)DB_FRAME_WIDTH + (size_t)x) * 2U;
    return (uint16_t)((uint16_t)frame[offset] | ((uint16_t)frame[offset + 1U] << 8U));
}

static int bar_position(const uint8_t *frame)
{
    for (unsigned x = 0U; x < DB_FRAME_WIDTH; ++x) {
        if (pixel(frame, x, BAR_ROW) != 0U) return (int)x;
    }
    return -1;
}

static int copy_frame(db_machine *machine, uint8_t *pixels, db_framebuffer_snapshot *info)
{
    if (db_copy_framebuffer(machine, pixels, DB_FRAME_BYTES, info) != DB_OK) return 0;
    return info->valid == 1U && info->width == DB_FRAME_WIDTH && info->height == DB_FRAME_HEIGHT &&
        info->stride_bytes == DB_FRAME_STRIDE_BYTES && info->format == DB_PIXEL_FORMAT_RGB565_LE &&
        info->length_bytes == DB_FRAME_BYTES && info->vram_offset == 0U;
}

static int slice(db_machine *machine)
{
    db_run_result result;
    return db_run(machine, SLICE_BUDGET, &result) == DB_OK && result.stop == DB_STOP_BUDGET;
}

static int distinct_positions(const int *sequence, size_t count)
{
    int distinct = 0;
    for (size_t i = 0U; i < count; ++i) {
        int seen = 0;
        for (size_t j = 0U; j < i; ++j) {
            if (sequence[j] == sequence[i]) seen = 1;
        }
        if (seen == 0) ++distinct;
    }
    return distinct;
}

int main(int argc, char **argv)
{
    if (argc != 3) return 64;
    char *end = NULL;
    const unsigned long length = strtoul(argv[2], &end, 10);
    if (argv[2][0] < '0' || argv[2][0] > '9' || end == NULL || *end != '\0' ||
        length == 0UL || length > DB_SCENE_IMAGE_MAX || (length & 1UL) != 0UL) return 64;
    uint8_t image[DB_SCENE_IMAGE_MAX];
    FILE *stream = fopen(argv[1], "rb");
    if (stream == NULL) return 74;
    const size_t got = fread(image, 1U, sizeof(image), stream);
    const int extra = fgetc(stream);
    const int error = ferror(stream);
    const int closed = fclose(stream);
    REQUIRE(error == 0 && closed == 0 && extra == EOF && got == length);
    db_machine *machine = NULL;
    REQUIRE(db_create(DB_SCENE_PROFILE_ID, &machine) == DB_OK);
    REQUIRE(db_load(machine, image, got, DB_SCENE_ENTRY, DB_SCENE_ENTRY) == DB_OK);
    const db_scene_input neutral = {0U, 0U, 0U, 128U, 128U};
    REQUIRE(db_submit_input(machine, &neutral) == DB_OK);
    int initial[6];
    uint16_t neutral_colors[6], neutral_probes[6], markers[6];
    uint8_t pixels[DB_FRAME_BYTES];
    db_framebuffer_snapshot info;
    for (size_t i = 0U; i < 6U; ++i) {
        REQUIRE(slice(machine));
        REQUIRE(copy_frame(machine, pixels, &info));
        initial[i] = bar_position(pixels);
        neutral_colors[i] = initial[i] >= 0 ? pixel(pixels, (unsigned)initial[i], BAR_ROW) : 0U;
        neutral_probes[i] = pixel(pixels, PROBE_X, PROBE_Y);
        markers[i] = pixel(pixels, MARKER_X, MARKER_Y);
    }
    const db_scene_input pressed = {DB_SCENE_BUTTON_A, 0U, 0U, 128U, 128U};
    REQUIRE(db_submit_input(machine, &pressed) == DB_OK);
    uint16_t pressed_color = 0U, pressed_probe = 0U;
    for (size_t i = 0U; i < 2U; ++i) {
        REQUIRE(slice(machine));
        REQUIRE(copy_frame(machine, pixels, &info));
        const int position = bar_position(pixels);
        REQUIRE(position >= 0);
        pressed_color = pixel(pixels, (unsigned)position, BAR_ROW);
        pressed_probe = pixel(pixels, PROBE_X, PROBE_Y);
    }
    REQUIRE(db_reset(machine) == DB_OK);
    REQUIRE(db_submit_input(machine, &neutral) == DB_OK);
    int reset[6];
    uint16_t reset_color = 0U;
    for (size_t i = 0U; i < 6U; ++i) {
        REQUIRE(slice(machine));
        REQUIRE(copy_frame(machine, pixels, &info));
        reset[i] = bar_position(pixels);
        if (reset[i] >= 0) reset_color = pixel(pixels, (unsigned)reset[i], BAR_ROW);
    }
    const uint16_t neutral_color = neutral_colors[5];
    const uint16_t neutral_probe = neutral_probes[5];
    const uint16_t marker = markers[5];
    const int pvr_valid = info.valid == 1U;
    int same_sequence = 1;
    for (size_t i = 0U; i < 6U; ++i) {
        if (reset[i] != initial[i]) same_sequence = 0;
    }
    if (distinct_positions(initial, 6U) < 2) {
        (void)fprintf(stderr, "FAIL: initial bar sequence has fewer than two distinct positions\n");
        db_destroy(machine);
        return 1;
    }
    if (neutral_color != UINT16_C(0x07e0)) {
        (void)fprintf(stderr, "FAIL: neutral colour %u\n", (unsigned)neutral_color);
        db_destroy(machine);
        return 1;
    }
    if (pressed_color != UINT16_C(0xf800)) {
        (void)fprintf(stderr, "FAIL: pressed colour %u\n", (unsigned)pressed_color);
        db_destroy(machine);
        return 1;
    }
    if (marker != UINT16_C(0x7e57)) {
        (void)fprintf(stderr, "FAIL: marker %u\n", (unsigned)marker);
        db_destroy(machine);
        return 1;
    }
    if (neutral_probe != UINT16_C(0xffff)) {
        (void)fprintf(stderr, "FAIL: neutral probe %u\n", (unsigned)neutral_probe);
        db_destroy(machine);
        return 1;
    }
    if (pressed_probe != UINT16_C(0xfffb)) {
        (void)fprintf(stderr, "FAIL: pressed probe %u\n", (unsigned)pressed_probe);
        db_destroy(machine);
        return 1;
    }
    if (reset_color != UINT16_C(0x07e0)) {
        (void)fprintf(stderr, "FAIL: reset colour %u\n", (unsigned)reset_color);
        db_destroy(machine);
        return 1;
    }
    if (same_sequence == 0) {
        (void)fprintf(stderr, "FAIL: reset sequence differs from the initial sequence\n");
        db_destroy(machine);
        return 1;
    }
    if (pvr_valid == 0) {
        (void)fprintf(stderr, "FAIL: framebuffer tuple is not valid\n");
        db_destroy(machine);
        return 1;
    }
    (void)printf("{\"schema\":1,\"status\":\"passed\",\"image_bytes\":%lu,"
        "\"frame\":{\"width\":%u,\"height\":%u,\"stride_bytes\":%u},"
        "\"initial_sequence\":[%d,%d,%d,%d,%d,%d],"
        "\"reset_sequence\":[%d,%d,%d,%d,%d,%d],"
        "\"neutral_color\":%u,\"pressed_color\":%u,\"marker\":%u,"
        "\"neutral_probe\":%u,\"pressed_probe\":%u,\"reset_color\":%u,\"pvr_valid\":true}\n",
        length, (unsigned)DB_FRAME_WIDTH, (unsigned)DB_FRAME_HEIGHT, (unsigned)DB_FRAME_STRIDE_BYTES,
        initial[0], initial[1], initial[2], initial[3], initial[4], initial[5],
        reset[0], reset[1], reset[2], reset[3], reset[4], reset[5],
        (unsigned)neutral_color, (unsigned)pressed_color, (unsigned)marker,
        (unsigned)neutral_probe, (unsigned)pressed_probe, (unsigned)reset_color);
    db_destroy(machine);
    return 0;
}
