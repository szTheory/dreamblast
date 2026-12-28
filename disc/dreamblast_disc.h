#ifndef DREAMBLAST_DISC_H
#define DREAMBLAST_DISC_H
#include "dreamblast/dreamblast.h"
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#define DBDISC_API_REVISION UINT32_C(2)
/* Experimental source API, installed from 0.11; no stable ABI, and it may change between 0.x minor
 * versions. The descriptor array inside dbdisc_image is private storage that a caller must not read
 * or write. */
/* Host disc unit. It parses a GDI text description, reads sectors from the track
 * files and walks the boot sector and the ISO9660 root directory through the
 * public sector callback. Only gdi.c opens files; the Core opens none. Every
 * refusal names one stable reason and leaves its outputs untouched except the
 * reason. Disc bytes are untrusted and are never passed to C string functions. */
#define DBDISC_MAX_TRACKS 99U
#define DBDISC_MAX_NAME 255U
#define DBDISC_MAX_LBA UINT32_C(549300)
#define DBDISC_BOOT_VOLUME_LBA UINT32_C(45000)
#define DBDISC_BOOT_SECTORS 16U
#define DBDISC_GDI_MAX 65536U

typedef enum dbdisc_status {
    DBDISC_OK = 0, DBDISC_INVALID_ARGUMENT, DBDISC_REFUSED, DBDISC_RESOURCE_EXHAUSTED
} dbdisc_status;

/* The names, in this order, are the refusal contract (see dbdisc_reason_name). */
typedef enum dbdisc_reason {
    DBDISC_NONE = 0, DBDISC_GDI_UNREADABLE, DBDISC_GDI_TOO_LARGE, DBDISC_GDI_SYNTAX,
    DBDISC_TRACK_COUNT, DBDISC_TRACK_NUMBER, DBDISC_TRACK_TYPE, DBDISC_SECTOR_SIZE,
    DBDISC_FILE_NAME, DBDISC_TRACK_FILE_UNREADABLE, DBDISC_TRACK_FILE_NOT_REGULAR,
    DBDISC_TRACK_FILE_SIZE, DBDISC_TRACK_OVERLAP, DBDISC_DISC_RANGE,
    DBDISC_NO_BOOT_SECTOR, DBDISC_BAD_HARDWARE_ID, DBDISC_BAD_BOOT_NAME,
    DBDISC_BAD_VOLUME_DESCRIPTOR, DBDISC_BAD_DIRECTORY, DBDISC_UNSUPPORTED_RECORD,
    DBDISC_BOOT_FILE_MISSING, DBDISC_BOOT_FILE_EMPTY, DBDISC_BOOT_FILE_TOO_LARGE,
    DBDISC_SECTOR_READ, DBDISC_OUT_OF_MEMORY, DBDISC_LOAD_REFUSED, DBDISC_FILE_OFFSET,
    DBDISC_ARGUMENTS, DBDISC_BASE_LBA_MISSING
} dbdisc_reason;

/* One parsed GDI line before any file is opened. */
typedef struct dbdisc_gdi_track {
    uint32_t number, start_lba, type, sector_size, file_offset;
    char name[DBDISC_MAX_NAME + 1U];
} dbdisc_gdi_track;
typedef struct dbdisc_gdi {
    uint32_t count;
    dbdisc_gdi_track track[DBDISC_MAX_TRACKS];
} dbdisc_gdi;

/* type is 0 for audio and 4 for data; sector_count is derived from the file size. */
typedef struct dbdisc_track {
    uint32_t number, start_lba, sector_count, type, sector_size, file_offset;
} dbdisc_track;
/* An address range on no track: before the first track or between two tracks. */
typedef struct dbdisc_gap { uint32_t start_lba, sector_count; } dbdisc_gap;
typedef struct dbdisc_table {
    uint32_t count, gap_count;
    dbdisc_track track[DBDISC_MAX_TRACKS];
    dbdisc_gap gaps[DBDISC_MAX_TRACKS];
} dbdisc_table;

/* An open disc: the track table plus one descriptor per track file. */
typedef struct dbdisc_image {
    dbdisc_table table;
    int fd[DBDISC_MAX_TRACKS];
} dbdisc_image;

