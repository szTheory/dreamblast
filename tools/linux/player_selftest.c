#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "player.h"

#include <SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

/* The headless proof runs the machine directly: it initializes no video,
 * audio or controller subsystem and creates no window or renderer. The only
 * SDL call is the linked-version query, which is safe before initialization. */

enum {
    SELFTEST_WORK = 153641,
    SELFTEST_SOURCE_REVISION = 38405,
    SELFTEST_NEUTRAL_WORK = 1597,
    SELFTEST_PRESSED_WORK = 2698,
    SELFTEST_PRESSED_DELTA = 1101,
    SELFTEST_REPORT_CAPACITY = 65536,
    SELFTEST_TEMP_ATTEMPTS = 8
};

typedef struct selftest_text {
    char bytes[SELFTEST_REPORT_CAPACITY];
    size_t length;
    int overflow;
} selftest_text;

typedef struct selftest_frame_observation {
    uint32_t stop;
    uint32_t retired;
    uint64_t cumulative_retired;
    db_framebuffer_snapshot snapshot;
    int oracle_match;
    unsigned reset_count;
    unsigned reset_generation;
    int reset_replay;
    int reset_before_load_refused;
    db_player_rect viewport;
    unsigned cadence_steps_zero;
    unsigned cadence_steps_one_period;
    unsigned cadence_steps_at_cap;
    int cadence_non_budget_stops;
} selftest_frame_observation;

typedef struct selftest_input_observation {
    int input_effect;
    int reset_replay;
    int unknown_bit_refused;
    int mapping_ok;
    unsigned reset_count;
    unsigned reset_generation;
} selftest_input_observation;

/* Public-domain SHA-256, adapted from the public-domain implementation
 * published by Brad Conte (crypto-algorithms). It hashes only the copied frame
 * so an expected digest can be asserted; the evidence lane recomputes the same
 * digest independently from the frame output. */
typedef struct selftest_sha256 {
    uint32_t state[8];
    uint64_t bit_count;
    uint8_t block[64];
    size_t block_length;
} selftest_sha256;

static const uint32_t sha256_initial[8] = {
    UINT32_C(0x6a09e667), UINT32_C(0xbb67ae85), UINT32_C(0x3c6ef372), UINT32_C(0xa54ff53a),
    UINT32_C(0x510e527f), UINT32_C(0x9b05688c), UINT32_C(0x1f83d9ab), UINT32_C(0x5be0cd19)
};

static const uint32_t sha256_rounds[64] = {
    UINT32_C(0x428a2f98), UINT32_C(0x71374491), UINT32_C(0xb5c0fbcf), UINT32_C(0xe9b5dba5),
    UINT32_C(0x3956c25b), UINT32_C(0x59f111f1), UINT32_C(0x923f82a4), UINT32_C(0xab1c5ed5),
    UINT32_C(0xd807aa98), UINT32_C(0x12835b01), UINT32_C(0x243185be), UINT32_C(0x550c7dc3),
    UINT32_C(0x72be5d74), UINT32_C(0x80deb1fe), UINT32_C(0x9bdc06a7), UINT32_C(0xc19bf174),
    UINT32_C(0xe49b69c1), UINT32_C(0xefbe4786), UINT32_C(0x0fc19dc6), UINT32_C(0x240ca1cc),
    UINT32_C(0x2de92c6f), UINT32_C(0x4a7484aa), UINT32_C(0x5cb0a9dc), UINT32_C(0x76f988da),
    UINT32_C(0x983e5152), UINT32_C(0xa831c66d), UINT32_C(0xb00327c8), UINT32_C(0xbf597fc7),
    UINT32_C(0xc6e00bf3), UINT32_C(0xd5a79147), UINT32_C(0x06ca6351), UINT32_C(0x14292967),
    UINT32_C(0x27b70a85), UINT32_C(0x2e1b2138), UINT32_C(0x4d2c6dfc), UINT32_C(0x53380d13),
    UINT32_C(0x650a7354), UINT32_C(0x766a0abb), UINT32_C(0x81c2c92e), UINT32_C(0x92722c85),
    UINT32_C(0xa2bfe8a1), UINT32_C(0xa81a664b), UINT32_C(0xc24b8b70), UINT32_C(0xc76c51a3),
    UINT32_C(0xd192e819), UINT32_C(0xd6990624), UINT32_C(0xf40e3585), UINT32_C(0x106aa070),
    UINT32_C(0x19a4c116), UINT32_C(0x1e376c08), UINT32_C(0x2748774c), UINT32_C(0x34b0bcb5),
    UINT32_C(0x391c0cb3), UINT32_C(0x4ed8aa4a), UINT32_C(0x5b9cca4f), UINT32_C(0x682e6ff3),
    UINT32_C(0x748f82ee), UINT32_C(0x78a5636f), UINT32_C(0x84c87814), UINT32_C(0x8cc70208),
    UINT32_C(0x90befffa), UINT32_C(0xa4506ceb), UINT32_C(0xbef9a3f7), UINT32_C(0xc67178f2)
};

static uint32_t rotate_right(uint32_t value, unsigned shift) {
    return (value >> shift) | (value << (32U - shift));
}

