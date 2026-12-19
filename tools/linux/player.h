#ifndef DREAMBLAST_PLAYER_H
#define DREAMBLAST_PLAYER_H

#include <stddef.h>
#include <stdint.h>

#include "dreamblast/dreamblast.h"
#include "dreamblast_elf.h"

/* The player is a local test host for the direct-load scene profile. It owns
 * no SDL type: this header stays buildable without an SDL include so the
 * headless self-test and the command line can share it. */

#define DB_PLAYER_IMAGE_MAX UINT32_C(65536)
#define DB_PLAYER_IMAGE_BUFFER (DB_PLAYER_IMAGE_MAX + 1U)

#define DB_PLAYER_SLICE_WORK UINT32_C(65536)
#define DB_PLAYER_MAX_SLICES 6U
#define DB_PLAYER_FRAME_NS (UINT64_C(1000000000) / 60U)
#define DB_PLAYER_STALL_CAP_NS UINT64_C(100000000)

/* Host actions share the uint16_t return channel with the scene button bits.
 * Both values sit outside DB_SCENE_BUTTON_MASK and outside zero. */
#define DB_PLAYER_ACTION_NONE UINT16_C(0x0000)
#define DB_PLAYER_ACTION_RESET UINT16_C(0x1000)
#define DB_PLAYER_ACTION_QUIT UINT16_C(0x2000)

typedef enum db_player_exit {
    DB_PLAYER_EXIT_OK = 0,
    DB_PLAYER_EXIT_MISMATCH = 1,
    DB_PLAYER_EXIT_USAGE = 2,
    DB_PLAYER_EXIT_INPUT = 3,
    DB_PLAYER_EXIT_IO = 4,
    DB_PLAYER_EXIT_INTERNAL = 5,
    DB_PLAYER_EXIT_EVIDENCE = 70,
    DB_PLAYER_EXIT_UNAVAILABLE = 77
} db_player_exit;

/* One stable token per refusal path. elf_reason is the dynamic form: the
 * caller appends the loader reason name and the file offset. */
typedef enum db_player_refusal {
    DB_PLAYER_REFUSAL_NONE = 0,
    DB_PLAYER_REFUSAL_USAGE,
    DB_PLAYER_REFUSAL_UNKNOWN_PROFILE,
    DB_PLAYER_REFUSAL_IMAGE_MISSING,
    DB_PLAYER_REFUSAL_IMAGE_UNREADABLE,
    DB_PLAYER_REFUSAL_IMAGE_NOT_REGULAR,
    DB_PLAYER_REFUSAL_IMAGE_READ_FAILED,
    DB_PLAYER_REFUSAL_IMAGE_GREW,
    DB_PLAYER_REFUSAL_IMAGE_EMPTY,
    DB_PLAYER_REFUSAL_IMAGE_ODD_LENGTH,
    DB_PLAYER_REFUSAL_IMAGE_TOO_LARGE,
    DB_PLAYER_REFUSAL_DISC_CONTAINER_UNSUPPORTED,
    DB_PLAYER_REFUSAL_ELF_PROFILE_UNSUPPORTED,
    DB_PLAYER_REFUSAL_ELF_CAPACITY,
    DB_PLAYER_REFUSAL_ELF_REASON,
    DB_PLAYER_REFUSAL_PROFILE_FORMAT_MISMATCH,
    DB_PLAYER_REFUSAL_ORACLE_MISSING,
    DB_PLAYER_REFUSAL_ORACLE_EMPTY,
    DB_PLAYER_REFUSAL_ORACLE_UNREADABLE,
    DB_PLAYER_REFUSAL_ORACLE_NOT_REGULAR,
    DB_PLAYER_REFUSAL_ORACLE_TOO_LARGE,
    DB_PLAYER_REFUSAL_ORACLE_READ_FAILED,
    DB_PLAYER_REFUSAL_ORACLE_LENGTH,
    DB_PLAYER_REFUSAL_FRAME_MISMATCH,
    DB_PLAYER_REFUSAL_NO_FRAME,
    DB_PLAYER_REFUSAL_UNSUPPORTED_FRAME,
    DB_PLAYER_REFUSAL_GUEST_FAULT,
    DB_PLAYER_REFUSAL_RESET_BEFORE_LOAD,
    DB_PLAYER_REFUSAL_INPUT_REFUSED,
    DB_PLAYER_REFUSAL_FRAME_DIGEST_MISMATCH,
    DB_PLAYER_REFUSAL_REPORT_EXISTS,
    DB_PLAYER_REFUSAL_REPORT_WRITE_FAILED,
    DB_PLAYER_REFUSAL_FRAME_OUT_EXISTS,
    DB_PLAYER_REFUSAL_FRAME_OUT_WRITE_FAILED,
    DB_PLAYER_REFUSAL_INIT_FAILED,
    DB_PLAYER_REFUSAL_VIDEO_UNAVAILABLE,
    DB_PLAYER_REFUSAL_INTERNAL,
    DB_PLAYER_REFUSAL_TIMEOUT
} db_player_refusal;

typedef enum db_player_read_status {
    DB_PLAYER_READ_OK = 0,
    DB_PLAYER_READ_MISSING,
    DB_PLAYER_READ_UNREADABLE,
    DB_PLAYER_READ_NOT_REGULAR,
    DB_PLAYER_READ_TOO_LARGE,
    DB_PLAYER_READ_FAILED,
    DB_PLAYER_READ_GREW
} db_player_read_status;

typedef struct db_player_options {
    const char *image_path;
    const char *oracle_path;
    const char *frame_out_path;
    const char *report_path;
    const char *profile_id;
    const char *scale_mode;
    const char *expect_sha256;
    int self_test;
    int fullscreen;
    int quiet;
    int help;
    int version;
} db_player_options;

typedef struct db_player_image {
    uint8_t bytes[DB_PLAYER_IMAGE_BUFFER];
    size_t length;
    enum db_player_refusal refusal;
    dbelf_reason elf_reason;
    uint32_t elf_offset;
} db_player_image;

typedef struct db_player_rect {
    int x;
    int y;
    int width;
    int height;
} db_player_rect;

typedef struct db_player_cadence {
    uint64_t last_ns;
    uint64_t accumulator_ns;
} db_player_cadence;

const char *db_player_refusal_token(enum db_player_refusal refusal);
const char *db_player_refusal_message(enum db_player_refusal refusal);

int db_player_parse_options(int argc, char **argv, db_player_options *out,
                            enum db_player_refusal *refusal);
db_player_read_status db_player_read_bounded(const char *path, uint8_t *buffer,
                                             size_t capacity, size_t *length);
int db_player_admit_image(const char *path, db_player_image *image);

db_player_rect db_player_viewport(int out_w, int out_h);
unsigned db_player_tick(db_machine *machine, uint64_t now_ns,
                        db_player_cadence *cadence);
uint16_t db_player_key_bit(int scancode);
uint16_t db_player_controller_bit(int button);

int db_player_run_interactive(const db_player_options *options,
                              const db_player_image *image);
int db_player_run_selftest(const db_player_options *options,
                           const db_player_image *image);

#endif