typedef struct dbdisc_extent { uint32_t lba, size; } dbdisc_extent;
typedef struct dbdisc_boot_info {
    dbdisc_reason reason;
    char boot_name[17];
    uint32_t file_lba, file_size, span_length;
} dbdisc_boot_info;

/* Lowercase snake_case text for every reason; immutable library-lifetime data. */
const char *dbdisc_reason_name(dbdisc_reason reason);
/* Pure text parser: text need not be NUL terminated. */
dbdisc_status dbdisc_parse_gdi(const char *text, size_t length, dbdisc_gdi *out,
                               dbdisc_reason *reason);
/* Pure table builder: file_sizes[i] is the byte size of track i's file. */
dbdisc_status dbdisc_build_table(const dbdisc_gdi *gdi, const uint64_t *file_sizes,
                                 dbdisc_table *out, dbdisc_reason *reason);
/* Opens the .gdi and every track file it names, next to it, without following links. */
dbdisc_status dbdisc_open(const char *path, dbdisc_image *image, dbdisc_reason *reason);
/* Opens one plain image as a test input: one data track numbered 1 that starts at the explicit
 * base_lba. sector_size is 2048 (ISO) or 2352 (raw, stored raw only, mode 1 required for the user
 * form). The named file is opened without NOFOLLOW so a link is followed like the .gdi. Refusals
 * reuse track_file_unreadable, track_file_not_regular, track_file_size and disc_range; any other
 * sector size or a NULL argument is INVALID_ARGUMENT. A refusal leaves the image untouched. */
dbdisc_status dbdisc_open_image(const char *path, uint32_t base_lba, uint32_t sector_size,
                                dbdisc_image *image, dbdisc_reason *reason);
void dbdisc_close(dbdisc_image *image);
const dbdisc_table *dbdisc_image_table(const dbdisc_image *image);
/* Fills the track layout a host passes to db_set_sector_reader from an open disc: number, start,
 * sector count and the data flag (type 4 is data). NULL arguments are INVALID_ARGUMENT. */
dbdisc_status dbdisc_layout(const dbdisc_image *image, db_disc_layout *out);
/* db_sector_read over an open disc; context is the dbdisc_image. The user form comes from a
 * mode 1 sector of any data track; the raw form is the stored 2352 bytes of a 2352 data track
 * and is DB_SECTOR_NO_RAW from a 2048 track. Gaps and addresses past the last track are out of
 * range; audio is not data in both forms. Any result but DB_SECTOR_OK leaves out untouched. */
db_sector_status dbdisc_read_sector(void *context, uint32_t lba, db_sector_form form,
                                    uint8_t *out, size_t capacity);
/* Finds a root-directory file of the volume that begins at volume_lba. */
dbdisc_status dbdisc_find_root_file(db_sector_read read, void *context, uint32_t volume_lba,
                                    const uint8_t *name, size_t name_length,
                                    dbdisc_extent *out, dbdisc_reason *reason);
/* Checks the boot sector, finds and reads the boot file, then loads one span into
 * the machine with one db_load call. The load is the only machine mutation. */
dbdisc_status dbdisc_boot(db_sector_read read, void *context, db_machine *machine,
                          dbdisc_boot_info *info);
/* Boots an open disc and attaches its guest-time reader in one call. NULL image, machine or info is
 * DBDISC_INVALID_ARGUMENT. The call derives the layout, boots the disc with dbdisc_read_sector over
 * image (so a host reader never sees boot-time reads), then installs the guest-time reader with
 * db_set_sector_reader. read NULL means dbdisc_read_sector with image as the context; otherwise the
 * host passes both its own read and context (a logging wrapper). image must stay open until the
 * machine is destroyed or the reader is detached. A refused boot leaves the machine and reader
 * untouched and returns the boot's reason. Beyond dbdisc_boot the call makes one machine mutation,
 * the reader attach after the load; an attach failure after a good boot is unreachable by
 * construction and returns DBDISC_INVALID_ARGUMENT. */
dbdisc_status dbdisc_attach(dbdisc_image *image, db_machine *machine, db_sector_read read,
                            void *context, dbdisc_boot_info *info);
#ifdef __cplusplus
}
#endif
#endif
