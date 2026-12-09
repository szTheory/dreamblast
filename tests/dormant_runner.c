/* Public-API-only state recorder for dormant-equivalence regression evidence.
 *
 * It loads one image into a fresh machine, runs it twice (bounded bulk calls and
 * one-instruction calls) and prints one canonical line per run. The FNV-1a-64
 * values are regression digests only, not a security control. The recorded output
 * is compared by tests/test_dormant_equivalence.py; this program holds no oracle. */
#include "dreamblast/dreamblast.h"

#include <errno.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DORMANT_MAX_EVENTS 16U
#define DORMANT_CHUNK 65536U
#define DORMANT_FNV_OFFSET UINT64_C(14695981039346656037)
#define DORMANT_FNV_PRIME UINT64_C(1099511628211)
#define DORMANT_MAPLE_FIRST UINT32_C(0xa05f6c04)
#define DORMANT_AICA_BASE UINT32_C(0xa0700000)
#define DORMANT_AICA_COMMON UINT32_C(0xa0702800)
#define DORMANT_SOUND_BASE UINT32_C(0xa0800000)
#define DORMANT_SOUND_SIZE UINT32_C(0x00200000)
#define DORMANT_USAGE 2

typedef struct input_event {
    uint64_t at;
    db_scene_input input;
} input_event;

typedef struct options {
    const char *image;
    const char *profile_id;
    uint32_t load, entry, budget, steps, audio_frames;
    int have_image, have_profile, have_load, have_entry, have_budget, have_steps;
    input_event events[DORMANT_MAX_EVENTS];
    size_t event_count;
} options;

static uint8_t read_chunk[DORMANT_CHUNK];
static uint8_t frame_bytes[DB_FRAME_BYTES];
static uint8_t pcm_bytes[(size_t)DB_AUDIO_MAX_FRAMES * 4U];

static int fail(const char *message) {
    (void)fprintf(stderr, "dormant-runner: %s\n", message);
    return 1;
}

static int usage(const char *message) {
    (void)fprintf(stderr, "dormant-runner: usage error: %s\n", message);
    return DORMANT_USAGE;
}

static uint64_t fnv_update(uint64_t hash, const uint8_t *bytes, size_t length) {
    for (size_t i = 0U; i < length; ++i) {
        hash ^= (uint64_t)bytes[i];
        hash *= DORMANT_FNV_PRIME;
    }
    return hash;
}

static int parse_number(const char *text, uint64_t maximum, uint64_t *out) {
    char *end = NULL;
    if (text == NULL || text[0] == '\0' || text[0] == '-' || text[0] == '+' ||
        text[0] == ' ' || text[0] == '\t') return 0;
    errno = 0;
    const unsigned long long value = strtoull(text, &end, 0);
    if (errno != 0 || end == text || *end != '\0' || value > maximum) return 0;
    *out = (uint64_t)value;
    return 1;
}

static int parse_event(const char *text, input_event *event) {
    char copy[96];
    char *fields[6];
    size_t count = 0U;
    if (strlen(text) >= sizeof(copy)) return 0;
    (void)strcpy(copy, text);
    fields[count++] = copy;
    for (char *cursor = copy; *cursor != '\0'; ++cursor) {
        if (*cursor != ':') continue;
        if (count == 6U) return 0;
        *cursor = '\0';
        fields[count++] = cursor + 1;
    }
    if (count != 6U) return 0;
    uint64_t at, buttons, right, left, x, y;
    if (!parse_number(fields[0], UINT64_MAX, &at) || !parse_number(fields[1], UINT16_MAX, &buttons) ||
        !parse_number(fields[2], UINT8_MAX, &right) || !parse_number(fields[3], UINT8_MAX, &left) ||
        !parse_number(fields[4], UINT8_MAX, &x) || !parse_number(fields[5], UINT8_MAX, &y)) return 0;
    event->at = at;
    event->input.pressed_buttons = (uint16_t)buttons;
    event->input.right_trigger = (uint8_t)right;
    event->input.left_trigger = (uint8_t)left;
    event->input.stick_x = (uint8_t)x;
    event->input.stick_y = (uint8_t)y;
    return 1;
}

