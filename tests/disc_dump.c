/* Dumps what the host disc unit reports for one generated disc; it holds no expected
 * values, a Python script compares the lines with an independent generator.
 *
 * Usage: db-disc-dump (DISC.gdi | --iso PATH BASE | --raw PATH BASE) [LBA:FORM[:CAPACITY] ...]
 *                     [--find NAME VOLUME_LBA]
 * The dbdisc_image is filled with a sentinel before the open; a refusal prints "R reason" when the
 * image is unchanged and "R reason CHANGED" when it is not.
 * FORM is 2048 or 2352. Output, one line each, in this order:
 *   T number start count type sector_size   one per track
 *   G start count                           one per gap
 *   S lba form status hex                   one per request; status is the stable status
 *                                           name; hex is the bytes read, "-" when the buffer
 *                                           was left untouched, "written" when a refused
 *                                           request changed it
 *   F lba size                              the root file found by --find
 * A refused disc or find prints "R reason" instead and exits 3. Exit codes: 0 done,
 * 2 argument error, 3 refusal, 5 harness failure. */
#include "dreamblast_disc.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SENTINEL 0xEEU

static const char *status_name(db_sector_status status) {
    static const char *const names[] = {"ok", "invalid_argument", "out_of_range", "not_data", "no_raw",
                                        "io_error"};
    return (unsigned)status < sizeof(names) / sizeof(names[0]) ? names[status] : "unknown";
}

static int number(const char *text, size_t length, uint32_t *out) {
    if (length == 0U || length > 10U) return 0;
    uint64_t value = 0U;
    for (size_t i = 0U; i < length; ++i) {
        if (text[i] < '0' || text[i] > '9') return 0;
        value = value * 10U + (uint64_t)(text[i] - '0');
    }
    if (value > UINT32_MAX) return 0;
    *out = (uint32_t)value;
    return 1;
}

static int dump_request(dbdisc_image *image, const char *item) {
    const char *first = strchr(item, ':');
    if (first == NULL) return 0;
    const char *second = strchr(first + 1, ':');
    const char *form_end = second == NULL ? first + strlen(first) : second;
    uint32_t lba = 0U, form = 0U, capacity = 0U;
    if (!number(item, (size_t)(first - item), &lba) || !number(first + 1, (size_t)(form_end - first - 1), &form))
        return 0;
    if (form != 2048U && form != 2352U) return 0;
    capacity = form;
    if (second != NULL && !number(second + 1, strlen(second + 1), &capacity)) return 0;
    uint8_t buffer[DB_SECTOR_RAW_BYTES];
    memset(buffer, SENTINEL, sizeof(buffer));
    if (capacity > sizeof(buffer)) return 0;
    const db_sector_status status = dbdisc_read_sector(image, lba, form == 2048U ? DB_SECTOR_USER_2048 : DB_SECTOR_RAW_2352,
                                                       buffer, capacity);
    (void)printf("S %lu %lu %s ", (unsigned long)lba, (unsigned long)form, status_name(status));
    int touched = 0;
    for (size_t i = 0U; i < sizeof(buffer); ++i) touched |= buffer[i] != SENTINEL;
    if (status == DB_SECTOR_OK) {
        for (uint32_t i = 0U; i < form; ++i) (void)printf("%02x", (unsigned)buffer[i]);
        (void)printf("\n");
    } else {
        (void)printf("%s\n", touched ? "written" : "-");
    }
    return 1;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    dbdisc_image image, untouched;
    dbdisc_reason reason = DBDISC_NONE;
    memset(&image, (int)SENTINEL, sizeof(image));
    memset(&untouched, (int)SENTINEL, sizeof(untouched));
    int first = 2;
    dbdisc_status opened;
    if (strcmp(argv[1], "--iso") == 0 || strcmp(argv[1], "--raw") == 0) {
        uint32_t base = 0U;
        if (argc < 4 || !number(argv[3], strlen(argv[3]), &base)) return 2;
        opened = dbdisc_open_image(argv[2], base, strcmp(argv[1], "--iso") == 0 ? 2048U : 2352U, &image, &reason);
        first = 4;
    } else {
        opened = dbdisc_open(argv[1], &image, &reason);
    }
    if (opened == DBDISC_REFUSED) {
        (void)printf("R %s%s\n", dbdisc_reason_name(reason), memcmp(&image, &untouched, sizeof(image)) == 0 ? "" : " CHANGED");
        return 3;
    }
    if (opened != DBDISC_OK) return 5;
    const dbdisc_table *table = dbdisc_image_table(&image);
    for (uint32_t i = 0U; i < table->count; ++i) {
        const dbdisc_track *track = &table->track[i];
        (void)printf("T %lu %lu %lu %lu %lu\n", (unsigned long)track->number, (unsigned long)track->start_lba,
                     (unsigned long)track->sector_count, (unsigned long)track->type,
                     (unsigned long)track->sector_size);
    }
    for (uint32_t i = 0U; i < table->gap_count; ++i)
        (void)printf("G %lu %lu\n", (unsigned long)table->gaps[i].start_lba, (unsigned long)table->gaps[i].sector_count);
    int code = 0;
    for (int i = first; i < argc && code == 0; ++i) {
        if (strcmp(argv[i], "--find") == 0) {
            uint32_t volume = 0U;
            if (i + 2 >= argc || !number(argv[i + 2], strlen(argv[i + 2]), &volume)) {
                code = 2;
                break;
            }
            dbdisc_extent extent;
            const dbdisc_status found = dbdisc_find_root_file(dbdisc_read_sector, &image, volume,
                                                              (const uint8_t *)argv[i + 1], strlen(argv[i + 1]),
                                                              &extent, &reason);
            i += 2;
            if (found == DBDISC_REFUSED) {
                (void)printf("R %s\n", dbdisc_reason_name(reason));
                code = 3;
            } else if (found != DBDISC_OK) {
                code = 5;
            } else {
                (void)printf("F %lu %lu\n", (unsigned long)extent.lba, (unsigned long)extent.size);
            }
        } else if (!dump_request(&image, argv[i])) {
            code = 2;
        }
    }
    dbdisc_close(&image);
    return code;
}
