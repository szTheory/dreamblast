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

/* Original source-built test card: 16-bit little-endian SH-4 words, followed
 * by byte-addressed 32-bit literals (low word first). The only instruction
 * forms used are the scene decode rows MOV.L Rm,@Rn, ADD #imm, DT, non-delayed
 * BF, MOV.L @(disp,PC),Rn, MOV.W Rm,@Rn, BRA and NOP. RAM load/entry is
 * 0x8c010000 and the literal pool starts at byte 148, so every PC-relative
 * displacement is a multiple of four.
 *
 * Eight horizontal bars of 30 rows each fill scene VRAM from the base: the
 * offsets are 0, 19200, 38400, 57600, 76800, 96000, 115200 and 134400 bytes,
 * because a 320-pixel RGB565 row is 640 bytes and 30 rows are 19200 bytes.
 * Each bar loads its RGB565 word duplicated into both 16-bit halves, its VRAM
 * start and 4800 into R1/R0/R2, then runs the four-instruction loop
 * MOV.L R1,@R0; ADD #4,R0; DT R2; BF for 4800 long stores (two identical
 * pixels each). The fills retire 8*(3 + 4*4800) = 153624 instructions.
 *
 * The sentinel 0x7e57 is written last at VRAM+153598 with MOV.W, where
 * 239*640 + 319*2 = 153598. Two literal loads and the word store retire 3.
 * The four framebuffer registers are written FB_CFG_2, FB_SIZE, FB_ADDR and
 * FB_CFG_1 last; each address/value load and store retires 3, so 12. The
 * BRA ./NOP park retires 2. The workpoint is therefore 153641.
 *
 * Every VRAM/PVR store increments source_revision: 8*4800 long stores, one
 * word sentinel store and four register stores make 38405. These counts are
 * manually derived from this word list and re-asserted independently below. */