static void sha256_compress(selftest_sha256 *context) {
    uint32_t words[64];
    for (unsigned index = 0U; index < 16U; ++index) {
        words[index] = ((uint32_t)context->block[index * 4U] << 24U) |
                       ((uint32_t)context->block[index * 4U + 1U] << 16U) |
                       ((uint32_t)context->block[index * 4U + 2U] << 8U) |
                       (uint32_t)context->block[index * 4U + 3U];
    }
    for (unsigned index = 16U; index < 64U; ++index) {
        const uint32_t low = rotate_right(words[index - 15U], 7U) ^
                             rotate_right(words[index - 15U], 18U) ^
                             (words[index - 15U] >> 3U);
        const uint32_t high = rotate_right(words[index - 2U], 17U) ^
                              rotate_right(words[index - 2U], 19U) ^
                              (words[index - 2U] >> 10U);
        words[index] = words[index - 16U] + low + words[index - 7U] + high;
    }
    uint32_t a = context->state[0];
    uint32_t b = context->state[1];
    uint32_t c = context->state[2];
    uint32_t d = context->state[3];
    uint32_t e = context->state[4];
    uint32_t f = context->state[5];
    uint32_t g = context->state[6];
    uint32_t h = context->state[7];
    for (unsigned index = 0U; index < 64U; ++index) {
        const uint32_t sum1 = rotate_right(e, 6U) ^ rotate_right(e, 11U) ^ rotate_right(e, 25U);
        const uint32_t choose = (e & f) ^ ((~e) & g);
        const uint32_t first = h + sum1 + choose + sha256_rounds[index] + words[index];
        const uint32_t sum0 = rotate_right(a, 2U) ^ rotate_right(a, 13U) ^ rotate_right(a, 22U);
        const uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
        const uint32_t second = sum0 + majority;
        h = g;
        g = f;
        f = e;
        e = d + first;
        d = c;
        c = b;
        b = a;
        a = first + second;
    }
    context->state[0] += a;
    context->state[1] += b;
    context->state[2] += c;
    context->state[3] += d;
    context->state[4] += e;
    context->state[5] += f;
    context->state[6] += g;
    context->state[7] += h;
}

static void sha256_digest(const uint8_t *bytes, size_t length, uint8_t digest[32]) {
    selftest_sha256 context;
    memcpy(context.state, sha256_initial, sizeof(context.state));
    context.bit_count = 0U;
    context.block_length = 0U;
    for (size_t index = 0U; index < length; ++index) {
        context.block[context.block_length++] = bytes[index];
        if (context.block_length == 64U) {
            sha256_compress(&context);
            context.block_length = 0U;
        }
    }
    const uint64_t bits = (uint64_t)length * UINT64_C(8);
    context.block[context.block_length++] = 0x80U;
    if (context.block_length > 56U) {
        while (context.block_length < 64U) context.block[context.block_length++] = 0U;
        sha256_compress(&context);
        context.block_length = 0U;
    }
    while (context.block_length < 56U) context.block[context.block_length++] = 0U;
    for (unsigned index = 0U; index < 8U; ++index) {
        context.block[56U + index] = (uint8_t)(bits >> (56U - 8U * index));
    }
    sha256_compress(&context);
    for (unsigned index = 0U; index < 8U; ++index) {
        digest[index * 4U] = (uint8_t)(context.state[index] >> 24U);
        digest[index * 4U + 1U] = (uint8_t)(context.state[index] >> 16U);
        digest[index * 4U + 2U] = (uint8_t)(context.state[index] >> 8U);
        digest[index * 4U + 3U] = (uint8_t)context.state[index];
    }
}

static int hex_value(char value) {
    if (value >= '0' && value <= '9') return value - '0';
    if (value >= 'a' && value <= 'f') return value - 'a' + 10;
    if (value >= 'A' && value <= 'F') return value - 'A' + 10;
    return -1;
}

static int parse_digest(const char *hex, uint8_t digest[32]) {
    if (hex == NULL || strlen(hex) != 64U) return 0;
    for (size_t index = 0U; index < 32U; ++index) {
        const int high = hex_value(hex[index * 2U]);
        const int low = hex_value(hex[index * 2U + 1U]);
        if (high < 0 || low < 0) return 0;
        digest[index] = (uint8_t)((high << 4) | low);
    }
    return 1;
}

static int print_selftest_refusal(enum db_player_refusal refusal, int code) {
    (void)fprintf(stderr, "dreamblast-player: %s\n", db_player_refusal_token(refusal));
    (void)fprintf(stderr, "dreamblast-player: %s\n", db_player_refusal_message(refusal));
    return code;
}

static void text_append(selftest_text *text, const char *format, ...) {
    if (text->overflow != 0 || text->length >= sizeof(text->bytes)) {
        text->overflow = 1;
        return;
    }
    va_list arguments;
    va_start(arguments, format);
    const int count = vsnprintf(text->bytes + text->length,
                                sizeof(text->bytes) - text->length, format, arguments);
    va_end(arguments);
    if (count < 0 || (size_t)count >= sizeof(text->bytes) - text->length) {
        text->overflow = 1;
        return;
    }
    text->length += (size_t)count;
}

static void text_string(selftest_text *text, const char *value) {
    text_append(text, "\"");
    for (const unsigned char *cursor = (const unsigned char *)value; *cursor != 0U; ++cursor) {
        const unsigned char byte = *cursor;
        if (byte == '"' || byte == '\\') text_append(text, "\\%c", (char)byte);
        else if (byte < 0x20U) text_append(text, "\\u%04x", (unsigned)byte);
        else text_append(text, "%c", (char)byte);
    }
    text_append(text, "\"");
}

