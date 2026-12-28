/* Pure scan-out decode, uniform scan and FNV-1a-64 frame hash for the boot probe.
 *
 * Self-contained: only stdint/stddef. The probe driver includes it to turn the display registers and
 * the raw VRAM span into a frame object; tests/test_boot_frame.c includes it as an independent decode
 * suite. Nothing here reads a machine or a host path.
 *
 * FB_R_CTRL bits 3:2 are the colour depth (>=2 means 32 bpp) and bit 1 is the line-double bit.
 * FB_R_SIZE packs pixels-1 in 32-bit words in bits 9:0 and lines-1 in bits 19:10. FB_R_SOF1 is a
 * VRAM byte address in bits 23:2. The license upload is 640x480x4 contiguous, so a 640-pixel 32-bit
 * line is 2560 bytes and the x field is decoded as words, never pixels. */
#ifndef DREAMBLAST_PROBE_FRAME_H
#define DREAMBLAST_PROBE_FRAME_H

#include <stddef.h>
#include <stdint.h>

#define PROBE_FRAME_FNV_OFFSET UINT64_C(0xcbf29ce484222325)
#define PROBE_FRAME_FNV_PRIME UINT64_C(0x100000001b3)

typedef struct probe_frame_geometry {
    uint32_t bpp;
    uint32_t x_words;
    uint32_t y_lines;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    uint32_t address;
    uint32_t bytes;
    uint32_t line_double;
    uint32_t field_count;
    uint32_t field_lines;
    const char *format;
    const char *field_basis;
} probe_frame_geometry;

/* Decode the display registers against a VRAM size. Returns 1 and fills out, or 0 with *refusal set
 * to a static token: frame_out_of_range or frame_overflow. The decoded span is never empty: the x
 * field is pixels minus one and the y field is lines minus one, so stride and height are at least 1. */
static int probe_frame_decode(uint32_t control, uint32_t sof1, uint32_t sof2, uint32_t size,
                              uint32_t vram_size, probe_frame_geometry *out, const char **refusal) {
    const uint32_t bpp = ((control >> 2U) & 3U) >= 2U ? 32U : 16U;
    const uint32_t x_words = (size & UINT32_C(0x3ff)) + 1U;
    const uint32_t y_lines = ((size >> 10U) & UINT32_C(0x3ff)) + 1U;
    const uint32_t line_double = (control >> 1U) & 1U;
    const uint32_t width = x_words * (bpp == 32U ? 1U : 2U);
    const uint32_t height = y_lines * (line_double != 0U ? 2U : 1U);
    const uint32_t stride = x_words * 4U;
    const uint32_t address = sof1 & UINT32_C(0x00fffffc);
    const uint64_t bytes = (uint64_t)stride * (uint64_t)height;
    if (address >= vram_size) { *refusal = "frame_out_of_range"; return 0; }
    if (bytes > (uint64_t)vram_size - (uint64_t)address) { *refusal = "frame_overflow"; return 0; }
    out->bpp = bpp;
    out->x_words = x_words;
    out->y_lines = y_lines;
    out->width = width;
    out->height = height;
    out->stride = stride;
    out->address = address;
    out->bytes = (uint32_t)bytes;
    out->line_double = line_double;
    out->field_count = line_double != 0U ? 2U : 1U;
    out->field_lines = y_lines;
    out->format = bpp == 32U ? "x8r8g8b8" : "rgb565";
    out->field_basis = line_double == 0U ? "one-field" :
        (sof2 != sof1 ? "two-fields" : "two-fields-interleaved");
    *refusal = NULL;
    return 1;
}

static uint64_t probe_frame_fnv1a64(uint64_t hash, const void *data, size_t length) {
    const uint8_t *bytes = data;
    for (size_t i = 0U; i < length; ++i) {
        hash ^= (uint64_t)bytes[i];
        hash *= PROBE_FRAME_FNV_PRIME;
    }
    return hash;
}

/* Scan the exact raw bytes: non_uniform when any pixel differs from the first; uniform_value is the
 * first pixel. Returns 1, or 0 with *refusal set (frame_empty, frame_misaligned). */
static int probe_frame_scan(const uint8_t *bytes, size_t length, unsigned pixel_bytes,
                            int *non_uniform, uint32_t *uniform_value, uint64_t *hash,
                            const char **refusal) {
    if (length == 0U || pixel_bytes == 0U) { *refusal = "frame_empty"; return 0; }
    if (length % pixel_bytes != 0U) { *refusal = "frame_misaligned"; return 0; }
    uint32_t first = 0U;
    for (unsigned i = 0U; i < pixel_bytes; ++i) first |= (uint32_t)bytes[i] << (8U * i);
    int differ = 0;
    for (size_t at = pixel_bytes; at < length && differ == 0; at += pixel_bytes) {
        uint32_t value = 0U;
        for (unsigned i = 0U; i < pixel_bytes; ++i) value |= (uint32_t)bytes[at + i] << (8U * i);
        if (value != first) differ = 1;
    }
    *non_uniform = differ;
    *uniform_value = first;
    *hash = probe_frame_fnv1a64(PROBE_FRAME_FNV_OFFSET, bytes, length);
    *refusal = NULL;
    return 1;
}

#endif