static int parse_options(int argc, char **argv, options *out) {
    memset(out, 0, sizeof(*out));
    for (int i = 1; i < argc; ++i) {
        const char *name = argv[i];
        if (i + 1 >= argc) return usage("option without a value");
        const char *value = argv[++i];
        uint64_t number = 0U;
        if (strcmp(name, "--image") == 0 && !out->have_image) {
            if (value[0] == '\0') return usage("empty image path");
            out->image = value;
            out->have_image = 1;
        } else if (strcmp(name, "--profile") == 0 && !out->have_profile) {
            if (strcmp(value, "scene") == 0) out->profile_id = DB_SCENE_PROFILE_ID;
            else if (strcmp(value, "diagnostic") == 0) out->profile_id = DB_PROFILE_ID;
            else return usage("profile must be scene or diagnostic");
            out->have_profile = 1;
        } else if (strcmp(name, "--load") == 0 && !out->have_load) {
            if (!parse_number(value, UINT32_MAX, &number)) return usage("malformed load address");
            out->load = (uint32_t)number;
            out->have_load = 1;
        } else if (strcmp(name, "--entry") == 0 && !out->have_entry) {
            if (!parse_number(value, UINT32_MAX, &number)) return usage("malformed entry address");
            out->entry = (uint32_t)number;
            out->have_entry = 1;
        } else if (strcmp(name, "--budget") == 0 && !out->have_budget) {
            if (!parse_number(value, UINT32_MAX, &number) || number == 0U)
                return usage("malformed or zero budget");
            out->budget = (uint32_t)number;
            out->have_budget = 1;
        } else if (strcmp(name, "--steps") == 0 && !out->have_steps) {
            if (!parse_number(value, UINT32_MAX, &number) || number == 0U)
                return usage("malformed or zero step count");
            out->steps = (uint32_t)number;
            out->have_steps = 1;
        } else if (strcmp(name, "--audio") == 0 && out->audio_frames == 0U) {
            if (!parse_number(value, DB_AUDIO_MAX_FRAMES, &number) || number == 0U)
                return usage("malformed or zero audio frame count");
            out->audio_frames = (uint32_t)number;
        } else if (strcmp(name, "--input") == 0) {
            if (out->event_count >= DORMANT_MAX_EVENTS) return usage("too many input events");
            if (!parse_event(value, &out->events[out->event_count])) return usage("malformed input event");
            if (out->event_count > 0U &&
                out->events[out->event_count].at < out->events[out->event_count - 1U].at)
                return usage("input events must be ordered by instruction count");
            ++out->event_count;
        } else {
            return usage("unknown or repeated option");
        }
    }
    if (!out->have_image || !out->have_profile || !out->have_load || !out->have_entry ||
        !out->have_budget || !out->have_steps) return usage("missing required option");
    if (out->event_count > 0U && strcmp(out->profile_id, DB_SCENE_PROFILE_ID) != 0)
        return usage("input events require the scene profile");
    if (out->audio_frames != 0U && strcmp(out->profile_id, DB_SCENE_PROFILE_ID) != 0)
        return usage("audio requires the scene profile");
    return 0;
}

/* Read at most DB_SCENE_IMAGE_MAX bytes; the read itself is bounded by max+1. */
static int read_image(const char *path, uint8_t *bytes, size_t *length) {
    FILE *file = fopen(path, "rb");
    if (file == NULL) return 0;
    const size_t got = fread(bytes, 1U, (size_t)DB_SCENE_IMAGE_MAX + 1U, file);
    const int failed = ferror(file);
    const int closed = fclose(file);
    if (failed != 0 || closed != 0 || got == 0U || got > (size_t)DB_SCENE_IMAGE_MAX) return 0;
    *length = got;
    return 1;
}

static int digest_region(const db_machine *machine, uint32_t base, uint32_t size, uint64_t *digest) {
    uint64_t hash = DORMANT_FNV_OFFSET;
    for (uint32_t offset = 0U; offset < size; offset += DORMANT_CHUNK) {
        const uint32_t remaining = size - offset;
        const size_t length = remaining < DORMANT_CHUNK ? (size_t)remaining : (size_t)DORMANT_CHUNK;
        if (db_read_memory(machine, base + offset, read_chunk, length) != DB_OK) return 0;
        hash = fnv_update(hash, read_chunk, length);
    }
    *digest = hash;
    return 1;
}

