#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "player.h"

#include <SDL.h>
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

_Static_assert(DB_FRAME_STRIDE_BYTES == DB_FRAME_WIDTH * 2U, "RGB565 row pitch");

/* Command line flags are tracked by a bit each, so a repeated option is a
 * usage error even when the second value differs. */
enum {
    FLAG_IMAGE = 1U << 0,
    FLAG_ORACLE = 1U << 1,
    FLAG_FRAME_OUT = 1U << 2,
    FLAG_REPORT = 1U << 3,
    FLAG_PROFILE = 1U << 4,
    FLAG_SCALE = 1U << 5,
    FLAG_EXPECT_SHA256 = 1U << 6,
    FLAG_SELF_TEST = 1U << 7,
    FLAG_FULLSCREEN = 1U << 8,
    FLAG_VERSION = 1U << 9,
    FLAG_HELP = 1U << 10,
    FLAG_QUIET = 1U << 11
};

typedef struct db_player_refusal_text {
    const char *token;
    const char *message;
} db_player_refusal_text;

static const db_player_refusal_text refusal_texts[] = {
    { "none", "no refusal" },
    { "usage", "the command line is not valid" },
    { "unknown_profile", "the profile identifier is not recognized" },
    { "image_missing", "the image file does not exist" },
    { "image_unreadable", "the image file cannot be read" },
    { "image_not_regular", "the image path is not a regular file" },
    { "image_read_failed", "the image file could not be read completely" },
    { "image_grew", "the image file changed size while it was being read" },
    { "image_empty", "the image file is empty" },
    { "image_odd_length", "the image length is not an even byte count" },
    { "image_too_large", "the image is larger than the admitted limit" },
    { "disc_container_unsupported", "disc container images are not supported" },
    { "elf_profile_unsupported", "ELF images have no framebuffer in this player" },
    { "elf_capacity", "the ELF image exceeds the flat scene capacity" },
    { "elf", "the image is a malformed ELF file" },
    { "profile_format_mismatch", "the profile does not match the image form" },
    { "oracle_missing", "the oracle file does not exist" },
    { "oracle_empty", "the oracle file is empty" },
    { "oracle_unreadable", "the oracle file cannot be read" },
    { "oracle_not_regular", "the oracle path is not a regular file" },
    { "oracle_too_large", "the oracle is larger than the admitted limit" },
    { "oracle_read_failed", "the oracle file could not be read completely" },
    { "oracle_length", "the oracle is not exactly 153600 bytes" },
    { "frame_mismatch", "the copied frame differs from the oracle" },
    { "no_frame", "the guest has not produced a frame" },
    { "unsupported_frame", "the guest selected an unadmitted frame tuple" },
    { "guest_fault", "the guest stopped before the workpoint" },
    { "reset_before_load", "reset was refused before the image was loaded" },
    { "input_refused", "an unknown input bit was refused" },
    { "frame_digest_mismatch", "the copied frame digest differs from the expected digest" },
    { "report_exists", "the report path already exists" },
    { "report_write_failed", "the report could not be written" },
    { "frame_out_exists", "the frame output path already exists" },
    { "frame_out_write_failed", "the frame output could not be written" },
    { "init_failed", "the display or renderer could not be initialized" },
    { "video_unavailable", "no usable display is available" },
    { "internal", "an internal invariant failed" },
    { "timeout", "the child process exceeded its time bound" }
};

const char *db_player_refusal_token(enum db_player_refusal refusal) {
    const unsigned index = (unsigned)refusal;
    if (index >= (unsigned)(sizeof(refusal_texts) / sizeof(refusal_texts[0]))) return "internal";
    return refusal_texts[index].token;
}

const char *db_player_refusal_message(enum db_player_refusal refusal) {
    const unsigned index = (unsigned)refusal;
    if (index >= (unsigned)(sizeof(refusal_texts) / sizeof(refusal_texts[0]))) {
        return refusal_texts[DB_PLAYER_REFUSAL_INTERNAL].message;
    }
    return refusal_texts[index].message;
}

static void print_refusal(enum db_player_refusal refusal) {
    (void)fprintf(stderr, "dreamblast-player: %s\n", db_player_refusal_token(refusal));
    (void)fprintf(stderr, "dreamblast-player: %s\n", db_player_refusal_message(refusal));
}