static void text_string_array(selftest_text *text, const char *const *items, size_t count) {
    text_append(text, "[");
    for (size_t index = 0U; index < count; ++index) {
        if (index != 0U) text_append(text, ",");
        text_string(text, items[index]);
    }
    text_append(text, "]");
}

static void text_boolean(selftest_text *text, int value) {
    text_append(text, "%s", value != 0 ? "true" : "false");
}

/* A same-directory temporary file published with a hard link gives an atomic
 * no-replace write: the destination either keeps its previous content or
 * receives the complete payload, never a partial report. */
static int build_temp_path(char *out, size_t capacity, const char *path, unsigned attempt) {
    const int count = snprintf(out, capacity, "%s.tmp.%ld.%u", path, (long)getpid(), attempt);
    return count >= 0 && (size_t)count < capacity;
}

static enum db_player_refusal publish_bytes(const char *path, const uint8_t *bytes,
                                            size_t length,
                                            enum db_player_refusal exists_refusal,
                                            enum db_player_refusal failed_refusal) {
    char temporary[PATH_MAX];
    int descriptor = -1;
    for (unsigned attempt = 0U; attempt < (unsigned)SELFTEST_TEMP_ATTEMPTS; ++attempt) {
        if (!build_temp_path(temporary, sizeof(temporary), path, attempt)) return failed_refusal;
        descriptor = open(temporary, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (descriptor >= 0) break;
        if (errno != EEXIST) return failed_refusal;
    }
    if (descriptor < 0) return failed_refusal;
    int ok = 1;
    struct stat info;
    if (fstat(descriptor, &info) != 0 || !S_ISREG(info.st_mode)) ok = 0;
    size_t written = 0U;
    while (ok != 0 && written < length) {
        const ssize_t count = write(descriptor, bytes + written, length - written);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) { ok = 0; break; }
        written += (size_t)count;
    }
    if (ok != 0 && fsync(descriptor) != 0) ok = 0;
    if (close(descriptor) != 0) ok = 0;
    if (ok == 0) {
        (void)unlink(temporary);
        return failed_refusal;
    }
    if (link(temporary, path) != 0) {
        const int error = errno;
        (void)unlink(temporary);
        return error == EEXIST ? exists_refusal : failed_refusal;
    }
    (void)unlink(temporary);
    return DB_PLAYER_REFUSAL_NONE;
}

/* The oracle is an independent input. It is admitted whole, before any machine
 * runs, and must be exactly one frame long. */
static int load_oracle(const char *path, uint8_t *oracle, size_t *length) {
    size_t read_length = 0U;
    switch (db_player_read_bounded(path, oracle, (size_t)DB_FRAME_BYTES, &read_length)) {
    case DB_PLAYER_READ_OK:
        break;
    case DB_PLAYER_READ_MISSING:
        return print_selftest_refusal(DB_PLAYER_REFUSAL_ORACLE_MISSING, DB_PLAYER_EXIT_IO);
    case DB_PLAYER_READ_UNREADABLE:
        return print_selftest_refusal(DB_PLAYER_REFUSAL_ORACLE_UNREADABLE, DB_PLAYER_EXIT_IO);
    case DB_PLAYER_READ_NOT_REGULAR:
        return print_selftest_refusal(DB_PLAYER_REFUSAL_ORACLE_NOT_REGULAR, DB_PLAYER_EXIT_IO);
    case DB_PLAYER_READ_TOO_LARGE:
        return print_selftest_refusal(DB_PLAYER_REFUSAL_ORACLE_TOO_LARGE, DB_PLAYER_EXIT_INPUT);
    case DB_PLAYER_READ_FAILED:
    case DB_PLAYER_READ_GREW:
        return print_selftest_refusal(DB_PLAYER_REFUSAL_ORACLE_READ_FAILED, DB_PLAYER_EXIT_IO);
    }
    if (read_length == 0U) {
        return print_selftest_refusal(DB_PLAYER_REFUSAL_ORACLE_EMPTY, DB_PLAYER_EXIT_INPUT);
    }
    if (read_length != (size_t)DB_FRAME_BYTES) {
        return print_selftest_refusal(DB_PLAYER_REFUSAL_ORACLE_LENGTH, DB_PLAYER_EXIT_MISMATCH);
    }
    *length = read_length;
    return DB_PLAYER_EXIT_OK;
}