static const uint16_t case_pvr_test_card_words[] = {
    UINT16_C(0xd124), UINT16_C(0xd025), UINT16_C(0xd225), UINT16_C(0x2012), UINT16_C(0x7004), UINT16_C(0x4210), UINT16_C(0x8bfb), UINT16_C(0xd124),
    UINT16_C(0xd024), UINT16_C(0xd225), UINT16_C(0x2012), UINT16_C(0x7004), UINT16_C(0x4210), UINT16_C(0x8bfb), UINT16_C(0xd123), UINT16_C(0xd024),
    UINT16_C(0xd224), UINT16_C(0x2012), UINT16_C(0x7004), UINT16_C(0x4210), UINT16_C(0x8bfb), UINT16_C(0xd123), UINT16_C(0xd023), UINT16_C(0xd224),
    UINT16_C(0x2012), UINT16_C(0x7004), UINT16_C(0x4210), UINT16_C(0x8bfb), UINT16_C(0xd122), UINT16_C(0xd023), UINT16_C(0xd223), UINT16_C(0x2012),
    UINT16_C(0x7004), UINT16_C(0x4210), UINT16_C(0x8bfb), UINT16_C(0xd122), UINT16_C(0xd022), UINT16_C(0xd223), UINT16_C(0x2012), UINT16_C(0x7004),
    UINT16_C(0x4210), UINT16_C(0x8bfb), UINT16_C(0xd121), UINT16_C(0xd022), UINT16_C(0xd222), UINT16_C(0x2012), UINT16_C(0x7004), UINT16_C(0x4210),
    UINT16_C(0x8bfb), UINT16_C(0xd121), UINT16_C(0xd021), UINT16_C(0xd222), UINT16_C(0x2012), UINT16_C(0x7004), UINT16_C(0x4210), UINT16_C(0x8bfb),
    UINT16_C(0xd020), UINT16_C(0xd121), UINT16_C(0x2011), UINT16_C(0xd021), UINT16_C(0xd121), UINT16_C(0x2012), UINT16_C(0xd021), UINT16_C(0xd122),
    UINT16_C(0x2012), UINT16_C(0xd022), UINT16_C(0xd122), UINT16_C(0x2012), UINT16_C(0xd022), UINT16_C(0xd123), UINT16_C(0x2012), UINT16_C(0xaffe),
    UINT16_C(0x0009), UINT16_C(0x0009), UINT16_C(0xffff), UINT16_C(0xffff), UINT16_C(0x0000), UINT16_C(0xa500), UINT16_C(0x12c0), UINT16_C(0x0000),
    UINT16_C(0xffe0), UINT16_C(0xffe0), UINT16_C(0x4b00), UINT16_C(0xa500), UINT16_C(0x12c0), UINT16_C(0x0000), UINT16_C(0x07ff), UINT16_C(0x07ff),
    UINT16_C(0x9600), UINT16_C(0xa500), UINT16_C(0x12c0), UINT16_C(0x0000), UINT16_C(0x07e0), UINT16_C(0x07e0), UINT16_C(0xe100), UINT16_C(0xa500),
    UINT16_C(0x12c0), UINT16_C(0x0000), UINT16_C(0xf81f), UINT16_C(0xf81f), UINT16_C(0x2c00), UINT16_C(0xa501), UINT16_C(0x12c0), UINT16_C(0x0000),
    UINT16_C(0xf800), UINT16_C(0xf800), UINT16_C(0x7700), UINT16_C(0xa501), UINT16_C(0x12c0), UINT16_C(0x0000), UINT16_C(0x001f), UINT16_C(0x001f),
    UINT16_C(0xc200), UINT16_C(0xa501), UINT16_C(0x12c0), UINT16_C(0x0000), UINT16_C(0x0000), UINT16_C(0x0000), UINT16_C(0x0d00), UINT16_C(0xa502),
    UINT16_C(0x12c0), UINT16_C(0x0000), UINT16_C(0x57fe), UINT16_C(0xa502), UINT16_C(0x7e57), UINT16_C(0x0000), UINT16_C(0x8048), UINT16_C(0xa05f),
    UINT16_C(0x0009), UINT16_C(0x0000), UINT16_C(0x805c), UINT16_C(0xa05f), UINT16_C(0xbc9f), UINT16_C(0x0013), UINT16_C(0x8050), UINT16_C(0xa05f),
    UINT16_C(0x0000), UINT16_C(0x0000), UINT16_C(0x8044), UINT16_C(0xa05f), UINT16_C(0x0005), UINT16_C(0x0000)
};

enum {
    CASE_WORD_COUNT = sizeof(case_pvr_test_card_words) / sizeof(case_pvr_test_card_words[0]),
    CASE_WORK = 153641,
    CASE_SOURCE_REVISION = 38405,
    CASE_SENTINEL_ROW = 239,
    CASE_SENTINEL_COLUMN = 319,
    CASE_SENTINEL_OFFSET = 153598,
    CASE_FIRST_BAR_WORD_LOW_WORD = 74,
    CASE_FIRST_FILL_BASE_LOW_WORD = 76,
    CASE_BLACK_BAR_COUNT_LOW_WORD = 120,
    CASE_FB_ADDR_VALUE_LOW_WORD = 136,
    CASE_FB_CFG_1_VALUE_LOW_WORD = 140
};

/* Literal probes: one centre pixel per bar in the locked order plus the
 * sentinel. They repeat the frozen spec words so a reordered or recoloured
 * bar is caught even when the oracle is not supplied. */
static const struct {
    uint32_t x, y;
    uint16_t word;
} case_probe_pixels[] = {
    {0U, 0U, UINT16_C(0xffff)},
    {0U, 30U, UINT16_C(0xffe0)},
    {0U, 60U, UINT16_C(0x07ff)},
    {0U, 90U, UINT16_C(0x07e0)},
    {0U, 120U, UINT16_C(0xf81f)},
    {0U, 150U, UINT16_C(0xf800)},
    {0U, 180U, UINT16_C(0x001f)},
    {0U, 210U, UINT16_C(0x0000)},
    {319U, 239U, UINT16_C(0x7e57)}
};