static void print_image_refusal(const db_player_image *image) {
    if (image->refusal == DB_PLAYER_REFUSAL_ELF_REASON) {
        (void)fprintf(stderr, "dreamblast-player: elf_%s offset=0x%08" PRIx32 "\n",
                      dbelf_reason_name(image->elf_reason), image->elf_offset);
        (void)fprintf(stderr, "dreamblast-player: %s\n",
                      db_player_refusal_message(image->refusal));
        return;
    }
    print_refusal(image->refusal);
}

static void print_help(FILE *stream) {
    (void)fprintf(stream,
        "usage: dreamblast-player --image PATH [options]\n"
        "\n"
        "  --image PATH        flat direct-load scene image (2 to 65536 bytes, even)\n"
        "  --self-test         run the headless proof; no window is opened\n"
        "  --oracle PATH       independent 153600-byte frame oracle (frame self-test)\n"
        "  --frame-out PATH    write the copied frame (frame self-test)\n"
        "  --report PATH       write the evidence report (self-test only)\n"
        "  --profile ID        profile identifier (default: direct-load scene)\n"
        "  --fullscreen        start in borderless desktop fullscreen\n"
        "  --scale MODE        scaling mode; only \"integer\" is supported\n"
        "  --expect-sha256 HEX expected digest of the copied frame (frame self-test)\n"
        "  --quiet             suppress informational output\n"
        "  --version           print the player and API revision\n"
        "  --help              print this help\n"
        "\n"
        "The player presents the direct-load scene profile only. Disc containers\n"
        "and ELF images are refused. It is a local test host for direct-load\n"
        "images, not a console front end.\n");
}

static void print_version(void) {
    (void)printf("dreamblast-player %s api %" PRIu32 "\n", DB_PLAYER_VERSION,
                 DB_API_REVISION);
}

static int option_usage(enum db_player_refusal *refusal, enum db_player_refusal value) {
    *refusal = value;
    return DB_PLAYER_EXIT_USAGE;
}

int db_player_parse_options(int argc, char **argv, db_player_options *out,
                            enum db_player_refusal *refusal) {
    unsigned seen = 0U;
    *refusal = DB_PLAYER_REFUSAL_NONE;
    for (int index = 1; index < argc; ++index) {
        const char *argument = argv[index];
        unsigned bit = 0U;
        if (strcmp(argument, "--image") == 0) bit = FLAG_IMAGE;
        else if (strcmp(argument, "--oracle") == 0) bit = FLAG_ORACLE;
        else if (strcmp(argument, "--frame-out") == 0) bit = FLAG_FRAME_OUT;
        else if (strcmp(argument, "--report") == 0) bit = FLAG_REPORT;
        else if (strcmp(argument, "--profile") == 0) bit = FLAG_PROFILE;
        else if (strcmp(argument, "--scale") == 0) bit = FLAG_SCALE;
        else if (strcmp(argument, "--expect-sha256") == 0) bit = FLAG_EXPECT_SHA256;
        else if (strcmp(argument, "--self-test") == 0) bit = FLAG_SELF_TEST;
        else if (strcmp(argument, "--fullscreen") == 0) bit = FLAG_FULLSCREEN;
        else if (strcmp(argument, "--version") == 0) bit = FLAG_VERSION;
        else if (strcmp(argument, "--help") == 0) bit = FLAG_HELP;
        else if (strcmp(argument, "--quiet") == 0) bit = FLAG_QUIET;
        else return option_usage(refusal, DB_PLAYER_REFUSAL_USAGE);
        if ((seen & bit) != 0U) return option_usage(refusal, DB_PLAYER_REFUSAL_USAGE);
        seen |= bit;
        if (bit == FLAG_SELF_TEST) { out->self_test = 1; continue; }
        if (bit == FLAG_FULLSCREEN) { out->fullscreen = 1; continue; }
        if (bit == FLAG_VERSION) { out->version = 1; continue; }
        if (bit == FLAG_HELP) { out->help = 1; continue; }
        if (bit == FLAG_QUIET) { out->quiet = 1; continue; }
        if (index + 1 >= argc) return option_usage(refusal, DB_PLAYER_REFUSAL_USAGE);
        const char *value = argv[++index];
        switch (bit) {
        case FLAG_IMAGE: out->image_path = value; break;
        case FLAG_ORACLE: out->oracle_path = value; break;
        case FLAG_FRAME_OUT: out->frame_out_path = value; break;
        case FLAG_REPORT: out->report_path = value; break;
        case FLAG_PROFILE: out->profile_id = value; break;
        case FLAG_SCALE: out->scale_mode = value; break;
        case FLAG_EXPECT_SHA256: out->expect_sha256 = value; break;
        default: return option_usage(refusal, DB_PLAYER_REFUSAL_USAGE);
        }
    }
    if (out->image_path != NULL && out->image_path[0] == '\0') {
        return option_usage(refusal, DB_PLAYER_REFUSAL_USAGE);
    }
    if (out->profile_id != NULL && strcmp(out->profile_id, DB_SCENE_PROFILE_ID) != 0 &&
        strcmp(out->profile_id, DB_ELF_PROFILE_ID) != 0) {
        return option_usage(refusal, DB_PLAYER_REFUSAL_UNKNOWN_PROFILE);
    }
    if (out->scale_mode != NULL && strcmp(out->scale_mode, "integer") != 0) {
        return option_usage(refusal, DB_PLAYER_REFUSAL_USAGE);
    }
    /* The evidence paths belong to the headless proof. The frame output and the
     * expected digest are meaningful only in frame mode. */
    if (!out->self_test) {
        if (out->oracle_path != NULL || out->report_path != NULL ||
            out->frame_out_path != NULL || out->expect_sha256 != NULL) {
            return option_usage(refusal, DB_PLAYER_REFUSAL_USAGE);
        }
    } else if ((out->frame_out_path != NULL || out->expect_sha256 != NULL) &&
               out->oracle_path == NULL) {
        return option_usage(refusal, DB_PLAYER_REFUSAL_USAGE);
    }
    return DB_PLAYER_EXIT_OK;
}