static int write_frame_report(const db_player_options *options, const db_player_image *image,
                              uint64_t oracle_bytes,
                              const selftest_frame_observation *observed,
                              const char *const *observations, size_t observation_count,
                              enum db_player_refusal failure, int exit_code) {
    if (options->report_path == NULL) return exit_code;
    selftest_text text;
    memset(&text, 0, sizeof(text));
    SDL_version linked;
    SDL_GetVersion(&linked);
    const char *status = failure == DB_PLAYER_REFUSAL_NONE ? "passed" : "failed";
    text_append(&text, "{\"schema\":1,\"mode\":\"frame\",\"status\":\"%s\",", status);
    text_append(&text, "\"build_id\":");
    text_string(&text, db_build_identity());
    text_append(&text, ",\"api_revision\":%" PRIu32 ",", DB_API_REVISION);
    text_append(&text, "\"sdl2_version\":\"%u.%u.%u\",", (unsigned)linked.major,
                (unsigned)linked.minor, (unsigned)linked.patch);
    text_append(&text, "\"profile\":");
    text_string(&text, DB_SCENE_PROFILE_ID);
    text_append(&text, ",\"image_bytes\":%zu,\"oracle_bytes\":%" PRIu64 ",",
                image->length, oracle_bytes);
    text_append(&text, "\"work\":%u,\"stop\":%u,\"retired\":%" PRIu32
                ",\"cumulative_retired\":%" PRIu64 ",",
                (unsigned)SELFTEST_WORK, (unsigned)observed->stop, observed->retired,
                observed->cumulative_retired);
    text_append(&text, "\"frame_bytes\":%" PRIu32 ",\"frame_width\":%" PRIu32
                ",\"frame_height\":%" PRIu32 ",\"frame_stride\":%" PRIu32
                ",\"frame_format\":%" PRIu32 ",\"source_revision\":%" PRIu64 ",",
                observed->snapshot.length_bytes, observed->snapshot.width,
                observed->snapshot.height, observed->snapshot.stride_bytes,
                observed->snapshot.format, observed->snapshot.source_revision);
    text_append(&text, "\"oracle_match\":");
    text_boolean(&text, observed->oracle_match);
    text_append(&text, ",\"reset_count\":%u,\"reset_generation\":%u,\"reset_replay\":",
                observed->reset_count, observed->reset_generation);
    text_boolean(&text, observed->reset_replay);
    text_append(&text, ",\"reset_before_load_refused\":");
    text_boolean(&text, observed->reset_before_load_refused);
    text_append(&text, ",\"viewport_x\":%d,\"viewport_y\":%d,\"viewport_width\":%d,"
                "\"viewport_height\":%d,",
                observed->viewport.x, observed->viewport.y, observed->viewport.width,
                observed->viewport.height);
    text_append(&text, "\"cadence_cap_ms\":%u,\"cadence_max_slices\":%u,"
                "\"cadence_steps_zero\":%u,\"cadence_steps_one_period\":%u,"
                "\"cadence_steps_at_cap\":%u,",
                (unsigned)(DB_PLAYER_STALL_CAP_NS / UINT64_C(1000000)),
                (unsigned)DB_PLAYER_MAX_SLICES, observed->cadence_steps_zero,
                observed->cadence_steps_one_period, observed->cadence_steps_at_cap);
    text_append(&text, "\"observations\":");
    text_string_array(&text, observations, observation_count);
    text_append(&text, ",\"failures\":[");
    if (failure != DB_PLAYER_REFUSAL_NONE) text_string(&text, db_player_refusal_token(failure));
    text_append(&text, "]}\n");
    if (text.overflow != 0) {
        return print_selftest_refusal(DB_PLAYER_REFUSAL_REPORT_WRITE_FAILED,
                                      DB_PLAYER_EXIT_EVIDENCE);
    }
    const enum db_player_refusal published = publish_bytes(
        options->report_path, (const uint8_t *)text.bytes, text.length,
        DB_PLAYER_REFUSAL_REPORT_EXISTS, DB_PLAYER_REFUSAL_REPORT_WRITE_FAILED);
    if (published != DB_PLAYER_REFUSAL_NONE) {
        return print_selftest_refusal(published, DB_PLAYER_EXIT_EVIDENCE);
    }
    return exit_code;
}

