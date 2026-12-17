/*
 * Dreamblast libretro core: a thin host adapter over the public db_* scene API.
 *
 * The adapter owns no emulation logic. It reads one untrusted content path with
 * the same bounded, loader-free admission rules as the SDL player, submits
 * RetroPad input, runs the guest on a fixed 60 Hz monotonic accumulator and
 * presents a 320x240 RGB565 frame at pitch 640. It never writes a file,
 * performs no network I/O and allocates nothing per frame.
 */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "libretro.h"

#include "dreamblast/dreamblast.h"

#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

/* Mirrors tools/linux/player.h, which stays the source of truth for admission
 * and cadence. The core must not link the ELF loader, so the loader-free rules
 * are repeated here rather than shared. */
#define DB_LIBRETRO_IMAGE_CAPACITY DB_SCENE_IMAGE_MAX
#define DB_LIBRETRO_BUFFER_SIZE (DB_SCENE_IMAGE_MAX + 1U)
#define DB_LIBRETRO_SLICE_WORK UINT32_C(65536)
#define DB_LIBRETRO_MAX_SLICES 6U
#define DB_LIBRETRO_FRAME_NS (UINT64_C(1000000000) / 60U)
#define DB_LIBRETRO_STALL_CAP_NS UINT64_C(100000000)

_Static_assert(DB_FRAME_STRIDE_BYTES == DB_FRAME_WIDTH * 2U, "RGB565 row pitch");
_Static_assert(DB_LIBRETRO_IMAGE_CAPACITY == UINT32_C(65536), "scene image bound");

static db_machine *g_machine;
static int g_loaded;
static int g_can_dupe;
static int g_reset_requested;
static int g_select_down;
static uint64_t g_last_ns;
static uint64_t g_accumulator_ns;
static uint8_t g_frame[DB_FRAME_BYTES];
static uint8_t g_image[DB_LIBRETRO_BUFFER_SIZE];

static retro_environment_t g_environment;
static retro_video_refresh_t g_video_refresh;
static retro_audio_sample_t g_audio_sample;
static retro_audio_sample_batch_t g_audio_sample_batch;
static retro_input_poll_t g_input_poll;
static retro_input_state_t g_input_state;

static const struct retro_input_descriptor g_input_descriptors[] = {
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_B, "B" },
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_Y, "Y" },
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_SELECT, "Select (reset)" },
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_START, "Start" },
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_UP, "Up" },
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_DOWN, "Down" },
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_LEFT, "Left" },
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_RIGHT, "Right" },
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A, "A" },
    { 0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_X, "X" },
    { 0, 0, 0, 0, NULL }
};

static uint64_t monotonic_ns(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0U;
    return (uint64_t)now.tv_sec * UINT64_C(1000000000) + (uint64_t)now.tv_nsec;
}

static void emit_loaded(size_t length) {
    (void)fprintf(stderr, "DREAMBLAST libretro: loaded %zu bytes (scene)\n", length);
}

static void emit_refused(const char *token) {
    (void)fprintf(stderr, "DREAMBLAST libretro: refused %s\n", token);
}

static int ascii_lower(int value) {
    return value >= 'A' && value <= 'Z' ? value + ('a' - 'A') : value;
}

/* The final suffix is compared ASCII case-insensitively before the path is
 * opened. A disc container is refused whatever its content. */
static int has_disc_extension(const char *path) {
    const char *base = strrchr(path, '/');
    const char *name = base != NULL ? base + 1 : path;
    const char *dot = strrchr(name, '.');
    static const char *const suffixes[] = { "gdi", "cdi", "iso", "chd", "cue" };
    if (dot == NULL) return 0;
    for (size_t index = 0U; index < sizeof(suffixes) / sizeof(suffixes[0]); ++index) {
        const char *suffix = suffixes[index];
        const char *cursor = dot + 1;
        size_t offset = 0U;
        while (suffix[offset] != '\0' && cursor[offset] != '\0' &&
               ascii_lower((unsigned char)cursor[offset]) == suffix[offset]) {
            ++offset;
        }
        if (suffix[offset] == '\0' && cursor[offset] == '\0') return 1;
    }
    return 0;
}