/* Reads at most capacity bytes into buffer, then one extra byte so a file that
 * grew past its fstat size is refused. The buffer holds capacity bytes. */
db_player_read_status db_player_read_bounded(const char *path, uint8_t *buffer,
                                             size_t capacity, size_t *length) {
    const int descriptor = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (descriptor < 0) {
        return errno == ENOENT ? DB_PLAYER_READ_MISSING : DB_PLAYER_READ_UNREADABLE;
    }
    struct stat info;
    if (fstat(descriptor, &info) != 0) {
        (void)close(descriptor);
        return DB_PLAYER_READ_UNREADABLE;
    }
    if (!S_ISREG(info.st_mode)) {
        (void)close(descriptor);
        return DB_PLAYER_READ_NOT_REGULAR;
    }
    if (info.st_size < 0 || (uintmax_t)info.st_size > (uintmax_t)capacity) {
        (void)close(descriptor);
        return DB_PLAYER_READ_TOO_LARGE;
    }
    const size_t expected = (size_t)info.st_size;
    size_t total = 0U;
    while (total < expected) {
        const ssize_t count = read(descriptor, buffer + total, expected - total);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) {
            (void)close(descriptor);
            return DB_PLAYER_READ_FAILED;
        }
        total += (size_t)count;
    }
    uint8_t extra = 0U;
    for (;;) {
        const ssize_t count = read(descriptor, &extra, 1U);
        if (count < 0 && errno == EINTR) continue;
        if (count < 0) {
            (void)close(descriptor);
            return DB_PLAYER_READ_FAILED;
        }
        if (count > 0) {
            (void)close(descriptor);
            return DB_PLAYER_READ_GREW;
        }
        break;
    }
    (void)close(descriptor);
    *length = total;
    return DB_PLAYER_READ_OK;
}

static int ascii_lower(int value) {
    return value >= 'A' && value <= 'Z' ? value + ('a' - 'A') : value;
}

/* The final suffix is compared byte by byte, ASCII case-insensitively, before
 * the path is opened. A disc container is refused whatever its content. */
