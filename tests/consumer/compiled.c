/* Independent installed-SDK oracle for the original compiled C tracer. */
#include <dreamblast/dreamblast.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(const char *reason)
{
    (void)fprintf(stderr, "%s\n", reason);
    return 74;
}

static int run_case(const uint8_t *image, size_t length, uint16_t buttons,
                    int wrong_pixel, uint64_t *work)
{
    db_machine *machine = NULL;
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL)
        return fail("harness_error: create");
    int code = 0;
    const db_scene_input input = {buttons, 0U, 0U, 128U, 128U};
    uint8_t complete[4] = {0U};
    db_run_result result = {0};
    if (db_load(machine, image, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK ||
        db_submit_input(machine, &input) != DB_OK) {
        code = fail("harness_error: load/input");
        goto done;
    }
    for (unsigned block = 0U; block < 256U; ++block) {
        if (db_run(machine, 256U, &result) != DB_OK) {
            code = fail("harness_error: run");
            goto done;
        }
        if (result.stop != DB_STOP_BUDGET) {
            (void)fprintf(stderr, "%s pc=%08lx opcode=%04x stop=%u\n",
                result.stop == DB_STOP_UNSUPPORTED_OPCODE ? "unsupported_instruction" : "guest_failure",
                (unsigned long)result.pc, (unsigned)result.opcode, (unsigned)result.stop);
            code = result.stop == DB_STOP_UNSUPPORTED_OPCODE ? 75 : 76;
            goto done;
        }
        if (db_read_memory(machine, UINT32_C(0x8c030000), complete, sizeof(complete)) != DB_OK) {
            code = fail("harness_error: progress read");
            goto done;
        }
        if (memcmp(complete, (uint8_t[4]){1U, 0U, 0x17U, 0xc0U}, sizeof(complete)) == 0)
            break;
    }
    if (memcmp(complete, (uint8_t[4]){1U, 0U, 0x17U, 0xc0U}, sizeof(complete)) != 0) {
        code = fail("missing_output: compiled completion");
        goto done;
    }
    uint8_t packet[16];
    if (db_read_memory(machine, UINT32_C(0x8c800000), packet, sizeof(packet)) != DB_OK ||
        memcmp(packet, (uint8_t[8]){8U, 0U, 0x20U, 3U, 0U, 0U, 0U, 1U}, 8U) != 0 ||
        packet[8] != (uint8_t)(~buttons & UINT16_C(0xff)) || packet[9] != 0xffU) {
        code = fail("semantic_mismatch: Maple response");
        goto done;
    }
    uint8_t frame[DB_FRAME_BYTES];
    db_framebuffer_snapshot metadata;
    if (db_copy_framebuffer(machine, frame, sizeof(frame), &metadata) != DB_OK ||
        metadata.valid != 1U || metadata.width != 320U || metadata.height != 240U ||
        metadata.stride_bytes != 640U || metadata.length_bytes != sizeof(frame) ||
        metadata.format != DB_PIXEL_FORMAT_RGB565_LE || metadata.vram_offset != 0U) {
        code = fail("missing_output: framebuffer");
        goto done;
    }
    for (unsigned y = 0U; y < 240U; ++y) {
        for (unsigned x = 0U; x < 320U; ++x) {
            uint16_t expected = x < 16U && y < 16U
                ? (buttons == 0U ? UINT16_C(0x07e0) : UINT16_C(0xf800)) : 0U;
            if (wrong_pixel != 0 && x == 0U && y == 0U) expected ^= 1U;
            const size_t offset = ((size_t)y * 320U + x) * 2U;
            const uint16_t actual = (uint16_t)((uint16_t)frame[offset] |
                (uint16_t)((uint16_t)frame[offset + 1U] << 8U));
            if (actual != expected) {
                (void)fprintf(stderr, "semantic_mismatch: pixel %u,%u expected=%04x actual=%04x\n",
                    x, y, (unsigned)expected, (unsigned)actual);
                code = 77;
                goto done;
            }
        }
    }
    *work = result.cumulative_retired;
done:
    db_destroy(machine);
    return code;
}

int main(int argc, char **argv)
{
    if (strcmp(db_build_identity(), EXPECTED_BUILD_ID) != 0) {
        (void)fprintf(stderr, "Dreamblast runtime identity mismatch\n");
        return 73;
    }
    if (argc != 4) return fail("invalid_metadata: arguments");
    const char *mode = argv[3];
    if (strcmp(mode, "positive") != 0 && strcmp(mode, "wrong-pixel") != 0 &&
        strcmp(mode, "unsupported") != 0) return fail("invalid_metadata: mode");
    char *end = NULL;
    const unsigned long declared = strtoul(argv[2], &end, 10);
    if (argv[2][0] < '0' || argv[2][0] > '9' || end == NULL || *end != '\0' ||
        declared == 0UL || declared > DB_SCENE_IMAGE_MAX || (declared & 1UL) != 0UL)
        return fail("invalid_metadata: image length");
    FILE *stream = fopen(argv[1], "rb");
    if (stream == NULL) return fail("missing_artifact");
    uint8_t image[DB_SCENE_IMAGE_MAX];
    const size_t count = fread(image, 1U, sizeof(image), stream);
    const int extra = fgetc(stream);
    const int error = ferror(stream);
    const int close_error = fclose(stream);
    if (error != 0 || close_error != 0 || extra != EOF || count != declared)
        return fail("invalid_metadata: image bytes");
    if (strcmp(mode, "unsupported") == 0) { image[0] = 0xffU; image[1] = 0xffU; }
    uint64_t neutral = 0U, pressed = 0U;
    int result = run_case(image, count, 0U, strcmp(mode, "wrong-pixel") == 0, &neutral);
    if (result != 0) return result;
    result = run_case(image, count, DB_SCENE_BUTTON_A, 0, &pressed);
    if (result != 0) return result;
    (void)printf("PASS: compiled_guest neutral=%llu pressed=%llu bytes=%lu\n",
        (unsigned long long)neutral, (unsigned long long)pressed, declared);
    return 0;
}