static int read_word(const db_machine *machine, uint32_t address, uint32_t *value) {
    uint8_t bytes[4];
    if (db_read_memory(machine, address, bytes, sizeof(bytes)) != DB_OK) return 0;
    *value = (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8U) |
        ((uint32_t)bytes[2] << 16U) | ((uint32_t)bytes[3] << 24U);
    return 1;
}

static int print_observation(const char *mode, db_machine *machine, const options *opts,
                             const db_profile *profile, const db_run_result *last) {
    db_snapshot state;
    uint64_t ram_digest = 0U;
    if (db_inspect(machine, &state) != DB_OK) return fail("db_inspect failed");
    if (!digest_region(machine, profile->ram_base, profile->ram_size, &ram_digest))
        return fail("RAM read failed");
    (void)printf("obs mode=%s stop=%u requested=%" PRIu32 " retired=%" PRIu32 " cumulative=%" PRIu64
                 " pc=%08" PRIx32 " fault=%08" PRIx32 " opcode=%04x gpr=",
                 mode, (unsigned)last->stop, last->requested, last->retired, last->cumulative_retired,
                 last->pc, last->fault_address, (unsigned)last->opcode);
    for (unsigned i = 0U; i < 16U; ++i)
        (void)printf("%s%08" PRIx32, i == 0U ? "" : ",", state.gpr[i]);
    (void)printf(" snap_pc=%08" PRIx32 " loaded=%" PRIu32 " snap_retired=%" PRIu64
                 " t=%" PRIu32 " pending=%" PRIu32 " target=%08" PRIx32 " ram=%016" PRIx64,
                 state.pc, state.loaded, state.retired, state.t, state.pending_branch,
                 state.branch_target, ram_digest);
    if (profile->vram_size == 0U) {
        (void)printf(" vram=- sound=- pvr=- maple=- aica=- fb=- pcm=-\n");
        return 0;
    }

    uint64_t vram_digest = 0U, sound_digest = 0U, aica_digest = DORMANT_FNV_OFFSET;
    if (!digest_region(machine, profile->vram_base, profile->vram_size, &vram_digest) ||
        !digest_region(machine, DORMANT_SOUND_BASE, DORMANT_SOUND_SIZE, &sound_digest))
        return fail("VRAM or sound RAM read failed");
    (void)printf(" vram=%016" PRIx64 " sound=%016" PRIx64, vram_digest, sound_digest);

    const uint32_t pvr_addresses[4] = {DB_PVR_FB_CFG_1, DB_PVR_FB_CFG_2, DB_PVR_FB_ADDR, DB_PVR_FB_SIZE};
    const uint32_t maple_addresses[4] = {
        DORMANT_MAPLE_FIRST, UINT32_C(0xa05f6c10), UINT32_C(0xa05f6c14), UINT32_C(0xa05f6c18)
    };
    uint32_t word = 0U;
    (void)printf(" pvr=");
    for (unsigned i = 0U; i < 4U; ++i) {
        if (!read_word(machine, pvr_addresses[i], &word)) return fail("PVR register read failed");
        (void)printf("%s%08" PRIx32, i == 0U ? "" : ",", word);
    }
    (void)printf(" maple=");
    for (unsigned i = 0U; i < 4U; ++i) {
        if (!read_word(machine, maple_addresses[i], &word)) return fail("Maple register read failed");
        (void)printf("%s%08" PRIx32, i == 0U ? "" : ",", word);
    }
    for (unsigned i = 0U; i < 17U; ++i) {
        const uint32_t address = i == 16U ? DORMANT_AICA_COMMON : DORMANT_AICA_BASE + i * 4U;
        uint8_t bytes[4];
        if (!read_word(machine, address, &word)) return fail("AICA register read failed");
        for (unsigned b = 0U; b < 4U; ++b) bytes[b] = (uint8_t)(word >> (8U * b));
        aica_digest = fnv_update(aica_digest, bytes, sizeof(bytes));
    }
    (void)printf(" aica=%016" PRIx64, aica_digest);

    db_framebuffer_snapshot meta;
    memset(&meta, 0, sizeof(meta));
    const db_status fb_status = db_copy_framebuffer(machine, frame_bytes, sizeof(frame_bytes), &meta);
    if (fb_status == DB_OK) {
        (void)printf(" fb=0:%016" PRIx64 ":%" PRIu32 ":%" PRIu64 ":%" PRIu64,
                     fnv_update(DORMANT_FNV_OFFSET, frame_bytes, sizeof(frame_bytes)),
                     meta.vram_offset, meta.source_revision, meta.retired);
    } else if (fb_status == DB_NO_OUTPUT || fb_status == DB_UNSUPPORTED) {
        (void)printf(" fb=%d", (int)fb_status);
    } else {
        return fail("db_copy_framebuffer returned an unexpected status");
    }

    /* Audio advances only the audio position, so it is read last and never feeds back. */
    if (opts->audio_frames == 0U) {
        (void)printf(" pcm=-\n");
        return 0;
    }
    db_audio_snapshot audio;
    memset(&audio, 0, sizeof(audio));
    if (db_advance_audio(machine, opts->audio_frames, pcm_bytes,
                         (size_t)opts->audio_frames * 4U, &audio) != DB_OK)
        return fail("db_advance_audio failed");
    (void)printf(" pcm=%" PRIu32 ":%016" PRIx64 ":%" PRIu64 ":%" PRIu64 "\n", audio.frames,
                 fnv_update(DORMANT_FNV_OFFSET, pcm_bytes, audio.bytes), audio.start_sample,
                 audio.end_sample);
    return 0;
}