/* Bounded, loader-free admission mirroring db_player_admit_image minus the ELF
 * flatten branch. Returns a stable refusal token, or NULL with *length set. */
static const char *admit_image(const char *path, size_t *length) {
    if (path == NULL) return "image_missing";
    if (has_disc_extension(path)) return "disc_container_unsupported";
    const int descriptor = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (descriptor < 0) {
        return errno == ENOENT ? "image_missing" : "image_unreadable";
    }
    struct stat info = { 0 };
    if (fstat(descriptor, &info) != 0) {
        (void)close(descriptor);
        return "image_unreadable";
    }
    if (!S_ISREG(info.st_mode)) {
        (void)close(descriptor);
        return "image_not_regular";
    }
    if (info.st_size < 0 ||
        (uintmax_t)info.st_size > (uintmax_t)DB_LIBRETRO_IMAGE_CAPACITY) {
        (void)close(descriptor);
        return "image_too_large";
    }
    const size_t expected = (size_t)info.st_size;
    size_t total = 0U;
    while (total < expected) {
        const ssize_t count = read(descriptor, g_image + total, expected - total);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) {
            (void)close(descriptor);
            return "image_read_failed";
        }
        total += (size_t)count;
    }
    uint8_t extra = 0U;
    for (;;) {
        const ssize_t count = read(descriptor, &extra, 1U);
        if (count < 0 && errno == EINTR) continue;
        if (count < 0) {
            (void)close(descriptor);
            return "image_read_failed";
        }
        if (count > 0) {
            (void)close(descriptor);
            return "image_grew";
        }
        break;
    }
    (void)close(descriptor);
    if (total == 0U) return "image_empty";
    if ((total & 1U) != 0U) return "image_odd_length";
    if (total >= 4U && g_image[0] == 0x7fU && g_image[1] == 0x45U &&
        g_image[2] == 0x4cU && g_image[3] == 0x46U) {
        return "elf_profile_unsupported";
    }
    *length = total;
    return NULL;
}

static void clear_state(void) {
    g_machine = NULL;
    g_loaded = 0;
    g_can_dupe = 0;
    g_reset_requested = 0;
    g_select_down = 0;
    g_last_ns = 0U;
    g_accumulator_ns = 0U;
}

RETRO_API void retro_set_environment(retro_environment_t cb) {
    g_environment = cb;
}

RETRO_API void retro_set_video_refresh(retro_video_refresh_t cb) {
    g_video_refresh = cb;
}

RETRO_API void retro_set_audio_sample(retro_audio_sample_t cb) {
    g_audio_sample = cb;
}

RETRO_API void retro_set_audio_sample_batch(retro_audio_sample_batch_t cb) {
    g_audio_sample_batch = cb;
}

RETRO_API void retro_set_input_poll(retro_input_poll_t cb) {
    g_input_poll = cb;
}

RETRO_API void retro_set_input_state(retro_input_state_t cb) {
    g_input_state = cb;
}

RETRO_API void retro_init(void) {
    /* A second retro_init is outside the libretro contract, but destroying any
     * live machine here keeps that misuse from leaking one. */
    if (g_machine != NULL) db_destroy(g_machine);
    clear_state();
}

RETRO_API void retro_deinit(void) {
    if (g_machine != NULL) db_destroy(g_machine);
    clear_state();
}

RETRO_API unsigned retro_api_version(void) {
    return RETRO_API_VERSION;
}

RETRO_API void retro_get_system_info(struct retro_system_info *info) {
    if (info == NULL) return;
    info->library_name = "Dreamblast";
    info->library_version = DB_LIBRETRO_VERSION;
    info->valid_extensions = "bin|BIN";
    info->need_fullpath = true;
    info->block_extract = true;
}

