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
#include "dreamblast_disc.h"

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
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

/* Host status colours of a disc session (RGB565): running, guest returned,
 * guest stopped any other way. */
#define DB_LIBRETRO_COLOUR_RUNNING UINT16_C(0x2104)
#define DB_LIBRETRO_COLOUR_RETURNED UINT16_C(0x0300)
#define DB_LIBRETRO_COLOUR_STOPPED UINT16_C(0x8000)

/* Host status text. The glyph origin and scale of every row are fixed here so a
 * harness-owned decoder can read the frame back without sharing this code. */
#define DB_LIBRETRO_COLOUR_TEXT UINT16_C(0xffff)
#define DB_LIBRETRO_FOOTER "HOST STATUS - NO GUEST VIDEO"
#define DB_LIBRETRO_FOOTER_X 76
#define DB_LIBRETRO_FOOTER_Y 222
#define DB_LIBRETRO_HEX_X 64
#define DB_LIBRETRO_HEX_ROW1_Y 120
#define DB_LIBRETRO_HEX_ROW2_Y 140
#define DB_LIBRETRO_SERIAL_SHOWN 16U
#define DB_LIBRETRO_MESSAGE_BYTES 96U

enum { DISC_RUNNING = 0, DISC_RETURNED, DISC_STOPPED };
enum { PATH_FLAT = 0, PATH_GDI, PATH_OTHER_DISC };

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
/* Disc session: the open image outlives the machine that reads it, so every
 * teardown destroys the machine before it closes the image. */
static dbdisc_image g_disc;
static int g_disc_open;
static int g_disc_session;
static int g_disc_status;
static int g_disc_stop;
static int g_disc_painted;
/* The first bytes the returned guest transmitted: at most 16 are ever shown. */
static uint8_t g_serial_prefix[DB_LIBRETRO_SERIAL_SHOWN];
static unsigned g_serial_shown;
/* Retired instructions this disc session has run, against DB_MAX_BUDGET. */
static uint64_t g_disc_retired;
/* A reset is shown as one running frame before the guest runs again. */
static int g_disc_reset_pending;
/* Scene buttons pressed in calls that ran no slice, delivered by the next slice. */
static uint16_t g_input_latch;

static void disc_reset(void);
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

static void emit_loaded_disc(uint32_t length) {
    (void)fprintf(stderr, "DREAMBLAST libretro: loaded %" PRIu32 " bytes (disc)\n", length);
}

/* One user-visible message. The extended interface is probed on every call (no
 * caching across loads); a frontend that does not handle the probe, or answers
 * version 0, gets the legacy call. Text is ASCII and never carries a path. */
static void emit_message(const char *text) {
    if (g_environment == NULL) return;
    unsigned version = 0U;
    if (g_environment(RETRO_ENVIRONMENT_GET_MESSAGE_INTERFACE_VERSION, &version) &&
        version >= 1U) {
        struct retro_message_ext message = { 0 };
        message.msg = text;
        message.duration = 4000U;
        message.priority = 3U;
        message.level = RETRO_LOG_INFO;
        message.target = RETRO_MESSAGE_TARGET_ALL;
        message.type = RETRO_MESSAGE_TYPE_NOTIFICATION;
        message.progress = -1;
        if (g_environment(RETRO_ENVIRONMENT_SET_MESSAGE_EXT, &message)) return;
    }
    struct retro_message legacy = { text, 240U };
    (void)g_environment(RETRO_ENVIRONMENT_SET_MESSAGE, &legacy);
}

static void emit_refused(const char *token) {
    char text[DB_LIBRETRO_MESSAGE_BYTES];
    (void)fprintf(stderr, "DREAMBLAST libretro: refused %s\n", token);
    (void)snprintf(text, sizeof(text), "Dreamblast refused: %s", token);
    emit_message(text);
}

static int ascii_lower(int value) {
    return value >= 'A' && value <= 'Z' ? value + ('a' - 'A') : value;
}

/* The final suffix is compared ASCII case-insensitively before the path is
 * opened and routes the load: a .gdi takes the disc path, every other disc
 * container is refused whatever its content, and anything else is a flat scene
 * image. */