/* The capacity bound is the only required guard: capacity is the real buffer
 * size, so count <= capacity / 2 also keeps count * 2 from overflowing. */
static int guest_to_bytes(const uint16_t *words, size_t count, uint8_t *bytes,
                          size_t capacity, size_t *length) {
    if (count > capacity / 2U) return 0;
    for (size_t i = 0U; i < count; ++i) {
        bytes[i * 2U] = (uint8_t)(words[i] & UINT16_C(0x00ff));
        bytes[i * 2U + 1U] = (uint8_t)(words[i] >> 8U);
    }
    *length = count * 2U;
    return 1;
}

static void set_word_pair(uint16_t *words, size_t low_word, uint32_t value) {
    words[low_word] = (uint16_t)(value & UINT32_C(0xffff));
    words[low_word + 1U] = (uint16_t)(value >> 16U);
}

static uint16_t pixel_at(const uint8_t *frame, size_t offset) {
    return (uint16_t)((uint16_t)frame[offset] | ((uint16_t)frame[offset + 1U] << 8U));
}

/* Checks the snapshot in one fixed order and reports the first failure:
 * descriptor shape, stride, vram_offset, source_revision (so a truncated fill
 * is visible even where the expected pixel is zero), every byte, then
 * retired. A NULL oracle skips the byte comparison. */
static int descriptor_reason(const db_framebuffer_snapshot *snapshot,
                             uint32_t expected_stride, uint32_t expected_offset,
                             uint64_t expected_revision, uint64_t expected_retired,
                             const uint8_t *frame, const uint8_t *oracle,
                             char *diagnostic, size_t diagnostic_capacity) {
    if (snapshot->width != DB_FRAME_WIDTH || snapshot->height != DB_FRAME_HEIGHT ||
        snapshot->format != DB_PIXEL_FORMAT_RGB565_LE || snapshot->valid != 1U ||
        snapshot->length_bytes != DB_FRAME_BYTES) {
        (void)snprintf(diagnostic, diagnostic_capacity, "descriptor-shape-mismatch");
        return 0;
    }
    if (snapshot->stride_bytes != expected_stride) {
        (void)snprintf(diagnostic, diagnostic_capacity,
            "descriptor-stride-mismatch expected=%u actual=%u",
            (unsigned)expected_stride, (unsigned)snapshot->stride_bytes);
        return 0;
    }
    if (snapshot->vram_offset != expected_offset) {
        (void)snprintf(diagnostic, diagnostic_capacity,
            "descriptor-offset-mismatch expected=0x%08x actual=0x%08x",
            (unsigned)expected_offset, (unsigned)snapshot->vram_offset);
        return 0;
    }
    if (snapshot->source_revision != expected_revision) {
        (void)snprintf(diagnostic, diagnostic_capacity,
            "fill-truncated source_revision=%llu expected=%llu",
            (unsigned long long)snapshot->source_revision,
            (unsigned long long)expected_revision);
        return 0;
    }
    if (oracle != NULL) {
        for (size_t offset = 0U; offset < DB_FRAME_BYTES; offset += 2U) {
            const uint16_t expected = pixel_at(oracle, offset);
            const uint16_t actual = pixel_at(frame, offset);
            if (actual != expected) {
                (void)snprintf(diagnostic, diagnostic_capacity,
                    "pixel-mismatch offset=0x%08x row=%u column=%u expected=0x%04x actual=0x%04x",
                    (unsigned)offset, (unsigned)(offset / DB_FRAME_STRIDE_BYTES),
                    (unsigned)((offset % DB_FRAME_STRIDE_BYTES) / 2U), expected, actual);
                return 0;
            }
        }
    }
    if (snapshot->retired != expected_retired) {
        (void)snprintf(diagnostic, diagnostic_capacity,
            "retired-mismatch retired=%llu expected=%llu",
            (unsigned long long)snapshot->retired, (unsigned long long)expected_retired);
        return 0;
    }
    diagnostic[0] = '\0';
    return 1;
}

