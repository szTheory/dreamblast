/* Pure scan-out decode suite: the boot probe's frame header, independent of the Core sources.
 *
 * It proves the 640x480 32-bit and 320x240 16-bit tuples, the 16-bit word-to-pixel doubling, the
 * line-double bit and the field statement, the three bounds refusals, the black/white/gray uniform
 * controls beside a non-uniform buffer, and that a one-byte change changes the FNV-1a-64 hash. */
#include "../tools/probe_frame.h"
#include <stdio.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)

#define VRAM_SIZE UINT32_C(0x00800000)

static int test_640x480_32(void) {
    probe_frame_geometry g;
    const char *refusal = NULL;
    CHECK(probe_frame_decode(UINT32_C(0x0d), UINT32_C(0x00200000), 0U, UINT32_C(0x00077e7f),
                             VRAM_SIZE, &g, &refusal) == 1);
    CHECK(g.bpp == 32U && g.x_words == 640U && g.y_lines == 480U);
    CHECK(g.width == 640U && g.height == 480U && g.stride == 2560U);
    CHECK(g.address == UINT32_C(0x00200000) && g.bytes == UINT32_C(1228800));
    CHECK(g.line_double == 0U && g.field_count == 1U && g.field_lines == 480U);
    CHECK(strcmp(g.format, "x8r8g8b8") == 0 && strcmp(g.field_basis, "one-field") == 0);
    puts("CONTROL boot-frame-640x480-32 verified");
    return 0;
}

static int test_320x240_16(void) {
    probe_frame_geometry g;
    const char *refusal = NULL;
    CHECK(probe_frame_decode(UINT32_C(0x05), 0U, 0U, UINT32_C(0x0013bc9f), VRAM_SIZE, &g, &refusal) == 1);
    CHECK(g.bpp == 16U && g.x_words == 160U && g.y_lines == 240U);
    CHECK(g.width == 320U && g.height == 240U && g.stride == 640U);
    CHECK(strcmp(g.format, "rgb565") == 0);
    puts("CONTROL boot-frame-320x240-16 verified");
    return 0;
}

static int test_depth_doubling(void) {
    probe_frame_geometry narrow, wide;
    const char *refusal = NULL;
    CHECK(probe_frame_decode(UINT32_C(0x05), 0U, 0U, UINT32_C(0x0013bc9f), VRAM_SIZE, &narrow, &refusal) == 1);
    CHECK(probe_frame_decode(UINT32_C(0x0d), UINT32_C(0x00200000), 0U, UINT32_C(0x00077e7f),
                             VRAM_SIZE, &wide, &refusal) == 1);
    CHECK(narrow.width == narrow.x_words * 2U);
    CHECK(wide.width == wide.x_words);
    puts("CONTROL boot-frame-depth-doubling verified");
    return 0;
}

static int test_line_double(void) {
    probe_frame_geometry g;
    const char *refusal = NULL;
    /* control 0x0F: 32 bpp and the line-double bit; the two FB_R_SOF registers differ. */
    CHECK(probe_frame_decode(UINT32_C(0x0f), UINT32_C(0x00200000), UINT32_C(0x00210000),
                             UINT32_C(0x0003bc9f), VRAM_SIZE, &g, &refusal) == 1);
    CHECK(g.line_double == 1U && g.field_count == 2U && g.field_lines == 240U);
    CHECK(g.height == 480U && g.bytes == UINT32_C(160) * 4U * 480U);
    CHECK(strcmp(g.field_basis, "two-fields") == 0);
    puts("CONTROL boot-frame-line-double verified");
    return 0;
}

static int test_bounds(void) {
    probe_frame_geometry g;
    const char *refusal = NULL;
    CHECK(probe_frame_decode(UINT32_C(0x0d), UINT32_C(0x00800000), 0U, UINT32_C(0x00077e7f),
                             VRAM_SIZE, &g, &refusal) == 0);
    CHECK(strcmp(refusal, "frame_out_of_range") == 0);
    CHECK(probe_frame_decode(UINT32_C(0x0d), UINT32_C(0x007ff000), 0U, UINT32_C(0x00077e7f),
                             VRAM_SIZE, &g, &refusal) == 0);
    CHECK(strcmp(refusal, "frame_overflow") == 0);
    uint8_t pixel[4] = {0U, 0U, 0U, 0U};
    int non_uniform = 0;
    uint32_t uniform = 0U;
    uint64_t hash = 0U;
    CHECK(probe_frame_scan(pixel, 0U, 4U, &non_uniform, &uniform, &hash, &refusal) == 0);
    CHECK(strcmp(refusal, "frame_empty") == 0);
    puts("CONTROL boot-frame-bounds verified");
    return 0;
}

static int uniform_case(uint32_t value, const char *token) {
    uint8_t buffer[64];
    for (unsigned i = 0U; i < sizeof buffer; i += 4U) {
        buffer[i] = (uint8_t)value;
        buffer[i + 1U] = (uint8_t)(value >> 8U);
        buffer[i + 2U] = (uint8_t)(value >> 16U);
        buffer[i + 3U] = (uint8_t)(value >> 24U);
    }
    int non_uniform = 1;
    uint32_t uniform = 0U;
    uint64_t hash = 0U;
    const char *refusal = NULL;
    CHECK(probe_frame_scan(buffer, sizeof buffer, 4U, &non_uniform, &uniform, &hash, &refusal) == 1);
    CHECK(non_uniform == 0 && uniform == value);
    puts(token);
    return 0;
}

static int test_nonuniform(void) {
    uint8_t buffer[64];
    memset(buffer, 0, sizeof buffer);
    buffer[16] = 0x01U; /* a single changed byte in the fifth pixel */
    int non_uniform = 0;
    uint32_t uniform = 0U;
    uint64_t hash = 0U;
    const char *refusal = NULL;
    CHECK(probe_frame_scan(buffer, sizeof buffer, 4U, &non_uniform, &uniform, &hash, &refusal) == 1);
    CHECK(non_uniform == 1 && uniform == 0U);
    puts("CONTROL boot-frame-nonuniform verified");
    return 0;
}

static int test_hash_sensitivity(void) {
    uint8_t buffer[64];
    memset(buffer, 0, sizeof buffer);
    int non_uniform = 0;
    uint32_t uniform = 0U;
    uint64_t first = 0U, second = 0U;
    const char *refusal = NULL;
    CHECK(probe_frame_scan(buffer, sizeof buffer, 4U, &non_uniform, &uniform, &first, &refusal) == 1);
    buffer[37] ^= 0x80U;
    CHECK(probe_frame_scan(buffer, sizeof buffer, 4U, &non_uniform, &uniform, &second, &refusal) == 1);
    CHECK(first != second);
    puts("CONTROL boot-frame-hash-sensitivity verified");
    return 0;
}

int main(void) {
    if (test_640x480_32() != 0) return 1;
    if (test_320x240_16() != 0) return 1;
    if (test_depth_doubling() != 0) return 1;
    if (test_line_double() != 0) return 1;
    if (test_bounds() != 0) return 1;
    if (uniform_case(UINT32_C(0x00000000), "CONTROL boot-frame-uniform-zero verified") != 0) return 1;
    if (uniform_case(UINT32_C(0xffffffff), "CONTROL boot-frame-uniform-ff verified") != 0) return 1;
    if (uniform_case(UINT32_C(0x00c0c0c0), "CONTROL boot-frame-uniform-gray verified") != 0) return 1;
    if (test_nonuniform() != 0) return 1;
    if (test_hash_sensitivity() != 0) return 1;
    puts("PASS: boot_frame controls=10");
    return 0;
}