static int path_kind(const char *path) {
    const char *base = strrchr(path, '/');
    const char *name = base != NULL ? base + 1 : path;
    const char *dot = strrchr(name, '.');
    static const char *const suffixes[] = { "gdi", "cdi", "iso", "chd", "cue" };
    if (dot == NULL) return PATH_FLAT;
    for (size_t index = 0U; index < sizeof(suffixes) / sizeof(suffixes[0]); ++index) {
        const char *suffix = suffixes[index];
        const char *cursor = dot + 1;
        size_t offset = 0U;
        while (suffix[offset] != '\0' && cursor[offset] != '\0' &&
               ascii_lower((unsigned char)cursor[offset]) == suffix[offset]) {
            ++offset;
        }
        if (suffix[offset] == '\0' && cursor[offset] == '\0') {
            return index == 0U ? PATH_GDI : PATH_OTHER_DISC;
        }
    }
    return PATH_FLAT;
}

/* Bounded, loader-free admission mirroring db_player_admit_image minus the ELF
 * flatten branch. Returns a stable refusal token, or NULL with *length set. */
static const char *admit_image(const char *path, size_t *length) {
    if (path == NULL) return "image_missing";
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

/* The one teardown order: the machine calls the sector reader inside db_run, so
 * it is destroyed before the image it reads is closed. */
static void release_session(void) {
    if (g_machine != NULL) db_destroy(g_machine);
    g_machine = NULL;
    if (g_disc_open != 0) dbdisc_close(&g_disc);
    g_disc_open = 0;
}

static void clear_state(void) {
    g_machine = NULL;
    g_disc_session = 0;
    g_disc_status = DISC_RUNNING;
    g_disc_stop = 0;
    g_disc_painted = -1;
    g_serial_shown = 0U;
    g_disc_retired = 0U;
    g_disc_reset_pending = 0;
    g_input_latch = 0U;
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
    release_session();
    clear_state();
}

RETRO_API void retro_deinit(void) {
    release_session();
    clear_state();
}

RETRO_API unsigned retro_api_version(void) {
    return RETRO_API_VERSION;
}

RETRO_API void retro_get_system_info(struct retro_system_info *info) {
    if (info == NULL) return;
    info->library_name = "Dreamblast";
    info->library_version = DB_LIBRETRO_VERSION;
    info->valid_extensions = "bin|BIN|gdi|GDI";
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
    if (g_loaded == 0 || g_machine == NULL) return;
    if (g_disc_session != 0) {
        disc_reset();
        return;
    }
    (void)db_reset(g_machine);
    g_input_latch = 0U;
}

/* Fills the whole frame with one RGB565 colour, low byte first. */
static void paint_frame(uint16_t colour) {
    for (size_t offset = 0U; offset < sizeof(g_frame); offset += 2U) {
        g_frame[offset] = (uint8_t)(colour & 0xffU);
        g_frame[offset + 1U] = (uint8_t)(colour >> 8);
    }
}

/* Stop names, copied in order and spelling from the command-line boot tool. The
 * frame draws them uppercase with underscores as hyphens; messages keep these. */
static const char *const g_stop_names[] = {
    "budget", "unsupported_opcode", "fetch_fault", "store_fault", "load_fault",
    "illegal_slot", "maple_fault", "aica_fault", "program_return", "serial_full",
    "bios_vector", "bl1_exception"
};
_Static_assert(sizeof(g_stop_names) / sizeof(g_stop_names[0]) ==
                   (size_t)DB_STOP_BL1_EXCEPTION + 1U,
               "one name per stop value");

/* Original 5x7 glyphs authored for this project (no third-party font): seven
 * rows per glyph, five bits per row with bit 4 leftmost. Order matches
 * g_glyph_order: 0-9, A-Z, space, hyphen, full stop. */
static const char g_glyph_order[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ -.";
static const uint8_t g_glyphs[39][7] = {
    { 0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e }, { 0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e },
    { 0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f }, { 0x1e, 0x01, 0x01, 0x0e, 0x01, 0x01, 0x1e },
    { 0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02 }, { 0x1f, 0x10, 0x1e, 0x01, 0x01, 0x11, 0x0e },
    { 0x06, 0x08, 0x10, 0x1e, 0x11, 0x11, 0x0e }, { 0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 },
    { 0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e }, { 0x0e, 0x11, 0x11, 0x0f, 0x01, 0x02, 0x0c },
    { 0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 }, { 0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e },
    { 0x0e, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0e }, { 0x1c, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1c },
    { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f }, { 0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10 },
    { 0x0e, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0f }, { 0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11 },
    { 0x0e, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0e }, { 0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0c },
    { 0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11 }, { 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f },
    { 0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11 }, { 0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11 },
    { 0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e }, { 0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10 },
    { 0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d }, { 0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11 },
    { 0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e }, { 0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 },
    { 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e }, { 0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04 },
    { 0x11, 0x11, 0x11, 0x15, 0x15, 0x1b, 0x11 }, { 0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11 },
    { 0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04 }, { 0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f },
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00 }, { 0x00, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x00 },
    { 0x00, 0x00, 0x00, 0x00, 0x00, 0x0c, 0x0c }
};
_Static_assert(sizeof(g_glyph_order) - 1U == sizeof(g_glyphs) / sizeof(g_glyphs[0]),
               "one glyph per supported character");

static void put_text_pixel(int x, int y) {
    if (x < 0 || y < 0 || x >= (int)DB_FRAME_WIDTH || y >= (int)DB_FRAME_HEIGHT) return;
    const size_t offset = (size_t)y * DB_FRAME_STRIDE_BYTES + (size_t)x * 2U;
    g_frame[offset] = (uint8_t)(DB_LIBRETRO_COLOUR_TEXT & 0xffU);
    g_frame[offset + 1U] = (uint8_t)(DB_LIBRETRO_COLOUR_TEXT >> 8);
}

/* Draws white glyphs, six scaled pixels per character. A character outside the
 * glyph set draws as a space; every pixel write is bounds checked. */
static void draw_text(int x, int y, int scale, const char *text) {
    for (; *text != '\0'; ++text, x += 6 * scale) {
        const char *found = strchr(g_glyph_order, *text);
        if (found == NULL || *found == '\0') continue;
        const uint8_t *rows = g_glyphs[found - g_glyph_order];
        for (int row = 0; row < 7; ++row) {
            for (int column = 0; column < 5; ++column) {
                if (((rows[row] >> (4 - column)) & 1U) == 0U) continue;
                for (int dy = 0; dy < scale; ++dy) {
                    for (int dx = 0; dx < scale; ++dx) {
                        put_text_pixel(x + column * scale + dx, y + row * scale + dy);
                    }
                }
            }
        }
    }
}

/* The stop name by value, or the run-error fallback for an unknown stop. */
static const char *stop_name(int stop) {
    return stop >= 0 && (size_t)stop < sizeof(g_stop_names) / sizeof(g_stop_names[0])
               ? g_stop_names[stop]
               : "run_error";
}

/* Stop name as drawn: uppercase letters, underscore shown as a hyphen. */
static void upper_stop_name(char *out, size_t capacity) {
    const char *name = stop_name(g_disc_stop);
    size_t at = 0U;
    for (; name[at] != '\0' && at + 1U < capacity; ++at) {
        const char c = name[at];
        out[at] = c == '_' ? '-' : (c >= 'a' && c <= 'z') ? (char)(c - ('a' - 'A')) : c;
    }
    out[at] = '\0';
}

static void draw_serial_row(int y, const uint8_t *bytes, unsigned count) {
    static const char digits[] = "0123456789ABCDEF";
    char row[17];
    unsigned at = 0U;
    for (unsigned index = 0U; index < count; ++index) {
        row[at++] = digits[bytes[index] >> 4];
        row[at++] = digits[bytes[index] & 0x0fU];
    }
    row[at] = '\0';
    draw_text(DB_LIBRETRO_HEX_X, y, 2, row);
}

/* Composes the host status frame once per state change: verdict word, the stop
 * name when stopped, at most 16 serial bytes as hex when returned, and the
 * footer that says the frame is host status, not guest video. Never reads or
 * writes guest memory. */
static void compose_status_frame(void) {
    paint_frame(g_disc_status == DISC_RUNNING ? DB_LIBRETRO_COLOUR_RUNNING
                : g_disc_status == DISC_RETURNED ? DB_LIBRETRO_COLOUR_RETURNED
                                                 : DB_LIBRETRO_COLOUR_STOPPED);
    draw_text(64, 40, 2, g_disc_status == DISC_RUNNING ? "RUNNING"
                         : g_disc_status == DISC_RETURNED ? "RETURNED"
                                                          : "STOPPED");
    if (g_disc_status == DISC_STOPPED) {
        char name[24];
        upper_stop_name(name, sizeof(name));
        draw_text(64, 70, 2, name);
    }
    if (g_disc_status == DISC_RETURNED) {
        if (g_serial_shown == 0U) {
            draw_text(DB_LIBRETRO_HEX_X, DB_LIBRETRO_HEX_ROW1_Y, 2, "NO SERIAL");
        } else {
            draw_serial_row(DB_LIBRETRO_HEX_ROW1_Y, g_serial_prefix,
                            g_serial_shown < 8U ? g_serial_shown : 8U);
            if (g_serial_shown > 8U) {
                draw_serial_row(DB_LIBRETRO_HEX_ROW2_Y, g_serial_prefix + 8U,
                                g_serial_shown - 8U);
            }
        }
    }
    draw_text(DB_LIBRETRO_FOOTER_X, DB_LIBRETRO_FOOTER_Y, 1, DB_LIBRETRO_FOOTER);
}

/* The one returned-verdict message: lowercase hex of the captured prefix. */
static void emit_returned(void) {
    static const char digits[] = "0123456789abcdef";
    char text[DB_LIBRETRO_MESSAGE_BYTES];
    if (g_serial_shown == 0U) {
        (void)snprintf(text, sizeof(text), "Dreamblast disc returned: no serial");
    } else {
        char hex[2U * DB_LIBRETRO_SERIAL_SHOWN + 1U];
        for (unsigned index = 0U; index < g_serial_shown; ++index) {
            hex[2U * index] = digits[g_serial_prefix[index] >> 4];
            hex[2U * index + 1U] = digits[g_serial_prefix[index] & 0x0fU];
        }
        hex[2U * g_serial_shown] = '\0';
        (void)snprintf(text, sizeof(text), "Dreamblast disc returned: serial %s", hex);
    }
    emit_message(text);
}

/* The one stopped-verdict message: the lowercase stop name. */
static void emit_stopped(void) {
    char text[DB_LIBRETRO_MESSAGE_BYTES];
    (void)snprintf(text, sizeof(text), "Dreamblast disc stopped: %s", stop_name(g_disc_stop));
    emit_message(text);
}

/* Drains the guest serial once when it returns and keeps at most 16 bytes. */
static void capture_serial(void) {
    uint8_t serial[DB_SERIAL_CAPACITY];
    db_serial_snapshot drained;
    memset(&drained, 0, sizeof(drained));
    g_serial_shown = 0U;
    if (db_drain_serial(g_machine, serial, sizeof(serial), &drained) != DB_OK) return;
    unsigned count = drained.copied < DB_LIBRETRO_SERIAL_SHOWN ? (unsigned)drained.copied
                                                                : DB_LIBRETRO_SERIAL_SHOWN;
    memcpy(g_serial_prefix, serial, count);
    g_serial_shown = count;
}

/* Returns a disc session to running with a fresh guest. The disc reader stays
 * attached; the pacing accumulator and the Select latch are untouched. */
static void disc_reset(void) {
    if (g_machine == NULL) return;
    (void)db_reset(g_machine);
    g_disc_retired = 0U;
    g_disc_status = DISC_RUNNING;
    g_disc_stop = 0;
    g_serial_shown = 0U;
    g_disc_painted = -1;
    g_disc_reset_pending = 1;
    g_input_latch = 0U;
}

/* A disc session has no guest video: the guest runs on the same accumulator but
 * its result is kept, and the host draws a status frame once per state change.
 * Only Select is read, to reset the session; the framebuffer is never queried. */
static void run_disc(void) {
    if (g_input_state != NULL) {
        const int select =
            g_input_state(0U, RETRO_DEVICE_JOYPAD, 0U, RETRO_DEVICE_ID_JOYPAD_SELECT) != 0;
        if (select != 0 && g_select_down == 0) g_reset_requested = 1;
        g_select_down = select;
    }
    if (g_reset_requested != 0) {
        disc_reset();
        g_reset_requested = 0;
    }
    if (g_disc_reset_pending != 0) {
        g_disc_reset_pending = 0;
        compose_status_frame();
        g_disc_painted = g_disc_status;
        if (g_video_refresh != NULL) {
            g_video_refresh(g_frame, DB_FRAME_WIDTH, DB_FRAME_HEIGHT,
                            (size_t)DB_FRAME_STRIDE_BYTES);
        }
        return;
    }
    const uint64_t now = monotonic_ns();
    uint64_t elapsed = now >= g_last_ns ? now - g_last_ns : 0U;
    g_last_ns = now;
    if (elapsed > DB_LIBRETRO_STALL_CAP_NS) elapsed = DB_LIBRETRO_STALL_CAP_NS;
    g_accumulator_ns += elapsed;
    unsigned slices = 0U;
    while (g_disc_status == DISC_RUNNING && g_accumulator_ns >= DB_LIBRETRO_FRAME_NS &&
           slices < DB_LIBRETRO_MAX_SLICES) {
        const uint64_t remaining =
            g_disc_retired < DB_MAX_BUDGET ? DB_MAX_BUDGET - g_disc_retired : 0U;
        if (remaining == 0U) {
            g_disc_status = DISC_STOPPED;
            g_disc_stop = (int)DB_STOP_BUDGET;
            emit_stopped();
            break;
        }
        const uint32_t work = remaining < DB_LIBRETRO_SLICE_WORK
                                  ? (uint32_t)remaining
                                  : DB_LIBRETRO_SLICE_WORK;
        db_run_result result = { 0 };
        if (db_run(g_machine, work, &result) != DB_OK) {
            g_disc_status = DISC_STOPPED;
            g_disc_stop = -1;
            emit_stopped();
        } else {
            g_disc_retired = result.cumulative_retired;
            if (result.stop == DB_STOP_PROGRAM_RETURN) {
                g_disc_status = DISC_RETURNED;
                g_disc_stop = (int)result.stop;
                capture_serial();
                emit_returned();
            } else if (result.stop != DB_STOP_BUDGET) {
                g_disc_status = DISC_STOPPED;
                g_disc_stop = (int)result.stop;
                emit_stopped();
            }
        }
        g_accumulator_ns -= DB_LIBRETRO_FRAME_NS;
        ++slices;
    }
    if (g_disc_status != DISC_RUNNING || g_accumulator_ns >= DB_LIBRETRO_FRAME_NS) {
        g_accumulator_ns = 0U;
    }
    if (g_disc_painted != g_disc_status) {
        compose_status_frame();
        g_disc_painted = g_disc_status;
    }
    if (g_video_refresh != NULL) {
        g_video_refresh(g_frame, DB_FRAME_WIDTH, DB_FRAME_HEIGHT,
                        (size_t)DB_FRAME_STRIDE_BYTES);
    }
}

RETRO_API void retro_run(void) {
    if (g_loaded == 0 || g_machine == NULL) return;

    if (g_input_poll != NULL) g_input_poll();
    if (g_disc_session != 0) {
        run_disc();
        return;
    }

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
        g_input_latch = 0U;
    }

    /* The guest samples input only inside a slice, so a press held back by
     * pacing waits in the latch and is delivered by the next slice. */
    g_input_latch |= pressed;
    const db_scene_input input = {
        (uint16_t)((pressed | g_input_latch) & DB_SCENE_BUTTON_MASK), 0U, 0U, 128U, 128U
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
    if (slices > 0U) g_input_latch = 0U;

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

/* Opens the .gdi, boots it and attaches the guest-time reader with the one
 * dbdisc_attach call. Returns NULL with *machine set and the image open, or a
 * stable refusal token with nothing left open. The reason text is a static
 * buffer, never the path. */
static const char *load_disc(const char *path, db_machine **machine, dbdisc_boot_info *info) {
    static char token[48];
    dbdisc_reason reason = DBDISC_NONE;
    const dbdisc_status opened = dbdisc_open(path, &g_disc, &reason);
    if (opened == DBDISC_REFUSED) {
        (void)snprintf(token, sizeof(token), "disc_%s", dbdisc_reason_name(reason));
        return token;
    }
    if (opened != DBDISC_OK) return "load_failed";
    g_disc_open = 1;
    db_machine *created = NULL;
    if (db_create(DB_DISC_PROFILE_ID, &created) != DB_OK || created == NULL) {
        release_session();
        return "load_failed";
    }
    memset(info, 0, sizeof(*info));
    const dbdisc_status attached = dbdisc_attach(&g_disc, created, NULL, NULL, info);
    if (attached != DBDISC_OK) {
        db_destroy(created);
        release_session();
        if (attached == DBDISC_REFUSED) {
            (void)snprintf(token, sizeof(token), "disc_%s", dbdisc_reason_name(info->reason));
            return token;
        }
        return "load_failed";
    }
    *machine = created;
    return NULL;
}

RETRO_API bool retro_load_game(const struct retro_game_info *game) {
    if (g_loaded != 0) retro_unload_game();
    if (game == NULL || game->path == NULL) {
        emit_refused("image_missing");
        return false;
    }

    const int kind = path_kind(game->path);
    if (kind == PATH_OTHER_DISC) {
        emit_refused("disc_container_unsupported");
        return false;
    }

    size_t length = 0U;
    uint32_t span = 0U;
    db_machine *machine = NULL;
    if (kind == PATH_GDI) {
        dbdisc_boot_info info;
        const char *refusal = load_disc(game->path, &machine, &info);
        if (refusal != NULL) {
            emit_refused(refusal);
            return false;
        }
        span = info.span_length;
    } else {
        const char *token = admit_image(game->path, &length);
        if (token != NULL) {
            emit_refused(token);
            return false;
        }
        if (db_create(DB_SCENE_PROFILE_ID, &machine) != DB_OK || machine == NULL) {
            emit_refused("load_failed");
            return false;
        }
        if (db_load(machine, g_image, length, DB_SCENE_ENTRY, DB_SCENE_ENTRY) != DB_OK) {
            db_destroy(machine);
            emit_refused("load_failed");
            return false;
        }
    }

    enum retro_pixel_format format = RETRO_PIXEL_FORMAT_RGB565;
    if (g_environment == NULL ||
        !g_environment(RETRO_ENVIRONMENT_SET_PIXEL_FORMAT, &format)) {
        db_destroy(machine);
        if (g_disc_open != 0) dbdisc_close(&g_disc);
        g_disc_open = 0;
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
    g_disc_session = kind == PATH_GDI ? 1 : 0;
    g_disc_status = DISC_RUNNING;
    g_disc_stop = 0;
    g_disc_painted = -1;
    g_serial_shown = 0U;
    g_disc_retired = 0U;
    g_disc_reset_pending = 0;
    g_input_latch = 0U;
    if (kind == PATH_GDI) {
        emit_loaded_disc(span);
    } else {
        emit_loaded(length);
    }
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
    release_session();
    g_disc_session = 0;
    g_disc_status = DISC_RUNNING;
    g_disc_stop = 0;
    g_disc_painted = -1;
    g_serial_shown = 0U;
    g_disc_retired = 0U;
    g_disc_reset_pending = 0;
    g_input_latch = 0U;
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