static int probe_reason(const uint8_t *frame, char *diagnostic,
                        size_t diagnostic_capacity) {
    for (size_t i = 0U; i < sizeof(case_probe_pixels) / sizeof(case_probe_pixels[0]); ++i) {
        const size_t offset = (size_t)case_probe_pixels[i].y * DB_FRAME_STRIDE_BYTES +
            (size_t)case_probe_pixels[i].x * 2U;
        const uint16_t actual = pixel_at(frame, offset);
        if (actual != case_probe_pixels[i].word) {
            (void)snprintf(diagnostic, diagnostic_capacity,
                "pixel-mismatch offset=0x%08x row=%u column=%u expected=0x%04x actual=0x%04x",
                (unsigned)offset, (unsigned)case_probe_pixels[i].y,
                (unsigned)case_probe_pixels[i].x, case_probe_pixels[i].word, actual);
            return 0;
        }
    }
    diagnostic[0] = '\0';
    return 1;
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

static int read_oracle(const char *path, uint8_t *bytes, size_t capacity) {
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
    if (count != DB_FRAME_BYTES) {
        (void)fprintf(stderr, "fixture-identity expected=%u actual=%zu\n",
            (unsigned)DB_FRAME_BYTES, count);
        return 0;
    }
    return 1;
}

static int write_dump(const char *path, const uint8_t *frame) {
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        (void)fprintf(stderr, "dump-open-failed: %s\n", path);
        return 0;
    }
    const size_t written = fwrite(frame, 1U, DB_FRAME_BYTES, file);
    const int failed = ferror(file);
    const int closed = fclose(file);
    if (written != DB_FRAME_BYTES || failed != 0 || closed != 0) {
        (void)fprintf(stderr, "dump-write-failed: %s\n", path);
        return 0;
    }
    return 1;
}