RETRO_API void retro_get_system_av_info(struct retro_system_av_info *info) {
    if (info == NULL) return;
    info->geometry.base_width = DB_FRAME_WIDTH;
    info->geometry.base_height = DB_FRAME_HEIGHT;
    info->geometry.max_width = DB_FRAME_WIDTH;
    info->geometry.max_height = DB_FRAME_HEIGHT;
    info->geometry.aspect_ratio = (float)DB_FRAME_WIDTH / (float)DB_FRAME_HEIGHT;
    info->timing.fps = 60.0;
    info->timing.sample_rate = (double)DB_AUDIO_SAMPLE_RATE;
}

RETRO_API void retro_set_controller_port_device(unsigned port, unsigned device) {
    /* One RetroPad on port 0; every other device request is ignored. */
    (void)port;
    (void)device;
}

RETRO_API void retro_reset(void) {
    if (g_loaded != 0 && g_machine != NULL) (void)db_reset(g_machine);
}

RETRO_API void retro_run(void) {
    if (g_loaded == 0 || g_machine == NULL) return;

    if (g_input_poll != NULL) g_input_poll();

    uint16_t pressed = 0U;
    if (g_input_state != NULL) {
        if (g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U, RETRO_DEVICE_ID_JOYPAD_B) != 0)
            pressed |= DB_SCENE_BUTTON_B;
        if (g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U, RETRO_DEVICE_ID_JOYPAD_Y) != 0)
            pressed |= DB_SCENE_BUTTON_Y;
        if (g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U, RETRO_DEVICE_ID_JOYPAD_START) != 0)
            pressed |= DB_SCENE_BUTTON_START;
        if (g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U, RETRO_DEVICE_ID_JOYPAD_UP) != 0)
            pressed |= DB_SCENE_BUTTON_UP;
        if (g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U, RETRO_DEVICE_ID_JOYPAD_DOWN) != 0)
            pressed |= DB_SCENE_BUTTON_DOWN;
        if (g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U, RETRO_DEVICE_ID_JOYPAD_LEFT) != 0)
            pressed |= DB_SCENE_BUTTON_LEFT;
        if (g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U, RETRO_DEVICE_ID_JOYPAD_RIGHT) != 0)
            pressed |= DB_SCENE_BUTTON_RIGHT;
        if (g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U, RETRO_DEVICE_ID_JOYPAD_A) != 0)
            pressed |= DB_SCENE_BUTTON_A;
        if (g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U, RETRO_DEVICE_ID_JOYPAD_X) != 0)
            pressed |= DB_SCENE_BUTTON_X;
        const int select =
            g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U, RETRO_DEVICE_ID_JOYPAD_SELECT) != 0;
        if (select != 0 && g_select_down == 0) g_reset_requested = 1;
        g_select_down = select;
    }

    if (g_reset_requested != 0) {
        (void)db_reset(g_machine);
        g_reset_requested = 0;
    }

    const db_scene_input input = {
        (uint16_t)(pressed & DB_SCENE_BUTTON_MASK), 0U, 0U, 128U, 128U
    };
    (void)db_submit_input(g_machine, &input);

    const uint64_t now = monotonic_ns();
    uint64_t elapsed = now >= g_last_ns ? now - g_last_ns : 0U;
    g_last_ns = now;
    if (elapsed > DB_LIBRETRO_STALL_CAP_NS) elapsed = DB_LIBRETRO_STALL_CAP_NS;
    g_accumulator_ns += elapsed;
    unsigned slices = 0U;
    while (g_accumulator_ns >= DB_LIBRETRO_FRAME_NS && slices < DB_LIBRETRO_MAX_SLICES) {
        db_run_result result = { 0 };
        if (db_run(g_machine, DB_LIBRETRO_SLICE_WORK, &result) != DB_OK ||
            result.stop != DB_STOP_BUDGET) {
            break;
        }
        g_accumulator_ns -= DB_LIBRETRO_FRAME_NS;
        ++slices;
    }
    if (g_accumulator_ns >= DB_LIBRETRO_FRAME_NS) g_accumulator_ns = 0U;

    db_framebuffer_snapshot snapshot = { 0 };
    const db_status status =
        db_copy_framebuffer(g_machine, g_frame, sizeof(g_frame), &snapshot);
    if (g_video_refresh == NULL) return;
    if (status == DB_OK) {
        g_video_refresh(g_frame, snapshot.width, snapshot.height,
                        (size_t)snapshot.stride_bytes);
    } else if (status == DB_NO_OUTPUT && g_can_dupe != 0) {
        g_video_refresh(NULL, DB_FRAME_WIDTH, DB_FRAME_HEIGHT,
                        (size_t)DB_FRAME_STRIDE_BYTES);
    }
}