static int execute(const char *mode, int step_mode, const options *opts, const uint8_t *image,
                   size_t image_length) {
    db_machine *machine = NULL;
    db_profile profile;
    db_run_result last;
    uint64_t total = 0U;
    size_t next_event = 0U;
    const uint64_t target = step_mode != 0 ? (uint64_t)opts->steps : (uint64_t)opts->budget;
    int status = 0;

    memset(&last, 0, sizeof(last));
    if (db_get_profile(opts->profile_id, &profile) != DB_OK) return fail("db_get_profile failed");
    if (db_create(opts->profile_id, &machine) != DB_OK || machine == NULL) return fail("db_create failed");
    if (db_load(machine, image, image_length, opts->load, opts->entry) != DB_OK) {
        db_destroy(machine);
        return fail("db_load refused the image");
    }
    while (total < target && status == 0) {
        while (next_event < opts->event_count && opts->events[next_event].at <= total) {
            if (db_submit_input(machine, &opts->events[next_event].input) != DB_OK) {
                status = fail("db_submit_input refused the scheduled input");
                break;
            }
            ++next_event;
        }
        if (status != 0) break;
        uint64_t chunk = step_mode != 0 ? 1U : target - total;
        if (chunk > DB_MAX_BUDGET) chunk = DB_MAX_BUDGET;
        if (step_mode == 0 && next_event < opts->event_count && opts->events[next_event].at - total < chunk)
            chunk = opts->events[next_event].at - total;
        if (db_run(machine, (uint32_t)chunk, &last) != DB_OK) {
            status = fail("db_run refused the call");
            break;
        }
        total += last.retired;
        if (last.stop != DB_STOP_BUDGET) break;
    }
    if (status == 0) status = print_observation(mode, machine, opts, &profile, &last);
    db_destroy(machine);
    return status;
}

int main(int argc, char **argv) {
    options opts;
    static uint8_t image[(size_t)DB_SCENE_IMAGE_MAX + 1U];
    size_t image_length = 0U;
    const int parsed = parse_options(argc, argv, &opts);
    if (parsed != 0) return parsed;
    if (!read_image(opts.image, image, &image_length)) return fail("image missing, empty or over the image bound");
    if (execute("bulk", 0, &opts, image, image_length) != 0) return 1;
    if (execute("step", 1, &opts, image, image_length) != 0) return 1;
    return 0;
}