static int execute_card(const uint8_t *image, size_t length, uint32_t budget,
                        db_machine **machine, db_run_result *result) {
    if (db_create(DB_SCENE_PROFILE_ID, machine) != DB_OK || *machine == NULL) return 0;
    if (db_load(*machine, image, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK) return 0;
    if (db_run(*machine, budget, result) != DB_OK) return 0;
    return 1;
}

int main(int argc, char **argv) {
    enum {
        MUTANT_NONE = 0,
        MUTANT_WRONG_PIXEL,
        MUTANT_WRONG_ADDRESS,
        MUTANT_TRUNCATED_FILL,
        MUTANT_REFUSED_TUPLE,
        MUTANT_MISSING_OUTPUT,
        MUTANT_GUEST_FAULT
    };
    const char *fixture_path = NULL;
    const char *oracle_path = NULL;
    const char *dump_path = NULL;
    int wrong_stride = 0;
    int mutant = MUTANT_NONE;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--fixture") == 0 && i + 1 < argc && fixture_path == NULL) {
            fixture_path = argv[++i];
        } else if (strcmp(argv[i], "--oracle") == 0 && i + 1 < argc && oracle_path == NULL) {
            oracle_path = argv[++i];
        } else if (strcmp(argv[i], "--dump") == 0 && i + 1 < argc && dump_path == NULL) {
            dump_path = argv[++i];
        } else if (strcmp(argv[i], "--wrong-stride") == 0 && wrong_stride == 0) {
            wrong_stride = 1;
        } else if (strcmp(argv[i], "--mutant-wrong-pixel") == 0 && mutant == MUTANT_NONE) {
            mutant = MUTANT_WRONG_PIXEL;
        } else if (strcmp(argv[i], "--mutant-wrong-address") == 0 && mutant == MUTANT_NONE) {
            mutant = MUTANT_WRONG_ADDRESS;
        } else if (strcmp(argv[i], "--mutant-truncated-fill") == 0 && mutant == MUTANT_NONE) {
            mutant = MUTANT_TRUNCATED_FILL;
        } else if (strcmp(argv[i], "--mutant-refused-tuple") == 0 && mutant == MUTANT_NONE) {
            mutant = MUTANT_REFUSED_TUPLE;
        } else if (strcmp(argv[i], "--mutant-missing-output") == 0 && mutant == MUTANT_NONE) {
            mutant = MUTANT_MISSING_OUTPUT;
        } else if (strcmp(argv[i], "--mutant-guest-fault") == 0 && mutant == MUTANT_NONE) {
            mutant = MUTANT_GUEST_FAULT;
        } else {
            (void)fprintf(stderr,
                "usage: %s [--fixture PATH] [--oracle PATH] [--dump PATH] [--wrong-stride]"
                " [--mutant-wrong-pixel | --mutant-wrong-address | --mutant-truncated-fill"
                " | --mutant-refused-tuple | --mutant-missing-output | --mutant-guest-fault]\n",
                argv[0]);
            return 2;
        }
    }
    if (mutant != MUTANT_NONE && wrong_stride != 0) return 2;

    uint8_t image[DB_SCENE_IMAGE_MAX + 1U];
    size_t image_length = 0U;
    if (fixture_path != NULL) {
        if (!read_fixture(fixture_path, image, sizeof(image), &image_length)) return 1;
    } else if (!guest_to_bytes(case_pvr_test_card_words, CASE_WORD_COUNT,
                   image, sizeof(image), &image_length)) {
        fputs("fixture-encoding-failed\n", stderr);
        return 1;
    }

    uint8_t oracle[DB_FRAME_BYTES + 1U];
    const uint8_t *expected = NULL;
    if (oracle_path != NULL) {
        if (!read_oracle(oracle_path, oracle, sizeof(oracle))) return 1;
        expected = oracle;
    }

    /* Named mutants patch only the literal slots their control names; the
     * store count and every other word stay unchanged. */
    if (mutant != MUTANT_NONE) {
        uint16_t words[CASE_WORD_COUNT];
        memcpy(words, case_pvr_test_card_words, sizeof(words));
        if (mutant == MUTANT_WRONG_PIXEL) {
            set_word_pair(words, CASE_FIRST_BAR_WORD_LOW_WORD, UINT32_C(0x00000000));
        } else if (mutant == MUTANT_WRONG_ADDRESS) {
            set_word_pair(words, CASE_FB_ADDR_VALUE_LOW_WORD, UINT32_C(4));
        } else if (mutant == MUTANT_TRUNCATED_FILL) {
            set_word_pair(words, CASE_BLACK_BAR_COUNT_LOW_WORD, UINT32_C(4799));
        } else if (mutant == MUTANT_REFUSED_TUPLE) {
            set_word_pair(words, CASE_FB_CFG_1_VALUE_LOW_WORD, UINT32_C(1));
        } else if (mutant == MUTANT_MISSING_OUTPUT) {
            set_word_pair(words, CASE_FB_CFG_1_VALUE_LOW_WORD, UINT32_C(0));
        } else {
            set_word_pair(words, CASE_FIRST_FILL_BASE_LOW_WORD, UINT32_C(0xa5000001));
        }
        if (!guest_to_bytes(words, CASE_WORD_COUNT, image, sizeof(image), &image_length)) {
            fputs("fixture-encoding-failed\n", stderr);
            return 1;
        }
    }

    db_machine *machine = NULL;
    db_run_result result;
    if (!execute_card(image, image_length, CASE_WORK, &machine, &result)) {
        fputs("machine-setup-failed\n", stderr);
        return 1;
    }
    if (mutant == MUTANT_GUEST_FAULT) {
        if (result.stop != DB_STOP_STORE_FAULT || result.fault_address != UINT32_C(0xa5000001)) {
            (void)fprintf(stderr, "guest-fault-mismatch stop=%d address=0x%08x\n",
                (int)result.stop, (unsigned)result.fault_address);
            db_destroy(machine);
            return 1;
        }
        (void)fprintf(stderr, "guest-fault stop=%d address=0x%08x\n",
            (int)result.stop, (unsigned)result.fault_address);
        db_destroy(machine);
        return 1;
    }
    if (result.stop != DB_STOP_BUDGET || result.retired != (uint32_t)CASE_WORK) {
        (void)fprintf(stderr, "run-stop stop=%d retired=%u expected=%u\n",
            (int)result.stop, (unsigned)result.retired, (unsigned)CASE_WORK);
        db_destroy(machine);
        return 1;
    }

    uint8_t frame[DB_FRAME_BYTES];
    db_framebuffer_snapshot snapshot;
    const db_status status = db_copy_framebuffer(machine, frame, sizeof(frame), &snapshot);
    if (status != DB_OK) {
        if (status == DB_UNSUPPORTED) {
            (void)fprintf(stderr, "register-tuple-refused status=%d\n", (int)status);
        } else if (status == DB_NO_OUTPUT) {
            (void)fprintf(stderr, "no-output status=%d\n", (int)status);
        } else {
            (void)fprintf(stderr, "copy-refused status=%d\n", (int)status);
        }
        db_destroy(machine);
        return 1;
    }

    char diagnostic[192];
    const uint32_t expected_stride = wrong_stride != 0 ? UINT32_C(1280) : DB_FRAME_STRIDE_BYTES;
    if (!descriptor_reason(&snapshot, expected_stride, UINT32_C(0), CASE_SOURCE_REVISION,
            (uint64_t)CASE_WORK, frame, expected, diagnostic, sizeof(diagnostic))) {
        (void)fprintf(stderr, "%s\n", diagnostic);
        db_destroy(machine);
        return 1;
    }
    if (!probe_reason(frame, diagnostic, sizeof(diagnostic))) {
        (void)fprintf(stderr, "%s\n", diagnostic);
        db_destroy(machine);
        return 1;
    }

    /* The card is one-shot: zero work must retire nothing and the repeat copy
     * must be byte-identical with identical metadata. */
    if (db_run(machine, 0U, &result) != DB_OK || result.retired != 0U) {
        fputs("replay-work-mismatch\n", stderr);
        db_destroy(machine);
        return 1;
    }
    uint8_t repeated[DB_FRAME_BYTES];
    db_framebuffer_snapshot repeated_snapshot;
    if (db_copy_framebuffer(machine, repeated, sizeof(repeated), &repeated_snapshot) != DB_OK ||
        memcmp(repeated, frame, DB_FRAME_BYTES) != 0 ||
        repeated_snapshot.width != snapshot.width || repeated_snapshot.height != snapshot.height ||
        repeated_snapshot.stride_bytes != snapshot.stride_bytes ||
        repeated_snapshot.format != snapshot.format || repeated_snapshot.valid != snapshot.valid ||
        repeated_snapshot.length_bytes != snapshot.length_bytes ||
        repeated_snapshot.vram_offset != snapshot.vram_offset ||
        repeated_snapshot.source_revision != snapshot.source_revision ||
        repeated_snapshot.retired != snapshot.retired) {
        fputs("replay-copy-mismatch\n", stderr);
        db_destroy(machine);
        return 1;
    }

    if (dump_path != NULL && !write_dump(dump_path, frame)) {
        db_destroy(machine);
        return 1;
    }

    (void)printf("descriptor width=%u height=%u stride=%u format=%u valid=%u length=%u"
        " vram_offset=0x%08x source_revision=%llu retired=%llu\n",
        (unsigned)snapshot.width, (unsigned)snapshot.height, (unsigned)snapshot.stride_bytes,
        (unsigned)snapshot.format, (unsigned)snapshot.valid, (unsigned)snapshot.length_bytes,
        (unsigned)snapshot.vram_offset, (unsigned long long)snapshot.source_revision,
        (unsigned long long)snapshot.retired);
    db_destroy(machine);
    puts("PASS: original test card writes the declared RGB565 frame and four framebuffer registers");
    return 0;
}