RETRO_API size_t retro_serialize_size(void) {
    return 0U;
}

RETRO_API bool retro_serialize(void *data, size_t len) {
    (void)data;
    (void)len;
    return false;
}

RETRO_API bool retro_unserialize(const void *data, size_t len) {
    (void)data;
    (void)len;
    return false;
}

RETRO_API void retro_cheat_reset(void) {
}

RETRO_API void retro_cheat_set(unsigned index, bool enabled, const char *code) {
    (void)index;
    (void)enabled;
    (void)code;
}

RETRO_API bool retro_load_game(const struct retro_game_info *game) {
    if (g_loaded != 0) retro_unload_game();
    if (game == NULL || game->path == NULL) {
        emit_refused("image_missing");
        return false;
    }

    size_t length = 0U;
    const char *token = admit_image(game->path, &length);
    if (token != NULL) {
        emit_refused(token);
        return false;
    }

    db_machine *machine = NULL;
    if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL) {
        emit_refused("load_failed");
        return false;
    }
    if (db_load(machine, g_image, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK) {
        db_destroy(machine);
        emit_refused("load_failed");
        return false;
    }

    enum retro_pixel_format format = RETRO_PIXEL_FORMAT_RGB565;
    if (g_environment == NULL ||
        !g_environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format)) {
        db_destroy(machine);
        emit_refused("pixel_format_unsupported");
        return false;
    }
    (void)g_environment(RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS,
                        (void *)g_input_descriptors);
    const unsigned performance = 1U;
    (void)g_environment(RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL,
                        (void *)&performance);
    bool can_dupe = false;
    /* Assign unconditionally: a frontend that answers false must not inherit a
     * stale permission from an earlier load. retro_unload_game clears it too. */
    (void)g_environment(RETRO_ENVIRONMENT_GET_CAN_DUPE, &can_dupe);
    g_can_dupe = can_dupe ? 1 : 0;

    g_machine = machine;
    g_loaded = 1;
    g_reset_requested = 0;
    g_select_down = 0;
    g_accumulator_ns = 0U;
    g_last_ns = monotonic_ns();
    emit_loaded(length);
    return true;
}

RETRO_API bool retro_load_game_special(unsigned game_type,
                                       const struct retro_game_info *info,
                                       size_t num_info) {
    (void)game_type;
    (void)info;
    (void)num_info;
    return false;
}

RETRO_API void retro_unload_game(void) {
    if (g_machine != NULL) db_destroy(g_machine);
    g_machine = NULL;
    g_loaded = 0;
    g_can_dupe = 0;
    g_reset_requested = 0;
    g_select_down = 0;
    g_accumulator_ns = 0U;
    g_last_ns = 0U;
}

RETRO_API unsigned retro_get_region(void) {
    return RETRO_REGION_NTSC;
}

RETRO_API void *retro_get_memory_data(unsigned id) {
    (void)id;
    return NULL;
}

RETRO_API size_t retro_get_memory_size(unsigned id) {
    (void)id;
    return 0U;
}
