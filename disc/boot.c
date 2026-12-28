#include "dreamblast_disc_internal.h"

#include <stdlib.h>
#include <string.h>

#define NAME_OFFSET 0x60U
#define NAME_BYTES 16U

static dbdisc_status refuse(dbdisc_boot_info *info, dbdisc_reason reason) {
    info->reason = reason;
    return DBDISC_REFUSED;
}

dbdisc_status dbdisc_boot(db_sector_read read, void *context, db_machine *machine, dbdisc_boot_info *info) {
    return dbdisc_boot_alloc(read, context, machine, info, calloc);
}

dbdisc_status dbdisc_boot_alloc(db_sector_read read, void *context, db_machine *machine,
                                dbdisc_boot_info *info, dbdisc_allocator allocate) {
    if (read == NULL || machine == NULL || info == NULL || allocate == NULL) return DBDISC_INVALID_ARGUMENT;
    uint8_t boot[DB_DISC_BOOT_BYTES];
    for (uint32_t i = 0U; i < DBDISC_BOOT_SECTORS; ++i) {
        if (read(context, DBDISC_BOOT_VOLUME_LBA + i, DB_SECTOR_USER_2048,
                 boot + (size_t)i * DB_SECTOR_USER_BYTES, DB_SECTOR_USER_BYTES) != DB_SECTOR_OK)
            return refuse(info, DBDISC_NO_BOOT_SECTOR);
    }
    if (memcmp(boot, "SEGA SEGAKATANA ", 16U) != 0) return refuse(info, DBDISC_BAD_HARDWARE_ID);
    /* The region, table of contents, area slots and checksum of the boot sector are not read. */
    const uint8_t *stored = boot + NAME_OFFSET;
    size_t name_length = NAME_BYTES;
    while (name_length > 0U && stored[name_length - 1U] == ' ') --name_length;
    if (name_length == 0U || stored[0] == ' ') return refuse(info, DBDISC_BAD_BOOT_NAME);
    for (size_t i = 0U; i < NAME_BYTES; ++i) {
        if (stored[i] < 0x20U || stored[i] > 0x7eU || stored[i] == '/') return refuse(info, DBDISC_BAD_BOOT_NAME);
    }
    dbdisc_extent extent;
    dbdisc_reason reason = DBDISC_NONE;
    const dbdisc_status found = dbdisc_find_root_file(read, context, DBDISC_BOOT_VOLUME_LBA, stored,
                                                      name_length, &extent, &reason);
    if (found != DBDISC_OK) {
        info->reason = reason;
        return found;
    }
    if (extent.size == 0U) return refuse(info, DBDISC_BOOT_FILE_EMPTY);
    if (extent.size > DB_DISC_IMAGE_MAX - DB_DISC_BOOT_BYTES) return refuse(info, DBDISC_BOOT_FILE_TOO_LARGE);

    const size_t span_length = (size_t)DB_DISC_BOOT_BYTES + (size_t)extent.size + (size_t)(extent.size & 1U);
    uint8_t *span = allocate(1U, span_length);
    if (span == NULL) {
        info->reason = DBDISC_OUT_OF_MEMORY;
        return DBDISC_RESOURCE_EXHAUSTED;
    }
    memcpy(span, boot, sizeof(boot));
    uint8_t sector[DB_SECTOR_USER_BYTES];
    for (uint32_t offset = 0U, lba = extent.lba; offset < extent.size; offset += DB_SECTOR_USER_BYTES, ++lba) {
        if (read(context, lba, DB_SECTOR_USER_2048, sector, sizeof(sector)) != DB_SECTOR_OK) {
            free(span);
            return refuse(info, DBDISC_SECTOR_READ);
        }
        const uint32_t left = extent.size - offset;
        memcpy(span + DB_DISC_BOOT_BYTES + offset, sector, left < DB_SECTOR_USER_BYTES ? left : DB_SECTOR_USER_BYTES);
    }
    /* This one call is the only machine mutation; the span was assembled and checked first. */
    const db_status loaded = db_load(machine, span, span_length, DB_DISC_BOOT_ADDRESS, DB_PROGRAM_ENTRY);
    free(span);
    if (loaded != DB_OK) return refuse(info, DBDISC_LOAD_REFUSED);
    info->reason = DBDISC_NONE;
    memcpy(info->boot_name, stored, name_length);
    info->boot_name[name_length] = '\0';
    info->file_lba = extent.lba;
    info->file_size = extent.size;
    info->span_length = (uint32_t)span_length;
    return DBDISC_OK;
}

dbdisc_status dbdisc_attach(dbdisc_image *image, db_machine *machine, db_sector_read read,
                            void *context, dbdisc_boot_info *info) {
    if (image == NULL || machine == NULL || info == NULL) return DBDISC_INVALID_ARGUMENT;
    db_disc_layout layout;
    if (dbdisc_layout(image, &layout) != DBDISC_OK) return DBDISC_INVALID_ARGUMENT;
    const dbdisc_status booted = dbdisc_boot(dbdisc_read_sector, image, machine, info);
    if (booted != DBDISC_OK) return booted;
    if (read == NULL) {
        read = dbdisc_read_sector;
        context = image;
    }
    return db_set_sector_reader(machine, read, context, &layout) == DB_OK ? DBDISC_OK : DBDISC_INVALID_ARGUMENT;
}