static int run_frame_selftest(const db_player_options *options, const db_player_image *image) {
    uint8_t oracle[DB_FRAME_BYTES];
    uint8_t frame[DB_FRAME_BYTES];
    uint8_t replay[DB_FRAME_BYTES];
    size_t oracle_length = 0U;
    const int oracle_code = load_oracle(options->oracle_path, oracle, &oracle_length);
    if (oracle_code != DB_PLAYER_EXIT_OK) return oracle_code;

    selftest_frame_observation observed;
    memset(&observed, 0, sizeof(observed));
    enum db_player_refusal failure = DB_PLAYER_REFUSAL_NONE;
    int exit_code = DB_PLAYER_EXIT_OK;
    int frame_available = 0;
    const char *observations[12];
    size_t observation_count = 0U;

    db_machine *machine = NULL;
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL) {
        return print_selftest_refusal(DB_PLAYER_REFUSAL_INTERNAL, DB_PLAYER_EXIT_INTERNAL);
    }

    /* A reset on a fresh, unloaded machine is refused and leaves it untouched. */
    if (db_reset(machine) == DB_INVALID_ARGUMENT) {
        observed.reset_before_load_refused = 1;
        observations[observation_count++] = "reset_before_load";
    } else {
        failure = DB_PLAYER_REFUSAL_RESET_BEFORE_LOAD;
        exit_code = DB_PLAYER_EXIT_MISMATCH;
    }

    if (failure == DB_PLAYER_REFUSAL_NONE &&
        db_load(machine, image->bytes, image->length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK) {
        failure = DB_PLAYER_REFUSAL_INTERNAL;
        exit_code = DB_PLAYER_EXIT_INTERNAL;
    }

    db_run_result run;
    memset(&run, 0, sizeof(run));
    if (failure == DB_PLAYER_REFUSAL_NONE) {
        if (db_run(machine, (uint32_t)SELFTEST_WORK, &run) != DB_OK ||
            run.stop != DB_STOP_BUDGET ||
            run.retired != (uint32_t)SELFTEST_WORK ||
            run.cumulative_retired != (uint64_t)SELFTEST_WORK) {
            failure = DB_PLAYER_REFUSAL_GUEST_FAULT;
            exit_code = DB_PLAYER_EXIT_MISMATCH;
        }
    }
    observed.stop = (uint32_t)run.stop;
    observed.retired = run.retired;
    observed.cumulative_retired = run.cumulative_retired;

    if (failure == DB_PLAYER_REFUSAL_NONE) {
        const db_status status = db_copy_framebuffer(machine, frame, sizeof(frame),
                                                     &observed.snapshot);
        if (status == DB_NO_OUTPUT) {
            failure = DB_PLAYER_REFUSAL_NO_FRAME;
            exit_code = DB_PLAYER_EXIT_MISMATCH;
        } else if (status == DB_UNSUPPORTED) {
            failure = DB_PLAYER_REFUSAL_UNSUPPORTED_FRAME;
            exit_code = DB_PLAYER_EXIT_MISMATCH;
        } else if (status != DB_OK) {
            failure = DB_PLAYER_REFUSAL_INTERNAL;
            exit_code = DB_PLAYER_EXIT_INTERNAL;
        } else if (observed.snapshot.width != DB_FRAME_WIDTH ||
                   observed.snapshot.height != DB_FRAME_HEIGHT ||
                   observed.snapshot.stride_bytes != DB_FRAME_STRIDE_BYTES ||
                   observed.snapshot.format != (uint32_t)DB_PIXEL_FORMAT_RGB565_LE ||
                   observed.snapshot.length_bytes != DB_FRAME_BYTES ||
                   observed.snapshot.source_revision != (uint64_t)SELFTEST_SOURCE_REVISION ||
                   observed.snapshot.retired != (uint64_t)SELFTEST_WORK ||
                   observed.snapshot.valid != 1U) {
            failure = DB_PLAYER_REFUSAL_UNSUPPORTED_FRAME;
            exit_code = DB_PLAYER_EXIT_MISMATCH;
        } else {
            frame_available = 1;
            observations[observation_count++] = "descriptor";
        }
    }

    if (failure == DB_PLAYER_REFUSAL_NONE) {
        observed.oracle_match = memcmp(frame, oracle, (size_t)DB_FRAME_BYTES) == 0;
        if (observed.oracle_match == 0) {
            failure = DB_PLAYER_REFUSAL_FRAME_MISMATCH;
            exit_code = DB_PLAYER_EXIT_MISMATCH;
        } else {
            observations[observation_count++] = "oracle_match";
        }
    }

    /* The expected digest is a live assertion over the copied frame. The
     * evidence lane still recomputes it independently from the frame output. */
    if (failure == DB_PLAYER_REFUSAL_NONE && options->expect_sha256 != NULL) {
        uint8_t expected[32];
        if (!parse_digest(options->expect_sha256, expected)) {
            failure = DB_PLAYER_REFUSAL_USAGE;
            exit_code = DB_PLAYER_EXIT_USAGE;
        } else {
            uint8_t actual[32];
            sha256_digest(frame, sizeof(frame), actual);
            if (memcmp(actual, expected, sizeof(expected)) != 0) {
                failure = DB_PLAYER_REFUSAL_FRAME_DIGEST_MISMATCH;
                exit_code = DB_PLAYER_EXIT_MISMATCH;
            }
        }
    }

    if (frame_available != 0 && options->frame_out_path != NULL) {
        const enum db_player_refusal published = publish_bytes(
            options->frame_out_path, frame, sizeof(frame),
            DB_PLAYER_REFUSAL_FRAME_OUT_EXISTS, DB_PLAYER_REFUSAL_FRAME_OUT_WRITE_FAILED);
        if (published != DB_PLAYER_REFUSAL_NONE) {
            db_destroy(machine);
            return print_selftest_refusal(published, DB_PLAYER_EXIT_EVIDENCE);
        }
    }

    if (failure == DB_PLAYER_REFUSAL_NONE) {
        if (db_reset(machine) != DB_OK) {
            failure = DB_PLAYER_REFUSAL_INTERNAL;
            exit_code = DB_PLAYER_EXIT_INTERNAL;
        } else {
            observed.reset_count = 1U;
            observed.reset_generation = 1U;
            db_run_result replay_run;
            db_framebuffer_snapshot replay_snapshot;
            memset(&replay_run, 0, sizeof(replay_run));
            memset(&replay_snapshot, 0, sizeof(replay_snapshot));
            if (db_run(machine, (uint32_t)SELFTEST_WORK, &replay_run) != DB_OK ||
                replay_run.stop != DB_STOP_BUDGET ||
                replay_run.retired != (uint32_t)SELFTEST_WORK ||
                replay_run.cumulative_retired != (uint64_t)SELFTEST_WORK ||
                db_copy_framebuffer(machine, replay, sizeof(replay), &replay_snapshot) != DB_OK ||
                memcmp(frame, replay, sizeof(frame)) != 0) {
                failure = DB_PLAYER_REFUSAL_FRAME_MISMATCH;
                exit_code = DB_PLAYER_EXIT_MISMATCH;
            } else {
                observed.reset_replay = 1;
                observations[observation_count++] = "reset_replay";
            }
        }
    }

    observed.viewport = db_player_viewport(1280, 800);
    if (observed.viewport.x == 160 && observed.viewport.y == 40 &&
        observed.viewport.width == 960 && observed.viewport.height == 720) {
        observations[observation_count++] = "viewport";
    } else if (failure == DB_PLAYER_REFUSAL_NONE) {
        failure = DB_PLAYER_REFUSAL_INTERNAL;
        exit_code = DB_PLAYER_EXIT_INTERNAL;
    }

    if (failure == DB_PLAYER_REFUSAL_NONE) {
        db_player_cadence cadence;
        memset(&cadence, 0, sizeof(cadence));
        observed.cadence_steps_zero = db_player_tick(machine, 0U, &cadence);
        observed.cadence_steps_one_period = db_player_tick(machine, DB_PLAYER_FRAME_NS, &cadence);
        observed.cadence_steps_at_cap = db_player_tick(
            machine, DB_PLAYER_FRAME_NS + DB_PLAYER_STALL_CAP_NS, &cadence);
        if (observed.cadence_steps_zero != 0U ||
            observed.cadence_steps_one_period != 1U ||
            observed.cadence_steps_at_cap != (unsigned)DB_PLAYER_MAX_SLICES) {
            failure = DB_PLAYER_REFUSAL_INTERNAL;
            exit_code = DB_PLAYER_EXIT_INTERNAL;
        } else {
            observations[observation_count++] = "cadence_zero";
            observations[observation_count++] = "cadence_one_period";
            observations[observation_count++] = "cadence_at_cap";
        }
    }

    /* A refused slice ends catch-up instead of running the remaining slices. */
    if (failure == DB_PLAYER_REFUSAL_NONE) {
        db_machine *idle = NULL;
        if (db_create(DB_SCENE_PROFILE_ID, &idle) != DB_OK || idle == NULL) {
            failure = DB_PLAYER_REFUSAL_INTERNAL;
            exit_code = DB_PLAYER_EXIT_INTERNAL;
        } else {
            db_player_cadence idle_cadence;
            memset(&idle_cadence, 0, sizeof(idle_cadence));
            const unsigned steps = db_player_tick(idle, DB_PLAYER_STALL_CAP_NS, &idle_cadence);
            db_destroy(idle);
            if (steps == 0U) {
                observed.cadence_non_budget_stops = 1;
                observations[observation_count++] = "cadence_non_budget_stops";
            } else {
                failure = DB_PLAYER_REFUSAL_INTERNAL;
                exit_code = DB_PLAYER_EXIT_INTERNAL;
            }
        }
    }

    db_destroy(machine);
    return write_frame_report(options, image, (uint64_t)oracle_length, &observed,
                              observations, observation_count, failure, exit_code);
}