static int has_disc_extension(const char *path) {
    const char *base = strrchr(path, '/');
    const char *name = base != NULL ? base + 1 : path;
    const char *dot = strrchr(name, '.');
    if (dot == NULL) return 0;
    static const char *const suffixes[] = { "gdi", "cdi", "iso", "chd", "cue" };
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

static int elf_magic(const uint8_t *bytes, size_t length) {
    return length >= 4U && bytes[0] == 0x7fU && bytes[1] == 0x45U &&
           bytes[2] == 0x4cU && bytes[3] == 0x46U;
}

int db_player_admit_image(const char *path, db_player_image *image) {
    memset(image, 0, sizeof(*image));
    if (has_disc_extension(path)) {
        image->refusal = DB_PLAYER_REFUSAL_DISC_CONTAINER_UNSUPPORTED;
        return DB_PLAYER_EXIT_INPUT;
    }
    size_t length = 0U;
    switch (db_player_read_bounded(path, image->bytes, (size_t)DB_PLAYER_IMAGE_MAX, &length)) {
    case DB_PLAYER_READ_OK:
        break;
    case DB_PLAYER_READ_MISSING:
        image->refusal = DB_PLAYER_REFUSAL_IMAGE_MISSING;
        return DB_PLAYER_EXIT_IO;
    case DB_PLAYER_READ_UNREADABLE:
        image->refusal = DB_PLAYER_REFUSAL_IMAGE_UNREADABLE;
        return DB_PLAYER_EXIT_IO;
    case DB_PLAYER_READ_NOT_REGULAR:
        image->refusal = DB_PLAYER_REFUSAL_IMAGE_NOT_REGULAR;
        return DB_PLAYER_EXIT_IO;
    case DB_PLAYER_READ_TOO_LARGE:
        image->refusal = DB_PLAYER_REFUSAL_IMAGE_TOO_LARGE;
        return DB_PLAYER_EXIT_INPUT;
    case DB_PLAYER_READ_FAILED:
        image->refusal = DB_PLAYER_REFUSAL_IMAGE_READ_FAILED;
        return DB_PLAYER_EXIT_IO;
    case DB_PLAYER_READ_GREW:
        image->refusal = DB_PLAYER_REFUSAL_IMAGE_GREW;
        return DB_PLAYER_EXIT_IO;
    }
    image->length = length;
    if (length == 0U) {
        image->refusal = DB_PLAYER_REFUSAL_IMAGE_EMPTY;
        return DB_PLAYER_EXIT_INPUT;
    }
    if ((length & 1U) != 0U) {
        image->refusal = DB_PLAYER_REFUSAL_IMAGE_ODD_LENGTH;
        return DB_PLAYER_EXIT_INPUT;
    }
    if (elf_magic(image->bytes, length)) {
        const dbelf_limits limits = {
            DB_SCENE_RAM_BASE, DB_SCENE_RAM_SIZE, DB_SCENE_IMAGE_MAX
        };
        uint8_t flat[DB_SCENE_IMAGE_MAX];
        dbelf_image info;
        memset(&info, 0, sizeof(info));
        const dbelf_status status =
            dbelf_flatten(image->bytes, length, &limits, flat, sizeof(flat), &info);
        if (status == DBELF_OK) {
            image->refusal = DB_PLAYER_REFUSAL_ELF_PROFILE_UNSUPPORTED;
            return DB_PLAYER_EXIT_INPUT;
        }
        if (status == DBELF_CAPACITY) {
            image->refusal = DB_PLAYER_REFUSAL_ELF_CAPACITY;
            return DB_PLAYER_EXIT_INPUT;
        }
        if (status == DBELF_REFUSED) {
            image->refusal = DB_PLAYER_REFUSAL_ELF_REASON;
            image->elf_reason = info.reason;
            image->elf_offset = info.reason_file_offset;
            return DB_PLAYER_EXIT_INPUT;
        }
        image->refusal = DB_PLAYER_REFUSAL_INTERNAL;
        return DB_PLAYER_EXIT_INTERNAL;
    }
    return DB_PLAYER_EXIT_OK;
}

db_player_rect db_player_viewport(int out_w, int out_h) {
    db_player_rect rect = { 0, 0, 0, 0 };
    if (out_w <= 0 || out_h <= 0) return rect;
    const int scale_x = out_w / (int)DB_FRAME_WIDTH;
    const int scale_y = out_h / (int)DB_FRAME_HEIGHT;
    int scale = scale_x < scale_y ? scale_x : scale_y;
    if (scale < 1) scale = 1;
    rect.width = (int)DB_FRAME_WIDTH * scale;
    rect.height = (int)DB_FRAME_HEIGHT * scale;
    rect.x = (out_w - rect.width) / 2;
    rect.y = (out_h - rect.height) / 2;
    return rect;
}

/* A single stall is capped at 100 ms and the catch-up loop runs at most six
 * slices. Any backlog left after the cap is dropped so the guest never races. */
unsigned db_player_tick(db_machine *machine, uint64_t now_ns,
                        db_player_cadence *cadence) {
    uint64_t elapsed = now_ns >= cadence->last_ns ? now_ns - cadence->last_ns : 0U;
    cadence->last_ns = now_ns;
    if (elapsed > DB_PLAYER_STALL_CAP_NS) elapsed = DB_PLAYER_STALL_CAP_NS;
    cadence->accumulator_ns += elapsed;
    unsigned slices = 0U;
    while (cadence->accumulator_ns >= DB_PLAYER_FRAME_NS &&
           slices < DB_PLAYER_MAX_SLICES) {
        db_run_result result;
        if (db_run(machine, DB_PLAYER_SLICE_WORK, &result) != DB_OK ||
            result.stop != DB_STOP_BUDGET) {
            break;
        }
        cadence->accumulator_ns -= DB_PLAYER_FRAME_NS;
        ++slices;
    }
    if (cadence->accumulator_ns >= DB_PLAYER_FRAME_NS) cadence->accumulator_ns = 0U;
    return slices;
}

uint16_t db_player_key_bit(int scancode) {
    switch (scancode) {
    case SDL_SCANCODE_UP: return DB_SCENE_BUTTON_UP;
    case SDL_SCANCODE_DOWN: return DB_SCENE_BUTTON_DOWN;
    case SDL_SCANCODE_LEFT: return DB_SCENE_BUTTON_LEFT;
    case SDL_SCANCODE_RIGHT: return DB_SCENE_BUTTON_RIGHT;
    case SDL_SCANCODE_SPACE:
    case SDL_SCANCODE_Z: return DB_SCENE_BUTTON_A;
    case SDL_SCANCODE_X: return DB_SCENE_BUTTON_B;
    case SDL_SCANCODE_A: return DB_SCENE_BUTTON_X;
    case SDL_SCANCODE_S: return DB_SCENE_BUTTON_Y;
    case SDL_SCANCODE_RETURN: return DB_SCENE_BUTTON_START;
    case SDL_SCANCODE_R: return DB_PLAYER_ACTION_RESET;
    case SDL_SCANCODE_ESCAPE: return DB_PLAYER_ACTION_QUIT;
    default: return DB_PLAYER_ACTION_NONE;
    }
}

uint16_t db_player_controller_bit(int button) {
    switch (button) {
    case SDL_CONTROLLER_BUTTON_A: return DB_SCENE_BUTTON_A;
    case SDL_CONTROLLER_BUTTON_B: return DB_SCENE_BUTTON_B;
    case SDL_CONTROLLER_BUTTON_X: return DB_SCENE_BUTTON_X;
    case SDL_CONTROLLER_BUTTON_Y: return DB_SCENE_BUTTON_Y;
    case SDL_CONTROLLER_BUTTON_START: return DB_SCENE_BUTTON_START;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return DB_SCENE_BUTTON_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return DB_SCENE_BUTTON_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return DB_SCENE_BUTTON_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return DB_SCENE_BUTTON_RIGHT;
    case SDL_CONTROLLER_BUTTON_BACK: return DB_PLAYER_ACTION_RESET;
    default: return DB_PLAYER_ACTION_NONE;
    }
}

int main(int argc, char **argv) {
    db_player_options options;
    memset(&options, 0, sizeof(options));
    enum db_player_refusal refusal = DB_PLAYER_REFUSAL_NONE;
    int code = db_player_parse_options(argc, argv, &options, &refusal);
    if (code != DB_PLAYER_EXIT_OK) {
        print_refusal(refusal);
        return code;
    }
    if (options.help) {
        print_help(stdout);
        return DB_PLAYER_EXIT_OK;
    }
    if (options.version) {
        print_version();
        return DB_PLAYER_EXIT_OK;
    }
    if (options.image_path == NULL) {
        print_help(stderr);
        print_refusal(DB_PLAYER_REFUSAL_USAGE);
        return DB_PLAYER_EXIT_USAGE;
    }
    db_player_image image;
    code = db_player_admit_image(options.image_path, &image);
    if (code != DB_PLAYER_EXIT_OK) {
        print_image_refusal(&image);
        return code;
    }
    /* Only flat scene content reaches this point, so a non-scene profile is a
     * named profile and format mismatch. */
    if (options.profile_id != NULL && strcmp(options.profile_id, DB_SCENE_PROFILE_ID) != 0) {
        print_refusal(DB_PLAYER_REFUSAL_PROFILE_FORMAT_MISMATCH);
        return DB_PLAYER_EXIT_INPUT;
    }
    if (options.self_test) return db_player_run_selftest(&options, &image);
    return db_player_run_interactive(&options, &image);
}
