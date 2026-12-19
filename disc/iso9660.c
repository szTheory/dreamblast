#include "dreamblast_disc.h"

#include <string.h>

#define SECTOR DB_SECTOR_USER_BYTES
#define PVD_OFFSET 16U
#define ROOT_RECORD_OFFSET 156U
#define ROOT_RECORD_LENGTH 34U
#define ROOT_MAX_BYTES 131072U
#define RECORD_MIN 34U
#define FLAG_DIRECTORY 0x02U
#define FLAG_MULTI_EXTENT 0x80U

static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static dbdisc_status refuse(dbdisc_reason *reason, dbdisc_reason value) {
    *reason = value;
    return DBDISC_REFUSED;
}

static int extent_in_range(uint32_t lba, uint32_t size) {
    const uint64_t sectors = ((uint64_t)size + (SECTOR - 1U)) / SECTOR;
    return (uint64_t)lba <= (uint64_t)DBDISC_MAX_LBA &&
           sectors <= (uint64_t)DBDISC_MAX_LBA - (uint64_t)lba;
}

/* Names match by length and bytes, with or without a trailing version suffix. */
static int name_matches(const uint8_t *record, const uint8_t *name, size_t name_length) {
    const size_t found = record[32];
    const uint8_t *stored = record + 33;
    if (found == name_length) return memcmp(stored, name, name_length) == 0;
    return found == name_length + 2U && memcmp(stored, name, name_length) == 0 &&
           stored[name_length] == ';' && stored[name_length + 1U] == '1';
}

dbdisc_status dbdisc_find_root_file(db_sector_read read, void *context, uint32_t volume_lba,
                                    const uint8_t *name, size_t name_length, dbdisc_extent *out,
                                    dbdisc_reason *reason) {
    if (read == NULL || name == NULL || name_length == 0U || name_length > 253U || out == NULL ||
        reason == NULL || volume_lba > DBDISC_MAX_LBA)
        return DBDISC_INVALID_ARGUMENT;
    uint8_t sector[SECTOR];
    if (read(context, volume_lba + PVD_OFFSET, DB_SECTOR_USER_2048, sector, sizeof(sector)) != DB_SECTOR_OK)
        return refuse(reason, DBDISC_SECTOR_READ);
    if (sector[0] != 1U || memcmp(sector + 1, "CD001", 5U) != 0 || sector[6] != 1U ||
        sector[128] != 0x00U || sector[129] != 0x08U || sector[ROOT_RECORD_OFFSET] != ROOT_RECORD_LENGTH)
        return refuse(reason, DBDISC_BAD_VOLUME_DESCRIPTOR);
    const uint32_t root_lba = le32(sector + ROOT_RECORD_OFFSET + 2U);
    const uint32_t root_size = le32(sector + ROOT_RECORD_OFFSET + 10U);
    if (root_size == 0U || root_size > ROOT_MAX_BYTES) return refuse(reason, DBDISC_BAD_VOLUME_DESCRIPTOR);
    if (!extent_in_range(root_lba, root_size)) return refuse(reason, DBDISC_DISC_RANGE);

    const uint32_t sectors = (root_size + (SECTOR - 1U)) / SECTOR;
    for (uint32_t s = 0U; s < sectors; ++s) {
        if (read(context, root_lba + s, DB_SECTOR_USER_2048, sector, sizeof(sector)) != DB_SECTOR_OK)
            return refuse(reason, DBDISC_SECTOR_READ);
        uint32_t position = 0U;
        while (position < SECTOR && (uint64_t)s * SECTOR + position < (uint64_t)root_size) {
            const uint8_t *record = sector + position;
            const uint32_t length = record[0];
            if (length == 0U) break;
            if (length < RECORD_MIN || length > SECTOR - position || record[32] > length - 33U)
                return refuse(reason, DBDISC_BAD_DIRECTORY);
            position += length;
            if (!name_matches(record, name, name_length) || (record[25] & FLAG_DIRECTORY) != 0U) continue;
            if ((record[25] & FLAG_MULTI_EXTENT) != 0U || record[26] != 0U || record[27] != 0U)
                return refuse(reason, DBDISC_UNSUPPORTED_RECORD);
            const uint32_t lba = le32(record + 2), size = le32(record + 10);
            if (!extent_in_range(lba, size)) return refuse(reason, DBDISC_DISC_RANGE);
            out->lba = lba;
            out->size = size;
            return DBDISC_OK;
        }
    }
    return refuse(reason, DBDISC_BOOT_FILE_MISSING);
}