static int write_input_report(const db_player_options *options, const db_player_image *image,
                              const selftest_input_observation *observed,
                              const char *const *observations, size_t observation_count,
                              enum db_player_refusal failure, int exit_code) {
    if (options->report_path == NULL) return exit_code;
    selftest_text text;
    memset(&text, 0, sizeof(text));
    SDL_version linked;
    SDL_GetVersion(&linked);
    const char *status = failure == DB_PLAYER_REFUSAL_NONE ? "passed" : "failed";
    text_append(&text, "{\"schema\":1,\"mode\":\"input\",\"status\":\"%s\",", status);
    text_append(&text, "\"build_id\":");
    text_string(&text, db_build_identity());
    text_append(&text, ",\"api_revision\":%" PRIu32 ",", DB_API_REVISION);
    text_append(&text, "\"sdl2_version\":\"%u.%u.%u\",", (unsigned)linked.major,
                (unsigned)linked.minor, (unsigned)linked.patch);
    text_append(&text, "\"profile\":");
    text_string(&text, DB_SCENE_PROFILE_ID);
    text_append(&text, ",\"image_bytes\":%zu,\"neutral_work\":%u,\"pressed_work\":%u,",
                image->length, (unsigned)SELFTEST_NEUTRAL_WORK,
                (unsigned)SELFTEST_PRESSED_WORK);
    text_append(&text, "\"input_effect\":");
    text_boolean(&text, observed->input_effect);
    text_append(&text, ",\"reset_replay\":");
    text_boolean(&text, observed->reset_replay);
    text_append(&text, ",\"unknown_bit_refused\":");
    text_boolean(&text, observed->unknown_bit_refused);
    text_append(&text, ",\"mapping_ok\":");
    text_boolean(&text, observed->mapping_ok);
    text_append(&text, ",\"reset_count\":%u,\"reset_generation\":%u,",
                observed->reset_count, observed->reset_generation);
    text_append(&text, "\"observations\":");
    text_string_array(&text, observations, observation_count);
    text_append(&text, ",\"failures\":[");
    if (failure != DB_PLAYER_REFUSAL_NONE) text_string(&text, db_player_refusal_token(failure));
    text_append(&text, "]}\n");
    if (text.overflow != 0) {
        return print_selftest_refusal(DB_PLAYER_REFUSAL_REPORT_WRITE_FAILED,
                                      DB_PLAYER_EXIT_EVIDENCE);
    }
    const enum db_player_refusal published = publish_bytes(
        options->report_path, (const uint8_t *)text.bytes, text.length,
        DB_PLAYER_REFUSAL_REPORT_EXISTS, DB_PLAYER_REFUSAL_REPORT_WRITE_FAILED);
    if (published != DB_PLAYER_REFUSAL_NONE) {
        return print_selftest_refusal(published, DB_PLAYER_EXIT_EVIDENCE);
    }
    return exit_code;
}

/* Every mapped keyboard and controller value is either zero, one scene button
 * bit or one host action. The tables are checked against their documented
 * entries and swept so an unknown code can never leak a foreign bit. */
static int mapping_ok(void) {
    if (db_player_key_bit(SDL_SCANCODE_UP) != DB_SCENE_BUTTON_UP ||
        db_player_key_bit(SDL_SCANCODE_DOWN) != DB_SCENE_BUTTON_DOWN ||
        db_player_key_bit(SDL_SCANCODE_LEFT) != DB_SCENE_BUTTON_LEFT ||
        db_player_key_bit(SDL_SCANCODE_RIGHT) != DB_SCENE_BUTTON_RIGHT ||
        db_player_key_bit(SDL_SCANCODE_SPACE) != DB_SCENE_BUTTON_A ||
        db_player_key_bit(SDL_SCANCODE_Z) != DB_SCENE_BUTTON_A ||
        db_player_key_bit(SDL_SCANCODE_X) != DB_SCENE_BUTTON_B ||
        db_player_key_bit(SDL_SCANCODE_A) != DB_SCENE_BUTTON_X ||
        db_player_key_bit(SDL_SCANCODE_S) != DB_SCENE_BUTTON_Y ||
        db_player_key_bit(SDL_SCANCODE_RETURN) != DB_SCENE_BUTTON_START ||
        db_player_key_bit(SDL_SCANCODE_R) != DB_PLAYER_ACTION_RESET ||
        db_player_key_bit(SDL_SCANCODE_ESCAPE) != DB_PLAYER_ACTION_QUIT ||
        db_player_key_bit(SDL_SCANCODE_UNKNOWN) != DB_PLAYER_ACTION_NONE ||
        db_player_key_bit(-1) != DB_PLAYER_ACTION_NONE) {
        return 0;
    }
    if (db_player_controller_bit(SDL_CONTROLLER_BUTTON_A) != DB_SCENE_BUTTON_A ||
        db_player_controller_bit(SDL_CONTROLLER_BUTTON_B) != DB_SCENE_BUTTON_B ||
        db_player_controller_bit(SDL_CONTROLLER_BUTTON_X) != DB_SCENE_BUTTON_X ||
        db_player_controller_bit(SDL_CONTROLLER_BUTTON_Y) != DB_SCENE_BUTTON_Y ||
        db_player_controller_bit(SDL_CONTROLLER_BUTTON_START) != DB_SCENE_BUTTON_START ||
        db_player_controller_bit(SDL_CONTROLLER_BUTTON_DPAD_UP) != DB_SCENE_BUTTON_UP ||
        db_player_controller_bit(SDL_CONTROLLER_BUTTON_DPAD_DOWN) != DB_SCENE_BUTTON_DOWN ||
        db_player_controller_bit(SDL_CONTROLLER_BUTTON_DPAD_LEFT) != DB_SCENE_BUTTON_LEFT ||
        db_player_controller_bit(SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != DB_SCENE_BUTTON_RIGHT ||
        db_player_controller_bit(SDL_CONTROLLER_BUTTON_BACK) != DB_PLAYER_ACTION_RESET ||
        db_player_controller_bit(SDL_CONTROLLER_BUTTON_INVALID) != DB_PLAYER_ACTION_NONE ||
        db_player_controller_bit(99) != DB_PLAYER_ACTION_NONE) {
        return 0;
    }
    for (int code = 0; code < SDL_NUM_SCANCODES; ++code) {
        const uint16_t bit = db_player_key_bit(code);
        if (bit != DB_PLAYER_ACTION_NONE && bit != DB_PLAYER_ACTION_RESET &&
            bit != DB_PLAYER_ACTION_QUIT && (bit & (uint16_t)~DB_SCENE_BUTTON_MASK) != 0U) {
            return 0;
        }
    }
    for (int button = 0; button < (int)SDL_CONTROLLER_BUTTON_MAX; ++button) {
        const uint16_t bit = db_player_controller_bit(button);
        if (bit != DB_PLAYER_ACTION_NONE && bit != DB_PLAYER_ACTION_RESET &&
            (bit & (uint16_t)~DB_SCENE_BUTTON_MASK) != 0U) {
            return 0;
        }
    }
    return 1;
}

static int run_input_selftest(const db_player_options *options, const db_player_image *image) {
    uint8_t neutral[DB_FRAME_BYTES];
    uint8_t pressed[DB_FRAME_BYTES];
    uint8_t replay[DB_FRAME_BYTES];
    uint8_t refused[DB_FRAME_BYTES];
    selftest_input_observation observed;
    memset(&observed, 0, sizeof(observed));
    enum db_player_refusal failure = DB_PLAYER_REFUSAL_NONE;
    int exit_code = DB_PLAYER_EXIT_OK;
    const char *observations[8];
    size_t observation_count = 0U;

    db_machine *machine = NULL;
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL) {
        return print_selftest_refusal(DB_PLAYER_REFUSAL_INTERNAL, DB_PLAYER_EXIT_INTERNAL);
    }
    if (db_load(machine, image->bytes, image->length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK) {
        db_destroy(machine);
        return print_selftest_refusal(DB_PLAYER_REFUSAL_INTERNAL, DB_PLAYER_EXIT_INTERNAL);
    }

    const db_scene_input neutral_input = { 0U, 0U, 0U, 128U, 128U };
    const db_scene_input pressed_input = { DB_SCENE_BUTTON_A, 0U, 0U, 128U, 128U };
    db_framebuffer_snapshot snapshot;
    db_run_result run;

    if (db_submit_input(machine, &neutral_input) != DB_OK) {
        failure = DB_PLAYER_REFUSAL_INPUT_REFUSED;
        exit_code = DB_PLAYER_EXIT_MISMATCH;
    }
    memset(&run, 0, sizeof(run));
    memset(&snapshot, 0, sizeof(snapshot));
    if (failure == DB_PLAYER_REFUSAL_NONE) {
        if (db_run(machine, (uint32_t)SELFTEST_NEUTRAL_WORK, &run) != DB_OK ||
            run.stop != DB_STOP_BUDGET ||
            run.retired != (uint32_t)SELFTEST_NEUTRAL_WORK ||
            run.cumulative_retired != (uint64_t)SELFTEST_NEUTRAL_WORK ||
            db_copy_framebuffer(machine, neutral, sizeof(neutral), &snapshot) != DB_OK) {
            failure = DB_PLAYER_REFUSAL_GUEST_FAULT;
            exit_code = DB_PLAYER_EXIT_MISMATCH;
        }
    }

    if (failure == DB_PLAYER_REFUSAL_NONE) {
        if (db_submit_input(machine, &pressed_input) != DB_OK) {
            failure = DB_PLAYER_REFUSAL_INPUT_REFUSED;
            exit_code = DB_PLAYER_EXIT_MISMATCH;
        } else if (db_run(machine, (uint32_t)SELFTEST_PRESSED_DELTA, &run) != DB_OK ||
                   run.stop != DB_STOP_BUDGET ||
                   run.retired != (uint32_t)SELFTEST_PRESSED_DELTA ||
                   run.cumulative_retired != (uint64_t)SELFTEST_PRESSED_WORK ||
                   db_copy_framebuffer(machine, pressed, sizeof(pressed), &snapshot) != DB_OK) {
            failure = DB_PLAYER_REFUSAL_GUEST_FAULT;
            exit_code = DB_PLAYER_EXIT_MISMATCH;
        } else {
            observed.input_effect = memcmp(neutral, pressed, sizeof(neutral)) != 0;
            if (observed.input_effect == 0) {
                failure = DB_PLAYER_REFUSAL_FRAME_MISMATCH;
                exit_code = DB_PLAYER_EXIT_MISMATCH;
            } else {
                observations[observation_count++] = "input_effect";
            }
        }
    }

    if (failure == DB_PLAYER_REFUSAL_NONE) {
        if (db_reset(machine) != DB_OK) {
            failure = DB_PLAYER_REFUSAL_INTERNAL;
            exit_code = DB_PLAYER_EXIT_INTERNAL;
        } else {
            observed.reset_count = 1U;
            observed.reset_generation = 1U;
            if (db_submit_input(machine, &neutral_input) != DB_OK ||
                db_run(machine, (uint32_t)SELFTEST_NEUTRAL_WORK, &run) != DB_OK ||
                run.stop != DB_STOP_BUDGET ||
                run.retired != (uint32_t)SELFTEST_NEUTRAL_WORK ||
                run.cumulative_retired != (uint64_t)SELFTEST_NEUTRAL_WORK ||
                db_copy_framebuffer(machine, replay, sizeof(replay), &snapshot) != DB_OK) {
                failure = DB_PLAYER_REFUSAL_FRAME_MISMATCH;
                exit_code = DB_PLAYER_EXIT_MISMATCH;
            } else {
                observed.reset_replay = memcmp(neutral, replay, sizeof(neutral)) == 0;
                if (observed.reset_replay == 0) {
                    failure = DB_PLAYER_REFUSAL_FRAME_MISMATCH;
                    exit_code = DB_PLAYER_EXIT_MISMATCH;
                } else {
                    observations[observation_count++] = "reset_replay";
                }
            }
        }
    }

    if (failure == DB_PLAYER_REFUSAL_NONE) {
        const db_scene_input unknown_input = { 0x0001U, 0U, 0U, 128U, 128U };
        const db_status refused_status = db_submit_input(machine, &unknown_input);
        if (refused_status != DB_INVALID_ARGUMENT ||
            db_copy_framebuffer(machine, refused, sizeof(refused), &snapshot) != DB_OK) {
            failure = DB_PLAYER_REFUSAL_INPUT_REFUSED;
            exit_code = DB_PLAYER_EXIT_MISMATCH;
        } else {
            observed.unknown_bit_refused = memcmp(refused, replay, sizeof(replay)) == 0;
            if (observed.unknown_bit_refused == 0) {
                failure = DB_PLAYER_REFUSAL_INPUT_REFUSED;
                exit_code = DB_PLAYER_EXIT_MISMATCH;
            } else {
                observations[observation_count++] = "unknown_bit_refused";
            }
        }
    }

    observed.mapping_ok = mapping_ok();
    if (observed.mapping_ok == 0) {
        if (failure == DB_PLAYER_REFUSAL_NONE) {
            failure = DB_PLAYER_REFUSAL_INPUT_REFUSED;
            exit_code = DB_PLAYER_EXIT_MISMATCH;
        }
    } else {
        observations[observation_count++] = "mapping_ok";
    }

    db_destroy(machine);
    return write_input_report(options, image, &observed, observations, observation_count,
                              failure, exit_code);
}

int db_player_run_selftest(const db_player_options *options,
                           const db_player_image *image) {
    if (options->oracle_path != NULL) return run_frame_selftest(options, image);
    return run_input_selftest(options, image);
}
